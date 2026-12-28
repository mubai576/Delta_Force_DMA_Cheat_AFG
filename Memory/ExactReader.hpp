#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace exact_memory {
// 完整读取适配器：虚拟模式直接读取，物理模式按页翻译后分段读取；
// 回调必须表示全部字节成功，不能以补零伪装成功。
// Callback success must mean a complete read, without zero-padding failures.
// Translation is deliberately performed per virtual page and never cached here.
template<class VirtualRead, class Translate, class PhysicalRead>
bool Read(std::uint64_t address, void* buffer, std::size_t size, bool physicalMode,
    VirtualRead&& virtualRead, Translate&& translate, PhysicalRead&& physicalRead) {
    constexpr std::uint64_t maxAddress=0x7FFFFFFFFFFFULL;
    if (!buffer || !size || address<0x10000 || address>maxAddress ||
        size-1>maxAddress-address || size>0xFFFFFFFFULL) return false;
    if (!physicalMode) return virtualRead(address,buffer,size);
    auto output=static_cast<unsigned char*>(buffer);
    while (size) {
        const auto chunk=(std::min)(size,std::size_t(0x1000-(address&0xFFF)));
        std::uint64_t physical=0;
        if (!translate(address,physical) || !physicalRead(physical,output,chunk)) return false;
        address+=chunk; output+=chunk; size-=chunk;
    }
    return true;
}
} // namespace exact_memory
