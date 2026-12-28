#pragma once
#include <cstdio>
using os_log_t = void*;
#define OS_LOG_DEFAULT nullptr
inline os_log_t os_log_create(const char*, const char*) { return nullptr; }
#define os_log(...) ((void)0)
#define os_log_info(...) ((void)0)
#define os_log_debug(...) ((void)0)
#define os_log_error(...) ((void)0)
#define os_log_fault(...) ((void)0)
