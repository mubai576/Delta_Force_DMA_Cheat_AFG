#pragma once
// 候选线程发现模块：按显式 TID、锚点句柄复制、NtQueryInformationThread、
// SystemProcessInformation 与 Toolhelp 多来源枚举并去重。
// 调用方：ace_probe.cpp 的 XState/驱动快照探针。
// clang-format off
#include <Windows.h>
#include <TlHelp32.h>
// clang-format on
#include <winternl.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace dfcoord::threads {

class Handle {
  HANDLE value_ = nullptr;

 public:
  Handle() = default;
  explicit Handle(HANDLE value) : value_(value) {}
  ~Handle() { Reset(); }
  Handle(const Handle &) = delete;
  Handle &operator=(const Handle &) = delete;
  Handle(Handle &&other) noexcept : value_(other.Release()) {}
  Handle &operator=(Handle &&other) noexcept {
    if (this != &other) {
      Reset();
      value_ = other.Release();
    }
    return *this;
  }
  explicit operator bool() const noexcept {
    return value_ && value_ != INVALID_HANDLE_VALUE;
  }
  HANDLE Get() const noexcept { return value_; }
  HANDLE Release() noexcept { return std::exchange(value_, nullptr); }
  void Reset(HANDLE value = nullptr) noexcept {
    if (*this)
      CloseHandle(value_);
    value_ = value;
  }
};

enum Source : unsigned {
  Explicit = 1,
  Anchor = 2,
  Native = 4,
  Next = 8,
  Toolhelp = 16
};

struct Candidate {
  DWORD tid = 0;
  unsigned sources = 0;
  Handle handle;
};

struct Discovery {
  std::vector<Candidate> candidates;
  DWORD anchor_tid = 0, anchor_error = 0, toolhelp_error = 0;
  LONG native_status = 0, next_status = 0;
  std::uint32_t native_count = 0, next_count = 0, toolhelp_count = 0;
};

inline void Add(Discovery &result, DWORD tid, unsigned source,
                HANDLE handle = nullptr) {
  Handle owned(handle);
  if (!tid)
    return;
  const auto found =
      std::find_if(result.candidates.begin(), result.candidates.end(),
                   [tid](const Candidate &c) { return c.tid == tid; });
  if (found != result.candidates.end()) {
    found->sources |= source;
    if (!found->handle && owned)
      found->handle = std::move(owned);
  } else if (result.candidates.size() < 4096) {
    result.candidates.push_back(Candidate{tid, source, std::move(owned)});
  }
}

inline const char *SourceName(unsigned source) noexcept {
  if (source & Anchor)
    return "anchor";
  if (source & Explicit)
    return "explicit";
  if (source & Next)
    return "next-thread";
  if (source & Native)
    return "system-process";
  return "toolhelp";
}

// SystemProcessInformation has a fixed header followed by NumberOfThreads
// SYSTEM_THREAD_INFORMATION entries. Validate each record before using its IDs.
inline bool ParseSystemThreads(const void *data, std::size_t size, DWORD pid,
                               Discovery &result) {
  if (!data || !pid)
    return false;
  const auto *bytes = static_cast<const std::uint8_t *>(data);
  std::size_t offset = 0;
  while (offset <= size &&
         sizeof(SYSTEM_PROCESS_INFORMATION) <= size - offset) {
    SYSTEM_PROCESS_INFORMATION process{};
    std::memcpy(&process, bytes + offset, sizeof(process));
    const auto extent =
        process.NextEntryOffset ? process.NextEntryOffset : size - offset;
    if (extent < sizeof(process) || extent > size - offset)
      return false;
    if (reinterpret_cast<std::uintptr_t>(process.UniqueProcessId) == pid) {
      if (process.NumberOfThreads > 4096 ||
          process.NumberOfThreads >
              (extent - sizeof(process)) / sizeof(SYSTEM_THREAD_INFORMATION))
        return false;
      // Parse to a temporary list so malformed entries cannot leave partial
      // IDs.
      std::vector<DWORD> ids;
      for (ULONG i = 0; i < process.NumberOfThreads; ++i) {
        SYSTEM_THREAD_INFORMATION thread{};
        std::memcpy(&thread,
                    bytes + offset + sizeof(process) + i * sizeof(thread),
                    sizeof(thread));
        const auto tid =
            reinterpret_cast<std::uintptr_t>(thread.ClientId.UniqueThread);
        if (reinterpret_cast<std::uintptr_t>(thread.ClientId.UniqueProcess) !=
                pid ||
            !tid || tid > MAXDWORD)
          return false;
        ids.push_back(static_cast<DWORD>(tid));
      }
      for (DWORD tid : ids)
        Add(result, tid, Native);
      result.native_count = static_cast<std::uint32_t>(ids.size());
      return true;
    }
    if (!process.NextEntryOffset)
      return true;
    offset += extent;
  }
  return false;
}

// 汇总多个来源发现目标进程候选线程；返回带句柄的 Candidate 列表与锚点线程信息。
// 调用方：ProbeDriverThreadSnapshots() ->
//   ShadowContext::Init/IsCurrent/ClearKey /
//   VerifyYmm15Mac/SetKey
inline Discovery Discover(DWORD pid, std::uint64_t anchor_handle = 0,
                          DWORD explicit_tid = 0) {
  Discovery result;
  if (explicit_tid)
    Add(result, explicit_tid, Explicit);
  if (!pid) {
    result.anchor_error = ERROR_INVALID_PARAMETER;
    return result;
  }
  if (anchor_handle && anchor_handle <= 0x7FFFFFFFFFFFULL) {
    Handle process(OpenProcess(PROCESS_DUP_HANDLE, FALSE, pid));
    HANDLE duplicate = nullptr;
    if (!process)
      result.anchor_error = GetLastError();
    else if (!DuplicateHandle(
                 process.Get(),
                 reinterpret_cast<HANDLE>(
                     static_cast<std::uintptr_t>(anchor_handle)),
                 GetCurrentProcess(), &duplicate,
                 THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, FALSE,
                 0))
      result.anchor_error = GetLastError();
    else {
      Handle thread(duplicate);
      const DWORD owner = GetProcessIdOfThread(thread.Get());
      const DWORD tid = GetThreadId(thread.Get());
      if (owner != pid || !tid)
        result.anchor_error = owner ? ERROR_INVALID_DATA : GetLastError();
      else {
        result.anchor_tid = tid;
        Add(result, tid, Anchor, thread.Release());
      }
    }
  }

  const auto ntdll = GetModuleHandleW(L"ntdll.dll");
  using NextThreadFn =
      LONG(NTAPI *)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, PHANDLE);
  const auto next_thread = reinterpret_cast<NextThreadFn>(
      ntdll ? GetProcAddress(ntdll, "NtGetNextThread") : nullptr);
  Handle process(OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid));
  if (next_thread && process) {
    Handle previous;
    for (unsigned i = 0; i < 4096; ++i) {
      HANDLE next = nullptr;
      result.next_status = next_thread(
          process.Get(), previous.Get(),
          THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, 0, 0, &next);
      if (result.next_status < 0) {
        Handle cleanup(next);
        break;
      }
      if (!next) {
        result.next_status = static_cast<LONG>(0xC000000DL);
        break;
      }
      previous.Reset(next);
      const DWORD tid = GetThreadId(previous.Get());
      if (tid && GetProcessIdOfThread(previous.Get()) == pid) {
        HANDLE duplicate = nullptr;
        DuplicateHandle(GetCurrentProcess(), previous.Get(),
                        GetCurrentProcess(), &duplicate, 0, FALSE,
                        DUPLICATE_SAME_ACCESS);
        Add(result, tid, Next, duplicate);
        ++result.next_count;
      }
    }
  } else
    result.next_status =
        static_cast<LONG>(next_thread ? 0xC0000022L : 0xC000007AL);

  using QuerySystemFn = LONG(NTAPI *)(ULONG, void *, ULONG, ULONG *);
  const auto query_system = reinterpret_cast<QuerySystemFn>(
      ntdll ? GetProcAddress(ntdll, "NtQuerySystemInformation") : nullptr);
  if (query_system) {
    std::vector<std::uint8_t> buffer(1024 * 1024);
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
      ULONG needed = 0;
      result.native_status = query_system(
          5, buffer.data(), static_cast<ULONG>(buffer.size()), &needed);
      if (result.native_status >= 0) {
        if (!needed || needed > buffer.size() ||
            !ParseSystemThreads(buffer.data(), needed, pid, result))
          result.native_status = static_cast<LONG>(0xC000000DL);
        break;
      }
      if (result.native_status != static_cast<LONG>(0xC0000004L) &&
          result.native_status != static_cast<LONG>(0xC0000023L))
        break;
      const auto next_size =
          (std::max)(buffer.size() * 2, static_cast<std::size_t>(needed));
      if (next_size > 64 * 1024 * 1024)
        break;
      buffer.resize(next_size);
    }
  } else
    result.native_status = static_cast<LONG>(0xC000007AL);

  Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0));
  THREADENTRY32 entry{sizeof(entry)};
  if (snapshot && Thread32First(snapshot.Get(), &entry)) {
    do {
      if (entry.th32OwnerProcessID == pid) {
        Add(result, entry.th32ThreadID, Toolhelp);
        ++result.toolhelp_count;
      }
    } while (Thread32Next(snapshot.Get(), &entry));
  } else
    result.toolhelp_error = GetLastError();
  return result;
}

}  // namespace dfcoord::threads
