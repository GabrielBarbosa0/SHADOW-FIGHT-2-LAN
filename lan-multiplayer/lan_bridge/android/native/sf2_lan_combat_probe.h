/* Combat mapping and opt-in owner-authoritative HP/terminal experiment for DE ARM64.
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
static _Atomic uint32_t combat_round_epoch;
static _Atomic uint32_t combat_epoch_generation;
static _Atomic uint32_t combat_terminal_epoch;
static _Atomic int32_t combat_terminal_result;
static _Atomic int32_t combat_terminal_owner_role;
static _Atomic int32_t combat_terminal_loser_side;
static _Thread_local bool combat_applying_snapshot;
static _Thread_local bool combat_applying_terminal;
static _Thread_local bool combat_applying_forfeit;
static _Thread_local int32_t combat_remote_terminal_owner;
static void (*original_combat_stage_set)(void *, int32_t, const void *);
static void (*original_combat_round_finish)(void *, void *, void *, int32_t, const void *);
static void (*original_combat_match_finish)(void *, bool, const void *);
static void (*original_combat_result_ready)(void *, void *, const void *);
static void (*original_combat_result_open)(void *, void *, const void *);
#include "sf2_lan_arena_result.h"
#include "sf2_combat_epoch.h"
#include "sf2_combat_terminal.h"

static int combat_profile_side(void *profile);

// GDJANKNJPDE (0x34E80B8) calls 0x33C8BDC when its bool is true.
// Disabling quests alone did not isolate settlement (p182 save comparison).
// Independent arenas also intercept settlement below; other fights retain
// the native argument and campaign result pipeline unchanged.
static void hooked_combat_match_finish(void *fight, bool run_quests, const void *method) {
    bool lan = fight && atomic_load(&lan_fight_active) &&
        (uintptr_t)fight == atomic_load(&lan_active_fight);
    if (lan) LOGI("COMBAT_MATCH_FINISH role=%d runQuests=%d", atomic_load(&lan_player_role), run_quests);
    void *previous = arena_settling_fight;
    bool independent = lan && atomic_load(&independent_arena);
    if (independent) arena_settling_fight = fight;
    original_combat_match_finish(fight, independent ? false : run_quests, method);
    arena_settling_fight = previous;
    if (lan) LOGI("COMBAT_MATCH_FINISH_RETURN role=%d", atomic_load(&lan_player_role));
}

// JKDJHCCNADL (0x34F4B5C) -> PreFight.OpenEndFightScreen (0x31E4A90).
static void hooked_combat_result_ready(void *fight, void *result, const void *method) {
    if ((uintptr_t)fight == atomic_load(&lan_active_fight))
        LOGI("COMBAT_RESULT_READY role=%d result=%p prefight=%p", atomic_load(&lan_player_role),
            result, fight ? *(void **)((uint8_t *)fight + 0x198u) : NULL);
    original_combat_result_ready(fight, result, method);
}

static void hooked_combat_result_open(void *prefight, void *result, const void *method) {
    void *fight = (void *)atomic_load(&lan_active_fight);
    bool lan = prefight && result && fight && atomic_load(&lan_fight_active) &&
        *(void **)((uint8_t *)fight + 0x198u) == prefight;
    if (lan) {
        LOGI("COMBAT_RESULT_OPEN role=%d prefight=%p result=%p mode=%d outcome=%d normalPrefab=%p pvpPrefab=%p",
            atomic_load(&lan_player_role), prefight, result,
            *(int32_t *)((uint8_t *)result + 0x20u), *(int32_t *)((uint8_t *)result + 0x10u),
            *(void **)((uint8_t *)prefight + 0x50u), *(void **)((uint8_t *)prefight + 0x58u));
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
        // 0x31E4B08 selects EndPvpFightScreen for LIJACBBJKKH+0x20 == 17.
        // The LAN reuses the campaign PreFight, not the native local-PVP UI.
        // Select the ordinary result presentation only. FightConfig remains 17:
        // do NOT turn it back into periodic duel (7), which awards campaign
        // progression and writes its cooldown in 0x33BB0B4..0x33BB1B0.
        if (*(int32_t *)((uint8_t *)result + 0x20u) == 17) {
            *(int32_t *)((uint8_t *)result + 0x20u) = 11; // FightFriendly UI
            int wins[2] = {-1, -1};
            for (int side = 0; side < 2; ++side) {
                void *fighter = *(void **)((uint8_t *)fight +
                    (side ? FIGHT_OPPONENT_OFFSET : FIGHT_PLAYER_OFFSET));
                void *profile = fighter ? *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET) : NULL;
                if (profile) wins[side] = *(int32_t *)((uint8_t *)profile + 0x118u);
            }
            int role = atomic_load(&lan_player_role);
            if ((role == 1 || role == 2) && wins[0] >= 0 && wins[1] >= 0 && wins[0] != wins[1])
                *(int32_t *)((uint8_t *)result + 0x10u) = wins[role - 1] > wins[2 - role] ? 1 : 0;
            LOGI("COMBAT_RESULT_PRESENTATION role=%d wins=%d/%d mode=11 outcome=%d",
                role, wins[0], wins[1], *(int32_t *)((uint8_t *)result + 0x10u));
        }
#endif
    }
    original_combat_result_open(prefight, result, method);
    if (lan) LOGI("COMBAT_RESULT_OPEN_RETURN role=%d normalScreen=%p pvpScreen=%p",
        atomic_load(&lan_player_role), *(void **)((uint8_t *)prefight + 0x98u),
        *(void **)((uint8_t *)prefight + 0xA0u));
}

static uint32_t combat_current_epoch(void) {
    uint32_t generation = atomic_load_explicit(
        &lan_fight_generation, memory_order_acquire);
    if (atomic_load_explicit(&combat_epoch_generation, memory_order_acquire) != generation) {
        atomic_store_explicit(&combat_round_epoch, 0, memory_order_release);
        atomic_store_explicit(&combat_terminal_epoch, UINT32_MAX, memory_order_release);
        atomic_store_explicit(&combat_terminal_result, LAN_COMBAT_NONE, memory_order_release);
        atomic_store_explicit(&combat_terminal_owner_role, 0, memory_order_release);
        atomic_store_explicit(&combat_terminal_loser_side, -1, memory_order_release);
        atomic_store_explicit(&combat_epoch_generation, generation, memory_order_release);
    }
    return atomic_load_explicit(&combat_round_epoch, memory_order_acquire);
}

// CPPLNBDPBGM.FIHEOBGELEE, 0x34EBBF4; +0x190 is DKBILAKHNJD,
// not a round number: 1=start stance, 2=fight, 3=end stance.
// Observe lifecycle before changing authority across rounds. In particular,
// Profile+0x118 counts victories and cannot identify a drawn round.
static void combat_trace_lifecycle(void *fight, const char *event, int requested) {
    if (!fight || (uintptr_t)fight != atomic_load(&lan_active_fight)) return;
    LOGI("COMBAT_LIFECYCLE event=%s role=%d tick=%u fight=%p stage=%d requested=%d result=%d generation=%u epoch=%u",
        event, atomic_load(&lan_player_role), atomic_load(&fight_state_tick), fight,
        *(int32_t *)((uint8_t *)fight + 0x190u), requested,
        *(int32_t *)((uint8_t *)fight + 0xD8u), atomic_load(&lan_fight_generation),
        combat_current_epoch());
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
    int32_t previous_stage = fight ? *(int32_t *)((uint8_t *)fight + 0x190u) : -1;
    combat_trace_lifecycle(fight, "stage-before", stage);
    original_combat_stage_set(fight, stage, method);
    uint32_t before = combat_current_epoch();
    uint32_t after = lan_combat_epoch_transition(before, previous_stage, stage);
    if (after != before) {
        atomic_store_explicit(&combat_round_epoch, after, memory_order_release);
        atomic_store_explicit(&combat_terminal_epoch, UINT32_MAX, memory_order_release);
        atomic_store_explicit(&combat_terminal_result, LAN_COMBAT_NONE, memory_order_release);
        atomic_store_explicit(&combat_terminal_owner_role, 0, memory_order_release);
        atomic_store_explicit(&combat_terminal_loser_side, -1, memory_order_release);
        LOGI("COMBAT_EPOCH_ADVANCE role=%d generation=%u from=%u to=%u stage=%d->%d",
            atomic_load(&lan_player_role), atomic_load(&lan_fight_generation),
            before, after, previous_stage, stage);
    }
    combat_trace_lifecycle(fight, "stage-after", stage);
}

// CPPLNBDPBGM.JIPGBKGMLHJ, 0x34EDC50: increments winner+0x118,
// updates flags and enters end stance. Replay only one canonical terminal event
// per epoch, never every HP packet.
static void hooked_combat_round_finish(void *fight, void *winner, void *loser,
    int32_t result, const void *method) {
    combat_trace_lifecycle(fight, "finish-before", result);
    int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    int32_t loser_side = combat_profile_side(loser);
    void *loser_fighter = NULL;
    if (fight && loser_side >= 0 && loser_side <= 1) {
        loser_fighter = *(void **)((uint8_t *)fight +
            (loser_side ? FIGHT_OPPONENT_OFFSET : FIGHT_PLAYER_OFFSET));
    }
    bool zero_health = loser_fighter && combat_health_get(loser_fighter, NULL) <= 0.0f;
    int32_t canonical_result = combat_applying_forfeit
        ? LAN_COMBAT_FORFEIT
        : lan_combat_canonical_result(result, zero_health);
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    bool active = fight && atomic_load_explicit(&lan_fight_active, memory_order_acquire) &&
        (uintptr_t)fight == atomic_load_explicit(&lan_active_fight, memory_order_acquire);
    if (active && lan_combat_terminal_duplicate(canonical_result, combat_current_epoch(),
        atomic_load_explicit(&combat_terminal_epoch, memory_order_acquire))) {
        LOGI("COMBAT_TERMINAL_DUPLICATE role=%d epoch=%u result=%d",
            role, combat_current_epoch(), canonical_result);
        return;
    }
    if (!combat_applying_terminal && active &&
        lan_combat_is_authoritative_terminal(canonical_result) &&
        !lan_combat_accept_local_terminal(role, canonical_result, loser_side)) {
        LOGI("COMBAT_TERMINAL_SUPPRESS role=%d epoch=%u result=%d nativeResult=%d loserPlayer=%d",
            role, combat_current_epoch(), canonical_result, result, loser_side + 1);
        // The native caller selects Fight+D8 before invoking JIPGBKGMLHJ.
        // Roll that provisional value back or the canonical packet will see a
        // terminal local result and be rejected as an already-finished round.
        *(int32_t *)((uint8_t *)fight + 0xD8u) = LAN_COMBAT_NONE;
        return;
    }
#endif
    // Native end choreography may select animations before setting stage=3.
    // It must not be rejected as remote input prediction (p162 loser hang).
    bool previous_terminal_actions = resolving_lan_terminal_actions;
    if (fight && (uintptr_t)fight == atomic_load(&lan_active_fight))
        resolving_lan_terminal_actions = true;
    original_combat_round_finish(fight, winner, loser, result, method);
    resolving_lan_terminal_actions = previous_terminal_actions;
    if (lan_combat_is_authoritative_terminal(canonical_result)) {
        int32_t owner_role = combat_applying_terminal
            ? combat_remote_terminal_owner : role;
        atomic_store_explicit(
            &combat_terminal_epoch, combat_current_epoch(), memory_order_release);
        atomic_store_explicit(
            &combat_terminal_result, canonical_result, memory_order_release);
        atomic_store_explicit(
            &combat_terminal_owner_role, owner_role, memory_order_release);
        atomic_store_explicit(
            &combat_terminal_loser_side, loser_side, memory_order_release);
        LOGI("COMBAT_TERMINAL_COMMIT role=%d source=%s epoch=%u result=%d nativeResult=%d loserPlayer=%d",
            role, combat_applying_terminal ? "remote" : "local",
            combat_current_epoch(), canonical_result, result, loser_side + 1);
    }
    combat_trace_lifecycle(fight, "finish-after", result);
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

static void combat_prepare_decisive_forfeit(void **profiles, int winner, int loser) {
    // JIPGBKGMLHJ consumes Profile+0x118 after its native caller has already
    // updated it; calling the finisher directly does not increment the value.
    // Seed the decisive second win so a voluntary exit ends the match instead
    // of merely ending one round. Both replicas execute this same transition
    // and the independent LAN arena still suppresses rewards/save settlement.
    *(int32_t *)((uint8_t *)profiles[winner] + 0x118u) = 2;
    *(int32_t *)((uint8_t *)profiles[loser] + 0x118u) = 0;
}

static void combat_apply_pending_local_forfeit(void *fight) {
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    if (!atomic_load_explicit(&lan_local_forfeit_requested, memory_order_acquire)) return;
    int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    if (!fight || role < 1 || role > 2 ||
        *(int32_t *)((uint8_t *)fight + 0x190u) != 2 ||
        *(int32_t *)((uint8_t *)fight + 0xD8u) != LAN_COMBAT_NONE) return;

    void *fighters[2] = {
        *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET),
        *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET)
    };
    void *profiles[2] = {
        fighters[0] ? *(void **)((uint8_t *)fighters[0] + FIGHTER_PROFILE_OFFSET) : NULL,
        fighters[1] ? *(void **)((uint8_t *)fighters[1] + FIGHTER_PROFILE_OFFSET) : NULL
    };
    if (!profiles[0] || !profiles[1] || !atomic_exchange_explicit(
        &lan_local_forfeit_requested, false, memory_order_acq_rel)) return;

    int loser = role - 1;
    int winner = 1 - loser;
    combat_prepare_decisive_forfeit(profiles, winner, loser);
    int32_t native_result = lan_combat_native_result(LAN_COMBAT_FORFEIT);
    *(int32_t *)((uint8_t *)fight + 0xD8u) = native_result;
    LOGI("COMBAT_FORFEIT_LOCAL role=%d epoch=%u winnerPlayer=%d loserPlayer=%d",
        role, combat_current_epoch(), winner + 1, loser + 1);
    combat_applying_forfeit = true;
    hooked_combat_round_finish(
        fight, profiles[winner], profiles[loser], native_result, NULL);
    combat_applying_forfeit = false;
    LOGI("COMBAT_FORFEIT_MATCH_FINISH role=%d source=local", role);
    hooked_combat_match_finish(fight, false, NULL);
#else
    (void)fight;
#endif
}

static void hooked_profile_health_set(void *profile, float value, const void *method) {
    int side = combat_profile_side(profile);
    void *fight = (void *)atomic_load_explicit(&lan_active_fight, memory_order_acquire);
    void *fighter = side < 0 ? NULL : *(void **)((uint8_t *)fight +
        (side == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));
    float before = fighter ? combat_health_get(fighter, NULL) : 0.0f;
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    int stage = fight ? *(int32_t *)((uint8_t *)fight + 0x190u) : 0;
    if (fighter && !combat_applying_snapshot && role >= 1 && role <= 2 &&
        side != role - 1 && stage == 2 &&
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
    uint32_t epoch = combat_current_epoch();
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
    bool packet_current = (uint32_t)received[1] == epoch &&
        received_at > 0 && now_ms() - received_at >= 0 && now_ms() - received_at < 500 &&
        (uint32_t)received[0] > combat_applied_sequence && isfinite(target) &&
        target >= 0.0f && target <= 1.0f;
    bool terminal = packet_current && lan_combat_accept_remote_terminal(
        role, received[3], received[4], received[5],
        *(int32_t *)((uint8_t *)fight + 0x190u), result, epoch,
        atomic_load_explicit(&combat_terminal_epoch, memory_order_acquire));
    if (packet_current && ((result == 0 && received[5] == 0) || terminal)) {
        float before = combat_health_get(fighters[remote], NULL);
        // No healing exists in the canonical no-perks baseline. A delayed
        // initial/full-life snapshot must never resurrect an injured replica.
        if (target <= before) {
            combat_applying_snapshot = true;
            original_profile_health_set(profiles[remote], target, NULL);
            combat_applying_snapshot = false;
            if (target != before)
                LOGI("COMBAT_HP_APPLY role=%d player=%d seq=%u epoch=%u hp=%.9g readback=%.9g", role, remote + 1,
                    (uint32_t)received[0], epoch, target, combat_health_get(fighters[remote], NULL));
        }
        if (terminal) {
            int loser = received[5] == LAN_COMBAT_PVP_TIMEOUT
                ? (combat_health_get(fighters[0], NULL) <=
                    combat_health_get(fighters[1], NULL) ? 0 : 1)
                : remote;
            int winner = 1 - loser;
            LOGI("COMBAT_TERMINAL_APPLY role=%d epoch=%u owner=%d result=%d winnerPlayer=%d loserPlayer=%d",
                role, epoch, received[3], received[5], winner + 1, loser + 1);
            // JIPGBKGMLHJ consumes the result argument but expects Fight+D8 to
            // have been selected by its caller. Mirror that native precondition
            // so lifecycle observers and result-dependent presentation agree.
            int32_t native_result = lan_combat_native_result(received[5]);
            if (received[5] == LAN_COMBAT_FORFEIT)
                combat_prepare_decisive_forfeit(profiles, winner, loser);
            *(int32_t *)((uint8_t *)fight + 0xD8u) = native_result;
            combat_applying_terminal = true;
            combat_applying_forfeit = received[5] == LAN_COMBAT_FORFEIT;
            combat_remote_terminal_owner = received[3];
            hooked_combat_round_finish(
                fight, profiles[winner], profiles[loser], native_result, NULL);
            combat_remote_terminal_owner = 0;
            combat_applying_forfeit = false;
            combat_applying_terminal = false;
            if (received[5] == LAN_COMBAT_FORFEIT) {
                LOGI("COMBAT_FORFEIT_MATCH_FINISH role=%d source=remote", role);
                hooked_combat_match_finish(fight, false, NULL);
            }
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
    if (atomic_load_explicit(&combat_terminal_epoch, memory_order_acquire) == epoch &&
        atomic_load_explicit(&combat_terminal_owner_role, memory_order_acquire) == role) {
        int32_t terminal_result = atomic_load_explicit(
            &combat_terminal_result, memory_order_acquire);
        combat_local[5] = terminal_result;
        if (terminal_result == LAN_COMBAT_ZERO_HEALTH &&
            atomic_load_explicit(&combat_terminal_loser_side, memory_order_acquire) == owned) {
            // Native end-of-fight cleanup may restore Profile HP before the
            // peer consumes this terminal snapshot. A latched KO must not
            // advertise dead=1 with a healed/full-health fighter.
            combat_local[2] = (int32_t)float_bits(0.0f);
            combat_local[4] = 1;
        }
    }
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
    if (values[0] <= 0 || values[1] < 0 || (uint32_t)values[1] > LAN_COMBAT_EPOCH_MAX ||
        role < 1 || role > 2 || values[3] != 3 - role ||
        !isfinite(hp) || hp < 0.0f || hp > 1.0f ||
        values[4] < 0 || values[4] > 1 || values[5] < 0 || values[5] > 7) return;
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
        LOGI("COMBAT_HP_SAMPLE role=%d player=%d tick=%u epoch=%u hp=%.9g forceMax=%u dead=%u result=%d",
            atomic_load_explicit(&lan_player_role, memory_order_acquire), side + 1,
            tick, combat_current_epoch(), combat_health_get(fighter, NULL),
            *(uint8_t *)((uint8_t *)profile + 0x24Cu),
            *(uint8_t *)((uint8_t *)profile + 0x10Eu),
            *(int32_t *)((uint8_t *)fight + 0xD8u));
    }
}
#endif
