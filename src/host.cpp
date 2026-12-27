#include "ftlc_bind.hpp"
#include "swift_bridge.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace swift_dyld {

inline FTLC_IMPORT_SLOT(
    slot_swift_greet,
    "@executable_path/libswiftbridge.dylib",
    "_swift_greet");

inline FTLC_IMPORT_SLOT(
    slot_swift_hypot,
    "@executable_path/libswiftbridge.dylib",
    "_swift_hypot");

inline FTLC_IMPORT_SLOT(
    slot_swift_point_stats,
    "@executable_path/libswiftbridge.dylib",
    "_swift_point_stats");

inline int64_t greet(const char* name, char* out, int64_t out_cap) {
    using Fn = int64_t (*)(const char*, char*, int64_t);
    auto fn = reinterpret_cast<Fn>(static_cast<std::uintptr_t>(slot_swift_greet.target));
    return fn(name, out, out_cap);
}

inline double hypot(double a, double b) {
    using Fn = double (*)(double, double);
    auto fn = reinterpret_cast<Fn>(static_cast<std::uintptr_t>(slot_swift_hypot.target));
    return fn(a, b);
}

inline int64_t point_stats(const SwiftPoint* pts, int64_t count, SwiftStats* out) {
    using Fn = int64_t (*)(const SwiftPoint*, int64_t, SwiftStats*);
    auto fn = reinterpret_cast<Fn>(static_cast<std::uintptr_t>(slot_swift_point_stats.target));
    return fn(pts, count, out);
}

}  // namespace swift_dyld

int main() {
    char buf[256];
    const int64_t n = swift_dyld::greet("FTLC", buf, static_cast<int64_t>(sizeof(buf)));
    if (n <= 0) {
        std::fprintf(stderr, "FAIL: swift_greet returned %lld\n", static_cast<long long>(n));
        return 1;
    }

    const double h = swift_dyld::hypot(3.0, 4.0);
    if (std::fabs(h - 5.0) > 1e-9) {
        std::fprintf(stderr, "FAIL: swift_hypot(3, 4) = %.6f\n", h);
        return 2;
    }

    const SwiftPoint pts[3] = {
        {0.0, 0.0},
        {3.0, 4.0},
        {6.0, 8.0},
    };
    SwiftStats st = {};
    const int64_t got = swift_dyld::point_stats(pts, 3, &st);
    if (got != 3 || st.count != 3 ||
        std::fabs(st.mean_x - 3.0) > 1e-9 ||
        std::fabs(st.mean_y - 4.0) > 1e-9 ||
        std::fabs(st.max_dist - 10.0) > 1e-9) {
        std::fprintf(stderr, "FAIL: stats got=%lld count=%lld mean=(%.2f,%.2f) max=%.2f\n",
                     static_cast<long long>(got), static_cast<long long>(st.count),
                     st.mean_x, st.mean_y, st.max_dist);
        return 3;
    }

    std::printf("OK: %s\n", buf);
    std::printf("OK: swift_hypot(3, 4) = %.1f\n", h);
    std::printf("OK: swift_point_stats count=%lld mean=(%.1f, %.1f) max=%.1f\n",
                static_cast<long long>(st.count), st.mean_x, st.mean_y, st.max_dist);
    return 0;
}
