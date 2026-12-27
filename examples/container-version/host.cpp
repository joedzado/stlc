#include "ftlc_bind.hpp"

#include <cstdint>
#include <cstdio>

extern "C" {
#include "Version.h"
}

namespace {
FTLC_IMPORT_SLOT(slot_cv_line, "@executable_path/libcontainerversion.dylib", "_container_version_line");
}

int main() {
    auto cv_line = reinterpret_cast<std::intptr_t (*)(const char*, char*, std::intptr_t)>(
        static_cast<std::uintptr_t>(slot_cv_line.target));

    char buf[256]{};
    const std::intptr_t n = cv_line("container CLI", buf, static_cast<std::intptr_t>(sizeof(buf)));
    if (n <= 0) {
        std::fprintf(stderr, "container_version_line failed\n");
        return 1;
    }

    std::printf("%s\n", buf);
    std::printf("CVersion (FTLC): release=%s commit=%s\n", get_release_version(), get_git_commit());
    return 0;
}
