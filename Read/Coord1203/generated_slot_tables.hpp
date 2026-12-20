/* Auto-generated from live anon callback transform code (2026-12-20). */
#pragma once
#include <cstdint>
#include <cstring>
namespace dfcoord::slots {
static inline uint64_t SlotRol64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v << n) | (v >> (64u - n))) : v; }
static inline uint64_t SlotRor64(uint64_t v, unsigned n) noexcept { n &= 63u; return n ? ((v >> n) | (v << (64u - n))) : v; }
static inline uint32_t SlotRol32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v << n) | (v >> (32u - n))) : v; }
static inline uint32_t SlotRor32(uint32_t v, unsigned n) noexcept { n &= 31u; return n ? ((v >> n) | (v << (32u - n))) : v; }
static inline void Slot01_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x35858bda23a68023ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 44u);
    r9 = 0x58be38685f1420c6ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000005401b423ULL;
    rsi = 0xdcd40fb80463becdULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 56u);
    rdi = 0x82da89e86502479cULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 44u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    r8 = 0x00000000d1449800ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 56u);
    r8 = r8 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot03_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x449e9eb5a936c5caULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 22u);
    r11 = 0x2c3f9e5de158e81dULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = r8 & 0x00000000ffffffffULL;
    rsi = rsi ^ r10;
    rdi = 0xffffffff00000000ULL;
    r8 = r8 & rdi;
    r8 = r8 | rsi;
    r10 = 0x00000000c48ba6cbULL;
    r10 = r10 ^ r8;
    r8 = 0xc24d323914b115dcULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 49u);
    rsi = 0x85762f3b332df478ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 22u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x000000007a35565dULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot04_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xccc8d5e83825b3ccULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 58u);
    r11 = 0xf49827955e3198c1ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x58d798c0U);
    rsi = 0x00000000c0427bb7ULL;
    r10 = (uint32_t)((uint32_t)r10 + (uint32_t)rsi);
    r10 = r10 ^ r8;
    r8 = 0x0f3fc427af023a3dULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 4u);
    rdi = 0xd383306301d3e788ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 58u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x418c6abcU);
    r9 = (uint32_t)((uint32_t)r9 + (uint32_t)rsi);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 4u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot05_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xb8c6712c42b77ff0ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 15u);
    r11 = 0x9ee9ac6c11e1d45fULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x09908492U);
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)r10);
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffdU);
    r10 = r10 ^ r8;
    r8 = 0xbd1b6a7fc9061e9fULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 48u);
    rsi = 0x8252b088a3aa8824ULL;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 15u);
    r10 = r10 ^ rsi;
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x56267588U);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)r9);
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffdU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 48u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot06_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    r11 = 0x77044bcff15e848dULL;
    r9 = r9 ^ r11;
    r9 = SlotRol64(r9, 16u);
    rsi = 0x21bcf71002c885c8ULL;
    r9 = r9 + rsi;
    r10 = r9 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rcx = 0x00000000a8732783ULL;
    rcx = rcx ^ r10;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x1dbb533a9ba1d3bfULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 8u);
    r8 = r8 ^ r11;
    r8 = SlotRol64(r8, 16u);
    r8 = r8 + rsi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = rcx ^ 0x000000004d36aa06ULL;
    rcx = SlotRol64(rcx, (unsigned)(rcx & 0xffu));
    r11 = 0xe68c182e6382eb14ULL;
    r10 = r10 ^ r11;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 8u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot07_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x93d4b3b2cdc64981ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 55u);
    r11 = 0x6fce36cc6a7020c2ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0x5566006cU);
    r10 = (uint32_t)((uint32_t)r10 + 0x42eaccfdU);
    r10 = r10 ^ r8;
    r8 = 0xad36b86da700d0c1ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 44u);
    rsi = 0x56db5e6f49a2a1daULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 55u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0xc679c5acU);
    r9 = (uint32_t)((uint32_t)r9 + 0x42eaccfdU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 44u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot08_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r11 = lo; r8 = hi;
    rsi = 0x6e13d92c13516ad8ULL;
    r11 = r11 ^ rsi;
    r11 = SlotRol64(r11, 8u);
    rdi = 0x915e5bbf4e3f786fULL;
    r11 = r11 + rdi;
    rcx = r11 & 0xffffffffffffffffULL;
    rcx >>= 32;
    r9 = 0x00000000af3f97f9ULL;
    rcx = rcx ^ r9;
    rcx = SlotRor64(rcx, (unsigned)(rcx & 0xffu));
    r10 = rcx & 0x00000000ffffffffULL;
    r10 = r10 ^ r11;
    r11 = 0x6c3e5141611d5c6bULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 28u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 8u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    r9 = r9 + 0x0000000000391feeULL;
    r9 = r9 ^ rcx;
    rcx = r9 & 0x00000000ffffffffULL;
    r9 = SlotRor64(r9, (unsigned)(rcx & 0xffu));
    rsi = 0x35dad4472f9e2fd2ULL;
    r10 = r10 ^ rsi;
    rcx = r9 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 28u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot09_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xa0561ff9f372931bULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 9u);
    r11 = 0x9336090aeb147609ULL;
    r8 = r8 + r11;
    rsi = r8 & 0xffffffffffffffffULL;
    rsi >>= 32;
    r10 = 0x00000000968137d6ULL;
    r10 = (uint32_t)((uint32_t)r10 ^ (uint32_t)rsi);
    r10 = (uint32_t)((uint32_t)r10 + 0x1f38b5efU);
    r10 = r10 ^ r8;
    r8 = 0xa6a58abb5b32946bULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 42u);
    rsi = 0x87d0354923c65a6aULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 9u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x97cb9644U);
    r9 = (uint32_t)((uint32_t)r9 + 0x1f38b5efU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 42u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot0C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xc306736b2b44319dULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 61u);
    r9 = 0x7b255d1b6237620bULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x40ad2cf4U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x00000000ff57f3dbULL;
    r10 = r10 ^ rsi;
    rdi = 0xc10c89e87b097f65ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 49u);
    rbx = 0x21e6f5c07bfa6034ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x40ad2cf4U);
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
static inline void Slot0D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xa5f444d027016cefULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 3u);
    r9 = 0x87c955c85f0c9ec6ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x0000000002446840ULL;
    rsi = 0x8952ef0857a52818ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 35u);
    rdi = 0x7329485c95f28ab7ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 3u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000012004307ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 35u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x8a83701539a1d6edULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 1u);
    r9 = 0x02e3de62b8cd2360ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0xc5ea01d0U);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000007b57febfULL;
    rsi = 0xb656582dbc44d1beULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 46u);
    rdi = 0x29a8e7dffb7af248ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 1u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xc5ea01d0U);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000007b57febfULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 46u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot0F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0xceb502003c06f80bULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 42u);
    r11 = 0x549260b7ff0439cbULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xf3c58dddU);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x00000000c0010c14ULL;
    r10 = r10 ^ r8;
    rdi = 0x820a9e6e513ec107ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 33u);
    rbx = 0xf5be7e15e527330bULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 42u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0xf3c58dddU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x0000000033847538ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 33u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot10_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xdba838b85fe5237aULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 11u);
    r9 = 0x1695de58b78a00fdULL;
    r10 = r10 + r9;
    r11 = 0x00000000bd9effb7ULL;
    r10 = r10 ^ r11;
    rsi = 0xd9c01d49ae3831ecULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 55u);
    rdi = 0x42e19a7f74ab57c5ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 11u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 55u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot11_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x4b1320b3815bf327ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 3u);
    r9 = 0x86f036d984360c0dULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000002d3dc0f4ULL;
    r11 = 0x310df7fbed86ce03ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 13u);
    rsi = 0x7c587a1a18d41ea1ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 3u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000002d3dc0f4ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 13u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot12_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xebf368476f1cba37ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 25u);
    r9 = 0x2f4320f9e1113206ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 32u);
    r11 = 0xb5d3bcdef1c8aafeULL;
    r10 = r10 ^ r11;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 25u);
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 32u);
    rcx = rcx ^ r11;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot13_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x520891d265d370b0ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 45u);
    r9 = 0xdba5735e14bbe76eULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x773ac52cU);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    rsi = 0x000000009af73ff3ULL;
    r10 = r10 ^ rsi;
    rdi = 0x9a678b5b9ded9b66ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 39u);
    rbx = 0x7a39a7e9735c78a5ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 45u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x773ac52cU);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ rsi;
    rcx = rcx + rdi;
    rcx = SlotRol64(rcx, 39u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot15_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x76bca7465051a4c7ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 15u);
    r11 = 0x9f6d15ef1b1f756eULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 & 0x2eb7a588U);
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    rdi = 0x00000000d5ecff77ULL;
    r10 = (rdi + 0x00000000000cff80ULL) & 0xffffffffffffffffULL;
    r10 = r10 ^ r8;
    r8 = 0x63b599c3b947e06bULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 25u);
    rbx = 0x9f218cfd38bdd75fULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 15u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0x2eb7a588U);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ rdi;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 25u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot16_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x76690914eac896b1ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 10u);
    r11 = 0x14a1507a1ed47e9aULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xabdecb5cU);
    r10 = (uint32_t)((uint32_t)r10 * (uint32_t)r10);
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffdU);
    r10 = r10 ^ r8;
    r8 = 0xbd0ee79fa7bbb1d0ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 48u);
    rsi = 0x7b6d665fd3a9b25bULL;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 10u);
    r10 = r10 ^ rsi;
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ 0x5b03fc64U);
    r9 = (uint32_t)((uint32_t)r9 * (uint32_t)r9);
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffdU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 48u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot17_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x1ebbacf06d9d526bULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 35u);
    r11 = 0xc78cef8a6bcc967dULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = 0x00000000c8644692ULL;
    r10 = (uint32_t)((uint32_t)r10 ^ (uint32_t)rsi);
    r10 = (uint32_t)((uint32_t)r10 * 0xffad8b1eU);
    r10 = r10 ^ r8;
    r8 = 0xdba613948f9020faULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 55u);
    rdi = 0xbed665a7d3b1bf1aULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 35u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)rsi);
    r9 = (uint32_t)((uint32_t)r9 * 0xffad8b1eU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 55u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot18_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x655dd321fc3258c2ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 6u);
    r11 = 0x8c8fbf7fe329293eULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x1f0b40f0U);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x00000000eefdbf4fULL;
    r10 = r10 ^ r8;
    rdi = 0x8212e6ed53db6af8ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 33u);
    rbx = 0xf2a44bb99bd24282ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 6u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0x1f0b40f0U);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x000000000cff4050ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 33u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot19_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x8c39d33d9686cb81ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 57u);
    rdi = 0x735c5a5fb1302f8dULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000003bU);
    r11 = 0x3391332dae359e92ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRol64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x90accc9d9dd0b284ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 37u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 57u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000003bU);
    r11 = SlotRol64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0x6ece58a6a948d6caULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 37u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    const auto lane = [](uint64_t v, uint64_t cx) noexcept {
        v ^= 0x1ead71ae8786c837ULL; v = SlotRol64(v, 0x25u); v += 0xca61c2c70d0b05b3ULL;
        const uint64_t x1 = v >> 32;
        const uint64_t x2 = (v & 0xffffffffULL) ^ x1;
        uint64_t x0 = (v & 0xffffffff00000000ULL) | (x2 & 0xffffffffULL);
        x0 ^= cx; x0 += 0xfce15e596e0f72fdULL; x0 ^= 0x191f04c9bf6247f9ULL; return x0;
    };
    outLo = lane(lo, 0x00000000d9ffd7fbULL); outHi = lane(hi, 0x00000000c0bfdbecULL);
}
static inline void Slot1C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x1cee0f9d26bdecb1ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 53u);
    r9 = 0x6a30702a8e1a92e1ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000001e1d9b90ULL;
    rsi = 0x71abc140c9a552bdULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 29u);
    rdi = 0xe1c8d9183a8e89c9ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 53u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x0000000044022870ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 29u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0xdca8c694e4fde0edULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 23u);
    r9 = 0x2f4647b2314f68e3ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0xc553fa2eU);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000003abe55d5ULL;
    rsi = 0xc0f408d7946cd74dULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 49u);
    rdi = 0x2e4d62c97aa17918ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 23u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xc553fa2eU);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000003abe55d5ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 49u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot1F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0xed47ebb080ce9685ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 53u);
    r11 = 0xeaa2193298c0e834ULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r8;
    rdi = 0xffffffff00000000ULL;
    r10 = r10 & rdi;
    r10 = r10 | rsi;
    r8 = 0x00000000a331bdddULL;
    r10 = r10 ^ r8;
    rsi = 0xa6786fe96bdfdfb2ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 42u);
    rbx = 0x9f6db6918b14f4e0ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 53u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rdi;
    rcx = rcx | r11;
    r8 = r8 + 0x000000000ff15b73ULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rsi;
    r8 = SlotRol64(r8, 42u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot20_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x768fc06b104cb978ULL;
    r10 = r10 ^ r8;
    r10 = SlotRor64(r10, 1u);
    r9 = 0x7f8912e80e4a09ddULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x000000004b97d7b7ULL;
    r11 = 0x0fbb8d5269fbec4fULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 4u);
    rsi = 0x233c936de0ae9a00ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRor64(rcx, 1u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x000000004b97d7b7ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 4u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot21_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xc459c1a53e64f608ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 18u);
    r11 = 0x252703e384cfe5e4ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xc3325bd7U);
    r10 = (uint32_t)((uint32_t)r10 + 0x46bf8ee8U);
    r10 = r10 ^ r8;
    r8 = 0xe5e2f968c86e14d6ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 58u);
    rsi = 0x94af976ecbb97719ULL;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 18u);
    r10 = r10 ^ rsi;
    rcx = rcx + r11;
    r11 = rcx & 0xffffffffffffffffULL;
    r11 >>= 32;
    r9 = 0x00000000b584804aULL;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)r11);
    r9 = (uint32_t)((uint32_t)r9 + 0x46bf8ee8U);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 58u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot22_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x79d2a676a5ed7dc0ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 9u);
    r9 = 0x921f663f65fc996dULL;
    r10 = r10 + r9;
    r10 = r10 ^ 0x00000000744f0084ULL;
    r11 = 0x258a9917a4931f43ULL;
    r10 = r10 + r11;
    r10 = SlotRol64(r10, 10u);
    rsi = 0x093152118e63d306ULL;
    r10 = r10 ^ rsi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 9u);
    rcx = rcx + r9;
    rcx = rcx ^ 0x00000000744f0084ULL;
    rcx = rcx + r11;
    rcx = SlotRol64(rcx, 10u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot23_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x6d9fe79c5d6a71d8ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 44u);
    r9 = 0xd9b9864aa17b8b14ULL;
    r10 = r10 + r9;
    r11 = 0x00000000efdfffceULL;
    r10 = r10 ^ r11;
    rsi = 0x0a44e997f0efa481ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 3u);
    rdi = 0xbe815955c3e33ad5ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 44u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 3u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot24_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r9 = lo; r8 = hi;
    rsi = 0x0d4ff67536dcfba9ULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 26u);
    rdi = 0x352f27ea62beb26aULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000003cU);
    r11 = 0x60d1437ebb73c1c2ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRor64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x9ff60c34217dc1aeULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 40u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 26u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000020U);
    r11 = SlotRor64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0x0815592946c0ef3cULL;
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
    r9 = lo; r8 = hi;
    rsi = 0x8ffa8b0b2346eb7bULL;
    r9 = r9 ^ rsi;
    r9 = SlotRol64(r9, 17u);
    rdi = 0xa2a5add9079758a5ULL;
    r9 = r9 + rdi;
    rcx = r9 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x0000001fU);
    r11 = 0x39c0d809a5864209ULL;
    r10 = r11 & 0xffffffffffffffffULL;
    r10 = SlotRor64(r10, (unsigned)(rcx & 0xffu));
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ r9;
    r9 = 0x357c06717e956472ULL;
    r10 = r10 + r9;
    r10 = SlotRol64(r10, 14u);
    r8 = r8 ^ rsi;
    r8 = SlotRol64(r8, 17u);
    r8 = r8 + rdi;
    rcx = r8 & 0xffffffffffffffffULL;
    rcx >>= 32;
    rcx = (uint32_t)((uint32_t)rcx ^ 0x00000033U);
    r11 = SlotRor64(r11, (unsigned)(rcx & 0xffu));
    rsi = 0x224240df0263bc23ULL;
    r10 = r10 ^ rsi;
    rcx = r11 & 0x00000000ffffffffULL;
    rcx = rcx ^ r8;
    rcx = rcx + r9;
    rcx = SlotRol64(rcx, 14u);
    rcx = rcx ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot26_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xd2d89b1163c18625ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 7u);
    r11 = 0x0e3d3ae83acfc067ULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    rdi = 0x00000000afff0f7eULL;
    r10 = (rdi + 0x0000000040003080ULL) & 0xffffffffffffffffULL;
    r10 = r10 ^ r8;
    r8 = 0x15ecf0c0f68df517ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 6u);
    rbx = 0xf273c1765afb0602ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 7u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ rdi;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 6u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot27_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x24d6d237a1d76cfcULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 14u);
    r9 = 0x1d08a6685b646e15ULL;
    r10 = r10 + r9;
    r11 = 0x00000000974abbc5ULL;
    r10 = r10 ^ r11;
    rsi = 0x94e83a5ac02bfb46ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 38u);
    rdi = 0x601e7ca46b1481f1ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 14u);
    rcx = rcx + r9;
    rcx = rcx ^ r11;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 38u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot28_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x1cd046dd169bde13ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 37u);
    r11 = 0xca0c0b5825684a06ULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0xa2d68bbbU);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x00000000a2560b33ULL;
    r10 = r10 ^ r8;
    rdi = 0x2420159b9603b901ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 10u);
    rbx = 0x74c1be6ebe0329f7ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 37u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0xa2d68bbbU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x0000000000807fefULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 10u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot29_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x59c9e7626c2dd311ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 48u);
    r11 = 0xe08466fcbe2c684bULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 & 0xde5d198dU);
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    rdi = 0x00000000e5e7fe73ULL;
    r10 = (rdi + 0x000000000403f87fULL) & 0xffffffffffffffffULL;
    r10 = r10 ^ r8;
    r8 = 0xf3cb210d5fd78710ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 61u);
    rbx = 0x57beb82898f271c1ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 48u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0xde5d198dU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ rdi;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 61u);
    rcx = rcx ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2A_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r8 = 0x3be63a3683d97ac0ULL;
    r10 = r10 ^ r8;
    r10 = SlotRol64(r10, 22u);
    r9 = 0x2dbf4abb206fefc6ULL;
    r10 = r10 + r9;
    r11 = r10 & 0xffffffffffffffffULL;
    r11 >>= 32;
    r11 = (uint32_t)((uint32_t)r11 & 0x3592ec9dU);
    rsi = r10 & 0x00000000ffffffffULL;
    rsi = rsi ^ r11;
    r11 = 0xffffffff00000000ULL;
    r10 = r10 & r11;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000002490ec88ULL;
    rsi = 0xcae39d0147cade4bULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 51u);
    rdi = 0x0d692a78f3772753ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r8;
    rcx = SlotRol64(rcx, 22u);
    rcx = rcx + r9;
    r8 = rcx & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x3592ec9dU);
    r9 = rcx & 0x00000000ffffffffULL;
    r9 = r9 ^ r8;
    rcx = rcx & r11;
    rcx = rcx | r9;
    rcx = rcx ^ 0x000000002490ec88ULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 51u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2B_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x8b704efa77ca5eb7ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 56u);
    r11 = 0x71fe9ab54cb0b03eULL;
    r10 = r10 + r11;
    r8 = r10 & 0xffffffffffffffffULL;
    r8 >>= 32;
    r8 = (uint32_t)((uint32_t)r8 & 0x5f8b10afU);
    rdi = r10 & 0x00000000ffffffffULL;
    rdi = rdi ^ r8;
    rsi = 0xffffffff00000000ULL;
    r10 = r10 & rsi;
    r10 = r10 | rdi;
    r8 = 0x00000000b87eff70ULL;
    r10 = r10 ^ r8;
    rdi = 0x898409e74e3891f7ULL;
    r10 = r10 + rdi;
    r10 = SlotRol64(r10, 35u);
    rbx = 0x481aa5e9a5de8f30ULL;
    r10 = r10 ^ rbx;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 56u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 & 0x5f8b10afU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    r8 = r8 + 0x000000002900efebULL;
    r8 = r8 ^ rcx;
    r8 = r8 + rdi;
    r8 = SlotRol64(r8, 35u);
    r8 = r8 ^ rbx;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r8;
}
static inline void Slot2C_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x9e8463ebb7e877edULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 29u);
    r11 = 0xba2898ac030b881fULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    rsi = 0x000000009fcc561bULL;
    r10 = (uint32_t)((uint32_t)r10 ^ (uint32_t)rsi);
    r10 = (uint32_t)((uint32_t)r10 + 0x30fc336fU);
    r10 = r10 ^ r8;
    r8 = 0x7bd393242956f661ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 31u);
    rdi = 0xd346dc21df587f6aULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 29u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 32;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)rsi);
    r9 = (uint32_t)((uint32_t)r9 + 0x30fc336fU);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 31u);
    r9 = r9 ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot2D_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0x2aa136e27d3accceULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 21u);
    r11 = 0xaa29f05efef824caULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 32;
    r10 = (uint32_t)((uint32_t)r10 ^ 0xd88e3170U);
    r10 = (uint32_t)((uint32_t)r10 + 0x5e30f125U);
    r10 = r10 ^ r8;
    r8 = 0xa2b4a52f2171f973ULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 41u);
    rsi = 0x70fb08bbfeda9ea8ULL;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 21u);
    r10 = r10 ^ rsi;
    rcx = rcx + r11;
    r11 = rcx & 0xffffffffffffffffULL;
    r11 >>= 32;
    r9 = 0x0000000091ab3136ULL;
    r9 = (uint32_t)((uint32_t)r9 ^ (uint32_t)r11);
    r9 = (uint32_t)((uint32_t)r9 + 0x5e30f125U);
    r9 = r9 ^ rcx;
    r9 = r9 + r8;
    r9 = SlotRol64(r9, 41u);
    r9 = r9 ^ rsi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = r9;
}
static inline void Slot2E_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r8 = lo; rcx = hi;
    r9 = 0xff92a0c234c90857ULL;
    r8 = r8 ^ r9;
    r8 = SlotRol64(r8, 11u);
    r11 = 0x96cf7e18af441a3dULL;
    r8 = r8 + r11;
    r10 = r8 & 0xffffffffffffffffULL;
    r10 >>= 31;
    r10 = (uint32_t)((uint32_t)r10 & 0xfffffffeU);
    rdi = r8 & 0x00000000ffffffffULL;
    rdi = rdi ^ r10;
    rsi = 0xffffffff00000000ULL;
    r8 = r8 & rsi;
    r8 = r8 | rdi;
    r10 = 0x000000008a870292ULL;
    r10 = r10 ^ r8;
    r8 = 0xefd3b7e70851970fULL;
    r10 = r10 + r8;
    r10 = SlotRol64(r10, 60u);
    rdi = 0x15cb0034e4294ef6ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 11u);
    rcx = rcx + r11;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 31;
    r9 = (uint32_t)((uint32_t)r9 & 0xfffffffeU);
    r11 = rcx & 0x00000000ffffffffULL;
    r11 = r11 ^ r9;
    rcx = rcx & rsi;
    rcx = rcx | r11;
    rcx = rcx ^ 0x000000001d93d838ULL;
    rcx = rcx + r8;
    rcx = SlotRol64(rcx, 60u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline void Slot2F_Arx(uint64_t lo, uint64_t hi, uint64_t& outLo, uint64_t& outHi) noexcept {
    uint64_t rax=0,rbx=0,rcx=0,rdx=0,rsi=0,rdi=0,rbp=0,rsp=0,r8=0,r9=0,r10=0,r11=0,r12=0,r13=0,r14=0,r15=0;
    r10 = lo; rcx = hi;
    r9 = 0x5b10e3da07968d16ULL;
    r10 = r10 ^ r9;
    r10 = SlotRol64(r10, 37u);
    r11 = 0xcbcd91a532b51098ULL;
    r10 = r10 + r11;
    r8 = 0xffffffff00000000ULL;
    rsi = r10 & 0xffffffffffffffffULL;
    rsi = rsi & r8;
    rdi = r10 & 0xffffffffffffffffULL;
    rdi >>= 55;
    r10 = r10 & 0x00000000ffffffffULL;
    r10 = r10 ^ rdi;
    r10 = r10 | rsi;
    r10 = r10 ^ 0x000000000000011eULL;
    rsi = 0x15256b6a904c2560ULL;
    r10 = r10 + rsi;
    r10 = SlotRol64(r10, 6u);
    rdi = 0xfdc27539655b0a04ULL;
    r10 = r10 ^ rdi;
    rcx = rcx ^ r9;
    rcx = SlotRol64(rcx, 37u);
    rcx = rcx + r11;
    r8 = r8 & rcx;
    r9 = rcx & 0xffffffffffffffffULL;
    r9 >>= 55;
    rcx = rcx & 0x00000000ffffffffULL;
    rcx = rcx ^ r9;
    rcx = rcx | r8;
    rcx = rcx ^ 0x00000000000001ccULL;
    rcx = rcx + rsi;
    rcx = SlotRol64(rcx, 6u);
    rcx = rcx ^ rdi;
    (void)rax; (void)rbx; (void)rcx; (void)rdx; (void)rsi; (void)rdi; (void)rbp; (void)rsp; (void)r8; (void)r9; (void)r10; (void)r11; (void)r12; (void)r13; (void)r14; (void)r15;
    outLo = r10; outHi = rcx;
}
static inline bool ApplySlotArx(uint32_t slot, const uint8_t in[16], uint8_t out[16]) noexcept {
    uint64_t lo = 0, hi = 0, olo = 0, ohi = 0;
    std::memcpy(&lo, in, 8); std::memcpy(&hi, in + 8, 8);
    switch (slot) {
    case 0x01: Slot01_Arx(lo, hi, olo, ohi); break;
    case 0x03: Slot03_Arx(lo, hi, olo, ohi); break;
    case 0x04: Slot04_Arx(lo, hi, olo, ohi); break;
    case 0x05: Slot05_Arx(lo, hi, olo, ohi); break;
    case 0x06: Slot06_Arx(lo, hi, olo, ohi); break;
    case 0x07: Slot07_Arx(lo, hi, olo, ohi); break;
    case 0x08: Slot08_Arx(lo, hi, olo, ohi); break;
    case 0x09: Slot09_Arx(lo, hi, olo, ohi); break;
    case 0x0c: Slot0C_Arx(lo, hi, olo, ohi); break;
    case 0x0d: Slot0D_Arx(lo, hi, olo, ohi); break;
    case 0x0e: Slot0E_Arx(lo, hi, olo, ohi); break;
    case 0x0f: Slot0F_Arx(lo, hi, olo, ohi); break;
    case 0x10: Slot10_Arx(lo, hi, olo, ohi); break;
    case 0x11: Slot11_Arx(lo, hi, olo, ohi); break;
    case 0x12: Slot12_Arx(lo, hi, olo, ohi); break;
    case 0x13: Slot13_Arx(lo, hi, olo, ohi); break;
    case 0x15: Slot15_Arx(lo, hi, olo, ohi); break;
    case 0x16: Slot16_Arx(lo, hi, olo, ohi); break;
    case 0x17: Slot17_Arx(lo, hi, olo, ohi); break;
    case 0x18: Slot18_Arx(lo, hi, olo, ohi); break;
    case 0x19: Slot19_Arx(lo, hi, olo, ohi); break;
    case 0x1a: Slot1A_Arx(lo, hi, olo, ohi); break;
    case 0x1c: Slot1C_Arx(lo, hi, olo, ohi); break;
    case 0x1d: Slot1D_Arx(lo, hi, olo, ohi); break;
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
    default: return false;
    }
    std::memcpy(out, &olo, 8); std::memcpy(out + 8, &ohi, 8);
    return true;
}
struct SlotSegment { uint16_t start, count; uint8_t chunk, stride; uint16_t local0; };
struct SlotInfo { uint16_t map_off, key_off, cap; uint32_t seg_begin, seg_count; };
static constexpr SlotSegment kSlotSegments[] = {
    {0u, 3333u, 0u, 1u, 0u},
    {0u, 103u, 0u, 1u, 0u},
    {103u, 479u, 1u, 1u, 0u},
    {582u, 430u, 2u, 1u, 0u},
    {1012u, 412u, 3u, 1u, 0u},
    {1424u, 440u, 4u, 1u, 0u},
    {1864u, 497u, 5u, 1u, 0u},
    {2361u, 268u, 6u, 1u, 0u},
    {2629u, 174u, 7u, 1u, 0u},
    {2803u, 432u, 8u, 1u, 0u},
    {3235u, 203u, 9u, 1u, 0u},
    {3438u, 500u, 10u, 1u, 0u},
    {3938u, 368u, 11u, 1u, 0u},
    {4306u, 308u, 12u, 1u, 0u},
    {4614u, 28u, 13u, 1u, 0u},
    {4642u, 358u, 14u, 1u, 0u},
    {0u, 25u, 0u, 1u, 0u},
    {25u, 24u, 1u, 1u, 0u},
    {49u, 68u, 2u, 1u, 0u},
    {117u, 18u, 3u, 1u, 0u},
    {135u, 16u, 4u, 1u, 0u},
    {151u, 16u, 5u, 1u, 0u},
    {167u, 83u, 6u, 1u, 0u},
    {250u, 33u, 7u, 1u, 0u},
    {283u, 50u, 8u, 1u, 0u},
    {0u, 44u, 0u, 1u, 0u},
    {44u, 17u, 1u, 1u, 0u},
    {61u, 45u, 2u, 1u, 0u},
    {106u, 84u, 3u, 1u, 0u},
    {190u, 18u, 4u, 1u, 0u},
    {208u, 48u, 5u, 1u, 0u},
    {256u, 19u, 6u, 1u, 0u},
    {275u, 19u, 7u, 1u, 0u},
    {294u, 39u, 8u, 1u, 0u},
    {0u, 35u, 0u, 1u, 0u},
    {35u, 27u, 1u, 1u, 0u},
    {62u, 43u, 2u, 1u, 0u},
    {105u, 50u, 3u, 1u, 0u},
    {155u, 58u, 4u, 1u, 0u},
    {213u, 33u, 5u, 1u, 0u},
    {246u, 21u, 6u, 1u, 0u},
    {267u, 40u, 7u, 1u, 0u},
    {307u, 26u, 8u, 1u, 0u},
    {0u, 48u, 0u, 1u, 0u},
    {48u, 88u, 1u, 1u, 0u},
    {136u, 246u, 2u, 1u, 0u},
    {382u, 19u, 3u, 1u, 0u},
    {401u, 21u, 4u, 1u, 0u},
    {422u, 90u, 5u, 1u, 0u},
    {512u, 16u, 6u, 1u, 0u},
    {528u, 165u, 7u, 1u, 0u},
    {693u, 101u, 8u, 1u, 0u},
    {794u, 39u, 9u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 296u, 0u, 1u, 0u},
    {296u, 388u, 1u, 1u, 0u},
    {684u, 142u, 2u, 1u, 0u},
    {826u, 486u, 3u, 1u, 0u},
    {1312u, 34u, 4u, 1u, 0u},
    {1346u, 245u, 5u, 1u, 0u},
    {1591u, 16u, 6u, 1u, 0u},
    {1607u, 59u, 7u, 1u, 0u},
    {0u, 32u, 0u, 1u, 0u},
    {32u, 254u, 1u, 1u, 0u},
    {286u, 65u, 2u, 1u, 0u},
    {351u, 20u, 3u, 1u, 0u},
    {371u, 81u, 4u, 1u, 0u},
    {452u, 18u, 5u, 1u, 0u},
    {470u, 324u, 6u, 1u, 0u},
    {794u, 106u, 7u, 1u, 0u},
    {900u, 57u, 8u, 1u, 0u},
    {957u, 101u, 9u, 1u, 0u},
    {1058u, 336u, 10u, 1u, 0u},
    {1394u, 132u, 11u, 1u, 0u},
    {1526u, 19u, 12u, 1u, 0u},
    {1545u, 121u, 13u, 1u, 0u},
    {0u, 124u, 0u, 1u, 0u},
    {124u, 18u, 1u, 1u, 0u},
    {142u, 16u, 2u, 1u, 0u},
    {158u, 131u, 3u, 1u, 0u},
    {289u, 219u, 4u, 1u, 0u},
    {508u, 25u, 5u, 1u, 0u},
    {533u, 80u, 6u, 1u, 0u},
    {613u, 107u, 7u, 1u, 0u},
    {720u, 113u, 8u, 1u, 0u},
    {0u, 377u, 0u, 1u, 0u},
    {377u, 22u, 1u, 1u, 0u},
    {399u, 68u, 2u, 1u, 0u},
    {467u, 168u, 3u, 1u, 0u},
    {635u, 439u, 4u, 1u, 0u},
    {1074u, 400u, 5u, 1u, 0u},
    {1474u, 60u, 6u, 1u, 0u},
    {1534u, 271u, 7u, 1u, 0u},
    {1805u, 468u, 8u, 1u, 0u},
    {2273u, 82u, 9u, 1u, 0u},
    {2355u, 458u, 10u, 1u, 0u},
    {2813u, 49u, 11u, 1u, 0u},
    {2862u, 471u, 12u, 1u, 0u},
    {0u, 17u, 0u, 1u, 0u},
    {17u, 20u, 1u, 1u, 0u},
    {37u, 19u, 2u, 1u, 0u},
    {56u, 74u, 3u, 1u, 0u},
    {130u, 22u, 4u, 1u, 0u},
    {152u, 55u, 5u, 1u, 0u},
    {207u, 44u, 6u, 1u, 0u},
    {251u, 16u, 7u, 1u, 0u},
    {267u, 50u, 8u, 1u, 0u},
    {317u, 16u, 9u, 1u, 0u},
    {0u, 479u, 0u, 1u, 0u},
    {479u, 363u, 1u, 1u, 0u},
    {842u, 102u, 2u, 1u, 0u},
    {944u, 433u, 3u, 1u, 0u},
    {1377u, 489u, 4u, 1u, 0u},
    {1866u, 59u, 5u, 1u, 0u},
    {1925u, 435u, 6u, 1u, 0u},
    {2360u, 175u, 7u, 1u, 0u},
    {2535u, 427u, 8u, 1u, 0u},
    {2962u, 371u, 9u, 1u, 0u},
    {0u, 23u, 0u, 1u, 0u},
    {23u, 16u, 1u, 1u, 0u},
    {39u, 25u, 2u, 1u, 0u},
    {64u, 17u, 3u, 1u, 0u},
    {81u, 34u, 4u, 1u, 0u},
    {115u, 20u, 5u, 1u, 0u},
    {135u, 27u, 6u, 1u, 0u},
    {162u, 21u, 7u, 1u, 0u},
    {183u, 24u, 8u, 1u, 0u},
    {207u, 17u, 9u, 1u, 0u},
    {224u, 46u, 10u, 1u, 0u},
    {270u, 22u, 11u, 1u, 0u},
    {292u, 17u, 12u, 1u, 0u},
    {309u, 24u, 13u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 56u, 0u, 1u, 0u},
    {56u, 35u, 1u, 1u, 0u},
    {91u, 93u, 2u, 1u, 0u},
    {184u, 16u, 3u, 1u, 0u},
    {200u, 16u, 4u, 1u, 0u},
    {216u, 48u, 5u, 1u, 0u},
    {264u, 27u, 6u, 1u, 0u},
    {291u, 22u, 7u, 1u, 0u},
    {313u, 20u, 8u, 1u, 0u},
    {0u, 25u, 0u, 1u, 0u},
    {25u, 16u, 1u, 1u, 0u},
    {41u, 32u, 2u, 1u, 0u},
    {73u, 34u, 3u, 1u, 0u},
    {107u, 39u, 4u, 1u, 0u},
    {146u, 36u, 5u, 1u, 0u},
    {182u, 16u, 6u, 1u, 0u},
    {198u, 88u, 7u, 1u, 0u},
    {286u, 47u, 8u, 1u, 0u},
    {0u, 485u, 0u, 1u, 0u},
    {485u, 486u, 1u, 1u, 0u},
    {971u, 497u, 2u, 1u, 0u},
    {1468u, 488u, 3u, 1u, 0u},
    {1956u, 500u, 4u, 1u, 0u},
    {2456u, 254u, 5u, 1u, 0u},
    {2710u, 257u, 6u, 1u, 0u},
    {2967u, 406u, 7u, 1u, 0u},
    {3373u, 499u, 8u, 1u, 0u},
    {3872u, 131u, 9u, 1u, 0u},
    {4003u, 497u, 10u, 1u, 0u},
    {4500u, 500u, 11u, 1u, 0u},
    {0u, 144u, 0u, 1u, 0u},
    {144u, 23u, 1u, 1u, 0u},
    {167u, 59u, 2u, 1u, 0u},
    {226u, 161u, 3u, 1u, 0u},
    {387u, 19u, 4u, 1u, 0u},
    {406u, 230u, 5u, 1u, 0u},
    {636u, 40u, 6u, 1u, 0u},
    {676u, 157u, 7u, 1u, 0u},
    {0u, 19u, 0u, 1u, 0u},
    {19u, 22u, 1u, 1u, 0u},
    {41u, 16u, 2u, 1u, 0u},
    {57u, 27u, 3u, 1u, 0u},
    {84u, 16u, 4u, 1u, 0u},
    {100u, 23u, 5u, 1u, 0u},
    {123u, 16u, 6u, 1u, 0u},
    {139u, 18u, 7u, 1u, 0u},
    {157u, 27u, 8u, 1u, 0u},
    {184u, 29u, 9u, 1u, 0u},
    {213u, 18u, 10u, 1u, 0u},
    {231u, 21u, 11u, 1u, 0u},
    {252u, 22u, 12u, 1u, 0u},
    {274u, 34u, 13u, 1u, 0u},
    {308u, 25u, 14u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {0u, 328u, 0u, 1u, 0u},
    {328u, 37u, 1u, 1u, 0u},
    {365u, 469u, 2u, 1u, 0u},
    {834u, 335u, 3u, 1u, 0u},
    {1169u, 256u, 4u, 1u, 0u},
    {1425u, 216u, 5u, 1u, 0u},
    {1641u, 165u, 6u, 1u, 0u},
    {1806u, 16u, 7u, 1u, 0u},
    {1822u, 483u, 8u, 1u, 0u},
    {2305u, 131u, 9u, 1u, 0u},
    {2436u, 453u, 10u, 1u, 0u},
    {2889u, 444u, 11u, 1u, 0u},
    {0u, 30u, 0u, 1u, 0u},
    {30u, 50u, 1u, 1u, 0u},
    {80u, 86u, 2u, 1u, 0u},
    {166u, 35u, 3u, 1u, 0u},
    {201u, 22u, 4u, 1u, 0u},
    {223u, 141u, 5u, 1u, 0u},
    {364u, 16u, 6u, 1u, 0u},
    {380u, 141u, 7u, 1u, 0u},
    {521u, 20u, 8u, 1u, 0u},
    {541u, 76u, 9u, 1u, 0u},
    {617u, 19u, 10u, 1u, 0u},
    {636u, 27u, 11u, 1u, 0u},
    {663u, 60u, 12u, 1u, 0u},
    {723u, 82u, 13u, 1u, 0u},
    {805u, 28u, 14u, 1u, 0u},
    {0u, 32u, 0u, 1u, 0u},
    {32u, 20u, 1u, 1u, 0u},
    {52u, 20u, 2u, 1u, 0u},
    {72u, 106u, 3u, 1u, 0u},
    {178u, 52u, 4u, 1u, 0u},
    {230u, 211u, 5u, 1u, 0u},
    {441u, 23u, 6u, 1u, 0u},
    {464u, 152u, 7u, 1u, 0u},
    {616u, 217u, 8u, 1u, 0u},
    {0u, 26u, 0u, 1u, 0u},
    {26u, 31u, 1u, 1u, 0u},
    {57u, 25u, 2u, 1u, 0u},
    {82u, 26u, 3u, 1u, 0u},
    {108u, 29u, 4u, 1u, 0u},
    {137u, 47u, 5u, 1u, 0u},
    {184u, 19u, 6u, 1u, 0u},
    {203u, 20u, 7u, 1u, 0u},
    {223u, 31u, 8u, 1u, 0u},
    {254u, 50u, 9u, 1u, 0u},
    {304u, 29u, 10u, 1u, 0u},
    {0u, 76u, 0u, 1u, 0u},
    {76u, 89u, 1u, 1u, 0u},
    {165u, 34u, 2u, 1u, 0u},
    {199u, 110u, 3u, 1u, 0u},
    {309u, 124u, 4u, 1u, 0u},
    {433u, 277u, 5u, 1u, 0u},
    {710u, 30u, 6u, 1u, 0u},
    {740u, 27u, 7u, 1u, 0u},
    {767u, 66u, 8u, 1u, 0u},
    {0u, 21u, 0u, 1u, 0u},
    {21u, 16u, 1u, 1u, 0u},
    {37u, 16u, 2u, 1u, 0u},
    {53u, 30u, 3u, 1u, 0u},
    {83u, 22u, 4u, 1u, 0u},
    {105u, 159u, 5u, 1u, 0u},
    {264u, 16u, 6u, 1u, 0u},
    {280u, 68u, 7u, 1u, 0u},
    {348u, 78u, 8u, 1u, 0u},
    {426u, 84u, 9u, 1u, 0u},
    {510u, 42u, 10u, 1u, 0u},
    {552u, 197u, 11u, 1u, 0u},
    {749u, 32u, 12u, 1u, 0u},
    {781u, 22u, 13u, 1u, 0u},
    {803u, 30u, 14u, 1u, 0u},
    {0u, 28u, 0u, 1u, 0u},
    {28u, 17u, 1u, 1u, 0u},
    {45u, 16u, 2u, 1u, 0u},
    {61u, 67u, 3u, 1u, 0u},
    {128u, 21u, 4u, 1u, 0u},
    {149u, 16u, 5u, 1u, 0u},
    {165u, 104u, 6u, 1u, 0u},
    {269u, 16u, 7u, 1u, 0u},
    {285u, 25u, 8u, 1u, 0u},
    {310u, 23u, 9u, 1u, 0u},
    {0u, 34u, 0u, 1u, 0u},
    {34u, 26u, 1u, 1u, 0u},
    {60u, 186u, 2u, 1u, 0u},
    {246u, 47u, 3u, 1u, 0u},
    {293u, 42u, 4u, 1u, 0u},
    {335u, 22u, 5u, 1u, 0u},
    {357u, 20u, 6u, 1u, 0u},
    {377u, 81u, 7u, 1u, 0u},
    {458u, 116u, 8u, 1u, 0u},
    {574u, 55u, 9u, 1u, 0u},
    {629u, 204u, 10u, 1u, 0u},
    {0u, 171u, 0u, 1u, 0u},
    {171u, 256u, 1u, 1u, 0u},
    {427u, 139u, 2u, 1u, 0u},
    {566u, 449u, 3u, 1u, 0u},
    {1015u, 244u, 4u, 1u, 0u},
    {1259u, 435u, 5u, 1u, 0u},
    {1694u, 379u, 6u, 1u, 0u},
    {2073u, 72u, 7u, 1u, 0u},
    {2145u, 38u, 8u, 1u, 0u},
    {2183u, 498u, 9u, 1u, 0u},
    {2681u, 344u, 10u, 1u, 0u},
    {3025u, 308u, 11u, 1u, 0u},
    {0u, 20u, 0u, 1u, 0u},
    {20u, 500u, 1u, 1u, 0u},
    {520u, 328u, 2u, 1u, 0u},
    {848u, 61u, 3u, 1u, 0u},
    {909u, 500u, 4u, 1u, 0u},
    {1409u, 27u, 5u, 1u, 0u},
    {1436u, 104u, 6u, 1u, 0u},
    {1540u, 448u, 7u, 1u, 0u},
    {1988u, 173u, 8u, 1u, 0u},
    {2161u, 223u, 9u, 1u, 0u},
    {2384u, 446u, 10u, 1u, 0u},
    {2830u, 437u, 11u, 1u, 0u},
    {3267u, 66u, 12u, 1u, 0u},
    {0u, 26u, 0u, 1u, 0u},
    {26u, 43u, 1u, 1u, 0u},
    {69u, 22u, 2u, 1u, 0u},
    {91u, 16u, 3u, 1u, 0u},
    {107u, 22u, 4u, 1u, 0u},
    {129u, 16u, 5u, 1u, 0u},
    {145u, 16u, 6u, 1u, 0u},
    {161u, 16u, 7u, 1u, 0u},
    {177u, 18u, 8u, 1u, 0u},
    {195u, 38u, 9u, 1u, 0u},
    {233u, 20u, 10u, 1u, 0u},
    {253u, 17u, 11u, 1u, 0u},
    {270u, 18u, 12u, 1u, 0u},
    {288u, 20u, 13u, 1u, 0u},
    {308u, 25u, 14u, 1u, 0u},
    {0u, 61u, 0u, 1u, 0u},
    {61u, 17u, 1u, 1u, 0u},
    {78u, 16u, 2u, 1u, 0u},
    {94u, 18u, 3u, 1u, 0u},
    {112u, 16u, 4u, 1u, 0u},
    {128u, 41u, 5u, 1u, 0u},
    {169u, 29u, 6u, 1u, 0u},
    {198u, 18u, 7u, 1u, 0u},
    {216u, 47u, 8u, 1u, 0u},
    {263u, 40u, 9u, 1u, 0u},
    {303u, 30u, 10u, 1u, 0u},
    {0u, 28u, 0u, 1u, 0u},
    {28u, 16u, 1u, 1u, 0u},
    {44u, 36u, 2u, 1u, 0u},
    {80u, 26u, 3u, 1u, 0u},
    {106u, 18u, 4u, 1u, 0u},
    {124u, 36u, 5u, 1u, 0u},
    {160u, 22u, 6u, 1u, 0u},
    {182u, 35u, 7u, 1u, 0u},
    {217u, 24u, 8u, 1u, 0u},
    {241u, 17u, 9u, 1u, 0u},
    {258u, 17u, 10u, 1u, 0u},
    {275u, 42u, 11u, 1u, 0u},
    {317u, 16u, 12u, 1u, 0u},
    {0u, 75u, 0u, 2u, 0u},
    {75u, 64u, 1u, 2u, 0u},
    {139u, 30u, 2u, 2u, 0u},
    {169u, 63u, 3u, 2u, 0u},
    {232u, 26u, 4u, 2u, 0u},
    {258u, 115u, 5u, 2u, 0u},
    {373u, 100u, 6u, 2u, 0u},
    {473u, 63u, 7u, 2u, 0u},
    {536u, 121u, 8u, 2u, 0u},
    {657u, 21u, 9u, 2u, 0u},
    {678u, 16u, 10u, 2u, 0u},
    {694u, 32u, 11u, 2u, 0u},
    {726u, 16u, 12u, 2u, 0u},
    {742u, 17u, 13u, 2u, 0u},
    {759u, 74u, 14u, 2u, 0u},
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
    {0u, 16u, 0u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
    {16u, 19u, 1u, 1u, 0u},
    {35u, 17u, 2u, 1u, 0u},
    {52u, 27u, 3u, 1u, 0u},
    {79u, 22u, 4u, 1u, 0u},
    {101u, 17u, 5u, 1u, 0u},
    {118u, 16u, 6u, 1u, 0u},
    {134u, 16u, 7u, 1u, 0u},
    {150u, 19u, 8u, 1u, 0u},
    {169u, 28u, 9u, 1u, 0u},
    {197u, 44u, 10u, 1u, 0u},
    {241u, 19u, 11u, 1u, 0u},
    {260u, 23u, 12u, 1u, 0u},
    {283u, 16u, 13u, 1u, 0u},
    {299u, 34u, 14u, 1u, 0u},
    {0u, 16u, 0u, 1u, 0u},
};
inline const SlotInfo* FindSlotInfo(uint32_t slot) noexcept {
    static constexpr SlotInfo kInfo[0x30] = {
        {0u, 0u, 0u, 0u, 0u},
        {0x30u, 0xe0u, 3333u, 0u, 1u}, // 0x01
        {0u, 0u, 0u, 0u, 0u},
        {0x40u, 0x140u, 5000u, 1u, 15u}, // 0x03
        {0x48u, 0xe0u, 333u, 16u, 9u}, // 0x04
        {0x50u, 0xe0u, 333u, 25u, 9u}, // 0x05
        {0x58u, 0xe0u, 333u, 34u, 9u}, // 0x06
        {0x60u, 0xf0u, 833u, 43u, 10u}, // 0x07
        {0x68u, 0x60u, 16u, 53u, 1u}, // 0x08
        {0x70u, 0x60u, 16u, 54u, 1u}, // 0x09
        {0u, 0u, 0u, 0u, 0u},
        {0u, 0u, 0u, 0u, 0u},
        {0x88u, 0xd0u, 1666u, 55u, 8u}, // 0x0c
        {0x90u, 0x130u, 1666u, 63u, 14u}, // 0x0d
        {0x98u, 0xe0u, 833u, 77u, 9u}, // 0x0e
        {0xa0u, 0x120u, 3333u, 86u, 13u}, // 0x0f
        {0xa8u, 0xf0u, 333u, 99u, 10u}, // 0x10
        {0xb0u, 0xf0u, 3333u, 109u, 10u}, // 0x11
        {0xb8u, 0x130u, 333u, 119u, 14u}, // 0x12
        {0xc0u, 0x60u, 16u, 133u, 1u}, // 0x13
        {0u, 0u, 0u, 0u, 0u},
        {0xd0u, 0x60u, 16u, 134u, 1u}, // 0x15
        {0xd8u, 0xe0u, 333u, 135u, 9u}, // 0x16
        {0xe0u, 0xe0u, 333u, 144u, 9u}, // 0x17
        {0xe8u, 0x110u, 5000u, 153u, 12u}, // 0x18
        {0xf0u, 0xd0u, 833u, 165u, 8u}, // 0x19
        {0xf8u, 0x140u, 333u, 173u, 15u}, // 0x1a
        {0u, 0u, 0u, 0u, 0u},
        {0x108u, 0x60u, 16u, 188u, 1u}, // 0x1c
        {0x110u, 0x110u, 3333u, 189u, 12u}, // 0x1d
        {0u, 0u, 0u, 0u, 0u},
        {0x120u, 0x140u, 833u, 201u, 15u}, // 0x1f
        {0x128u, 0xe0u, 833u, 216u, 9u}, // 0x20
        {0x130u, 0x100u, 333u, 225u, 11u}, // 0x21
        {0x138u, 0xe0u, 833u, 236u, 9u}, // 0x22
        {0x140u, 0x140u, 833u, 245u, 15u}, // 0x23
        {0x148u, 0xf0u, 333u, 260u, 10u}, // 0x24
        {0x150u, 0x100u, 833u, 270u, 11u}, // 0x25
        {0x158u, 0x110u, 3333u, 281u, 12u}, // 0x26
        {0x160u, 0x120u, 3333u, 293u, 13u}, // 0x27
        {0x168u, 0x140u, 333u, 306u, 15u}, // 0x28
        {0x170u, 0x100u, 333u, 321u, 11u}, // 0x29
        {0x178u, 0x120u, 333u, 332u, 13u}, // 0x2a
        {0x180u, 0x140u, 833u, 345u, 15u}, // 0x2b
        {0x188u, 0xf0u, 5000u, 360u, 10u}, // 0x2c
        {0x190u, 0x60u, 16u, 370u, 1u}, // 0x2d
        {0x198u, 0x140u, 333u, 371u, 15u}, // 0x2e
        {0x1a0u, 0x60u, 16u, 386u, 1u}, // 0x2f
    };
    return slot < 0x30 && kInfo[slot].seg_count ? &kInfo[slot] : nullptr;
}
static constexpr const char* kSlotReasons[0x30] = {
    nullptr,
    "ace-shadow-slot01-decoded",
    nullptr,
    "ace-shadow-slot03-decoded",
    "ace-shadow-slot04-decoded",
    "ace-shadow-slot05-decoded",
    "ace-shadow-slot06-decoded",
    "ace-shadow-slot07-decoded",
    "ace-shadow-slot08-decoded",
    "ace-shadow-slot09-decoded",
    nullptr,
    nullptr,
    "ace-shadow-slot0C-decoded",
    "ace-shadow-slot0D-decoded",
    "ace-shadow-slot0E-decoded",
    "ace-shadow-slot0F-decoded",
    "ace-shadow-slot10-decoded",
    "ace-shadow-slot11-decoded",
    "ace-shadow-slot12-decoded",
    "ace-shadow-slot13-decoded",
    nullptr,
    "ace-shadow-slot15-decoded",
    "ace-shadow-slot16-decoded",
    "ace-shadow-slot17-decoded",
    "ace-shadow-slot18-decoded",
    "ace-shadow-slot19-decoded",
    "ace-shadow-slot1A-decoded",
    nullptr,
    "ace-shadow-slot1C-decoded",
    "ace-shadow-slot1D-decoded",
    nullptr,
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
};
} // namespace dfcoord::slots
