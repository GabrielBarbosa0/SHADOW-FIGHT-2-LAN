#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <inttypes.h>
#include <link.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "sf2_local_marker.h"

#define TAG "SF2LAN-NATIVE"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

#define PLAYER_ONE_INDEX 0
#define PLAYER_TWO_INDEX 1
#define INPUT_FRESH_MS 750
#define FIGHT_START_WAIT_TIMEOUT_MS 15000
#define REMOTE_FIGHT_STATE_FRESH_MS 500
#define FRAME_PACING_MAX_LEAD 8.0f
#define FRAME_PACING_ROUND_RESET_MIN_DROP 30.0f
#define AXIS_THRESHOLD 0.30f

#ifndef SF2_LAN_DIAGNOSTIC_ALLOW_REMOTE_AI
#define SF2_LAN_DIAGNOSTIC_ALLOW_REMOTE_AI 0
#endif

#ifndef SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
#define SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS 0
#endif

#define BUTTON_PUNCH (1u << 0)
#define BUTTON_KICK (1u << 1)
#define BUTTON_RANGED (1u << 2)
#define BUTTON_MAGIC (1u << 3)
#define BUTTON_BOSS (1u << 4)
#define BUTTON_PAUSE (1u << 5)

// RVAs confirmados na Definitive Edition 2.41.9 ARM64.
#define RVA_GET_AXIS_UP 0x3138B58u
#define RVA_GET_AXIS_DOWN 0x3138CB8u
#define RVA_GET_KEY 0x3138E70u
#define RVA_GET_KEY_UP 0x31393BCu
#define RVA_GET_AXIS_VALUE 0x313995Cu
#define RVA_GET_KEY_DOWN 0x313A4ECu
#define RVA_GAMEPAD_CONTROLLER_CURRENT 0x313890Cu
#define RVA_SET_GAMEPAD_DUAL_MODE 0x313A7F4u
#define RVA_GET_AXIS 0x313A918u
#define RVA_TOUCH_INPUT_CTOR 0x315D230u
#define RVA_PRE_FIGHT_VIEWER_INIT 0x31E2E08u
#define RVA_PRE_FIGHT_CREATE_VS 0x31E36DCu
#define RVA_PRE_FIGHT_OPEN_PAUSE 0x31E2EC4u
#define RVA_PRE_FIGHT_RENDER 0x31E34F0u
#define RVA_PRE_FIGHT_CLOSE_PAUSE 0x31E3574u
#define RVA_PAUSE_SCREEN_EXIT_CLICK 0x34C6204u
#define RVA_PAUSE_SCREEN_PLAY_CLICK 0x34C6364u
#define RVA_APPLICATION_CONTROLLER_UPDATE 0x32458E8u
#define RVA_FIGHT_SCENE_CREATE_FIGHT 0x3234A0Cu
#define RVA_FIGHT_SCENE_START_FIGHT 0x3234BB8u
#define RVA_FIGHT_SCENE_FIXED_UPDATE 0x3234C50u
#define RVA_FIGHT_FIXED_UPDATE 0x34EC2E4u
#define RVA_FIGHT_SIMULATION_STEP 0x34EEE70u
#define RVA_DOJO_SCENE_FIXED_UPDATE 0x3108844u
#define RVA_FIGHT_CONFIG_MANAGER_CURRENT 0x32936E4u
#define RVA_FIGHT_CONFIG_BY_NAME 0x32AD7D8u
#define RVA_SCENE_MANAGER_CURRENT 0x351B940u
#define RVA_SCENE_MANAGER_OPEN 0x35255B4u
#define RVA_FIGHT_FLOW_LAUNCH 0x33BC8A4u
// Metadata slot used by NJBJOBKIPLM to expose its static fight context.
#define RVA_FIGHT_FLOW_CLASS_SLOT 0x40B4E58u
#define RVA_REGISTER_INPUT_BINDING 0x33DEE24u
#define RVA_RESOLVE_INPUT_FIGHTER 0x33DF1ACu
#define RVA_FIGHTER_AI_ANIMATION_EVENT 0x33A4D40u
#define RVA_AI_PLANNER_INITIALIZE 0x30307ECu
#define RVA_AI_PLANNER_CANCEL 0x302EC50u
#define RVA_AI_PLANNER_SELECT_ACTION 0x302C034u
#define RVA_FIGHTER_CTOR 0x33987C0u
#define RVA_ANIMATION_SELECT_ACTION 0x347E334u
// FOEDLNHCMNF: computes the active action frame, including interpolation state.
static int32_t (*animation_current_frame)(void *, const void *);
#define RVA_FIGHTER_BUILD_MODEL 0x3398108u
#define RVA_RANDOM_FIGHTER_PROFILE_CREATE 0x33C1AF0u
#define RVA_CREATE_FIGHT_PROFILES 0x33C289Cu
#define RVA_FIGHTER_APPLY_CONFIG_ITEM 0x3397218u
#define RVA_FIGHTER_APPLY_EQUIPMENT_ITEM 0x339BA2Cu
#define RVA_FIGHT_INPUT_PRESS 0x34E94C4u
#define RVA_FIGHT_INPUT_RELEASE 0x34EC58Cu
#define RVA_FIGHTER_INPUT_CONTROLLER_ACTIVATE 0x31D0CF8u
#define RVA_FIGHTER_ACTION_EVENT 0x33A64A4u
#define RVA_FIGHTER_ACCEPTS_HUMAN_INPUT 0x339FA94u
#define RVA_IL2CPP_ASSEMBLY_GET_IMAGE 0x1A6DF98u
#define RVA_IL2CPP_CLASS_FROM_NAME 0x1A6DFD0u
#define RVA_IL2CPP_DOMAIN_GET 0x1A6E4C8u
#define RVA_IL2CPP_DOMAIN_GET_ASSEMBLIES 0x1A6E4D4u
#define RVA_IL2CPP_OBJECT_GET_SIZE 0x1A6E89Cu
#define RVA_IL2CPP_OBJECT_NEW 0x1A6E8A4u
#define RVA_IL2CPP_STRING_NEW 0x1A6E908u
#define RVA_FIGHT_CONFIG_CLEAR_PLAYER 0x31200C0u
#define RVA_FIGHT_CONFIG_SET_PLAYER 0x3120130u
#define RVA_FIGHT_CONFIG_CLEAR_OPPONENT 0x3120190u
#define RVA_FIGHT_CONFIG_SET_OPPONENT 0x31215FCu
#define RVA_FIGHT_CONFIG_EQUIPMENT_RULE_GET 0x3121DCCu
#define RVA_PLAYER_PROFILE_COPY_CTOR 0x3169DC4u
#define RVA_PLAYER_PROFILE_ITEM_BY_SLOT 0x316F390u
#define RVA_PLAYER_PROFILE_ITEM_GET 0x316F674u
#define RVA_PLAYER_PROFILE_SET_ITEM 0x316F7E8u
#define RVA_PLAYER_PROFILE_REBUILD_MODEL_RESOURCES 0x316FFA8u
#define RVA_ITEM_BY_NAME 0x32AC484u
#define RVA_ITEM_MANAGER_CURRENT 0x32A917Cu
#define RVA_ITEM_MANAGER_BY_NAME 0x3216890u
#define RVA_PRE_FIGHT_TIME_PASSED_FRAMES 0x31E2D60u
#define RVA_PRE_FIGHT_TIME_TOTAL_FRAMES 0x31E4194u
#define RVA_PRE_FIGHT_TIME_LEFT 0x31E42A0u
#define RVA_PRE_FIGHT_TIME_LEFT_FRAMES 0x31E51D4u
// LEGACY MISIDENTIFICATION: these five RVAs below are MAGIC charge, NOT HP
// or round results. See COMBAT-MAPPING-P152.md. Kept for wire compatibility
// during read-only mapping; do not build new combat authority on these names.
#define RVA_FIGHTER_APPLY_DAMAGE 0x339CF90u
#define RVA_FIGHTER_DAMAGE_GET 0x33A6D0Cu
#define RVA_FIGHTER_DAMAGE_SET 0x339B580u
#define RVA_FIGHTER_RESOLVE_RESULT 0x3397894u
#define RVA_FIGHTER_ROUNDS_LOST_GET 0x33A8604u
#define RVA_FIGHTER_POSITION_GET 0x339FB0Cu
#define RVA_NODE_POSITION_COPY 0x3321460u
#define RVA_BACKGROUND_RENDER 0x318A060u
#define RVA_GROUND_MARKER_RENDER 0x318A730u
#define RVA_SCREEN_MODEL_RENDER 0x336BCE8u
#define RVA_COMBO_CREATE_CRITICAL 0x333C438u
#define RVA_COMBO_CREATE_SHOCK 0x333BFCCu
#define RVA_COMBO_CREATE_HEAD 0x333C4B4u
#define RVA_COMBO_CREATE_COMBO 0x333B914u
#define RVA_VECTOR3_POSITION_SET 0x2FA6690u
// System.Xml.XmlAttribute.set_Value(string). The game's counter store obtains
// the existing CurrentValue attribute and writes through this virtual setter.
// Filtering that exact attribute keeps LAN counters transient without blocking
// unrelated attributes or document serialization.
#define RVA_XML_ATTRIBUTE_SET_VALUE 0x38B715Cu

#if SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
#define DIAGNOSTIC_FIGHTER_FLOAT_COUNT 16
#endif

#define FIGHT_SCENE_FIGHT_OFFSET 0x90u
#define FIGHT_SCENE_PRE_FIGHT_OFFSET 0x98u
#define FIGHT_PLAYER_OFFSET 0xB0u
#define FIGHT_OPPONENT_OFFSET 0xB8u
#define FIGHT_CONFIG_MODE_OFFSET 0x18u
#define FIGHT_MODE_PVP 17
#define FIGHT_CONFIG_BASE_EQUIPMENT_RULE_OFFSET 0x30u
#define FIGHT_CONFIG_EQUIPMENT_RULE_OFFSET 0x150u
#define FIGHTER_PROFILE_OFFSET 0x148u
#define FIGHTER_OPPONENT_OFFSET 0x130u
#define FIGHTER_AI_PLANNER_OFFSET 0x298u
#define FIGHTER_POSITION_MODEL_OFFSET 0x250u
#define FIGHTER_ACTIVE_CONTROL_OFFSET 0x220u
#define FIGHTER_INPUT_ENABLED_OFFSET 0x160u
#define FIGHTER_INPUT_CONTROLLER_OFFSET 0x258u
#define FIGHT_STAGE_OFFSET 0x190u
#define POSITION_MODEL_ROOT_NODE_OFFSET 0x30u

#define PRE_FIGHT_VIEWER_OFFSET 0x80u
#define VIEWER_LEFT_MODEL_OFFSET 0x58u
#define VIEWER_RIGHT_MODEL_OFFSET 0x60u
#define SCREEN_MODEL_LIFE_BAR_OFFSET 0x30u
#define LIFE_BAR_VALUE_OFFSET 0x80u
#define LIFE_BAR_HIT_VALUE_OFFSET 0x84u

#define PROFILE_SKELETON_OFFSET 0xB8u
#define PROFILE_AI_CONTROLLED_OFFSET 0x68u
#define PROFILE_WEAPON_OFFSET 0xC0u
#define PROFILE_ARMOR_OFFSET 0xC8u
#define PROFILE_HELM_OFFSET 0xD0u
#define PROFILE_RANGED_OFFSET 0xD8u
#define PROFILE_MAGIC_OFFSET 0xE0u
#define PROFILE_NAME_OFFSET 0x188u
#define PROFILE_AVATAR_OFFSET 0x198u
#define PROFILE_MODEL_RESOURCES_OFFSET 0x28u
#define PROFILE_WEAPON_PERKS_OFFSET 0x1B0u
#define PROFILE_ARMOR_PERKS_OFFSET 0x1B8u
#define PROFILE_HELM_PERKS_OFFSET 0x1C0u

#define FIGHT_CONFIG_IDENTITY_MAX 512

typedef bool (*BoolInputMethod)(void *, int32_t, int32_t, const void *);
typedef float (*FloatInputMethod)(void *, int32_t, int32_t, const void *);
typedef void (*FightSceneCreateFightMethod)(void *, void *, void *, void *, const void *);
typedef void (*InstanceMethod)(void *, const void *);
typedef bool (*SceneManagerOpenMethod)(
    void *, int32_t, void *, void *, bool, const void *);
typedef void (*FightFlowLaunchMethod)(
    void *, bool, void *, bool, bool, bool, const void *);
typedef void (*RegisterInputBindingMethod)(int32_t, int32_t, int32_t, const void *);
typedef void *(*ResolveInputFighterMethod)(void *, const void *);
typedef void *(*GetCurrentMethod)(const void *);
typedef void (*SetBoolMethod)(void *, bool, const void *);
typedef void *(*ObjectNewMethod)(void *);
typedef uint32_t (*ObjectGetSizeMethod)(void *);
typedef void *(*DomainGetMethod)(void);
typedef const void **(*DomainGetAssembliesMethod)(void *, size_t *);
typedef void *(*AssemblyGetImageMethod)(const void *);
typedef void *(*ClassFromNameMethod)(void *, const char *, const char *);
typedef void *(*StringNewMethod)(const char *);
typedef void (*TouchInputCtorMethod)(void *, int32_t, int32_t, const void *);
typedef void (*PreFightViewerInitMethod)(
    void *, void *, void *, void *, bool, const void *);
typedef void (*PreFightCreateVSMethod)(
    void *, void *, void *, int32_t, bool, bool, bool, bool, const void *);
typedef void (*FightInputMethod)(void *, void *, const void *);
typedef void (*FighterInputControllerMethod)(void *, int32_t, const void *);
typedef bool (*FighterHumanInputMethod)(void *, const void *);
typedef bool (*SelectAnimationMethod)(void *, void *, int32_t, bool, bool, int32_t, const void *);
static SelectAnimationMethod original_select_animation;
typedef void *(*PlannerSelectActionMethod)(
    void *, void *, int32_t, const void *);
typedef void *(*GetSingletonMethod)(const void *);
typedef void *(*GetFightConfigByNameMethod)(void *, void *, const void *);
typedef void (*ConfigInstanceMethod)(void *, const void *);
typedef void (*ConfigProfileMethod)(void *, void *, const void *);
typedef void (*ProfileCopyCtorMethod)(void *, void *, const void *);
typedef void *(*ProfileItemBySlotMethod)(void *, void *, const void *);
typedef void *(*ProfileItemGetMethod)(void *, void *, void *, const void *);
typedef void (*ProfileSetItemMethod)(void *, void *, void *, const void *);
typedef void *(*ItemByNameMethod)(void *, const void *);
typedef void *(*ItemManagerByNameMethod)(void *, void *, const void *);
typedef void (*GcWbarrierSetFieldMethod)(void *, void **, void *);
typedef int32_t (*IntInstanceMethod)(void *, const void *);
typedef float (*FighterFloatMethod)(void *, const void *);
typedef void (*FighterSetFloatMethod)(void *, float, const void *);
typedef void (*FighterApplyEquipmentItemMethod)(
    void *, void *, bool, bool, bool, const void *);
typedef void (*FighterApplyConfigItemMethod)(
    void *, void *, void *, const void *);
typedef void *(*RandomFighterProfileCreateMethod)(const void *);
typedef void (*CreateFightProfilesMethod)(
    void *, void **, void **, const void *);
typedef struct { float x; float y; float z; } Vector3Value;
typedef void *(*ObjectGetterMethod)(void *, const void *);
typedef void (*VectorSetMethod)(void *, float, float, float, const void *);
typedef void (*NodePositionCopyMethod)(void *, void *, const void *);
typedef void (*XmlAttributeSetValueMethod)(void *, void *, const void *);
typedef void (*CombatMatchFinishMethod)(void *, bool, const void *);
typedef void (*CombatResultReadyMethod)(void *, void *, const void *);

static BoolInputMethod original_get_axis_up;
static BoolInputMethod original_get_axis_down;
static BoolInputMethod original_get_key;
static BoolInputMethod original_get_key_up;
static FloatInputMethod original_get_axis_value;
static BoolInputMethod original_get_key_down;
static BoolInputMethod original_get_axis;
static FightSceneCreateFightMethod original_fight_scene_create_fight;
static InstanceMethod original_fight_scene_start_fight;
static InstanceMethod original_fight_scene_fixed_update;
static InstanceMethod original_fight_fixed_update;
static InstanceMethod original_fight_simulation_step;
static InstanceMethod original_dojo_scene_fixed_update;
static InstanceMethod original_map_scene_update;
static void (*original_map_scene_activate)(void *, void *, const void *);
static GetSingletonMethod scene_manager_current;
static SceneManagerOpenMethod scene_manager_open;
static FightFlowLaunchMethod fight_flow_launch;
static uintptr_t il2cpp_image_base;
static RegisterInputBindingMethod original_register_input_binding;
static ResolveInputFighterMethod original_resolve_input_fighter;
static FightInputMethod original_fighter_ai_animation_event;
static ConfigProfileMethod ai_planner_initialize;
static InstanceMethod ai_planner_cancel;
static PlannerSelectActionMethod original_ai_planner_select_action;
static ConfigProfileMethod original_fighter_ctor;
static ConfigProfileMethod original_fighter_build_model;
static FighterApplyConfigItemMethod original_fighter_apply_config_item;
static RandomFighterProfileCreateMethod original_random_fighter_profile_create;
static CreateFightProfilesMethod original_create_fight_profiles;
static FighterApplyEquipmentItemMethod original_fighter_apply_equipment_item;
static GetCurrentMethod gamepad_controller_current;
static SetBoolMethod set_gamepad_dual_mode;
static ObjectNewMethod il2cpp_object_new;
static ObjectGetSizeMethod il2cpp_object_get_size;
static DomainGetMethod il2cpp_domain_get;
static DomainGetAssembliesMethod il2cpp_domain_get_assemblies;
static AssemblyGetImageMethod il2cpp_assembly_get_image;
static ClassFromNameMethod il2cpp_class_from_name;
static StringNewMethod il2cpp_string_new;
static TouchInputCtorMethod touch_input_ctor;
static PreFightViewerInitMethod original_pre_fight_viewer_init;
static PreFightCreateVSMethod original_pre_fight_create_vs;
static InstanceMethod original_pre_fight_open_pause;
static InstanceMethod original_pre_fight_render;
static InstanceMethod original_pre_fight_close_pause;
static InstanceMethod original_pause_screen_exit_click;
static InstanceMethod original_pause_screen_play_click;
static InstanceMethod original_application_controller_update;
static FightInputMethod original_fight_input_activate;
static FightInputMethod original_fight_input_deactivate;
static FighterInputControllerMethod original_fighter_input_controller_activate;
static FightInputMethod original_fighter_action_event;
static FighterHumanInputMethod original_fighter_accepts_human_input;
static GetSingletonMethod fight_config_manager_current;
static GetFightConfigByNameMethod fight_config_by_name;
static ConfigInstanceMethod fight_config_clear_player;
static ConfigProfileMethod fight_config_set_player;
static ConfigInstanceMethod fight_config_clear_opponent;
static ConfigProfileMethod fight_config_set_opponent;
static ObjectGetterMethod original_fight_config_equipment_rule_get;
static ProfileCopyCtorMethod player_profile_copy_ctor;
static ProfileItemBySlotMethod original_player_profile_item_by_slot;
static ProfileItemGetMethod original_player_profile_item_get;
static ProfileSetItemMethod player_profile_set_item;
static InstanceMethod player_profile_rebuild_model_resources;
static ItemByNameMethod item_by_name;
static GetSingletonMethod item_manager_current;
static ItemManagerByNameMethod item_manager_by_name;
static GcWbarrierSetFieldMethod il2cpp_gc_wbarrier_set_field;
static IntInstanceMethod pre_fight_time_passed_frames;
static IntInstanceMethod pre_fight_time_total_frames;
static IntInstanceMethod pre_fight_time_left;
static IntInstanceMethod pre_fight_time_left_frames;
static FighterSetFloatMethod original_fighter_apply_damage;
static FighterFloatMethod fighter_damage_get;
static FighterSetFloatMethod fighter_damage_set;
static InstanceMethod fighter_resolve_result;
static IntInstanceMethod fighter_rounds_lost_get;
static ObjectGetterMethod fighter_position_get;
static VectorSetMethod fighter_position_set;
static NodePositionCopyMethod original_node_position_copy;
static XmlAttributeSetValueMethod original_xml_attribute_set_value;
static CombatMatchFinishMethod original_combat_match_finish;
static CombatResultReadyMethod original_combat_result_ready;
#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION
static NodePositionCopyMethod model_translate;
#endif
#if SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
static FighterFloatMethod diagnostic_fighter_float_readers[DIAGNOSTIC_FIGHTER_FLOAT_COUNT];
static uint32_t diagnostic_previous_float_bits[2][DIAGNOSTIC_FIGHTER_FLOAT_COUNT];
static bool diagnostic_previous_float_valid[2];
static uint32_t diagnostic_float_generation;
struct diagnostic_fight_scalars {
    uint32_t value_118;
    uint32_t value_11c;
    uint64_t value_120;
    int32_t value_128;
    int32_t value_130;
    uint32_t bits_134;
    int32_t value_13c;
    uint32_t bits_144;
    int32_t value_17c;
    uint16_t flags;
};
static struct diagnostic_fight_scalars diagnostic_previous_fight_scalars;
static bool diagnostic_previous_fight_scalars_valid;
struct diagnostic_hud_state {
    int32_t time_left;
    int32_t time_left_frames;
    uint32_t left_life_bits;
    uint32_t left_hit_bits;
    uint32_t right_life_bits;
    uint32_t right_hit_bits;
};
static struct diagnostic_hud_state diagnostic_previous_hud_state;
static bool diagnostic_previous_hud_state_valid;
#endif
static void *touch_input_class;
static bool touch_input_class_lookup_attempted;
static void *player_profile_class;
static bool player_profile_class_lookup_attempted;

static _Atomic uint32_t horizontal_bits;
static _Atomic uint32_t vertical_bits;
static _Atomic uint32_t buttons;
static _Atomic uint32_t key_down_latch;
static _Atomic uint32_t key_up_latch;
static _Atomic uint32_t axis_down_latch;
static _Atomic uint32_t axis_up_latch;
static _Atomic int64_t received_at_ms;
static _Atomic uint32_t local_left_x_bits;
static _Atomic uint32_t local_left_y_bits;
static _Atomic uint32_t local_dpad_x_bits;
static _Atomic uint32_t local_dpad_y_bits;
static _Atomic uint32_t local_buttons;
static _Atomic uint32_t local_touch_buttons;
static _Atomic uint32_t local_touch_button_pulses;
static _Atomic int32_t local_touch_direction;
static _Atomic bool hook_installed;
static _Atomic bool hook_failed;
static _Atomic bool session_ready;
static _Atomic bool lan_fight_active;
static _Atomic bool lan_pause_effective;
static _Atomic bool lan_local_pause_state;
static _Atomic uint32_t lan_local_pause_generation;
static _Atomic bool lan_remote_pause_state;
static _Atomic uint32_t lan_remote_pause_generation;
static _Atomic uint32_t lan_remote_pause_applied_generation;
static _Atomic bool lan_applying_remote_pause;
static _Atomic bool lan_local_forfeit_requested;
static _Atomic bool lan_arena_start_requested;
static _Atomic bool logged_player_two_input;
static _Atomic uint32_t fight_create_count;
static _Atomic uint32_t input_route_log_count;
static _Atomic uint32_t injected_input_log_count;
static _Atomic uint32_t local_input_reroute_log_count;
static _Atomic uint32_t fight_input_source_log_count;
static _Atomic uint32_t input_controller_activate_log_count;
static _Atomic uint32_t remote_controller_activate_log_count;
static _Atomic uint32_t fighter_action_event_log_count;
static _Atomic uint32_t suppressed_remote_ai_log_count;
static _Atomic bool remote_ai_initialization_forwarded;
static _Atomic uint32_t suppressed_remote_ai_input_count;
static _Atomic uint32_t injected_buttons;
static _Atomic int32_t injected_direction;
static _Atomic uintptr_t lan_local_profile;
static _Atomic uintptr_t lan_remote_profile;
static _Atomic uintptr_t lan_local_fighter;
static _Atomic uintptr_t lan_remote_fighter;
static _Atomic uintptr_t lan_remote_ai_planner;
static _Atomic uintptr_t lan_active_scene;
static _Atomic uintptr_t lan_active_fight;
static _Atomic uintptr_t lan_active_pre_fight;
static _Atomic uintptr_t lan_viewer_profiles[2];
static _Atomic uint32_t lan_viewer_health_bits[2];
static _Atomic uint32_t lan_viewer_health_log_count;
static _Atomic uint32_t lan_viewer_health_epoch;
static _Atomic uint32_t lan_fight_generation;
static _Atomic int64_t fight_created_at_ms;
static _Atomic int64_t fight_start_at_ms;
static _Atomic bool fight_start_logged;
static _Atomic bool fight_wait_timeout_logged;
static _Atomic bool fight_start_method_invoked;
static _Atomic bool fight_wakeup_input_sent;
static _Atomic uint32_t fight_state_tick;
static _Atomic uint32_t fight_state_bits[8];
static _Atomic uint32_t fight_authority_bits[2];
static _Atomic int32_t fight_authority_rounds[2];
static _Atomic uint32_t fight_authority_position_bits[6];
static _Atomic uint32_t remote_authority_damage_bits[2];
static _Atomic int32_t remote_authority_rounds[2];
static _Atomic uint32_t remote_authority_position_bits[6];
static _Atomic int64_t remote_authority_received_at_ms;
static _Atomic uint32_t spatial_calibration_generation;
static _Atomic uint32_t spatial_write_log_count;
static _Atomic uint32_t spatial_hook_log_count;
static _Atomic uint32_t spatial_rejection_log_count;
static _Atomic uint32_t facing_write_log_count;
static _Atomic uint32_t combat_write_log_count;
static float spatial_anchor_local[6];
static float spatial_anchor_remote[6];
static _Atomic int32_t lan_player_role;
static _Atomic uint32_t suppressed_client_damage_count;
static _Atomic uint32_t remote_time_passed_bits;
static _Atomic int64_t remote_fight_state_received_at_ms;
static _Atomic uint32_t pacing_hold_count;
static _Atomic uint32_t pacing_local_generation;
static _Atomic uint32_t pacing_remote_generation;
static _Atomic uint32_t pacing_last_local_clock_bits;
static _Atomic uint32_t pacing_last_remote_clock_bits;
static _Atomic int32_t lan_original_fight_mode;
static _Atomic uint64_t lan_original_fight_fingerprint;
static _Thread_local bool dispatching_remote_control;
static _Thread_local bool forwarding_remote_ai_initialization;
static _Thread_local bool constructing_lan_fight;
static _Thread_local bool applying_remote_damage;

// A queda do transporte encerra session_ready imediatamente, mas a FightScene
// e seus Fighters continuam vivos ate o resultado/teardown na thread Unity.
// Durante essa janela os callbacks tardios do jogo ainda devem enxergar o
// equipamento transitorio LAN, nunca o perfil persistente do save.
static bool lan_equipment_lock_active(void) {
    return constructing_lan_fight ||
        atomic_load_explicit(&session_ready, memory_order_acquire) ||
        atomic_load_explicit(&lan_fight_active, memory_order_acquire);
}

// BJAHDOHJIKI: +0x10 primary pointer SpriteRenderer; +0x90 stage model.
// FPCGLHGCLJP's fourth explicit argument is the right fighter scalar (+0x10).
// Scope the pointer to this synchronous render; do not retain managed objects.
static void (*original_background_render)(void *, void *, void *, void *, void *, float, const void *);
static void (*original_ground_marker_render)(void *, void *, float, float, const void *);
static _Thread_local void *marker_render_owner;
static _Thread_local void *marker_right_coordinate;
static void *(*marker_component_game_object)(void *, const void *);
static void (*marker_game_object_active)(void *, bool, const void *);
static void *(*marker_sprite_get)(void *, const void *);
static void (*marker_sprite_set)(void *, void *, const void *);

static void hooked_background_render(void *self, void *center, void *bounds,
    void *left, void *right, float zoom, const void *method) {
    void *previous_owner = marker_render_owner;
    void *previous_right = marker_right_coordinate;
    marker_render_owner = self;
    marker_right_coordinate = right;
    original_background_render(self, center, bounds, left, right, zoom, method);
    if (self != NULL && atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        void *primary = *(void **)((uint8_t *)self + 0x10u);
        void *secondary = *(void **)((uint8_t *)self + 0x18u);
        if (primary != NULL && secondary != NULL) {
            // Dual-controller mode changes the primary texture to arrowSecondPlayer
            // (0x318AB34) and enables the secondary golden arrow. Keep one gold
            // local pointer without touching the dual input mode or camera flags.
            void *gold = marker_sprite_get(secondary, NULL);
            if (gold != NULL && marker_sprite_get(primary, NULL) != gold)
                marker_sprite_set(primary, gold, NULL);
            void *first_object = marker_component_game_object(primary, NULL);
            void *second_object = marker_component_game_object(secondary, NULL);
            if (first_object != NULL) marker_game_object_active(first_object, true, NULL);
            if (second_object != NULL) marker_game_object_active(second_object, false, NULL);
        }
    }
    marker_render_owner = previous_owner;
    marker_right_coordinate = previous_right;
}

static void hooked_ground_marker_render(void *self, void *sprite,
    float x, float y, const void *method) {
    if (self != NULL && self == marker_render_owner && marker_right_coordinate != NULL &&
        atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        void *stage = *(void **)((uint8_t *)self + 0x90u);
        bool primary = sprite == *(void **)((uint8_t *)self + 0x10u);
        int role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
        if (stage != NULL && primary) {
            float old_x = x;
            x = lan_local_marker_x(true, role, primary, x,
                *(float *)((uint8_t *)stage + 0x40u),
                *(float *)((uint8_t *)marker_right_coordinate + 0x10u),
                *(float *)((uint8_t *)self + 0x64u),
                *(float *)((uint8_t *)self + 0x7cu));
            static unsigned marker_samples;
            if ((marker_samples++ % 600u) == 0u)
                LOGI("LAN local marker: role=%d side=%s originalX=%.2f localX=%.2f y=%.2f.",
                    role, role == 2 ? "right" : "left", old_x, x, y);
        }
    }
    original_ground_marker_render(self, sprite, x, y, method);
}
static _Atomic uint32_t profile_item_trace_count;
static _Atomic bool profile_item_trace_enabled;
static _Atomic uint32_t fighter_item_override_count;
static _Atomic uint32_t fighter_config_item_block_count;
static _Atomic uint32_t random_profile_override_count;

static pthread_mutex_t fight_config_identity_mutex = PTHREAD_MUTEX_INITIALIZER;
static char lan_original_fight_identity[FIGHT_CONFIG_IDENTITY_MAX + 1];

static bool should_hold_lan_fight(void);
static void reset_round_pacing_state(void);
static void hooked_fight_scene_start_fight(void *self, const void *method);

static int64_t now_ms(void);
static float bits_float(uint32_t value);
static uint32_t float_bits(float value);

static uint64_t hash_bytes(uint64_t hash, const void *data, size_t size) {
    const uint8_t *bytes = (const uint8_t *)data;
    for (size_t index = 0; index < size; index++) {
        hash ^= bytes[index];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static int32_t managed_string_length(void *managed_string) {
    if (managed_string == NULL) return 0;
    int32_t length = *(int32_t *)((uint8_t *)managed_string + 0x10u);
    return length >= 0 && length <= 4096 ? length : 0;
}

static uint64_t hash_managed_string(uint64_t hash, void *managed_string) {
    int32_t length = managed_string_length(managed_string);
    hash = hash_bytes(hash, &length, sizeof(length));
    if (length > 0) {
        hash = hash_bytes(hash, (uint8_t *)managed_string + 0x14u,
            (size_t)length * sizeof(uint16_t));
    }
    return hash;
}

static size_t copy_managed_string_ascii(void *managed_string, char *output, size_t capacity) {
    if (capacity == 0) return 0;
    int32_t length = managed_string_length(managed_string);
    if (length <= 0) {
        output[0] = '\0';
        return 0;
    }
    const uint16_t *characters = (const uint16_t *)((uint8_t *)managed_string + 0x14u);
    size_t written = 0;
    for (int32_t index = 0; index < length && written + 1 < capacity; index++) {
        uint16_t value = characters[index];
        output[written++] = value >= 0x20 && value <= 0x7e ? (char)value : '?';
    }
    output[written] = '\0';
    return written;
}

static void append_config_identity(
    char *identity,
    size_t capacity,
    uint32_t offset,
    void *managed_string
) {
    char value[128];
    if (copy_managed_string_ascii(managed_string, value, sizeof(value)) == 0) return;
    size_t used = strnlen(identity, capacity);
    if (used >= capacity - 1) return;
    snprintf(identity + used, capacity - used, "%03x=%s;", offset, value);
}

static void capture_original_fight_config(void *config) {
    if (config == NULL) {
        atomic_store_explicit(&lan_original_fight_mode, -1, memory_order_release);
        atomic_store_explicit(&lan_original_fight_fingerprint, 0, memory_order_release);
        return;
    }

    static const uint32_t string_offsets[] = {
        0x30u, 0x38u, 0x48u, 0xE0u, 0x118u, 0x150u, 0x188u
    };
    static const uint32_t scalar_offsets[] = {
        0x18u, 0x28u, 0x50u, 0x54u, 0x64u
    };
    uint64_t fingerprint = UINT64_C(14695981039346656037);
    for (size_t index = 0; index < sizeof(scalar_offsets) / sizeof(scalar_offsets[0]); index++) {
        uint32_t value = *(uint32_t *)((uint8_t *)config + scalar_offsets[index]);
        fingerprint = hash_bytes(fingerprint, &value, sizeof(value));
    }

    char identity[FIGHT_CONFIG_IDENTITY_MAX + 1] = {0};
    for (size_t index = 0; index < sizeof(string_offsets) / sizeof(string_offsets[0]); index++) {
        void *value = *(void **)((uint8_t *)config + string_offsets[index]);
        fingerprint = hash_managed_string(fingerprint, value);
        append_config_identity(identity, sizeof(identity), string_offsets[index], value);
    }
    int32_t mode = *(int32_t *)((uint8_t *)config + FIGHT_CONFIG_MODE_OFFSET);
    if (identity[0] == '\0') {
        snprintf(identity, sizeof(identity), "mode=%d;anonymous-config", mode);
    }
    if (fingerprint == 0) fingerprint = 1;

    pthread_mutex_lock(&fight_config_identity_mutex);
    strncpy(lan_original_fight_identity, identity, FIGHT_CONFIG_IDENTITY_MAX);
    lan_original_fight_identity[FIGHT_CONFIG_IDENTITY_MAX] = '\0';
    pthread_mutex_unlock(&fight_config_identity_mutex);
    atomic_store_explicit(&lan_original_fight_mode, mode, memory_order_release);
    atomic_store_explicit(
        &lan_original_fight_fingerprint, fingerprint, memory_order_release);
    LOGI("FightConfig original: mode=%d fingerprint=%016llx identity=%s.",
        mode, (unsigned long long)fingerprint, identity);
}

#define REMOTE_ITEM_ID_MAX 96

struct remote_fighter_profile {
    bool available;
    int32_t level;
    char armor[REMOTE_ITEM_ID_MAX + 1];
    char helm[REMOTE_ITEM_ID_MAX + 1];
    char weapon[REMOTE_ITEM_ID_MAX + 1];
    char ranged[REMOTE_ITEM_ID_MAX + 1];
    char magic[REMOTE_ITEM_ID_MAX + 1];
};

static pthread_mutex_t remote_profile_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct remote_fighter_profile remote_profile;
static pthread_mutex_t local_profile_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct remote_fighter_profile local_profile;

static struct remote_fighter_profile snapshot_remote_profile(void) {
    struct remote_fighter_profile snapshot;
    pthread_mutex_lock(&remote_profile_mutex);
    snapshot = remote_profile;
    pthread_mutex_unlock(&remote_profile_mutex);
    return snapshot;
}

static struct remote_fighter_profile snapshot_local_profile(void) {
    struct remote_fighter_profile snapshot;
    pthread_mutex_lock(&local_profile_mutex);
    snapshot = local_profile;
    pthread_mutex_unlock(&local_profile_mutex);
    return snapshot;
}

// A cena mantém a identidade mundial fixa: P1 ocupa a esquerda e P2 a
// direita nas duas telas. "Local" muda conforme o aparelho (P1 no host, P2
// no convidado), portanto nunca pode ser usado diretamente como lado visual.
static struct remote_fighter_profile snapshot_player_one_profile(void) {
    int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    return role == 2 ? snapshot_remote_profile() : snapshot_local_profile();
}

static struct remote_fighter_profile snapshot_player_two_profile(void) {
    int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    return role == 2 ? snapshot_local_profile() : snapshot_remote_profile();
}

static void *first_list_item(void *list) {
    if (list == NULL) return NULL;
    int32_t size = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    if (size <= 0 || items == NULL) return NULL;
    return *(void **)((uint8_t *)items + 0x20u);
}

static void *resolve_managed_class_in_namespace(const char *namespace_name, const char *name) {
    if (il2cpp_domain_get == NULL || il2cpp_domain_get_assemblies == NULL ||
        il2cpp_assembly_get_image == NULL || il2cpp_class_from_name == NULL) return NULL;

    void *domain = il2cpp_domain_get();
    size_t assembly_count = 0;
    const void **assemblies = domain == NULL ? NULL
        : il2cpp_domain_get_assemblies(domain, &assembly_count);
    for (size_t i = 0; assemblies != NULL && i < assembly_count; i++) {
        void *image = il2cpp_assembly_get_image(assemblies[i]);
        if (image == NULL) continue;
        void *klass = il2cpp_class_from_name(image, namespace_name, name);
        if (klass != NULL) return klass;
    }
    return NULL;
}

static void *resolve_managed_class(const char *name) {
    return resolve_managed_class_in_namespace("", name);
}

// Defined by sf2_lan_arena.h later in this translation unit. Profiles copied
// by the game's copy constructor retain references to these mutable List<T>
// instances, so LAN clones must detach them before rebuilding resources or
// clearing perks.
static void *arena_copy_reference_list(void *source);
static void set_managed_field(void *owner, void **target, void *value);

static bool detach_profile_reference_list(
    void *copy,
    void *source,
    size_t offset,
    const char *label
) {
    void *source_list = *(void **)((uint8_t *)source + offset);
    if (source_list == NULL) return true;
    void *detached = arena_copy_reference_list(source_list);
    if (detached == NULL) {
        LOGE("Perfil LAN: falha ao isolar lista %s offset=0x%zx.", label, offset);
        return false;
    }
    set_managed_field(copy, (void **)((uint8_t *)copy + offset), detached);
    return true;
}

static void *clone_player_profile(void *source) {
    if (source == NULL || il2cpp_object_new == NULL || player_profile_copy_ctor == NULL) {
        return NULL;
    }
    if (player_profile_class == NULL && !player_profile_class_lookup_attempted) {
        player_profile_class_lookup_attempted = true;
        player_profile_class = resolve_managed_class("EFPINIIBPLJ");
        LOGI("FightPVP: classe de perfil localizada: %p.", player_profile_class);
    }
    if (player_profile_class == NULL) return NULL;

    void *copy = il2cpp_object_new(player_profile_class);
    if (copy == NULL) return NULL;
    player_profile_copy_ctor(copy, source, NULL);
    bool detached =
        detach_profile_reference_list(
            copy, source, PROFILE_MODEL_RESOURCES_OFFSET, "model-resources") &&
        detach_profile_reference_list(
            copy, source, PROFILE_WEAPON_PERKS_OFFSET, "weapon-perks") &&
        detach_profile_reference_list(
            copy, source, PROFILE_ARMOR_PERKS_OFFSET, "armor-perks") &&
        detach_profile_reference_list(
            copy, source, PROFILE_HELM_PERKS_OFFSET, "helm-perks");
    if (!detached) return NULL;
    return copy;
}

static void set_managed_field(void *owner, void **target, void *value) {
    if (il2cpp_gc_wbarrier_set_field != NULL) {
        il2cpp_gc_wbarrier_set_field(owner, target, value);
    } else {
        *target = value;
    }
}

static bool resolve_profile_appearance(
    struct remote_fighter_profile snapshot,
    const char **avatar,
    const char **skeleton
) {
    if (!snapshot.available || snapshot.armor[0] == '\0') return false;
    // O protocolo v2 aceita somente armaduras humanas do catalogo seguro.
    // Avatar e esqueleto nunca sao derivados do save nem de presets de chefes.
    *avatar = "avatar_hero";
    *skeleton = "Skeleton";
    return true;
}

static bool apply_profile_appearance(
    void *profile,
    struct remote_fighter_profile snapshot,
    const char *label,
    const char **skeleton_id
) {
    const char *avatar = NULL;
    const char *skeleton = NULL;
    if (profile == NULL || il2cpp_string_new == NULL ||
        !resolve_profile_appearance(snapshot, &avatar, &skeleton)) return false;

    void *managed_name = il2cpp_string_new("Shadow");
    void *managed_avatar = il2cpp_string_new(avatar);
    if (managed_name == NULL || managed_avatar == NULL) return false;
    set_managed_field(
        profile, (void **)((uint8_t *)profile + PROFILE_NAME_OFFSET), managed_name);
    set_managed_field(
        profile, (void **)((uint8_t *)profile + PROFILE_AVATAR_OFFSET), managed_avatar);
    if (skeleton_id != NULL) *skeleton_id = skeleton;
    LOGI(
        "Perfil %s: nome=Shadow avatar=%s skeletonCatalogo=%s.",
        label, avatar, skeleton);
    return true;
}

static bool equip_remote_item(
    void *profile,
    const char *slot,
    const char *item_id
) {
    if (profile == NULL || slot == NULL || item_id == NULL || item_id[0] == '\0' ||
        il2cpp_string_new == NULL || item_by_name == NULL ||
        player_profile_set_item == NULL) return false;

    void *managed_item_id = il2cpp_string_new(item_id);
    void *manager = item_manager_current == NULL ? NULL : item_manager_current(NULL);
    void *item = managed_item_id == NULL || manager == NULL || item_manager_by_name == NULL
        ? NULL
        : item_manager_by_name(manager, managed_item_id, NULL);
    const char *resolver = "item-manager";
    if (item == NULL && managed_item_id != NULL && item_by_name != NULL) {
        item = item_by_name(managed_item_id, NULL);
        resolver = "static-fallback";
    }
    if (item == NULL) {
        LOGE("Perfil LAN: item nao localizado slot=%s id=%s.", slot, item_id);
        return false;
    }
    void *managed_slot = il2cpp_string_new(slot);
    if (managed_slot == NULL) return false;
    player_profile_set_item(profile, managed_slot, item, NULL);
    LOGI("Perfil LAN: slot=%s id=%s item=%p resolver=%s.",
        slot, item_id, item, resolver);
    return true;
}

static bool apply_profile_equipment(
    void *profile,
    struct remote_fighter_profile snapshot,
    const char *label
) {
    if (!snapshot.available || profile == NULL) {
        LOGE("Perfil %s indisponivel durante a criacao da luta.", label);
        return false;
    }
    const char *skeleton = NULL;
    bool appearance_applied = apply_profile_appearance(
        profile, snapshot, label, &skeleton);
    unsigned applied = 0;
    applied += equip_remote_item(profile, "Skeleton", skeleton) ? 1u : 0u;
    applied += equip_remote_item(profile, "Armor", snapshot.armor) ? 1u : 0u;
    applied += equip_remote_item(profile, "Helm", snapshot.helm) ? 1u : 0u;
    applied += equip_remote_item(profile, "Weapon", snapshot.weapon) ? 1u : 0u;
    applied += equip_remote_item(profile, "Ranged", snapshot.ranged) ? 1u : 0u;
    applied += equip_remote_item(profile, "Magic", snapshot.magic) ? 1u : 0u;
    // Slot setters do not invalidate NLNHPPKKGMM (+0x28). The native builder
    // consumes this resource list for the physical skeleton/weapon graph,
    // not just for rendering. Rebuild it before any Fighter/Viewer uses it.
    if (applied == 6 && player_profile_rebuild_model_resources != NULL) {
        player_profile_rebuild_model_resources(profile, NULL);
    }
    LOGI(
        "Perfil %s: avatar=%d itens=%u/6 nivel=%d.",
        label, appearance_applied ? 1 : 0, applied, snapshot.level);
    return appearance_applied && applied == 6;
}

static int32_t clear_managed_reference_list(void *list) {
    if (list == NULL) return 0;
    int32_t size = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    if (size < 0 || size > 4096 || (size > 0 && items == NULL)) return -1;
    for (int32_t index = 0; index < size; index++) {
        void **target = (void **)((uint8_t *)items + 0x20u +
            (size_t)index * sizeof(void *));
        set_managed_field(items, target, NULL);
    }
    *(int32_t *)((uint8_t *)list + 0x18u) = 0;
    (*(int32_t *)((uint8_t *)list + 0x1Cu))++;
    return size;
}

static bool clear_profile_enchantments(void *profile, const char *label) {
    if (profile == NULL) return false;
    int32_t weapon = clear_managed_reference_list(
        *(void **)((uint8_t *)profile + PROFILE_WEAPON_PERKS_OFFSET));
    int32_t armor = clear_managed_reference_list(
        *(void **)((uint8_t *)profile + PROFILE_ARMOR_PERKS_OFFSET));
    int32_t helm = clear_managed_reference_list(
        *(void **)((uint8_t *)profile + PROFILE_HELM_PERKS_OFFSET));
    bool cleared = weapon >= 0 && armor >= 0 && helm >= 0;
    LOGI(
        "Perfil %s: encantamentos removidos weapon=%d armor=%d helm=%d ok=%d.",
        label, weapon, armor, helm, cleared ? 1 : 0);
    return cleared;
}

static void *clone_shadow_profile(
    void *source,
    struct remote_fighter_profile equipment,
    const char *label
) {
    void *clone = clone_player_profile(source);
    if (clone == NULL) return NULL;
    bool equipment_applied = apply_profile_equipment(clone, equipment, label);
    bool no_enchantments = clear_profile_enchantments(clone, label);
    if (!equipment_applied || !no_enchantments) return NULL;
    return clone;
}

// RANDOM_EQUIPMENT cria um perfil temporario e alguns consumidores guardam os
// itens escolhidos antes que o setter virtual possa substitui-los. Durante uma
// luta LAN, entregue diretamente uma copia independente com o loadout remoto.
// Fora dessa janela, preserve integralmente a fabrica original do jogo.
static void *hooked_random_fighter_profile_create(const void *method) {
    bool lan_active = lan_equipment_lock_active();
    if (lan_active) {
        void *source = (void *)atomic_load_explicit(
            &lan_remote_profile, memory_order_acquire);
        void *clone = clone_shadow_profile(
            source, snapshot_player_two_profile(), "perfil-aleatorio-LAN");
        if (clone != NULL) {
            uint32_t index = atomic_fetch_add_explicit(
                &random_profile_override_count, 1u, memory_order_relaxed);
            if (index < 16u) {
                LOGI(
                    "Fabrica RANDOM_EQUIPMENT substituida pelo loadout LAN remoto: source=%p clone=%p.",
                    source, clone);
            }
            return clone;
        }
        LOGE("Fabrica RANDOM_EQUIPMENT: falha ao clonar loadout LAN; usando original.");
    }
    return original_random_fighter_profile_create(method);
}

static void log_profile_equipment(const char *label, void *profile) {
    if (profile == NULL) {
        LOGI("Perfil %s: nulo.", label);
        return;
    }
    LOGI(
        "Perfil %s=%p itens skeleton=%p armor=%p helm=%p weapon=%p ranged=%p magic=%p.",
        label, profile,
        *(void **)((uint8_t *)profile + PROFILE_SKELETON_OFFSET),
        *(void **)((uint8_t *)profile + PROFILE_ARMOR_OFFSET),
        *(void **)((uint8_t *)profile + PROFILE_HELM_OFFSET),
        *(void **)((uint8_t *)profile + PROFILE_WEAPON_OFFSET),
        *(void **)((uint8_t *)profile + PROFILE_RANGED_OFFSET),
        *(void **)((uint8_t *)profile + PROFILE_MAGIC_OFFSET));
}

static int32_t replace_all_list_items(void *list, void *value) {
    if (list == NULL || value == NULL) return 0;
    int32_t size = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    if (size <= 0 || size > 4096 || items == NULL) return 0;
    for (int32_t index = 0; index < size; index++) {
        void **target = (void **)((uint8_t *)items + 0x20u +
            (size_t)index * sizeof(void *));
        set_managed_field(items, target, value);
    }
    return size;
}

// Esta fabrica e executada antes da FightScene e alimenta os modelos visuais
// de PreFight/Viewer. Padronizar apenas a FightScene deixa esses modelos com o
// equipamento RANDOM_EQUIPMENT que ja havia sido materializado. Substitua as
// duas saidas no primeiro ponto comum, mantendo a rotina original fora do LAN.
static void hooked_create_fight_profiles(
    void *fight_config,
    void **player_output,
    void **opponents_output,
    const void *method
) {
    original_create_fight_profiles(
        fight_config, player_output, opponents_output, method);
    if (!atomic_load_explicit(&session_ready, memory_order_acquire) ||
        player_output == NULL || opponents_output == NULL) return;

    void *original_player = *player_output;
    void *opponents = *opponents_output;
    void *original_opponent = first_list_item(opponents);
    if (original_opponent == NULL) original_opponent = original_player;
    struct remote_fighter_profile player_one_equipment = snapshot_player_one_profile();
    struct remote_fighter_profile player_two_equipment = snapshot_player_two_profile();
    // Preserve duas bases independentes. Clonar os dois lados da mesma base
    // faz o jogo compartilhar estruturas internas de animacao e StartFight
    // deixa de retornar. O preset canonico aplicado abaixo continua igualando
    // equipamento autoritativo sem fundir o estado de cada lutador.
    void *player_shadow = clone_shadow_profile(
        original_player, player_one_equipment, "fabrica-visual-P1-esquerda");
    void *opponent_shadow = clone_shadow_profile(
        original_opponent, player_two_equipment, "fabrica-visual-P2-direita");
    if (player_shadow == NULL || opponent_shadow == NULL) {
        LOGE(
            "Fabrica visual LAN: clones indisponiveis player=%p opponent=%p.",
            player_shadow, opponent_shadow);
        return;
    }
    int32_t replaced = replace_all_list_items(opponents, opponent_shadow);
    *player_output = player_shadow;
    LOGI(
        "Fabrica visual LAN padronizada: config=%p player=%p opponent=%p adversarios=%d.",
        fight_config, player_shadow, opponent_shadow, replaced);
}

static void *prepare_pvp_fight_config(
    void *fight_config,
    void *player_profile,
    void *opponents,
    void **effective_player_profile
) {
    if (fight_config_clear_player == NULL || fight_config_set_player == NULL ||
        fight_config_clear_opponent == NULL || fight_config_set_opponent == NULL ||
        fight_config == NULL) return NULL;

    // O Duel materializa o lado direito como Opponent. Embora FightInput
    // consiga resolver esse Fighter, seu controlador continua pertencendo ao
    // caminho de IA e ignora a entrada humana. FightPVP cria dois Fighters
    // controlaveis; a identidade visual e os equipamentos continuam vindo dos
    // perfis LAN preparados abaixo.
    void *config = fight_config;
    void *original_opponent = first_list_item(opponents);
    struct remote_fighter_profile player_one_equipment = snapshot_player_one_profile();
    struct remote_fighter_profile player_two_equipment = snapshot_player_two_profile();
    void *player_shadow = clone_shadow_profile(
        player_profile, player_one_equipment, "P1-esquerda");
    void *opponent_shadow = clone_shadow_profile(
        original_opponent, player_two_equipment, "P2-direita");
    if (config == NULL || player_shadow == NULL || opponent_shadow == NULL) {
        LOGE(
            "FightLAN Duel: clones Shadow indisponiveis config=%p playerClone=%p opponentClone=%p originalPlayer=%p originalOpponent=%p.",
            fight_config, player_shadow, opponent_shadow,
            player_profile, original_opponent);
        return NULL;
    }

    // Duel usa o sentinela RANDOM_EQUIPMENT neste campo. Ele materializa um
    // conjunto aleatorio em caches visuais depois que os perfis Shadow ja
    // foram preparados, fazendo cada processo escolher armas diferentes.
    // Com a regra vazia, o getter nativo deixa de solicitar esse override e
    // os dois lados conservam o equipamento autoritativo dos perfis clonados.
    void **base_equipment_rule = (void **)((uint8_t *)config +
        FIGHT_CONFIG_BASE_EQUIPMENT_RULE_OFFSET);
    void **equipment_rule = (void **)((uint8_t *)config +
        FIGHT_CONFIG_EQUIPMENT_RULE_OFFSET);
    void *original_base_equipment_rule = *base_equipment_rule;
    void *original_equipment_rule = *equipment_rule;
    set_managed_field(config, base_equipment_rule, NULL);
    set_managed_field(config, equipment_rule, NULL);
    LOGI(
        "FightLAN Duel: regras RANDOM_EQUIPMENT removidas config=%p baseOriginal=%p overrideOriginal=%p.",
        config, original_base_equipment_rule, original_equipment_rule);

    LOGI(
        "FightLAN Duel: loadouts autoritativos aplicados aos dois modelos, sem encantamentos, ranged ou magia.");
    atomic_store_explicit(
        &lan_local_profile, (uintptr_t)player_shadow, memory_order_release);
    atomic_store_explicit(
        &lan_remote_profile, (uintptr_t)opponent_shadow, memory_order_release);
    log_profile_equipment("Shadow-esquerda", player_shadow);
    log_profile_equipment("Shadow-direita", opponent_shadow);
    int32_t replaced_opponents = replace_all_list_items(opponents, opponent_shadow);
    if (replaced_opponents <= 0) {
        LOGE("FightLAN Duel: lista de adversarios nao aceitou o perfil remoto.");
        return NULL;
    }

    fight_config_clear_player(config, NULL);
    fight_config_clear_opponent(config, NULL);
    *(int32_t *)((uint8_t *)config + FIGHT_CONFIG_MODE_OFFSET) = FIGHT_MODE_PVP;
    fight_config_set_player(config, player_shadow, NULL);
    fight_config_set_opponent(config, opponent_shadow, NULL);
    if (effective_player_profile != NULL) {
        *effective_player_profile = player_shadow;
    }
    LOGI(
        "FightLAN Duel humano: mode=%d config=%p playerProfile=%p opponentClone=%p originalOpponent=%p adversariosSubstituidos=%d.",
        *(int32_t *)((uint8_t *)config + FIGHT_CONFIG_MODE_OFFSET), config,
        player_shadow, opponent_shadow, original_opponent, replaced_opponents);
    return config;
}

// O Duel consulta esta regra ainda na preparacao da tela, antes de
// FightScene.CreateFight. Bloquear somente dentro de prepare_pvp_fight_config
// era tarde demais: os modelos ja podiam carregar o conjunto aleatorio.
// O getter nativo admite retorno nulo (ele proprio usa um campo opcional de
// fallback), portanto durante a sessao LAN fazemos a luta conservar os itens
// Body/Head/WEAPON_NINJA_SWORD dos perfis Shadow canonicos desde a primeira
// leitura. O ID da espada precisa chegar antes da criacao do controlador de
// animacao; trocar somente o modelo visual mantem a pose de soco-ingles.
static void *hooked_fight_config_equipment_rule_get(
    void *self,
    const void *method
) {
    if (lan_equipment_lock_active()) {
        return NULL;
    }
    return original_fight_config_equipment_rule_get(self, method);
}

static void managed_string_to_ascii(
    void *managed_string,
    char *destination,
    size_t capacity
) {
    if (destination == NULL || capacity == 0) return;
    destination[0] = '\0';
    if (managed_string == NULL) return;

    int32_t length = *(int32_t *)((uint8_t *)managed_string + 0x10u);
    if (length < 0 || length > 4096) return;
    const uint16_t *characters = (const uint16_t *)((uint8_t *)managed_string + 0x14u);
    size_t count = (size_t)length;
    if (count >= capacity) count = capacity - 1;
    for (size_t index = 0; index < count; index++) {
        uint16_t character = characters[index];
        destination[index] = character >= 0x20u && character <= 0x7Eu
            ? (char)character : '?';
    }
    destination[count] = '\0';
}

static bool managed_string_equals_ascii(void *managed_string, const char *ascii) {
    if (managed_string == NULL || ascii == NULL) return false;
    int32_t length = *(int32_t *)((uint8_t *)managed_string + 0x10u);
    size_t ascii_length = strlen(ascii);
    if (length < 0 || (size_t)length != ascii_length) return false;
    const uint16_t *characters = (const uint16_t *)((uint8_t *)managed_string + 0x14u);
    for (size_t index = 0; index < ascii_length; index++) {
        if (characters[index] != (uint8_t)ascii[index]) return false;
    }
    return true;
}

// ListSF keeps every parsed FightConfig in HONJLEOFCHE+0xB0.  The original
// Duel used by the prototype is uniquely identified by these three stable
// strings.  Resolve it from the base list and copy the managed instance so the
// top-level LAN fields are independent. Nested objects are STILL SHARED;
// this is NOT sufficient isolation for launching a campaign fight. The
// ListSF lookup method expects an external resource key, not the empty optional
// name at +0x30 observed in this build, so it cannot clone this parsed object.
static void *clone_canonical_lan_fight_config(void) {
    if (fight_config_manager_current == NULL || il2cpp_object_new == NULL ||
        il2cpp_object_get_size == NULL) return NULL;
    void *manager = fight_config_manager_current(NULL);
    if (manager == NULL) return NULL;
    void *expected_class = resolve_managed_class("GKNKCLFAOGJ");
    if (expected_class == NULL) return NULL;
    void *list = *(void **)((uint8_t *)manager + 0xB0u);
    if (list == NULL) return NULL;
    void *items = *(void **)((uint8_t *)list + 0x10u);
    int32_t count = *(int32_t *)((uint8_t *)list + 0x18u);
    if (items == NULL || count <= 0 || count > 10000) return NULL;
    for (int32_t index = 0; index < count; index++) {
        void *config = *(void **)((uint8_t *)items + 0x20u +
            (size_t)index * sizeof(void *));
        if (config == NULL || *(void **)config != expected_class ||
            !managed_string_equals_ascii(*(void **)((uint8_t *)config + 0x38u), "mountain") ||
            !managed_string_equals_ascii(*(void **)((uint8_t *)config + 0x118u), "samurai_spirit") ||
            !managed_string_equals_ascii(*(void **)((uint8_t *)config + 0x150u), "RANDOM_EQUIPMENT")) {
            continue;
        }
        uint32_t object_size = il2cpp_object_get_size(config);
        void *clone = object_size >= 0x10u && object_size <= 0x10000u
            ? il2cpp_object_new(*(void **)config) : NULL;
        if (clone != NULL) {
            memcpy((uint8_t *)clone + 0x10u, (uint8_t *)config + 0x10u,
                (size_t)object_size - 0x10u);
        }
        char printable_map[96] = {0};
        managed_string_to_ascii(
            *(void **)((uint8_t *)config + 0x38u), printable_map,
            sizeof(printable_map));
        LOGI("FightConfig LAN localizado: indice=%d mapa=%s tamanho=%u original=%p clone=%p.",
            index, printable_map, object_size, config, clone);
        return clone;
    }
    LOGE("FightConfig LAN canonico nao encontrado entre %d configuracoes.", count);
    return NULL;
}

#include "sf2_lan_arena.h"
#include "sf2_lan_arena_result.h"

static void hooked_combat_match_finish(
    void *fight,
    bool run_quests,
    const void *method
) {
    bool lan = fight && atomic_load_explicit(
        &lan_fight_active, memory_order_acquire) &&
        (uintptr_t)fight == atomic_load_explicit(
            &lan_active_fight, memory_order_acquire);
    bool independent = lan && atomic_load_explicit(
        &independent_arena, memory_order_acquire);
    if (lan) {
        LOGI("LAN match finish: role=%d runQuests=%d independent=%d.",
            atomic_load_explicit(&lan_player_role, memory_order_acquire),
            run_quests ? 1 : 0, independent ? 1 : 0);
    }
    void *previous = arena_settling_fight;
    if (independent) arena_settling_fight = fight;
    original_combat_match_finish(
        fight, independent ? false : run_quests, method);
    arena_settling_fight = previous;
}

static void hooked_combat_result_ready(
    void *fight,
    void *result,
    const void *method
) {
    if ((uintptr_t)fight == atomic_load_explicit(
        &lan_active_fight, memory_order_acquire)) {
        LOGI("LAN result ready: role=%d result=%p.",
            atomic_load_explicit(&lan_player_role, memory_order_acquire), result);
    }
    original_combat_result_ready(fight, result, method);
}

static void hooked_xml_attribute_set_value(
    void *attribute,
    void *attribute_value,
    const void *method
) {
    if (attribute != NULL &&
        atomic_load_explicit(&independent_arena, memory_order_acquire) &&
        atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        // XmlAttribute.name (XmlName) is +0x18; XmlName.name (string) is +0x28.
        void *xml_name = *(void **)((uint8_t *)attribute + 0x18u);
        void *attribute_name = xml_name != NULL
            ? *(void **)((uint8_t *)xml_name + 0x28u)
            : NULL;
        char name[64];
        managed_string_to_ascii(attribute_name, name, sizeof(name));
        if (strcmp(name, "CurrentValue") == 0) {
            char value[64];
            managed_string_to_ascii(attribute_value, value, sizeof(value));
            LOGI("Contador de campanha isolado da arena LAN: CurrentValue=%s.", value);
            return;
        }
    }
    original_xml_attribute_set_value(attribute, attribute_value, method);
}

static void disarm_lan_after_return_to_dojo(void) {
    arena_release();
    atomic_store_explicit(&session_ready, false, memory_order_release);
    atomic_store_explicit(&lan_fight_active, false, memory_order_release);
    pthread_mutex_lock(&local_profile_mutex);
    memset(&local_profile, 0, sizeof(local_profile));
    pthread_mutex_unlock(&local_profile_mutex);
    pthread_mutex_lock(&remote_profile_mutex);
    memset(&remote_profile, 0, sizeof(remote_profile));
    pthread_mutex_unlock(&remote_profile_mutex);
    atomic_store_explicit(&lan_local_profile, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_profile, 0, memory_order_release);
    atomic_store_explicit(&lan_local_fighter, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_fighter, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_ai_planner, 0, memory_order_release);
    atomic_store_explicit(&lan_active_pre_fight, 0, memory_order_release);
    atomic_store_explicit(&lan_active_scene, 0, memory_order_release);
    atomic_store_explicit(&lan_active_fight, 0, memory_order_release);
    for (size_t side = 0; side < 2; side++) {
        atomic_store_explicit(&lan_viewer_profiles[side], 0, memory_order_release);
        atomic_store_explicit(
            &lan_viewer_health_bits[side], UINT32_MAX, memory_order_release);
    }
    atomic_store_explicit(
        &lan_viewer_health_epoch, UINT32_MAX, memory_order_release);
    atomic_store_explicit(&fight_start_at_ms, 0, memory_order_release);
    atomic_store_explicit(&fight_start_method_invoked, false, memory_order_release);
    LOGI("Arena LAN desarmada ao retornar ao dojo; Duelo original preservado.");
}

static void pump_lan_arena_request(void) {
    if (atomic_load_explicit(&lan_fight_active, memory_order_acquire) &&
        !atomic_load_explicit(&lan_arena_start_requested, memory_order_acquire)) {
        disarm_lan_after_return_to_dojo();
    }
    if (!atomic_exchange_explicit(
        &lan_arena_start_requested, false, memory_order_acq_rel)) return;

    // Only this Unity-thread callback may touch managed scene/config objects.
    atomic_store_explicit(&session_ready, false, memory_order_release);
    void *config = clone_canonical_lan_fight_config();
    if (config == NULL) {
        LOGE("Arena LAN abortada: definicao GKNKCLFAOGJ indisponivel.");
        atomic_store(&arena_phase, -1);
        return;
    }
    arena_release();
    arena_config_handle = arena_root(config);
    void *manager = scene_manager_current ? scene_manager_current(NULL) : NULL;
    if (!arena_config_handle || !arena_detach_lists(config) ||
        !arena_prepare_controls() || !manager || !scene_manager_open) {
        LOGE("Arena LAN: falha ao preparar contexto temporario.");
        arena_release();
        atomic_store(&arena_phase, -1);
        return;
    }
    // Keep the template's profile-selection mode until the loader has produced
    // its two independent profile bases. PVP here makes CBGFNOBBKEM index the
    // still-empty player list (p181). prepare_pvp_fight_config changes ONLY
    // this detached config to PVP before FightScene creates the combat object.
    // This does not call the campaign launcher, energy or cooldown setters.
    atomic_store(&independent_arena, true);
    atomic_store(&arena_phase, 2);
    atomic_store(&session_ready, true);
    bool accepted = scene_manager_open(manager, 6, config, NULL, true, NULL);
    LOGI("LAN independent arena: accepted=%d config=%p listsDetached=1.", accepted, config);
    if (!accepted) {
        atomic_store(&session_ready, false);
        arena_release();
        atomic_store(&arena_phase, -1);
    }
}

static void hooked_dojo_scene_fixed_update(void *self, const void *method) {
    original_dojo_scene_fixed_update(self, method);
    pump_lan_arena_request();
}

static void hooked_map_scene_activate(void *self, void *payload, const void *method) {
    // EndFightScreen returns to the map, not necessarily the dojo. Disarm
    // before map UI builds previews so no LAN factory overrides leak to Duel.
    if (atomic_load(&independent_arena) && atomic_load(&lan_fight_active))
        disarm_lan_after_return_to_dojo();
    original_map_scene_activate(self, payload, method);
}

static void hooked_map_scene_update(void *self, const void *method) {
    original_map_scene_update(self, method);
    pump_lan_arena_request();
}

static void *lan_profile_item_for_slot(void *profile, void *slot) {
    if (!lan_equipment_lock_active() || profile == NULL) return NULL;
    size_t offset = 0;
    if (managed_string_equals_ascii(slot, "Skeleton")) {
        offset = PROFILE_SKELETON_OFFSET;
    } else if (managed_string_equals_ascii(slot, "Weapon")) {
        offset = PROFILE_WEAPON_OFFSET;
    } else if (managed_string_equals_ascii(slot, "Armor")) {
        offset = PROFILE_ARMOR_OFFSET;
    } else if (managed_string_equals_ascii(slot, "Helm")) {
        offset = PROFILE_HELM_OFFSET;
    } else if (managed_string_equals_ascii(slot, "Ranged")) {
        offset = PROFILE_RANGED_OFFSET;
    } else if (managed_string_equals_ascii(slot, "Magic")) {
        offset = PROFILE_MAGIC_OFFSET;
    }
    return offset == 0 ? NULL : *(void **)((uint8_t *)profile + offset);
}

static bool should_trace_profile_item_get(void) {
    if (!atomic_load_explicit(&session_ready, memory_order_acquire) ||
        !atomic_load_explicit(&profile_item_trace_enabled, memory_order_acquire)) {
        return false;
    }
    uint32_t index = atomic_fetch_add_explicit(
        &profile_item_trace_count, 1u, memory_order_relaxed);
    if (index >= 96u) {
        atomic_store_explicit(
            &profile_item_trace_enabled, false, memory_order_release);
        return false;
    }
    return true;
}

// Diagnostico temporario: o perfil ja contem os seis ponteiros canonicos, mas
// a cena ainda desenha armas diferentes. Estes dois acessores revelam quais
// slots o construtor visual consulta e qual objeto ele realmente recebe.
static void *hooked_player_profile_item_by_slot(
    void *profile,
    void *slot,
    const void *method
) {
    void *original_item = original_player_profile_item_by_slot(
        profile, slot, method);
    void *lan_item = lan_profile_item_for_slot(profile, slot);
    void *item = lan_item == NULL ? original_item : lan_item;
    if (should_trace_profile_item_get()) {
        char slot_name[96];
        managed_string_to_ascii(slot, slot_name, sizeof(slot_name));
        LOGI("Perfil getter privado: profile=%p slot=%s original=%p retorno=%p override=%d.",
            profile, slot_name, original_item, item,
            lan_item != NULL ? 1 : 0);
    }
    return item;
}

static void *hooked_player_profile_item_get(
    void *profile,
    void *slot,
    void *fallback,
    const void *method
) {
    void *original_item = original_player_profile_item_get(
        profile, slot, fallback, method);
    void *lan_item = lan_profile_item_for_slot(profile, slot);
    void *item = lan_item == NULL ? original_item : lan_item;
    if (should_trace_profile_item_get()) {
        char slot_name[96];
        char fallback_name[96];
        managed_string_to_ascii(slot, slot_name, sizeof(slot_name));
        managed_string_to_ascii(fallback, fallback_name, sizeof(fallback_name));
        LOGI("Perfil getter virtual: profile=%p slot=%s fallback=%s original=%p retorno=%p override=%d.",
            profile, slot_name, fallback_name, original_item, item,
            lan_item != NULL ? 1 : 0);
    }
    return item;
}

static void hooked_player_profile_set_item(
    void *profile,
    void *slot,
    void *item,
    const void *method
) {
    // Cada clone LAN ja recebe o loadout autoritativo antes da construcao do
    // modelo. Nao substitua o item solicitado por um ponteiro global do outro
    // jogador: isso fazia ambos voltarem para Espada Ninja/Body/Head.
    player_profile_set_item(profile, slot, item, method);
}

static void hooked_fighter_apply_equipment_item(
    void *fighter,
    void *item,
    bool equip,
    bool refresh,
    bool update_effects,
    const void *method
) {
    void *slot = item == NULL ? NULL : *(void **)((uint8_t *)item + 0x30u);
    void *profile = fighter == NULL ? NULL
        : *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET);
    void *lan_item = lan_profile_item_for_slot(profile, slot);
    void *effective_item = lan_item == NULL ? item : lan_item;
    if (lan_item != NULL && lan_item != item) {
        uint32_t index = atomic_fetch_add_explicit(
            &fighter_item_override_count, 1u, memory_order_relaxed);
        if (index < 48u) {
            char slot_name[96];
            managed_string_to_ascii(slot, slot_name, sizeof(slot_name));
            LOGI("Fighter item LAN: fighter=%p profile=%p slot=%s solicitado=%p loadout=%p.",
                fighter, profile, slot_name, item, lan_item);
        }
    }
    original_fighter_apply_equipment_item(
        fighter, effective_item, equip, refresh, update_effects, method);
}

// O duelo materializa cada item sorteado diretamente no modelo do Fighter
// antes de gravá-lo no PlayerProfile. Os hooks do perfil garantem que ambas as
// instâncias concordem sobre o save, mas chegam tarde demais para impedir essa
// aparência divergente. Na luta LAN, o perfil já contém o conjunto canônico
// completo; portanto ignore somente essa etapa de materialização aleatória.
static void hooked_fighter_apply_config_item(
    void *fighter,
    void *config_item,
    void *profile,
    const void *method
) {
    bool lan_active = lan_equipment_lock_active();
    if (lan_active) {
        uint32_t index = atomic_fetch_add_explicit(
            &fighter_config_item_block_count, 1u, memory_order_relaxed);
        if (index < 48u) {
            void *item_id = config_item == NULL ? NULL :
                *(void **)((uint8_t *)config_item + 0x18u);
            char item_name[96];
            managed_string_to_ascii(item_id, item_name, sizeof(item_name));
            LOGI(
                "Fighter config item LAN bloqueado: fighter=%p profile=%p item=%s config=%p.",
                fighter, profile, item_name, config_item);
        }
        return;
    }
    original_fighter_apply_config_item(fighter, config_item, profile, method);
}

// O Fighter copia arma, esqueleto e dados de animacao para caches internos no
// construtor. Alterar somente o PlayerProfile usado por FightScene e suficiente
// para o HUD, mas nao para o modelo visual. Reaplique o preset canonico no
// ultimo ponto anterior a essa copia, limitado a janela de criacao da luta LAN.
static void audit_string_list(const char *label, void *list) {
    if (list == NULL) return;
    int32_t count = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    LOGI("Model audit list: %s count=%d.", label, count);
    if (items == NULL || count < 0 || count > 128) return;
    for (int32_t i = 0; i < count; ++i) {
        char value[192];
        managed_string_to_ascii(*(void **)((uint8_t *)items + 0x20u + i * sizeof(void *)), value, sizeof(value));
        LOGI("Model audit: %s[%d]=%s.", label, i, value);
    }
}

static void hooked_fighter_build_model(void *fighter, void *resources, const void *method) {
    LOGI("Model audit build: fighter=%p profile=%p resources=%p.", fighter,
        *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET), resources);
    audit_string_list("physical-resources", resources);
    original_fighter_build_model(fighter, resources, method);
}

static void hooked_fighter_ctor(
    void *fighter,
    void *profile,
    const void *method
) {
    if (lan_equipment_lock_active()) {
        int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
        uintptr_t profile_address = (uintptr_t)profile;
        uintptr_t player_one_profile = atomic_load_explicit(
            &lan_local_profile, memory_order_acquire);
        uintptr_t player_two_profile = atomic_load_explicit(
            &lan_remote_profile, memory_order_acquire);
        const char *side = "auxiliar";
        bool refreshed = true;

        // PreFight reconstrói o perfil da esquerda a partir do save depois de
        // CreateVS, enquanto a fábrica RANDOM_EQUIPMENT já protege o lado
        // direito. Reaplique o snapshot somente aos dois perfis transitórios
        // registrados pela arena, no último ponto antes de Fighter copiar a
        // lista física de recursos. Nunca altere o PlayerProfile persistente.
        if (profile_address == player_one_profile) {
            side = "P1-esquerda";
            refreshed = apply_profile_equipment(
                profile, snapshot_player_one_profile(), "FighterCtor-P1-esquerda");
        } else if (profile_address == player_two_profile) {
            side = "P2-direita";
            refreshed = apply_profile_equipment(
                profile, snapshot_player_two_profile(), "FighterCtor-P2-direita");
        }
        LOGI(
            "Fighter.ctor LAN: fighter=%p profile=%p lado=%s loadoutReaplicado=%d role=%d.",
            fighter, profile, side, refreshed ? 1 : 0, role);
    }
    original_fighter_ctor(fighter, profile, method);
    audit_string_list("ctor-profile+28", *(void **)((uint8_t *)profile + 0x28u));
}

// O ViewerFight cria e pode reter o modelo do jogador antes de
// FightScene.CreateFight. Se o perfil for alterado somente dentro da
// FightScene, o lutador da esquerda continua com a arma/pose do duelo
// anterior enquanto o da direita usa o preset LAN. Padronize ambos aqui,
// antes de qualquer modelo visual ser construído, sempre com o humano comum
// anunciado pela sessão.
static void hooked_pre_fight_viewer_init(
    void *self,
    void *viewer_config,
    void *player_profile,
    void *opponent_profile,
    bool show_fight,
    const void *method
) {
    bool session_active = atomic_load_explicit(
        &session_ready, memory_order_acquire);
    void *effective_player = player_profile;
    void *effective_opponent = opponent_profile;
    if (session_active) {
        atomic_store_explicit(&profile_item_trace_count, 0u, memory_order_release);
        atomic_store_explicit(
            &profile_item_trace_enabled, true, memory_order_release);
        int32_t role = atomic_load_explicit(
            &lan_player_role, memory_order_acquire);
        // ViewerInit e executado antes do Fighter e pode materializar efeitos
        // do save original mesmo quando CreateVS troca o equipamento depois.
        // Use perfis transitorios independentes, ja normalizados e sem perks.
        // Nunca limpe as listas do perfil persistente recebido do save.
        struct remote_fighter_profile player_one_equipment = snapshot_player_one_profile();
        struct remote_fighter_profile player_two_equipment = snapshot_player_two_profile();
        void *player_shadow = clone_shadow_profile(
            player_profile, player_one_equipment, "ViewerInit-P1-esquerda");
        void *opponent_shadow = clone_shadow_profile(
            opponent_profile, player_two_equipment, "ViewerInit-P2-direita");
        if (player_shadow != NULL) effective_player = player_shadow;
        if (opponent_shadow != NULL) effective_opponent = opponent_shadow;
        LOGI(
            "PreFight.ViewerInit LAN: config=%p playerOriginal=%p playerShadow=%p opponentOriginal=%p opponentShadow=%p role=%d.",
            viewer_config, player_profile, player_shadow, opponent_profile,
            opponent_shadow, role);
    }
    original_pre_fight_viewer_init(
        self, viewer_config, effective_player, effective_opponent, show_fight, method);
    if (session_active) {
        atomic_store_explicit(
            &lan_viewer_profiles[0], (uintptr_t)effective_player,
            memory_order_release);
        atomic_store_explicit(
            &lan_viewer_profiles[1], (uintptr_t)effective_opponent,
            memory_order_release);
        for (size_t side = 0; side < 2; side++) {
            atomic_store_explicit(
                &lan_viewer_health_bits[side], UINT32_MAX,
                memory_order_release);
        }
        atomic_store_explicit(
            &lan_viewer_health_log_count, 0, memory_order_release);
        atomic_store_explicit(
            &lan_viewer_health_epoch, UINT32_MAX, memory_order_release);
    }
}

// CreateVS e o primeiro ponto conhecido que recebe os perfis do jogador e
// dos adversarios antes de FightScene/Fighter copiarem arma e controlador de
// animacao. Corrigir aqui evita que a cena reutilize o sai ou o esqueleto do
// save original mesmo quando o PlayerProfile posterior ja informa Fists.
static void hooked_pre_fight_create_vs(
    void *self,
    void *player_profile,
    void *opponents,
    int32_t round,
    bool first_flag,
    bool second_flag,
    bool third_flag,
    bool fourth_flag,
    const void *method
) {
    void *effective_player = player_profile;
    if (atomic_load_explicit(&session_ready, memory_order_acquire)) {
        int32_t role = atomic_load_explicit(
            &lan_player_role, memory_order_acquire);
        void *original_opponent = first_list_item(opponents);
        struct remote_fighter_profile player_one_equipment = snapshot_player_one_profile();
        struct remote_fighter_profile player_two_equipment = snapshot_player_two_profile();
        void *player_shadow = clone_shadow_profile(
            player_profile, player_one_equipment, "CreateVS-P1-esquerda");
        void *opponent_shadow = clone_shadow_profile(
            original_opponent, player_two_equipment, "CreateVS-P2-direita");
        int32_t opponents_replaced = 0;
        if (player_shadow != NULL && opponent_shadow != NULL) {
            effective_player = player_shadow;
            opponents_replaced = replace_all_list_items(opponents, opponent_shadow);
        }
        LOGI(
            "PreFight.CreateVS LAN: round=%d playerOriginal=%p playerShadow=%p opponentShadow=%p adversariosSubstituidos=%d role=%d.",
            round, player_profile, player_shadow, opponent_shadow,
            opponents_replaced, role);
    }
    original_pre_fight_create_vs(
        self, effective_player, opponents, round, first_flag, second_flag,
        third_flag, fourth_flag, method);
}

static void hooked_register_input_binding(
    int32_t fighter_side,
    int32_t device_type,
    int32_t device_index,
    const void *method
) {
    original_register_input_binding(fighter_side, device_type, device_index, method);
    LOGI(
        "Input binding: fighter_side=%d device_type=%d device_index=%d.",
        fighter_side, device_type, device_index);
}

static void *hooked_resolve_input_fighter(void *input, const void *method) {
    void *fighter = original_resolve_input_fighter(input, method);
    if (atomic_load_explicit(&fight_create_count, memory_order_acquire) == 0) return fighter;

    uint32_t log_number = atomic_fetch_add_explicit(
        &input_route_log_count, 1, memory_order_relaxed) + 1;
    if (log_number <= 40) {
        int32_t control = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x10u);
        int32_t index = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x14u);
        int32_t active_control = fighter == NULL ? -2
            : *(int32_t *)((uint8_t *)fighter + FIGHTER_ACTIVE_CONTROL_OFFSET);
        int32_t input_enabled = fighter == NULL ? -1
            : *(uint8_t *)((uint8_t *)fighter + FIGHTER_INPUT_ENABLED_OFFSET);
        void *input_controller = fighter == NULL ? NULL
            : *(void **)((uint8_t *)fighter + FIGHTER_INPUT_CONTROLLER_OFFSET);
        void *fight = (void *)atomic_load_explicit(
            &lan_active_fight, memory_order_acquire);
        int32_t stage = fight == NULL ? -1
            : *(int32_t *)((uint8_t *)fight + FIGHT_STAGE_OFFSET);
        LOGI(
            "Input route #%u: control=%d index=%d fighter=%p stage=%d enabled=%d controller=%p active=%d.",
            log_number, control, index, fighter, stage, input_enabled,
            input_controller, active_control);
    } else if (log_number == 41) {
        LOGI("Input route: limite diagnostico de 40 eventos atingido.");
    }
    return fighter;
}

static bool is_lan_remote_fighter(void *fighter) {
    if (fighter == NULL || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) return false;

    uintptr_t known_fighter = atomic_load_explicit(
        &lan_remote_fighter, memory_order_acquire);
    if (known_fighter != 0 && known_fighter == (uintptr_t)fighter) return true;

    uintptr_t remote_profile = atomic_load_explicit(
        &lan_remote_profile, memory_order_acquire);
    if (remote_profile == 0) return false;
    void *fighter_profile = *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET);
    return (uintptr_t)fighter_profile == remote_profile;
}

static bool is_lan_fighter(void *fighter) {
    if (fighter == NULL || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) return false;

    uintptr_t candidate = (uintptr_t)fighter;
    return candidate == atomic_load_explicit(
            &lan_local_fighter, memory_order_acquire) ||
        candidate == atomic_load_explicit(
            &lan_remote_fighter, memory_order_acquire);
}

// ILPMDKNIEFN reads profile.NLOEHLKMDGO (ObscuredBool at +0x6C).
// Both FightInput press/release and the Fighter's per-frame controller update
// use this predicate. Enqueuing input alone cannot move a Duel opponent whose
// predicate stays false: GFPBHHBHBMA.NAKIMBDKMKM never consumes that input.
// Keep native profile/side identity intact and enable only the two live LAN
// fighters. AI action selection remains blocked separately.
static bool hooked_fighter_accepts_human_input(void *fighter, const void *method) {
    if (atomic_load_explicit(&lan_fight_active, memory_order_acquire) &&
        is_lan_fighter(fighter)) return true;
    return original_fighter_accepts_human_input(fighter, method);
}

static void *hooked_ai_planner_select_action(
    void *planner,
    void *opponent,
    int32_t action_index,
    const void *method
) {
    uintptr_t remote_planner = atomic_load_explicit(
        &lan_remote_ai_planner, memory_order_acquire);
    if (remote_planner != 0 && (uintptr_t)planner == remote_planner &&
        atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        uint32_t number = atomic_fetch_add_explicit(
            &suppressed_remote_ai_input_count, 1, memory_order_relaxed) + 1;
        if (number <= 20) {
            LOGI(
                "Selecao autonoma remota bloqueada #%u: planner=%p opponent=%p actionIndex=%d.",
                number, planner, opponent, action_index);
        }
        return NULL;
    }
    return original_ai_planner_select_action(
        planner, opponent, action_index, method);
}

// HPDIKFPFIEI.HPLCHBDPFMC encaminha cada evento de animacao ao NDABNAKKEFE,
// o planejador da IA. No adversario LAN esses eventos precisam ser ignorados:
// os comandos validos chegam por FightInput com o indice reservado ao jogador 2.
static void hooked_fighter_ai_animation_event(
    void *fighter,
    void *animation,
    const void *method
) {
#if SF2_LAN_DIAGNOSTIC_ALLOW_REMOTE_AI
    // Exclusivo de builds de diagnostico: deixa o oponente agir para que dano
    // real revele quais campos IL2CPP representam vida/energia. A build LAN
    // normal compila este bloco como zero e continua suprimindo a IA remota.
    original_fighter_ai_animation_event(fighter, animation, method);
    return;
#endif
    // StartFight pode ser chamado uma unica vez durante a apresentacao e ser
    // adiado enquanto os dois peers aguardam o mesmo START. Nessa situacao a
    // FightScene ainda nao recebe FixedUpdate, portanto nao existe uma segunda
    // oportunidade natural para liberar a luta. Os eventos de animacao rodam
    // na thread principal durante a intro e servem como ponto seguro para
    // repetir o StartFight depois do instante negociado.
    if (atomic_load_explicit(&lan_fight_active, memory_order_acquire) &&
        !atomic_load_explicit(&fight_start_method_invoked, memory_order_acquire)) {
        void *scene = (void *)atomic_load_explicit(
            &lan_active_scene, memory_order_acquire);
        if (scene != NULL && !should_hold_lan_fight()) {
            hooked_fight_scene_start_fight(scene, NULL);
        }
    }
    if (!is_lan_fighter(fighter)) {
        original_fighter_ai_animation_event(fighter, animation, method);
        return;
    }

    bool is_remote = is_lan_remote_fighter(fighter);

    // O Duel exige a inicializacao do planejador remoto para concluir a
    // apresentacao dos lutadores. Inicialize-o uma unica vez, mas mantenha a
    // selecao de acoes bloqueada no hook acima; os unicos comandos aceitos
    // depois disso sao os FightInput recebidos do segundo jogador.
    if (is_remote && ai_planner_initialize != NULL && !atomic_load_explicit(
        &remote_ai_initialization_forwarded, memory_order_acquire)) {
        void *planner = *(void **)((uint8_t *)fighter +
            FIGHTER_AI_PLANNER_OFFSET);
        void *opponent = *(void **)((uint8_t *)fighter +
            FIGHTER_OPPONENT_OFFSET);
        if (planner != NULL && opponent != NULL) {
            atomic_store_explicit(
                &lan_remote_ai_planner, (uintptr_t)planner, memory_order_release);
            atomic_store_explicit(
                &remote_ai_initialization_forwarded, true, memory_order_release);
            forwarding_remote_ai_initialization = true;
            ai_planner_initialize(planner, opponent, NULL);
            forwarding_remote_ai_initialization = false;
            if (ai_planner_cancel != NULL) {
                ai_planner_cancel(planner, NULL);
            }
            LOGI(
                "Planejador remoto inicializado e cancelado somente para liberar a intro: planner=%p opponent=%p; selecao autonoma bloqueada.",
                planner, opponent);
        } else {
            LOGI(
                "Planejador remoto ainda indisponivel na intro: planner=%p opponent=%p.",
                planner, opponent);
        }
    }

    uint32_t number = atomic_fetch_add_explicit(
        &suppressed_remote_ai_log_count, 1, memory_order_relaxed) + 1;
    if (number <= 20) {
        LOGI(
            "IA LAN suprimida #%u: lado=%s fighter=%p profile=%p animation=%p.",
            number, is_remote ? "remoto" : "local", fighter,
            *(void **)((uint8_t *)fighter + FIGHTER_PROFILE_OFFSET), animation);
    } else if (number == 21) {
        LOGI("IA LAN: limite diagnostico de 20 eventos atingido.");
    }
}

static void hooked_fight_scene_start_fight(void *self, const void *method) {
    bool lan_active = atomic_load_explicit(
        &lan_fight_active, memory_order_acquire);
    if (!lan_active) {
        original_fight_scene_start_fight(self, method);
        return;
    }
    if (should_hold_lan_fight()) {
        LOGI("FightScene.StartFight adiado ate o START sincronizado.");
        return;
    }
    bool already_started = atomic_exchange_explicit(
        &fight_start_method_invoked, true, memory_order_acq_rel);
    if (already_started) return;
    original_fight_scene_start_fight(self, method);
    LOGI("FightScene.StartFight executado sem liberar planejadores de IA.");
}

static void log_fight_input_source(void *fight, void *input, bool pressed) {
    if (atomic_load_explicit(&fight_create_count, memory_order_acquire) == 0) return;

    uint32_t number = atomic_fetch_add_explicit(
        &fight_input_source_log_count, 1, memory_order_relaxed) + 1;
    if (number <= 120) {
        int32_t control = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x10u);
        int32_t index = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x14u);
        LOGI(
            "Fight input source #%u: remote=%d pressed=%d control=%d index=%d input=%p fight=%p.",
            number, dispatching_remote_control ? 1 : 0, pressed ? 1 : 0,
            control, index, input, fight);
    } else if (number == 121) {
        LOGI("Fight input source: limite diagnostico de 120 eventos atingido.");
    }
}

static uint32_t control_to_button(int32_t control) {
    switch (control) {
        case 9: return BUTTON_PUNCH;
        case 10: return BUTTON_KICK;
        case 11: return BUTTON_RANGED;
        case 12: return BUTTON_MAGIC;
        case 14: return BUTTON_BOSS;
        default: return 0;
    }
}

static void capture_local_touch(void *input, bool active) {
    if (dispatching_remote_control || input == NULL) return;
    int32_t control = *(int32_t *)((uint8_t *)input + 0x10u);
    int32_t index = *(int32_t *)((uint8_t *)input + 0x14u);
    if (index != PLAYER_ONE_INDEX) return;

    if (control >= 1 && control <= 8) {
        atomic_store_explicit(
            &local_touch_direction, active ? control : 0, memory_order_release);
        return;
    }
    uint32_t mask = control_to_button(control);
    if (mask == 0) return;
    if (active) {
        atomic_fetch_or_explicit(&local_touch_buttons, mask, memory_order_relaxed);
        // Preserva toques mais curtos do que o intervalo de envio UDP.
        atomic_fetch_or_explicit(&local_touch_button_pulses, mask, memory_order_relaxed);
    } else {
        atomic_fetch_and_explicit(&local_touch_buttons, ~mask, memory_order_relaxed);
    }
}

static bool dispatch_local_control_as_player_two(
    void *fight,
    void *source_input,
    bool pressed
);

static int32_t controller_action_active(void *controller, int32_t control) {
    if (controller == NULL) return -2;
    void *list = *(void **)((uint8_t *)controller + 0x18u);
    if (list == NULL) return -3;
    void *items = *(void **)((uint8_t *)list + 0x10u);
    int32_t size = *(int32_t *)((uint8_t *)list + 0x18u);
    if (items == NULL || size < 0 || size > 512) return -4;
    for (int32_t i = 0; i < size; i++) {
        void *entry = *(void **)((uint8_t *)items + 0x20u + (size_t)i * sizeof(void *));
        if (entry == NULL) continue;
        if (*(int32_t *)((uint8_t *)entry + 0x10u) == control) {
            return *(uint8_t *)((uint8_t *)entry + 0x18u) ? 1 : 0;
        }
    }
    return -5;
}

static void hooked_fighter_input_controller_activate(
    void *controller,
    int32_t control,
    const void *method
) {
    uint32_t number = atomic_fetch_add_explicit(
        &input_controller_activate_log_count, 1, memory_order_relaxed) + 1;
    uintptr_t local_fighter = atomic_load_explicit(
        &lan_local_fighter, memory_order_acquire);
    uintptr_t remote_fighter = atomic_load_explicit(
        &lan_remote_fighter, memory_order_acquire);
    void *local_controller = local_fighter == 0 ? NULL
        : *(void **)((uint8_t *)local_fighter + FIGHTER_INPUT_CONTROLLER_OFFSET);
    void *remote_controller = remote_fighter == 0 ? NULL
        : *(void **)((uint8_t *)remote_fighter + FIGHTER_INPUT_CONTROLLER_OFFSET);
    bool is_local = controller != NULL && controller == local_controller;
    bool is_remote = controller != NULL && controller == remote_controller;
    uint32_t remote_number = is_remote ? atomic_fetch_add_explicit(
        &remote_controller_activate_log_count, 1, memory_order_relaxed) + 1 : 0;
    int32_t before = controller_action_active(controller, control);
    void *queue_before = controller == NULL ? NULL
        : *(void **)((uint8_t *)controller + 0x28u);

    if (number <= 12 || (remote_number > 0 && remote_number <= 40)) {
        LOGI(
            "Controller activate enter #%u: control=%d controller=%p local=%d remote=%d active=%d queue=%p.",
            number, control, controller, is_local ? 1 : 0, is_remote ? 1 : 0,
            before, queue_before);
    }

    original_fighter_input_controller_activate(controller, control, method);

    if (number <= 12 || (remote_number > 0 && remote_number <= 40)) {
        int32_t after = controller_action_active(controller, control);
        void *queue_after = controller == NULL ? NULL
            : *(void **)((uint8_t *)controller + 0x28u);
        LOGI(
            "Controller activate #%u: control=%d controller=%p local=%d remote=%d active=%d->%d queue=%p->%p.",
            number, control, controller, is_local ? 1 : 0, is_remote ? 1 : 0,
            before, after, queue_before, queue_after);
    } else if (remote_number == 41) {
        LOGI("Controller remoto: limite diagnostico de 40 eventos atingido.");
    } else if (number == 13) {
        LOGI("Controller activate: limite geral de 12 eventos atingido; diagnostico remoto continua ativo.");
    }
}

static void hooked_fighter_action_event(
    void *fighter,
    void *action,
    const void *method
) {
    uintptr_t local = atomic_load_explicit(&lan_local_fighter, memory_order_acquire);
    uintptr_t remote = atomic_load_explicit(&lan_remote_fighter, memory_order_acquire);
    bool tracked = (uintptr_t)fighter == local || (uintptr_t)fighter == remote;
    if (tracked) {
        void *first = action == NULL ? NULL : *(void **)((uint8_t *)action + 0x10u);
        void *second = action == NULL ? NULL : *(void **)((uint8_t *)action + 0x18u);
        void *third = action == NULL ? NULL : *(void **)((uint8_t *)action + 0x20u);
        int32_t first_size = first == NULL ? -1
            : *(int32_t *)((uint8_t *)first + 0x18u);
        int32_t second_size = second == NULL ? -1
            : *(int32_t *)((uint8_t *)second + 0x18u);
        int32_t third_size = third == NULL ? -1
            : *(int32_t *)((uint8_t *)third + 0x18u);
        uint32_t number = atomic_fetch_add_explicit(
            &fighter_action_event_log_count, 1, memory_order_relaxed) + 1;
        if (number <= 40) {
            LOGI(
                "Fighter action event #%u: fighter=%p lado=%s action=%p listas=%d/%d/%d state=%p dispatcher=%p.",
                number, fighter, (uintptr_t)fighter == remote ? "direito" : "esquerdo",
                action, first_size, second_size, third_size,
                fighter == NULL ? NULL : *(void **)((uint8_t *)fighter + 0xD8u),
                fighter == NULL ? NULL : *(void **)((uint8_t *)fighter + 0x70u));
        }
    }
    original_fighter_action_event(fighter, action, method);
}

// 0x34EC58C recebe o inicio/atualizacao do toque; 0x34E94C4 recebe o fim.
// Os nomes anteriores estavam invertidos, o que enviava a sequencia remota ao contrario.
static void hooked_fight_input_activate(void *fight, void *input, const void *method) {
    log_fight_input_source(fight, input, true);
    if (forwarding_remote_ai_initialization) {
        uint32_t number = atomic_fetch_add_explicit(
            &suppressed_remote_ai_input_count, 1, memory_order_relaxed) + 1;
        if (number <= 20) {
            int32_t control = input == NULL ? -1
                : *(int32_t *)((uint8_t *)input + 0x10u);
            int32_t index = input == NULL ? -1
                : *(int32_t *)((uint8_t *)input + 0x14u);
            LOGI(
                "Comando da inicializacao da IA descartado #%u: pressed=1 control=%d index=%d.",
                number, control, index);
        }
        return;
    }
    capture_local_touch(input, true);
    int32_t index = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x14u);
    if (index == PLAYER_ONE_INDEX && atomic_load_explicit(
        &lan_player_role, memory_order_acquire) == 2 &&
        dispatch_local_control_as_player_two(fight, input, true)) return;
    original_fight_input_activate(fight, input, method);
}

static void hooked_fight_input_deactivate(void *fight, void *input, const void *method) {
    log_fight_input_source(fight, input, false);
    if (forwarding_remote_ai_initialization) {
        uint32_t number = atomic_fetch_add_explicit(
            &suppressed_remote_ai_input_count, 1, memory_order_relaxed) + 1;
        if (number <= 20) {
            int32_t control = input == NULL ? -1
                : *(int32_t *)((uint8_t *)input + 0x10u);
            int32_t index = input == NULL ? -1
                : *(int32_t *)((uint8_t *)input + 0x14u);
            LOGI(
                "Comando da inicializacao da IA descartado #%u: pressed=0 control=%d index=%d.",
                number, control, index);
        }
        return;
    }
    capture_local_touch(input, false);
    int32_t index = input == NULL ? -1 : *(int32_t *)((uint8_t *)input + 0x14u);
    if (index == PLAYER_ONE_INDEX && atomic_load_explicit(
        &lan_player_role, memory_order_acquire) == 2 &&
        dispatch_local_control_as_player_two(fight, input, false)) return;
    original_fight_input_deactivate(fight, input, method);
}

static void log_player_two_input_once(void) {
    if (atomic_load_explicit(&fight_create_count, memory_order_acquire) == 0) return;
    bool was_logged = atomic_exchange_explicit(
        &logged_player_two_input, true, memory_order_acq_rel);
    if (!was_logged) {
        LOGI("FightScene ativa consultou o GamePad 1 pela primeira vez.");
    }
}

// Audite os caches materializados depois de CreateFight. A correcao ocorre
// antes, reconstruindo PlayerProfile.NLNHPPKKGMM (+0x28); este ponto apenas
// prova que modelo, moveset e configuracoes de ataque chegaram coerentes.
static void audit_equipment_list(const char *label, void *list) {
    if (list == NULL) return;
    int32_t count = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    if (items == NULL || count < 0 || count > 64) return;
    for (int32_t i = 0; i < count; ++i) {
        void *item = *(void **)((uint8_t *)items + 0x20u + i * sizeof(void *));
        if (item == NULL) continue;
        char id[96], slot[32];
        managed_string_to_ascii(*(void **)((uint8_t *)item + 0x18u), id, sizeof(id));
        managed_string_to_ascii(*(void **)((uint8_t *)item + 0x30u), slot, sizeof(slot));
        LOGI("Equipment audit: %s[%d] slot=%s id=%s item=%p.", label, i, slot, id, item);
    }
}

struct attack_inventory_audit {
    int32_t total;
    int32_t ninja_sword;
    int32_t forbidden_weapon;
    uint64_t name_signature;
    uint64_t config_signature;
};

static uint64_t fnv1a_ascii(uint64_t hash, const char *value) {
    if (hash == 0) hash = UINT64_C(1469598103934665603);
    if (value == NULL) return hash;
    while (*value != '\0') {
        hash ^= (uint8_t)*value++;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static struct attack_inventory_audit audit_fighter_equipment(
    void *fighter,
    void *profile,
    const char *label
) {
    struct attack_inventory_audit result = {0};
    if (fighter == NULL || profile == NULL) return result;

    LOGI("Equipment audit fighter: side=%s fighter=%p profile=%p.", label, fighter, profile);
    audit_equipment_list("profile+30", *(void **)((uint8_t *)profile + 0x30u));
    audit_equipment_list("profile+38", *(void **)((uint8_t *)profile + 0x38u));
    void *cache = *(void **)((uint8_t *)fighter + 0x248u);
    if (cache != NULL) audit_equipment_list("cache+20", *(void **)((uint8_t *)cache + 0x20u));

    // EFEBLAILCLI returns without rebuilding when the weapon ID is already
    // equal. Do not report this no-op as a successful mesh refresh.
    void *list = *(void **)((uint8_t *)fighter + 0x3a0u);
    if (list == NULL) return result;
    int32_t count = *(int32_t *)((uint8_t *)list + 0x18u);
    void *items = *(void **)((uint8_t *)list + 0x10u);
    result.total = count;
    if (items == NULL || count < 0 || count > 2048) return result;
    for (int32_t i = 0; i < count; ++i) {
        void *action = *(void **)((uint8_t *)items + 0x20u + i * sizeof(void *));
        if (action == NULL) continue;
        char name[128], animation[128];
        managed_string_to_ascii(*(void **)((uint8_t *)action + 0x68u), name, sizeof(name));
        managed_string_to_ascii(*(void **)((uint8_t *)action + 0x70u), animation, sizeof(animation));
        int32_t type = *(int32_t *)((uint8_t *)action + 0x20u);
        if (type != 2) continue;
        bool canonical = strstr(name, "Katana") != NULL ||
            strstr(name, "NinjaSword") != NULL;
        bool forbidden = strstr(name, "Dagger") != NULL ||
            strstr(name, "Sai") != NULL || strstr(name, "Fists") != NULL ||
            strstr(name, "Cleaver") != NULL || strstr(name, "Butcher") != NULL ||
            strstr(name, "Knuckle") != NULL;
        if (canonical) {
            void *config = *(void **)((uint8_t *)action + 0x18u);
            result.ninja_sword++;
            result.name_signature = fnv1a_ascii(result.name_signature, name);
            result.name_signature = fnv1a_ascii(result.name_signature, animation);
            result.config_signature ^= (uint64_t)(uintptr_t)config +
                UINT64_C(0x9e3779b97f4a7c15) +
                (result.config_signature << 6) + (result.config_signature >> 2);
            LOGI("Ninja Sword action: side=%s i=%d name=%s animation=%s config=%p.",
                label, i, name, animation, config);
        }
        if (forbidden) result.forbidden_weapon++;
    }
    LOGI("Action audit: side=%s total=%d ninjaSword=%d forbidden=%d names=%" PRIx64 " configs=%" PRIx64 ".",
        label, result.total, result.ninja_sword, result.forbidden_weapon,
        result.name_signature, result.config_signature);
    return result;
}

#include "sf2_lan_actions.h"
#include "sf2_lan_hit_notices.h"

static void hooked_fight_scene_create_fight(
    void *self,
    void *fight_config,
    void *player_profile,
    void *opponents,
    const void *method
) {
    bool activate_lan_fight = atomic_load_explicit(
        &session_ready, memory_order_acquire);
    atomic_store_explicit(&lan_local_profile, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_profile, 0, memory_order_release);
    atomic_store_explicit(&lan_local_fighter, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_fighter, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_ai_planner, 0, memory_order_release);
    atomic_store_explicit(&lan_active_pre_fight, 0, memory_order_release);
    capture_original_fight_config(fight_config);
    int32_t original_mode = fight_config == NULL ? -1
        : *(int32_t *)((uint8_t *)fight_config + FIGHT_CONFIG_MODE_OFFSET);
    void *effective_player_profile = player_profile;
    void *pvp_config = activate_lan_fight
        ? prepare_pvp_fight_config(
            fight_config, player_profile, opponents, &effective_player_profile)
        : NULL;
    bool lan_configured = activate_lan_fight && pvp_config != NULL;
    if (lan_configured && atomic_load(&independent_arena)) atomic_store(&arena_phase, 3);
    void *effective_config = pvp_config == NULL ? fight_config : pvp_config;
    LOGI(
        "FightScene: sessaoPronta=%d modo original=%d configOriginal=%p configEfetiva=%p.",
        activate_lan_fight ? 1 : 0, original_mode, fight_config, effective_config);

    if (lan_configured) {
        void *gamepad_controller = gamepad_controller_current(NULL);
        if (gamepad_controller != NULL) {
            set_gamepad_dual_mode(gamepad_controller, true, NULL);
            // Mantem os dois lados vinculados explicitamente: os controles
            // nativos continuam no jogador local (Touch 0) e os comandos LAN
            // usam Touch 1, sem trocar a semantica Player/Opponent do Duel.
            original_register_input_binding(0, 0, PLAYER_ONE_INDEX, NULL);
            original_register_input_binding(1, 0, PLAYER_TWO_INDEX, NULL);
            LOGI(
                "FightScene: DualMode ativo e vinculos Player -> Touch 0 / Enemy -> Touch 1 solicitados.");
        } else {
            LOGE("FightScene: GamePadController.Current indisponivel.");
        }
    }

    constructing_lan_fight = lan_configured;
    reset_lan_actions();
    reset_lan_hit_notices();
    original_fight_scene_create_fight(
        self, effective_config, effective_player_profile, opponents, method);
    constructing_lan_fight = false;

    void *fight = self == NULL ? NULL : *(void **)((uint8_t *)self + FIGHT_SCENE_FIGHT_OFFSET);
    void *player = fight == NULL ? NULL : *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET);
    void *opponent = fight == NULL ? NULL : *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET);
    // Os perfis efetivos pertencem aos Fighters em +0x148. Os campos +0x98
    // e +0xA0 do objeto Fight nao formam um par de PlayerProfile; tratar o
    // segundo como perfil fazia a padronizacao escrever em outro tipo de
    // objeto e deixava o cache visual do lado direito divergente.
    void *fight_player_profile = player == NULL ? NULL
        : *(void **)((uint8_t *)player + FIGHTER_PROFILE_OFFSET);
    void *fight_opponent_profile = opponent == NULL ? NULL
        : *(void **)((uint8_t *)opponent + FIGHTER_PROFILE_OFFSET);
    if (lan_configured) {
        // Native animation conditions read DJBANNILPGA directly, not only
        // through the human-input predicate. These are the independent,
        // transient Fighter profiles, not save data. Preserve +0x5C, which
        // identifies each fighter's side/facing.
        if (fight_player_profile != NULL) {
            *(uint8_t *)((uint8_t *)fight_player_profile + PROFILE_AI_CONTROLLED_OFFSET) = 0;
        }
        if (fight_opponent_profile != NULL) {
            *(uint8_t *)((uint8_t *)fight_opponent_profile + PROFILE_AI_CONTROLLED_OFFSET) = 0;
        }
        LOGI("Perfis da luta LAN: controle de IA desativado nos dois lados; entrada humana nativa habilitada.");
        struct attack_inventory_audit player_actions = audit_fighter_equipment(
            player, fight_player_profile, "esquerdo");
        struct attack_inventory_audit opponent_actions = audit_fighter_equipment(
            opponent, fight_opponent_profile, "direito");
        bool actions_match = player_actions.ninja_sword > 0 &&
            player_actions.forbidden_weapon == 0 &&
            opponent_actions.forbidden_weapon == 0 &&
            player_actions.ninja_sword == opponent_actions.ninja_sword &&
            player_actions.name_signature == opponent_actions.name_signature &&
            player_actions.config_signature == opponent_actions.config_signature;
        LOGI("Action audit LAN: match=%d left=%d right=%d.", actions_match ? 1 : 0,
            player_actions.ninja_sword, opponent_actions.ninja_sword);
    }
    uint32_t count = atomic_fetch_add_explicit(
        &fight_create_count, 1, memory_order_relaxed) + 1;
    atomic_store_explicit(&injected_buttons, 0, memory_order_release);
    atomic_store_explicit(&injected_direction, 0, memory_order_release);
    atomic_store_explicit(&local_input_reroute_log_count, 0, memory_order_release);
    atomic_store_explicit(&local_touch_buttons, 0, memory_order_release);
    atomic_store_explicit(&local_touch_button_pulses, 0, memory_order_release);
    atomic_store_explicit(&local_touch_direction, 0, memory_order_release);
    atomic_store_explicit(&lan_pause_effective, false, memory_order_release);
    atomic_store_explicit(&lan_local_pause_state, false, memory_order_release);
    atomic_store_explicit(&lan_local_pause_generation, 0, memory_order_release);
    atomic_store_explicit(&lan_remote_pause_state, false, memory_order_release);
    atomic_store_explicit(&lan_remote_pause_generation, 0, memory_order_release);
    atomic_store_explicit(
        &lan_remote_pause_applied_generation, 0, memory_order_release);
    atomic_store_explicit(&lan_applying_remote_pause, false, memory_order_release);
    atomic_store_explicit(&lan_local_forfeit_requested, false, memory_order_release);
    atomic_store_explicit(&fight_state_tick, 0, memory_order_release);
    atomic_store_explicit(&remote_time_passed_bits, float_bits(0.0f), memory_order_release);
    atomic_store_explicit(&remote_fight_state_received_at_ms, 0, memory_order_release);
    reset_round_pacing_state();
    atomic_store_explicit(&remote_authority_received_at_ms, 0, memory_order_release);
    atomic_store_explicit(&spatial_calibration_generation, 0, memory_order_release);
    atomic_store_explicit(&spatial_write_log_count, 0, memory_order_release);
    atomic_store_explicit(&spatial_hook_log_count, 0, memory_order_release);
    atomic_store_explicit(&spatial_rejection_log_count, 0, memory_order_release);
    atomic_store_explicit(&facing_write_log_count, 0, memory_order_release);
    atomic_store_explicit(&combat_write_log_count, 0, memory_order_release);
    atomic_store_explicit(&suppressed_client_damage_count, 0, memory_order_release);
    for (size_t i = 0; i < sizeof(fight_state_bits) / sizeof(fight_state_bits[0]); i++) {
        atomic_store_explicit(&fight_state_bits[i], float_bits(0.0f), memory_order_relaxed);
    }
    for (size_t i = 0; i < 2; i++) {
        atomic_store_explicit(&fight_authority_bits[i], float_bits(0.0f), memory_order_relaxed);
        atomic_store_explicit(&fight_authority_rounds[i], 0, memory_order_relaxed);
        atomic_store_explicit(&remote_authority_damage_bits[i], float_bits(0.0f), memory_order_relaxed);
        atomic_store_explicit(&remote_authority_rounds[i], 0, memory_order_relaxed);
    }
    for (size_t i = 0; i < 6; i++) {
        atomic_store_explicit(
            &remote_authority_position_bits[i], float_bits(0.0f), memory_order_relaxed);
    }
    atomic_store_explicit(&suppressed_remote_ai_log_count, 0, memory_order_release);
    atomic_store_explicit(
        &remote_ai_initialization_forwarded, false, memory_order_release);
    atomic_store_explicit(
        &suppressed_remote_ai_input_count, 0, memory_order_release);
    atomic_store_explicit(
        &lan_local_fighter, lan_configured ? (uintptr_t)player : 0,
        memory_order_release);
    atomic_store_explicit(
        &lan_remote_fighter, lan_configured ? (uintptr_t)opponent : 0,
        memory_order_release);
    atomic_store_explicit(
        &lan_active_scene, lan_configured ? (uintptr_t)self : 0,
        memory_order_release);
    atomic_store_explicit(
        &lan_active_fight, lan_configured ? (uintptr_t)fight : 0,
        memory_order_release);
    void *pre_fight = self == NULL ? NULL
        : *(void **)((uint8_t *)self + FIGHT_SCENE_PRE_FIGHT_OFFSET);
    atomic_store_explicit(
        &lan_active_pre_fight, lan_configured ? (uintptr_t)pre_fight : 0,
        memory_order_release);
    if (!lan_configured) {
        atomic_store_explicit(&lan_local_profile, 0, memory_order_release);
        atomic_store_explicit(&lan_remote_profile, 0, memory_order_release);
    }
    atomic_store_explicit(
        &lan_fight_active, lan_configured,
        memory_order_release);
    if (lan_configured) {
        int64_t created_at = now_ms();
        atomic_store_explicit(&fight_created_at_ms, created_at, memory_order_release);
        atomic_store_explicit(&fight_start_at_ms, 0, memory_order_release);
        atomic_store_explicit(&fight_start_logged, false, memory_order_release);
        atomic_store_explicit(&fight_wait_timeout_logged, false, memory_order_release);
        atomic_store_explicit(&fight_start_method_invoked, false, memory_order_release);
        atomic_store_explicit(&fight_wakeup_input_sent, false, memory_order_release);
        uint32_t generation = atomic_fetch_add_explicit(
            &lan_fight_generation, 1, memory_order_acq_rel) + 1;
        if (generation == 0) {
            atomic_store_explicit(&lan_fight_generation, 1, memory_order_release);
            generation = 1;
        }
        LOGI("Arena LAN carregada: generation=%u; aguardando START.", generation);
    } else {
        atomic_store_explicit(&fight_created_at_ms, 0, memory_order_release);
        atomic_store_explicit(&fight_start_at_ms, 0, memory_order_release);
        atomic_store_explicit(&fight_start_method_invoked, false, memory_order_release);
        atomic_store_explicit(&fight_wakeup_input_sent, false, memory_order_release);
    }
    LOGI(
        "FightScene.CreateFight #%u: scene=%p fight=%p player=%p opponent=%p config=%p profiles=%p/%p.",
        count, self, fight, player, opponent, effective_config, player_profile, opponents);
    log_profile_equipment("jogador-na-luta", fight_player_profile);
    log_profile_equipment("adversario-na-luta", fight_opponent_profile);
}

static uint32_t float_bits(float value) {
    union { float f; uint32_t u; } converted = { .f = value };
    return converted.u;
}

static float bits_float(uint32_t value) {
    union { float f; uint32_t u; } converted = { .u = value };
    return converted.f;
}

static int64_t now_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

#include "sf2_round_pacing.h"

static uint32_t observe_round_clock(
    _Atomic uint32_t *last_clock_bits,
    _Atomic uint32_t *generation,
    float current_clock,
    const char *side
) {
    uint32_t previous_bits = atomic_exchange_explicit(
        last_clock_bits, float_bits(current_clock), memory_order_acq_rel);
    float previous_clock = bits_float(previous_bits);
    if (lan_round_clock_regressed(
        previous_clock, current_clock, FRAME_PACING_ROUND_RESET_MIN_DROP)) {
        uint32_t next_generation = atomic_fetch_add_explicit(
            generation, 1, memory_order_acq_rel) + 1;
        LOGI(
            "Frame pacing LAN: novo round %s generation=%u clock=%.0f->%.0f.",
            side, next_generation, previous_clock, current_clock);
        return next_generation;
    }
    return atomic_load_explicit(generation, memory_order_acquire);
}

static void reset_round_pacing_state(void) {
    atomic_store_explicit(&pacing_hold_count, 0, memory_order_release);
    atomic_store_explicit(&pacing_local_generation, 0, memory_order_release);
    atomic_store_explicit(&pacing_remote_generation, 0, memory_order_release);
    atomic_store_explicit(
        &pacing_last_local_clock_bits, float_bits(0.0f), memory_order_release);
    atomic_store_explicit(
        &pacing_last_remote_clock_bits, float_bits(0.0f), memory_order_release);
}

static bool should_hold_lan_fight(void) {
    if (!atomic_load_explicit(&lan_fight_active, memory_order_acquire) ||
        !atomic_load_explicit(&session_ready, memory_order_acquire)) return false;

    int64_t now = now_ms();
    int64_t start_at = atomic_load_explicit(&fight_start_at_ms, memory_order_acquire);
    if (start_at > 0) {
        if (now < start_at) return true;
        bool was_logged = atomic_exchange_explicit(
            &fight_start_logged, true, memory_order_acq_rel);
        if (!was_logged) {
            LOGI("Simulacao LAN liberada no START: atraso=%lldms.",
                (long long)(now - start_at));
        }
    } else {
        int64_t created_at = atomic_load_explicit(
            &fight_created_at_ms, memory_order_acquire);
        if (created_at > 0 && now - created_at <= FIGHT_START_WAIT_TIMEOUT_MS) {
            return true;
        }
        bool timeout_logged = atomic_exchange_explicit(
            &fight_wait_timeout_logged, true, memory_order_acq_rel);
        if (!timeout_logged) {
            LOGE("START nao chegou em %dms; simulacao liberada por seguranca.",
                FIGHT_START_WAIT_TIMEOUT_MS);
        }
        return false;
    }

    // O pacing compara quadros de uma simulacao que ja esta em andamento.
    // Antes de StartFight, os snapshots de preparacao podem incrementar o tick
    // enquanto framesPassed continua em zero; trata-los como atraso remoto
    // impediria justamente a primeira chamada que inicia a luta.
    if (!atomic_load_explicit(
        &fight_start_method_invoked, memory_order_acquire)) return false;

    int64_t remote_received = atomic_load_explicit(
        &remote_fight_state_received_at_ms, memory_order_acquire);
    uint32_t local_tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (local_tick > 0 && remote_received > 0 && now >= remote_received &&
        now - remote_received <= REMOTE_FIGHT_STATE_FRESH_MS) {
        float local_passed = bits_float(atomic_load_explicit(
            &fight_state_bits[6], memory_order_relaxed));
        float remote_passed = bits_float(atomic_load_explicit(
            &remote_time_passed_bits, memory_order_relaxed));
        uint32_t local_generation = observe_round_clock(
            &pacing_last_local_clock_bits,
            &pacing_local_generation,
            local_passed,
            "local");
        uint32_t remote_generation = atomic_load_explicit(
            &pacing_remote_generation, memory_order_acquire);
        void *fight = (void *)atomic_load_explicit(&lan_active_fight, memory_order_acquire);
        if (fight && lan_round_pacing_hold(
            *(int32_t *)((uint8_t *)fight + 0x190u),
            *(int32_t *)((uint8_t *)fight + 0xD8u),
            local_passed, remote_passed, FRAME_PACING_MAX_LEAD,
            local_generation, remote_generation)) {
            uint32_t holds = atomic_fetch_add_explicit(
                &pacing_hold_count, 1, memory_order_relaxed) + 1;
            if (holds == 1 || holds % 120u == 0u) {
                LOGI("Frame pacing LAN: hold=%u local=%.0f remoto=%.0f lead=%.0f.",
                    holds, local_passed, remote_passed, local_passed - remote_passed);
            }
            return true;
        }
    }
    return false;
}

static bool input_is_fresh(void) {
    if (!atomic_load_explicit(&session_ready, memory_order_acquire)) return false;
    int64_t received = atomic_load_explicit(&received_at_ms, memory_order_acquire);
    int64_t age = now_ms() - received;
    return received > 0 && age >= 0 && age <= INPUT_FRESH_MS;
}

static int32_t remote_direction(void) {
    if (!input_is_fresh()) return 0; // QuadrantZero
    float horizontal = bits_float(atomic_load_explicit(&horizontal_bits, memory_order_relaxed));
    float vertical = bits_float(atomic_load_explicit(&vertical_bits, memory_order_relaxed));
    bool left = horizontal <= -AXIS_THRESHOLD;
    bool right = horizontal >= AXIS_THRESHOLD;
    bool down = vertical <= -AXIS_THRESHOLD;
    bool up = vertical >= AXIS_THRESHOLD;

    if (up && right) return 2;  // QuadrantUpForward
    if (right && down) return 4; // QuadrantDownForward
    if (down && left) return 6;  // QuadrantDownBack
    if (up && left) return 8;    // QuadrantUpBack
    if (up) return 1;
    if (right) return 3;
    if (down) return 5;
    if (left) return 7;
    return 0;
}

static void *resolve_touch_input_class(void) {
    if (touch_input_class != NULL) return touch_input_class;
    if (touch_input_class_lookup_attempted) return NULL;
    touch_input_class_lookup_attempted = true;

    if (il2cpp_domain_get == NULL || il2cpp_domain_get_assemblies == NULL ||
        il2cpp_assembly_get_image == NULL || il2cpp_class_from_name == NULL) {
        LOGE("APIs IL2CPP insuficientes para localizar ICEJFAAGIAG.");
        return NULL;
    }

    touch_input_class = resolve_managed_class("ICEJFAAGIAG");
    if (touch_input_class != NULL) {
        LOGI("Classe ICEJFAAGIAG localizada via API IL2CPP: %p.", touch_input_class);
        return touch_input_class;
    }

    LOGE("Classe ICEJFAAGIAG nao encontrada.");
    return NULL;
}

static bool dispatch_local_control_as_player_two(
    void *fight,
    void *source_input,
    bool pressed
) {
    if (fight == NULL || source_input == NULL || il2cpp_object_new == NULL ||
        touch_input_ctor == NULL || original_fight_input_activate == NULL ||
        original_fight_input_deactivate == NULL) return false;

    void *klass = resolve_touch_input_class();
    if (klass == NULL) return false;
    void *input = il2cpp_object_new(klass);
    if (input == NULL) return false;
    int32_t control = *(int32_t *)((uint8_t *)source_input + 0x10u);
    touch_input_ctor(input, control, PLAYER_TWO_INDEX, NULL);
    log_fight_input_source(fight, input, pressed);
    if (pressed) {
        original_fight_input_activate(fight, input, NULL);
    } else {
        original_fight_input_deactivate(fight, input, NULL);
    }

    uint32_t number = atomic_fetch_add_explicit(
        &local_input_reroute_log_count, 1, memory_order_relaxed) + 1;
    if (number <= 20) {
        LOGI(
            "Controle local do jogador 2 redirecionado #%u: control=%d pressed=%d index=%d.",
            number, control, pressed ? 1 : 0, PLAYER_TWO_INDEX);
    } else if (number == 21) {
        LOGI("Controle local do jogador 2: limite diagnostico de 20 eventos atingido.");
    }
    return true;
}

static bool dispatch_remote_control(void *fight, int32_t control, bool pressed) {
    if (fight == NULL || il2cpp_object_new == NULL || touch_input_ctor == NULL ||
        original_fight_input_activate == NULL || original_fight_input_deactivate == NULL) return false;

    void *klass = resolve_touch_input_class();
    if (klass == NULL) return false;
    void *input = il2cpp_object_new(klass);
    if (input == NULL) return false;

    int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    int32_t target_index = role == 2 ? PLAYER_ONE_INDEX : PLAYER_TWO_INDEX;
    touch_input_ctor(input, control, target_index, NULL);
    dispatching_remote_control = true;
    log_fight_input_source(fight, input, pressed);
    if (pressed) {
        original_fight_input_activate(fight, input, NULL);
    } else {
        original_fight_input_deactivate(fight, input, NULL);
    }
    dispatching_remote_control = false;

    uint32_t number = atomic_fetch_add_explicit(
        &injected_input_log_count, 1, memory_order_relaxed) + 1;
    if (number <= 40) {
        LOGI("Comando LAN #%u: control=%d pressed=%d index=%d input=%p fight=%p.",
            number, control, pressed ? 1 : 0, target_index, input, fight);
    } else if (number == 41) {
        LOGI("Comando LAN: limite diagnostico de 40 eventos atingido.");
    }
    return true;
}

static bool dispatch_lan_wakeup_input(void *fight) {
    if (fight == NULL || il2cpp_object_new == NULL || touch_input_ctor == NULL ||
        original_fight_input_activate == NULL ||
        original_fight_input_deactivate == NULL) return false;
    void *klass = resolve_touch_input_class();
    if (klass == NULL) return false;
    void *input = il2cpp_object_new(klass);
    if (input == NULL) return false;
    touch_input_ctor(input, 9, PLAYER_ONE_INDEX, NULL);
    original_fight_input_activate(fight, input, NULL);
    original_fight_input_deactivate(fight, input, NULL);
    LOGI("Pulso humano inicial enviado ao Player 1 para liberar a entrada da luta.");
    return true;
}

static int32_t button_control(uint32_t mask) {
    switch (mask) {
        case BUTTON_PUNCH: return 9;
        case BUTTON_KICK: return 10;
        case BUTTON_RANGED: return 11;
        case BUTTON_MAGIC: return 12;
        case BUTTON_BOSS: return 14;
        default: return -1;
    }
}

static void inject_remote_input(void *fight) {
    int32_t previous_direction = atomic_load_explicit(
        &injected_direction, memory_order_acquire);
    int32_t direction = remote_direction();
    if (direction != previous_direction) {
        if (previous_direction != 0) {
            dispatch_remote_control(fight, previous_direction, false);
        }
        if (direction != 0) {
            dispatch_remote_control(fight, direction, true);
        }
        atomic_store_explicit(&injected_direction, direction, memory_order_release);
    }

    uint32_t previous_buttons = atomic_load_explicit(
        &injected_buttons, memory_order_acquire);
    uint32_t current_buttons = input_is_fresh()
        ? atomic_load_explicit(&buttons, memory_order_relaxed) & ~BUTTON_PAUSE
        : 0;
    uint32_t changed = previous_buttons ^ current_buttons;
    const uint32_t masks[] = {
        BUTTON_PUNCH, BUTTON_KICK, BUTTON_RANGED, BUTTON_MAGIC, BUTTON_BOSS
    };
    for (size_t i = 0; i < sizeof(masks) / sizeof(masks[0]); i++) {
        uint32_t mask = masks[i];
        if ((changed & mask) == 0) continue;
        int32_t control = button_control(mask);
        if (control >= 0) {
            dispatch_remote_control(fight, control, (current_buttons & mask) != 0);
        }
    }
    atomic_store_explicit(&injected_buttons, current_buttons, memory_order_release);
}

static float read_life_bar_value(void *viewer, uintptr_t model_offset, uintptr_t value_offset) {
    if (viewer == NULL) return 0.0f;
    void *screen_model = *(void **)((uint8_t *)viewer + model_offset);
    void *life_bar = screen_model == NULL ? NULL
        : *(void **)((uint8_t *)screen_model + SCREEN_MODEL_LIFE_BAR_OFFSET);
    return life_bar == NULL ? 0.0f
        : *(float *)((uint8_t *)life_bar + value_offset);
}

static bool read_fighter_position(void *fighter, Vector3Value *position) {
    if (fighter == NULL || position == NULL || fighter_position_get == NULL) return false;
    void *position_object = fighter_position_get(fighter, NULL);
    if (position_object == NULL) return false;
    position->x = *(float *)((uint8_t *)position_object + 0x10u);
    position->y = *(float *)((uint8_t *)position_object + 0x14u);
    position->z = *(float *)((uint8_t *)position_object + 0x18u);
    return isfinite(position->x) && isfinite(position->y) && isfinite(position->z) &&
        fabsf(position->x) <= 1000000.0f && fabsf(position->y) <= 1000000.0f &&
        fabsf(position->z) <= 1000000.0f;
}

static bool set_fighter_position(void *fighter, Vector3Value position) {
    if (fighter == NULL || fighter_position_get == NULL || fighter_position_set == NULL ||
        !isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z)) return false;
    void *position_object = fighter_position_get(fighter, NULL);
    if (position_object == NULL) return false;
    fighter_position_set(position_object, position.x, position.y, position.z, NULL);
    // A rotina IL2CPP acima mantem os efeitos internos do tipo, mas nesta
    // versao ela nao persiste necessariamente o valor usado pela fisica. O
    // vetor retornado por BCJBEELDLAB e individual e seus tres floats foram
    // validados pela telemetria; grava-los diretamente torna a autoridade
    // espacial observavel no frame seguinte.
    *(float *)((uint8_t *)position_object + 0x10u) = position.x;
    *(float *)((uint8_t *)position_object + 0x14u) = position.y;
    *(float *)((uint8_t *)position_object + 0x18u) = position.z;
    uint32_t log_index = atomic_fetch_add_explicit(
        &spatial_write_log_count, 1, memory_order_relaxed);
    if (log_index < 4) {
        LOGI(
            "Autoridade espacial escrita #%u: fighter=%p target=(%.2f,%.2f,%.2f) readback=(%.2f,%.2f,%.2f).",
            log_index + 1, fighter, position.x, position.y, position.z,
            *(float *)((uint8_t *)position_object + 0x10u),
            *(float *)((uint8_t *)position_object + 0x14u),
            *(float *)((uint8_t *)position_object + 0x18u));
    }
    return true;
}

static void sample_local_fight_state(void *scene) {
    if (scene == NULL || pre_fight_time_passed_frames == NULL ||
        pre_fight_time_total_frames == NULL || pre_fight_time_left == NULL ||
        pre_fight_time_left_frames == NULL) return;
    void *pre_fight = *(void **)((uint8_t *)scene + FIGHT_SCENE_PRE_FIGHT_OFFSET);
    void *viewer = pre_fight == NULL ? NULL
        : *(void **)((uint8_t *)pre_fight + PRE_FIGHT_VIEWER_OFFSET);
    if (viewer == NULL) return;

    const float values[] = {
        (float)pre_fight_time_left(pre_fight, NULL),
        (float)pre_fight_time_left_frames(pre_fight, NULL),
        read_life_bar_value(viewer, VIEWER_LEFT_MODEL_OFFSET, LIFE_BAR_VALUE_OFFSET),
        read_life_bar_value(viewer, VIEWER_LEFT_MODEL_OFFSET, LIFE_BAR_HIT_VALUE_OFFSET),
        read_life_bar_value(viewer, VIEWER_RIGHT_MODEL_OFFSET, LIFE_BAR_VALUE_OFFSET),
        read_life_bar_value(viewer, VIEWER_RIGHT_MODEL_OFFSET, LIFE_BAR_HIT_VALUE_OFFSET),
        (float)pre_fight_time_passed_frames(pre_fight, NULL),
        (float)pre_fight_time_total_frames(pre_fight, NULL),
    };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        atomic_store_explicit(&fight_state_bits[i], float_bits(values[i]), memory_order_relaxed);
    }
    atomic_fetch_add_explicit(&fight_state_tick, 1, memory_order_release);

    void *fight = *(void **)((uint8_t *)scene + FIGHT_SCENE_FIGHT_OFFSET);
    void *fighters[] = {
        fight == NULL ? NULL : *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET),
        fight == NULL ? NULL : *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET),
    };
    for (size_t index = 0; index < 2; index++) {
        void *fighter = fighters[index];
        if (fighter == NULL) continue;
        float damage = fighter_damage_get(fighter, NULL);
        int32_t rounds_lost = fighter_rounds_lost_get(fighter, NULL);
        if (damage >= 0.0f && damage <= 1.0f && rounds_lost >= 0 && rounds_lost <= 2) {
            atomic_store_explicit(
                &fight_authority_bits[index], float_bits(damage), memory_order_relaxed);
            atomic_store_explicit(
                &fight_authority_rounds[index], rounds_lost, memory_order_relaxed);
        }
        // BCJBEELDLAB retorna o vetor fisico do esqueleto do Fighter. Ao
        // contrario dos Components Unity em +0x450/+0x458, este objeto e
        // individual e participa diretamente dos calculos de colisao.
        Vector3Value position;
        if (read_fighter_position(fighter, &position)) {
            const float coordinates[] = {position.x, position.y, position.z};
            for (size_t axis = 0; axis < 3; axis++) {
                atomic_store_explicit(
                    &fight_authority_position_bits[index * 3 + axis],
                    float_bits(coordinates[axis]), memory_order_relaxed);
            }
        }
    }
#ifdef SF2LAN_TRACE_SPATIAL
    uint32_t spatial_tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (spatial_tick % 30u == 0u) {
        Vector3Value p1, p2;
        if (read_fighter_position(fighters[0], &p1) &&
            read_fighter_position(fighters[1], &p2)) {
            LOGI("LAN spatial sample: role=%d generation=%u tick=%u clock=%.0f p1=(%.3f,%.3f,%.3f) p2=(%.3f,%.3f,%.3f) separation=%.3f",
                atomic_load_explicit(&lan_player_role, memory_order_acquire),
                atomic_load_explicit(&lan_fight_generation, memory_order_acquire),
                spatial_tick, values[6], p1.x, p1.y, p1.z, p2.x, p2.y, p2.z,
                p2.x - p1.x);
        }
    }
#endif
}

static bool remote_authority_is_fresh(void) {
    int64_t received = atomic_load_explicit(
        &remote_authority_received_at_ms, memory_order_acquire);
    int64_t age = now_ms() - received;
    return received > 0 && age >= 0 && age <= REMOTE_FIGHT_STATE_FRESH_MS;
}

static bool prepare_remote_fight_authority(
    void *fight,
    void *fighters[2],
    Vector3Value targets[2]
) {
    int32_t role = atomic_load_explicit(&lan_player_role, memory_order_acquire);
    int64_t received = atomic_load_explicit(
        &remote_authority_received_at_ms, memory_order_acquire);
    int64_t age = now_ms() - received;
    if (fight == NULL || (role != 1 && role != 2) ||
        !remote_authority_is_fresh()) {
        uint32_t log_index = atomic_fetch_add_explicit(
            &spatial_rejection_log_count, 1, memory_order_relaxed);
        if (log_index < 4) {
            LOGI(
                "Autoridade espacial ignorada #%u: fight=%p role=%d received=%lld age=%lldms.",
                log_index + 1, fight, role, (long long)received, (long long)age);
        }
        return false;
    }

    // Autoridade dividida: P1 e dono apenas do Fighter esquerdo (indice 0),
    // P2 apenas do direito (indice 1). Cada processo aplica exclusivamente a
    // posicao recebida do lutador que pertence ao outro aparelho. A regra
    // anterior fazia P1 mandar os dois lados e, por isso, sobrescrevia o
    // movimento valido do jogador 2 com a posicao parada da tela superior.
    const size_t remote_index = role == 1 ? 1u : 0u;
    fighters[0] = NULL;
    fighters[1] = NULL;
    fighters[remote_index] = *(void **)((uint8_t *)fight +
        (remote_index == 0 ? FIGHT_PLAYER_OFFSET : FIGHT_OPPONENT_OFFSET));

    Vector3Value local_position;
    if (!read_fighter_position(fighters[remote_index], &local_position)) {
        uint32_t log_index = atomic_fetch_add_explicit(
            &spatial_rejection_log_count, 1, memory_order_relaxed);
        if (log_index < 8) {
            LOGI(
                "Autoridade espacial sem posicao #%u: indice=%u fighter=%p.",
                log_index + 1, (unsigned)remote_index,
                fighters[remote_index]);
        }
        return false;
    }
    Vector3Value remote_position = {
        bits_float(atomic_load_explicit(
            &remote_authority_position_bits[remote_index * 3],
            memory_order_relaxed)),
        bits_float(atomic_load_explicit(
            &remote_authority_position_bits[remote_index * 3 + 1],
            memory_order_relaxed)),
        bits_float(atomic_load_explicit(
            &remote_authority_position_bits[remote_index * 3 + 2],
            memory_order_relaxed)),
    };
    if (!isfinite(remote_position.x) || !isfinite(remote_position.y) ||
        !isfinite(remote_position.z)) return false;

    uint32_t generation = atomic_load_explicit(
        &lan_fight_generation, memory_order_acquire);
    if (atomic_load_explicit(
        &spatial_calibration_generation, memory_order_acquire) != generation) {
        const float remote[] = {
            remote_position.x, remote_position.y, remote_position.z,
        };
        const float visual_anchor[] = {
            local_position.x, local_position.y, local_position.z,
        };
        for (size_t axis = 0; axis < 3; axis++) {
            spatial_anchor_local[remote_index * 3 + axis] = visual_anchor[axis];
            spatial_anchor_remote[remote_index * 3 + axis] = remote[axis];
        }
        atomic_store_explicit(
            &spatial_calibration_generation, generation, memory_order_release);
        LOGI(
            "Sincronismo espacial dividido: geracao=%u role=%d indiceRemoto=%u local=(%.2f,%.2f,%.2f).",
            generation, role, (unsigned)remote_index,
            local_position.x, local_position.y, local_position.z);
        return false;
    }

    size_t base = remote_index * 3;
    // X is the shared fight axis and is the coordinate needed to reconcile
    // knockback/CRITICAL distance. Y/Z belong to each locally built model's
    // coordinate space; copying their cross-device offset lifted the remote
    // fighter above the floor when equipment changed its visual bounds.
    targets[remote_index] = (Vector3Value){
        spatial_anchor_local[base] +
            (remote_position.x - spatial_anchor_remote[base]),
        local_position.y,
        local_position.z,
    };
#ifdef SF2LAN_TRACE_SPATIAL
    static uint32_t last_spatial_trace_tick;
    uint32_t trace_tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (trace_tick % 30u == 0u && trace_tick != last_spatial_trace_tick) {
        last_spatial_trace_tick = trace_tick;
        LOGI("LAN spatial target: role=%d generation=%u tick=%u player=%u age=%lld local=(%.3f,%.3f,%.3f) received=(%.3f,%.3f,%.3f) target=(%.3f,%.3f,%.3f) offset=(%.3f,%.3f,%.3f)",
            role, generation, trace_tick, (unsigned)remote_index + 1, (long long)age,
            local_position.x, local_position.y, local_position.z,
            remote_position.x, remote_position.y, remote_position.z,
            targets[remote_index].x, targets[remote_index].y, targets[remote_index].z,
            spatial_anchor_local[base] - spatial_anchor_remote[base],
            spatial_anchor_local[base + 1] - spatial_anchor_remote[base + 1],
            spatial_anchor_local[base + 2] - spatial_anchor_remote[base + 2]);
    }
#endif
    return true;
}

static void *fighter_root_position_node(void *fighter) {
    if (fighter == NULL) return NULL;
    void *model = *(void **)((uint8_t *)fighter + FIGHTER_POSITION_MODEL_OFFSET);
    return model == NULL ? NULL
        : *(void **)((uint8_t *)model + POSITION_MODEL_ROOT_NODE_OFFSET);
}

static void apply_remote_combat_authority(void *fighters[2]) {
    if (!remote_authority_is_fresh() || fighter_damage_get == NULL ||
        fighter_damage_set == NULL || fighter_rounds_lost_get == NULL ||
        fighter_resolve_result == NULL || original_fighter_apply_damage == NULL) return;

    const size_t authority_index[] = {0, 1};
    for (size_t local_index = 0; local_index < 2; local_index++) {
        void *fighter = fighters[local_index];
        if (fighter == NULL) continue;
        size_t source = authority_index[local_index];
        float target_damage = bits_float(atomic_load_explicit(
            &remote_authority_damage_bits[source], memory_order_relaxed));
        int32_t target_rounds = atomic_load_explicit(
            &remote_authority_rounds[source], memory_order_relaxed);
        int32_t current_rounds = fighter_rounds_lost_get(fighter, NULL);
        if (!isfinite(target_damage) || target_damage < 0.0f || target_damage > 1.0f ||
            target_rounds < 0 || target_rounds > 2 ||
            current_rounds < 0 || current_rounds > 2) continue;

        const char *action = NULL;
        float current_damage = fighter_damage_get(fighter, NULL);
        applying_remote_damage = true;
        if (target_rounds > current_rounds) {
            // IMDINIMKHOP incrementa o contador de rounds quando o dano chega
            // a 1, zera a barra e publica os mesmos eventos usados pelo jogo.
            fighter_damage_set(fighter, 1.0f, NULL);
            fighter_resolve_result(fighter, NULL);
            action = "round";
        } else if (target_rounds == current_rounds && isfinite(current_damage)) {
            if (target_damage > current_damage + 0.0005f) {
                original_fighter_apply_damage(
                    fighter, target_damage - current_damage, NULL);
                action = "damage+";
            } else if (target_damage < current_damage - 0.0005f) {
                fighter_damage_set(fighter, target_damage, NULL);
                action = "damage=";
            }
        }
        applying_remote_damage = false;

        if (action != NULL) {
            uint32_t log_index = atomic_fetch_add_explicit(
                &combat_write_log_count, 1, memory_order_relaxed);
            if (log_index < 12) {
                LOGI(
                    "Autoridade de combate #%u: fighter=%p acao=%s dano=%.4f rounds=%d.",
                    log_index + 1, fighter, action, target_damage, target_rounds);
            }
        }
    }
}

static void hooked_node_position_copy(
    void *node,
    void *source_position,
    const void *method
) {
    original_node_position_copy(node, source_position, method);
    if (node == NULL || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) return;

    void *fight = (void *)atomic_load_explicit(
        &lan_active_fight, memory_order_acquire);
    if (fight == NULL) return;
    void *player = *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET);
    void *opponent = *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET);
    if (node != fighter_root_position_node(player) &&
        node != fighter_root_position_node(opponent)) return;

    void *authority_fighters[2] = {NULL, NULL};
    Vector3Value authority_targets[2];
    if (!prepare_remote_fight_authority(
        fight, authority_fighters, authority_targets)) return;

    // LODMPBBLOPJ acabou de copiar a posicao calculada para o no apresentado.
    // Sobrescrever apenas o Fighter remoto neste ponto faz a renderizacao
    // observar a autoridade dividida sem apagar o movimento do jogador local.
#ifndef SF2LAN_EXPERIMENT_MODEL_TRANSLATION
    for (size_t index = 0; index < 2; index++) {
        if (authority_fighters[index] != NULL) {
            set_fighter_position(authority_fighters[index], authority_targets[index]);
        }
    }
#endif
#ifndef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    apply_remote_combat_authority(authority_fighters);
#endif
    uint32_t hook_log_index = atomic_fetch_add_explicit(
        &spatial_hook_log_count, 1, memory_order_relaxed);
    if (hook_log_index < 4) {
        LOGI(
            "No espacial autoritativo #%u: fight=%p node=%p.",
            hook_log_index + 1, fight, node);
    }
}

static void hooked_fighter_apply_damage(
    void *fighter,
    float damage,
    const void *method
) {
    if (!applying_remote_damage && atomic_load_explicit(
        &lan_fight_active, memory_order_acquire) && atomic_load_explicit(
        &lan_player_role, memory_order_acquire) == 2) {
        uint32_t log_index = atomic_fetch_add_explicit(
            &suppressed_client_damage_count, 1, memory_order_relaxed);
        if (log_index < 6) {
            LOGI(
                "Dano local do cliente suprimido #%u: fighter=%p dano=%.4f.",
                log_index + 1, fighter, damage);
        }
        return;
    }
    original_fighter_apply_damage(fighter, damage, method);
}

#if SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
static void trace_all_fighter_floats(void *fight) {
    if (fight == NULL) return;
    uint32_t tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (tick % 15u != 0u) return;

    uint32_t generation = atomic_load_explicit(
        &lan_fight_generation, memory_order_acquire);
    if (generation != diagnostic_float_generation) {
        diagnostic_float_generation = generation;
        diagnostic_previous_float_valid[0] = false;
        diagnostic_previous_float_valid[1] = false;
        diagnostic_previous_fight_scalars_valid = false;
        diagnostic_previous_hud_state_valid = false;
    }

    void *fighters[] = {
        *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET),
        *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET),
    };
    for (size_t fighter_index = 0; fighter_index < 2; fighter_index++) {
        void *fighter = fighters[fighter_index];
        if (fighter == NULL) continue;
        float values[DIAGNOSTIC_FIGHTER_FLOAT_COUNT];
        uint32_t bits[DIAGNOSTIC_FIGHTER_FLOAT_COUNT];
        bool changed = !diagnostic_previous_float_valid[fighter_index];
        for (size_t index = 0; index < DIAGNOSTIC_FIGHTER_FLOAT_COUNT; index++) {
            values[index] = diagnostic_fighter_float_readers[index](fighter, NULL);
            bits[index] = float_bits(values[index]);
            changed = changed || bits[index] != diagnostic_previous_float_bits[fighter_index][index];
        }
        if (!changed) continue;
        memcpy(diagnostic_previous_float_bits[fighter_index], bits, sizeof(bits));
        diagnostic_previous_float_valid[fighter_index] = true;
        LOGI(
            "FLOAT16 %c tick=%u: %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g",
            fighter_index == 0 ? 'P' : 'O', tick,
            values[0], values[1], values[2], values[3],
            values[4], values[5], values[6], values[7],
            values[8], values[9], values[10], values[11],
            values[12], values[13], values[14], values[15]);
    }
}

static void trace_fight_scalars(void *fight) {
    if (fight == NULL) return;
    uint32_t tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (tick % 15u != 0u) return;

    uint8_t *base = (uint8_t *)fight;
    struct diagnostic_fight_scalars current = {
        .value_118 = *(uint32_t *)(base + 0x118u),
        .value_11c = *(uint32_t *)(base + 0x11cu),
        .value_120 = *(uint64_t *)(base + 0x120u),
        .value_128 = *(int32_t *)(base + 0x128u),
        .value_130 = *(int32_t *)(base + 0x130u),
        .bits_134 = *(uint32_t *)(base + 0x134u),
        .value_13c = *(int32_t *)(base + 0x13cu),
        .bits_144 = *(uint32_t *)(base + 0x144u),
        .value_17c = *(int32_t *)(base + 0x17cu),
    };
    const uintptr_t flag_offsets[] = {
        0x12cu, 0x12du, 0x12eu, 0x138u, 0x140u, 0x141u,
        0x142u, 0x148u, 0x149u, 0x178u, 0x179u, 0x17au, 0x180u,
    };
    for (size_t index = 0; index < sizeof(flag_offsets) / sizeof(flag_offsets[0]); index++) {
        if (*(bool *)(base + flag_offsets[index])) current.flags |= (uint16_t)(1u << index);
    }
    if (diagnostic_previous_fight_scalars_valid &&
        memcmp(&current, &diagnostic_previous_fight_scalars, sizeof(current)) == 0) return;

    diagnostic_previous_fight_scalars = current;
    diagnostic_previous_fight_scalars_valid = true;
    LOGI(
        "FIGHTSCALAR tick=%u: u118=%u u11c=%u l120=%llu i128=%d i130=%d f134=%.4g i13c=%d f144=%.4g i17c=%d flags=0x%04x",
        tick, current.value_118, current.value_11c,
        (unsigned long long)current.value_120, current.value_128,
        current.value_130, bits_float(current.bits_134), current.value_13c,
        bits_float(current.bits_144), current.value_17c, current.flags);
}

static void trace_hud_state(void *scene) {
    if (scene == NULL || pre_fight_time_left == NULL ||
        pre_fight_time_left_frames == NULL) return;
    uint32_t tick = atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    if (tick % 15u != 0u) return;

    void *pre_fight = *(void **)((uint8_t *)scene + FIGHT_SCENE_PRE_FIGHT_OFFSET);
    if (pre_fight == NULL) return;
    void *viewer = *(void **)((uint8_t *)pre_fight + PRE_FIGHT_VIEWER_OFFSET);
    if (viewer == NULL) return;

    float left_life = read_life_bar_value(
        viewer, VIEWER_LEFT_MODEL_OFFSET, LIFE_BAR_VALUE_OFFSET);
    float left_hit = read_life_bar_value(
        viewer, VIEWER_LEFT_MODEL_OFFSET, LIFE_BAR_HIT_VALUE_OFFSET);
    float right_life = read_life_bar_value(
        viewer, VIEWER_RIGHT_MODEL_OFFSET, LIFE_BAR_VALUE_OFFSET);
    float right_hit = read_life_bar_value(
        viewer, VIEWER_RIGHT_MODEL_OFFSET, LIFE_BAR_HIT_VALUE_OFFSET);
    struct diagnostic_hud_state current = {
        .time_left = pre_fight_time_left(pre_fight, NULL),
        .time_left_frames = pre_fight_time_left_frames(pre_fight, NULL),
        .left_life_bits = float_bits(left_life),
        .left_hit_bits = float_bits(left_hit),
        .right_life_bits = float_bits(right_life),
        .right_hit_bits = float_bits(right_hit),
    };
    if (diagnostic_previous_hud_state_valid &&
        memcmp(&current, &diagnostic_previous_hud_state, sizeof(current)) == 0) return;

    diagnostic_previous_hud_state = current;
    diagnostic_previous_hud_state_valid = true;
    LOGI(
        "HUDSTATE tick=%u: time=%d frames=%d left=%.4g hit=%.4g right=%.4g hit=%.4g",
        tick, current.time_left, current.time_left_frames,
        left_life, left_hit, right_life, right_hit);
}
#endif

static void trace_selected_fighter_actions(void);

#include "sf2_lan_combat_probe.h"

#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
// ViewerInit receives independent no-perk profile clones so presentation can
// never materialize enchantments from the persistent save. PlayerLifeBar reads
// HP from those viewer profiles, while authoritative combat changes the two
// Fighter profiles. Mirror only normalized HP into the presentation clones;
// this preserves save isolation and leaves damage/result ownership untouched.
static void reset_viewer_life_bars_for_new_round(void) {
    void *pre_fight = (void *)atomic_load_explicit(
        &lan_active_pre_fight, memory_order_acquire);
    void *viewer = pre_fight == NULL ? NULL
        : *(void **)((uint8_t *)pre_fight + PRE_FIGHT_VIEWER_OFFSET);
    if (viewer == NULL) return;

    const uintptr_t model_offsets[2] = {
        VIEWER_LEFT_MODEL_OFFSET, VIEWER_RIGHT_MODEL_OFFSET
    };
    unsigned reset = 0;
    for (size_t side = 0; side < 2; side++) {
        void *screen_model = *(void **)((uint8_t *)viewer + model_offsets[side]);
        void *life_bar = screen_model == NULL ? NULL
            : *(void **)((uint8_t *)screen_model + SCREEN_MODEL_LIFE_BAR_OFFSET);
        if (life_bar == NULL) continue;
        *(float *)((uint8_t *)life_bar + LIFE_BAR_VALUE_OFFSET) = 1.0f;
        *(float *)((uint8_t *)life_bar + LIFE_BAR_HIT_VALUE_OFFSET) = 1.0f;
        reset++;
    }
    LOGI("COMBAT_HUD_ROUND_RESET epoch=%u bars=%u",
        combat_current_epoch(), reset);
}

static void sync_authoritative_health_to_viewer(void *fight) {
    if (fight == NULL || combat_health_get == NULL ||
        original_profile_health_set == NULL) return;
    uint32_t epoch = combat_current_epoch();
    uint32_t previous_epoch = atomic_exchange_explicit(
        &lan_viewer_health_epoch, epoch, memory_order_acq_rel);
    bool new_round = previous_epoch != UINT32_MAX && previous_epoch != epoch;
    if (previous_epoch != epoch) {
        for (size_t side = 0; side < 2; side++) {
            atomic_store_explicit(
                &lan_viewer_health_bits[side], UINT32_MAX, memory_order_release);
        }
    }
    void *fighters[2] = {
        *(void **)((uint8_t *)fight + FIGHT_PLAYER_OFFSET),
        *(void **)((uint8_t *)fight + FIGHT_OPPONENT_OFFSET),
    };
    for (size_t side = 0; side < 2; side++) {
        void *viewer_profile = (void *)atomic_load_explicit(
            &lan_viewer_profiles[side], memory_order_acquire);
        if (fighters[side] == NULL || viewer_profile == NULL) continue;
        float health = combat_health_get(fighters[side], NULL);
        if (!isfinite(health) || health < 0.0f || health > 1.0f) continue;
        uint32_t health_bits = float_bits(health);
        uint32_t previous = atomic_exchange_explicit(
            &lan_viewer_health_bits[side], health_bits, memory_order_acq_rel);
        if (previous == health_bits) continue;
        original_profile_health_set(viewer_profile, health, NULL);
        uint32_t log_index = atomic_fetch_add_explicit(
            &lan_viewer_health_log_count, 1, memory_order_relaxed);
        if (log_index < 24) {
            LOGI(
                "COMBAT_HUD_HP_SYNC player=%zu hp=%.9g viewerProfile=%p",
                side + 1, health, viewer_profile);
        }
    }
    // O setter do perfil propaga reducoes durante o round, mas PlayerLifeBar
    // conserva seus floats animados quando a vida aumenta de volta para 1.
    // No avanço de época, reinicie somente esses dois valores de apresentação.
    if (new_round) reset_viewer_life_bars_for_new_round();
}
#endif

#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION
static void reconcile_remote_model(void *fight) {
    void *fighters[2] = {NULL, NULL};
    Vector3Value targets[2];
    if (model_translate == NULL || !prepare_remote_fight_authority(fight, fighters, targets)) return;
    for (size_t i = 0; i < 2; i++) {
        Vector3Value current;
        if (!read_fighter_position(fighters[i], &current)) continue;
        void *model = *(void **)((uint8_t *)fighters[i] + FIGHTER_POSITION_MODEL_OFFSET);
        void *position = fighter_position_get(fighters[i], NULL);
        // MDLFPNCAJIK (0x32B7FD8) synchronously adds this vector to both
        // +0x38/+0x40 of every model node, then refreshes model bounds.
        // Its vector argument does not escape (verified ARM64 call path).
        struct { void *klass; void *monitor; float x, y, z; } delta;
        memcpy(&delta, position, 2 * sizeof(void *));
        delta.x = targets[i].x - current.x;
        delta.y = targets[i].y - current.y;
        delta.z = targets[i].z - current.z;
        if (!isfinite(delta.x) || !isfinite(delta.y) || !isfinite(delta.z) ||
            fabsf(delta.x) > 1000.0f || fabsf(delta.y) > 1000.0f || fabsf(delta.z) > 1000.0f) continue;
        model_translate(model, &delta, NULL);
    }
}
#endif

static void publish_local_pause(bool paused) {
    if (!atomic_load_explicit(&lan_fight_active, memory_order_acquire)) return;
    if (atomic_load_explicit(&lan_applying_remote_pause, memory_order_acquire)) return;
    bool previous = atomic_exchange_explicit(
        &lan_pause_effective, paused, memory_order_acq_rel);
    atomic_store_explicit(&lan_local_pause_state, paused, memory_order_release);
    if (previous == paused) return;
    uint32_t generation = atomic_fetch_add_explicit(
        &lan_local_pause_generation, 1, memory_order_acq_rel) + 1;
    if (generation == 0) {
        atomic_store_explicit(&lan_local_pause_generation, 1, memory_order_release);
        generation = 1;
    }
    LOGI("Pausa LAN local: generation=%u paused=%d.", generation, paused ? 1 : 0);
}

static void hooked_pre_fight_open_pause(void *pre_fight, const void *method) {
    original_pre_fight_open_pause(pre_fight, method);
    publish_local_pause(true);
}

static void hooked_pre_fight_close_pause(void *pre_fight, const void *method) {
    original_pre_fight_close_pause(pre_fight, method);
    publish_local_pause(false);
}

static void hooked_pause_screen_play_click(void *pause_screen, const void *method) {
    original_pause_screen_play_click(pause_screen, method);
    // OnPlayClick retoma o relogio, mas a tela criada por uma abertura remota
    // pode nao ter o callback local de fechamento encadeado. Fechar o PreFight
    // ativo explicitamente torna a operacao completa nos dois casos.
    void *pre_fight = (void *)atomic_load_explicit(
        &lan_active_pre_fight, memory_order_acquire);
    if (pre_fight != NULL && original_pre_fight_close_pause != NULL) {
        original_pre_fight_close_pause(pre_fight, NULL);
    }
    // A tela aberta por um pacote remoto fecha por PauseScreen.OnPlayClick e
    // nem sempre percorre PreFight.ClosePauseScreen. Publicar aqui permite que
    // qualquer jogador retome a luta para os dois lados. Se ClosePauseScreen
    // tambem executar, publish_local_pause elimina a transicao duplicada.
    publish_local_pause(false);
}

static void hooked_pause_screen_exit_click(void *pause_screen, const void *method) {
    if (!atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        original_pause_screen_exit_click(pause_screen, method);
        return;
    }

    // The native exit callback immediately tears down only this local arena.
    // In a LAN fight, convert it into a canonical forfeit first. Resume and
    // close the pause overlay so ApplicationController.Update can resolve the
    // result on Unity's main thread and both peers reach their result screen.
    bool already_requested = atomic_exchange_explicit(
        &lan_local_forfeit_requested, true, memory_order_acq_rel);
    LOGI("Desistencia LAN solicitada: role=%d duplicate=%d.",
        atomic_load_explicit(&lan_player_role, memory_order_acquire),
        already_requested ? 1 : 0);
    if (pause_screen != NULL && original_pause_screen_play_click != NULL) {
        hooked_pause_screen_play_click(pause_screen, NULL);
    }
}

static void apply_pending_remote_pause_to_pre_fight(void *pre_fight) {
    uint32_t generation = atomic_load_explicit(
        &lan_remote_pause_generation, memory_order_acquire);
    uint32_t applied = atomic_load_explicit(
        &lan_remote_pause_applied_generation, memory_order_acquire);
    if (generation == 0 || generation == applied || pre_fight == NULL) return;
    if (original_pre_fight_open_pause == NULL ||
        original_pre_fight_close_pause == NULL) return;

    bool paused = atomic_load_explicit(&lan_remote_pause_state, memory_order_acquire);
    // O estado efetivo ja e atualizado na recepcao para que RESUME consiga
    // liberar o FixedUpdate que aplicara esta transicao na thread Unity.
    // Ainda executamos Open/Close uma vez por geracao para manter a UI igual.
    atomic_store_explicit(&lan_applying_remote_pause, true, memory_order_release);
    if (paused) {
        original_pre_fight_open_pause(pre_fight, NULL);
    } else {
        // ClosePauseScreen remove a interface e restaura o time scale, mas nao
        // executa toda a logica de retomada de PauseScreen.OnPlayClick. O
        // PauseScreen ativo fica em PreFight+0x90 (confirmado no ARM64 de
        // Open/ClosePauseScreen); executar ambos evita tanto o relogio parado
        // sem overlay quanto o overlay preso sobre uma luta em movimento.
        void *pause_screen = *(void **)((uint8_t *)pre_fight + 0x90u);
        if (pause_screen != NULL && original_pause_screen_play_click != NULL) {
            original_pause_screen_play_click(pause_screen, NULL);
        }
        original_pre_fight_close_pause(pre_fight, NULL);
    }
    atomic_store_explicit(&lan_applying_remote_pause, false, memory_order_release);
    atomic_store_explicit(&lan_pause_effective, paused, memory_order_release);
    atomic_store_explicit(
        &lan_remote_pause_applied_generation, generation, memory_order_release);
    LOGI("Pausa LAN remota aplicada: generation=%u paused=%d.",
        generation, paused ? 1 : 0);
}

static void apply_pending_remote_pause(void *scene) {
    if (scene == NULL) return;
    void *pre_fight = *(void **)((uint8_t *)scene + FIGHT_SCENE_PRE_FIGHT_OFFSET);
    apply_pending_remote_pause_to_pre_fight(pre_fight);
}

static void hooked_pre_fight_render(void *pre_fight, const void *method) {
    // Render continua sendo chamado com a simulacao congelada. Consumir a
    // retomada aqui impede que ela dependa de FightScene.FixedUpdate.
    apply_pending_remote_pause_to_pre_fight(pre_fight);
    original_pre_fight_render(pre_fight, method);
}

static void hooked_application_controller_update(
    void *application_controller,
    const void *method
) {
    original_application_controller_update(application_controller, method);
    if (!atomic_load_explicit(&lan_fight_active, memory_order_acquire)) return;

    // ApplicationController e permanente e continua recebendo Update mesmo
    // quando a tela de pausa interrompe FixedUpdate e PreFight.Render. A UI
    // remota precisa ser aberta/fechada na thread principal do Unity; portanto
    // este e o ponto global seguro para consumir inclusive RESUME remoto.
    void *pre_fight = (void *)atomic_load_explicit(
        &lan_active_pre_fight, memory_order_acquire);
    apply_pending_remote_pause_to_pre_fight(pre_fight);
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    void *fight = (void *)atomic_load_explicit(
        &lan_active_fight, memory_order_acquire);
    combat_apply_pending_local_forfeit(fight);
#endif
}

static void hooked_fight_scene_fixed_update(void *self, const void *method) {
    void *fight = self == NULL ? NULL
        : *(void **)((uint8_t *)self + FIGHT_SCENE_FIGHT_OFFSET);
    bool lan_active = fight != NULL && atomic_load_explicit(
        &lan_fight_active, memory_order_acquire);
    if (lan_active) {
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
        // Terminal delivery must progress even while simulation pacing holds.
        // Otherwise a peer waiting for the defeated owner's clock can never
        // consume that owner's KO and release the hold.
        combat_sync_step(fight);
        sync_authoritative_health_to_viewer(fight);
#endif
        // A aplicacao ocorre na thread Unity antes de qualquer bloqueio da
        // simulacao. Assim, um pacote de retomada ainda fecha a tela de pausa
        // enquanto a luta esta congelada.
        apply_pending_remote_pause(self);
        if (atomic_load_explicit(&lan_pause_effective, memory_order_acquire)) return;
        if (should_hold_lan_fight()) return;
        if (!atomic_load_explicit(
            &fight_start_method_invoked, memory_order_acquire)) {
            hooked_fight_scene_start_fight(self, NULL);
        }
        // Mantem o fluxo estavel: snapshot e entrada antes da simulacao.
        // A build padrao corrige no root-copy; o experimento desloca o modelo
        // inteiro depois da simulacao. Nenhum deles altera a entrada local.
        sample_local_fight_state(self);
        if (lan_gameplay_actions_active()) inject_remote_input(fight);
        apply_received_lan_action();
    }

    original_fight_scene_fixed_update(self, method);
#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION
    if (lan_active && lan_gameplay_actions_active()) reconcile_remote_model(fight);
#endif
    if (lan_active) trace_selected_fighter_actions();
#if defined(SF2LAN_TRACE_COMBAT) || defined(SF2LAN_EXPERIMENT_HEALTH_AUTHORITY)
    if (lan_active) combat_sync_step(fight);
#ifdef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
    if (lan_active) sync_authoritative_health_to_viewer(fight);
#endif
    if (lan_active) trace_combat_health(fight);
#endif
#ifdef SF2LAN_TRACE_ACTION_PHASE
    if (lan_active) trace_lan_action_phase();
#endif
}

static void hooked_fight_fixed_update(void *fight, const void *method) {
    // Mantem chamadas diretas externas intactas. A cena LAN usa explicitamente
    // o trampoline acima para poder executar trabalho depois da simulacao.
    original_fight_fixed_update(fight, method);
}

// FOEDLNHCMNF.ICGMKPFLAKM (0x347E334) clears +0x88 and installs the
// selected action at +0x158 (store at 0x347E608), before preparing its frames.
// Read only: observing transitions must not alter the validated control path.
static void trace_selected_fighter_actions(void) {
    static void *previous_fighters[2];
    static void *previous_actions[2];
    static uint32_t sequences[2];
    void *fighters[2] = {
        (void *)atomic_load_explicit(&lan_local_fighter, memory_order_acquire),
        (void *)atomic_load_explicit(&lan_remote_fighter, memory_order_acquire)
    };
    for (int side = 0; side < 2; ++side) {
        void *fighter = fighters[side];
        if (fighter == NULL) continue;
        if (previous_fighters[side] != fighter) {
            previous_fighters[side] = fighter;
            previous_actions[side] = NULL;
            sequences[side] = 0;
        }
        void *controller = *(void **)((uint8_t *)fighter + 0x290u);
        if (controller == NULL) continue;
        void *action = *(void **)((uint8_t *)controller + 0x158u);
        if (action == previous_actions[side]) continue;
        previous_actions[side] = action;
        char name[128] = "<none>", animation[128] = "<none>";
        if (action != NULL) {
            managed_string_to_ascii(*(void **)((uint8_t *)action + 0x68u), name, sizeof(name));
            managed_string_to_ascii(*(void **)((uint8_t *)action + 0x70u), animation, sizeof(animation));
        }
        LOGI("LAN action selected: role=%d player=%d seq=%u tick=%u name=%s animation=%s.",
            atomic_load_explicit(&lan_player_role, memory_order_acquire), side + 1,
            ++sequences[side], atomic_load_explicit(&fight_state_tick, memory_order_acquire),
            name, animation);
    }
}

static void hooked_fight_simulation_step(void *fight, const void *method) {
    original_fight_simulation_step(fight, method);

    if (fight != NULL && atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
#if SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
        trace_all_fighter_floats(fight);
        trace_fight_scalars(fight);
#endif
    }
}

static uint32_t key_to_button(int32_t key) {
    // Layout Xbox usado pelo PVP: X=soco, A=chute, B=distancia, Y=magia.
    switch (key) {
        case 2: return BUTTON_PUNCH;  // X
        case 0: return BUTTON_KICK;   // A
        case 1: return BUTTON_RANGED; // B
        case 3: return BUTTON_MAGIC;  // Y
        case 18:                     // L1
        case 19: return BUTTON_BOSS;  // R1
        case 22: return BUTTON_PAUSE; // Start
        default: return 0;
    }
}

static float remote_axis_value(int32_t axis) {
    switch (axis) {
        case 0: // LeftStickX
        case 4: // DPadX
            return bits_float(atomic_load_explicit(&horizontal_bits, memory_order_relaxed));
        case 1: // LeftStickY
        case 5: // DPadY
            return bits_float(atomic_load_explicit(&vertical_bits, memory_order_relaxed));
        default:
            return 0.0f;
    }
}

static uint32_t axis_mask(int32_t axis) {
    return axis >= 0 && axis < 8 ? (1u << axis) : 0;
}

static bool consume_latch(_Atomic uint32_t *latch, uint32_t mask) {
    if (!mask) return false;
    uint32_t previous = atomic_fetch_and_explicit(latch, ~mask, memory_order_acq_rel);
    return (previous & mask) != 0;
}

static void capture_local_button(int32_t key, bool pressed) {
    uint32_t mask = key_to_button(key);
    if (!mask) return;
    if (pressed) {
        atomic_fetch_or_explicit(&local_buttons, mask, memory_order_relaxed);
    } else {
        atomic_fetch_and_explicit(&local_buttons, ~mask, memory_order_relaxed);
    }
}

static void capture_local_axis(int32_t axis, float value) {
    _Atomic uint32_t *destination = NULL;
    switch (axis) {
        case 0: destination = &local_left_x_bits; break;
        case 1: destination = &local_left_y_bits; break;
        case 4: destination = &local_dpad_x_bits; break;
        case 5: destination = &local_dpad_y_bits; break;
        default: return;
    }
    atomic_store_explicit(destination, float_bits(value), memory_order_relaxed);
}

static float strongest_axis(float primary, float secondary) {
    float primary_magnitude = primary < 0.0f ? -primary : primary;
    float secondary_magnitude = secondary < 0.0f ? -secondary : secondary;
    return primary_magnitude >= secondary_magnitude ? primary : secondary;
}

static bool hooked_get_key(void *self, int32_t index, int32_t key, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        bool result = original_get_key(self, index, key, method);
        if (index == PLAYER_ONE_INDEX) capture_local_button(key, result);
        return result;
    }
    log_player_two_input_once();
    uint32_t mask = key_to_button(key);
    return input_is_fresh() && mask && (atomic_load_explicit(&buttons, memory_order_relaxed) & mask);
}

static bool hooked_get_key_down(void *self, int32_t index, int32_t key, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        bool result = original_get_key_down(self, index, key, method);
        if (index == PLAYER_ONE_INDEX && result) capture_local_button(key, true);
        return result;
    }
    log_player_two_input_once();
    return input_is_fresh() && consume_latch(&key_down_latch, key_to_button(key));
}

static bool hooked_get_key_up(void *self, int32_t index, int32_t key, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        bool result = original_get_key_up(self, index, key, method);
        if (index == PLAYER_ONE_INDEX && result) capture_local_button(key, false);
        return result;
    }
    log_player_two_input_once();
    return consume_latch(&key_up_latch, key_to_button(key));
}

static float hooked_get_axis_value(void *self, int32_t index, int32_t axis, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        float result = original_get_axis_value(self, index, axis, method);
        if (index == PLAYER_ONE_INDEX) capture_local_axis(axis, result);
        return result;
    }
    log_player_two_input_once();
    return input_is_fresh() ? remote_axis_value(axis) : 0.0f;
}

static bool hooked_get_axis(void *self, int32_t index, int32_t axis, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        return original_get_axis(self, index, axis, method);
    }
    log_player_two_input_once();
    float value = input_is_fresh() ? remote_axis_value(axis) : 0.0f;
    return value >= AXIS_THRESHOLD || value <= -AXIS_THRESHOLD;
}

static bool hooked_get_axis_down(void *self, int32_t index, int32_t axis, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        return original_get_axis_down(self, index, axis, method);
    }
    log_player_two_input_once();
    return input_is_fresh() && consume_latch(&axis_down_latch, axis_mask(axis));
}

static bool hooked_get_axis_up(void *self, int32_t index, int32_t axis, const void *method) {
    if (index != PLAYER_TWO_INDEX || !atomic_load_explicit(
        &lan_fight_active, memory_order_acquire)) {
        return original_get_axis_up(self, index, axis, method);
    }
    log_player_two_input_once();
    return consume_latch(&axis_up_latch, axis_mask(axis));
}

struct library_location {
    uintptr_t base;
    uintptr_t end;
};

static int find_il2cpp(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size;
    if (!info->dlpi_name || !strstr(info->dlpi_name, "libil2cpp.so")) return 0;
    struct library_location *location = data;
    location->base = (uintptr_t)info->dlpi_addr;
    location->end = location->base;
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; i++) {
        const ElfW(Phdr) *header = &info->dlpi_phdr[i];
        if (header->p_type == PT_LOAD) {
            uintptr_t segment_end = location->base + header->p_vaddr + header->p_memsz;
            if (segment_end > location->end) location->end = segment_end;
        }
    }
    return 1;
}

static void write_absolute_jump(uint8_t *destination, const void *target) {
    const uint32_t ldr_x16_literal_8 = 0x58000050u;
    const uint32_t br_x16 = 0xD61F0200u;
    memcpy(destination, &ldr_x16_literal_8, sizeof(ldr_x16_literal_8));
    memcpy(destination + 4, &br_x16, sizeof(br_x16));
    uintptr_t address = (uintptr_t)target;
    memcpy(destination + 8, &address, sizeof(address));
}

static bool branch_reachable(uintptr_t from, uintptr_t to) {
    intptr_t distance = (intptr_t)to - (intptr_t)from;
    return (distance & 3) == 0 && distance >= -0x08000000 && distance < 0x08000000;
}

static uint32_t encode_branch(uintptr_t from, uintptr_t to) {
    intptr_t words = ((intptr_t)to - (intptr_t)from) >> 2;
    return 0x14000000u | ((uint32_t)words & 0x03ffffffu);
}

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

#define HOOK_SLOT_SIZE 64u
#define HOOK_PAGE_POOL_MAX 16u

struct hook_page_entry {
    uint8_t *base;
    size_t used;
    size_t size;
};

static struct hook_page_entry hook_page_pool[HOOK_PAGE_POOL_MAX];
static size_t hook_page_pool_count;

static uint8_t *allocate_hook_slot(uintptr_t target) {
    for (size_t i = 0; i < hook_page_pool_count; i++) {
        struct hook_page_entry *entry = &hook_page_pool[i];
        if (entry->used + HOOK_SLOT_SIZE <= entry->size &&
            branch_reachable(target, (uintptr_t)(entry->base + entry->used))) {
            uint8_t *slot = entry->base + entry->used;
            entry->used += HOOK_SLOT_SIZE;
            return slot;
        }
    }
    if (hook_page_pool_count >= HOOK_PAGE_POOL_MAX) return NULL;

    long page_size_value = sysconf(_SC_PAGESIZE);
    if (page_size_value <= 0) return NULL;
    size_t page_size = (size_t)page_size_value;
    uintptr_t page_mask = (uintptr_t)page_size - 1u;
    uintptr_t aligned_target = target & ~page_mask;
    void *memory = MAP_FAILED;

    // A branch ARM64 de 26 bits alcanca +/-128 MiB. MAP_FIXED_NOREPLACE
    // garante que o Android nao transforme a sugestao em uma pagina distante.
    // Saltos de 1 MiB encontram rapidamente os vazios entre segmentos ELF.
    const uintptr_t max_offset = 0x07800000u;
    for (uintptr_t offset = 0x00100000u;
         offset <= max_offset && memory == MAP_FAILED;
         offset += 0x00100000u) {
        const uintptr_t candidates[2] = {
            aligned_target + offset,
            aligned_target > offset ? aligned_target - offset : 0u,
        };
        for (size_t side = 0; side < 2; side++) {
            if (candidates[side] == 0u) continue;
            void *candidate = mmap(
                (void *)candidates[side], page_size,
                PROT_READ | PROT_WRITE | PROT_EXEC,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
            if (candidate != MAP_FAILED) {
                if (branch_reachable(target, (uintptr_t)candidate)) {
                    memory = candidate;
                    break;
                }
                munmap(candidate, page_size);
            }
        }
    }

    // Fallback para kernels sem MAP_FIXED_NOREPLACE: aceite mmap por hint
    // somente quando o endereco realmente retornado estiver no alcance.
    if (memory == MAP_FAILED) {
        for (uintptr_t offset = 0x01000000u;
             offset <= max_offset && memory == MAP_FAILED;
             offset += 0x01000000u) {
            void *candidate = mmap(
                (void *)(aligned_target + offset), page_size,
                PROT_READ | PROT_WRITE | PROT_EXEC,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (candidate == MAP_FAILED) continue;
            if (branch_reachable(target, (uintptr_t)candidate)) memory = candidate;
            else munmap(candidate, page_size);
        }
    }
    if (memory == MAP_FAILED) return NULL;

    struct hook_page_entry *entry = &hook_page_pool[hook_page_pool_count++];
    entry->base = memory;
    entry->used = HOOK_SLOT_SIZE;
    entry->size = page_size;
    LOGI("Pagina de trampolins ARM64 #%zu: alvo=%p pagina=%p.",
        hook_page_pool_count, (void *)target, memory);
    return entry->base;
}

static bool install_one(
    uintptr_t target,
    const void *replacement,
    uint8_t *slot,
    void **original
) {
    uint8_t *stub = slot;
    uint8_t *trampoline = slot + 16;
    const void *branch_target = replacement;
    if (!branch_reachable(target, (uintptr_t)replacement)) {
        write_absolute_jump(stub, replacement);
        branch_target = stub;
    }
    if (!branch_reachable(target, (uintptr_t)branch_target)) {
        LOGE("Nao foi possivel posicionar o stub perto do RVA 0x%lx.", (unsigned long)target);
        return false;
    }

    memcpy(trampoline, (const void *)target, 4);
    // instrucao original + padding + salto absoluto para target+4
    uint32_t ldr_x16_literal_12 = 0x58000070u;
    uint32_t br_x16 = 0xD61F0200u;
    uint32_t nop = 0xD503201Fu;
    memcpy(trampoline + 4, &ldr_x16_literal_12, 4);
    memcpy(trampoline + 8, &br_x16, 4);
    memcpy(trampoline + 12, &nop, 4);
    uintptr_t continuation = target + 4;
    memcpy(trampoline + 16, &continuation, sizeof(continuation));
    *original = trampoline;
    __builtin___clear_cache((char *)slot, (char *)(slot + HOOK_SLOT_SIZE));

    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t page = target & ~((uintptr_t)page_size - 1);
    if (mprotect((void *)page, (size_t)page_size, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) return false;
    uint32_t branch = encode_branch(target, (uintptr_t)branch_target);
    memcpy((void *)target, &branch, sizeof(branch));
    __builtin___clear_cache((char *)target, (char *)(target + 4));
    mprotect((void *)page, (size_t)page_size, PROT_READ | PROT_EXEC);
    return true;
}

JNIEXPORT jboolean JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeInstall(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    if (atomic_load_explicit(&hook_installed, memory_order_acquire)) return JNI_TRUE;
    if (atomic_load_explicit(&hook_failed, memory_order_acquire)) return JNI_FALSE;

    struct library_location location = {0};
    dl_iterate_phdr(find_il2cpp, &location);
    if (!location.base) return JNI_FALSE;
    il2cpp_image_base = location.base;
    marker_component_game_object = (void *(*)(void *, const void *))(location.base + 0x3B7C5F8u);
    marker_game_object_active = (void (*)(void *, bool, const void *))(location.base + 0x3B7F8E4u);
    marker_sprite_get = (void *(*)(void *, const void *))(location.base + 0x3B8A048u);
    marker_sprite_set = (void (*)(void *, void *, const void *))(location.base + 0x3B8A084u);

#if SF2_LAN_DIAGNOSTIC_TRACE_ALL_FLOATS
    const uintptr_t diagnostic_fighter_float_rvas[] = {
        0x3397400u, 0x339A6ECu, 0x339B510u, 0x339CED4u,
        0x339D8C4u, 0x339FE98u, 0x339A9B0u, 0x33A1BF8u,
        0x33A1C84u, 0x33A5408u, 0x33A5B8Cu, 0x33A67C4u,
        0x33A6C90u, 0x33A6D0Cu, 0x33A8134u, 0x33A8A7Cu,
    };
    for (size_t i = 0; i < DIAGNOSTIC_FIGHTER_FLOAT_COUNT; i++) {
        diagnostic_fighter_float_readers[i] = (FighterFloatMethod)(
            location.base + diagnostic_fighter_float_rvas[i]);
    }
#endif
    pre_fight_time_passed_frames = (IntInstanceMethod)(
        location.base + RVA_PRE_FIGHT_TIME_PASSED_FRAMES);
    pre_fight_time_total_frames = (IntInstanceMethod)(
        location.base + RVA_PRE_FIGHT_TIME_TOTAL_FRAMES);
    pre_fight_time_left = (IntInstanceMethod)(
        location.base + RVA_PRE_FIGHT_TIME_LEFT);
    pre_fight_time_left_frames = (IntInstanceMethod)(
        location.base + RVA_PRE_FIGHT_TIME_LEFT_FRAMES);
    fighter_damage_get = (FighterFloatMethod)(
        location.base + RVA_FIGHTER_DAMAGE_GET);
#if defined(SF2LAN_TRACE_COMBAT) || defined(SF2LAN_EXPERIMENT_HEALTH_AUTHORITY)
    combat_health_get = (FighterFloatMethod)(location.base + 0x339A6ECu);
#endif
    fighter_damage_set = (FighterSetFloatMethod)(
        location.base + RVA_FIGHTER_DAMAGE_SET);
    fighter_resolve_result = (InstanceMethod)(
        location.base + RVA_FIGHTER_RESOLVE_RESULT);
    fighter_rounds_lost_get = (IntInstanceMethod)(
        location.base + RVA_FIGHTER_ROUNDS_LOST_GET);
    fighter_position_get = (ObjectGetterMethod)(
        location.base + RVA_FIGHTER_POSITION_GET);
#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION
    model_translate = (NodePositionCopyMethod)(location.base + 0x32B7FD8u);
#endif
    fighter_position_set = (VectorSetMethod)(
        location.base + RVA_VECTOR3_POSITION_SET);
    ai_planner_initialize = (ConfigProfileMethod)(
        location.base + RVA_AI_PLANNER_INITIALIZE);
    ai_planner_cancel = (InstanceMethod)(
        location.base + RVA_AI_PLANNER_CANCEL);

    gamepad_controller_current =
        (GetCurrentMethod)(location.base + RVA_GAMEPAD_CONTROLLER_CURRENT);
    set_gamepad_dual_mode =
        (SetBoolMethod)(location.base + RVA_SET_GAMEPAD_DUAL_MODE);
    il2cpp_object_new = (ObjectNewMethod)dlsym(RTLD_DEFAULT, "il2cpp_object_new");
    if (il2cpp_object_new == NULL) {
        il2cpp_object_new = (ObjectNewMethod)(location.base + RVA_IL2CPP_OBJECT_NEW);
    }
    il2cpp_object_get_size = (ObjectGetSizeMethod)dlsym(
        RTLD_DEFAULT, "il2cpp_object_get_size");
    if (il2cpp_object_get_size == NULL) {
        il2cpp_object_get_size = (ObjectGetSizeMethod)(
            location.base + RVA_IL2CPP_OBJECT_GET_SIZE);
    }
    il2cpp_string_new = (StringNewMethod)dlsym(RTLD_DEFAULT, "il2cpp_string_new");
    if (il2cpp_string_new == NULL) {
        il2cpp_string_new = (StringNewMethod)(location.base + RVA_IL2CPP_STRING_NEW);
    }
    il2cpp_domain_get = (DomainGetMethod)dlsym(RTLD_DEFAULT, "il2cpp_domain_get");
    il2cpp_domain_get_assemblies = (DomainGetAssembliesMethod)dlsym(
        RTLD_DEFAULT, "il2cpp_domain_get_assemblies");
    il2cpp_assembly_get_image = (AssemblyGetImageMethod)dlsym(
        RTLD_DEFAULT, "il2cpp_assembly_get_image");
    il2cpp_class_from_name = (ClassFromNameMethod)dlsym(
        RTLD_DEFAULT, "il2cpp_class_from_name");
    if (il2cpp_domain_get == NULL) {
        il2cpp_domain_get = (DomainGetMethod)(location.base + RVA_IL2CPP_DOMAIN_GET);
    }
    if (il2cpp_domain_get_assemblies == NULL) {
        il2cpp_domain_get_assemblies = (DomainGetAssembliesMethod)(
            location.base + RVA_IL2CPP_DOMAIN_GET_ASSEMBLIES);
    }
    if (il2cpp_assembly_get_image == NULL) {
        il2cpp_assembly_get_image = (AssemblyGetImageMethod)(
            location.base + RVA_IL2CPP_ASSEMBLY_GET_IMAGE);
    }
    if (il2cpp_class_from_name == NULL) {
        il2cpp_class_from_name = (ClassFromNameMethod)(
            location.base + RVA_IL2CPP_CLASS_FROM_NAME);
    }
    touch_input_ctor = (TouchInputCtorMethod)(location.base + RVA_TOUCH_INPUT_CTOR);
    animation_current_frame = (int32_t (*)(void *, const void *))(location.base + 0x347EABCu);
    fight_config_manager_current = (GetSingletonMethod)(
        location.base + RVA_FIGHT_CONFIG_MANAGER_CURRENT);
    fight_config_by_name = (GetFightConfigByNameMethod)(
        location.base + RVA_FIGHT_CONFIG_BY_NAME);
    scene_manager_current = (GetSingletonMethod)(
        location.base + RVA_SCENE_MANAGER_CURRENT);
    scene_manager_open = (SceneManagerOpenMethod)(
        location.base + RVA_SCENE_MANAGER_OPEN);
    fight_flow_launch = (FightFlowLaunchMethod)(
        location.base + RVA_FIGHT_FLOW_LAUNCH);
    fight_config_clear_player = (ConfigInstanceMethod)(
        location.base + RVA_FIGHT_CONFIG_CLEAR_PLAYER);
    fight_config_set_player = (ConfigProfileMethod)(
        location.base + RVA_FIGHT_CONFIG_SET_PLAYER);
    fight_config_clear_opponent = (ConfigInstanceMethod)(
        location.base + RVA_FIGHT_CONFIG_CLEAR_OPPONENT);
    fight_config_set_opponent = (ConfigProfileMethod)(
        location.base + RVA_FIGHT_CONFIG_SET_OPPONENT);
    player_profile_copy_ctor = (ProfileCopyCtorMethod)(
        location.base + RVA_PLAYER_PROFILE_COPY_CTOR);
    player_profile_set_item = (ProfileSetItemMethod)(
        location.base + RVA_PLAYER_PROFILE_SET_ITEM);
    player_profile_rebuild_model_resources = (InstanceMethod)(
        location.base + RVA_PLAYER_PROFILE_REBUILD_MODEL_RESOURCES);
    item_by_name = (ItemByNameMethod)(location.base + RVA_ITEM_BY_NAME);
    item_manager_current = (GetSingletonMethod)(
        location.base + RVA_ITEM_MANAGER_CURRENT);
    item_manager_by_name = (ItemManagerByNameMethod)(
        location.base + RVA_ITEM_MANAGER_BY_NAME);
    il2cpp_gc_wbarrier_set_field = (GcWbarrierSetFieldMethod)dlsym(
        RTLD_DEFAULT, "il2cpp_gc_wbarrier_set_field");
    if (il2cpp_object_new == NULL || il2cpp_string_new == NULL || il2cpp_domain_get == NULL ||
        il2cpp_domain_get_assemblies == NULL || il2cpp_assembly_get_image == NULL ||
        il2cpp_class_from_name == NULL) {
        LOGE("Nao foi possivel resolver as APIs publicas de objetos e classes IL2CPP.");
        atomic_store_explicit(&hook_failed, true, memory_order_release);
        return JNI_FALSE;
    }

    struct hook_spec {
        uintptr_t rva;
        const void *replacement;
        void **original;
    } hooks[] = {
        {RVA_BACKGROUND_RENDER, hooked_background_render, (void **)&original_background_render},
        {RVA_GROUND_MARKER_RENDER, hooked_ground_marker_render, (void **)&original_ground_marker_render},
        {RVA_SCREEN_MODEL_RENDER, hooked_screen_model_render,
            (void **)&original_screen_model_render},
        {RVA_COMBO_CREATE_CRITICAL, hooked_combo_create_critical,
            (void **)&original_combo_create_critical},
        {RVA_COMBO_CREATE_SHOCK, hooked_combo_create_shock,
            (void **)&original_combo_create_shock},
        {RVA_COMBO_CREATE_HEAD, hooked_combo_create_head,
            (void **)&original_combo_create_head},
        {RVA_COMBO_CREATE_COMBO, hooked_combo_create_combo,
            (void **)&original_combo_create_combo},
        {RVA_GET_AXIS_UP, hooked_get_axis_up, (void **)&original_get_axis_up},
        {RVA_GET_AXIS_DOWN, hooked_get_axis_down, (void **)&original_get_axis_down},
        {RVA_GET_KEY, hooked_get_key, (void **)&original_get_key},
        {RVA_GET_KEY_UP, hooked_get_key_up, (void **)&original_get_key_up},
        {RVA_GET_AXIS_VALUE, hooked_get_axis_value, (void **)&original_get_axis_value},
        {RVA_GET_KEY_DOWN, hooked_get_key_down, (void **)&original_get_key_down},
        {RVA_GET_AXIS, hooked_get_axis, (void **)&original_get_axis},
        {RVA_FIGHT_SCENE_CREATE_FIGHT, hooked_fight_scene_create_fight,
            (void **)&original_fight_scene_create_fight},
        {RVA_FIGHT_SCENE_START_FIGHT, hooked_fight_scene_start_fight,
            (void **)&original_fight_scene_start_fight},
        {RVA_FIGHT_SCENE_FIXED_UPDATE, hooked_fight_scene_fixed_update,
            (void **)&original_fight_scene_fixed_update},
        {RVA_FIGHT_FIXED_UPDATE, hooked_fight_fixed_update,
            (void **)&original_fight_fixed_update},
        {RVA_FIGHT_SIMULATION_STEP, hooked_fight_simulation_step,
            (void **)&original_fight_simulation_step},
        {RVA_DOJO_SCENE_FIXED_UPDATE, hooked_dojo_scene_fixed_update,
            (void **)&original_dojo_scene_fixed_update},
        {0x35212C0u, hooked_map_scene_update, (void **)&original_map_scene_update},
        {0x352314Cu, hooked_map_scene_activate, (void **)&original_map_scene_activate},
        {RVA_REGISTER_INPUT_BINDING, hooked_register_input_binding,
            (void **)&original_register_input_binding},
        {RVA_RESOLVE_INPUT_FIGHTER, hooked_resolve_input_fighter,
            (void **)&original_resolve_input_fighter},
        {RVA_FIGHTER_AI_ANIMATION_EVENT, hooked_fighter_ai_animation_event,
            (void **)&original_fighter_ai_animation_event},
        {0x1E4B248u, hooked_arena_config_resolve,
            (void **)&original_config_resolve},
        {0x3192AB4u, hooked_arena_action_buttons_init,
            (void **)&original_action_buttons_init},
        {0x3572818u, hooked_arena_stick_start,
            (void **)&original_stick_start},
        {RVA_AI_PLANNER_SELECT_ACTION, hooked_ai_planner_select_action,
            (void **)&original_ai_planner_select_action},
        {RVA_FIGHT_CONFIG_EQUIPMENT_RULE_GET,
            hooked_fight_config_equipment_rule_get,
            (void **)&original_fight_config_equipment_rule_get},
        {RVA_RANDOM_FIGHTER_PROFILE_CREATE,
            hooked_random_fighter_profile_create,
            (void **)&original_random_fighter_profile_create},
        {RVA_CREATE_FIGHT_PROFILES,
            hooked_create_fight_profiles,
            (void **)&original_create_fight_profiles},
        {RVA_PLAYER_PROFILE_ITEM_BY_SLOT,
            hooked_player_profile_item_by_slot,
            (void **)&original_player_profile_item_by_slot},
        {RVA_PLAYER_PROFILE_ITEM_GET,
            hooked_player_profile_item_get,
            (void **)&original_player_profile_item_get},
        {RVA_PLAYER_PROFILE_SET_ITEM,
            hooked_player_profile_set_item,
            (void **)&player_profile_set_item},
        {RVA_FIGHTER_APPLY_CONFIG_ITEM,
            hooked_fighter_apply_config_item,
            (void **)&original_fighter_apply_config_item},
        {RVA_FIGHTER_APPLY_EQUIPMENT_ITEM,
            hooked_fighter_apply_equipment_item,
            (void **)&original_fighter_apply_equipment_item},
        {RVA_FIGHTER_CTOR, hooked_fighter_ctor,
            (void **)&original_fighter_ctor},
        {RVA_ANIMATION_SELECT_ACTION, hooked_select_animation,
            (void **)&original_select_animation},
        {RVA_FIGHTER_BUILD_MODEL, hooked_fighter_build_model,
            (void **)&original_fighter_build_model},
        {RVA_PRE_FIGHT_VIEWER_INIT, hooked_pre_fight_viewer_init,
            (void **)&original_pre_fight_viewer_init},
        {RVA_PRE_FIGHT_CREATE_VS, hooked_pre_fight_create_vs,
            (void **)&original_pre_fight_create_vs},
        {RVA_PRE_FIGHT_OPEN_PAUSE, hooked_pre_fight_open_pause,
            (void **)&original_pre_fight_open_pause},
        {RVA_PRE_FIGHT_RENDER, hooked_pre_fight_render,
            (void **)&original_pre_fight_render},
        {RVA_PRE_FIGHT_CLOSE_PAUSE, hooked_pre_fight_close_pause,
            (void **)&original_pre_fight_close_pause},
        {RVA_PAUSE_SCREEN_EXIT_CLICK, hooked_pause_screen_exit_click,
            (void **)&original_pause_screen_exit_click},
        {RVA_PAUSE_SCREEN_PLAY_CLICK, hooked_pause_screen_play_click,
            (void **)&original_pause_screen_play_click},
        {RVA_APPLICATION_CONTROLLER_UPDATE, hooked_application_controller_update,
            (void **)&original_application_controller_update},
        {RVA_NODE_POSITION_COPY, hooked_node_position_copy,
            (void **)&original_node_position_copy},
        {RVA_XML_ATTRIBUTE_SET_VALUE,
            hooked_xml_attribute_set_value,
            (void **)&original_xml_attribute_set_value},
        {0x34E80B8u, hooked_combat_match_finish,
            (void **)&original_combat_match_finish},
        {0x33BAAD4u, hooked_arena_settlement,
            (void **)&original_arena_settlement},
        {0x34F4B5Cu, hooked_combat_result_ready,
            (void **)&original_combat_result_ready},
#ifndef SF2LAN_EXPERIMENT_HEALTH_AUTHORITY
        {RVA_FIGHTER_APPLY_DAMAGE, hooked_fighter_apply_damage,
            (void **)&original_fighter_apply_damage},
#endif
#if defined(SF2LAN_TRACE_COMBAT) || defined(SF2LAN_EXPERIMENT_HEALTH_AUTHORITY)
        {0x3168B04u, hooked_profile_health_set,
            (void **)&original_profile_health_set},
        {0x34EBBF4u, hooked_combat_stage_set,
            (void **)&original_combat_stage_set},
        {0x34EDC50u, hooked_combat_round_finish,
            (void **)&original_combat_round_finish},
        {0x31E4A90u, hooked_combat_result_open,
            (void **)&original_combat_result_open},
#endif
        {RVA_FIGHT_INPUT_PRESS, hooked_fight_input_deactivate,
            (void **)&original_fight_input_deactivate},
        {RVA_FIGHT_INPUT_RELEASE, hooked_fight_input_activate,
            (void **)&original_fight_input_activate},
        {RVA_FIGHTER_INPUT_CONTROLLER_ACTIVATE,
            hooked_fighter_input_controller_activate,
            (void **)&original_fighter_input_controller_activate},
        {RVA_FIGHTER_ACCEPTS_HUMAN_INPUT, hooked_fighter_accepts_human_input,
            (void **)&original_fighter_accepts_human_input},
        {RVA_FIGHTER_ACTION_EVENT, hooked_fighter_action_event,
            (void **)&original_fighter_action_event},
    };
    const size_t count = sizeof(hooks) / sizeof(hooks[0]);
    for (size_t i = 0; i < count; i++) {
        uintptr_t target = location.base + hooks[i].rva;
        uint8_t *slot = allocate_hook_slot(target);
        if (slot == NULL) {
            LOGE("Sem pagina de trampolim no alcance do hook %zu (RVA 0x%lx).",
                i, (unsigned long)hooks[i].rva);
            atomic_store_explicit(&hook_failed, true, memory_order_release);
            return JNI_FALSE;
        }
        if (!install_one(target, hooks[i].replacement, slot, hooks[i].original)) {
            LOGE("Instalacao interrompida no hook %zu.", i);
            // Impede uma segunda tentativa sobre prologos que talvez ja tenham sido alterados.
            atomic_store_explicit(&hook_failed, true, memory_order_release);
            return JNI_FALSE;
        }
    }
    atomic_store_explicit(&hook_installed, true, memory_order_release);
    LOGI("Injecao LAN na FightScene e tabela de vinculos instrumentadas; base libil2cpp=%p.",
        (void *)location.base);
    return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeSetRemoteProfile(
    JNIEnv *env,
    jclass type,
    jint level,
    jstring armor,
    jstring helm,
    jstring weapon,
    jstring ranged,
    jstring magic
) {
    (void)type;
    struct remote_fighter_profile incoming = {0};
    incoming.level = level;
    jstring values[] = {armor, helm, weapon, ranged, magic};
    char *destinations[] = {
        incoming.armor, incoming.helm, incoming.weapon,
        incoming.ranged, incoming.magic
    };
    bool valid = level >= 1 && level <= 255;
    for (size_t i = 0; valid && i < sizeof(values) / sizeof(values[0]); i++) {
        if (values[i] == NULL) {
            valid = false;
            break;
        }
        jsize length = (*env)->GetStringUTFLength(env, values[i]);
        if (length <= 0 || length > REMOTE_ITEM_ID_MAX) {
            valid = false;
            break;
        }
        const char *source = (*env)->GetStringUTFChars(env, values[i], NULL);
        if (source == NULL) {
            valid = false;
            break;
        }
        memcpy(destinations[i], source, (size_t)length);
        destinations[i][length] = '\0';
        (*env)->ReleaseStringUTFChars(env, values[i], source);
    }
    incoming.available = valid;
    pthread_mutex_lock(&remote_profile_mutex);
    remote_profile = incoming;
    pthread_mutex_unlock(&remote_profile_mutex);
    LOGI("Perfil remoto nativo: %s nivel=%d.", valid ? "carregado" : "rejeitado", level);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeSetLocalProfile(
    JNIEnv *env,
    jclass type,
    jint level,
    jstring armor,
    jstring helm,
    jstring weapon,
    jstring ranged,
    jstring magic
) {
    (void)type;
    struct remote_fighter_profile incoming = {0};
    incoming.level = level;
    jstring values[] = {armor, helm, weapon, ranged, magic};
    char *destinations[] = {
        incoming.armor, incoming.helm, incoming.weapon,
        incoming.ranged, incoming.magic
    };
    bool valid = level >= 1 && level <= 255;
    for (size_t i = 0; valid && i < sizeof(values) / sizeof(values[0]); i++) {
        if (values[i] == NULL) {
            valid = false;
            break;
        }
        jsize length = (*env)->GetStringUTFLength(env, values[i]);
        if (length <= 0 || length > REMOTE_ITEM_ID_MAX) {
            valid = false;
            break;
        }
        const char *source = (*env)->GetStringUTFChars(env, values[i], NULL);
        if (source == NULL) {
            valid = false;
            break;
        }
        memcpy(destinations[i], source, (size_t)length);
        destinations[i][length] = '\0';
        (*env)->ReleaseStringUTFChars(env, values[i], source);
    }
    incoming.available = valid;
    pthread_mutex_lock(&local_profile_mutex);
    local_profile = incoming;
    pthread_mutex_unlock(&local_profile_mutex);
    LOGI("Perfil local nativo: %s nivel=%d.", valid ? "carregado" : "rejeitado", level);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeClearLocalProfile(
    JNIEnv *env,
    jclass type
) {
    (void)env;
    (void)type;
    if (atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        LOGI("Perfil local nativo: remocao adiada ate o teardown da arena LAN.");
        return;
    }
    pthread_mutex_lock(&local_profile_mutex);
    memset(&local_profile, 0, sizeof(local_profile));
    pthread_mutex_unlock(&local_profile_mutex);
    LOGI("Perfil local nativo: removido.");
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeClearRemoteProfile(
    JNIEnv *env,
    jclass type
) {
    (void)env;
    (void)type;
    if (atomic_load_explicit(&lan_fight_active, memory_order_acquire)) {
        LOGI("Perfil remoto nativo: remocao adiada ate o teardown da arena LAN.");
        return;
    }
    pthread_mutex_lock(&remote_profile_mutex);
    memset(&remote_profile, 0, sizeof(remote_profile));
    pthread_mutex_unlock(&remote_profile_mutex);
    LOGI("Perfil remoto nativo: removido.");
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeSetSessionReady(
    JNIEnv *env,
    jclass type,
    jboolean ready
) {
    (void)env;
    (void)type;
    bool new_value = ready == JNI_TRUE;
    bool previous = atomic_exchange_explicit(
        &session_ready, new_value, memory_order_acq_rel);
    if (!new_value) {
        bool keep_active_fight = atomic_load_explicit(
            &lan_fight_active, memory_order_acquire);
        atomic_store_explicit(&lan_arena_start_requested, false, memory_order_release);
        atomic_store_explicit(&horizontal_bits, float_bits(0.0f), memory_order_release);
        atomic_store_explicit(&vertical_bits, float_bits(0.0f), memory_order_release);
        atomic_store_explicit(&buttons, 0, memory_order_release);
        atomic_store_explicit(&key_down_latch, 0, memory_order_release);
        atomic_store_explicit(&key_up_latch, 0, memory_order_release);
        atomic_store_explicit(&axis_down_latch, 0, memory_order_release);
        atomic_store_explicit(&axis_up_latch, 0, memory_order_release);
        atomic_store_explicit(&received_at_ms, 0, memory_order_release);
        if (!keep_active_fight) {
        atomic_store_explicit(&lan_fight_generation, 0, memory_order_release);
        atomic_store_explicit(&fight_created_at_ms, 0, memory_order_release);
        atomic_store_explicit(&fight_start_at_ms, 0, memory_order_release);
        atomic_store_explicit(&fight_start_method_invoked, false, memory_order_release);
        atomic_store_explicit(&fight_wakeup_input_sent, false, memory_order_release);
        atomic_store_explicit(&lan_fight_active, false, memory_order_release);
        atomic_store_explicit(&lan_pause_effective, false, memory_order_release);
        atomic_store_explicit(&lan_local_pause_state, false, memory_order_release);
        atomic_store_explicit(&lan_local_pause_generation, 0, memory_order_release);
        atomic_store_explicit(&lan_remote_pause_state, false, memory_order_release);
        atomic_store_explicit(&lan_remote_pause_generation, 0, memory_order_release);
        atomic_store_explicit(
            &lan_remote_pause_applied_generation, 0, memory_order_release);
        atomic_store_explicit(&lan_applying_remote_pause, false, memory_order_release);
        reset_lan_hit_notices();
        atomic_store_explicit(&lan_local_fighter, 0, memory_order_release);
        atomic_store_explicit(&lan_remote_fighter, 0, memory_order_release);
        atomic_store_explicit(&lan_remote_ai_planner, 0, memory_order_release);
        atomic_store_explicit(&lan_active_scene, 0, memory_order_release);
        atomic_store_explicit(&lan_active_fight, 0, memory_order_release);
        atomic_store_explicit(&lan_active_pre_fight, 0, memory_order_release);
        atomic_store_explicit(&fight_state_tick, 0, memory_order_release);
        atomic_store_explicit(&remote_time_passed_bits, float_bits(0.0f), memory_order_release);
        atomic_store_explicit(&remote_fight_state_received_at_ms, 0, memory_order_release);
        reset_round_pacing_state();
    atomic_store_explicit(&remote_authority_received_at_ms, 0, memory_order_release);
    atomic_store_explicit(&spatial_calibration_generation, 0, memory_order_release);
    atomic_store_explicit(&spatial_write_log_count, 0, memory_order_release);
    atomic_store_explicit(&spatial_hook_log_count, 0, memory_order_release);
    atomic_store_explicit(&spatial_rejection_log_count, 0, memory_order_release);
    atomic_store_explicit(&facing_write_log_count, 0, memory_order_release);
    atomic_store_explicit(&combat_write_log_count, 0, memory_order_release);
        atomic_store_explicit(&suppressed_client_damage_count, 0, memory_order_release);
        atomic_store_explicit(&lan_original_fight_mode, -1, memory_order_release);
        atomic_store_explicit(&lan_original_fight_fingerprint, 0, memory_order_release);
        pthread_mutex_lock(&fight_config_identity_mutex);
        lan_original_fight_identity[0] = '\0';
        pthread_mutex_unlock(&fight_config_identity_mutex);
        for (size_t i = 0; i < sizeof(fight_state_bits) / sizeof(fight_state_bits[0]); i++) {
            atomic_store_explicit(&fight_state_bits[i], float_bits(0.0f), memory_order_relaxed);
        }
        for (size_t i = 0; i < 2; i++) {
            atomic_store_explicit(&fight_authority_bits[i], float_bits(0.0f), memory_order_relaxed);
            atomic_store_explicit(&fight_authority_rounds[i], 0, memory_order_relaxed);
            atomic_store_explicit(&remote_authority_damage_bits[i], float_bits(0.0f), memory_order_relaxed);
            atomic_store_explicit(&remote_authority_rounds[i], 0, memory_order_relaxed);
        }
        for (size_t i = 0; i < 6; i++) {
            atomic_store_explicit(
                &remote_authority_position_bits[i], float_bits(0.0f), memory_order_relaxed);
        }
        } else {
            LOGI(
                "Transporte LAN inativo durante luta: perfis e Fighters preservados ate o teardown da arena.");
        }
    }
    if (previous != new_value) {
        LOGI("Sessao LAN nativa: %s.", new_value ? "pronta" : "inativa");
    }
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeRequestArenaStart(
    JNIEnv *env,
    jclass type
) {
    (void)env;
    (void)type;
    if (atomic_load(&arena_phase) > 0) return;
    atomic_store(&arena_phase, 1);
    atomic_store_explicit(&lan_arena_start_requested, true, memory_order_release);
    LOGI("Pedido de abertura da arena LAN entregue a thread do Unity.");
}

JNIEXPORT jint JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeGetArenaPhase(JNIEnv *env, jclass type) {
    (void)env; (void)type;
    return atomic_load(&arena_phase);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeSetPlayerRole(
    JNIEnv *env,
    jclass type,
    jint role
) {
    (void)env;
    (void)type;
    int32_t value = role == 1 || role == 2 ? role : 0;
    atomic_store_explicit(&lan_player_role, value, memory_order_release);
    LOGI("Papel LAN nativo: jogador %d.", value);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeUpdateInput(
    JNIEnv *env,
    jclass type,
    jfloat horizontal,
    jfloat vertical,
    jint new_buttons,
    jlong sequence,
    jlong received
) {
    (void)env;
    (void)type;
    (void)sequence;
    uint32_t old_buttons = atomic_exchange_explicit(&buttons, (uint32_t)new_buttons, memory_order_acq_rel);
    atomic_fetch_or_explicit(&key_down_latch, (uint32_t)new_buttons & ~old_buttons, memory_order_relaxed);
    atomic_fetch_or_explicit(&key_up_latch, old_buttons & ~(uint32_t)new_buttons, memory_order_relaxed);

    float old_horizontal = bits_float(atomic_exchange_explicit(&horizontal_bits, float_bits(horizontal), memory_order_acq_rel));
    float old_vertical = bits_float(atomic_exchange_explicit(&vertical_bits, float_bits(vertical), memory_order_acq_rel));
    float old_axes[] = {old_horizontal, old_vertical, 0.0f, 0.0f, old_horizontal, old_vertical};
    float new_axes[] = {horizontal, vertical, 0.0f, 0.0f, horizontal, vertical};
    for (uint32_t axis = 0; axis < 6; axis++) {
        bool was_active = old_axes[axis] >= AXIS_THRESHOLD || old_axes[axis] <= -AXIS_THRESHOLD;
        bool is_active = new_axes[axis] >= AXIS_THRESHOLD || new_axes[axis] <= -AXIS_THRESHOLD;
        if (!was_active && is_active) atomic_fetch_or_explicit(&axis_down_latch, 1u << axis, memory_order_relaxed);
        if (was_active && !is_active) atomic_fetch_or_explicit(&axis_up_latch, 1u << axis, memory_order_relaxed);
    }
    atomic_store_explicit(&received_at_ms, (int64_t)received, memory_order_release);
}

JNIEXPORT jintArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadPauseState(JNIEnv *env, jclass type) {
    (void)type;
    jint snapshot[] = {
        (jint)atomic_load_explicit(&lan_local_pause_generation, memory_order_acquire),
        atomic_load_explicit(&lan_local_pause_state, memory_order_acquire) ? 1 : 0,
        (jint)atomic_load_explicit(
            &lan_remote_pause_applied_generation, memory_order_acquire),
        atomic_load_explicit(&lan_pause_effective, memory_order_acquire) ? 1 : 0
    };
    jintArray result = (*env)->NewIntArray(env, 4);
    if (result != NULL) {
        (*env)->SetIntArrayRegion(env, result, 0, 4, snapshot);
    }
    return result;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeUpdateRemotePause(
    JNIEnv *env,
    jclass type,
    jint generation,
    jboolean paused
) {
    (void)env;
    (void)type;
    uint32_t incoming = (uint32_t)generation;
    if (incoming == 0) return;
    uint32_t previous = atomic_load_explicit(
        &lan_remote_pause_generation, memory_order_acquire);
    uint32_t difference = incoming - previous;
    if (previous != 0 && (difference == 0 || difference >= 0x80000000u)) return;
    atomic_store_explicit(
        &lan_remote_pause_state, paused == JNI_TRUE, memory_order_release);
    atomic_store_explicit(
        &lan_remote_pause_generation, incoming, memory_order_release);
    // RESUME nao pode depender de um FixedUpdate que a propria pausa bloqueia.
    // Liberar este gate nao toca objetos Unity; a tela e fechada com seguranca
    // por apply_pending_remote_pause assim que a thread principal voltar.
    atomic_store_explicit(
        &lan_pause_effective, paused == JNI_TRUE, memory_order_release);
}

JNIEXPORT jfloatArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadLocalInput(JNIEnv *env, jclass type) {
    (void)type;
    float left_x = bits_float(atomic_load_explicit(&local_left_x_bits, memory_order_relaxed));
    float left_y = bits_float(atomic_load_explicit(&local_left_y_bits, memory_order_relaxed));
    float dpad_x = bits_float(atomic_load_explicit(&local_dpad_x_bits, memory_order_relaxed));
    float dpad_y = bits_float(atomic_load_explicit(&local_dpad_y_bits, memory_order_relaxed));
    float horizontal = strongest_axis(left_x, dpad_x);
    float vertical = strongest_axis(left_y, dpad_y);
    int32_t touch_direction = atomic_load_explicit(
        &local_touch_direction, memory_order_acquire);
    switch (touch_direction) {
        case 1: horizontal = 0.0f; vertical = 1.0f; break;
        case 2: horizontal = 1.0f; vertical = 1.0f; break;
        case 3: horizontal = 1.0f; vertical = 0.0f; break;
        case 4: horizontal = 1.0f; vertical = -1.0f; break;
        case 5: horizontal = 0.0f; vertical = -1.0f; break;
        case 6: horizontal = -1.0f; vertical = -1.0f; break;
        case 7: horizontal = -1.0f; vertical = 0.0f; break;
        case 8: horizontal = -1.0f; vertical = 1.0f; break;
        default: break;
    }
    uint32_t touch_pulses = atomic_exchange_explicit(
        &local_touch_button_pulses, 0, memory_order_acq_rel);
    uint32_t local_button_snapshot = atomic_load_explicit(
        &local_buttons, memory_order_relaxed);
    uint32_t touch_button_snapshot = atomic_load_explicit(
        &local_touch_buttons, memory_order_relaxed);
    float snapshot[] = {
        horizontal,
        vertical,
        (float)(local_button_snapshot | touch_button_snapshot | touch_pulses)
    };
    jfloatArray result = (*env)->NewFloatArray(env, 3);
    if (result != NULL) {
        (*env)->SetFloatArrayRegion(env, result, 0, 3, snapshot);
    }
    return result;
}

JNIEXPORT jfloatArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadLocalFightState(JNIEnv *env, jclass type) {
    (void)type;
    float snapshot[9];
    snapshot[0] = (float)atomic_load_explicit(&fight_state_tick, memory_order_acquire);
    for (size_t i = 0; i < sizeof(fight_state_bits) / sizeof(fight_state_bits[0]); i++) {
        snapshot[i + 1] = bits_float(atomic_load_explicit(
            &fight_state_bits[i], memory_order_relaxed));
    }
    jfloatArray result = (*env)->NewFloatArray(env, 9);
    if (result != NULL) {
        (*env)->SetFloatArrayRegion(env, result, 0, 9, snapshot);
    }
    return result;
}

JNIEXPORT jfloatArray JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeReadLocalFightAuthority(JNIEnv *env, jclass type) {
    (void)type;
    float snapshot[11] = {
        (float)atomic_load_explicit(&fight_state_tick, memory_order_acquire),
        bits_float(atomic_load_explicit(&fight_authority_bits[0], memory_order_relaxed)),
        bits_float(atomic_load_explicit(&fight_authority_bits[1], memory_order_relaxed)),
        (float)atomic_load_explicit(&fight_authority_rounds[0], memory_order_relaxed),
        (float)atomic_load_explicit(&fight_authority_rounds[1], memory_order_relaxed),
    };
    for (size_t index = 0; index < 6; index++) {
        snapshot[index + 5] = bits_float(atomic_load_explicit(
            &fight_authority_position_bits[index], memory_order_relaxed));
    }
    jfloatArray result = (*env)->NewFloatArray(env, 11);
    if (result != NULL) {
        (*env)->SetFloatArrayRegion(env, result, 0, 11, snapshot);
    }
    return result;
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeUpdateRemoteFightClock(
    JNIEnv *env,
    jclass type,
    jfloat frames_passed,
    jlong received_at_ms
) {
    (void)env;
    (void)type;
    if (received_at_ms <= 0 || frames_passed < 0.0f || frames_passed > 1000000.0f) {
        atomic_store_explicit(&remote_fight_state_received_at_ms, 0, memory_order_release);
        atomic_store_explicit(&remote_time_passed_bits, float_bits(0.0f), memory_order_release);
        atomic_store_explicit(
            &pacing_last_remote_clock_bits, float_bits(0.0f), memory_order_release);
        return;
    }
    observe_round_clock(
        &pacing_last_remote_clock_bits,
        &pacing_remote_generation,
        frames_passed,
        "remoto");
    atomic_store_explicit(
        &remote_time_passed_bits, float_bits(frames_passed), memory_order_relaxed);
    atomic_store_explicit(
        &remote_fight_state_received_at_ms, (int64_t)received_at_ms, memory_order_release);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeUpdateAuthoritativeFightState(
    JNIEnv *env,
    jclass type,
    jfloat player_damage,
    jfloat opponent_damage,
    jint player_rounds_lost,
    jint opponent_rounds_lost,
    jfloat player_x,
    jfloat player_y,
    jfloat player_z,
    jfloat opponent_x,
    jfloat opponent_y,
    jfloat opponent_z,
    jlong received_at_ms
) {
    (void)env;
    (void)type;
    if (received_at_ms <= 0 || player_damage < 0.0f || player_damage > 1.0f ||
        opponent_damage < 0.0f || opponent_damage > 1.0f ||
        player_rounds_lost < 0 || player_rounds_lost > 2 ||
        opponent_rounds_lost < 0 || opponent_rounds_lost > 2 ||
        !isfinite(player_x) || !isfinite(player_y) || !isfinite(player_z) ||
        !isfinite(opponent_x) || !isfinite(opponent_y) || !isfinite(opponent_z) ||
        fabsf(player_x) > 1000000.0f || fabsf(player_y) > 1000000.0f ||
        fabsf(player_z) > 1000000.0f || fabsf(opponent_x) > 1000000.0f ||
        fabsf(opponent_y) > 1000000.0f || fabsf(opponent_z) > 1000000.0f) {
        atomic_store_explicit(&remote_authority_received_at_ms, 0, memory_order_release);
        atomic_store_explicit(&spatial_calibration_generation, 0, memory_order_release);
        return;
    }
    atomic_store_explicit(
        &remote_authority_damage_bits[0], float_bits(player_damage), memory_order_relaxed);
    atomic_store_explicit(
        &remote_authority_damage_bits[1], float_bits(opponent_damage), memory_order_relaxed);
    atomic_store_explicit(
        &remote_authority_rounds[0], player_rounds_lost, memory_order_relaxed);
    atomic_store_explicit(
        &remote_authority_rounds[1], opponent_rounds_lost, memory_order_relaxed);
    const float positions[] = {
        player_x, player_y, player_z,
        opponent_x, opponent_y, opponent_z,
    };
    for (size_t index = 0; index < 6; index++) {
        atomic_store_explicit(
            &remote_authority_position_bits[index],
            float_bits(positions[index]), memory_order_relaxed);
    }
    atomic_store_explicit(
        &remote_authority_received_at_ms, (int64_t)received_at_ms, memory_order_release);
}

JNIEXPORT jint JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeGetFightGeneration(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    return (jint)atomic_load_explicit(
        &lan_fight_generation, memory_order_acquire);
}

JNIEXPORT jint JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeGetFightConfigMode(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    return (jint)atomic_load_explicit(&lan_original_fight_mode, memory_order_acquire);
}

JNIEXPORT jlong JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeGetFightConfigFingerprint(JNIEnv *env, jclass type) {
    (void)env;
    (void)type;
    return (jlong)atomic_load_explicit(
        &lan_original_fight_fingerprint, memory_order_acquire);
}

JNIEXPORT jstring JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeGetFightConfigIdentity(JNIEnv *env, jclass type) {
    (void)type;
    char identity[FIGHT_CONFIG_IDENTITY_MAX + 1];
    pthread_mutex_lock(&fight_config_identity_mutex);
    strncpy(identity, lan_original_fight_identity, FIGHT_CONFIG_IDENTITY_MAX);
    identity[FIGHT_CONFIG_IDENTITY_MAX] = '\0';
    pthread_mutex_unlock(&fight_config_identity_mutex);
    return (*env)->NewStringUTF(env, identity);
}

JNIEXPORT void JNICALL
Java_com_sf2_lan_LanNativeBridge_nativeScheduleFightStart(
    JNIEnv *env,
    jclass type,
    jlong start_at_ms
) {
    (void)env;
    (void)type;
    int64_t now = now_ms();
    int64_t requested = (int64_t)start_at_ms;
    if (!atomic_load_explicit(&lan_fight_active, memory_order_acquire) ||
        requested < now - 1000 || requested > now + 30000) {
        LOGE("START nativo rejeitado: ativo=%d delta=%lldms.",
            atomic_load_explicit(&lan_fight_active, memory_order_acquire) ? 1 : 0,
            (long long)(requested - now));
        return;
    }
    atomic_store_explicit(&fight_start_at_ms, requested, memory_order_release);
    atomic_store_explicit(&fight_start_logged, false, memory_order_release);
    LOGI("START nativo agendado para +%lldms.",
        (long long)(requested - now));
}
