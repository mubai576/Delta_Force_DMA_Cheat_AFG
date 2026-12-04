#pragma once
#include <ntifs.h>
BOOLEAN TbsHvInit(VOID);
BOOLEAN TbsHvIsActive(VOID);
ULONG TbsHvCpuCount(VOID);
