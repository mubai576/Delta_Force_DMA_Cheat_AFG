#include "Coordinates.h"
#include "CoordinateReader.hpp"
#include "../Update/Update.h"
#include <atomic>
#include <memory>
#include <cstdio>
#include <chrono>

namespace intel_local { extern std::atomic<long long> g_localReadIoctls; }

namespace GameCoordinates {
namespace {
std::atomic<std::uint64_t> active_world{0};
struct DecoderState {
    int pid=0;
    std::uint64_t base=0,world=0;
    std::uint64_t identity=0;
    bool isCr3=false;
    std::unique_ptr<game_coordinates::PositionReader> decoder;
};
thread_local DecoderState state;
}
bool CurrentBuild() { return !开关.国际服 && !开关.台服; }
void SetWorld(std::uint64_t world) { active_world.store(world,std::memory_order_relaxed); }

std::uint64_t RootComponent(std::uint64_t actor) {
    std::uint64_t root=0;
    if (!coord_new::Ptr(actor) || !mem::Read(actor+Off.RootComponent,&root,sizeof(root))) return 0;
    return CurrentBuild() ? root&game_coordinates::RootPointerMask : root;
}

bool ReadComponent(std::uint64_t component, FVector& position) {
    position=FVector(0,0,0);
    if (!CurrentBuild()) {
        return mem::IsValidPointer(component) &&
            mem::Read(component+Off.RelativeLocation,&position,sizeof(position));
    }
    const auto world=active_world.load(std::memory_order_relaxed);
    if (!state.decoder || state.pid!=DmaData::PID || state.base!=mem::Baseaddr ||
        state.world!=world || state.identity!=mem::ReaderIdentity() || state.isCr3!=mem::isCr3) {
        state.pid=DmaData::PID; state.base=mem::Baseaddr; state.world=world; state.identity=mem::ReaderIdentity();
        state.isCr3=mem::isCr3;
        const auto pid=state.pid;
        const auto base=state.base;
        const auto identity=state.identity;
        const bool isCr3=state.isCr3;
        state.decoder=std::make_unique<game_coordinates::PositionReader>(
            [pid,base,identity,isCr3,world](dfcoord::Address a,void* out,std::size_t n) {
                const auto sameSession=[=]() {
                    return pid==DmaData::PID && base==mem::Baseaddr && identity==mem::ReaderIdentity() &&
                        isCr3==mem::isCr3 && world==active_world.load(std::memory_order_relaxed);
                };
                return sameSession() && mem::Read(a,out,n) && sameSession();
            },state.base);
    }
    const long long _io0 = intel_local::g_localReadIoctls.load(std::memory_order_relaxed);
    const auto decoded=state.decoder->Decode(component);
    const long long _io1 = intel_local::g_localReadIoctls.load(std::memory_order_relaxed);
    {
        static thread_local long long sCalls=0, sReads=0, sOkCalls=0, sOkReads=0;
        static thread_local auto lastDbg=std::chrono::steady_clock::now();
        long long reads=_io1-_io0; ++sCalls; sReads+=reads; if(decoded.ok){++sOkCalls;sOkReads+=reads;}
        const auto now=std::chrono::steady_clock::now();
        if(now-lastDbg>=std::chrono::seconds(2)){
            lastDbg=now;
            printf("[DECCOST] calls=%lld avgReads=%.1f okCalls=%lld avgOkReads=%.1f\n",
                sCalls, sCalls?double(sReads)/sCalls:0.0, sOkCalls, sOkCalls?double(sOkReads)/sOkCalls:0.0); fflush(stdout);
            sCalls=sReads=sOkCalls=sOkReads=0;
        }
    }
    if (!decoded.ok) {
        static thread_local auto last_log=std::chrono::steady_clock::now()-std::chrono::seconds(5);
        const auto now=std::chrono::steady_clock::now();
        if (now-last_log>=std::chrono::seconds(5)) {
            printf("[Coord1203] component=0x%llX decode=%s key_step=%u fault=0x%llX\n",
                component,decoded.reason,decoded.key_step,decoded.error_address);
            last_log=now;
        }
        return false;
    }
    const auto xyz=decoded.value.xyz();
    position=FVector(xyz[0],xyz[1],xyz[2]);
    return true;
}

bool ReadActor(std::uint64_t actor, FVector& position, int legacy_delta) {
    const auto root=RootComponent(actor);
    if (!CurrentBuild() && legacy_delta) {
        position=FVector(0,0,0);
        return mem::IsValidPointer(root) &&
            mem::Read(root+Off.RelativeLocation+legacy_delta,&position,sizeof(position));
    }
    return ReadComponent(root,position);
}
} // namespace GameCoordinates
