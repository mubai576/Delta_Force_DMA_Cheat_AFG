#pragma once
#include "Position/decoder.hpp"
#include "Position/shadow.hpp"
#include "../Function/Logger.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <chrono>

namespace game_positions {
// Layout shared by the 2026-12-03 reference traverser and the DMA adapter.
constexpr dfposition::Address RootPointerMask = 0xFFFFFFFFFFULL;
constexpr dfposition::Address ActorRootOffset = 0x180;
constexpr dfposition::Address ActorNameOffset = 0x1C;
constexpr dfposition::Address LevelActorsOffset = 0x98;
constexpr dfposition::Address LevelActorCountOffset = 0xA0;
constexpr dfposition::Address PositionOffset = 0x220;
constexpr dfposition::Address HandlerOffset = 0x240;

// 单个组件的坐标读取器：先校验目标构建特征，再按明文、外部快照或
// 当前值/ACE shadow 解码路径解析坐标；缓存和读取回调由外部 Reader 提供。
class PositionReader {
    dfposition::Reader read_;
    dfposition::Address base_;
    position_new::ExternalSnapshotDecoder snapshot_;
    const position_shadow::ShadowContext* shadow_ = nullptr;
    bool version_verified_ = false;

    template<class T> bool Read(dfposition::Address a, T& value) const {
        return read_(a, &value, sizeof(value));
    }
    bool VerifyVersion() {
        if (version_verified_) return true;
        std::uint16_t mz=0, machine=0;
        std::uint32_t pe=0;
        std::int32_t nt=0;
        const std::array<std::uint8_t,11> signature{
            0x40,0x53,0x48,0x83,0xEC,0x30,0x44,0x0F,0xB6,0x4A,0x03};
        std::array<std::uint8_t,11> code{};
        std::array<std::uint8_t,4> accessor_code{};
        dfposition::Address accessor=0;
        version_verified_ = position_new::Ptr(base_) && Read(base_,mz) && mz==0x5A4D &&
            Read(base_+0x3C,nt) && nt>=0x40 && nt<0x100000 &&
            Read(base_+nt,pe) && pe==0x4550 && Read(base_+nt+4,machine) && machine==0x8664 &&
            read_(base_+position_current::DispatcherRva,code.data(),code.size()) && code==signature &&
            Read(base_+position_current::SnapshotAccessorSlotRva,accessor) &&
            accessor==base_+position_current::SnapshotAccessorRva &&
            read_(accessor,accessor_code.data(),accessor_code.size()) &&
            accessor_code==std::array<std::uint8_t,4>{0x48,0x8B,0x01,0xC3};
        return version_verified_;
    }
public:
    PositionReader(dfposition::Reader read, dfposition::Address base,
                   const position_shadow::ShadowContext* shadow = nullptr)
        : read_(std::move(read)), base_(base), snapshot_(read_, base, shadow),
          shadow_(shadow) {}

    position_new::Result Decode(dfposition::Address component) {
        position_new::Result result;
        if (read_.invalidate) read_.invalidate();
        if (!position_new::Ptr(component) || (component&7) ||
            component>0x7FFFFFFFFFFFULL-HandlerOffset-4) {
            result.reason="invalid component"; return result;
        }
        std::array<std::uint8_t,4> before{},after{};
        if (!read_(component+HandlerOffset,before.data(),before.size())) {
            result.reason="handler unreadable"; return result;
        }
        const unsigned tag=before[0]|(unsigned(before[1])<<8);
        if (before[2] && tag!=0xFFFF) {
            if (!VerifyVersion()) { result.reason="version_mismatch"; return result; }
            // Match 解密1203: snapshot route first, then current-value/shadow
            // route. 4 attempts was too low once each retry really re-reads
            // live memory (frame replacement + key double-sampling can need
            // more than 4 passes under snapshot churn).
            result=snapshot_.Decode(component, 8u, true);
            const char* snap_reason=result.reason; const unsigned snap_att=result.sample_attempts;
            const int snap_ok=result.ok; const unsigned snap_ks=result.key_step; const unsigned long long snap_ea=(unsigned long long)result.error_address;
            if (!result.ok) {
                if (read_.invalidate) read_.invalidate();
                result=position_new::DecodeCurrentValue(read_,base_,component,shadow_);
                static thread_local auto last_dbg=std::chrono::steady_clock::now()-std::chrono::seconds(9);
                const auto nowd=std::chrono::steady_clock::now();
                if (nowd-last_dbg>=std::chrono::seconds(2)) {
                    last_dbg=nowd;
                    LOG_DEBUG("位置解码",
                              "根组件解码回退：组件=0x%llX 标记=0x%04X "
                              "处理器=%02X%02X%02X%02X 快照=%s(成功=%d 尝试=%u "
                              "密钥步骤=%u 故障地址=0x%llX) 当前值=%s。",
                              (unsigned long long)component,tag,before[0],before[1],
                              before[2],before[3],
                              snap_reason ? snap_reason : "未知",snap_ok,snap_att,
                              snap_ks,snap_ea,
                              result.reason ? result.reason : "未知");
                }
            }
            if (!result.ok) return result;
        } else {
            if (!read_(component+PositionOffset,result.value.bytes.data(),16)) {
                result.reason="plaintext position unreadable"; return result;
            }
            result.ok=true; result.reason="plaintext";
        }
        const bool needShadowCheck = shadow_ && shadow_->valid &&
            (result.shadow_slot != UINT64_MAX || result.shadow_category != 0);
        const bool plaintextPath = result.reason && std::strcmp(result.reason, "plaintext") == 0;
        // Encrypted snapshot/direct paths already re-read the handler inside
        // Watch::stable(); only the plaintext read and shadow callback paths
        // still need a separate post-decode check request.
        if (plaintextPath || needShadowCheck) {
            if (read_.invalidate) read_.invalidate();
            if (read_.prefetch) {
                dfposition::ReadSpan spans[4]{};
                std::size_t spanCount = 0;
                spans[spanCount++] = dfposition::ReadSpan{component + HandlerOffset, 4};
                if (needShadowCheck) {
                    spans[spanCount++] = dfposition::ReadSpan{
                        base_ + position_current::CallbackSlotRva, sizeof(std::uint64_t)};
                    spans[spanCount++] = dfposition::ReadSpan{
                        shadow_->anon_base + shadow_->layout.anchor_thread_handle_offset,
                        sizeof(std::uint64_t)};
                    spans[spanCount++] = dfposition::ReadSpan{
                        shadow_->anon_base + shadow_->layout.ymm15_mac_tag_offset,
                        sizeof(std::uint64_t)};
                }
                read_.prefetch(spans, spanCount);
            }
            if (!read_(component+HandlerOffset,after.data(),after.size()) || before!=after) {
                result.ok=false; result.reason="handler changed during read"; return result;
            }
            // Fold the ACE shadow generation check into the same post-decode
            // prefetch as the handler re-read: one scatter request covers both,
            // instead of issuing a second request per decoded character.
            if (needShadowCheck && !shadow_->IsCurrent(read_, base_)) {
                result.ok=false;
                result.reason="shadow generation changed during decode";
                return result;
            }
        }
        const auto xyz=result.value.xyz();
        if (!std::isfinite(xyz[0]) || !std::isfinite(xyz[1]) || !std::isfinite(xyz[2])) {
            result.ok=false; result.reason="non-finite position";
        } else if (xyz[0]==0 && xyz[1]==0 && xyz[2]==0) {
            // TenProtect on the current build may zero X/Y while leaving Z;
            // Positions.cpp also applies the near-zero XY filter.
            result.ok=false; result.reason="zero position";
        }
        return result;
    }
};
} // namespace game_positions
