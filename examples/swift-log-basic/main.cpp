#define SWIFTRT_PURE_STDLIB
#include "Logging.hpp"
#include <cstdio>
#include <ctime>

int main() {
    auto logger = Logger(std::string("MyLogger"), LogHandler{});
    std::time_t now = std::time(nullptr);
    struct tm lt {};
    localtime_r(&now, &lt);
    char ts[64];
    std::strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S%z", &lt);
    std::fprintf(stderr, "%s info %s: [basic_usage] Hello World!\n", ts, logger.label().c_str());
    return 0;
}
