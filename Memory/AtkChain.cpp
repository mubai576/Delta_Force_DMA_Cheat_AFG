#include "AtkChain.h"
#include "Mem.h"

#include <Windows.h>

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

// ATK 链式读取运行状态：缓存当前 VMM/LeechCore 句柄与 DTB，并把请求串行发送到驱动。
namespace {

struct RuntimeState {
  std::mutex mutex;
  VMM_HANDLE vmm = nullptr;
  DWORD pid = 0;
  HANDLE lc = nullptr;
  std::uint64_t dtb = 0;
  ULONGLONG dtbStamp = 0;
  ULONGLONG backoffUntil = 0;
};

RuntimeState& State() {
  static RuntimeState state;
  return state;
}

bool ChainDisabledByEnv() {
  static const bool disabled = []() {
    const char* value = std::getenv("AFG_ATK_CHAIN");
    if (!value || !value[0]) value = std::getenv("AFG_ATKF1_CHAIN");
    return value && value[0] && std::strcmp(value, "0") == 0;
  }();
  return disabled;
}

std::uint64_t QueryProcessDtb(VMM_HANDLE vmm, DWORD pid) {
  if (!vmm || !pid) return 0;
  VMMDLL_PROCESS_INFORMATION info{};
  info.magic = VMMDLL_PROCESS_INFORMATION_MAGIC;
  info.wVersion = VMMDLL_PROCESS_INFORMATION_VERSION;
  SIZE_T size = sizeof(info);
  if (!VMMDLL_ProcessGetInformation(vmm, pid, &info, &size)) return 0;
  return info.paDTB;
}

// Must be called with state.mutex held. Refreshes the LeechCore handle and
// DTB when the VMM handle / PID changed or the cached DTB is stale.
bool RefreshLocked(RuntimeState& state, VMM_HANDLE vmm, DWORD pid,
                   HANDLE* outLc, std::uint64_t* outDtb) {
  if (!vmm || !pid) return false;
  if (state.vmm != vmm || state.pid != pid) {
    state.vmm = vmm;
    state.pid = pid;
    state.lc = nullptr;
    state.dtb = 0;
    state.dtbStamp = 0;
    state.backoffUntil = 0;
  }
  if (state.backoffUntil != 0 && GetTickCount64() < state.backoffUntil) {
    return false;
  }
  if (!state.lc) {
    ULONG64 value = 0;
    if (!VMMDLL_ConfigGet(vmm, VMMDLL_OPT_CORE_LEECHCORE_HANDLE, &value) ||
        value == 0) {
      return false;
    }
    state.lc = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
  }
  const ULONGLONG now = GetTickCount64();
  if (!state.dtb || state.dtbStamp == 0 || now - state.dtbStamp >= 500ULL) {
    state.dtb = QueryProcessDtb(vmm, pid);
    state.dtbStamp = now;
  }
  if (outLc) *outLc = state.lc;
  if (outDtb) *outDtb = state.dtb;
  return state.lc != nullptr && state.dtb != 0;
}

bool SnapshotRuntime(HANDLE* outLc, std::uint64_t* outDtb) {
  if (ChainDisabledByEnv() || !mem::UseAtk()) return false;
  const VMM_HANDLE vmm = DmaData::vHandle;
  const DWORD pid = static_cast<DWORD>(DmaData::PID);
  if (!vmm || !pid) return false;
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  return RefreshLocked(state, vmm, pid, outLc, outDtb);
}

void MarkTransportFailure() {
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.backoffUntil = GetTickCount64() + 2000ULL;
}

struct Component {
  std::vector<std::size_t> indices;  // ascending original indices
  std::size_t totalBytes = 0u;
};

}  // namespace

namespace atk_chain {

std::mutex& CommandLock() {
  static std::mutex mutex;
  return mutex;
}

bool Available() {
  return SnapshotRuntime(nullptr, nullptr);
}

void Reset() {
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.vmm = nullptr;
  state.pid = 0;
  state.lc = nullptr;
  state.dtb = 0;
  state.dtbStamp = 0;
  state.backoffUntil = 0;
}

std::uint64_t CurrentDtb() {
  std::uint64_t dtb = 0;
  if (!SnapshotRuntime(nullptr, &dtb)) return 0;
  return dtb;
}

bool ReadBatch(Item* items, std::size_t count, Result* results) {
  if (!items || !results) return false;
  if (count == 0u) return true;
  for (std::size_t i = 0; i < count; ++i) results[i] = Result{};

  HANDLE lc = nullptr;
  std::uint64_t defaultDtb = 0;
  if (!SnapshotRuntime(&lc, &defaultDtb) || !lc) return false;

  // Validate items and compute their parent/child tree root. Invalid items
  // (including children of invalid parents) are reported individually.
  std::vector<bool> invalid(count, false);
  std::vector<std::size_t> roots(count, 0u);
  std::vector<std::size_t> validIndices;
  validIndices.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    const Item& item = items[i];
    bool ok = IsValidItem(item);
    std::size_t root = i;
    if (ok && HasParent(item)) {
      const std::size_t parent = static_cast<std::size_t>(item.parentIndex);
      if (parent >= i || invalid[parent]) {
        ok = false;
      } else {
        root = roots[parent];
      }
    }
    if (!ok) {
      invalid[i] = true;
      results[i].status = kStatusInvalidParam;
      continue;
    }
    roots[i] = root;
    validIndices.push_back(i);
  }
  if (validIndices.empty()) return true;

  // Group whole parent/child trees into connected components so chunking can
  // never place a child in a different LcCommand batch than its parent.
  std::vector<Component> components;
  std::unordered_map<std::size_t, std::size_t> rootToComponent;
  for (const std::size_t index : validIndices) {
    const std::size_t root = roots[index];
    auto inserted = rootToComponent.emplace(root, components.size());
    if (inserted.second) components.push_back(Component{});
    Component& comp = components[inserted.first->second];
    comp.indices.push_back(index);
    comp.totalBytes += items[index].finalLength;
  }

  std::vector<std::size_t> originalToLocal(count, count);
  std::vector<Item> chunkItems;
  std::vector<Result> chunkResults;
  std::vector<std::uint8_t> request;

  std::size_t componentPos = 0u;
  while (componentPos < components.size()) {
    std::size_t chunkCount = 0u;
    std::uint64_t chunkBytes = 0u;
    std::vector<std::size_t> chunkOriginal;
    while (componentPos < components.size()) {
      const Component& comp = components[componentPos];
      if (comp.indices.size() > kMaxItems ||
          comp.totalBytes > kMaxTotalBytes) {
        MarkTransportFailure();
        return false;
      }
      if (chunkCount != 0u &&
          (chunkCount + comp.indices.size() > kMaxItems ||
           chunkBytes + comp.totalBytes > kMaxTotalBytes)) {
        break;
      }
      for (const std::size_t index : comp.indices) {
        originalToLocal[index] = chunkOriginal.size();
        chunkOriginal.push_back(index);
      }
      chunkCount += comp.indices.size();
      chunkBytes += comp.totalBytes;
      ++componentPos;
    }
    if (chunkCount == 0u) {
      MarkTransportFailure();
      return false;
    }

    chunkItems.clear();
    chunkItems.reserve(chunkCount);
    for (std::size_t local = 0u; local < chunkCount; ++local) {
      const std::size_t original = chunkOriginal[local];
      Item item = items[original];
      if (HasParent(item)) {
        const std::size_t parentOriginal =
            static_cast<std::size_t>(item.parentIndex);
        const std::size_t parentLocal = originalToLocal[parentOriginal];
        if (parentLocal >= local) {
          MarkTransportFailure();
          return false;
        }
        item.parentIndex = static_cast<std::int32_t>(parentLocal);
      } else {
        item.parentIndex = 0;
      }
      chunkItems.push_back(item);
    }
    for (const std::size_t original : chunkOriginal) {
      originalToLocal[original] = count;
    }
    if (!BuildRequest(chunkItems.data(), chunkItems.size(), defaultDtb,
                      &request)) {
      MarkTransportFailure();
      return false;
    }

    PBYTE outBuf = nullptr;
    DWORD outBytes = 0u;
    BOOL ok = FALSE;
    {
      std::lock_guard<std::mutex> commandLock(CommandLock());
      ok = LcCommand(
          lc, kLcCommandReadChain, static_cast<DWORD>(request.size()),
          request.data(), &outBuf, &outBytes);
    }
    if (!ok) {
      if (outBuf) LcMemFree(outBuf);
      MarkTransportFailure();
      return false;
    }
    chunkResults.assign(chunkCount, Result{});
    bool parsed = false;
    if (outBuf && outBytes != 0u) {
      parsed = ParseResponse(outBuf, static_cast<std::size_t>(outBytes),
                             chunkItems.data(), chunkItems.size(),
                             chunkResults.data());
    }
    if (outBuf) LcMemFree(outBuf);
    if (!parsed) {
      MarkTransportFailure();
      return false;
    }

    for (std::size_t local = 0u; local < chunkCount; ++local) {
      results[chunkOriginal[local]] = chunkResults[local];
    }
  }
  return true;
}

bool Read(Item& item, Result* result) {
  Result local{};
  if (!ReadBatch(&item, 1u, &local)) return false;
  if (result) *result = local;
  return true;
}

}  // namespace atk_chain
