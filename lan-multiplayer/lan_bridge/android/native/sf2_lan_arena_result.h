/* Independent LAN results must never run the campaign settlement pipeline.
 * 0x34E833C calls NJBJOBKIPLM.GDJANKNJPDE (0x33BAAD4), which grants rewards
 * even with FightConfig.mode=17 (verified p182 save diff on both MuMu).
 * Keep Fight's native cleanup, but replace this call with a transient result.
 */
static _Thread_local void *arena_settling_fight;
typedef void (*ArenaSettlementMethod)(void *, void *, void *, void *, int32_t,
    void *, float, int32_t, float, int32_t, const void *);
static ArenaSettlementMethod original_arena_settlement;

static void hooked_arena_settlement(void *left_stats, void *config,
    void *left_profile, void *right_profile, int32_t outcome, void *right_stats,
    float difficulty, int32_t style, float duration, int32_t extra,
    const void *method) {
    void *fight = arena_settling_fight;
    if (!fight || !atomic_load(&independent_arena) ||
        *(void **)((uint8_t *)fight + 0x30u) != config) {
        original_arena_settlement(left_stats, config, left_profile, right_profile,
            outcome, right_stats, difficulty, style, duration, extra, method);
        return;
    }
    void *klass = resolve_managed_class("LIJACBBJKKH");
    void *result = klass ? il2cpp_object_new(klass) : NULL;
    if (!result || il2cpp_object_get_size(result) != 0x80u) {
        LOGE("LAN result allocation failed; campaign settlement NOT executed.");
        return;
    }
    uint32_t root = arena_root(result);
    // Native ctor initializes the zero-valued reward object and empty lists.
    ((InstanceMethod)(il2cpp_image_base + 0x30F2F90u))(result, NULL);
    *(int32_t *)((uint8_t *)result + 0x10u) = outcome;
    *(int32_t *)((uint8_t *)result + 0x20u) = 17;
    set_managed_field(result, (void **)((uint8_t *)result + 0x28u),
        *(void **)((uint8_t *)config + 0x10u));
    set_managed_field(result, (void **)((uint8_t *)result + 0x38u), left_stats);
    set_managed_field(result, (void **)((uint8_t *)result + 0x40u), right_stats);
    set_managed_field(result, (void **)((uint8_t *)result + 0x68u), left_profile);
    set_managed_field(result, (void **)((uint8_t *)result + 0x70u), right_profile);
    set_managed_field(result, (void **)((uint8_t *)result + 0x78u), config);
    LOGI("LAN result: transient presentation, campaign rewards/counters bypassed role=%d.",
        atomic_load(&lan_player_role));
    original_combat_result_ready(fight, result, NULL);
    arena_unroot(&root);
}
