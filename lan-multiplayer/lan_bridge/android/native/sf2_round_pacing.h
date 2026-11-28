#ifndef SF2_ROUND_PACING_H
#define SF2_ROUND_PACING_H
#include <stdbool.h>
#include <math.h>

// The native round clock resets. Never hold an end/start stance waiting for
// a peer's previous round clock; FixedUpdate must finish that transition.
static inline bool lan_round_pacing_hold(int stage, int result,
    float local_clock, float remote_clock, float max_lead) {
    return stage == 2 && result == 0 && isfinite(local_clock) &&
        isfinite(remote_clock) && local_clock >= 0 && remote_clock >= 0 &&
        local_clock > remote_clock + max_lead;
}
#endif
