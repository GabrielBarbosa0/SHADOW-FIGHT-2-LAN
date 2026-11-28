#include <assert.h>
#include "../../lan_bridge/android/native/sf2_combat_epoch.h"

int main(void) {
    assert(lan_combat_epoch_transition(0, 0, 1) == 0);
    assert(lan_combat_epoch_transition(0, 1, 2) == 0);
    assert(lan_combat_epoch_transition(0, 2, 3) == 0);
    assert(lan_combat_epoch_transition(0, 3, 1) == 1);
    assert(lan_combat_epoch_transition(1, 3, 1) == 2);
    assert(lan_combat_epoch_transition(2, 1, 1) == 2);
    assert(lan_combat_epoch_transition(LAN_COMBAT_EPOCH_MAX, 3, 1) ==
        LAN_COMBAT_EPOCH_MAX);
    return 0;
}
