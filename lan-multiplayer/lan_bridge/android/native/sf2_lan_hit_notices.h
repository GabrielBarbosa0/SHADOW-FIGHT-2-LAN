// Reliable synchronization for cosmetic hit notices. Damage remains owned by
// the combat-authority channel; this file only mirrors ComboModel UI events.
#define LAN_HIT_NOTICE_CAPACITY 32u
#include "sf2_hit_notice_protocol.h"

struct lan_hit_notice {
    uint32_t sequence;
    int32_t kind;
    int32_t side;
    int32_t value;
};

typedef void (*ScreenModelRenderMethod)(void *, bool, const void *);
typedef void *(*ComboNoticeMethod)(void *, const void *);
typedef void *(*ComboCountNoticeMethod)(void *, int32_t, const void *);

static ScreenModelRenderMethod original_screen_model_render;
static ComboNoticeMethod original_combo_create_critical;
static ComboNoticeMethod original_combo_create_shock;
static ComboNoticeMethod original_combo_create_head;
static ComboCountNoticeMethod original_combo_create_combo;

static pthread_mutex_t lan_hit_notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct lan_hit_notice outgoing_hit_notices[LAN_HIT_NOTICE_CAPACITY];
static struct lan_hit_notice incoming_hit_notice;
static uint32_t hit_notice_head;
static uint32_t hit_notice_count;
static uint32_t hit_notice_sequence;
static uint32_t applied_hit_notice_sequence;
static bool incoming_hit_notice_valid;
static bool hit_notice_overflow_logged;
static _Thread_local bool replaying_lan_hit_notice;
static _Atomic uintptr_t screen_combo_models[2];

static void reset_lan_hit_notices(void) {
    pthread_mutex_lock(&lan_hit_notice_mutex);
    hit_notice_head = hit_notice_count = hit_notice_sequence = 0;
    applied_hit_notice_sequence = 0;
    incoming_hit_notice_valid = hit_notice_overflow_logged = false;
    memset(outgoing_hit_notices, 0, sizeof(outgoing_hit_notices));
    memset(&incoming_hit_notice, 0, sizeof(incoming_hit_notice));
    pthread_mutex_unlock(&lan_hit_notice_mutex);
    atomic_store(&screen_combo_models[0], 0);
    atomic_store(&screen_combo_models[1], 0);
}

static int combo_model_side(void *combo) {
    if (combo == NULL) return 0;
    for (int side = 0; side < 2; ++side) {
        if ((void *)atomic_load(&screen_combo_models[side]) == combo) return side + 1;
    }
    return 0;
}

static void publish_hit_notice(void *combo, int32_t kind, int32_t value) {
    if (replaying_lan_hit_notice || !atomic_load(&lan_fight_active)) return;
    int32_t side = combo_model_side(combo);
    int32_t role = atomic_load(&lan_player_role);
    if (side == 0 || side != role || !lan_hit_notice_valid(kind, side, value)) return;

    pthread_mutex_lock(&lan_hit_notice_mutex);
    if (hit_notice_count < LAN_HIT_NOTICE_CAPACITY) {
        struct lan_hit_notice event = {
            .sequence = ++hit_notice_sequence,
            .kind = kind,
            .side = side,
            .value = value,
        };
        outgoing_hit_notices[(hit_notice_head + hit_notice_count++) %
            LAN_HIT_NOTICE_CAPACITY] = event;
        LOGI("LAN hit notice publish: seq=%u kind=%d side=%d value=%d.",
            event.sequence, kind, side, value);
    } else if (!hit_notice_overflow_logged) {
        hit_notice_overflow_logged = true;
        LOGE("LAN hit notice queue full; restart this fight before validating notices.");
    }
    pthread_mutex_unlock(&lan_hit_notice_mutex);
}

static void apply_received_hit_notice(int32_t rendered_side) {
    struct lan_hit_notice event;
    pthread_mutex_lock(&lan_hit_notice_mutex);
    bool available = incoming_hit_notice_valid &&
        incoming_hit_notice.side == rendered_side;
    event = incoming_hit_notice;
    pthread_mutex_unlock(&lan_hit_notice_mutex);
    if (!available || !atomic_load(&lan_fight_active)) return;

    void *combo = (void *)atomic_load(&screen_combo_models[rendered_side - 1]);
    if (combo == NULL) return;
    void *created = NULL;
    replaying_lan_hit_notice = true;
    switch (event.kind) {
        case LAN_HIT_CRITICAL:
            created = original_combo_create_critical(combo, NULL);
            break;
        case LAN_HIT_SHOCK:
            created = original_combo_create_shock(combo, NULL);
            break;
        case LAN_HIT_HEAD:
            created = original_combo_create_head(combo, NULL);
            break;
        case LAN_HIT_COMBO:
            created = original_combo_create_combo(combo, event.value, NULL);
            break;
        default:
            break;
    }
    replaying_lan_hit_notice = false;
    if (created == NULL) return;

    pthread_mutex_lock(&lan_hit_notice_mutex);
    if (incoming_hit_notice_valid &&
        incoming_hit_notice.sequence == event.sequence) {
        applied_hit_notice_sequence = event.sequence;
        incoming_hit_notice_valid = false;
    }
    pthread_mutex_unlock(&lan_hit_notice_mutex);
    LOGI("LAN hit notice applied: seq=%u kind=%d side=%d value=%d.",
        event.sequence, event.kind, event.side, event.value);
}

static void hooked_screen_model_render(void *self, bool force, const void *method) {
    int32_t side = 0;
    if (self != NULL) {
        int32_t type = *(int32_t *)((uint8_t *)self + 0x20u);
        if (type == 0 || type == 1) {
            side = type + 1;
            atomic_store(&screen_combo_models[type],
                (uintptr_t)*(void **)((uint8_t *)self + 0x60u));
        }
    }
    original_screen_model_render(self, force, method);
    if (side != 0) apply_received_hit_notice(side);
}

static void *hooked_combo_create_critical(void *self, const void *method) {
    void *result = original_combo_create_critical(self, method);
    if (result != NULL) publish_hit_notice(self, LAN_HIT_CRITICAL, 0);
    return result;
}

static void *hooked_combo_create_shock(void *self, const void *method) {
    void *result = original_combo_create_shock(self, method);
    if (result != NULL) publish_hit_notice(self, LAN_HIT_SHOCK, 0);
    return result;
}

static void *hooked_combo_create_head(void *self, const void *method) {
    void *result = original_combo_create_head(self, method);
    if (result != NULL) publish_hit_notice(self, LAN_HIT_HEAD, 0);
    return result;
}

static void *hooked_combo_create_combo(void *self, int32_t count, const void *method) {
    void *result = original_combo_create_combo(self, count, method);
    if (result != NULL) publish_hit_notice(self, LAN_HIT_COMBO, count);
    return result;
}

JNIEXPORT jintArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadHitNotice(JNIEnv *env, jclass type) {
    (void)type;
    jint snapshot[4] = {0};
    pthread_mutex_lock(&lan_hit_notice_mutex);
    if (hit_notice_count != 0) {
        struct lan_hit_notice *event = &outgoing_hit_notices[hit_notice_head];
        snapshot[0] = (jint)event->sequence;
        snapshot[1] = event->kind;
        snapshot[2] = event->side;
        snapshot[3] = event->value;
    }
    pthread_mutex_unlock(&lan_hit_notice_mutex);
    jintArray result = (*env)->NewIntArray(env, 4);
    if (result != NULL) (*env)->SetIntArrayRegion(env, result, 0, 4, snapshot);
    return result;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeAckHitNotice(
    JNIEnv *env, jclass type, jint sequence) {
    (void)env; (void)type;
    pthread_mutex_lock(&lan_hit_notice_mutex);
    if (hit_notice_count != 0 &&
        outgoing_hit_notices[hit_notice_head].sequence == (uint32_t)sequence) {
        hit_notice_head = (hit_notice_head + 1u) % LAN_HIT_NOTICE_CAPACITY;
        --hit_notice_count;
    }
    pthread_mutex_unlock(&lan_hit_notice_mutex);
}

JNIEXPORT jint JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeAppliedHitNotice(JNIEnv *env, jclass type) {
    (void)env; (void)type;
    pthread_mutex_lock(&lan_hit_notice_mutex);
    uint32_t sequence = applied_hit_notice_sequence;
    pthread_mutex_unlock(&lan_hit_notice_mutex);
    return (jint)sequence;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReceiveHitNotice(
    JNIEnv *env, jclass type, jint sequence, jint kind, jint side, jint value) {
    (void)env; (void)type;
    if (sequence <= 0 || !lan_hit_notice_valid(kind, side, value) ||
        !atomic_load(&lan_fight_active)) return;
    pthread_mutex_lock(&lan_hit_notice_mutex);
    if (!incoming_hit_notice_valid &&
        (uint32_t)sequence == applied_hit_notice_sequence + 1u) {
        incoming_hit_notice = (struct lan_hit_notice) {
            .sequence = (uint32_t)sequence,
            .kind = kind,
            .side = side,
            .value = value,
        };
        incoming_hit_notice_valid = true;
    }
    pthread_mutex_unlock(&lan_hit_notice_mutex);
}
