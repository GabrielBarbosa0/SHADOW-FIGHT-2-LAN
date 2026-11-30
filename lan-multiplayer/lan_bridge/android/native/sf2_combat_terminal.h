#ifndef SF2_COMBAT_TERMINAL_H
#define SF2_COMBAT_TERMINAL_H

#include <stdbool.h>
#include <stdint.h>

enum lan_combat_result {
    LAN_COMBAT_NONE = 0,
    LAN_COMBAT_WIN = 1,
    LAN_COMBAT_LOSE = 2,
    LAN_COMBAT_TIMEOUT = 3,
    LAN_COMBAT_RING_OUT = 4,
    LAN_COMBAT_ZERO_HEALTH = 5,
    LAN_COMBAT_PVP_TIMEOUT = 6,
    // Wire-only result. The original game has no native "forfeit" enum, so
    // replay it through PVP_TIMEOUT while retaining the quitter as authority.
    LAN_COMBAT_FORFEIT = 7,
};

// The DE native round finisher uses result 0 for an ordinary HP-zero KO.
// Keep 0 reserved for non-terminal wire snapshots and represent that KO as
// ZERO_HEALTH on the LAN. Translate back only when replaying the native call.
static inline int32_t lan_combat_canonical_result(
    int32_t native_result, bool zero_health) {
    return native_result == LAN_COMBAT_NONE && zero_health
        ? LAN_COMBAT_ZERO_HEALTH : native_result;
}

static inline int32_t lan_combat_native_result(int32_t canonical_result) {
    if (canonical_result == LAN_COMBAT_ZERO_HEALTH) return LAN_COMBAT_NONE;
    if (canonical_result == LAN_COMBAT_FORFEIT) return LAN_COMBAT_PVP_TIMEOUT;
    return canonical_result;
}

static inline bool lan_combat_is_authoritative_terminal(int32_t result) {
    return result == LAN_COMBAT_RING_OUT ||
        result == LAN_COMBAT_ZERO_HEALTH ||
        result == LAN_COMBAT_PVP_TIMEOUT ||
        result == LAN_COMBAT_FORFEIT;
}

static inline bool lan_combat_terminal_duplicate(
    int32_t result, uint32_t epoch, uint32_t committed_epoch) {
    return lan_combat_is_authoritative_terminal(result) && epoch == committed_epoch;
}

// KO/ring-out belongs to the owner of the defeated fighter. P1 is the
// deterministic timeout arbiter because neither fighter owns the round clock.
static inline bool lan_combat_accept_local_terminal(
    int32_t role, int32_t result, int32_t loser_side) {
    if (role < 1 || role > 2) return false;
    if (result == LAN_COMBAT_FORFEIT) return loser_side == role - 1;
    if (result == LAN_COMBAT_PVP_TIMEOUT) return role == 1;
    if (result == LAN_COMBAT_ZERO_HEALTH || result == LAN_COMBAT_RING_OUT)
        return loser_side == role - 1;
    return true;
}

// Only the opposite peer may replay a canonical terminal event. KO/ring-out
// requires the owner's death bit; timeout is accepted only from the P1 arbiter.
static inline bool lan_combat_accept_remote_terminal(
    int32_t role, int32_t owner, int32_t dead, int32_t result,
    int32_t local_stage, int32_t local_result,
    uint32_t epoch, uint32_t committed_epoch) {
    if (role < 1 || role > 2 || owner < 1 || owner > 2 || owner == role ||
        local_stage != 2 || local_result != LAN_COMBAT_NONE ||
        epoch == committed_epoch) return false;
    if (result == LAN_COMBAT_PVP_TIMEOUT)
        return owner == 1 && role == 2;
    if (result == LAN_COMBAT_FORFEIT)
        return owner == 3 - role;
    if (result == LAN_COMBAT_ZERO_HEALTH || result == LAN_COMBAT_RING_OUT)
        return dead == 1;
    return false;
}

#endif
