#pragma once
#include <stdint.h>
#define COORD_DEVICE_TYPE 0x8337u
#define COORD_IOCTL_BIND_PROCESS ((COORD_DEVICE_TYPE << 16) | (0x800u << 2) | (0u << 14))
#define COORD_IOCTL_QUERY_CAPS   ((COORD_DEVICE_TYPE << 16) | (0x801u << 2) | (0u << 14))
#define COORD_IOCTL_READ_MEMORY  ((COORD_DEVICE_TYPE << 16) | (0x802u << 2) | (0u << 14))
#define COORD_PROTOCOL_VERSION 1u
#define COORD_MAX_READ_BYTES 0x10000u
#define COORD_FEATURE_TARGET_READ 0x01u

typedef struct COORD_BIND_REQUEST { uint32_t Version; uint32_t ProcessId; } COORD_BIND_REQUEST;
typedef struct COORD_CAPABILITIES {
    uint32_t Version,OsMajor,OsMinor,OsBuild,ProfileId,Features;
    uint8_t KernelPdbGuid[16];
    uint32_t KernelPdbAge,Reserved;
} COORD_CAPABILITIES;
typedef struct COORD_READ_REQUEST {
    uint32_t Version,ProcessId;
    uint64_t Address;
    uint32_t Length,Reserved;
} COORD_READ_REQUEST;
static_assert(sizeof(COORD_BIND_REQUEST)==8,"bind layout changed");
static_assert(sizeof(COORD_READ_REQUEST)==24,"read layout changed");