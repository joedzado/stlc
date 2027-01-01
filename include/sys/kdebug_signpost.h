#pragma once
#include <stdint.h>
static inline int kdebug_signpost(uint32_t code, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t arg4) { (void)code; (void)arg1; (void)arg2; (void)arg3; (void)arg4; return 0; }
static inline int kdebug_signpost_start(uint32_t code, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t arg4) { (void)code; (void)arg1; (void)arg2; (void)arg3; (void)arg4; return 0; }
static inline int kdebug_signpost_end(uint32_t code, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t arg4) { (void)code; (void)arg1; (void)arg2; (void)arg3; (void)arg4; return 0; }
