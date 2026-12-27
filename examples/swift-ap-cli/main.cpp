#define SWIFTRT_PURE_STDLIB
#include "ArgumentParser.hpp"
#include <cstdio>

int main() {
    auto ok = ExitCode::success;
    auto fail = ExitCode::failure;
    auto usage = ExitCode::validationFailure;
    std::printf("ArgumentParser FTLC: success=%d failure=%d validationFailure=%d\n",
                ok.rawValue, fail.rawValue, usage.rawValue);
    return ok.rawValue;
}
