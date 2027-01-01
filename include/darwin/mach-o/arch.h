#pragma once
#include <cstdint>

struct NXArchInfo {
    const char* name;
    int cputype;
    int cpusubtype;
    int byteorder;
    const char* description;
};

inline const NXArchInfo* NXGetLocalArchInfo(void) {
    static const NXArchInfo kArm64{"arm64", 0x0100000c, 0, 1, "arm64"};
    return &kArm64;
}
inline const NXArchInfo* NXGetArchInfoFromCpuType(int cputype, int cpusubtype) {
    (void)cputype; (void)cpusubtype;
    return NXGetLocalArchInfo();
}
inline const NXArchInfo* NXGetArchInfoFromName(const char* name) {
    (void)name;
    return NXGetLocalArchInfo();
}
