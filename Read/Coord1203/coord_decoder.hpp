#pragma once
#include "coord_types.hpp"
#include "coord_backend.hpp"
#include "coord_key.hpp"
#include "coord_offsets.hpp"
#include <cstring>
#include <vector>
#include <unordered_set>

// 2026-12-03 read-only reconstruction for the current dispatcher and bank routes.
// This is an external read-only candidate: the game protects its key chain with
// a TLS guard; repeated reads below cannot replace that guard or prevent ABA.
namespace coord_new {
using Address = dfcoord::Address;
struct Result { bool ok=false; bool transformed=false; dfcoord::Block value{}; const char* reason="unsupported"; Address error_address=0; std::uint32_t key_step=0; std::uint32_t sample_attempts=0, generation=0; Address context=0; std::uint64_t key=0, aux=0; coord_20261105::Block source_input{}; };
inline bool Ptr(Address p) { return p>=0x10000 && p<=0x7FFFFFFFFFFFULL; }
struct Watch {
    struct Item { Address address; std::vector<std::uint8_t> bytes; };
    const dfcoord::Reader& reader; std::vector<Item> items;
    bool bytes(Address a, void* out, size_t n) {
        if (!n || !Ptr(a) || n-1 > 0x7FFFFFFFFFFFULL-a || !reader(a,out,n)) return false;
        Item item{a,std::vector<std::uint8_t>(n)};
        std::memcpy(item.bytes.data(),out,n); items.push_back(std::move(item)); return true;
    }
    template<class T> bool get(Address a,T& v) { return bytes(a,&v,sizeof(v)); }
    bool stable() const {
        for (const auto& i:items) { std::vector<std::uint8_t> b(i.bytes.size());
            if (!reader(i.address,b.data(),b.size()) || b!=i.bytes) return false; }
        return true;
    }
};

inline Result DecodeFastInline(const dfcoord::Reader& reader, Address base,
                               Address root, Address tls) {
    Result r{}; Watch w{reader,{}};
    if(!Ptr(root) || root>0x7FFFFFFFFFFFULL-0x244){r.reason="invalid root";return r;}
    if(!Ptr(tls)){r.reason="requires --tid with readable game TLS";return r;}
    unsigned char h[4]{}; coord_20261105::Block in{};
    if(!w.bytes(root+0x240,h,4)||!w.bytes(root+0x220,in.data(),in.size())){r.reason="input unreadable";return r;}
    unsigned index=h[0]|(unsigned(h[1])<<8), bankIndex=index>>13, selector=(h[3]>>3)&1;
    if(!h[2]||index==0xffff){r.reason="not in old caller encrypted branch";return r;}
    if(!(h[3]&1)||bankIndex==6){r.reason="different dispatch path unsupported";return r;}
    Address bank=base+coord_current::BankBaseRva+coord_current::BankStride*bankIndex,backend=0,context=0,table=0,desc=0,guard=0;
    std::uint8_t bankFlag=0,ctxFlag=0,guardIndex=0,init=0,descFlag=0;
    std::uint32_t threadBank=0;
    if(!w.get(bank+coord_current::BankCallbackFlagOffset,bankFlag)||!w.get(base+coord_current::BackendGlobalRva,backend)||!w.get(bank+coord_current::ContextPrimaryOffset,context)||!Ptr(context)||
       !w.get(context+0xc,ctxFlag)||!w.get(context+0x1c,guardIndex)||!w.get(tls+0x80+8ULL*guardIndex,guard)) {
        r.reason="dispatch context unreadable";return r;
    }
    if(bankFlag || backend!=base+coord_current::ExpectedBackendRva || ctxFlag || !Ptr(guard)) {
        r.reason="not fast-inline dispatch";return r;
    }
    if(selector && (!w.get(tls+0x350,init)||!init||!w.get(tls+0x160,threadBank)||threadBank!=bankIndex)) {
        r.reason="snapshot path or TLS not initialized";return r;
    }
    if(!w.get(bank+coord_current::MetadataTablesOffset+0x18ULL*selector,table)||!Ptr(table)){r.reason="metadata table unreadable";return r;}
    Address record=table+0x28ULL*(index&0xfff); std::uint16_t size=0;
    if(!w.get(record+0x18,desc)||!Ptr(desc)||!w.get(desc+3,descFlag)||!w.get(record+8,size)){
        r.reason="metadata unreadable";return r;
    }
    if(!(descFlag&4)) { if(!w.stable()){r.reason="snapshot changed";return r;} std::memcpy(r.value.bytes.data(),in.data(),16);r.ok=true;r.reason="fast-inline unchanged (candidate)";return r; }
    const auto key_result = coord_20261105::ReadKey3189410(
        [&](Address a, void* out, std::size_t n) { return w.bytes(a, out, n); }, context);
    if (!key_result) {
        r.error_address = key_result.fault_address;
        r.key_step = key_result.step;
        // A failed key read isn't automatically a corrupt chain: preserve a
        // distinct observed-change result where the preceding reads differ.
        r.reason = w.stable() ? coord_20261105::KeyStatusName(key_result.status)
                              : "key data changed during read";
        return r;
    }
    const auto key = key_result.key;
    auto out=coord_20261105::DecodeBackend3187660(in,key,(std::uint64_t(size)<<48)|desc);
    if(!w.stable()){r.reason="snapshot changed";return r;}
    std::memcpy(r.value.bytes.data(),out.data(),16);r.ok=true;r.transformed=true;r.reason="fast-inline (candidate, not game-verified)";return r;
}

// Read-only reconstruction of the current-value arithmetic shared by the
// bankIndex!=6 fast route and the bankIndex==6 dedicated route.  It never calls
// a game function; both key samples and every routing input must remain stable.
inline Result DecodeCurrentValue(const dfcoord::Reader& reader, Address base,
                                 Address root) {
    Result r{};
    Watch w{reader,{}};
    if (!Ptr(base) || !Ptr(root) || root > 0x7FFFFFFFFFFFULL - 0x244) {
        r.reason="invalid root/module"; return r;
    }

    std::array<std::uint8_t,4> h{};
    coord_20261105::Block input{};
    if (!w.bytes(root+0x240,h.data(),h.size()) ||
        !w.bytes(root+0x220,input.data(),input.size())) {
        r.reason="current-value input unreadable"; return r;
    }
    const unsigned index=h[0]|(unsigned(h[1])<<8);
    if (!h[2] || index==0xffff) { r.reason="handler left encrypted branch"; return r; }
    if (!(h[3]&1)) {
        const auto output=coord_20261105::DecodeBackend3187660(input,index,index);
        if (!w.stable()) { r.reason="direct-index input changed"; return r; }
        std::memcpy(r.value.bytes.data(),output.data(),16);
        r.ok=true; r.transformed=true; r.reason="direct-index"; return r;
    }

    const unsigned bank_index=index>>13;
    const unsigned entry_index=index&0xfff;
    const unsigned selector=(h[3]>>3)&1;
    const Address bank=base+coord_current::BankBaseRva+
                       coord_current::BankStride*bank_index;
    Address table=0;
    std::array<std::uint8_t,0x28> record{};
    if (!w.get(bank+coord_current::MetadataTablesOffset+0x18ULL*selector,table) ||
        !Ptr(table) || !w.bytes(table+0x28ULL*entry_index,record.data(),record.size())) {
        r.reason="current-value metadata unreadable"; return r;
    }

    Address source=0,descriptor=0;
    std::uint16_t size=0;
    std::memcpy(&source,record.data(),8);
    std::memcpy(&size,record.data()+8,2);
    std::memcpy(&descriptor,record.data()+0x18,8);
    if (source!=root+0x220 || descriptor!=root+0x240 || !Ptr(descriptor)) {
        r.reason="current-value metadata ownership mismatch"; return r;
    }
    std::uint8_t descriptor_flags=0;
    if (!w.get(descriptor+3,descriptor_flags)) {
        r.reason="descriptor flags unreadable"; return r;
    }
    if (!(descriptor_flags&4)) {
        if (!w.stable()) { r.reason="unchanged input changed"; return r; }
        std::memcpy(r.value.bytes.data(),input.data(),16);
        r.ok=true; r.reason="current-value unchanged"; return r;
    }

    // bank 6 chooses +0x258 only for type==1; every other type uses +0x268.
    // Normal banks use +0x258 on the fast current-value path.
    const std::uint8_t type=record[0x14];
    const Address context_offset=(bank_index==6 && type!=1)
        ? coord_current::ContextSecondaryOffset
        : coord_current::ContextPrimaryOffset;
    Address context=0,vtable=0,key_getter=0;
    if (!w.get(bank+context_offset,context) || !Ptr(context) ||
        !w.get(context,vtable) || !Ptr(vtable) ||
        !w.get(vtable+8,key_getter) || !Ptr(key_getter)) {
        r.reason="current-value context unreadable"; return r;
    }

    const auto first=coord_20261105::ReadKey3189410(
        [&](Address a,void* out,std::size_t n){return w.bytes(a,out,n);},context);
    if (!first) {
        r.reason=coord_20261105::KeyStatusName(first.status);
        r.key_step=first.step; r.error_address=first.fault_address; return r;
    }
    const auto second=coord_20261105::ReadKey3189410(reader,context);
    if (!second || first.key!=second.key || first.count!=second.count) {
        r.reason="current-value key samples differ"; return r;
    }
    if (first.key==1) {
        r.reason="key-one callback/identity route not implemented"; return r;
    }
    if (!w.stable()) { r.reason="current-value snapshot changed"; return r; }

    const auto output=coord_20261105::DecodeBackend3187660(
        input,first.key,(std::uint64_t(size)<<48)|descriptor);
    std::memcpy(r.value.bytes.data(),output.data(),16);
    r.ok=true; r.transformed=true; r.reason=bank_index==6
        ? "bank6-current-value" : "normal-bank-current-value";
    r.context=context; r.key=first.key; r.aux=(std::uint64_t(size)<<48)|descriptor;
    r.source_input=input;
    return r;
}
} // namespace coord_new






#include <array>
#include <chrono>
#include <cmath>

// 2026-12-03 外部只读解码：复用各 bank 的已发布快照，不借用游戏线程 TLS。
// 不调用游戏函数、不写引用计数或 TLS guard、不暂停游戏。
// 双采样不是原函数的生命周期锁；结果仍需与同次游戏 CALL 对照才能完成最终验证。
namespace coord_new {

// 每节点一次读取，降低逐字段读取时跨越节点回收/替换的概率。
// 此函数单独返回的 key 不可靠，必须经过下面同一快照的两次独立采样比较。
inline coord_20261105::KeyResult ReadPackedKey(const dfcoord::Reader& read, Address context) {
    using namespace coord_20261105;
    KeyResult result;
    auto load = [&](Address a, void* p, std::size_t n) {
        result.fault_address = a;
        if (!KeyPointer(a,n)) { result.status=KeyStatus::InvalidPointer; return false; }
        if (!read(a,p,n)) { result.status=KeyStatus::ReadFailed; return false; }
        return true;
    };
    if (!KeyPointer(context,0x1c)) { result.status=KeyStatus::InvalidPointer; result.fault_address=context; return result; }
    std::array<std::uint8_t,12> header{};
    if (!load(context+0x10,header.data(),header.size())) return result;
    Address node=0; std::memcpy(&node,header.data(),8);
    std::memcpy(&result.count,header.data()+8,4);
    if (result.count>4096) { result.status=KeyStatus::CountLimit; return result; }
    const auto count=result.count>1?result.count:1;
    std::uint64_t key=0;
    // 原函数是 count 有界遍历，即使链表重复节点也不是无限循环。
    for (std::int32_t i=0;i<count;++i) {
        result.step=static_cast<std::uint32_t>(i);result.observed_pointer=node;
        std::array<std::uint64_t,2> item{};
        if (!load(node,item.data(),i+1<count?16:8)) return result;
        key=i==0?item[0]:KeyStep3189410(key,static_cast<std::uint32_t>(item[0]),
              static_cast<std::uint32_t>(item[0]>>32),static_cast<std::uint32_t>(i));
        node=item[1];
    }
    result.status=KeyStatus::Ok;result.key=key;result.fault_address=0;
    return result;
}

class ExternalSnapshotDecoder {
    struct Sample {
        bool valid=false, confirmed=false;
        Address context=0, table=0;
        std::uint32_t generation=0;
        std::uint64_t key=0;
        std::int32_t count=0;
        bool matches(Address c,Address t,std::uint32_t g) const {
            return valid && context==c && table==t && generation==g;
        }
    };
    std::array<Sample,8> samples_{};
    dfcoord::Reader reader_;
    Address base_;

    static bool Finite(const dfcoord::Block& b) {
        const auto xyz=b.xyz();
        return std::isfinite(xyz[0]) && std::isfinite(xyz[1]) && std::isfinite(xyz[2]);
    }
    bool Backend(Watch& w) const {
        Address object=0,vtable=0,method=0;
        return w.get(base_+coord_current::BackendGlobalRva,object) && object==base_+coord_current::ExpectedBackendRva &&
               w.get(object,vtable) && w.get(vtable+0x30,method) && method==base_+coord_current::BackendCoreRva;
    }
public:
    ExternalSnapshotDecoder(dfcoord::Reader reader,Address base)
        :reader_(std::move(reader)),base_(base){}

    // Integration: keys are independently confirmed for every capture. A game
    // can mutate a key chain without changing the snapshot generation/table.
    void ResetKeySamples() { samples_={}; }

    Result Decode(Address root,std::uint32_t max_attempts=4096) {
        Result r;
        if (!Ptr(root)||(root&7)||root>0x7FFFFFFFFFFFULL-0x244 ||
            !Ptr(base_)||base_>0x7FFFFFFFFFFFULL-(coord_current::TlsIndexRva+8)) {
            r.reason="invalid root/module";return r;
        }
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(2500);
        for (std::uint32_t attempt=0;attempt<max_attempts;++attempt) {
            r.sample_attempts=attempt+1;
            if (attempt && std::chrono::steady_clock::now()>deadline) break;
            Watch w{reader_,{}};
            std::array<std::uint8_t,4> h{};
            if (!w.bytes(root+0x240,h.data(),h.size())) { r.reason="handler unreadable";return r; }
            const unsigned index=h[0]|(unsigned(h[1])<<8);
            if (!h[2]||index==0xffff) {r.reason="handler left encrypted branch";return r;}
            if (!Backend(w)) {r.reason="unrecognized backend binding";return r;}
            coord_20261105::Block input{};
            if (!(h[3]&1)) {
                // +317B6EC: 非动态 handler 使用 index 本身作为 key 和 aux，仍然解密。
                if (!w.bytes(root+0x220,input.data(),16)) {r.reason="input unreadable";return r;}
                const auto output=coord_20261105::DecodeBackend3187660(input,index,index);
                if (!w.stable()) {r.reason="direct input changed";continue;}
                std::memcpy(r.value.bytes.data(),output.data(),16);
                if (!Finite(r.value)) {r.reason="non-finite direct coordinate";return r;}
                r.ok=true;r.transformed=true;r.reason="direct-index";return r;
            }
            const unsigned bi=index>>13,selector=(h[3]>>3)&1;
            const Address bank=base_+coord_current::BankBaseRva+coord_current::BankStride*bi;
            Address data_getter=0;
            std::array<std::uint8_t,4> getter_code{};
            if (!w.get(base_+coord_current::SnapshotAccessorSlotRva,data_getter)||
                !w.bytes(data_getter,getter_code.data(),getter_code.size()) ||
                getter_code!=std::array<std::uint8_t,4>{0x48,0x8b,0x01,0xc3}) {
                r.reason="unrecognized snapshot data getter";return r;
            }
            std::uint32_t generation=0;
            if (!w.get(bank+coord_current::FrameGenerationOffset,generation)) {r.reason="generation unreadable";return r;}
            const Address frame=bank+coord_current::FrameBaseOffset+coord_current::FrameStride*(generation&3);
            std::int32_t references=-1;
            // 引用计数只判断是否处于可读状态，不把其他线程增减引用误认为内容变化。
            if (!reader_(frame,&references,4)||references<0) {r.reason="frame being replaced";continue;}
            Address table=0,context=0;
            std::uint8_t one=0;
            if (!w.get(frame+8,table)||!Ptr(table)||!w.get(frame+0x28,context)||
                !w.get(frame+0x3c,one)) {r.reason="frame unreadable";continue;}
            std::array<std::uint8_t,16> entry{};
            const Address entry_address=table+0x10ULL*(index&0xfff);
            if (!w.bytes(entry_address,entry.data(),entry.size())) {r.reason="snapshot entry unreadable";continue;}
            if (!entry[8]) {
                // +317E2FA 的原样返回分支，不能计为成功执行了坐标解密。
                if (!w.bytes(root+0x220,input.data(),16)) {r.reason="input unreadable";continue;}
                if (!w.stable()) {r.reason="inactive snapshot changed";continue;}
                std::memcpy(r.value.bytes.data(),input.data(),16);
                if (!Finite(r.value)) {r.reason="inactive snapshot is not a finite position";return r;}
                r.ok=true;r.reason="snapshot-inactive (unchanged)";return r;
            }
            if (one) {r.reason="snapshot key-one callback/identity route not implemented";return r;}
            // MOVLPD 只替换低 8 字节；Z 和第 4 个 float 仍取 Root 当前的高 8 字节。
            std::memcpy(input.data(),entry.data(),8);
            if (!w.bytes(root+0x228,input.data()+8,8)) {r.reason="coordinate high half unreadable";continue;}
            Address metadata=0;
            std::array<std::uint8_t,0x28> record{};
            if (!w.get(bank+coord_current::MetadataTablesOffset+0x18ULL*selector,metadata)||!Ptr(metadata)||
                !w.bytes(metadata+0x28ULL*(index&0xfff),record.data(),record.size())) {
                r.reason="metadata unreadable";continue;
            }
            Address source=0,descriptor=0;std::uint16_t size=0;
            std::memcpy(&source,record.data(),8);std::memcpy(&size,record.data()+8,2);
            std::memcpy(&descriptor,record.data()+0x18,8);
            if (source!=root+0x220 || descriptor!=root+0x240) {
                r.reason="metadata entry does not belong to this RootComponent";continue;
            }
            Address vtable=0,key_getter=0;
            if (!Ptr(context)||!w.get(context,vtable)||!Ptr(vtable)||!w.get(vtable+8,key_getter)||!Ptr(key_getter)) {
                r.reason="unrecognized key getter";continue;
            }
            auto& saved=samples_[bi];
            if (!saved.matches(context,table,generation)) saved=Sample{};
            std::uint64_t key=0;
            std::int32_t key_count=saved.count;
            bool new_read=false;
            if (saved.valid&&saved.confirmed) key=saved.key;
            else {
                const auto read_key=ReadPackedKey(reader_,context);
                if (!read_key) {
                    r.reason=coord_20261105::KeyStatusName(read_key.status);
                    r.key_step=read_key.step;r.error_address=read_key.fault_address;continue;
                }
                key=read_key.key;key_count=read_key.count;new_read=true;
            }
            // 避免把 generic 快照的 key==1 原样/回调分支当作 fast backend 算术。
            if (key==1) {r.reason="key-one callback/identity route not implemented";return r;}
            if (!w.stable() || !reader_(frame,&references,4) || references<0) {
                r.reason="snapshot changed during capture";continue;
            }
            if (new_read) {
                if (!saved.valid || saved.key!=key || saved.count!=key_count) {
                    saved=Sample{true,false,context,table,generation,key,key_count};
                    r.reason="waiting for matching independent key sample";continue;
                }
                saved.confirmed=true;
            }
            const auto output=coord_20261105::DecodeBackend3187660(input,key,(std::uint64_t(size)<<48)|descriptor);
            std::memcpy(r.value.bytes.data(),output.data(),16);
            if (!Finite(r.value)) { saved=Sample{};r.reason="non-finite decoded coordinate";continue; }
            r.ok=true;r.transformed=true;r.reason="snapshot-key-double-sampled";
            r.error_address=0;r.key_step=0;r.generation=generation;r.context=context;r.key=key;
            r.source_input=input;r.aux=(std::uint64_t(size)<<48)|descriptor;
            return r;
        }
        return r;
    }
};
} // namespace coord_new
