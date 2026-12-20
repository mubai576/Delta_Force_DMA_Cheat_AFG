#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace local_scatter {
struct Request {
    std::uint64_t address;
    void* buffer;
    std::size_t size;
    std::size_t bytesRead=0;
    bool ok=false;
};
class Batch {
    struct Entry { std::vector<unsigned char> bytes; bool ok=false; };
    mutable std::vector<Request> requests_;
    std::map<std::uint64_t,Entry> entries_;
    std::size_t allocated_=0;
    std::uint64_t identity_=0;
    static constexpr std::size_t MaxBytes=256u*1024u*1024u;
public:
    void Clear() { entries_.clear();allocated_=0;identity_=0; }
    bool Prepare(std::uint64_t address,std::size_t size) {
        if (!size || size>MaxBytes || address<0x10000 || address>0x7FFFFFFFFFFFULL ||
            size-1>0x7FFFFFFFFFFFULL-address || entries_.size()>=262144) return false;
        auto& entry=entries_[address];
        if (size>entry.bytes.size()) {
            const auto added=size-entry.bytes.size();
            if (added>MaxBytes-allocated_) return false;
            entry.bytes.resize(size);allocated_+=added;
        }
        entry.ok=false;identity_=0;
        return true;
    }
    template<class Reader,class Identity>
    void Execute(std::uint64_t identity,Reader&& reader,Identity&& current) {
        identity_=identity;
        requests_.clear();
        requests_.reserve(entries_.size());
        for (auto& item:entries_) {
            item.second.ok=false;
            std::fill(item.second.bytes.begin(),item.second.bytes.end(),static_cast<unsigned char>(0));
            requests_.push_back({item.first,item.second.bytes.data(),item.second.bytes.size(),0,false});
        }
        if (!identity) return;
        reader(requests_);
        const bool stable=current()==identity;
        std::size_t index=0;
        for (auto& item:entries_) {
            const auto& result=requests_[index++];
            item.second.ok=stable && result.ok && result.bytesRead==item.second.bytes.size();
            if (!item.second.ok) std::fill(item.second.bytes.begin(),item.second.bytes.end(),static_cast<unsigned char>(0));
        }
        if (!stable) identity_=0;
    }
    bool Read(std::uint64_t address,void* output,std::size_t size,std::size_t& bytesRead,
              std::uint64_t identity) const {
        bytesRead=0;
        if (!output || !size || size>MaxBytes) return false;
        std::memset(output,0,size);
        if (!identity || identity!=identity_) return false;
        auto entry=entries_.upper_bound(address);
        while (entry!=entries_.begin()) {
            --entry;
            const auto offset=address-entry->first;
            if (!entry->second.ok || offset>entry->second.bytes.size() ||
                size>entry->second.bytes.size()-offset) continue;
            std::memcpy(output,entry->second.bytes.data()+offset,size);
            bytesRead=size;
            return true;
        }
        return false;
    }
};
}
