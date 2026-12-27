#define _DARWIN_C_SOURCE 1
#define SWIFTRT_PURE_STDLIB
extern "C" {
#include "CSystemShared.h"
}
#include "System.hpp"
#include <cstdio>

int main() {
    auto eperm = Errno::notPermitted();
    auto enoent = Errno::noSuchFileOrDirectory();
    auto eacces = Errno::permissionDenied();
    auto perms = FilePermissions(0755);
    auto mode = FileDescriptor::AccessMode::readOnly();
    std::printf("swift-system FTLC: EPERM=%d ENOENT=%d EACCES=%d perms=0%o rdonly=%d\n",
                eperm.rawValue, enoent.rawValue, eacces.rawValue,
                static_cast<unsigned>(perms.rawValue), mode.rawValue);
    return (eperm.rawValue == EPERM && enoent.rawValue == ENOENT &&
            eacces.rawValue == EACCES && perms.rawValue == 0755) ? 0 : 1;
}
