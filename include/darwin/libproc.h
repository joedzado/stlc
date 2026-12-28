#pragma once
#include <sys/proc_info.h>
#include "ftlc_objc.hpp"

inline int proc_listpids(uint32_t type, uint32_t typeinfo, void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(uint32_t, uint32_t, void*, int)>(::ftlc_objc::dlsym_default("proc_listpids"));
    return fn ? fn(type, typeinfo, buffer, buffersize) : 0;
}
inline int proc_listallpids(void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(void*, int)>(::ftlc_objc::dlsym_default("proc_listallpids"));
    return fn ? fn(buffer, buffersize) : 0;
}
inline int proc_listchildpids(pid_t ppid, void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(pid_t, void*, int)>(::ftlc_objc::dlsym_default("proc_listchildpids"));
    return fn ? fn(ppid, buffer, buffersize) : 0;
}
inline int proc_pidinfo(int pid, int flavor, uint64_t arg, void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, int, uint64_t, void*, int)>(::ftlc_objc::dlsym_default("proc_pidinfo"));
    return fn ? fn(pid, flavor, arg, buffer, buffersize) : 0;
}
inline int proc_pidfdinfo(int pid, int fd, int flavor, void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, int, int, void*, int)>(::ftlc_objc::dlsym_default("proc_pidfdinfo"));
    return fn ? fn(pid, fd, flavor, buffer, buffersize) : 0;
}
inline int proc_pidfileportinfo(int pid, uint32_t fileport, int flavor, void* buffer, int buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, uint32_t, int, void*, int)>(::ftlc_objc::dlsym_default("proc_pidfileportinfo"));
    return fn ? fn(pid, fileport, flavor, buffer, buffersize) : 0;
}
inline int proc_name(int pid, void* buffer, uint32_t buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, void*, uint32_t)>(::ftlc_objc::dlsym_default("proc_name"));
    return fn ? fn(pid, buffer, buffersize) : 0;
}
inline int proc_pidpath(int pid, void* buffer, uint32_t buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, void*, uint32_t)>(::ftlc_objc::dlsym_default("proc_pidpath"));
    return fn ? fn(pid, buffer, buffersize) : 0;
}
inline int proc_regionfilename(int pid, uint64_t addr, void* buffer, uint32_t buffersize) {
    static auto fn = reinterpret_cast<int(*)(int, uint64_t, void*, uint32_t)>(::ftlc_objc::dlsym_default("proc_regionfilename"));
    return fn ? fn(pid, addr, buffer, buffersize) : 0;
}
