#ifndef SF2_ACTION_LIFECYCLE_H
#define SF2_ACTION_LIFECYCLE_H
#include <stdbool.h>

// Stage 1/3 are native start/end choreography, not player attack decisions.
// Ordinary KO has result=0, so result alone cannot identify active combat.
static inline bool lan_action_gameplay_active(int stage, int result, bool resolving_terminal) {
    return stage == 2 && result == 0 && !resolving_terminal;
}
#endif
