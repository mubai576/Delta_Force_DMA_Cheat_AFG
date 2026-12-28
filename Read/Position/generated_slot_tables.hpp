/* Auto-generated from live anon callback transform code (2026-12-25). */
// 自动生成的 Position 槽位变换表，请勿手工调整算法或常量。
#pragma once
#include <cstdint>
#include <cstring>
namespace dfposition::slots {
static inline uint64_t SlotRol64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v << n) | (v >> (64u - n))) : v; }
static inline uint64_t SlotRor64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v >> n) | (v << (64u - n))) : v; }
static inline uint32_t SlotRol32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v << n) | (v >> (32u - n))) : v; }
static inline uint32_t SlotRor32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v >> n) | (v << (32u - n))) : v; }
static inline void Slot00_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x9ae6aee5710a963dULL;
    r10 = r10 ^ r8;
    r9 = 0x8181138714df5148ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x00000000381f2728ULL;
    rsi = 0xdf8503927e3eed2aULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 56u);
    rdi = 0xcb6ad19dd9c31fdeULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x00000000381f2728ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 56u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot01_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xe3b37ee3af566cbbULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 5u);
    r9 = 0x0a56ebed9b32ada2ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000058440011ULL;
    r11 = 0xb28e9b26fafaef23ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 45u);
    rsi = 0xb17b4750c8d8d4f3ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 5u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000058440011ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot02_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x6ee69dc13abe9221ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 32u);
    r9 = 0x16dfafca9b15287fULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 54u);
    r11 = 0xbb8e0ef8bce396ceULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 54u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot03_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x90e834423f6f1816ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 19u);
    r9 = 0x5e4937fdeb3ed3b8ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 46u);
    r11 = 0xab018428b8b1e05fULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 19u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 46u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot04_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xce0e1bf21e5e7148ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 16u);
    r9 = 0xa11adf7357161a8eULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 31;
    r11 = (uint32_t)((uint32_t)r11 & 0xfffffffeU);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000b2a3680ULL;
    rsi = 0x584bea5c5005eee0ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 23u);
    rdi = 0xc37d5e90c96ffdacULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 16u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 31;
    r8 = (uint32_t)((uint32_t)r8 & 0xfffffffeU);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    r8 = 0x000000009d0c86c4ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 23u);
    r8 = r8 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot05_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc741a89f22f101c6ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 31u);
    r9 = 0x3f6b65954accc6d3ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000f6b13a2ULL;
    rsi = 0xe5391da35a1805a7ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 58u);
    rdi = 0xbcd4046eae96c0c6ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 31u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000000486fe33ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot06_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xe47c9605efed068eULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 19u);
    r9 = 0x27f5f5a8618692caULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000014204480ULL;
    r11 = 0x2a8b27336e3e6598ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 11u);
    rsi = 0xa010bc1ceffa8d18ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 19u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000014204480ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 11u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot07_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xce5e2fd09b1e1911ULL;
    r8 = r8 ^ r9;
    r8 = SlotRor64(r8, 1u);
    r11 = 0xff5c1dc6be65b8c5ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = r8 & 0x00000000ffffffffULL;
    rsi = rsi ^ r10;
    rdi = 0xffffffff00000000ULL;
    r8 = r8 & rdi;
    r8 = r8 | rsi;
    r10 = 0x00000000d172aeeaULL;
    r10 = r10 ^ r8;
    r8 = 0xf384b27798fa2bc5ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 61u);
    rsi = 0x29f9b38326e0a081ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRor64(rcx, 1u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x00000000737d8654ULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot08_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x923fc8964bf40c2eULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 34u);
    r9 = 0x0021c643a7116327ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 47u);
    r11 = 0xa636000ad58f2d78ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 34u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 47u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot09_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xc0b834699aebc2c4ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 12u);
    r11 = 0x182d66f2caad02feULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x1d8754e8U);
    r10 = (uint32_t)((uint32_t)r10 + 0x236e1090U);
    r10 = r10 ^ r8;
    r8 = 0x7ace4e65697ee8c0ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 31u);
    rsi = 0x53c9d4fd4d3d311cULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 12u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x3d6bcc10U);
    r9 = (uint32_t)((uint32_t)r9 + 0x236e1090U);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 31u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot0A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x6734b1c708553f2fULL;
    r10 = r10 ^ r8;
    r9 = 0x42cb4ce8cf1c6952ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 17u);
    r11 = 0x086449d41dff5299ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 17u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0xebfe83d829eb897bULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 47u);
    rdi = 0xde54df6aaa437febULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000033U);
    r11 = 0xe38853892993df80ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRor64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x8a9c274bc61d2314ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 35u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 47u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000035U);
    r11 = SlotRor64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0xff0ac33fdda83c7fULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 35u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x671f5fbe2ca335ecULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 46u);
    r9 = 0xb4897150ab1a171cULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 22u);
    r11 = 0xda33ebd1a2752ce4ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 46u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 22u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xf54c5248d5f066c7ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 8u);
    r9 = 0x90b8563c824e7f9cULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x2ced7e51U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000cec2801ULL;
    rsi = 0x69c29e5e56ea5406ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 27u);
    rdi = 0x7adf5d64eedb6a8dULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 8u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x2ced7e51U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000000cec2801ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 27u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    constexpr uint64_t K1 = 0x0c79f2caae91a5a2ULL;
    constexpr uint64_t K2 = 0x4d2a4f3f73c37473ULL;
    constexpr uint64_t K3 = 0xff700180c50a018cULL;
    constexpr uint64_t K4 = 0x42d12b60a103a5a7ULL;
    uint64_t r8 = SlotRol64(lo ^ K1, 0x26u) + K2;
    uint64_t r10 = SlotRol64(hi ^ K1, 0x26u) + K2;
    const uint64_t r8_full = r8;
    const uint64_t r10_full = r10;
    uint64_t r9 = r10 >> 0x20;
    r8 >>= 0x20;
    r9 = SlotRol64(r9, static_cast<unsigned>(r9 & 0xffu));
    r8 = SlotRol64(r8, static_cast<unsigned>(r8 & 0xffu));
    const uint64_t olo = (r8_full ^ (r8 & 0xffffffffULL)) + K3;
    const uint64_t ohi = (r10_full ^ (r9 & 0xffffffffULL)) + K3;
    outLo = olo ^ K4;
    outHi = ohi ^ K4;
}
static inline void Slot0F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x9e71a01802cd7fd0ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 23u);
    r11 = 0x2f52c09774f304c0ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x009d2c7eU);
    rsi = 0x00000000d4159d80ULL;
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0xe6a7e6de34377620ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 58u);
    rdi = 0xc637fec955c6231fULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 23u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x001387b6U);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 58u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot10_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x5af9485ee180ff57ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 47u);
    r11 = 0x5ee8937867df89b0ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = 0x000000009117cfd1ULL;
    r10 = (uint32_t)((uint32_t)r10 ^ (uint32_t)rsi);
    r10 = (uint32_t)((uint32_t)r10 * 0x371db825U);
    r10 = r10 ^ r8;
    r8 = 0x47082ac3e9aeb8f4ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 18u);
    rdi = 0xba8dadcd3935ad21ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 47u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)rsi);
    r9 = (uint32_t)((uint32_t)r9 * 0x371db825U);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 18u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot11_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x3b0407d057b0c98bULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 45u);
    r9 = 0xda8afd75177c018dULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0xf4189dd9U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000002fffffffULL;
    rsi = 0xa1f2efeeb87fc50bULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 41u);
    rdi = 0xcfaacc54379469bbULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xf4189dd9U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    r8 = 0x00000000afffffbfULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 41u);
    r8 = r8 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot12_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xecfe802c11c8b0baULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 16u);
    r11 = 0xa0c34018c9fe4598ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    rdi = 0x00000000ab5bd274ULL;
    r10 = (rdi + 0x0000000007788a69ULL) & 0xffffffffffffffffULL;
    r10 = r10 ^ r8;
    r8 = 0x73c7b98df5f392cfULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 29u);
    rbx = 0xcb917e20ffbd5a25ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 16u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ rdi;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 29u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot13_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    const auto f = [](uint64_t x) noexcept {
        x = SlotRol64(x ^ 0xa992eedf40cbd9f4ULL, 0x1fu);
        x += 0x3f3939edcc7ac23fULL;
        x ^= 0x00000000a7c919bdULL;
        x += 0xfd4f42e4fed1e337ULL;
        return x ^ 0x4405535a14db07e8ULL;
    };
    outLo = f(lo);
    outHi = f(hi);
}
static inline void Slot14_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x01beceda6bbf9de9ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 5u);
    r9 = 0x0acdf5c703ac78e6ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x00000000a7dad99fULL;
    r10 = r10 ^ rsi;
    rdi = 0xb1e0ed0d34f253f5ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 45u);
    rbx = 0x98202e90eec5c6dfULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 5u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot15_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xcc3ef2a8bbb5284fULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 34u);
    r9 = 0x45263988ab3f9f6eULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0xf66bc0d9U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x00000000762b00c9ULL;
    rsi = 0x09a8334de4dcf4e3ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 3u);
    rdi = 0xf4a4b9c61cca496cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 34u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xf66bc0d9U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x00000000762b00c9ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 3u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot16_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x17fbed2b7277af9cULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 5u);
    r9 = 0x0b1780e92222ce5bULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000050e1b08aULL;
    r11 = 0xe36de8776bdef2d6ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 57u);
    rsi = 0x13927bf112492df7ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 5u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000050e1b08aULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 57u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot17_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xaebab8765f99cd54ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 15u);
    r9 = 0x1edcd7bfcf85a01aULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x0000000099892e65ULL;
    r10 = r10 ^ rsi;
    rdi = 0xec0d6f78a1c49663ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 60u);
    rbx = 0x88bb12022b5b7a9aULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 15u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 60u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot18_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x2f5915e34a5bc283ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 44u);
    r11 = 0x594108d9a16ca818ULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x57922f55U);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x00000000ffefffebULL;
    r10 = r10 ^ r8;
    rdi = 0x4f71d5631832bca3ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 20u);
    rbx = 0xa66c7f65e09e382dULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 44u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0x57922f55U);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x00000000000fff10ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 20u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot19_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc942c9920ea2612eULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 39u);
    r9 = 0xcfdfa0649d596e49ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000003dab251dULL;
    rsi = 0xa632f5a4dead0cffULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 42u);
    rdi = 0x3288b0fd2ede8f46ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000003dab251dULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 42u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xdac5a28a324f4c34ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 5u);
    r11 = 0x0a631c286dc15aefULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xd7dfe3beU);
    r10 = (uint32_t)((uint32_t)r10 + 0x41c3cdb7U);
    r10 = r10 ^ r8;
    r8 = 0x380c97542089993eULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 15u);
    rsi = 0x3b8aed7e7a74ec26ULL;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 5u);
    r10 = r10 ^ rsi;
    rcx = rcx + r11;
    r11 = rcx & 0xffffffffffffffffULL;
    r11 >>= 32;
    r9 = 0x00000000d7c6dfc9ULL;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)r11);
    r9 = (uint32_t)((uint32_t)r9 + 0x41c3cdb7U);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 15u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot1B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xa680958129acbc9fULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 44u);
    r11 = 0x58425cd876cd36bcULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xe34268ddU);
    rsi = 0x00000000ace9ef78ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x718ad5ee7c0f4524ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 29u);
    rdi = 0x860074d6185c553fULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 44u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0xe34268ddU);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 29u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot1C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xebe84f93633b0f9bULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 2u);
    r9 = 0x05b3502d651ccbfeULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000006c0a1824ULL;
    r11 = 0xe3f484d5f26cc50bULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 57u);
    rsi = 0x276d73f65eb86073ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 2u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000006c0a1824ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 57u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x646a68f2431ec1d7ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 45u);
    rdi = 0xdb1397741545cffaULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000037U);
    r11 = 0x2f39eb5dcca5db06ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRol64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x714dc20aec790522ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 29u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 45u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000002bU);
    r11 = SlotRol64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0xcb9e8095efb7336aULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 29u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    r11 = 0xff22ecfc3f00f9d4ULL;
    r9 = r9 ^ r11;
    r9 = SlotRol64(r9, 34u);
    rsi = 0xc4573c620a685b42ULL;
    r9 = r9 + rsi;
    r10 = r9 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rcx = 0x00000000baa87399ULL;
    rcx = rcx ^ r10;
    rcx = SlotRor64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0xe77914a7148f0ab5ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 58u);
    r8 = r8 ^ r11;
    r8 = SlotRol64(r8, 34u);
    r8 = r8 + rsi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ 0x000000001e6d91d6ULL;
    rcx = SlotRor64(rcx, (unsigned)(rcx & 0xffu));
    r11 = 0x69b4177cdc2c47eeULL;
    r10 = r10 ^ r11;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xb2248cc742748c0dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 38u);
    r9 = 0x4c0e19c4c34a0d44ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000004084a144ULL;
    r11 = 0x47ca7af1d4377463ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 18u);
    rsi = 0x16569e91ca3f6108ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 38u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000004084a144ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 18u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot20_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xd7d886fa67957b14ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 15u);
    r11 = 0x1e5ff565b0c2fe00ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x66e7e7fdU);
    rsi = 0x000000009072757eULL;
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x12cb83693ba58deaULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 5u);
    rdi = 0x277372b2f41da36cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 15u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x66b7f7f6U);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 5u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot21_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x79e00f997a8f8543ULL;
    r10 = r10 ^ r8;
    r9 = 0x00a37cdec70d4f58ULL;
    r10 = r10 + r9;
    r11 = 0x00000000bff5ffeeULL;
    r10 = r10 ^ r11;
    rsi = 0xc90ab613c62dbf73ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 51u);
    rdi = 0x9bf4cb2074586590ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 51u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot22_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xf3ed88e97e4508c5ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 58u);
    r9 = 0xf4b739f8019e2742ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x8bf6b416bb35a5f6ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 35u);
    rdi = 0x95e314e27c2aff25ULL;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 58u);
    r10 = r10 ^ rdi;
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 35u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot23_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x6d2e0d04c34f86d2ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 38u);
    r9 = 0xcde3fef1505c65f6ULL;
    r10 = r10 + r9;
    r11 = 0x00000000bc9a6c07ULL;
    r10 = r10 ^ r11;
    rsi = 0xf15ce4f20b406206ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 61u);
    rdi = 0xfde0817d69f3b0e0ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 38u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot24_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x1b53436de61b374cULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 22u);
    r11 = 0x2cac8eb8ba86962dULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    rdi = 0x00000000affa8e18ULL;
    r10 = (rdi + 0x000000003829965cULL) & 0xffffffffffffffffULL;
    r10 = r10 ^ r8;
    r8 = 0xf632f5ed9e1ad72fULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 62u);
    rbx = 0xba7be19988568eecULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 22u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ rdi;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 62u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot25_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xb9480bf1ebd16ee1ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 36u);
    r9 = 0xc9aab110c583d9a2ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 22;
    r11 = (uint32_t)((uint32_t)r11 & 0xfffffc00U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000002da69c00ULL;
    rsi = 0x2104c4d0d7e4f963ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 9u);
    rdi = 0x667762d1fe2236ebULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 36u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 22;
    r8 = (uint32_t)((uint32_t)r8 & 0xfffffc00U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000004f9bd000ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 9u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot26_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x46d5d3659b146b28ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 48u);
    r9 = 0xe10d41c559495a89ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000006edf0b7eULL;
    r11 = 0x27830c199ae375ecULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 10u);
    rsi = 0x6150823c9fc0a477ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 48u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000006edf0b7eULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 10u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot27_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x1c265008bf0fe772ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 32u);
    r9 = 0x410a98601d292fa8ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000017fea8f3ULL;
    r11 = 0xb206c8a03de53988ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 45u);
    rsi = 0x057d50dd520efaddULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000017fea8f3ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot28_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xb4d0febb7df378c6ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 58u);
    r9 = 0x743fef0a0304aa77ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000008efd2b6ULL;
    rsi = 0x3e00f18468afde91ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 16u);
    rdi = 0x703ceb53c0b3cc4fULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000002452eb58ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 16u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot29_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    r11 = 0xe3907c12a1e359b2ULL;
    r9 = r9 ^ r11;
    r9 = SlotRol64(r9, 59u);
    rsi = 0x777fc6e52fc3f890ULL;
    r9 = r9 + rsi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ 0x000000005bab14ffULL;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x31d97ad2d80920acULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 13u);
    r8 = r8 ^ r11;
    r8 = SlotRol64(r8, 59u);
    r8 = r8 + rsi;
    r11 = r8 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rcx = 0x00000000fbbf7efbULL;
    rcx = rcx ^ r11;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r11 = 0xc261cb569c26661dULL;
    r10 = r10 ^ r11;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 13u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    r11 = 0x8f67ac8519f8a6e9ULL;
    r9 = r9 ^ r11;
    r9 = SlotRol64(r9, 7u);
    rsi = 0x8f8c5861c9ba6f59ULL;
    r9 = r9 + rsi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rdi = 0x00000000f481b4acULL;
    rcx = rcx ^ rdi;
    rcx = SlotRor64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x6bebcb8e50cc0dbdULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 27u);
    r8 = r8 ^ r11;
    r8 = SlotRol64(r8, 7u);
    r8 = r8 + rsi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ rdi;
    rcx = SlotRor64(rcx, (unsigned)(rcx & 0xffu));
    r11 = 0xac7ceb60107a2227ULL;
    r10 = r10 ^ r11;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 27u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xe5d609aadd6b8721ULL;
    r8 = r8 ^ r9;
    r8 = SlotRor64(r8, 1u);
    r11 = 0x7eabc9d3b4fed6bdULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x20d04800U);
    rsi = 0x00000000d6a7be39ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x6111de82a254e460ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 25u);
    rdi = 0x1fa1ab4f35082a44ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRor64(rcx, 1u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x02404008U);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 25u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot2C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x2daf0c01840269b6ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 16u);
    r9 = 0x15c4c2ff2d67897bULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 62u);
    r11 = 0x01d0e0a7d74a64ffULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 16u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 62u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xaa76691af217c75cULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 27u);
    r9 = 0xb6709de3d8cbcafaULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x8698d181U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000004989181ULL;
    rsi = 0x8cbb581785218ee8ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 36u);
    rdi = 0x41bff7d9a89b1b63ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 27u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x8698d181U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000000189181ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 36u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x369e93095231a821ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 21u);
    r9 = 0x2b40d467f47afe57ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x00000000641a2100ULL;
    r11 = 0x7dc1849c4fd46845ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 32u);
    rsi = 0x937421ad672287d6ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 21u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x00000000641a2100ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x9b5cdae1330769d0ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 22u);
    r11 = 0xac932b8778b5a186ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x81ec50f0U);
    rsi = 0x00000000ebc5d8f8ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0xf8571bc82f4e6eadULL;
    r10 = r10 + r8;
    r10 = SlotRor64(r10, 1u);
    rdi = 0x13d1597add8a3d45ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 22u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x27cd2d3cU);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRor64(r9, 1u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot30_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x9dd21c2f96c9daffULL;
    r10 = r10 ^ r8;
    r9 = 0x800d0ad2dd69ea14ULL;
    r10 = r10 + r9;
    r11 = 0x00000000ece3755eULL;
    r10 = r10 ^ r11;
    rsi = 0x4459b21ccfe31574ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 18u);
    rdi = 0x2064f6a34e2d0a0bULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 18u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot31_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x98f2f4c31d315969ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 16u);
    r11 = 0xa116d6761e10d559ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x1853d567U);
    rsi = 0x00000000c82664c3ULL;
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x68c14b02fc7a5245ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 27u);
    rdi = 0x7b974e902bd3824dULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 16u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0xdf5cb9ceU);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 27u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline bool ApplySlotArx(uint32_t slot, const uint8_t in[16], uint8_t out[16]) noexcept {
    uint64_t lo = 0, hi = 0, olo = 0, ohi = 0;
    std::memcpy(&lo, in, 8); std::memcpy(&hi, in + 8, 8);
    switch (slot) {
    case 0x00: Slot00_Arx(lo, hi, olo, ohi); break;
    case 0x01: Slot01_Arx(lo, hi, olo, ohi); break;
    case 0x02: Slot02_Arx(lo, hi, olo, ohi); break;
    case 0x03: Slot03_Arx(lo, hi, olo, ohi); break;
    case 0x04: Slot04_Arx(lo, hi, olo, ohi); break;
    case 0x05: Slot05_Arx(lo, hi, olo, ohi); break;
    case 0x06: Slot06_Arx(lo, hi, olo, ohi); break;
    case 0x07: Slot07_Arx(lo, hi, olo, ohi); break;
    case 0x08: Slot08_Arx(lo, hi, olo, ohi); break;
    case 0x09: Slot09_Arx(lo, hi, olo, ohi); break;
    case 0x0a: Slot0A_Arx(lo, hi, olo, ohi); break;
    case 0x0b: Slot0B_Arx(lo, hi, olo, ohi); break;
    case 0x0c: Slot0C_Arx(lo, hi, olo, ohi); break;
    case 0x0d: Slot0D_Arx(lo, hi, olo, ohi); break;
    case 0x0e: Slot0E_Arx(lo, hi, olo, ohi); break;
    case 0x0f: Slot0F_Arx(lo, hi, olo, ohi); break;
    case 0x10: Slot10_Arx(lo, hi, olo, ohi); break;
    case 0x11: Slot11_Arx(lo, hi, olo, ohi); break;
    case 0x12: Slot12_Arx(lo, hi, olo, ohi); break;
    case 0x13: Slot13_Arx(lo, hi, olo, ohi); break;
    case 0x14: Slot14_Arx(lo, hi, olo, ohi); break;
    case 0x15: Slot15_Arx(lo, hi, olo, ohi); break;
    case 0x16: Slot16_Arx(lo, hi, olo, ohi); break;
    case 0x17: Slot17_Arx(lo, hi, olo, ohi); break;
    case 0x18: Slot18_Arx(lo, hi, olo, ohi); break;
    case 0x19: Slot19_Arx(lo, hi, olo, ohi); break;
    case 0x1a: Slot1A_Arx(lo, hi, olo, ohi); break;
    case 0x1b: Slot1B_Arx(lo, hi, olo, ohi); break;
    case 0x1c: Slot1C_Arx(lo, hi, olo, ohi); break;
    case 0x1d: Slot1D_Arx(lo, hi, olo, ohi); break;
    case 0x1e: Slot1E_Arx(lo, hi, olo, ohi); break;
    case 0x1f: Slot1F_Arx(lo, hi, olo, ohi); break;
    case 0x20: Slot20_Arx(lo, hi, olo, ohi); break;
    case 0x21: Slot21_Arx(lo, hi, olo, ohi); break;
    case 0x22: Slot22_Arx(lo, hi, olo, ohi); break;
    case 0x23: Slot23_Arx(lo, hi, olo, ohi); break;
    case 0x24: Slot24_Arx(lo, hi, olo, ohi); break;
    case 0x25: Slot25_Arx(lo, hi, olo, ohi); break;
    case 0x26: Slot26_Arx(lo, hi, olo, ohi); break;
    case 0x27: Slot27_Arx(lo, hi, olo, ohi); break;
    case 0x28: Slot28_Arx(lo, hi, olo, ohi); break;
    case 0x29: Slot29_Arx(lo, hi, olo, ohi); break;
    case 0x2a: Slot2A_Arx(lo, hi, olo, ohi); break;
    case 0x2b: Slot2B_Arx(lo, hi, olo, ohi); break;
    case 0x2c: Slot2C_Arx(lo, hi, olo, ohi); break;
    case 0x2d: Slot2D_Arx(lo, hi, olo, ohi); break;
    case 0x2e: Slot2E_Arx(lo, hi, olo, ohi); break;
    case 0x2f: Slot2F_Arx(lo, hi, olo, ohi); break;
    case 0x30: Slot30_Arx(lo, hi, olo, ohi); break;
    case 0x31: Slot31_Arx(lo, hi, olo, ohi); break;
    default: return false;
    }
    std::memcpy(out, &olo, 8); std::memcpy(out + 8, &ohi, 8);
    return true;
}
struct SlotSegment { uint32_t start, count; uint16_t chunk, stride; uint32_t local0; };
struct SlotInfo { uint32_t map_off, key_off, cap; uint32_t seg_begin, seg_count; };
static constexpr SlotSegment kSlotSegments[] = {
    {0u, 13042u, 0u, 2u, 0u},
    {13042u, 10306u, 1u, 2u, 0u},
    {23348u, 13347u, 2u, 2u, 0u},
    {36695u, 9292u, 3u, 2u, 0u},
    {45987u, 12655u, 4u, 2u, 0u},
    {58642u, 9479u, 5u, 2u, 0u},
    {68121u, 11192u, 6u, 2u, 0u},
    {79313u, 13397u, 7u, 2u, 0u},
    {92710u, 345u, 8u, 2u, 0u},
    {93055u, 7815u, 9u, 2u, 0u},
    {100870u, 8356u, 10u, 2u, 0u},
    {109226u, 21846u, 11u, 2u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 26u, 0u, 2u, 0u},
    {26u, 71u, 1u, 2u, 0u},
    {97u, 16u, 2u, 2u, 0u},
    {113u, 21u, 3u, 2u, 0u},
    {134u, 16u, 4u, 2u, 0u},
    {150u, 16u, 5u, 2u, 0u},
    {166u, 51u, 6u, 2u, 0u},
    {217u, 28u, 7u, 2u, 0u},
    {245u, 17u, 8u, 2u, 0u},
    {262u, 71u, 9u, 2u, 0u},
    {333u, 130739u, 10u, 2u, 0u},
    {0u, 24u, 0u, 2u, 0u},
    {24u, 53u, 1u, 2u, 0u},
    {77u, 23u, 2u, 2u, 0u},
    {100u, 182u, 3u, 2u, 0u},
    {282u, 100u, 4u, 2u, 0u},
    {382u, 105u, 5u, 2u, 0u},
    {487u, 16u, 6u, 2u, 0u},
    {503u, 28u, 7u, 2u, 0u},
    {531u, 56u, 8u, 2u, 0u},
    {587u, 56u, 9u, 2u, 0u},
    {643u, 190u, 10u, 2u, 0u},
    {833u, 130239u, 11u, 2u, 0u},
    {0u, 89u, 0u, 2u, 0u},
    {89u, 31u, 1u, 2u, 0u},
    {120u, 108u, 2u, 2u, 0u},
    {228u, 52u, 3u, 2u, 0u},
    {280u, 23u, 4u, 2u, 0u},
    {303u, 16u, 5u, 2u, 0u},
    {319u, 260u, 6u, 2u, 0u},
    {579u, 65u, 7u, 2u, 0u},
    {644u, 152u, 8u, 2u, 0u},
    {796u, 37u, 9u, 2u, 0u},
    {833u, 130239u, 10u, 2u, 0u},
    {0u, 36u, 0u, 1u, 0u},
    {36u, 16u, 1u, 1u, 0u},
    {52u, 142u, 2u, 1u, 0u},
    {194u, 22u, 3u, 1u, 0u},
    {216u, 64u, 4u, 1u, 0u},
    {280u, 42u, 5u, 1u, 0u},
    {322u, 201u, 6u, 1u, 0u},
    {523u, 18u, 7u, 1u, 0u},
    {541u, 105u, 8u, 1u, 0u},
    {646u, 53u, 9u, 1u, 0u},
    {699u, 21u, 10u, 1u, 0u},
    {720u, 17u, 11u, 1u, 0u},
    {737u, 23u, 12u, 1u, 0u},
    {760u, 73u, 13u, 1u, 0u},
    {833u, 130239u, 14u, 1u, 0u},
    {0u, 49u, 0u, 4u, 0u},
    {49u, 18u, 1u, 4u, 0u},
    {67u, 19u, 2u, 4u, 0u},
    {86u, 47u, 3u, 4u, 0u},
    {133u, 84u, 4u, 4u, 0u},
    {217u, 24u, 5u, 4u, 0u},
    {241u, 55u, 6u, 4u, 0u},
    {296u, 37u, 7u, 4u, 0u},
    {333u, 130739u, 8u, 4u, 0u},
    {0u, 19u, 0u, 1u, 0u},
    {19u, 16u, 1u, 1u, 0u},
    {35u, 53u, 2u, 1u, 0u},
    {88u, 19u, 3u, 1u, 0u},
    {107u, 30u, 4u, 1u, 0u},
    {137u, 37u, 5u, 1u, 0u},
    {174u, 31u, 6u, 1u, 0u},
    {205u, 33u, 7u, 1u, 0u},
    {238u, 79u, 8u, 1u, 0u},
    {317u, 16u, 9u, 1u, 0u},
    {333u, 130739u, 10u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 101u, 0u, 1u, 0u},
    {101u, 32u, 1u, 1u, 0u},
    {133u, 42u, 2u, 1u, 0u},
    {175u, 17u, 3u, 1u, 0u},
    {192u, 76u, 4u, 1u, 0u},
    {268u, 28u, 5u, 1u, 0u},
    {296u, 21u, 6u, 1u, 0u},
    {317u, 16u, 7u, 1u, 0u},
    {333u, 130739u, 8u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 27u, 1u, 1u, 0u},
    {43u, 25u, 2u, 1u, 0u},
    {68u, 25u, 3u, 1u, 0u},
    {93u, 24u, 4u, 1u, 0u},
    {117u, 18u, 5u, 1u, 0u},
    {135u, 23u, 6u, 1u, 0u},
    {158u, 60u, 7u, 1u, 0u},
    {218u, 16u, 8u, 1u, 0u},
    {234u, 29u, 9u, 1u, 0u},
    {263u, 17u, 10u, 1u, 0u},
    {280u, 37u, 11u, 1u, 0u},
    {317u, 16u, 12u, 1u, 0u},
    {333u, 130739u, 13u, 1u, 0u},
    {0u, 35u, 0u, 1u, 0u},
    {35u, 22u, 1u, 1u, 0u},
    {57u, 16u, 2u, 1u, 0u},
    {73u, 61u, 3u, 1u, 0u},
    {134u, 52u, 4u, 1u, 0u},
    {186u, 124u, 5u, 1u, 0u},
    {310u, 183u, 6u, 1u, 0u},
    {493u, 114u, 7u, 1u, 0u},
    {607u, 22u, 8u, 1u, 0u},
    {629u, 84u, 9u, 1u, 0u},
    {713u, 98u, 10u, 1u, 0u},
    {811u, 22u, 11u, 1u, 0u},
    {833u, 130239u, 12u, 1u, 0u},
    {0u, 499u, 0u, 1u, 0u},
    {499u, 467u, 1u, 1u, 0u},
    {966u, 483u, 2u, 1u, 0u},
    {1449u, 450u, 3u, 1u, 0u},
    {1899u, 386u, 4u, 1u, 0u},
    {2285u, 472u, 5u, 1u, 0u},
    {2757u, 452u, 6u, 1u, 0u},
    {3209u, 499u, 7u, 1u, 0u},
    {3708u, 488u, 8u, 1u, 0u},
    {4196u, 413u, 9u, 1u, 0u},
    {4609u, 391u, 10u, 1u, 0u},
    {5000u, 126072u, 11u, 1u, 0u},
    {0u, 480u, 0u, 1u, 0u},
    {480u, 500u, 1u, 1u, 0u},
    {980u, 467u, 2u, 1u, 0u},
    {1447u, 431u, 3u, 1u, 0u},
    {1878u, 487u, 4u, 1u, 0u},
    {2365u, 52u, 5u, 1u, 0u},
    {2417u, 124u, 6u, 1u, 0u},
    {2541u, 356u, 7u, 1u, 0u},
    {2897u, 436u, 8u, 1u, 0u},
    {3333u, 127739u, 9u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 37u, 1u, 1u, 0u},
    {53u, 30u, 2u, 1u, 0u},
    {83u, 17u, 3u, 1u, 0u},
    {100u, 17u, 4u, 1u, 0u},
    {117u, 16u, 5u, 1u, 0u},
    {133u, 16u, 6u, 1u, 0u},
    {149u, 38u, 7u, 1u, 0u},
    {187u, 17u, 8u, 1u, 0u},
    {204u, 23u, 9u, 1u, 0u},
    {227u, 35u, 10u, 1u, 0u},
    {262u, 17u, 11u, 1u, 0u},
    {279u, 16u, 12u, 1u, 0u},
    {295u, 19u, 13u, 1u, 0u},
    {314u, 19u, 14u, 1u, 0u},
    {333u, 130739u, 15u, 1u, 0u},
    {0u, 21u, 0u, 2u, 0u},
    {21u, 16u, 1u, 2u, 0u},
    {37u, 17u, 2u, 2u, 0u},
    {54u, 32u, 3u, 2u, 0u},
    {86u, 60u, 4u, 2u, 0u},
    {146u, 35u, 5u, 2u, 0u},
    {181u, 16u, 6u, 2u, 0u},
    {197u, 47u, 7u, 2u, 0u},
    {244u, 17u, 8u, 2u, 0u},
    {261u, 40u, 9u, 2u, 0u},
    {301u, 16u, 10u, 2u, 0u},
    {317u, 16u, 11u, 2u, 0u},
    {333u, 130739u, 12u, 2u, 0u},
    {0u, 157u, 0u, 1u, 0u},
    {157u, 278u, 1u, 1u, 0u},
    {435u, 17u, 2u, 1u, 0u},
    {452u, 52u, 3u, 1u, 0u},
    {504u, 196u, 4u, 1u, 0u},
    {700u, 500u, 5u, 1u, 0u},
    {1200u, 233u, 6u, 1u, 0u},
    {1433u, 24u, 7u, 1u, 0u},
    {1457u, 272u, 8u, 1u, 0u},
    {1729u, 326u, 9u, 1u, 0u},
    {2055u, 375u, 10u, 1u, 0u},
    {2430u, 121u, 11u, 1u, 0u},
    {2551u, 485u, 12u, 1u, 0u},
    {3036u, 38u, 13u, 1u, 0u},
    {3074u, 259u, 14u, 1u, 0u},
    {3333u, 127739u, 15u, 1u, 0u},
    {0u, 2957u, 0u, 2u, 0u},
    {2957u, 7626u, 1u, 2u, 0u},
    {10583u, 9212u, 2u, 2u, 0u},
    {19795u, 12509u, 3u, 2u, 0u},
    {32304u, 5412u, 4u, 2u, 0u},
    {37716u, 4162u, 5u, 2u, 0u},
    {41878u, 10080u, 6u, 2u, 0u},
    {51958u, 13627u, 7u, 2u, 0u},
    {65585u, 12885u, 8u, 2u, 0u},
    {78470u, 8241u, 9u, 2u, 0u},
    {86711u, 9910u, 10u, 2u, 0u},
    {96621u, 12451u, 11u, 2u, 0u},
    {109072u, 154u, 12u, 2u, 0u},
    {109226u, 21846u, 13u, 2u, 0u},
    {0u, 48u, 0u, 1u, 0u},
    {48u, 39u, 1u, 1u, 0u},
    {87u, 41u, 2u, 1u, 0u},
    {128u, 16u, 3u, 1u, 0u},
    {144u, 18u, 4u, 1u, 0u},
    {162u, 103u, 5u, 1u, 0u},
    {265u, 52u, 6u, 1u, 0u},
    {317u, 16u, 7u, 1u, 0u},
    {333u, 130739u, 8u, 1u, 0u},
    {0u, 79u, 0u, 1u, 0u},
    {79u, 34u, 1u, 1u, 0u},
    {113u, 55u, 2u, 1u, 0u},
    {168u, 41u, 3u, 1u, 0u},
    {209u, 16u, 4u, 1u, 0u},
    {225u, 40u, 5u, 1u, 0u},
    {265u, 52u, 6u, 1u, 0u},
    {317u, 142u, 7u, 1u, 0u},
    {459u, 54u, 8u, 1u, 0u},
    {513u, 24u, 9u, 1u, 0u},
    {537u, 180u, 10u, 1u, 0u},
    {717u, 34u, 11u, 1u, 0u},
    {751u, 82u, 12u, 1u, 0u},
    {833u, 130239u, 13u, 1u, 0u},
    {0u, 20u, 0u, 2u, 0u},
    {20u, 16u, 1u, 2u, 0u},
    {36u, 17u, 2u, 2u, 0u},
    {53u, 62u, 3u, 2u, 0u},
    {115u, 16u, 4u, 2u, 0u},
    {131u, 40u, 5u, 2u, 0u},
    {171u, 24u, 6u, 2u, 0u},
    {195u, 16u, 7u, 2u, 0u},
    {211u, 17u, 8u, 2u, 0u},
    {228u, 21u, 9u, 2u, 0u},
    {249u, 22u, 10u, 2u, 0u},
    {271u, 16u, 11u, 2u, 0u},
    {287u, 46u, 12u, 2u, 0u},
    {333u, 130739u, 13u, 2u, 0u},
    {0u, 409u, 0u, 1u, 0u},
    {409u, 468u, 1u, 1u, 0u},
    {877u, 500u, 2u, 1u, 0u},
    {1377u, 265u, 3u, 1u, 0u},
    {1642u, 234u, 4u, 1u, 0u},
    {1876u, 173u, 5u, 1u, 0u},
    {2049u, 396u, 6u, 1u, 0u},
    {2445u, 482u, 7u, 1u, 0u},
    {2927u, 406u, 8u, 1u, 0u},
    {3333u, 127739u, 9u, 1u, 0u},
    {0u, 107u, 0u, 1u, 0u},
    {107u, 132u, 1u, 1u, 0u},
    {239u, 16u, 2u, 1u, 0u},
    {255u, 177u, 3u, 1u, 0u},
    {432u, 16u, 4u, 1u, 0u},
    {448u, 258u, 5u, 1u, 0u},
    {706u, 16u, 6u, 1u, 0u},
    {722u, 44u, 7u, 1u, 0u},
    {766u, 67u, 8u, 1u, 0u},
    {833u, 130239u, 9u, 1u, 0u},
    {0u, 389u, 0u, 1u, 0u},
    {389u, 59u, 1u, 1u, 0u},
    {448u, 111u, 2u, 1u, 0u},
    {559u, 69u, 3u, 1u, 0u},
    {628u, 16u, 4u, 1u, 0u},
    {644u, 78u, 5u, 1u, 0u},
    {722u, 77u, 6u, 1u, 0u},
    {799u, 34u, 7u, 1u, 0u},
    {833u, 130239u, 8u, 1u, 0u},
    {0u, 31u, 0u, 1u, 0u},
    {31u, 35u, 1u, 1u, 0u},
    {66u, 43u, 2u, 1u, 0u},
    {109u, 18u, 3u, 1u, 0u},
    {127u, 16u, 4u, 1u, 0u},
    {143u, 92u, 5u, 1u, 0u},
    {235u, 34u, 6u, 1u, 0u},
    {269u, 46u, 7u, 1u, 0u},
    {315u, 18u, 8u, 1u, 0u},
    {333u, 130739u, 9u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 30u, 1u, 1u, 0u},
    {46u, 24u, 2u, 1u, 0u},
    {70u, 61u, 3u, 1u, 0u},
    {131u, 79u, 4u, 1u, 0u},
    {210u, 43u, 5u, 1u, 0u},
    {253u, 36u, 6u, 1u, 0u},
    {289u, 44u, 7u, 1u, 0u},
    {333u, 130739u, 8u, 1u, 0u},
    {0u, 475u, 0u, 1u, 0u},
    {475u, 94u, 1u, 1u, 0u},
    {569u, 88u, 2u, 1u, 0u},
    {657u, 375u, 3u, 1u, 0u},
    {1032u, 255u, 4u, 1u, 0u},
    {1287u, 21u, 5u, 1u, 0u},
    {1308u, 284u, 6u, 1u, 0u},
    {1592u, 74u, 7u, 1u, 0u},
    {1666u, 129406u, 8u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 468u, 0u, 1u, 0u},
    {468u, 82u, 1u, 1u, 0u},
    {550u, 427u, 2u, 1u, 0u},
    {977u, 16u, 3u, 1u, 0u},
    {993u, 290u, 4u, 1u, 0u},
    {1283u, 434u, 5u, 1u, 0u},
    {1717u, 336u, 6u, 1u, 0u},
    {2053u, 339u, 7u, 1u, 0u},
    {2392u, 276u, 8u, 1u, 0u},
    {2668u, 285u, 9u, 1u, 0u},
    {2953u, 380u, 10u, 1u, 0u},
    {3333u, 127739u, 11u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 500u, 0u, 1u, 0u},
    {500u, 500u, 1u, 1u, 0u},
    {1000u, 500u, 2u, 1u, 0u},
    {1500u, 500u, 3u, 1u, 0u},
    {2000u, 500u, 4u, 1u, 0u},
    {2500u, 500u, 5u, 1u, 0u},
    {3000u, 500u, 6u, 1u, 0u},
    {3500u, 500u, 7u, 1u, 0u},
    {4000u, 500u, 8u, 1u, 0u},
    {4500u, 500u, 9u, 1u, 0u},
    {5000u, 126072u, 10u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 20u, 1u, 1u, 0u},
    {36u, 42u, 2u, 1u, 0u},
    {78u, 26u, 3u, 1u, 0u},
    {104u, 50u, 4u, 1u, 0u},
    {154u, 52u, 5u, 1u, 0u},
    {206u, 16u, 6u, 1u, 0u},
    {222u, 16u, 7u, 1u, 0u},
    {238u, 21u, 8u, 1u, 0u},
    {259u, 53u, 9u, 1u, 0u},
    {312u, 21u, 10u, 1u, 0u},
    {333u, 130739u, 11u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 17u, 1u, 1u, 0u},
    {33u, 31u, 2u, 1u, 0u},
    {64u, 30u, 3u, 1u, 0u},
    {94u, 48u, 4u, 1u, 0u},
    {142u, 79u, 5u, 1u, 0u},
    {221u, 50u, 6u, 1u, 0u},
    {271u, 16u, 7u, 1u, 0u},
    {287u, 46u, 8u, 1u, 0u},
    {333u, 130739u, 9u, 1u, 0u},
    {0u, 17u, 0u, 1u, 0u},
    {17u, 30u, 1u, 1u, 0u},
    {47u, 34u, 2u, 1u, 0u},
    {81u, 31u, 3u, 1u, 0u},
    {112u, 29u, 4u, 1u, 0u},
    {141u, 16u, 5u, 1u, 0u},
    {157u, 37u, 6u, 1u, 0u},
    {194u, 140u, 7u, 1u, 0u},
    {334u, 47u, 8u, 1u, 0u},
    {381u, 39u, 9u, 1u, 0u},
    {420u, 20u, 10u, 1u, 0u},
    {440u, 27u, 11u, 1u, 0u},
    {467u, 55u, 12u, 1u, 0u},
    {522u, 311u, 13u, 1u, 0u},
    {833u, 130239u, 14u, 1u, 0u},
    {0u, 33u, 0u, 1u, 0u},
    {33u, 16u, 1u, 1u, 0u},
    {49u, 39u, 2u, 1u, 0u},
    {88u, 433u, 3u, 1u, 0u},
    {521u, 58u, 4u, 1u, 0u},
    {579u, 18u, 5u, 1u, 0u},
    {597u, 208u, 6u, 1u, 0u},
    {805u, 280u, 7u, 1u, 0u},
    {1085u, 390u, 8u, 1u, 0u},
    {1475u, 376u, 9u, 1u, 0u},
    {1851u, 376u, 10u, 1u, 0u},
    {2227u, 474u, 11u, 1u, 0u},
    {2701u, 153u, 12u, 1u, 0u},
    {2854u, 254u, 13u, 1u, 0u},
    {3108u, 225u, 14u, 1u, 0u},
    {3333u, 127739u, 15u, 1u, 0u},
    {0u, 182u, 0u, 1u, 0u},
    {182u, 436u, 1u, 1u, 0u},
    {618u, 78u, 2u, 1u, 0u},
    {696u, 106u, 3u, 1u, 0u},
    {802u, 259u, 4u, 1u, 0u},
    {1061u, 189u, 5u, 1u, 0u},
    {1250u, 65u, 6u, 1u, 0u},
    {1315u, 307u, 7u, 1u, 0u},
    {1622u, 44u, 8u, 1u, 0u},
    {1666u, 129406u, 9u, 1u, 0u},
    {0u, 154u, 0u, 1u, 0u},
    {154u, 97u, 1u, 1u, 0u},
    {251u, 20u, 2u, 1u, 0u},
    {271u, 26u, 3u, 1u, 0u},
    {297u, 131u, 4u, 1u, 0u},
    {428u, 113u, 5u, 1u, 0u},
    {541u, 16u, 6u, 1u, 0u},
    {557u, 276u, 7u, 1u, 0u},
    {833u, 130239u, 8u, 1u, 0u},
    {0u, 18u, 0u, 1u, 0u},
    {18u, 17u, 1u, 1u, 0u},
    {35u, 21u, 2u, 1u, 0u},
    {56u, 64u, 3u, 1u, 0u},
    {120u, 59u, 4u, 1u, 0u},
    {179u, 23u, 5u, 1u, 0u},
    {202u, 23u, 6u, 1u, 0u},
    {225u, 26u, 7u, 1u, 0u},
    {251u, 18u, 8u, 1u, 0u},
    {269u, 16u, 9u, 1u, 0u},
    {285u, 26u, 10u, 1u, 0u},
    {311u, 22u, 11u, 1u, 0u},
    {333u, 130739u, 12u, 1u, 0u},
    {0u, 27u, 0u, 1u, 0u},
    {27u, 24u, 1u, 1u, 0u},
    {51u, 39u, 2u, 1u, 0u},
    {90u, 44u, 3u, 1u, 0u},
    {134u, 18u, 4u, 1u, 0u},
    {152u, 21u, 5u, 1u, 0u},
    {173u, 30u, 6u, 1u, 0u},
    {203u, 48u, 7u, 1u, 0u},
    {251u, 20u, 8u, 1u, 0u},
    {271u, 19u, 9u, 1u, 0u},
    {290u, 20u, 10u, 1u, 0u},
    {310u, 23u, 11u, 1u, 0u},
    {333u, 130739u, 12u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 17u, 1u, 1u, 0u},
    {33u, 190u, 2u, 1u, 0u},
    {223u, 17u, 3u, 1u, 0u},
    {240u, 113u, 4u, 1u, 0u},
    {353u, 25u, 5u, 1u, 0u},
    {378u, 47u, 6u, 1u, 0u},
    {425u, 19u, 7u, 1u, 0u},
    {444u, 22u, 8u, 1u, 0u},
    {466u, 31u, 9u, 1u, 0u},
    {497u, 54u, 10u, 1u, 0u},
    {551u, 112u, 11u, 1u, 0u},
    {663u, 170u, 12u, 1u, 0u},
    {833u, 130239u, 13u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 303u, 0u, 1u, 0u},
    {303u, 319u, 1u, 1u, 0u},
    {622u, 147u, 2u, 1u, 0u},
    {769u, 495u, 3u, 1u, 0u},
    {1264u, 478u, 4u, 1u, 0u},
    {1742u, 245u, 5u, 1u, 0u},
    {1987u, 493u, 6u, 1u, 0u},
    {2480u, 258u, 7u, 1u, 0u},
    {2738u, 426u, 8u, 1u, 0u},
    {3164u, 191u, 9u, 1u, 0u},
    {3355u, 350u, 10u, 1u, 0u},
    {3705u, 212u, 11u, 1u, 0u},
    {3917u, 408u, 12u, 1u, 0u},
    {4325u, 500u, 13u, 1u, 0u},
    {4825u, 175u, 14u, 1u, 0u},
    {5000u, 126072u, 15u, 1u, 0u},
    {0u, 29u, 0u, 1u, 0u},
    {29u, 17u, 1u, 1u, 0u},
    {46u, 33u, 2u, 1u, 0u},
    {79u, 34u, 3u, 1u, 0u},
    {113u, 35u, 4u, 1u, 0u},
    {148u, 89u, 5u, 1u, 0u},
    {237u, 36u, 6u, 1u, 0u},
    {273u, 24u, 7u, 1u, 0u},
    {297u, 20u, 8u, 1u, 0u},
    {317u, 16u, 9u, 1u, 0u},
    {333u, 130739u, 10u, 1u, 0u},
    {0u, 431u, 0u, 1u, 0u},
    {431u, 466u, 1u, 1u, 0u},
    {897u, 352u, 2u, 1u, 0u},
    {1249u, 419u, 3u, 1u, 0u},
    {1668u, 444u, 4u, 1u, 0u},
    {2112u, 318u, 5u, 1u, 0u},
    {2430u, 489u, 6u, 1u, 0u},
    {2919u, 340u, 7u, 1u, 0u},
    {3259u, 74u, 8u, 1u, 0u},
    {3333u, 127739u, 9u, 1u, 0u},
    {0u, 131072u, 1u, 64u, 0u},
    {0u, 30u, 0u, 1u, 0u},
    {30u, 16u, 1u, 1u, 0u},
    {46u, 17u, 2u, 1u, 0u},
    {63u, 17u, 3u, 1u, 0u},
    {80u, 18u, 4u, 1u, 0u},
    {98u, 40u, 5u, 1u, 0u},
    {138u, 17u, 6u, 1u, 0u},
    {155u, 16u, 7u, 1u, 0u},
    {171u, 17u, 8u, 1u, 0u},
    {188u, 20u, 9u, 1u, 0u},
    {208u, 19u, 10u, 1u, 0u},
    {227u, 51u, 11u, 1u, 0u},
    {278u, 19u, 12u, 1u, 0u},
    {297u, 19u, 13u, 1u, 0u},
    {316u, 17u, 14u, 1u, 0u},
    {333u, 130739u, 15u, 1u, 0u},
    {0u, 17u, 0u, 1u, 0u},
    {17u, 48u, 1u, 1u, 0u},
    {65u, 19u, 2u, 1u, 0u},
    {84u, 16u, 3u, 1u, 0u},
    {100u, 20u, 4u, 1u, 0u},
    {120u, 30u, 5u, 1u, 0u},
    {150u, 36u, 6u, 1u, 0u},
    {186u, 20u, 7u, 1u, 0u},
    {206u, 16u, 8u, 1u, 0u},
    {222u, 16u, 9u, 1u, 0u},
    {238u, 21u, 10u, 1u, 0u},
    {259u, 32u, 11u, 1u, 0u},
    {291u, 23u, 12u, 1u, 0u},
    {314u, 19u, 13u, 1u, 0u},
    {333u, 130739u, 14u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 131056u, 1u, 1u, 0u},
    {0u, 30u, 0u, 1u, 0u},
    {30u, 21u, 1u, 1u, 0u},
    {51u, 20u, 2u, 1u, 0u},
    {71u, 29u, 3u, 1u, 0u},
    {100u, 20u, 4u, 1u, 0u},
    {120u, 16u, 5u, 1u, 0u},
    {136u, 45u, 6u, 1u, 0u},
    {181u, 23u, 7u, 1u, 0u},
    {204u, 17u, 8u, 1u, 0u},
    {221u, 35u, 9u, 1u, 0u},
    {256u, 20u, 10u, 1u, 0u},
    {276u, 57u, 11u, 1u, 0u},
    {333u, 130739u, 12u, 1u, 0u},
};
inline const SlotInfo* FindSlotInfo(uint32_t slot) noexcept {
    static constexpr SlotInfo kInfo[0x32] = {
        {0x38u, 0x100u, 131072u, 0u, 12u}, // 0x00
        {0x40u, 0x60u, 131072u, 12u, 2u}, // 0x01
        {0x48u, 0xf0u, 131072u, 14u, 11u}, // 0x02
        {0x50u, 0x100u, 131072u, 25u, 12u}, // 0x03
        {0x58u, 0xf0u, 131072u, 37u, 11u}, // 0x04
        {0x60u, 0x130u, 131072u, 48u, 15u}, // 0x05
        {0x68u, 0xd0u, 131072u, 63u, 9u}, // 0x06
        {0x70u, 0xf0u, 131072u, 72u, 11u}, // 0x07
        {0x78u, 0x60u, 131072u, 83u, 2u}, // 0x08
        {0x80u, 0xd0u, 131072u, 85u, 9u}, // 0x09
        {0x88u, 0x120u, 131072u, 94u, 14u}, // 0x0a
        {0x90u, 0x110u, 131072u, 108u, 13u}, // 0x0b
        {0x98u, 0x100u, 131072u, 121u, 12u}, // 0x0c
        {0xa0u, 0xe0u, 131072u, 133u, 10u}, // 0x0d
        {0xa8u, 0x140u, 131072u, 143u, 16u}, // 0x0e
        {0xb0u, 0x110u, 131072u, 159u, 13u}, // 0x0f
        {0xb8u, 0x140u, 131072u, 172u, 16u}, // 0x10
        {0xc0u, 0x120u, 131072u, 188u, 14u}, // 0x11
        {0xc8u, 0xd0u, 131072u, 202u, 9u}, // 0x12
        {0xd0u, 0x120u, 131072u, 211u, 14u}, // 0x13
        {0xd8u, 0x120u, 131072u, 225u, 14u}, // 0x14
        {0xe0u, 0xe0u, 131072u, 239u, 10u}, // 0x15
        {0xe8u, 0xe0u, 131072u, 249u, 10u}, // 0x16
        {0xf0u, 0xd0u, 131072u, 259u, 9u}, // 0x17
        {0xf8u, 0xe0u, 131072u, 268u, 10u}, // 0x18
        {0x100u, 0xd0u, 131072u, 278u, 9u}, // 0x19
        {0x108u, 0xd0u, 131072u, 287u, 9u}, // 0x1a
        {0x110u, 0x60u, 131072u, 296u, 2u}, // 0x1b
        {0x118u, 0x100u, 131072u, 298u, 12u}, // 0x1c
        {0x120u, 0x60u, 131072u, 310u, 2u}, // 0x1d
        {0x128u, 0xf0u, 131072u, 312u, 11u}, // 0x1e
        {0x130u, 0x100u, 131072u, 323u, 12u}, // 0x1f
        {0x138u, 0xe0u, 131072u, 335u, 10u}, // 0x20
        {0x140u, 0x130u, 131072u, 345u, 15u}, // 0x21
        {0x148u, 0x140u, 131072u, 360u, 16u}, // 0x22
        {0x150u, 0xe0u, 131072u, 376u, 10u}, // 0x23
        {0x158u, 0xd0u, 131072u, 386u, 9u}, // 0x24
        {0x160u, 0x110u, 131072u, 395u, 13u}, // 0x25
        {0x168u, 0x110u, 131072u, 408u, 13u}, // 0x26
        {0x170u, 0x60u, 131072u, 421u, 2u}, // 0x27
        {0x178u, 0x120u, 131072u, 423u, 14u}, // 0x28
        {0x180u, 0x60u, 131072u, 437u, 2u}, // 0x29
        {0x188u, 0x140u, 131072u, 439u, 16u}, // 0x2a
        {0x190u, 0xf0u, 131072u, 455u, 11u}, // 0x2b
        {0x198u, 0xe0u, 131072u, 466u, 10u}, // 0x2c
        {0x1a0u, 0x60u, 131072u, 476u, 1u}, // 0x2d
        {0x1a8u, 0x140u, 131072u, 477u, 16u}, // 0x2e
        {0x1b0u, 0x130u, 131072u, 493u, 15u}, // 0x2f
        {0x1b8u, 0x60u, 131072u, 508u, 2u}, // 0x30
        {0x1c0u, 0x110u, 131072u, 510u, 13u}, // 0x31
    };
    return slot < 0x32 && kInfo[slot].seg_count ? &kInfo[slot] : nullptr;
}
static constexpr const char* kSlotReasons[0x32] = {
    "ace-shadow-slot00-decoded",
    "ace-shadow-slot01-decoded",
    "ace-shadow-slot02-decoded",
    "ace-shadow-slot03-decoded",
    "ace-shadow-slot04-decoded",
    "ace-shadow-slot05-decoded",
    "ace-shadow-slot06-decoded",
    "ace-shadow-slot07-decoded",
    "ace-shadow-slot08-decoded",
    "ace-shadow-slot09-decoded",
    "ace-shadow-slot0A-decoded",
    "ace-shadow-slot0B-decoded",
    "ace-shadow-slot0C-decoded",
    "ace-shadow-slot0D-decoded",
    "ace-shadow-slot0E-decoded",
    "ace-shadow-slot0F-decoded",
    "ace-shadow-slot10-decoded",
    "ace-shadow-slot11-decoded",
    "ace-shadow-slot12-decoded",
    "ace-shadow-slot13-decoded",
    "ace-shadow-slot14-decoded",
    "ace-shadow-slot15-decoded",
    "ace-shadow-slot16-decoded",
    "ace-shadow-slot17-decoded",
    "ace-shadow-slot18-decoded",
    "ace-shadow-slot19-decoded",
    "ace-shadow-slot1A-decoded",
    "ace-shadow-slot1B-decoded",
    "ace-shadow-slot1C-decoded",
    "ace-shadow-slot1D-decoded",
    "ace-shadow-slot1E-decoded",
    "ace-shadow-slot1F-decoded",
    "ace-shadow-slot20-decoded",
    "ace-shadow-slot21-decoded",
    "ace-shadow-slot22-decoded",
    "ace-shadow-slot23-decoded",
    "ace-shadow-slot24-decoded",
    "ace-shadow-slot25-decoded",
    "ace-shadow-slot26-decoded",
    "ace-shadow-slot27-decoded",
    "ace-shadow-slot28-decoded",
    "ace-shadow-slot29-decoded",
    "ace-shadow-slot2A-decoded",
    "ace-shadow-slot2B-decoded",
    "ace-shadow-slot2C-decoded",
    "ace-shadow-slot2D-decoded",
    "ace-shadow-slot2E-decoded",
    "ace-shadow-slot2F-decoded",
    "ace-shadow-slot30-decoded",
    "ace-shadow-slot31-decoded",
};
} // namespace dfposition::slots
