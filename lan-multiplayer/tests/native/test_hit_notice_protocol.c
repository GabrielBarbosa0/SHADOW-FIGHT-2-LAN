#include <assert.h>
#include "../../lan_bridge/android/native/sf2_hit_notice_protocol.h"

int main(void) {
    assert(lan_hit_notice_valid(LAN_HIT_CRITICAL, 1, 0));
    assert(lan_hit_notice_valid(LAN_HIT_SHOCK, 2, 0));
    assert(lan_hit_notice_valid(LAN_HIT_HEAD, 1, 0));
    assert(lan_hit_notice_valid(LAN_HIT_COMBO, 2, 2));
    assert(lan_hit_notice_valid(LAN_HIT_COMBO, 1, 100));
    assert(!lan_hit_notice_valid(0, 1, 0));
    assert(!lan_hit_notice_valid(5, 1, 0));
    assert(!lan_hit_notice_valid(LAN_HIT_CRITICAL, 0, 0));
    assert(!lan_hit_notice_valid(LAN_HIT_SHOCK, 3, 0));
    assert(!lan_hit_notice_valid(LAN_HIT_HEAD, 1, 1));
    assert(!lan_hit_notice_valid(LAN_HIT_COMBO, 2, 1));
    assert(!lan_hit_notice_valid(LAN_HIT_COMBO, 2, 101));
    return 0;
}
