/* Auto-generated from live anon callback transform code (2026-12-23). */
#pragma once
#include <cstdint>
#include <cstring>
namespace dfcoord::slots {
static inline uint64_t SlotRol64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v << n) | (v >> (64u - n))) : v; }
static inline uint64_t SlotRor64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v >> n) | (v << (64u - n))) : v; }
static inline uint32_t SlotRol32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v << n) | (v >> (32u - n))) : v; }
static inline uint32_t SlotRor32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v >> n) | (v << (32u - n))) : v; }
static inline void Slot00_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x4c6bc186a81e008fULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 60u);
    r9 = 0x78019ccc9fc3a1cbULL;
    r10 = r10 + r9;
    r11 = 0x00000000eb7fffbdULL;
    r10 = r10 ^ r11;
    rsi = 0x2620f2a74694da7fULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 10u);
    rdi = 0x9bf4cad6063770ceULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 60u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 10u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot01_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc8bb5f6835dbc9e7ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 48u);
    r9 = 0xe01dfcb56f31c2b2ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000000c210010ULL;
    r11 = 0x34a7fe6e5e936127ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 14u);
    rsi = 0x6a649371ef64ce23ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 48u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000000c210010ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 14u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot02_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xb6c7a9ec08e3a91dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 49u);
    r9 = 0xe3eedfb931f62b42ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000001e88fb0bULL;
    r11 = 0xbdf7351d35a09c34ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 48u);
    rsi = 0x1be9e875eb5ec857ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000001e88fb0bULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 48u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot03_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xf9cf7d3a0ce8d9d5ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 23u);
    r9 = 0x2e93e03b0544ec66ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000058052b6dULL;
    rsi = 0x9f0b5fd146bc521eULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 40u);
    rdi = 0x45c0af43cca55e8cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 23u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x00000000362c2405ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 40u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot04_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x8f1931cff0b9b21cULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 34u);
    r9 = 0x23ef54eb6d754fffULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 24u);
    r11 = 0x021693e9521dd0daULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 34u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 24u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot05_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x5f163bd011d065d3ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 45u);
    r11 = 0xdb9a6bf1d16a6fcbULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x7e840736U);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x000000008b7bf9cfULL;
    r10 = r10 ^ r8;
    rdi = 0x00e78acad050dbb2ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 1u);
    rbx = 0x1e6871190ec535c3ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0x7e840736U);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x00000000547fff1aULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 1u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot06_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x08fea7f276059af2ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 21u);
    r11 = 0x2ad99503ebe26969ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xbdffc3f4U);
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)r10);
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffdU);
    r10 = r10 ^ r8;
    r8 = 0x5ed5f47b54cb36beULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 24u);
    rsi = 0xbd62b43d020b7dfbULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 21u);
    rcx = rcx + r11;
    r11 = rcx & 0xffffffffffffffffULL;
    r11 >>= 32;
    r9 = 0x00000000ade2dfbbULL;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)r11);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)r9);
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffdU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 24u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot07_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x2492ba1b5eb6f11dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 52u);
    r9 = 0xe94b2e11fd682112ULL;
    r10 = r10 + r9;
    r11 = 0x00000000c571bc16ULL;
    r10 = r10 ^ r11;
    rsi = 0xf7e73d8ec2a4b57bULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 62u);
    rdi = 0x04b5a4fb517fd8deULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 52u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 62u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot08_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x38fc09d76e876386ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 10u);
    rdi = 0x945040e25aab9a72ULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000002bU);
    r11 = 0x131e7852b52a89edULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRor64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x763a86e3b4001e70ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 30u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 10u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000031U);
    r11 = SlotRor64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0x1d46735c8637f932ULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 30u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot09_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xf7e0ed75cc2e5c20ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 27u);
    r9 = 0xfe3d723585a86ef8ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 19u);
    r11 = 0xc52900b4196db896ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 27u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 19u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x753486672020dc87ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 60u);
    r11 = 0xf9f00af0b5f90174ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x565b527aU);
    r10 = (uint32_t)((uint32_t)r10 + 0x54ff76abU);
    r10 = r10 ^ r8;
    r8 = 0x225b0b54ddbda1fcULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 9u);
    rsi = 0x0d8375213e9e627cULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 60u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x7d1596d4U);
    r9 = (uint32_t)((uint32_t)r9 + 0x54ff76abU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 9u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot0B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x93fd12536b56491bULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 4u);
    r9 = 0x882b7981f56fd90aULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000000172214ULL;
    r11 = 0x7e648052b91c53e8ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 32u);
    rsi = 0x93f23f7cb706faa1ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 4u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000000172214ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xdfe9345a74e4dc56ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 38u);
    r9 = 0xcd212ebede45727aULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000000303bf37ULL;
    r11 = 0xd9608f0a41f14c5cULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 55u);
    rsi = 0xe7b19e1cdb7ead1bULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 38u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000000303bf37ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 55u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xb33953635746906cULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 46u);
    r11 = 0x5d9564ac3801099aULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x51210313U);
    rsi = 0x00000000d263d820ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0xe884403bde7a68d0ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 59u);
    rdi = 0xb4b5ec86f06137f5ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 46u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0xbd6ee38aU);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 59u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot0E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    r11 = 0x06d4822c49d11cbfULL;
    r9 = r9 ^ r11;
    r9 = SlotRol64(r9, 23u);
    rsi = 0xae636fd4aef41608ULL;
    r9 = r9 + rsi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ 0x0000000000400004ULL;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x1f1474057fba66d2ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 8u);
    r8 = r8 ^ r11;
    r8 = SlotRol64(r8, 23u);
    r8 = r8 + rsi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ 0x0000000000400004ULL;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r11 = 0x5d66e6e685baad20ULL;
    r10 = r10 ^ r11;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 8u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xbb4d57fedae5e00dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 33u);
    r9 = 0x422c3c6aa5e5197dULL;
    r10 = r10 + r9;
    r11 = 0x00000000fcbeb96cULL;
    r10 = r10 ^ r11;
    rsi = 0x988e3d60cb5ccdc0ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 39u);
    rdi = 0x00e720957d745986ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 33u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot10_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x3f80b52e879d781bULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 61u);
    r9 = 0x7b54498c01204054ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000033158406ULL;
    rsi = 0x264ca755d37a9c59ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 10u);
    rdi = 0xe4a0e9dcd613e961ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000033158406ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 10u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot11_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x5ddfca6d0b714160ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 47u);
    r11 = 0xdf46e2f02df3f7bfULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = r8 & 0x00000000ffffffffULL;
    rsi = rsi ^ r10;
    rdi = 0xffffffff00000000ULL;
    r8 = r8 & rdi;
    r8 = r8 | rsi;
    r10 = 0x00000000c58bd458ULL;
    r10 = r10 ^ r8;
    r8 = 0x92f6118c35429f16ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 37u);
    rsi = 0x32faa87b6c8267ddULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 47u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x00000000313f7be6ULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 37u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot12_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x9454829667695e98ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 25u);
    r11 = 0xb20b16891ec69f80ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 31;
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffeU);
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    r10 = 0x00000000e7a2f7beULL;
    r10 = r10 ^ r8;
    r8 = 0xf77e7e8df1907afbULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 62u);
    rdi = 0x58bc6f32f7deb1daULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 25u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 31;
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffeU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x000000005ee92d14ULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 62u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot13_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x64f82b8f272b3f74ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 51u);
    rdi = 0x66559623b11a6ff0ULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000028U);
    r11 = 0x9d3e593665278854ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRol64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x3092ca789816dfcdULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 13u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 51u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000015U);
    r11 = SlotRol64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0xe67bce6bd3b293d1ULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 13u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot14_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x0afc9d8165f80122ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 4u);
    r9 = 0xb34a2bc037790d1cULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 11u);
    r11 = 0xf7e09938f6ff0551ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 4u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 11u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot15_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x02dfcbd182bc01e5ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 39u);
    r9 = 0x4f8274ec4fe8098fULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000056a99f5eULL;
    r11 = 0x73e04012e28ea60cULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 29u);
    rsi = 0x740a119af39e3775ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000056a99f5eULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 29u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot16_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x0a1a27c19a00c17dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 32u);
    r9 = 0x25c4446e23c19d5dULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 58u);
    r11 = 0x4ccaddc37d1ec16fULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot17_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x6c34dd799bd85438ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 7u);
    r9 = 0x8e632ddb4d7048f6ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x381dd661U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000028091600ULL;
    rsi = 0xf0e05e995b5cdff7ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 61u);
    rdi = 0xde3cdc7c0c05debfULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 7u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x381dd661U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000000098460ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot18_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x1631baee867d63a2ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 41u);
    r9 = 0xd301684e02f0ae98ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 29;
    r11 = (uint32_t)((uint32_t)r11 & 0xfffffff8U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000006816e0e0ULL;
    rsi = 0x6f20ef7866a4d0e9ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 28u);
    rdi = 0x13e70f616df4a70bULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 41u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 29;
    r8 = (uint32_t)((uint32_t)r8 & 0xfffffff8U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000006111b0a8ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 28u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot19_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xbb7ef2af1b153919ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 54u);
    r9 = 0x6cc2d3762bb4e772ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x302755e2U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x00000000200055a2ULL;
    rsi = 0xf892e54725ca4f93ULL;
    r10 = r10 + rsi;
    r10 = SlotRor64(r10, 1u);
    rdi = 0x7f141336f14d9b17ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 54u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x302755e2U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x00000000102541a2ULL;
    rcx = rcx + rsi;
    rcx = SlotRor64(rcx, 1u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xe70c5ff459a8df95ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 56u);
    r11 = 0x71e9fbab5424c066ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x5e395042U);
    rsi = 0x00000000bbcbcb5eULL;
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x3a4146aa43b4771dULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 15u);
    rdi = 0x7f387a10e0dbfc06ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 56u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x654d9395U);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 15u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot1B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x7d26fcb331987fecULL;
    r8 = r8 ^ r9;
    r11 = 0x80730602a3232d77ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x4e4695d1U);
    rsi = 0x000000009157418aULL;
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0xd868c6f897e4bd92ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 55u);
    rdi = 0x8fb4a0dc41a6b61aULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x5a45d47bU);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 55u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot1C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x9ddb292ad1948584ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 5u);
    r9 = 0x8a7d58d1602fa923ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000002c4385f1ULL;
    rsi = 0x1069641d3c478593ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 5u);
    rdi = 0xb57b02e13109e483ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 5u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    r8 = 0x00000000b63baac8ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 5u);
    r8 = r8 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot1D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc2dcfa54b1e664e5ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 40u);
    r9 = 0xd196c7dd5e5dfbbbULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x58f6a2abU);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000896a0abULL;
    rsi = 0xb231a5529a43fc3eULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 45u);
    rdi = 0x575ed0a78589036cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 40u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x58f6a2abU);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000008102009ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0xe55fe65507e80492ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 24u);
    r11 = 0x301c277d0228b1b8ULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r8;
    rdi = 0xffffffff00000000ULL;
    r10 = r10 & rdi;
    r10 = r10 | rsi;
    r8 = 0x000000008ef00957ULL;
    r10 = r10 ^ r8;
    rsi = 0xf68d0b2d21c20573ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 62u);
    rbx = 0x185c3f3445b5ebc5ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 24u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    r8 = r8 + 0x0000000057138cbaULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 62u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot1F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc171973211b84f3cULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 4u);
    r9 = 0x4c553e9cb7b67adcULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 49u);
    r11 = 0x36e8f251d093cb5dULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 4u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot20_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xb5a8d0784e9bbe2dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 32u);
    r9 = 0x417a38f6c09501b8ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0xead8da62U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x00000000c0589842ULL;
    r10 = r10 ^ rsi;
    rdi = 0xc3b37d95ede5f9e7ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 49u);
    rbx = 0x917350d4ef0f241dULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xead8da62U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot21_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x029f5cc4113e2d13ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 46u);
    r9 = 0x5de5d77a4c0f1f14ULL;
    r10 = r10 + r9;
    r11 = 0x00000000b5a05dbcULL;
    r10 = r10 ^ r11;
    rsi = 0xacce1393c5b041b6ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 44u);
    rdi = 0xc1cb48fa801085e0ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 46u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 44u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot22_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x243d4b2cd3a536c0ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 50u);
    r9 = 0xdb56e94ab9c4849cULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 30u);
    r11 = 0x0c06ee4c85879ea4ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 50u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 30u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot23_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xeeff6fa6b1178643ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 23u);
    r9 = 0x2fc87e953b395b3bULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x0000000092ef117fULL;
    r10 = r10 ^ rsi;
    rdi = 0xd6cb5a8963c14e95ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 54u);
    rbx = 0x5afa04e5fe7fe2d8ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 23u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 54u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot24_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x4852e438e454e620ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 53u);
    rdi = 0x6abab16f296e5568ULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000001aU);
    r11 = 0xccddcf8afbb0b40fULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRol64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x9c7680e7d79e6cc0ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 40u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 53u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000001aU);
    r11 = SlotRol64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0xc89df0458544f8e6ULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 40u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot25_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x8989951995bfa78bULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 39u);
    r11 = 0x4e9459ef527af3abULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xff73cb3bU);
    rsi = 0x00000000ba116606ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0xd5d1f3a9ecdd698dULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 54u);
    rdi = 0x9650f3e3f9c3356aULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0xfe3fd977U);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 54u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot26_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0xc0cc4ef02a7e7801ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 54u);
    r11 = 0x6ccea2fc105e579cULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xaa11ff71U);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x0000000088111341ULL;
    r10 = r10 ^ r8;
    rdi = 0x5f8d5013f9f445ebULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 24u);
    rbx = 0xb81c8a81938f863cULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 54u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0xaa11ff71U);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x0000000017f0b330ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 24u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot27_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x4ebd34e71fb867b7ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 35u);
    r11 = 0x4791c2377fbc90a1ULL;
    r10 = r10 + r11;
    r8 = 0xffffffff00000000ULL;
    rsi = r10 & 0xffffffffffffffffULL;
    rsi = rsi & r8;
    rdi = r10 & 0xffffffffffffffffULL;
    rdi >>= 48;
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ rdi;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000000c81fULL;
    rsi = 0xe7bdb4aa9e969ffbULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 58u);
    rdi = 0xabc0c655f77fc6f1ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 35u);
    rcx = rcx + r11;
    r8 = r8 & rcx;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 48;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r9;
    rcx = rcx | r8;
    rcx = rcx ^ 0x0000000000002c6fULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot28_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0xd97f67cf7435bea4ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 34u);
    r11 = 0xc553b2718d2b5dfcULL;
    r10 = r10 + r11;
    r8 = 0xffffffff00000000ULL;
    rsi = r10 & 0xffffffffffffffffULL;
    rsi = rsi & r8;
    rdi = r10 & 0xffffffffffffffffULL;
    rdi >>= 48;
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ rdi;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000000737fULL;
    rsi = 0x01f4c3a46440a392ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 1u);
    rdi = 0x1d4e3baa1e93ccdaULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 34u);
    rcx = rcx + r11;
    r8 = r8 & rcx;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 48;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r9;
    rcx = rcx | r8;
    rcx = rcx ^ 0x000000000000f3deULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 1u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot29_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x818a268b9c00c06dULL;
    r10 = r10 ^ r8;
    r10 = SlotRor64(r10, 1u);
    r9 = 0x7fd420d8ccf98895ULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x0000000004e92d58ULL;
    r11 = 0xd9e9c0394030cb34ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 55u);
    rsi = 0xcb4879b48b026843ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRor64(rcx, 1u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x0000000004e92d58ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 55u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x1bb01f08e5cfefabULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 21u);
    r9 = 0x2bc0a16120d3b3afULL;
    r10 = r10 + r9;
    r11 = 0x00000000c79ec021ULL;
    r10 = r10 ^ r11;
    rsi = 0x496953d486b92985ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 19u);
    rdi = 0xf285c9ff154adefaULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 21u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 19u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x3ae105858291dc42ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 61u);
    r9 = 0x7ac28c2180a690d1ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000001bd84b21ULL;
    rsi = 0x59bfa3cf3c7c7917ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 23u);
    rdi = 0xbe3f4620726fe18cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    r8 = 0x00000000ba6fd129ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 23u);
    r8 = r8 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot2C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xddfe697621ff0c60ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 56u);
    r9 = 0xf11611cff2b994faULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x00000000560ceb72ULL;
    r11 = 0x67457d95d3f3074bULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 26u);
    rsi = 0x02b3a3a4eb799952ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 56u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x00000000560ceb72ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 26u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x2a25cea1e98d2d04ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 25u);
    r11 = 0x33cdc7ee8a4965d8ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xb7fb6fe9U);
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)r10);
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffdU);
    r10 = r10 ^ r8;
    r8 = 0xd288436b7f561cefULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 53u);
    rsi = 0xecbbf5492e57c262ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 25u);
    rcx = rcx + r11;
    r11 = rcx & 0xffffffffffffffffULL;
    r11 >>= 32;
    r9 = 0x00000000afef6fabULL;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)r11);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)r9);
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffdU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 53u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot2E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x0967c5263acdd6fdULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 49u);
    r9 = 0xe2aa0c3e53dcb046ULL;
    r10 = r10 + r9;
    r11 = 0x00000000a03cc7c3ULL;
    r10 = r10 ^ r11;
    rsi = 0x6be3cbc2cea814beULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 27u);
    rdi = 0xbe7d43045d1e0fc5ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 27u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xca8e57246d9415d6ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 45u);
    r11 = 0xdab740fb3892b2abULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = r8 & 0x00000000ffffffffULL;
    rsi = rsi ^ r10;
    rdi = 0xffffffff00000000ULL;
    r8 = r8 & rdi;
    r8 = r8 | rsi;
    r10 = 0x0000000087a79f0fULL;
    r10 = r10 ^ r8;
    r8 = 0x097d5de6c670c8c7ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 3u);
    rsi = 0xffaa8fa44a155ea4ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x000000003dd1d553ULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 3u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot30_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xde6f2d893c8790eeULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 39u);
    r9 = 0x4fcb1f12e948e27dULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x00000000a68282c1ULL;
    r10 = r10 ^ rsi;
    rdi = 0xdea468773601108eULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 56u);
    rbx = 0xefd1cc3612eec2ceULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 56u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot31_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x2d86f727d30387d7ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 1u);
    r9 = 0x6f3e1a5dbb9f9d71ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 59u);
    r11 = 0xef89c72739141d47ULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 1u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 59u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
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
    {0u, 32u, 0u, 1u, 0u},
    {32u, 24u, 1u, 1u, 0u},
    {56u, 31u, 2u, 1u, 0u},
    {87u, 16u, 3u, 1u, 0u},
    {103u, 18u, 4u, 1u, 0u},
    {121u, 16u, 5u, 1u, 0u},
    {137u, 25u, 6u, 1u, 0u},
    {162u, 16u, 7u, 1u, 0u},
    {178u, 33u, 8u, 1u, 0u},
    {211u, 29u, 9u, 1u, 0u},
    {240u, 29u, 10u, 1u, 0u},
    {269u, 20u, 11u, 1u, 0u},
    {289u, 28u, 12u, 1u, 0u},
    {317u, 16u, 13u, 1u, 0u},
    {0u, 19u, 0u, 1u, 0u},
    {19u, 43u, 1u, 1u, 0u},
    {62u, 25u, 2u, 1u, 0u},
    {87u, 51u, 3u, 1u, 0u},
    {138u, 89u, 4u, 1u, 0u},
    {227u, 31u, 5u, 1u, 0u},
    {258u, 34u, 6u, 1u, 0u},
    {292u, 41u, 7u, 1u, 0u},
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
    {0u, 494u, 0u, 1u, 0u},
    {494u, 499u, 1u, 1u, 0u},
    {993u, 493u, 2u, 1u, 0u},
    {1486u, 369u, 3u, 1u, 0u},
    {1855u, 500u, 4u, 1u, 0u},
    {2355u, 437u, 5u, 1u, 0u},
    {2792u, 37u, 6u, 1u, 0u},
    {2829u, 22u, 7u, 1u, 0u},
    {2851u, 482u, 8u, 1u, 0u},
    {0u, 207u, 0u, 1u, 0u},
    {207u, 127u, 1u, 1u, 0u},
    {334u, 57u, 2u, 1u, 0u},
    {391u, 114u, 3u, 1u, 0u},
    {505u, 171u, 4u, 1u, 0u},
    {676u, 24u, 5u, 1u, 0u},
    {700u, 31u, 6u, 1u, 0u},
    {731u, 102u, 7u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 16u, 1u, 1u, 0u},
    {32u, 30u, 2u, 1u, 0u},
    {62u, 44u, 3u, 1u, 0u},
    {106u, 33u, 4u, 1u, 0u},
    {139u, 44u, 5u, 1u, 0u},
    {183u, 28u, 6u, 1u, 0u},
    {211u, 17u, 7u, 1u, 0u},
    {228u, 27u, 8u, 1u, 0u},
    {255u, 27u, 9u, 1u, 0u},
    {282u, 17u, 10u, 1u, 0u},
    {299u, 16u, 11u, 1u, 0u},
    {315u, 18u, 12u, 1u, 0u},
    {0u, 81u, 0u, 1u, 0u},
    {81u, 287u, 1u, 1u, 0u},
    {368u, 311u, 2u, 1u, 0u},
    {679u, 16u, 3u, 1u, 0u},
    {695u, 16u, 4u, 1u, 0u},
    {711u, 16u, 5u, 1u, 0u},
    {727u, 82u, 6u, 1u, 0u},
    {809u, 24u, 7u, 1u, 0u},
    {0u, 152u, 0u, 1u, 0u},
    {152u, 41u, 1u, 1u, 0u},
    {193u, 102u, 2u, 1u, 0u},
    {295u, 70u, 3u, 1u, 0u},
    {365u, 108u, 4u, 1u, 0u},
    {473u, 186u, 5u, 1u, 0u},
    {659u, 23u, 6u, 1u, 0u},
    {682u, 16u, 7u, 1u, 0u},
    {698u, 90u, 8u, 1u, 0u},
    {788u, 45u, 9u, 1u, 0u},
    {0u, 28u, 0u, 1u, 0u},
    {28u, 22u, 1u, 1u, 0u},
    {50u, 25u, 2u, 1u, 0u},
    {75u, 19u, 3u, 1u, 0u},
    {94u, 16u, 4u, 1u, 0u},
    {110u, 39u, 5u, 1u, 0u},
    {149u, 16u, 6u, 1u, 0u},
    {165u, 19u, 7u, 1u, 0u},
    {184u, 18u, 8u, 1u, 0u},
    {202u, 63u, 9u, 1u, 0u},
    {265u, 32u, 10u, 1u, 0u},
    {297u, 16u, 11u, 1u, 0u},
    {313u, 20u, 12u, 1u, 0u},
    {0u, 19u, 0u, 2u, 0u},
    {19u, 18u, 1u, 2u, 0u},
    {37u, 16u, 2u, 2u, 0u},
    {53u, 63u, 3u, 2u, 0u},
    {116u, 23u, 4u, 2u, 0u},
    {139u, 50u, 5u, 2u, 0u},
    {189u, 39u, 6u, 2u, 0u},
    {228u, 33u, 7u, 2u, 0u},
    {261u, 19u, 8u, 2u, 0u},
    {280u, 53u, 9u, 2u, 0u},
    {0u, 95u, 0u, 1u, 0u},
    {95u, 361u, 1u, 1u, 0u},
    {456u, 435u, 2u, 1u, 0u},
    {891u, 67u, 3u, 1u, 0u},
    {958u, 24u, 4u, 1u, 0u},
    {982u, 344u, 5u, 1u, 0u},
    {1326u, 60u, 6u, 1u, 0u},
    {1386u, 280u, 7u, 1u, 0u},
    {0u, 29u, 0u, 4u, 0u},
    {29u, 45u, 1u, 4u, 0u},
    {74u, 16u, 2u, 4u, 0u},
    {90u, 27u, 3u, 4u, 0u},
    {117u, 22u, 4u, 4u, 0u},
    {139u, 16u, 5u, 4u, 0u},
    {155u, 23u, 6u, 4u, 0u},
    {178u, 22u, 7u, 4u, 0u},
    {200u, 20u, 8u, 4u, 0u},
    {220u, 41u, 9u, 4u, 0u},
    {261u, 32u, 10u, 4u, 0u},
    {293u, 18u, 11u, 4u, 0u},
    {311u, 22u, 12u, 4u, 0u},
    {0u, 13501u, 0u, 2u, 0u},
    {13501u, 12169u, 1u, 2u, 0u},
    {25670u, 13172u, 2u, 2u, 0u},
    {38842u, 11779u, 3u, 2u, 0u},
    {50621u, 13232u, 4u, 2u, 0u},
    {63853u, 10392u, 5u, 2u, 0u},
    {74245u, 13069u, 6u, 2u, 0u},
    {87314u, 9534u, 7u, 2u, 0u},
    {96848u, 12378u, 8u, 2u, 0u},
    {0u, 31u, 0u, 1u, 0u},
    {31u, 16u, 1u, 1u, 0u},
    {47u, 51u, 2u, 1u, 0u},
    {98u, 16u, 3u, 1u, 0u},
    {114u, 41u, 4u, 1u, 0u},
    {155u, 17u, 5u, 1u, 0u},
    {172u, 138u, 6u, 1u, 0u},
    {310u, 173u, 7u, 1u, 0u},
    {483u, 334u, 8u, 1u, 0u},
    {817u, 16u, 9u, 1u, 0u},
    {0u, 20u, 0u, 1u, 0u},
    {20u, 23u, 1u, 1u, 0u},
    {43u, 16u, 2u, 1u, 0u},
    {59u, 27u, 3u, 1u, 0u},
    {86u, 17u, 4u, 1u, 0u},
    {103u, 16u, 5u, 1u, 0u},
    {119u, 51u, 6u, 1u, 0u},
    {170u, 24u, 7u, 1u, 0u},
    {194u, 17u, 8u, 1u, 0u},
    {211u, 23u, 9u, 1u, 0u},
    {234u, 31u, 10u, 1u, 0u},
    {265u, 16u, 11u, 1u, 0u},
    {281u, 17u, 12u, 1u, 0u},
    {298u, 19u, 13u, 1u, 0u},
    {317u, 16u, 14u, 1u, 0u},
    {0u, 73u, 0u, 1u, 0u},
    {73u, 49u, 1u, 1u, 0u},
    {122u, 129u, 2u, 1u, 0u},
    {251u, 314u, 3u, 1u, 0u},
    {565u, 34u, 4u, 1u, 0u},
    {599u, 266u, 5u, 1u, 0u},
    {865u, 214u, 6u, 1u, 0u},
    {1079u, 16u, 7u, 1u, 0u},
    {1095u, 69u, 8u, 1u, 0u},
    {1164u, 119u, 9u, 1u, 0u},
    {1283u, 383u, 10u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 37u, 1u, 1u, 0u},
    {53u, 23u, 2u, 1u, 0u},
    {76u, 47u, 3u, 1u, 0u},
    {123u, 19u, 4u, 1u, 0u},
    {142u, 16u, 5u, 1u, 0u},
    {158u, 69u, 6u, 1u, 0u},
    {227u, 49u, 7u, 1u, 0u},
    {276u, 20u, 8u, 1u, 0u},
    {296u, 21u, 9u, 1u, 0u},
    {317u, 16u, 10u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 18u, 0u, 1u, 0u},
    {18u, 18u, 1u, 1u, 0u},
    {36u, 18u, 2u, 1u, 0u},
    {54u, 55u, 3u, 1u, 0u},
    {109u, 46u, 4u, 1u, 0u},
    {155u, 22u, 5u, 1u, 0u},
    {177u, 34u, 6u, 1u, 0u},
    {211u, 37u, 7u, 1u, 0u},
    {248u, 22u, 8u, 1u, 0u},
    {270u, 47u, 9u, 1u, 0u},
    {317u, 16u, 10u, 1u, 0u},
    {0u, 65535u, 1u, 64u, 0u},
    {0u, 476u, 0u, 1u, 0u},
    {476u, 493u, 1u, 1u, 0u},
    {969u, 493u, 2u, 1u, 0u},
    {1462u, 350u, 3u, 1u, 0u},
    {1812u, 270u, 4u, 1u, 0u},
    {2082u, 235u, 5u, 1u, 0u},
    {2317u, 499u, 6u, 1u, 0u},
    {2816u, 300u, 7u, 1u, 0u},
    {3116u, 421u, 8u, 1u, 0u},
    {3537u, 241u, 9u, 1u, 0u},
    {3778u, 421u, 10u, 1u, 0u},
    {4199u, 82u, 11u, 1u, 0u},
    {4281u, 240u, 12u, 1u, 0u},
    {4521u, 479u, 13u, 1u, 0u},
    {0u, 151u, 0u, 1u, 0u},
    {151u, 262u, 1u, 1u, 0u},
    {413u, 428u, 2u, 1u, 0u},
    {841u, 101u, 3u, 1u, 0u},
    {942u, 490u, 4u, 1u, 0u},
    {1432u, 277u, 5u, 1u, 0u},
    {1709u, 418u, 6u, 1u, 0u},
    {2127u, 348u, 7u, 1u, 0u},
    {2475u, 278u, 8u, 1u, 0u},
    {2753u, 384u, 9u, 1u, 0u},
    {3137u, 196u, 10u, 1u, 0u},
    {0u, 19u, 0u, 1u, 0u},
    {19u, 453u, 1u, 1u, 0u},
    {472u, 321u, 2u, 1u, 0u},
    {793u, 322u, 3u, 1u, 0u},
    {1115u, 56u, 4u, 1u, 0u},
    {1171u, 445u, 5u, 1u, 0u},
    {1616u, 188u, 6u, 1u, 0u},
    {1804u, 126u, 7u, 1u, 0u},
    {1930u, 473u, 8u, 1u, 0u},
    {2403u, 486u, 9u, 1u, 0u},
    {2889u, 78u, 10u, 1u, 0u},
    {2967u, 18u, 11u, 1u, 0u},
    {2985u, 348u, 12u, 1u, 0u},
    {0u, 66u, 0u, 1u, 0u},
    {66u, 20u, 1u, 1u, 0u},
    {86u, 72u, 2u, 1u, 0u},
    {158u, 40u, 3u, 1u, 0u},
    {198u, 27u, 4u, 1u, 0u},
    {225u, 29u, 5u, 1u, 0u},
    {254u, 19u, 6u, 1u, 0u},
    {273u, 159u, 7u, 1u, 0u},
    {432u, 18u, 8u, 1u, 0u},
    {450u, 82u, 9u, 1u, 0u},
    {532u, 16u, 10u, 1u, 0u},
    {548u, 103u, 11u, 1u, 0u},
    {651u, 182u, 12u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 28u, 0u, 1u, 0u},
    {28u, 16u, 1u, 1u, 0u},
    {44u, 42u, 2u, 1u, 0u},
    {86u, 22u, 3u, 1u, 0u},
    {108u, 18u, 4u, 1u, 0u},
    {126u, 16u, 5u, 1u, 0u},
    {142u, 27u, 6u, 1u, 0u},
    {169u, 17u, 7u, 1u, 0u},
    {186u, 16u, 8u, 1u, 0u},
    {202u, 19u, 9u, 1u, 0u},
    {221u, 18u, 10u, 1u, 0u},
    {239u, 24u, 11u, 1u, 0u},
    {263u, 27u, 12u, 1u, 0u},
    {290u, 24u, 13u, 1u, 0u},
    {314u, 19u, 14u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 13322u, 0u, 2u, 0u},
    {13322u, 13553u, 1u, 2u, 0u},
    {26875u, 12674u, 2u, 2u, 0u},
    {39549u, 11492u, 3u, 2u, 0u},
    {51041u, 13500u, 4u, 2u, 0u},
    {64541u, 9102u, 5u, 2u, 0u},
    {73643u, 13010u, 6u, 2u, 0u},
    {86653u, 10957u, 7u, 2u, 0u},
    {97610u, 11616u, 8u, 2u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 32u, 0u, 1u, 0u},
    {32u, 17u, 1u, 1u, 0u},
    {49u, 22u, 2u, 1u, 0u},
    {71u, 49u, 3u, 1u, 0u},
    {120u, 65u, 4u, 1u, 0u},
    {185u, 32u, 5u, 1u, 0u},
    {217u, 63u, 6u, 1u, 0u},
    {280u, 37u, 7u, 1u, 0u},
    {317u, 16u, 8u, 1u, 0u},
    {0u, 25u, 0u, 2u, 0u},
    {25u, 42u, 1u, 2u, 0u},
    {67u, 44u, 2u, 2u, 0u},
    {111u, 16u, 3u, 2u, 0u},
    {127u, 16u, 4u, 2u, 0u},
    {143u, 19u, 5u, 2u, 0u},
    {162u, 19u, 6u, 2u, 0u},
    {181u, 33u, 7u, 2u, 0u},
    {214u, 16u, 8u, 2u, 0u},
    {230u, 33u, 9u, 2u, 0u},
    {263u, 21u, 10u, 2u, 0u},
    {284u, 16u, 11u, 2u, 0u},
    {300u, 33u, 12u, 2u, 0u},
    {0u, 67u, 0u, 1u, 0u},
    {67u, 284u, 1u, 1u, 0u},
    {351u, 270u, 2u, 1u, 0u},
    {621u, 398u, 3u, 1u, 0u},
    {1019u, 378u, 4u, 1u, 0u},
    {1397u, 487u, 5u, 1u, 0u},
    {1884u, 206u, 6u, 1u, 0u},
    {2090u, 162u, 7u, 1u, 0u},
    {2252u, 49u, 8u, 1u, 0u},
    {2301u, 483u, 9u, 1u, 0u},
    {2784u, 23u, 10u, 1u, 0u},
    {2807u, 59u, 11u, 1u, 0u},
    {2866u, 467u, 12u, 1u, 0u},
    {0u, 20u, 0u, 1u, 0u},
    {20u, 17u, 1u, 1u, 0u},
    {37u, 24u, 2u, 1u, 0u},
    {61u, 16u, 3u, 1u, 0u},
    {77u, 16u, 4u, 1u, 0u},
    {93u, 65u, 5u, 1u, 0u},
    {158u, 92u, 6u, 1u, 0u},
    {250u, 35u, 7u, 1u, 0u},
    {285u, 16u, 8u, 1u, 0u},
    {301u, 16u, 9u, 1u, 0u},
    {317u, 16u, 10u, 1u, 0u},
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
    {0u, 36u, 0u, 2u, 0u},
    {36u, 207u, 1u, 2u, 0u},
    {243u, 79u, 2u, 2u, 0u},
    {322u, 16u, 3u, 2u, 0u},
    {338u, 20u, 4u, 2u, 0u},
    {358u, 22u, 5u, 2u, 0u},
    {380u, 18u, 6u, 2u, 0u},
    {398u, 199u, 7u, 2u, 0u},
    {597u, 112u, 8u, 2u, 0u},
    {709u, 124u, 9u, 2u, 0u},
    {0u, 95u, 0u, 1u, 0u},
    {95u, 447u, 1u, 1u, 0u},
    {542u, 469u, 2u, 1u, 0u},
    {1011u, 500u, 3u, 1u, 0u},
    {1511u, 214u, 4u, 1u, 0u},
    {1725u, 476u, 5u, 1u, 0u},
    {2201u, 443u, 6u, 1u, 0u},
    {2644u, 416u, 7u, 1u, 0u},
    {3060u, 273u, 8u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 19u, 1u, 1u, 0u},
    {35u, 16u, 2u, 1u, 0u},
    {51u, 16u, 3u, 1u, 0u},
    {67u, 55u, 4u, 1u, 0u},
    {122u, 33u, 5u, 1u, 0u},
    {155u, 16u, 6u, 1u, 0u},
    {171u, 61u, 7u, 1u, 0u},
    {232u, 20u, 8u, 1u, 0u},
    {252u, 17u, 9u, 1u, 0u},
    {269u, 29u, 10u, 1u, 0u},
    {298u, 19u, 11u, 1u, 0u},
    {317u, 16u, 12u, 1u, 0u},
    {0u, 157u, 0u, 1u, 0u},
    {157u, 332u, 1u, 1u, 0u},
    {489u, 47u, 2u, 1u, 0u},
    {536u, 483u, 3u, 1u, 0u},
    {1019u, 16u, 4u, 1u, 0u},
    {1035u, 180u, 5u, 1u, 0u},
    {1215u, 339u, 6u, 1u, 0u},
    {1554u, 478u, 7u, 1u, 0u},
    {2032u, 454u, 8u, 1u, 0u},
    {2486u, 494u, 9u, 1u, 0u},
    {2980u, 141u, 10u, 1u, 0u},
    {3121u, 189u, 11u, 1u, 0u},
    {3310u, 23u, 12u, 1u, 0u},
    {0u, 128u, 0u, 2u, 0u},
    {128u, 50u, 1u, 2u, 0u},
    {178u, 160u, 2u, 2u, 0u},
    {338u, 24u, 3u, 2u, 0u},
    {362u, 25u, 4u, 2u, 0u},
    {387u, 41u, 5u, 2u, 0u},
    {428u, 80u, 6u, 2u, 0u},
    {508u, 19u, 7u, 2u, 0u},
    {527u, 114u, 8u, 2u, 0u},
    {641u, 43u, 9u, 2u, 0u},
    {684u, 112u, 10u, 2u, 0u},
    {796u, 16u, 11u, 2u, 0u},
    {812u, 21u, 12u, 2u, 0u},
    {0u, 31u, 0u, 1u, 0u},
    {31u, 36u, 1u, 1u, 0u},
    {67u, 16u, 2u, 1u, 0u},
    {83u, 16u, 3u, 1u, 0u},
    {99u, 27u, 4u, 1u, 0u},
    {126u, 31u, 5u, 1u, 0u},
    {157u, 19u, 6u, 1u, 0u},
    {176u, 22u, 7u, 1u, 0u},
    {198u, 29u, 8u, 1u, 0u},
    {227u, 17u, 9u, 1u, 0u},
    {244u, 19u, 10u, 1u, 0u},
    {263u, 16u, 11u, 1u, 0u},
    {279u, 16u, 12u, 1u, 0u},
    {295u, 38u, 13u, 1u, 0u},
    {0u, 21u, 0u, 1u, 0u},
    {21u, 16u, 1u, 1u, 0u},
    {37u, 30u, 2u, 1u, 0u},
    {67u, 20u, 3u, 1u, 0u},
    {87u, 39u, 4u, 1u, 0u},
    {126u, 16u, 5u, 1u, 0u},
    {142u, 19u, 6u, 1u, 0u},
    {161u, 16u, 7u, 1u, 0u},
    {177u, 16u, 8u, 1u, 0u},
    {193u, 28u, 9u, 1u, 0u},
    {221u, 74u, 10u, 1u, 0u},
    {295u, 22u, 11u, 1u, 0u},
    {317u, 16u, 12u, 1u, 0u},
    {0u, 32u, 0u, 1u, 0u},
    {32u, 18u, 1u, 1u, 0u},
    {50u, 16u, 2u, 1u, 0u},
    {66u, 29u, 3u, 1u, 0u},
    {95u, 27u, 4u, 1u, 0u},
    {122u, 16u, 5u, 1u, 0u},
    {138u, 28u, 6u, 1u, 0u},
    {166u, 34u, 7u, 1u, 0u},
    {200u, 31u, 8u, 1u, 0u},
    {231u, 16u, 9u, 1u, 0u},
    {247u, 31u, 10u, 1u, 0u},
    {278u, 20u, 11u, 1u, 0u},
    {298u, 16u, 12u, 1u, 0u},
    {314u, 19u, 13u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 109u, 0u, 1u, 0u},
    {109u, 74u, 1u, 1u, 0u},
    {183u, 18u, 2u, 1u, 0u},
    {201u, 80u, 3u, 1u, 0u},
    {281u, 25u, 4u, 1u, 0u},
    {306u, 78u, 5u, 1u, 0u},
    {384u, 49u, 6u, 1u, 0u},
    {433u, 108u, 7u, 1u, 0u},
    {541u, 31u, 8u, 1u, 0u},
    {572u, 81u, 9u, 1u, 0u},
    {653u, 24u, 10u, 1u, 0u},
    {677u, 140u, 11u, 1u, 0u},
    {817u, 16u, 12u, 1u, 0u},
    {0u, 222u, 0u, 1u, 0u},
    {222u, 26u, 1u, 1u, 0u},
    {248u, 16u, 2u, 1u, 0u},
    {264u, 37u, 3u, 1u, 0u},
    {301u, 133u, 4u, 1u, 0u},
    {434u, 48u, 5u, 1u, 0u},
    {482u, 250u, 6u, 1u, 0u},
    {732u, 22u, 7u, 1u, 0u},
    {754u, 17u, 8u, 1u, 0u},
    {771u, 46u, 9u, 1u, 0u},
    {817u, 16u, 10u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 22u, 0u, 2u, 0u},
    {22u, 20u, 1u, 2u, 0u},
    {42u, 17u, 2u, 2u, 0u},
    {59u, 19u, 3u, 2u, 0u},
    {78u, 22u, 4u, 2u, 0u},
    {100u, 20u, 5u, 2u, 0u},
    {120u, 16u, 6u, 2u, 0u},
    {136u, 27u, 7u, 2u, 0u},
    {163u, 16u, 8u, 2u, 0u},
    {179u, 31u, 9u, 2u, 0u},
    {210u, 19u, 10u, 2u, 0u},
    {229u, 37u, 11u, 2u, 0u},
    {266u, 25u, 12u, 2u, 0u},
    {291u, 26u, 13u, 2u, 0u},
    {317u, 16u, 14u, 2u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 48u, 1u, 1u, 0u},
    {64u, 57u, 2u, 1u, 0u},
    {121u, 45u, 3u, 1u, 0u},
    {166u, 16u, 4u, 1u, 0u},
    {182u, 68u, 5u, 1u, 0u},
    {250u, 39u, 6u, 1u, 0u},
    {289u, 81u, 7u, 1u, 0u},
    {370u, 97u, 8u, 1u, 0u},
    {467u, 35u, 9u, 1u, 0u},
    {502u, 63u, 10u, 1u, 0u},
    {565u, 68u, 11u, 1u, 0u},
    {633u, 178u, 12u, 1u, 0u},
    {811u, 22u, 13u, 1u, 0u},
    {0u, 26u, 0u, 1u, 0u},
    {26u, 50u, 1u, 1u, 0u},
    {76u, 69u, 2u, 1u, 0u},
    {145u, 64u, 3u, 1u, 0u},
    {209u, 50u, 4u, 1u, 0u},
    {259u, 33u, 5u, 1u, 0u},
    {292u, 23u, 6u, 1u, 0u},
    {315u, 18u, 7u, 1u, 0u},
};
inline const SlotInfo* FindSlotInfo(uint32_t slot) noexcept {
    static constexpr SlotInfo kInfo[0x32] = {
        {0xfc28u, 0x130u, 333u, 0u, 14u}, // 0x00
        {0xfc30u, 0xd0u, 333u, 14u, 8u}, // 0x01
        {0xfc38u, 0xf0u, 5000u, 22u, 10u}, // 0x02
        {0xfc40u, 0xe0u, 3333u, 32u, 9u}, // 0x03
        {0xfc48u, 0xd0u, 833u, 41u, 8u}, // 0x04
        {0xfc50u, 0x120u, 333u, 49u, 13u}, // 0x05
        {0xfc58u, 0xd0u, 833u, 62u, 8u}, // 0x06
        {0xfc60u, 0xf0u, 833u, 70u, 10u}, // 0x07
        {0xfc68u, 0x120u, 333u, 80u, 13u}, // 0x08
        {0xfc70u, 0xf0u, 333u, 93u, 10u}, // 0x09
        {0xfc78u, 0xd0u, 1666u, 103u, 8u}, // 0x0a
        {0xfc80u, 0x120u, 333u, 111u, 13u}, // 0x0b
        {0xfc88u, 0xe0u, 109226u, 124u, 9u}, // 0x0c
        {0xfc90u, 0xf0u, 833u, 133u, 10u}, // 0x0d
        {0xfc98u, 0x140u, 333u, 143u, 15u}, // 0x0e
        {0xfca0u, 0x100u, 1666u, 158u, 11u}, // 0x0f
        {0xfca8u, 0x100u, 333u, 169u, 11u}, // 0x10
        {0xfcb0u, 0x60u, 16u, 180u, 1u}, // 0x11
        {0xfcb8u, 0x100u, 333u, 181u, 11u}, // 0x12
        {0xfcc0u, 0x60u, 0u, 192u, 1u}, // 0x13
        {0xfcc8u, 0x130u, 5000u, 193u, 14u}, // 0x14
        {0xfcd0u, 0x100u, 3333u, 207u, 11u}, // 0x15
        {0xfcd8u, 0x120u, 3333u, 218u, 13u}, // 0x16
        {0xfce0u, 0x120u, 833u, 231u, 13u}, // 0x17
        {0xfce8u, 0x60u, 16u, 244u, 1u}, // 0x18
        {0xfcf0u, 0x140u, 333u, 245u, 15u}, // 0x19
        {0xfcf8u, 0x60u, 16u, 260u, 1u}, // 0x1a
        {0xfd00u, 0xe0u, 109226u, 261u, 9u}, // 0x1b
        {0xfd08u, 0x60u, 16u, 270u, 1u}, // 0x1c
        {0xfd10u, 0xe0u, 333u, 271u, 9u}, // 0x1d
        {0xfd18u, 0x120u, 333u, 280u, 13u}, // 0x1e
        {0xfd20u, 0x120u, 3333u, 293u, 13u}, // 0x1f
        {0xfd28u, 0x100u, 333u, 306u, 11u}, // 0x20
        {0xfd30u, 0xf0u, 5000u, 317u, 10u}, // 0x21
        {0xfd38u, 0xf0u, 833u, 327u, 10u}, // 0x22
        {0xfd40u, 0xe0u, 3333u, 337u, 9u}, // 0x23
        {0xfd48u, 0x120u, 333u, 346u, 13u}, // 0x24
        {0xfd50u, 0x120u, 3333u, 359u, 13u}, // 0x25
        {0xfd58u, 0x120u, 833u, 372u, 13u}, // 0x26
        {0xfd60u, 0x130u, 333u, 385u, 14u}, // 0x27
        {0xfd68u, 0x120u, 333u, 399u, 13u}, // 0x28
        {0xfd70u, 0x130u, 333u, 412u, 14u}, // 0x29
        {0xfd78u, 0x60u, 16u, 426u, 1u}, // 0x2a
        {0xfd80u, 0x60u, 16u, 427u, 1u}, // 0x2b
        {0xfd88u, 0x120u, 833u, 428u, 13u}, // 0x2c
        {0xfd90u, 0x100u, 833u, 441u, 11u}, // 0x2d
        {0xfd98u, 0x60u, 16u, 452u, 1u}, // 0x2e
        {0xfda0u, 0x140u, 333u, 453u, 15u}, // 0x2f
        {0xfda8u, 0x130u, 833u, 468u, 14u}, // 0x30
        {0xfdb0u, 0xd0u, 333u, 482u, 8u}, // 0x31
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
} // namespace dfcoord::slots
