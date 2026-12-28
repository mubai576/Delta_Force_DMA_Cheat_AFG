#pragma once
// ACE shadow context and key module. Call graph:
//   CollectorContext::RefreshShadowKey() ->
//   ShadowContext::Init/IsCurrent/ClearKey / ProbeDriverThreadSnapshots ->
//   VerifyYmm15Mac/SetKey
//   CollectorContext::DecodeRoot() 将 &shadow_ctx 传入 ExternalSnapshotDecoder
//   与 DecodeRootPosition。
#include <intrin.h>
#include <wmmintrin.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../../Game/Offsets.h"
#include "generated_slot_tables.hpp"
#include "shadow_signature_layout.hpp"
#include "types.hpp"

// ACE shadow 坐标密钥上下文：负责发现并校验当前密钥、驱动线程快照线索和
// 槽位变换表；为外部快照解码提供只读验证依据，不修改游戏进程状态。
namespace position_shadow {

inline std::uint32_t Ror32(std::uint32_t v, unsigned s) noexcept {
  return (v >> s) | (v << (32u - s));
}

inline std::string Sha256Hex(const std::uint8_t *data, std::size_t len) {
  static constexpr std::array<std::uint32_t, 64> k = {
      0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu,
      0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
      0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u,
      0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
      0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u,
      0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
      0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
      0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
      0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u,
      0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
      0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu,
      0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
      0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
  std::array<std::uint32_t, 8> h = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                                    0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                                    0x1f83d9abu, 0x5be0cd19u};
  std::vector<std::uint8_t> msg(data, data + len);
  msg.push_back(0x80u);
  while ((msg.size() % 64u) != 56u)
    msg.push_back(0u);
  const std::uint64_t bit_len = static_cast<std::uint64_t>(len) * 8ULL;
  for (int i = 7; i >= 0; --i) {
    msg.push_back(static_cast<std::uint8_t>((bit_len >> (i * 8)) & 0xFFu));
  }
  for (std::size_t off = 0; off < msg.size(); off += 64u) {
    std::uint32_t w[64]{};
    for (int i = 0; i < 16; ++i) {
      const std::size_t p = off + static_cast<std::size_t>(i) * 4u;
      w[i] = (std::uint32_t(msg[p]) << 24) | (std::uint32_t(msg[p + 1]) << 16) |
             (std::uint32_t(msg[p + 2]) << 8) | std::uint32_t(msg[p + 3]);
    }
    for (int i = 16; i < 64; ++i) {
      const std::uint32_t s0 =
          Ror32(w[i - 15], 7) ^ Ror32(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const std::uint32_t s1 =
          Ror32(w[i - 2], 17) ^ Ror32(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const std::uint32_t S1 = Ror32(e, 6) ^ Ror32(e, 11) ^ Ror32(e, 25);
      const std::uint32_t ch = (e & f) ^ ((~e) & g);
      const std::uint32_t temp1 = hh + S1 + ch + k[i] + w[i];
      const std::uint32_t S0 = Ror32(a, 2) ^ Ror32(a, 13) ^ Ror32(a, 22);
      const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
      const std::uint32_t temp2 = S0 + maj;
      hh = g;
      g = f;
      f = e;
      e = d + temp1;
      d = c;
      c = b;
      b = a;
      a = temp1 + temp2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
  }
  static constexpr char hex_digits[] = "0123456789abcdef";
  std::string out(64, '0');
  for (int i = 0; i < 8; ++i) {
    for (int j = 0; j < 8; ++j) {
      out[static_cast<std::size_t>(i * 8 + (7 - j))] =
          hex_digits[(h[i] >> (j * 4)) & 0xFu];
    }
  }
  return out;
}

struct BaselineBlockStatus {
  bool read_ok = false;
  bool match = false;
  std::string hex;
};

struct BaselineHashResult {
  BaselineBlockStatus crypto;
  BaselineBlockStatus pxor;
  BaselineBlockStatus core;
};

inline bool Ptr(Address p) noexcept {
  return p >= 0x10000ULL && p <= 0x7FFFFFFFFFFFULL;
}

inline std::uint64_t Rol64(std::uint64_t value, unsigned shift) noexcept {
  shift &= 63u;
  return shift ? ((value << shift) | (value >> (64u - shift))) : value;
}

inline bool AesNiSupported() noexcept {
  int info[4]{};
  __cpuid(info, 1);
  return (info[2] & (1 << 25)) != 0;
}

// Reconstructs r13 manager pointer from [region + 0x100368] (current ACE layout,
// 2026-12-25; lifted from region code at 0x14BA3 and 0x15368).
inline std::uint64_t DeobfManager(std::uint64_t enc, bool mode1) noexcept {
  if (!mode1)
    return enc ^ 0x2E08E6889B8466B2ULL;
  std::uint64_t x = enc ^ 0x2AA70C63324CB601ULL;
  x = Rol64(x, 0x18u);
  x += 0x312B1061E9AC2F35ULL;
  const std::uint32_t hi = static_cast<std::uint32_t>(x >> 32);
  const std::uint32_t e = static_cast<std::uint32_t>(
      (static_cast<std::uint32_t>(hi ^ 0x1A042482u) *
       static_cast<std::uint32_t>(hi ^ 0x1A042482u)) &
      0xFFFFFFFDu);
  x ^= static_cast<std::uint64_t>(e);
  x += 0x817470F53B42BC62ULL;
  x = Rol64(x, 0x21u);
  return x ^ 0x6E811486915D7C3AULL;
}

// 2026-12-25 handler key mixing (lifted from 0x7da29 / 0x7d260 etc.).
inline std::uint64_t SplitMix64Key(std::uint64_t descriptor,
                                   std::uint64_t salt) noexcept {
  std::uint64_t x = descriptor ^ salt;
  x ^= Rol64(x, 0xBu);
  x *= 0x27799C2B7CFCEDCBULL;
  x ^= x >> 0x1Bu;
  x *= 0x7D787217EB062ADDULL;
  x ^= x >> 0x1Eu;
  return x;
}

inline std::uint64_t Fnv1a64(std::uint64_t v) noexcept {
  std::uint64_t h = 0xCBF29CE484222325ULL;
  for (int i = 0; i < 8; ++i) {
    h ^= (v & 0xFFULL);
    h *= 0x100000001B3ULL;
    v >>= 8;
  }
  return h;
}

inline bool IsPassThroughSlot(std::uint64_t slot) noexcept {
  return slot > 0x31ULL;
}

inline std::array<std::uint8_t, 16> BlendByLength(
    const std::array<std::uint8_t, 16> &input,
    const std::array<std::uint8_t, 16> &plain, std::uint32_t len) noexcept {
  std::array<std::uint8_t, 16> out = input;
  const std::size_t n = (std::min)(static_cast<std::size_t>(len), out.size());
  std::memcpy(out.data(), plain.data(), n);
  return out;
}

inline const Bank0SlotInfo *FindBank0SlotInfo(std::uint64_t slot) noexcept {
  switch (slot) {
    case Bank0Slot0D.slot:
      return &Bank0Slot0D;
    case Bank0Slot29.slot:
      return &Bank0Slot29;
    case Bank0Slot25.slot:
      return &Bank0Slot25;
    case Bank0Slot0E.slot:
      return &Bank0Slot0E;
    default:
      return nullptr;
  }
}

class ShadowContext {
 public:
  enum class LookupStatus { Found, NotFound, ReadError };

  bool valid = false;
  Address anon_base = 0;
  Address callback_entry = 0;
  Address manager_r13 = 0;
  ShadowLayout layout{};
  std::uint64_t key_salt = 0;
  Address anchor_handle = 0;
  Address ymm15_ram_ptr = 0;
  std::uint64_t mac_tag = 0;
  std::uint32_t path1_disabled = 0;
  std::uint32_t fls_index = 0;
  std::uint32_t aes_enable = 0;
  std::uint8_t layer1_mode = 0;
  std::uint8_t layer2_mode = 0;
  bool has_key = false;
  bool key_mac_ok = false;
  const char *key_source = "none";
  const char *init_error = "not initialized";
  std::array<std::uint8_t, 16> ymm15_key{};
  std::array<std::uint64_t, CategoryCount> category_map{};
  std::array<std::array<std::uint8_t, 16>, AesConstantCount> aes_consts{};

  // 初始化影子上下文：定位回调匿名区 base、重建 r13 管理器指针、读取 MAC
  // 标签与类别映射；
  // 调用方：CollectorContext::RefreshShadowKey()（版本匹配且上下文失效时）。
  bool Init(const dfposition::Reader &reader, Address base,
            const std::array<std::uint8_t, 16> *cli_ymm15 = nullptr) {
    *this = ShadowContext{};
    if (!Ptr(base)) {
      init_error = "base invalid";
      return false;
    }

    Address callback_entry_slot = 0;
    if (!reader(base + position_current::CallbackSlotRva, &callback_entry_slot,
                sizeof(callback_entry_slot)) ||
        !Ptr(callback_entry_slot)) {
      init_error = "callback slot unreadable";
      return false;
    }
    const auto decode_manager = [](std::uint64_t enc, bool mode1) noexcept {
      return DeobfManager(enc, mode1);
    };
    layout = ShadowLayout{};
    bool have_layout = false;
    if (callback_entry_slot > layout.callback_entry_offset) {
      const Address hardcoded_anon = callback_entry_slot - layout.callback_entry_offset;
      if (Ptr(hardcoded_anon) &&
          layout_scan::ValidateLayout(reader, hardcoded_anon, layout,
                                      decode_manager)) {
        anon_base = hardcoded_anon;
        have_layout = true;
      }
    }
    if (!have_layout) {
      ShadowLayout signature_layout;
      Address signature_anon = 0;
      if (!layout_scan::ResolveBySignature(reader, base, callback_entry_slot,
                                           decode_manager, signature_layout,
                                           signature_anon)) {
        init_error = "shadow layout not found (hardcoded + signature)";
        return false;
      }
      layout = signature_layout;
      anon_base = signature_anon;
    }

    this->callback_entry = anon_base + layout.callback_entry_offset;
    std::uint64_t encoded_r13 = 0;
    if (!reader(anon_base + layout.layer1_mode_offset, &layer1_mode,
                sizeof(layer1_mode)) ||
        !reader(anon_base + layout.layer2_mode_offset, &layer2_mode,
                sizeof(layer2_mode)) ||
        !reader(anon_base + layout.aes_enable_offset, &aes_enable,
                sizeof(aes_enable)) ||
        !reader(anon_base + layout.path1_disabled_offset, &path1_disabled,
                sizeof(path1_disabled)) ||
        !reader(anon_base + layout.fls_index_offset, &fls_index,
                sizeof(fls_index)) ||
        !reader(anon_base + layout.anchor_thread_handle_offset, &anchor_handle,
                sizeof(anchor_handle)) ||
        !reader(anon_base + layout.ymm15_ram_ptr_offset, &ymm15_ram_ptr,
                sizeof(ymm15_ram_ptr)) ||
        !reader(anon_base + layout.ymm15_mac_tag_offset, &mac_tag,
                sizeof(mac_tag)) ||
        !reader(anon_base + layout.encoded_manager_offset, &encoded_r13,
                sizeof(encoded_r13))) {
      init_error = "shadow context fields unreadable";
      return false;
    }

    manager_r13 = DeobfManager(encoded_r13, layer2_mode == 1);
    if (!Ptr(manager_r13) ||
        !reader(manager_r13 + ManagerKeySaltOffset, &key_salt,
                sizeof(key_salt)) ||
        !reader(anon_base + layout.category_slot_map_offset,
                category_map.data(),
                category_map.size() * sizeof(std::uint64_t)) ||
        !reader(anon_base + layout.aes_constants_offset, aes_consts.data(),
                aes_consts.size() * 16)) {
      init_error = "manager/salt/maps unreadable";
      return false;
    }

    if (cli_ymm15) {
      SetKey(*cli_ymm15, "cli");
    } else if (Ptr(ymm15_ram_ptr) &&
               reader(ymm15_ram_ptr, ymm15_key.data(), ymm15_key.size())) {
      SetKey(ymm15_key, "ram");
    }
    valid = true;
    if (!IsCurrent(reader, base)) {
      valid = false;
      ClearKey();
      init_error = "generation changed right after init";
      return false;
    }
    init_error = "ok";
    return true;
  }

  // 清空已验证密钥（ACE 密钥代际变化时调用），保留结构上下文等待重新探测。
  void ClearKey() noexcept {
    ymm15_key.fill(0);
    has_key = false;
    key_mac_ok = false;
    key_source = "none";
  }

  // 检查当前影子上下文/密钥代际是否仍与进程内存一致；
  // 调用方：CollectorContext::RefreshShadowKey()、DecodeRoot()、ProbeDriverThreadSnapshots()。
  bool IsCurrent(const dfposition::Reader &reader, Address base) const {
    if (!valid)
      return false;
    Address callback = 0, anchor = 0;
    std::uint64_t mac = 0;
    const Address callback_addr = base + position_current::CallbackSlotRva;
    const Address anchor_addr = anon_base + layout.anchor_thread_handle_offset;
    const Address mac_addr = anon_base + layout.ymm15_mac_tag_offset;
    // These three fields live in two blocks; fetch both in one scatter batch
    // instead of two sequential round trips (called once per decoded component
    // when the ACE shadow route is active).
    if (reader.prefetch) {
      const dfposition::ReadSpan spans[3] = {
          {callback_addr, sizeof(callback)},
          {anchor_addr, sizeof(anchor)},
          {mac_addr, sizeof(mac)}};
      reader.prefetch(spans, 3);
    }
    return reader(callback_addr, &callback, sizeof(callback)) &&
           callback == anon_base + layout.callback_entry_offset &&
           reader(anchor_addr, &anchor, sizeof(anchor)) &&
           reader(mac_addr, &mac, sizeof(mac)) &&
           anchor == anchor_handle && mac == mac_tag;
  }

  // Set a MAC-verified YMM15_hi key and its source (ram/driver-xstate/...);
  // caller: ShadowContext::Init(), ProbeDriverThreadSnapshots().
  void SetKey(const std::array<std::uint8_t, 16> &key,
              const char *source) noexcept {
    ymm15_key = key;
    has_key = true;
    key_source = source ? source : "external";
    key_mac_ok = AesNiSupported() ? VerifyYmm15Mac(ymm15_key) : false;
  }

  // 校验 crypto/pxor/core 三个代码基线块的
  // SHA-256，用于启动时诊断版本是否漂移； 调用方：Traverse() 初始化打印 ACE
  // baseline。
  BaselineHashResult CheckBaselineHashes(const dfposition::Reader &reader) const {
    BaselineHashResult res{};
    if (!valid)
      return res;
    const auto check = [&](Address offset, std::size_t size,
                           const char *expected) {
      BaselineBlockStatus st{};
      std::vector<std::uint8_t> buf(size);
      if (reader(anon_base + offset, buf.data(), buf.size())) {
        st.read_ok = true;
        st.hex = Sha256Hex(buf.data(), buf.size());
        st.match = (st.hex == expected);
      }
      return st;
    };
    res.crypto = check(
        layout.aes_constants_offset, 0x380u,
        "b675ece84315a2a36a4135b9aee5625f238782c46ea1e1a30f47f54d6e4744de");
    res.pxor = check(
        PxorTableOffset, 0x290u,
        "11f05fc59b550c064e3ba9ab6f668e0c53395de66d86c676559b4dcdf81e03cc");
    res.core = check(
        0xD8000ULL, 0x2000u,
        "2a2166ff6548beba78870a6c6b508299f66e6d174c44d54d6c10a4ccf34265c4");
    return res;
  }

  // Reconstructs 0x94FDB17C60 4-round AES-NI MAC check over YMM15_hi vs
  // [anon_base + 0xF2308].
  // Verify a candidate YMM15_hi key's MAC tag against the shadow context;
  // caller: ShadowContext::Init() (via SetKey), ProbeDriverThreadSnapshots().
  bool VerifyYmm15Mac(const std::array<std::uint8_t, 16> &key) const noexcept {
    if (!AesNiSupported())
      return false;
    std::uint32_t d[4]{};
    std::memcpy(d, key.data(), sizeof(d));
    if ((d[0] | d[1] | d[2] | d[3]) == 0u)
      return false;
    if (d[0] == 0xFFFFFFFFU && d[1] == 0xFFFFFFFFU && d[2] == 0xFFFFFFFFU &&
        d[3] == 0xFFFFFFFFU) {
      return false;
    }
    const auto load = [](const std::array<std::uint8_t, 16> &src) noexcept {
      return _mm_loadu_si128(reinterpret_cast<const __m128i *>(src.data()));
    };
    const auto mix_lane = [&](std::uint32_t dw, std::size_t c0,
                              std::size_t c1) noexcept {
      __m128i x = _mm_set1_epi32(static_cast<int>(dw));
      x = _mm_xor_si128(x, load(aes_consts[c0]));
      return _mm_aesenc_si128(x, load(aes_consts[c1]));
    };

    __m128i state = mix_lane(d[0], 1, 2);
    state = _mm_xor_si128(state, load(aes_consts[43]));
    state = _mm_aesenc_si128(state, mix_lane(d[1], 4, 5));
    state = _mm_aesenc_si128(state, mix_lane(d[2], 7, 8));
    state = _mm_aesenc_si128(state, mix_lane(d[3], 10, 11));
    state = _mm_xor_si128(state, load(aes_consts[44]));
    state = _mm_aesenc_si128(state, load(aes_consts[45]));

    std::uint64_t out[2]{};
    _mm_storeu_si128(reinterpret_cast<__m128i *>(out), state);
    return (out[0] ^ out[1]) == mac_tag;
  }

  // Reconstructs 0x94FDB18543 10-round AES-NI Layer-1 decryption.
  std::array<std::uint8_t, 16> AesNiLayer1Decrypt(
      const std::array<std::uint8_t, 16> &ct) const noexcept {
    std::array<std::uint8_t, 16> out{};
    if (!AesNiSupported())
      return out;
    std::uint32_t d[4]{};
    std::memcpy(d, ymm15_key.data(), sizeof(d));
    const auto load = [](const std::array<std::uint8_t, 16> &src) noexcept {
      return _mm_loadu_si128(reinterpret_cast<const __m128i *>(src.data()));
    };
    const auto derive_enc = [&](std::uint32_t dw, std::size_t c0,
                                std::size_t c1, std::size_t c2) noexcept {
      __m128i x = _mm_set1_epi32(static_cast<int>(dw));
      x = _mm_xor_si128(x, load(aes_consts[c0]));
      x = _mm_aesenc_si128(x, load(aes_consts[c1]));
      return _mm_aesenc_si128(x, load(aes_consts[c2]));
    };
    const auto derive_last = [&](std::uint32_t dw, std::size_t c0,
                                 std::size_t c1, std::size_t c2) noexcept {
      __m128i x = _mm_set1_epi32(static_cast<int>(dw));
      x = _mm_xor_si128(x, load(aes_consts[c0]));
      x = _mm_aesenc_si128(x, load(aes_consts[c1]));
      return _mm_aesenclast_si128(x, load(aes_consts[c2]));
    };

    __m128i s = load(ct);
    s = _mm_xor_si128(s, derive_enc(d[2], 31, 32, 33));
    s = _mm_aesdec_si128(s, derive_last(d[1], 28, 29, 42));
    s = _mm_aesdec_si128(s, derive_last(d[0], 25, 26, 41));
    s = _mm_aesdec_si128(s, derive_last(d[3], 22, 23, 40));
    s = _mm_aesdec_si128(s, derive_last(d[2], 19, 20, 39));
    s = _mm_aesdec_si128(s, derive_last(d[1], 16, 17, 38));
    s = _mm_aesdec_si128(s, derive_last(d[0], 13, 14, 37));
    s = _mm_aesdec_si128(s, derive_last(d[3], 10, 11, 36));
    s = _mm_aesdec_si128(s, derive_last(d[2], 7, 8, 35));
    s = _mm_aesdec_si128(s, derive_last(d[1], 4, 5, 34));
    s = _mm_aesdeclast_si128(s, derive_enc(d[0], 1, 2, 3));
    s = _mm_xor_si128(s, load(aes_consts[0]));
    _mm_storeu_si128(reinterpret_cast<__m128i *>(out.data()), s);
    return out;
  }

  // Generic ACE shadow slot block transform: layer-1 AES-NI with YMM15_hi,
  // then the slot-specific ARX/pxor lifted from the live callback code.
  bool DecodeSlotBlock(std::uint32_t slot,
                       const std::array<std::uint8_t, 16> &input,
                       std::array<std::uint8_t, 16> &output) const noexcept {
    if (!has_key || !key_mac_ok || !AesNiSupported())
      return false;
    const auto layer1 = AesNiLayer1Decrypt(input);
    return dfposition::slots::ApplySlotArx(slot, layer1.data(), output.data());
  }

  bool ReadSlotValue(const dfposition::Reader &reader, std::uint32_t slot,
                     Address map_addr, std::uint64_t index,
                     std::array<std::uint8_t, 16> &out) const {
    const auto *info = dfposition::slots::FindSlotInfo(slot);
    if (!info || !Ptr(map_addr))
      return false;
    std::uint64_t cap = 0;
    if (!reader(map_addr, &cap, sizeof(cap)) || index >= cap)
      return false;
    bool found_seg = false;
    std::uint32_t chunk = 0, local = 0;
    for (std::uint32_t i = 0; i < info->seg_count; ++i) {
      const auto &seg = dfposition::slots::kSlotSegments[info->seg_begin + i];
      if (index >= seg.start && index - seg.start < seg.count) {
        if (seg.stride == 0)
          break;
        const std::uint64_t local64 =
            seg.local0 +
            (index - seg.start) * static_cast<std::uint64_t>(seg.stride);
        if (local64 > UINT32_MAX)
          break;
        chunk = seg.chunk;
        local = static_cast<std::uint32_t>(local64);
        found_seg = true;
        break;
      }
    }
    if (!found_seg)
      return false;
    std::array<std::uint8_t, 16> enc_chunk{}, dec_chunk{};
    if (!reader(map_addr + 0x50ULL + static_cast<std::uint64_t>(chunk) * 16,
                enc_chunk.data(), enc_chunk.size()))
      return false;
    if (!DecodeSlotBlock(slot, enc_chunk, dec_chunk))
      return false;
    std::uint64_t base = 0;
    std::memcpy(&base, dec_chunk.data(), 8);
    if (!Ptr(base) || (base & 0xFu) != 0)
      return false;
    const auto value_addr = base + static_cast<std::uint64_t>(local) * 16;
    if (value_addr < base || !Ptr(value_addr))
      return false;
    return reader(value_addr, out.data(), out.size());
  }

  // Reconstructs 0x94FDA5DE30 segment-base deobfuscator.
  bool DeobfSegmentBase1DE30(const std::array<std::uint8_t, 16> &enc_hdr,
                             const dfposition::Reader &reader,
                             std::array<std::uint8_t, 16> &out) const {
    std::uint64_t lo = 0, hi = 0;
    std::memcpy(&lo, enc_hdr.data(), 8);
    std::memcpy(&hi, enc_hdr.data() + 8, 8);
    if ((lo | hi) == 0ULL) {
      out.fill(0);
      return true;
    }
    std::array<std::uint8_t, 16> layer1{};
    if (layer1_mode == 1 && aes_enable != 0) {
      if (!has_key || !key_mac_ok)
        return false;
      layer1 = AesNiLayer1Decrypt(enc_hdr);
    } else {
      std::array<std::uint8_t, 16> cold_xor{};
      if (!reader(anon_base + SegDeobf1DE30ColdXorOffset, cold_xor.data(),
                  cold_xor.size())) {
        return false;
      }
      for (std::size_t i = 0; i < 16; ++i)
        layer1[i] = enc_hdr[i] ^ cold_xor[i];
    }
    std::memcpy(&lo, layer1.data(), 8);
    std::memcpy(&hi, layer1.data() + 8, 8);
    if (layer2_mode == 1) {
      const auto arx = [](std::uint64_t x) noexcept {
        x = Rol64(x ^ 0x7E465204A22B3947ULL, 0x31u) + 0xB5112112EAA21C1BULL;
        return Rol64(x, 0x35u) ^ 0x61EBFE9F7C62FD5EULL;
      };
      lo = arx(lo);
      hi = arx(hi);
    } else {
      lo ^= 0xB1C8EFFF6A685984ULL;
      hi ^= 0xB57B0AD87155A53EULL;
    }
    std::memcpy(out.data(), &lo, 8);
    std::memcpy(out.data() + 8, &hi, 8);
    return true;
  }

  static bool DecodeBank0SlotLayer2(
      std::uint64_t slot, std::array<std::uint8_t, 16> &block,
      const std::array<std::uint8_t, 16> &pxor_const) noexcept {
    std::uint64_t lo = 0, hi = 0, px_lo = 0, px_hi = 0;
    std::memcpy(&lo, block.data(), 8);
    std::memcpy(&hi, block.data() + 8, 8);
    std::memcpy(&px_lo, pxor_const.data(), 8);
    std::memcpy(&px_hi, pxor_const.data() + 8, 8);

    switch (slot) {
      case Bank0Slot0D.slot: {
        const auto f = [](std::uint64_t x) noexcept {
          x ^= 0x3877B2CAFC0BF219ULL;
          x += 0x018667347EF5A9BBULL;
          x ^= 0x305D6992ULL;
          x += 0xA65C17641772F927ULL;
          return Rol64(x, 0x2Au);
        };
        lo = f(lo) ^ px_lo;
        hi = f(hi) ^ px_hi;
        break;
      }
      case Bank0Slot29.slot: {
        const auto step1 = [](std::uint64_t x) noexcept {
          return Rol64(x ^ 0xA96BD97139495114ULL, 7u) + 0x8EBF14B94B41B96FULL;
        };
        const auto mix_lo32 = [](std::uint64_t v) noexcept {
          const std::uint32_t hi_masked =
              static_cast<std::uint32_t>(v >> 32) & 0x87221183U;
          const std::uint32_t lo_mixed =
              static_cast<std::uint32_t>(v) ^ hi_masked;
          return (v & 0xFFFFFFFF00000000ULL) | lo_mixed;
        };
        std::uint64_t rax = mix_lo32(step1(lo)) ^ 0x7BDDFFFDULL;
        std::uint64_t rdx = mix_lo32(step1(hi)) ^ 0xFBFDEE7FULL;
        rax = Rol64(rax + 0x76AB6A38FD20A1F2ULL, 0x1Eu);
        rdx = Rol64(rdx + 0x76AB6A38FD20A1F2ULL, 0x1Eu);
        // Slot 0x29 swaps lo/hi 64-bit lanes before the trailing pxor.
        lo = rdx ^ px_lo;
        hi = rax ^ px_hi;
        break;
      }
      case Bank0Slot25.slot: {
        const auto f = [](std::uint64_t x) noexcept {
          x = Rol64(x ^ 0x2248EBE36D5B5272ULL, 2u) + 0x85AB23D5126BBD4BULL;
          x ^= 0xF19E1F29ULL;
          x += 0x154817AF0FCA1F53ULL;
          return Rol64(x, 6u);
        };
        lo = f(lo) ^ px_lo;
        hi = f(hi) ^ px_hi;
        break;
      }
      case Bank0Slot0E.slot: {
        const auto f = [](std::uint64_t x) noexcept {
          x = Rol64(x ^ 0xECEFCF0119DB3B09ULL, 0x2Du) + 0x415813EE634F93DEULL;
          return Rol64(x, 0x1Au);
        };
        lo = f(lo) ^ px_lo;
        hi = f(hi) ^ px_hi;
        break;
      }
      default:
        return false;
    }

    std::memcpy(block.data(), &lo, 8);
    std::memcpy(block.data() + 8, &hi, 8);
    return true;
  }

  std::uint64_t LookupCategorySlot(std::uint32_t category_id) const noexcept {
    if (category_id < CategoryMin || category_id > CategoryMax)
      return 0x32ULL;
    return category_map[category_id - CategoryMin];
  }

  LookupStatus FindInShadowMap(const dfposition::Reader &reader, Address map_addr,
                               Address key_array_offset,
                               std::uint64_t target_key,
                               std::uint64_t &out_index) const {
    out_index = 0;
    if (!Ptr(map_addr))
      return LookupStatus::ReadError;
    std::uint64_t cap = 0, empty_sentinel = 0, mask = 0;
    if (!reader(map_addr + 0x00ULL, &cap, sizeof(cap)) ||
        !reader(map_addr + 0x10ULL, &empty_sentinel, sizeof(empty_sentinel)) ||
        !reader(map_addr + 0x28ULL, &mask, sizeof(mask)) || cap == 0 ||
        cap > (1ULL << 22)) {
      return LookupStatus::ReadError;
    }
    const std::uint64_t hash = Fnv1a64(target_key);
    std::uint64_t idx = (hash & mask);
    if (idx >= cap)
      idx = hash % cap;

    std::uint64_t probe_key = 0;
    if (!reader(map_addr + key_array_offset + idx * 8ULL, &probe_key,
                sizeof(probe_key))) {
      return LookupStatus::ReadError;
    }
    if (probe_key == target_key) {
      out_index = idx;
      return LookupStatus::Found;
    }
    if (probe_key == empty_sentinel)
      return LookupStatus::NotFound;

    const std::uint64_t max_probes = (std::min)(cap, 4096ULL);
    for (std::uint64_t step = 1; step < max_probes; ++step) {
      ++idx;
      if (idx >= cap)
        idx -= cap;
      if (!reader(map_addr + key_array_offset + idx * 8ULL, &probe_key,
                  sizeof(probe_key))) {
        return LookupStatus::ReadError;
      }
      if (probe_key == target_key) {
        out_index = idx;
        return LookupStatus::Found;
      }
      if (probe_key == empty_sentinel)
        return LookupStatus::NotFound;
    }
    return LookupStatus::NotFound;
  }

  bool TryHandleCallback(const dfposition::Reader &reader,
                         const std::array<std::uint8_t, 0x28> &record,
                         const std::array<std::uint8_t, 16> &input,
                         std::array<std::uint8_t, 16> &out_value,
                         bool &out_transformed, const char *&out_reason,
                         std::uint32_t *out_category = nullptr,
                         std::uint64_t *out_slot = nullptr) const {
    out_transformed = false;
    std::uint32_t category_id = 0;
    std::uint64_t descriptor = 0;
    std::uint16_t rec_len = 0;
    std::memcpy(&rec_len, record.data() + 0x08, sizeof(rec_len));
    std::memcpy(&category_id, record.data() + 0x10, sizeof(category_id));
    std::memcpy(&descriptor, record.data() + 0x18, sizeof(descriptor));
    if (out_category)
      *out_category = category_id;
    if (out_slot)
      *out_slot = UINT64_MAX;

    if (record[0x0D] == 0) {
      if (valid && out_slot)
        *out_slot = LookupCategorySlot(category_id);
      out_value = input;
      out_reason = "ace-shadow-record0d-inactive";
      return true;
    }
    if (!valid) {
      out_reason = "ace shadow context unavailable";
      return false;
    }
    const std::uint64_t slot = LookupCategorySlot(category_id);
    if (out_slot)
      *out_slot = slot;
    const auto *info =
        dfposition::slots::FindSlotInfo(static_cast<std::uint32_t>(slot));
    if (!info) {
      out_value = input;
      out_reason = "ace-shadow-slot-passthrough";
      return true;
    }
    {
      Address map_addr = 0;
      if (!reader(manager_r13 + info->map_off, &map_addr, sizeof(map_addr))) {
        out_reason = "ace shadow map unreadable";
        return false;
      }
      if (map_addr == 0) {
        out_value = input;
        out_reason = "ace-shadow-map-empty";
        return true;
      }
      std::uint64_t entry_idx = 0;
      const auto status =
          FindInShadowMap(reader, map_addr, info->key_off,
                          SplitMix64Key(descriptor, key_salt), entry_idx);
      if (status == LookupStatus::ReadError) {
        out_reason = "ace shadow map lookup unreadable";
        return false;
      }
      if (status == LookupStatus::NotFound) {
        out_value = input;
        out_reason = "ace-shadow-key-not-found";
        return true;
      }
      if (!has_key) {
        out_reason = "ace shadow hit: missing --ymm15 key";
        return false;
      }
      if (!key_mac_ok) {
        out_reason = "ace shadow hit: --ymm15 MAC mismatch";
        return false;
      }
      std::array<std::uint8_t, 16> raw{};
      if (!ReadSlotValue(reader, static_cast<std::uint32_t>(slot), map_addr,
                         entry_idx, raw)) {
        out_reason = "ace shadow slot value unreadable";
        return false;
      }
      std::array<std::uint8_t, 16> plain{};
      bool any = false;
      for (std::uint8_t b : raw)
        any = any || b != 0;
      if (any &&
          !DecodeSlotBlock(static_cast<std::uint32_t>(slot), raw, plain)) {
        out_reason = "ace shadow slot value decode failed";
        return false;
      }
      out_value = input;
      const std::size_t n =
          (std::min)(static_cast<std::size_t>(rec_len), out_value.size());
      std::memcpy(out_value.data(), plain.data(), n);
      out_transformed =
          std::memcmp(out_value.data(), input.data(), out_value.size()) != 0;
      out_reason = dfposition::slots::kSlotReasons[slot < 0x32 ? slot : 0]
                       ? dfposition::slots::kSlotReasons[slot]
                       : "ace-shadow-slot-decoded";
      return true;
    }
  }
};

}  // namespace position_shadow
