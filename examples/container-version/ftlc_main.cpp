#include "generated_container_version.hpp"

#include <cstdio>

int main() {
    const std::string line = ReleaseVersion::singleLine("container CLI");
    std::printf("%s\n", line.c_str());
    return 0;
}
