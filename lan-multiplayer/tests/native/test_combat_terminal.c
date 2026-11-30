#include <assert.h>
#include <stdint.h>
#include "../../lan_bridge/android/native/sf2_combat_terminal.h"

int main(void) {
    assert(lan_combat_terminal_duplicate(LAN_COMBAT_ZERO_HEALTH, 2, 2));
    assert(lan_combat_terminal_duplicate(LAN_COMBAT_PVP_TIMEOUT, 2, 2));
    assert(lan_combat_terminal_duplicate(LAN_COMBAT_FORFEIT, 2, 2));
    assert(!lan_combat_terminal_duplicate(LAN_COMBAT_ZERO_HEALTH, 3, 2));
    assert(!lan_combat_terminal_duplicate(LAN_COMBAT_NONE, 2, 2));
    assert(lan_combat_canonical_result(LAN_COMBAT_NONE, true) ==
        LAN_COMBAT_ZERO_HEALTH);
    assert(lan_combat_canonical_result(LAN_COMBAT_NONE, false) ==
        LAN_COMBAT_NONE);
    assert(lan_combat_canonical_result(LAN_COMBAT_PVP_TIMEOUT, true) ==
        LAN_COMBAT_PVP_TIMEOUT);
    assert(lan_combat_native_result(LAN_COMBAT_ZERO_HEALTH) ==
        LAN_COMBAT_NONE);
    assert(lan_combat_native_result(LAN_COMBAT_PVP_TIMEOUT) ==
        LAN_COMBAT_PVP_TIMEOUT);
    assert(lan_combat_native_result(LAN_COMBAT_FORFEIT) ==
        LAN_COMBAT_PVP_TIMEOUT);

    assert(lan_combat_accept_local_terminal(1, LAN_COMBAT_ZERO_HEALTH, 0));
    assert(!lan_combat_accept_local_terminal(2, LAN_COMBAT_ZERO_HEALTH, 0));
    assert(lan_combat_accept_local_terminal(2, LAN_COMBAT_RING_OUT, 1));
    assert(!lan_combat_accept_local_terminal(1, LAN_COMBAT_RING_OUT, 1));
    assert(lan_combat_accept_local_terminal(1, LAN_COMBAT_PVP_TIMEOUT, -1));
    assert(!lan_combat_accept_local_terminal(2, LAN_COMBAT_PVP_TIMEOUT, -1));
    assert(lan_combat_accept_local_terminal(1, LAN_COMBAT_FORFEIT, 0));
    assert(!lan_combat_accept_local_terminal(1, LAN_COMBAT_FORFEIT, 1));
    assert(lan_combat_accept_local_terminal(2, LAN_COMBAT_FORFEIT, 1));
    assert(!lan_combat_accept_local_terminal(2, LAN_COMBAT_FORFEIT, 0));

    assert(lan_combat_accept_remote_terminal(
        1, 2, 1, LAN_COMBAT_ZERO_HEALTH, 2, 0, 3, UINT32_MAX));
    assert(lan_combat_accept_remote_terminal(
        2, 1, 1, LAN_COMBAT_RING_OUT, 2, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        1, 2, 0, LAN_COMBAT_ZERO_HEALTH, 2, 0, 3, UINT32_MAX));
    assert(lan_combat_accept_remote_terminal(
        2, 1, 0, LAN_COMBAT_PVP_TIMEOUT, 2, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        1, 2, 0, LAN_COMBAT_PVP_TIMEOUT, 2, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        2, 1, 0, LAN_COMBAT_PVP_TIMEOUT, 3, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        2, 1, 0, LAN_COMBAT_PVP_TIMEOUT, 2, 6, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        2, 1, 0, LAN_COMBAT_PVP_TIMEOUT, 2, 0, 3, 3));
    assert(lan_combat_accept_remote_terminal(
        1, 2, 0, LAN_COMBAT_FORFEIT, 2, 0, 3, UINT32_MAX));
    assert(lan_combat_accept_remote_terminal(
        2, 1, 0, LAN_COMBAT_FORFEIT, 2, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        1, 1, 0, LAN_COMBAT_FORFEIT, 2, 0, 3, UINT32_MAX));
    assert(!lan_combat_accept_remote_terminal(
        1, 2, 0, LAN_COMBAT_FORFEIT, 3, 0, 3, UINT32_MAX));
    return 0;
}
