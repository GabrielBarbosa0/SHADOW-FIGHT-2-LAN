#include <assert.h>
#include "../../lan_bridge/android/native/sf2_round_pacing.h"
int main(void) {
    assert(lan_round_clock_regressed(1453, 0, 30));
    assert(lan_round_clock_regressed(1453, 25, 30));
    assert(!lan_round_clock_regressed(1453, 1440, 30));
    assert(!lan_round_clock_regressed(0, 15, 30));
    assert(!lan_round_clock_regressed(NAN, 0, 30));

    assert(lan_round_pacing_hold(2, 0, 100, 50, 12, 0, 0));
    assert(!lan_round_pacing_hold(2, 0, 1453, 0, 12, 0, 1));
    assert(!lan_round_pacing_hold(2, 0, 0, 1453, 12, 1, 0));
    assert(!lan_round_pacing_hold(2, 0, 60, 50, 12, 0, 0));
    assert(!lan_round_pacing_hold(2, 6, 8941, 0, 12, 0, 0));
    assert(!lan_round_pacing_hold(3, 0, 8941, 0, 12, 0, 0));
    assert(!lan_round_pacing_hold(1, 0, 8941, 0, 12, 0, 0));
    assert(!lan_round_pacing_hold(2, 5, 100, 0, 12, 0, 0));
    assert(!lan_round_pacing_hold(2, 0, NAN, 0, 12, 0, 0));
    assert(!lan_round_pacing_hold(2, 0, 100, -1, 12, 0, 0));
    return 0;
}
