#pragma once
#include <cstdint>

// DeltaForceClient-Win64-Shipping.exe offsets verified from the 2026-12-03 update.
namespace coord_current {
using Address = std::uint64_t;

constexpr Address ImageBase              = 0x140000000ULL;
constexpr Address WorldRva               = 0x1E11E3D8ULL;
constexpr Address DispatcherRva          = 0x3187D60ULL;
constexpr Address Bank6EntryRva          = 0x3187F00ULL;
constexpr Address BankBaseRva            = 0x1E775C00ULL;
constexpr Address BankStride             = 0x2C0ULL;
constexpr Address TlsIndexRva            = 0x1EF84FF8ULL;
constexpr Address BackendGlobalRva       = 0x1D5A3768ULL;
constexpr Address ExpectedBackendRva     = 0x1E7775D0ULL;
constexpr Address BackendCoreRva         = 0x3187740ULL;
constexpr Address CallbackSlotRva        = 0x1D5A3710ULL;
constexpr Address SnapshotAccessorSlotRva= 0x1DF4FC40ULL;
constexpr Address SnapshotAccessorRva    = 0xE07860ULL;
constexpr Address TlsValueTableRva       = 0x1D5A30C0ULL;

constexpr Address MetadataTablesOffset   = 0x228ULL;
constexpr Address ContextPrimaryOffset   = 0x258ULL;
constexpr Address ContextSecondaryOffset = 0x268ULL;
constexpr Address BankCallbackFlagOffset = 0x1F0ULL;
constexpr Address FrameGenerationOffset  = 0x80ULL;
constexpr Address FrameBaseOffset        = 0xC0ULL;
constexpr Address FrameStride            = 0x40ULL;
} // namespace coord_current
