#pragma once
#if defined(_KERNEL_MODE)
typedef unsigned __int8 uint8_t;
typedef unsigned __int16 uint16_t;
typedef unsigned __int32 uint32_t;
typedef unsigned __int64 uint64_t;
typedef __int32 int32_t;
#define UINT32_MAX 0xffffffffu
#define UINT64_MAX 0xffffffffffffffffui64
#define UINT64_C(value) value##ui64
#else
#include <stdint.h>
#endif

#define CL_PROTOCOL_VERSION 1u
#define CL_DEVICE_TYPE 0x8338u
#define CL_IOCTL(n) ((CL_DEVICE_TYPE << 16) | (1u << 14) | ((n) << 2))
#define CL_IOCTL_BIND_PROCESS CL_IOCTL(0x800u)
#define CL_IOCTL_QUERY_CAPS CL_IOCTL(0x801u)
#define CL_IOCTL_READ_MEMORY CL_IOCTL(0x802u)
#define CL_IOCTL_THREAD_SNAPSHOT CL_IOCTL(0x803u)
#define CL_IOCTL_ACE_DIAGNOSTICS CL_IOCTL(0x804u)
#define CL_IOCTL_READ_SCATTER CL_IOCTL(0x805u)
#define CL_READ_16K_BYTES 0x4000u
#define CL_READ_64K_BYTES 0x10000u
#define CL_MAX_READ_BYTES CL_READ_64K_BYTES
#define CL_MAX_SCATTER_ENTRIES 64u
#define CL_MAX_SCATTER_BYTES CL_READ_64K_BYTES
#define CL_MAX_XSTATE_RECORDS 16u
#define CL_FEATURE_USER_READ 0x01u
#define CL_FEATURE_THREAD_SNAPSHOT 0x02u
#define CL_FEATURE_ACE_DIAGNOSTICS 0x04u
#define CL_FEATURE_PROCESS_BIND 0x08u
#define CL_FEATURE_SCATTER_READ 0x10u
#define CL_PROFILE_READY 0u
#define CL_PROFILE_NO_FINGERPRINT 1u
#define CL_PROFILE_KERNEL_MISMATCH 2u
#define CL_PROFILE_AVX_UNAVAILABLE 3u
#define CL_SNAPSHOT_SAVED_STATE 1u
#define CL_ACE_MODULE_FOUND 1u
#define CL_ACE_PROFILE_MATCHED 2u
#define CL_ACE_DATA_STABLE 4u

#define CL_STATUS_SUCCESS ((int32_t)0)
#define CL_STATUS_NOT_FOUND ((int32_t)0xC0000225u)
#define CL_STATUS_RETRY ((int32_t)0xC000022Du)
#define CL_STATUS_INVALID_PARAMETER ((int32_t)0xC000000Du)
#define CL_STATUS_PARTIAL_COPY ((int32_t)0x8000000Du)
#define CL_STATUS_BUFFER_OVERFLOW ((int32_t)0x80000005u)

typedef struct CL_IMAGE_FINGERPRINT {
    uint32_t TimeDateStamp;
    uint32_t SizeOfImage;
    uint8_t PdbGuid[16];
    uint32_t PdbAge;
    uint32_t Reserved;
} CL_IMAGE_FINGERPRINT;

typedef struct CL_CAPABILITIES {
    uint32_t Version, Size, OsMajor, OsMinor, OsBuild, Features;
    uint32_t ProfileStatus, ProfileId;
    CL_IMAGE_FINGERPRINT Kernel;
} CL_CAPABILITIES;

typedef struct CL_BIND_REQUEST {
    uint32_t Version, ProcessId;
    uint64_t ProcessHandle;
} CL_BIND_REQUEST;

typedef struct CL_READ_REQUEST {
    uint32_t Version, ProcessId;
    uint64_t Address;
    uint32_t Length, Reserved;
} CL_READ_REQUEST;

typedef struct CL_SCATTER_REQUEST_HEADER {
    uint32_t Version, ProcessId, Count, Reserved;
} CL_SCATTER_REQUEST_HEADER;

typedef struct CL_SCATTER_ENTRY {
    uint64_t Address;
    uint32_t Length, Reserved;
} CL_SCATTER_ENTRY;

typedef struct CL_SCATTER_RESPONSE_HEADER {
    uint32_t Version, Count, TotalCopied, Reserved;
} CL_SCATTER_RESPONSE_HEADER;

typedef struct CL_SCATTER_RESULT {
    int32_t Status;
    uint32_t Copied;
} CL_SCATTER_RESULT;

typedef struct CL_THREAD_REQUEST {
    uint32_t Version, ProcessId, ThreadId, Reserved;
    uint64_t ThreadHandle;
} CL_THREAD_REQUEST;

typedef struct CL_XSTATE_RECORD {
    uint64_t SaveRecord, Area, ContextMask, XStateMask;
    uint32_t AreaLength;
    uint8_t ThreadState, Valid;
    uint16_t Reserved;
    uint8_t Ymm15Hi[16];
} CL_XSTATE_RECORD;

typedef struct CL_THREAD_SNAPSHOT {
    uint32_t Version, Size, ProcessId, ThreadId;
    int32_t Status;
    uint32_t Count, ProfileId, Flags;
    uint8_t KernelPdbGuid[16];
    CL_XSTATE_RECORD Records[CL_MAX_XSTATE_RECORDS];
} CL_THREAD_SNAPSHOT;

typedef struct CL_ACE_REQUEST {
    uint32_t Version, ProcessId;
} CL_ACE_REQUEST;

typedef struct CL_ACE_DIAGNOSTICS {
    uint32_t Version, Size, ProcessId;
    int32_t Status;
    uint64_t ModuleBase;
    CL_IMAGE_FINGERPRINT Module;
    uint32_t ProfileMatched, Flags;
    uint8_t Data42158[0x48];
    uint8_t Data42290[0x10];
    uint8_t Data34000[0x60];
    uint64_t SequenceAfter;
} CL_ACE_DIAGNOSTICS;

#if defined(__cplusplus)
#define CL_ASSERT(expr) static_assert((expr), #expr)
#else
#define CL_ASSERT(expr) _Static_assert((expr), #expr)
#endif
CL_ASSERT(sizeof(CL_IMAGE_FINGERPRINT) == 32);
CL_ASSERT(sizeof(CL_CAPABILITIES) == 64);
CL_ASSERT(sizeof(CL_BIND_REQUEST) == 16);
CL_ASSERT(sizeof(CL_READ_REQUEST) == 24);
CL_ASSERT(sizeof(CL_SCATTER_REQUEST_HEADER) == 16);
CL_ASSERT(sizeof(CL_SCATTER_ENTRY) == 16);
CL_ASSERT(sizeof(CL_SCATTER_RESPONSE_HEADER) == 16);
CL_ASSERT(sizeof(CL_SCATTER_RESULT) == 8);
CL_ASSERT(sizeof(CL_THREAD_REQUEST) == 24);
CL_ASSERT(sizeof(CL_XSTATE_RECORD) == 0x38);
CL_ASSERT(sizeof(CL_THREAD_SNAPSHOT) == 0x3B0);
CL_ASSERT(sizeof(CL_ACE_DIAGNOSTICS) == 0x100);

