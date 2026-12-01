#ifndef GBA_IWRAM_H
#define GBA_IWRAM_H

// Code that runs from IWRAM (32-bit bus, no wait states): code that must be
// fast, and code that reads FLASH save memory, which does not work from ROM.
// long_call lets code anywhere call it, without linker stubs. It can call
// other IWRAM_CODE functions, but not other code directly: its static helpers
// are ALWAYS_INLINE. Built for a computer by the tests, where it means nothing.
#if defined(__arm__)
#define IWRAM_CODE              __attribute__((section(".iwram"), long_call))
#else
#define IWRAM_CODE
#endif

// Inlined wherever it is called, so it can be a helper of IWRAM_CODE
#define ALWAYS_INLINE           __attribute__((always_inline)) static inline

#endif // GBA_IWRAM_H
