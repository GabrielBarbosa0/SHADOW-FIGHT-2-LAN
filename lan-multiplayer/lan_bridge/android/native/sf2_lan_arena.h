/* Independent arena bootstrap for DE ARM64. See DUEL-LAN-SEPARATION.md.
 * No call to the campaign launcher 0x33BC8A4 or InfoBattle button handlers.
 */
static _Atomic bool independent_arena;
// 0 lobby, 1 queued, 2 loading, 3 fighting, -1 startup failed.
static _Atomic int arena_phase;
static _Thread_local bool arena_initializing_controls;
static void *arena_controls_config;
static uint32_t arena_config_handle, arena_controls_handle;
static void *(*original_config_resolve)(const void *);
static InstanceMethod original_action_buttons_init, original_stick_start;

static uint32_t arena_root(void *object) {
    return ((uint32_t (*)(void *, bool))(il2cpp_image_base + 0x1A6E738u))(object, false);
}

static void arena_unroot(uint32_t *handle) {
    if (*handle) ((void (*)(uint32_t))(il2cpp_image_base + 0x1A6E7C0u))(*handle);
    *handle = 0;
}

static void arena_release(void) {
    atomic_store(&arena_phase, 0);
    atomic_store(&independent_arena, false);
    arena_controls_config = NULL;
    arena_unroot(&arena_controls_handle);
    arena_unroot(&arena_config_handle);
}

static void *hooked_arena_config_resolve(const void *method) {
    // This exact inflated MethodInfo is FGFDFAGFGEF<BuildSettingsConfig>.
    // The caller initializes it before entering the generic resolver.
    const void *build_settings_method = *(const void **)(il2cpp_image_base + 0x41D8DB8u);
    if (arena_initializing_controls && atomic_load(&independent_arena) &&
        arena_controls_config && method == build_settings_method) {
        LOGI("LAN arena controls: scoped BuildSettingsConfig resolved.");
        return arena_controls_config;
    }
    return original_config_resolve(method);
}

static void hooked_arena_action_buttons_init(void *self, const void *method) {
    bool previous = arena_initializing_controls;
    arena_initializing_controls = atomic_load(&independent_arena);
    original_action_buttons_init(self, method);
    if (arena_initializing_controls && self != NULL) {
        // ActionButtons.Init inherits the persistent player's raid state and
        // may enable _btnRaidCharge even though the independent LAN arena has
        // no consumables. Hide that control after the regular initialization;
        // punch, kick, ranged and magic keep their canonical visibility.
        ((void (*)(void *, bool, const void *))(
            il2cpp_image_base + 0x31928B4u))(self, false, NULL);
        LOGI("LAN arena controls: botao de carga de incursao ocultado.");
    }
    arena_initializing_controls = previous;
}

static void hooked_arena_stick_start(void *self, const void *method) {
    bool previous = arena_initializing_controls;
    arena_initializing_controls = atomic_load(&independent_arena);
    original_stick_start(self, method);
    arena_initializing_controls = previous;
}

static bool arena_prepare_controls(void) {
    void *klass = resolve_managed_class_in_namespace("Core.Configs.Models", "BuildSettingsConfig");
    if (!klass) {
        LOGE("LAN arena: Core.Configs.Models.BuildSettingsConfig class missing.");
        return false;
    }
    void *config = il2cpp_object_new(klass);
    uint32_t size = config ? il2cpp_object_get_size(config) : 0;
    if (size != 0x98u) {
        LOGE("LAN arena: BuildSettingsConfig size=%u expected=152.", size);
        return false;
    }
    // Only ActionButtons.Init / Stick.Start may see this temporary object.
    // Values from assets/sfml_data/mod/gamedata/BuildSettings.json, DE base.
    *(uint8_t *)((uint8_t *)config + 0x21u) = 1; // ShowController
    *(float *)((uint8_t *)config + 0x24u) = 55.0f; // PrimaryAngle
    *(float *)((uint8_t *)config + 0x28u) = 0.5f; // GripRelativeRadius
    *(float *)((uint8_t *)config + 0x2Cu) = 1.5f; // TouchZoneExtensionFactor
    arena_controls_handle = arena_root(config);
    arena_controls_config = config;
    return arena_controls_handle != 0;
}

// Clone List<T> reference containers so Clear/Add/replace cannot modify the
// template. Elements remain shared here; fighter profiles are cloned later by
// hooked_create_fight_profiles before their equipment or AI fields are changed.
static void *arena_copy_reference_list(void *source) {
    if (!source) return NULL;
    uint32_t size = il2cpp_object_get_size(source);
    if (size != 0x28u) return NULL;
    void *array = *(void **)((uint8_t *)source + 0x10u);
    int32_t count = *(int32_t *)((uint8_t *)source + 0x18u);
    uintptr_t capacity = array ? *(uintptr_t *)((uint8_t *)array + 0x18u) : 0;
    if (!array || count < 0 || (uintptr_t)count > capacity || capacity > 10000) return NULL;
    void *clone = il2cpp_object_new(*(void **)source);
    if (!clone) return NULL;
    uint32_t root = arena_root(clone);
    void *copy = ((void *(*)(void *, uintptr_t))(il2cpp_image_base + 0x1A6DF84u))(
        *(void **)array, capacity);
    if (copy) {
        for (int32_t i = 0; i < count; ++i) {
            void *element = *(void **)((uint8_t *)array + 0x20u + i * sizeof(void *));
            set_managed_field(copy, (void **)((uint8_t *)copy + 0x20u + i * sizeof(void *)), element);
        }
        set_managed_field(clone, (void **)((uint8_t *)clone + 0x10u), copy);
        *(int32_t *)((uint8_t *)clone + 0x18u) = count;
    }
    arena_unroot(&root);
    return copy ? clone : NULL;
}

static bool arena_detach_lists(void *config) {
    static const size_t offsets[] = {
        0x120u, 0x128u, 0x130u, 0x138u, 0x140u, 0x148u,
        0x158u, 0x160u, 0x168u, 0x170u, 0x178u
    };
    for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
        void **field = (void **)((uint8_t *)config + offsets[i]);
        if (!*field) continue;
        void *clone = arena_copy_reference_list(*field);
        if (!clone) {
            LOGE("LAN arena: cannot detach list offset=0x%zx size=%u.",
                offsets[i], il2cpp_object_get_size(*field));
            return false;
        }
        set_managed_field(config, field, clone);
    }
    return true;
}
