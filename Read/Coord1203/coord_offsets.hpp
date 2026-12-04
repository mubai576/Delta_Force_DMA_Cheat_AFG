#pragma once
#include <cstdint>

// DeltaForceClient-Win64-Shipping.exe offsets verified from the 2026-12-04 update.
namespace coord_current {
using Address = std::uint64_t;

constexpr Address ImageBase               = 0x140000000ULL;
constexpr Address WorldRva                = 0x1E122428ULL;
constexpr Address DispatcherRva           = 0x3187F60ULL;
constexpr Address Bank6EntryRva           = 0x3188100ULL;
constexpr Address BankBaseRva             = 0x1E779C40ULL;
constexpr Address BankStride              = 0x2C0ULL;
constexpr Address TlsIndexRva             = 0x1EF890D8ULL;
constexpr Address BackendGlobalRva        = 0x1D5A7768ULL;
constexpr Address ExpectedBackendRva      = 0x1E77B610ULL;
constexpr Address BackendCoreRva          = 0x3187940ULL;
constexpr Address CallbackSlotRva         = 0x1D5A7710ULL;
constexpr Address SnapshotAccessorSlotRva = 0x1DF53C80ULL;
constexpr Address SnapshotAccessorRva     = 0xE07A60ULL;
constexpr Address TlsValueTableRva        = 0x1D5A70C0ULL;

constexpr Address MetadataTablesOffset    = 0x228ULL;
constexpr Address ContextPrimaryOffset    = 0x258ULL;
constexpr Address ContextSecondaryOffset  = 0x268ULL;
constexpr Address BankCallbackFlagOffset  = 0x1F0ULL;
constexpr Address FrameGenerationOffset   = 0x80ULL;
constexpr Address FrameBaseOffset         = 0xC0ULL;
constexpr Address FrameStride             = 0x40ULL;
} // namespace coord_current
