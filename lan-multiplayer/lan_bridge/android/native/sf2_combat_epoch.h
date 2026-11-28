#ifndef SF2_COMBAT_EPOCH_H
#define SF2_COMBAT_EPOCH_H
#include <stdint.h>

#define LAN_COMBAT_EPOCH_MAX 1000u

// Native rounds reuse the same Fight/Fighter objects. Profile wins cannot be
// an epoch because a draw does not increment them. A completed round always
// moves from end stance (3) to the next start stance (1).
static inline uint32_t lan_combat_epoch_transition(
    uint32_t current, int32_t previous_stage, int32_t requested_stage) {
    if (previous_stage == 3 && requested_stage == 1 &&
        current < LAN_COMBAT_EPOCH_MAX) return current + 1u;
    return current;
}
#endif
