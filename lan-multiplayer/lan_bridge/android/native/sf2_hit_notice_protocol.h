#ifndef SF2_HIT_NOTICE_PROTOCOL_H
#define SF2_HIT_NOTICE_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#define LAN_HIT_CRITICAL 1
#define LAN_HIT_SHOCK 2
#define LAN_HIT_HEAD 3
#define LAN_HIT_COMBO 4

static inline bool lan_hit_notice_valid(
    int32_t kind, int32_t side, int32_t value) {
    if (kind < LAN_HIT_CRITICAL || kind > LAN_HIT_COMBO || side < 1 || side > 2)
        return false;
    return kind == LAN_HIT_COMBO ? value >= 2 && value <= 100 : value == 0;
}

#endif
