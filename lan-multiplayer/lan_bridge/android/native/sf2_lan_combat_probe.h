/* Combat mapping and opt-in first-round HP experiment for DE ARM64.
 * Use RVA as identity until obfuscated names are verified.
 * 0x339A6EC -> Fighter+0x148 -> Profile+0x208 (ObscuredFloat HP).
 * 0x3168B04 -> Profile HP setter (clamps against Profile+0xF4).
 * Profile+0x24C forces max HP, regardless of requested value.
 * DO NOT use 0x339CF90 / 0x3397894 as damage / round resolution:
 * they operate on magic charge and publish MagicButton (enum 12).
 */
#if defined(SF2LAN_TRACE_COMBAT) || defined(SF2LAN_EXPERIMENT_HEALTH_AUTHORITY)
static FighterFloatMethod combat_health_get;
static FighterSetFloatMethod original_profile_health_set;
static pthread_mutex_t combat_mutex = PTHREAD_MUTEX_INITIALIZER;
static int32_t combat_local[6], combat_remote[6];
static int64_t combat_received_at;
static uint32_t combat_generation;
static uint32_t combat_applied_sequence;
static _Thread_local bool combat_applying_snapshot;
static void (*original_combat_stage_set)(void *, int32_t, const void *);
static void (*original_combat_round_finish)(void *, void *, void *, int32_t, const void *);

// CPPLNBDPBGM.FIHEOBGELEE, 0x34EBBF4; +0x190 is DKBILAKHNJD,
// not a round number: 1=start stance, 2=fight, 3=end stance.
// Observe lifecycle before changing authority across rounds. In particular,
// Profile+0x118 counts victories and cannot identify a drawn round.
static void combat_trace_lifecycle(void *fight, const char *event, int requested) {
    if (!fight || (uintptr_t)fight != atomic_load(&lan_active_fight)) return;
    LOGI("COMBAT_LIFECYCLE event=%s role=%d tick=%u fight=%p stage=%d requested=%d result=%d generation=%u",
        event, atomic_load(&lan_player_role), atomic_load(&fight_state_tick), fight,
        *(int32_t *)((uint8_t *)fight + 0x190u), requested,
        *(int32_t *)((uint8_t *)fight + 0xD8u), atomic_load(&lan_fight_generation));
    for (int side = 0; side < 2; ++side) {
        void *fighter = *(void **)((uint8_t *)fight + (side ? FIGHT_OPPONENT_OFFSET : FIGHT_PLAYER_OFFSET));
        if (!fighter) continue;
        void *profile = *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET);
        void *controller = *(void **)((uint8_t *)fighter + 0x290u);
        void *action = controller ? *(void **)((uint8_t *)controller + 0x158u) : NULL;
        LOGI("COMBAT_ACTOR event=%s role=%d player=%d fighter=%p cached=%p profile=%p controller=%p action=%p hp=%.9g wins=%d",
            event, atomic_load(&lan_player_role), side + 1, fighter,
            (void *)atomic_load(side ? &lan_remote_fighter : &lan_local_fighter),
            profile, controller, action, combat_health_get(fighter, NULL),
            profile ? *(int32_t *)((uint8_t *)profile + 0x118u) : -1);
    }
}

static void hooked_combat_stage_set(void *fight, int32_t stage, const void *method) {
    combat_trace_lifecycle(fight, "stage-before", stage);
    original_combat_stage_set(fight, stage, method);
    combat_trace_lifecycle(fight, "stage-after", stage);
}

// CPPLNBDPBGM.JIPGBKGMLHJ, 0x34EDC50: increments winner+0x118,
// updates flags and enters end stance. Do not replay it per HP packet.
static void hooked_combat_round_finish(void *fight, void *winner, void *loser,
    int32_t result, const void *method) {
    combat_trace_lifecycle(fight, "finish-before", result);
    original_combat_round_finish(fight, winner, loser, result, method);
    combat_trace_lifecycle(fight, "finish-after", result);
}

static int combat_epoch(void *fight) {
    int epoch = 0;
    if (!fight) return -1;
    for (int side = 0; side < 2; side++) {
        void *fighter = *(void **)((uint8_t *)fight +
            (side == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));
        if (!fighter) return -1;
        void *profile = *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET);
        if (!profile) return -1;
        epoch += *(int32_t *)((uint8_t *)profile + 0x118u);
    }
    return epoch;
}

static int combat_profile_side(void *profile) {
    if (!profile || !atomic_load_explicit(&lan_fight_active, memory_order_acquire)) return -1;
    void *fight = (void *)atomic_load_explicit(&lan_active_fight, memory_order_acquire);
    if (!fight) return -1;
    for (int side = 0; side < 2; side++) {
        void *fighter = *(void **)((uint8_t *)fight +
            (side == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));
        if (fighter && *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET) == profile)
            return side;
    }
    return -1;
}

static void hooked_profile_health_set(void *profile, float value, const void *method) {
    int side = combat_profile_side(profile);
    void *fight = (void *)atomic_load_explicit(&lan_active_fight, memory_order_acquire);
    void *fighter = side < 0 ? NULL : *(void **)((uint8_t *)fight +
        (side == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));
    float before = fighter ? combat_health_get(fighter, NULL) : 0.0f;
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    // Initial experiment is explicitly limited to the first live round.
    // Do not mistake a reset to full life for an authorised heal/new round.
    if (fighter && !combat_applying_snapshot && role >= 1 && role <= 2 &&
        side != role - 1 && combat_epoch(fight) == 0 &&
        *(int32_t *)((uint8_t *)fight + 0xD8u) == 0 &&
        value < before) {
        LOGI("COMBAT_HP_SUPPRESS role=%d player=%d before=%.9g requested=%.9g", role, side + 1, before, value);
        return;
    }
#endif
    original_profile_health_set(profile, value, method);
    if (fighter) {
        float after = combat_health_get(fighter, NULL);
        if (before != after || value != after) {
            LOGI("COMBAT_HP_WRITE role=%d player=%d tick=%u before=%.9g requested=%.9g after=%.9g forceMax=%u dead=%u",
                atomic_load_explicit(&lan_player_role, memory_order_acquire), side + 1,
                atomic_load_explicit(&fight_state_tick, memory_order_acquire), before, value, after,
                *(uint8_t *)((uint8_t *)profile + 0x24Cu),
                *(uint8_t *)((uint8_t *)profile + 0x10Eu));
        }
    }
}

static void combat_sync_step(void *fight) {
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    uint32_t generation = atomic_load_explicit(&lan_fight_generation, memory_order_acquire);
    int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    if (!fight || role < 1 || role > 2) return;
    void *fighters[2] = {
        *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET),
        *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET)
    };
    if (!fighters[0] || !fighters[1]) return;
    void *profiles[2] = {
        *(void **)((uint8_t *)fighters[0] + FIGHTER_PROFILE_OFFSET),
        *(void **)((uint8_t *)fighters[1] + FIGHTER_PROFILE_OFFSET)
    };
    if (!profiles[0] || !profiles[1]) return;
    int epoch = *(int32_t *)((uint8_t *)profiles[0] + 0x118u) +
                *(int32_t *)((uint8_t *)profiles[1] + 0x118u);
    int result = *(int32_t *)((uint8_t *)fight + 0xD8u);
    int owned = role - 1, remote = 1 - owned;
    int32_t received[6];
    int64_t received_at;
    pthread_mutex_lock(&combat_mutex);
    if (combat_generation != generation) {
        combat_generation = generation;
        memset(combat_local, 0, sizeof(combat_local));
        memset(combat_remote, 0, sizeof(combat_remote));
        combat_received_at = 0;
        combat_applied_sequence = 0;
    }
    memcpy(received, combat_remote, sizeof(received));
    received_at = combat_received_at;
    pthread_mutex_unlock(&combat_mutex);
    float target = bits_float((uint32_t)received[2]);
    // No result/round authority claimed yet. Reject cross-round snapshots.
    if (epoch == 0 && result == 0 && received[1] == epoch && received[5] == 0 &&
        received_at > 0 && now_ms() - received_at >= 0 && now_ms() - received_at < 500 &&
        (uint32_t)received[0] > combat_applied_sequence && isfinite(target) &&
        target >= 0.0f && target <= 1.0f) {
        float before = combat_health_get(fighters[remote], NULL);
        // No healing exists in the canonical no-perks baseline. A delayed
        // initial/full-life snapshot must never resurrect an injured replica.
        if (target <= before) {
            combat_applying_snapshot = true;
            original_profile_health_set(profiles[remote], target, NULL);
            combat_applying_snapshot = false;
            if (target != before)
                LOGI("COMBAT_HP_APPLY role=%d player=%d seq=%u hp=%.9g readback=%.9g", role, remote + 1,
                    (uint32_t)received[0], target, combat_health_get(fighters[remote], NULL));
        }
        combat_applied_sequence = (uint32_t)received[0];
    }
    float hp = combat_health_get(fighters[owned], NULL);
    pthread_mutex_lock(&combat_mutex);
    combat_local[0]++;
    combat_local[1] = epoch;
    combat_local[2] = (int32_t)float_bits(hp);
    combat_local[3] = role;
    combat_local[4] = *(uint8_t *)((uint8_t *)profiles[owned] + 0x10Eu);
    combat_local[5] = result;
    pthread_mutex_unlock(&combat_mutex);
#else
    (void)fight;
#endif
}

JNIEXPORT jintArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadCombat(JNIEnv *env, jclass type) {
    (void)type;
    int32_t values[6];
    pthread_mutex_lock(&combat_mutex);
    memcpy(values, combat_local, sizeof(values));
    pthread_mutex_unlock(&combat_mutex);
    jintArray out = (*env)->NewIntArray(env, 6);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, 6, values);
    return out;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReceiveCombat(JNIEnv *env, jclass type, jintArray array) {
    (void)type;
    if (!array || (*env)->GetArrayLength(env, array) != 6) return;
    int32_t values[6];
    (*env)->GetIntArrayRegion(env, array, 0, 6, values);
    int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    float hp = bits_float((uint32_t)values[2]);
    if (values[0] <= 0 || values[1] < 0 || values[1] > 10 ||
        role < 1 || role > 2 || values[3] != 3 - role ||
        !isfinite(hp) || hp < 0.0f || hp > 1.0f ||
        values[4] < 0 || values[4] > 1 || values[5] < 0 || values[5] > 6) return;
    pthread_mutex_lock(&combat_mutex);
    if ((uint32_t)values[0] > (uint32_t)combat_remote[0]) {
        memcpy(combat_remote, values, sizeof(values));
        combat_received_at = now_ms();
    }
    pthread_mutex_unlock(&combat_mutex);
}

static void trace_combat_health(void *fight) {
    static uint32_t last_tick;
    uint32_t tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (tick == last_tick || tick % 30u) return;
    last_tick = tick;
    for (int side = 0; side < 2; side++) {
        void *fighter = *(void **)((uint8_t *)fight +
            (side == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));
        if (!fighter) continue;
        void *profile = *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET);
        if (!profile) continue;
        LOGI("COMBAT_HP_SAMPLE role=%d player=%d tick=%u hp=%.9g forceMax=%u dead=%u result=%d",
            atomic_load_explicit(&lan_player_role, memory_order_acquire), side + 1,
            tick, combat_health_get(fighter, NULL),
            *(uint8_t *)((uint8_t *)profile + 0x24Cu),
            *(uint8_t *)((uint8_t *)profile + 0x10Eu),
            *(int32_t *)((uint8_t *)fight + 0xD8u));
    }
}
#endif
