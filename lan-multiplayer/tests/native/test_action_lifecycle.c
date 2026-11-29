#include <assert.h>
#include "../../lan_bridge/android/native/sf2_action_lifecycle.h"
int main(void) {
    assert(lan_action_gameplay_active(2, 0, false));
    assert(!lan_action_gameplay_active(1, 0, false));
    assert(!lan_action_gameplay_active(3, 0, false)); // normal KO
    assert(!lan_action_gameplay_active(2, 0, true)); // finisher before stage setter
    assert(!lan_action_gameplay_active(2, 6, false)); // timeout
    assert(!lan_action_gameplay_active(3, 6, false));
    assert(!lan_action_gameplay_active(0, 0, false));
    return 0;
}
