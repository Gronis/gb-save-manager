#ifndef COMMON_STDTYPES_H
#define COMMON_STDTYPES_H

// uint8_t, bool etc. for the code in common/, which both the GB (SDCC) and the
// GBA (GCC) builds compile. The GB builds define them in gb-common/types.h,
// not with SDCC's own headers, so code there keeps the types it was written
// and size-tuned for (bool is a plain unsigned char).
//
// So code in common/ uses only the types both have alike: bool and the
// fixed width integers. Not uintptr_t, which types.h does not have, or
// size_t, which is signed there.

#if defined(__SDCC)
#include "types.h"
#else
#include <stdbool.h>
#include <stdint.h>
#endif

#endif // COMMON_STDTYPES_H
