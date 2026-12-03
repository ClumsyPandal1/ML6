/* SPDX-License-Identifier: MIT
 * vice_tuner.g6mod — Live RAGE 9 Vehicle Handling Inspector & Safe Tuner.
 *
 * Uses Pause -> Settings -> MODS (3 G6SB v2 plugin slots — coexists with vice_playground's 5):
 *   1. Float Slider:  Car Top Speed Mult (0.5x - 2.5x)
 *   2. Action Button: Dump Car Handling  (read-only live dump of ptrs, id, mass, drag, topSpeed)
 *   3. Action Button: Restore Car Stock  (restores every modified core handling component)
 *
 * Also supports an in-game quick menu (R3 + D-Pad Right) to adjust Mass & Aero Drag multipliers
 * and toggle live micro-font handling readout on screen via draw2d.h!
 *
 * Safety:
 *   - Re-resolves per-vehicle core handling (0x0065A6C0 -> Swiss-table 0xB4E0F8B0) before every write.
 *   - Saves original values per unique component pointer and restores ALL on on_unload().
 */
#include <gta6/sdk.h>

#define TUNER_TAG G6_TAG4('V', 'T', 'U', 'N')
#define MAX_SAVED_COMPS 8u

typedef struct {
    gta6_handle_t veh_handle;
    uint64_t      core_ptr;
    float         orig_top_speed;
    float         orig_mass;
    float         orig_drag;
} saved_comp_t;

typedef struct {
    int          sl_speed;
    int          act_dump;
    int          act_restore;
    uint32_t     seq_speed;
    uint32_t     seq_dump;
    uint32_t     seq_restore;

    int          pending_dump;
    int          pending_restore;
    int          pending_apply;
    float        speed_mult;
    float        mass_mult;
    float        drag_mult;
    int          hud_on;

    uint32_t     saved_cnt;
    saved_comp_t saved[MAX_SAVED_COMPS];

    g6_menu_t    menu;
} tuner_state_t;

static tuner_state_t g_vt;

static saved_comp_t *find_or_save_comp(gta6_handle_t vh, uint64_t core_ptr) {
    for (uint32_t i = 0u; i < g_vt.saved_cnt; ++i) {
        if (g_vt.saved[i].core_ptr == core_ptr) {
            g_vt.saved[i].veh_handle = vh;
            return &g_vt.saved[i];
        }
    }
    if (g_vt.saved_cnt >= MAX_SAVED_COMPS) return (saved_comp_t *)0;
    saved_comp_t *s = &g_vt.saved[g_vt.saved_cnt++];
    s->veh_handle     = vh;
    s->core_ptr       = core_ptr;
    s->orig_mass      = *(const volatile float *)(uintptr_t)(core_ptr + G6_HCORE_OFF_MASS);
    s->orig_drag      = *(const volatile float *)(uintptr_t)(core_ptr + G6_HCORE_OFF_DRAG);
    s->orig_top_speed = *(const volatile float *)(uintptr_t)(core_ptr + G6_HCORE_OFF_TOP_SPEED);
    return s;
}

static uint64_t get_current_veh_ptr(const gta6_api_t *api, gta6_handle_t *out_vh) {
    if (out_vh) { out_vh->lo = 0ULL; out_vh->hi = 0ULL; }
    gta6_handle_t me = g6_player_ped_id(api);
    if (me.lo == 0ULL) return 0ULL;
    gta6_handle_t vh = g6_get_vehicle_ped_is_in(api, me, 0);
    if (vh.lo == 0ULL) return 0ULL;
    if (out_vh) *out_vh = vh;
    return g6_handle_to_entity(api, &vh);
}

static void restore_all_saved(const gta6_api_t *api, int notify) {
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < g_vt.saved_cnt; ++i) {
        saved_comp_t *s = &g_vt.saved[i];
        if (!g6_h_ptr_ok(s->core_ptr) || s->veh_handle.lo == 0ULL) continue;
        /* Re-verify vehicle entity is still alive and still owns this exact core handling component */
        uint64_t vp = g6_handle_to_entity(api, &s->veh_handle);
        if (!vp || g6_vehicle_get_core_handling(api, vp) != s->core_ptr) continue;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_MASS)      = s->orig_mass;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_DRAG)      = s->orig_drag;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_TOP_SPEED) = s->orig_top_speed;
        n++;
    }
    g_vt.saved_cnt  = 0u;
    g_vt.speed_mult = 1.0f;
    g_vt.mass_mult  = 1.0f;
    g_vt.drag_mult  = 1.0f;
    if (notify) {
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
        gta6_toast_show(api, "VICE TUNER",
                        n ? "Restored original vehicle handling values!" : "No live modified vehicles to restore.",
                        3.0f);
    }
}

static void apply_to_current_veh(const gta6_api_t *api) {
    gta6_handle_t vh = { 0ULL, 0ULL };
    uint64_t vp = get_current_veh_ptr(api, &vh);
    if (!vp) {
        gta6_toast_show(api, "VICE TUNER", "Enter a vehicle first to apply handling tune!", 3.0f);
        return;
    }
    uint64_t core = g6_vehicle_get_core_handling(api, vp);
    if (!core) {
        gta6_toast_show(api, "VICE TUNER", "Could not resolve core handling component (0xB4E0F8B0).", 3.5f);
        return;
    }
    saved_comp_t *s = find_or_save_comp(vh, core);
    if (!s) {
        gta6_toast_show(api, "VICE TUNER", "Saved table full (8 cars). Restore defaults first!", 3.5f);
        return;
    }
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_TOP_SPEED) = s->orig_top_speed * g_vt.speed_mult;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_MASS)      = s->orig_mass      * g_vt.mass_mult;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_DRAG)      = s->orig_drag      * g_vt.drag_mult;
    api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
}

static void dump_current_veh_handling(const gta6_api_t *api) {
    uint64_t vp = get_current_veh_ptr(api, (gta6_handle_t *)0);
    if (!vp) {
        gta6_toast_show(api, "HANDLING DUMP", "Get inside a vehicle first!", 3.0f);
        return;
    }
    uint32_t ent_id = *(const volatile uint32_t *)(uintptr_t)(vp + 0x9Cu);
    uint64_t map    = g6_vehicle_get_handling_map(api, vp);
    uint64_t core   = map ? g6_handling_swiss_find(map, G6_HANDLING_COMP_CORE, 0x28u, 0x30u, 0x38u) : 0ULL;
    uint64_t shared = g6_vehicle_get_handling_container(api, vp);
    uint64_t sh_core = shared ? g6_handling_container_find_comp(shared, G6_HANDLING_COMP_CORE) : 0ULL;

    char buf[220];
    char tmp[24];
    char *p = buf;
    char *end = buf + sizeof(buf) - 1u;

    #define APPEND_S(s_) do { const char *q_ = (s_); while (*q_ && p < end) *p++ = *q_++; } while (0)
    APPEND_S("id=0x"); g6_hex32_to_str(tmp, ent_id); APPEND_S(tmp);
    APPEND_S(" core=0x"); g6_hex32_to_str(tmp, (uint32_t)(core & 0xFFFFFFFFULL)); APPEND_S(tmp);
    APPEND_S(" sh=0x"); g6_hex32_to_str(tmp, (uint32_t)(sh_core & 0xFFFFFFFFULL)); APPEND_S(tmp);
    if (core) {
        float top  = *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_TOP_SPEED);
        float mass = *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_MASS);
        float drag = *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_DRAG);
        APPEND_S("\ntop="); g6_f32_to_str(tmp, top, 2); APPEND_S(tmp);
        APPEND_S(" mass="); g6_f32_to_str(tmp, mass, 2); APPEND_S(tmp);
        APPEND_S(" drag="); g6_f32_to_str(tmp, drag, 2); APPEND_S(tmp);
    } else {
        APPEND_S("\n(core comp NULL)");
    }
    #undef APPEND_S
    *p = '\0';

    api->log(buf);
    gta6_toast_show(api, "HANDLING DUMP", buf, 5.5f);
}

/* In-game quick menu callbacks (R3 + D-Pad Right) */
static char g_val_buf[24];
static void m_dump(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    if (st->menu.api) dump_current_veh_handling(st->menu.api);
}
static void m_restore(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    if (st->menu.api) restore_all_saved(st->menu.api, 1);
}
static void m_cycle_speed(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->speed_mult += (dir < 0) ? -0.25f : 0.25f;
    if (st->speed_mult > 2.51f) st->speed_mult = 0.5f;
    if (st->speed_mult < 0.49f) st->speed_mult = 2.5f;
    if (st->menu.api) apply_to_current_veh(st->menu.api);
}
static void m_cycle_mass(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->mass_mult += (dir < 0) ? -0.5f : 0.5f;
    if (st->mass_mult > 3.01f) st->mass_mult = 0.5f;
    if (st->mass_mult < 0.49f) st->mass_mult = 3.0f;
    if (st->menu.api) apply_to_current_veh(st->menu.api);
}
static void m_cycle_drag(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->drag_mult += (dir < 0) ? -0.25f : 0.25f;
    if (st->drag_mult > 2.01f) st->drag_mult = 0.25f;
    if (st->drag_mult < 0.24f) st->drag_mult = 2.0f;
    if (st->menu.api) apply_to_current_veh(st->menu.api);
}
static void m_toggle_hud(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    st->hud_on = !st->hud_on;
}

static const char *g_speed(void *u) {
    g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->speed_mult, 2);
    return g_val_buf;
}
static const char *g_mass(void *u) {
    g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->mass_mult, 2);
    return g_val_buf;
}
static const char *g_drag(void *u) {
    g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->drag_mult, 2);
    return g_val_buf;
}
static const char *g_hud(void *u) {
    return ((tuner_state_t *)u)->hud_on ? "ON" : "OFF";
}

static const g6_menu_item_t TUNER_ITEMS[] = {
    { "Dump Handling (Read-Only)", NULL,    m_dump        },
    { "Top Speed Mult: ",          g_speed, m_cycle_speed },
    { "Mass Mult: ",               g_mass,  m_cycle_mass  },
    { "Aero Drag Mult: ",          g_drag,  m_cycle_drag  },
    { "Micro-Font HUD: ",          g_hud,   m_toggle_hud  },
    { "Restore Stock Handling",    NULL,    m_restore     },
};

static int vt_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_vt, 0, sizeof(g_vt));
    g_vt.speed_mult = 1.0f;
    g_vt.mass_mult  = 1.0f;
    g_vt.drag_mult  = 1.0f;
    *ctx = &g_vt;

    uint64_t base = api->eboot_base;
    g_vt.sl_speed = g6_settings_register_float_slider(
        base, TUNER_TAG, "Car Top Speed Mult", "Live vehicle top speed multiplier (0.5x - 2.5x)",
        1.0f, 0.5f, 2.5f, 0.1f, G6_EXT_FLAG_PLUGIN);
    g_vt.act_dump = g6_settings_register_action(
        base, TUNER_TAG, "Dump Car Handling", "Read-only dump of current car handling pointers & floats",
        G6_EXT_FLAG_PLUGIN);
    g_vt.act_restore = g6_settings_register_action(
        base, TUNER_TAG, "Restore Car Stock", "Restore original handling values on tuned vehicles",
        G6_EXT_FLAG_PLUGIN);

    g6_menu_init(&g_vt.menu, "VICE TUNER", "X: Apply  O: Close",
                 TUNER_ITEMS, (int)(sizeof(TUNER_ITEMS) / sizeof(TUNER_ITEMS[0])),
                 G6_BTN_R3, G6_BTN_RIGHT, &g_vt);
    api->log("[vice_tuner] ready (Settings->MODS + R3+D-Pad Right)");
    return 0;
}

static void vt_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((tuner_state_t *)ctx)->menu, pad);
}

static void vt_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    tuner_state_t *st = (tuner_state_t *)ctx;
    uint64_t base = api->eboot_base;

    g6_menu_tick(&st->menu, api);

    if (st->sl_speed >= 0) {
        float v = 1.0f;
        uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_speed, &v, &seq) == 0 && seq != st->seq_speed) {
            st->seq_speed = seq;
            if (v >= 0.4f && v <= 3.0f) {
                st->speed_mult = v;
                st->pending_apply = 1;
            }
        }
    }
    if (st->act_dump >= 0 && g6_settings_poll_action(base, st->act_dump, &st->seq_dump)) {
        st->pending_dump = 1;
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    }
    if (st->act_restore >= 0 && g6_settings_poll_action(base, st->act_restore, &st->seq_restore)) {
        st->pending_restore = 1;
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    }

    if (!fr->paused && fr->local_ped) {
        if (st->pending_restore) {
            st->pending_restore = 0;
            restore_all_saved(api, 1);
        }
        if (st->pending_apply) {
            st->pending_apply = 0;
            apply_to_current_veh(api);
        }
        if (st->pending_dump) {
            st->pending_dump = 0;
            dump_current_veh_handling(api);
        }
        if (st->hud_on) {
            char line[32] = "TUNE SPD ";
            char num[24];
            g6_f32_to_str(num, st->speed_mult, 1);
            int k = 9;
            for (int j = 0; num[j] && k < 28; ++j) line[k++] = num[j];
            line[k++] = 'X';
            line[k] = '\0';
            g6_draw_banner_micro(api, line, 0.5f, 0.045f, 0.016f, 255, 110, 199, 235);
        }
    }
}

static void vt_unload(const gta6_api_t *api, void *ctx) {
    tuner_state_t *st = (tuner_state_t *)ctx;
    uint64_t base = api->eboot_base;
    g6_menu_unload(&st->menu, api);
    restore_all_saved(api, 0);
    g6_settings_unregister_toggle(base, st->sl_speed,    TUNER_TAG);
    g6_settings_unregister_toggle(base, st->act_dump,    TUNER_TAG);
    g6_settings_unregister_toggle(base, st->act_restore, TUNER_TAG);
}

G6MOD_DEFINE(
    .name        = "Vice Tuner",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Live vehicle handling tuner (top speed, mass, drag) & inspector with stock restore. Menu: R3+D-Pad Right.",
    .on_init     = vt_init,
    .on_pad      = vt_pad,
    .on_tick     = vt_tick,
    .on_unload   = vt_unload,
);
