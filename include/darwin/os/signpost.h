#pragma once
#include <cstdint>
#include "os/log.h"
using os_signpost_id_t = std::uint64_t;
#define OS_SIGNPOST_ID_EXCLUSIVE ((os_signpost_id_t)0xEEEEB0B5B2B2EEEEULL)
#define OS_SIGNPOST_ID_NULL ((os_signpost_id_t)0)
#define OS_SIGNPOST_ID_INVALID ((os_signpost_id_t)~0ULL)
inline os_signpost_id_t os_signpost_id_generate(os_log_t) { return 1; }
inline os_signpost_id_t os_signpost_id_make_with_pointer(os_log_t, const void* p) { return reinterpret_cast<std::uintptr_t>(p); }
inline bool os_signpost_enabled(os_log_t) { return false; }
#define os_signpost_interval_begin(...) ((void)0)
#define os_signpost_interval_end(...) ((void)0)
#define os_signpost_event_emit(...) ((void)0)
