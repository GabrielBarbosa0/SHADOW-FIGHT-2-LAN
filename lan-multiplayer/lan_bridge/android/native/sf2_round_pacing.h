#ifndef SF2_ROUND_PACING_H
#define SF2_ROUND_PACING_H
#include <stdbool.h>
#include <math.h>
#include <stdint.h>

static inline bool lan_round_clock_regressed(
    float previous_clock,
    float current_clock,
    float minimum_drop
) {
    return isfinite(previous_clock) && isfinite(current_clock) &&
        previous_clock >= 0.0f && current_clock >= 0.0f &&
        minimum_drop >= 0.0f &&
        previous_clock > current_clock + minimum_drop;
}

// The native round clock resets. Never hold an end/start stance waiting for
// a peer's previous round clock; FixedUpdate must finish that transition.
static inline bool lan_round_pacing_hold(int stage, int result,
    float local_clock, float remote_clock, float max_lead,
    uint32_t local_generation, uint32_t remote_generation) {
    return local_generation == remote_generation &&
        stage == 2 && result == 0 && isfinite(local_clock) &&
        isfinite(remote_clock) && local_clock >= 0 && remote_clock >= 0 &&
        local_clock > remote_clock + max_lead;
}
#endif
