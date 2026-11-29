#ifndef SF2_LOCAL_MARKER_H
#define SF2_LOCAL_MARKER_H
#include <stdbool.h>
#include <math.h>

// Same projection as BJAHDOHJIKI.FPCGLHGCLJP, ARM64 0x318A504..0x318A528.
// Changes only the primary marker's X, never the camera or fighter coordinates.
static inline float lan_local_marker_x(bool active, int role, bool primary,
    float original, float width, float right_x, float scale, float offset) {
    if (!active || role != 2 || !primary || !isfinite(width) ||
        !isfinite(right_x) || !isfinite(scale) || scale <= 0 || !isfinite(offset))
        return original;
    float projected = offset - (width * 0.5f - right_x) * scale;
    return isfinite(projected) ? projected : original;
}
#endif
