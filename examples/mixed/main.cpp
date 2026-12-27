#include "MixedApp.hpp"

#include <cstdio>

int main() {
    ::ftlc_objc::AutoreleasePool pool;
    const auto out = runMixedDemo();
    std::printf("%s\n", out.c_str());
    return 0;
}
