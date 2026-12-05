#pragma once
#include <cstdint>
struct FVector;

namespace GameCoordinates {
bool CurrentBuild();
void SetWorld(std::uint64_t world);
std::uint64_t RootComponent(std::uint64_t actor);
bool ReadComponent(std::uint64_t component, FVector& position);
bool ReadActor(std::uint64_t actor, FVector& position, int legacy_delta=0);
// 实际解密状态：0=未知 1=明文(未加密) 2=加密
int CoordEncryptionState();
}
