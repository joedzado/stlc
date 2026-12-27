#ifndef FTLC_SWIFT_BRIDGE_H
#define FTLC_SWIFT_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SwiftPoint {
    double x;
    double y;
} SwiftPoint;

typedef struct SwiftStats {
    double mean_x;
    double mean_y;
    double max_dist;
    int64_t count;
} SwiftStats;

int64_t swift_greet(const char* name, char* out, int64_t out_cap);
double swift_hypot(double a, double b);
int64_t swift_point_stats(const SwiftPoint* pts, int64_t count, SwiftStats* out);

#ifdef __cplusplus
}
#endif

#endif  // FTLC_SWIFT_BRIDGE_H
