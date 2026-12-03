/* SPDX-License-Identifier: MIT
 * vice_tuner.g6mod — In-Depth Live Vehicle Tuner, Physics Garage & Nitro Boost (v2.3.0).
 *
 * Combines live CHandlingData (0xB4E0F8B0) edits with per-frame Havok physics tuning so
 * every adjustment has immediate, unmistakable feel on any vehicle in Vice City:
 *
 *   Pause -> Settings -> MOD OPTIONS (6 native controls):
 *     1. Float Slider : Car Top Speed Mult (0.5x - 3.0x)
 *     2. Float Slider : Car Turbo Accel    (0.0x - 3.0x live forward thrust on R2)
 *     3. Float Slider : Car Downforce Grip (0.0x - 3.0x live aerodynamic road suction)
 *     4. Toggle       : Car Drift Mode     (lowers yaw inertia + rear-slide drift assist)
 *     5. Toggle       : Car Auto-Fix       (auto-repairs vehicle deformation while driving)
 *     6. Action Button: Restore Car Stock  (restores all modified cars + resets physics)
 *
 *   In-Game Garage Menu (R1 + D-Pad Right) — 12 live controls + instant Presets:
 *     - Presets: Stock / Hypercar / Drift Spec / Monster Ram / Lowrider CoM
 *     - Top Speed, Turbo Accel, Super Brakes, Downforce Grip, Drift Mode, Mass, CoM Z,
 *       Auto-Fix, Live Telemetry HUD (MPH + active preset), Repair & Dump Info, Restore Stock
 *
 *   Driving Hotkey:
 *     - Hold L3 while driving : Instant Nitro Boost (forward jet impulse + haptic rumble!)
 */
#include <gta6/sdk.h>

#define TUNER_TAG       G6_TAG4('V', 'T', 'U', 'N')
#define MAX_SAVED_COMPS 8u
#define NUM_PRESETS     5u

typedef struct {
    gta6_handle_t veh_handle;
    uint64_t      core_ptr;
    float         orig_top_speed;
    float         orig_mass;
    float         orig_drag;
    float         orig_com_z;
    float         orig_inertia_z;
} saved_comp_t;

typedef struct {
    const char *name;
    float speed_mult;
    float turbo_mult;
    float brake_mult;
    float downforce;
    float mass_mult;
    float com_z_off;
    int   drift_on;
} tuner_preset_t;

static const tuner_preset_t PRESETS[NUM_PRESETS] = {
    { "Stock",        1.00f, 0.00f, 0.00f, 0.00f, 1.00f,  0.00f, 0 },
    { "Hypercar",     2.20f, 1.80f, 1.60f, 2.00f, 1.00f, -0.30f, 0 },
    { "Drift Spec",   1.45f, 1.15f, 0.75f, 0.40f, 0.90f, -0.15f, 1 },
    { "Monster Ram",  1.50f, 1.40f, 1.20f, 1.20f, 3.50f, -0.25f, 0 },
    { "Lowrider CoM", 1.25f, 0.65f, 1.00f, 1.50f, 1.20f, -0.55f, 0 },
};

typedef struct {
    /* Settings -> MOD OPTIONS slots */
    int          sl_speed;
    int          sl_turbo;
    int          sl_downforce;
    int          tg_drift;
    int          tg_autofix;
    int          act_restore;
    uint32_t     seq_speed;
    uint32_t     seq_turbo;
    uint32_t     seq_downforce;
    uint32_t     seq_drift;
    uint32_t     seq_autofix;
    uint32_t     seq_restore;

    /* Pad -> Script live driving inputs */
    volatile uint32_t pad_r2;
    volatile uint32_t pad_l2;
    volatile uint32_t pad_lx;
    volatile uint32_t pad_nitro;
    uint8_t           l3_hold;

    /* Active tune parameters */
    uint32_t     preset_idx;
    float        speed_mult;
    float        turbo_mult;
    float        brake_mult;
    float        downforce;
    float        mass_mult;
    float        com_z_off;
    int          drift_on;
    int          autofix_on;
    int          hud_on;

    int          pending_restore;
    int          pending_apply;
    uint32_t     autofix_ticks;

    /* Speed estimation for telemetry & physics */
    uint64_t     last_veh_ptr;
    float        prev_pos[3];
    float        speed_mps;

    uint32_t     saved_cnt;
    saved_comp_t saved[MAX_SAVED_COMPS];

    g6_menu_t    menu;
    g6_draw_guard_t draw_guard;
} tuner_state_t;

static tuner_state_t g_vt;
static char          g_val_buf[24];

static inline float vt_sqrtf(float x) {
    if (x <= 1e-6f) return 0.0f;
    float r = x * 0.5f + 0.5f;
    for (int i = 0; i < 5; ++i) r = 0.5f * (r + x / r);
    return r;
}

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
    s->orig_com_z     = *(const volatile float *)(uintptr_t)(core_ptr + G6_HCORE_OFF_COM_VEC + 8u);
    s->orig_inertia_z = *(const volatile float *)(uintptr_t)(core_ptr + G6_HCORE_OFF_INERTIA_VEC + 8u);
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
        if (!g6_h_ptr_ok(s->core_ptr)) continue;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_MASS)              = s->orig_mass;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_DRAG)              = s->orig_drag;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_TOP_SPEED)         = s->orig_top_speed;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_COM_VEC + 8u)      = s->orig_com_z;
        *(volatile float *)(uintptr_t)(s->core_ptr + G6_HCORE_OFF_INERTIA_VEC + 8u)  = s->orig_inertia_z;
        n++;
    }
    g_vt.saved_cnt  = 0u;
    g_vt.preset_idx = 0u;
    g_vt.speed_mult = 1.0f;
    g_vt.turbo_mult = 0.0f;
    g_vt.brake_mult = 0.0f;
    g_vt.downforce  = 0.0f;
    g_vt.mass_mult  = 1.0f;
    g_vt.com_z_off  = 0.0f;
    g_vt.drift_on   = 0;
    g_vt.autofix_on = 0;
    if (notify) {
        const char *msg = n ? "Restored stock handling & physics!" : "Reset all tuner multipliers to Stock.";
        api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
        if (g_vt.menu.open) g6_menu_close_with_toast(&g_vt.menu, api, "VICE TUNER", msg, 2.8f);
        else if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "VICE TUNER", msg, 2.8f);
    }
}

static void apply_to_current_veh(const gta6_api_t *api, int quiet) {
    gta6_handle_t vh = { 0ULL, 0ULL };
    uint64_t vp = get_current_veh_ptr(api, &vh);
    if (!vp) {
        if (!quiet && !g_vt.menu.open && g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE)
            gta6_toast_show(api, "VICE TUNER", "Enter a vehicle to apply CHandlingData!", 2.5f);
        return;
    }
    uint64_t core = g6_vehicle_get_core_handling(api, vp);
    if (!core) return;
    saved_comp_t *s = find_or_save_comp(vh, core);
    if (!s) return;

    float drag_scale = (g_vt.speed_mult > 1.05f) ? (1.0f / g_vt.speed_mult) : 1.0f;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_TOP_SPEED)         = s->orig_top_speed * g_vt.speed_mult;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_MASS)              = s->orig_mass      * g_vt.mass_mult;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_DRAG)              = s->orig_drag      * drag_scale;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_COM_VEC + 8u)      = s->orig_com_z     + g_vt.com_z_off;
    *(volatile float *)(uintptr_t)(core + G6_HCORE_OFF_INERTIA_VEC + 8u)  =
        g_vt.drift_on ? (s->orig_inertia_z * 0.55f) : s->orig_inertia_z;
    if (!quiet) api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
}

static void repair_and_dump(const gta6_api_t *api) {
    gta6_handle_t vh = { 0ULL, 0ULL };
    uint64_t vp = get_current_veh_ptr(api, &vh);
    if (!vp) {
        if (g_vt.menu.open) g6_menu_close_with_toast(&g_vt.menu, api, "VICE TUNER", "Get inside a vehicle first!", 2.5f);
        else if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "VICE TUNER", "Get inside a vehicle first!", 2.5f);
        return;
    }
    g6_fix_vehicle_deformation(api, vh);
    uint64_t core = g6_vehicle_get_core_handling(api, vp);

    char buf[200], tmp[24];
    char *p = buf, *end = buf + sizeof(buf) - 1u;
    p = g6_menu_append(p, end, "Repaired! Preset=");
    p = g6_menu_append(p, end, PRESETS[g_vt.preset_idx % NUM_PRESETS].name);
    if (core) {
        p = g6_menu_append(p, end, "\ntop=");
        g6_f32_to_str(tmp, *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_TOP_SPEED), 1);
        p = g6_menu_append(p, end, tmp);
        p = g6_menu_append(p, end, " mass=");
        g6_f32_to_str(tmp, *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_MASS), 1);
        p = g6_menu_append(p, end, tmp);
        p = g6_menu_append(p, end, " comZ=");
        g6_f32_to_str(tmp, *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_COM_VEC + 8u), 2);
        p = g6_menu_append(p, end, tmp);
    }
    *p = '\0';
    api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
    api->log(buf);
    if (g_vt.menu.open) g6_menu_close_with_toast(&g_vt.menu, api, "VICE TUNER GARAGE", buf, 4.5f);
    else if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "VICE TUNER GARAGE", buf, 4.5f);
}

static void apply_preset(tuner_state_t *st, uint32_t idx) {
    idx %= NUM_PRESETS;
    st->preset_idx = idx;
    const tuner_preset_t *pr = &PRESETS[idx];
    st->speed_mult = pr->speed_mult;
    st->turbo_mult = pr->turbo_mult;
    st->brake_mult = pr->brake_mult;
    st->downforce  = pr->downforce;
    st->mass_mult  = pr->mass_mult;
    st->com_z_off  = pr->com_z_off;
    st->drift_on   = pr->drift_on;
    if (st->menu.api) apply_to_current_veh(st->menu.api, 0);
}

/* In-game Garage Menu callbacks (R3 + D-Pad Right) */
static void m_preset(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    uint32_t next = (dir < 0) ? (st->preset_idx + NUM_PRESETS - 1u) : (st->preset_idx + 1u);
    apply_preset(st, next);
}
static void m_speed(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->speed_mult += (dir < 0) ? -0.25f : 0.25f;
    if (st->speed_mult > 3.01f) st->speed_mult = 0.50f;
    if (st->speed_mult < 0.49f) st->speed_mult = 3.00f;
    if (st->menu.api) apply_to_current_veh(st->menu.api, 0);
}
static void m_turbo(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->turbo_mult += (dir < 0) ? -0.25f : 0.25f;
    if (st->turbo_mult > 3.01f) st->turbo_mult = 0.0f;
    if (st->turbo_mult < -0.01f) st->turbo_mult = 3.0f;
}
static void m_brake(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->brake_mult += (dir < 0) ? -0.25f : 0.25f;
    if (st->brake_mult > 3.01f) st->brake_mult = 0.0f;
    if (st->brake_mult < -0.01f) st->brake_mult = 3.0f;
}
static void m_downforce(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->downforce += (dir < 0) ? -0.25f : 0.25f;
    if (st->downforce > 3.01f) st->downforce = 0.0f;
    if (st->downforce < -0.01f) st->downforce = 3.0f;
}
static void m_drift(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    st->drift_on = !st->drift_on;
    if (st->menu.api) apply_to_current_veh(st->menu.api, 0);
}
static void m_mass(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->mass_mult += (dir < 0) ? -0.50f : 0.50f;
    if (st->mass_mult > 4.01f) st->mass_mult = 0.50f;
    if (st->mass_mult < 0.49f) st->mass_mult = 4.00f;
    if (st->menu.api) apply_to_current_veh(st->menu.api, 0);
}
static void m_comz(int dir, void *u) {
    tuner_state_t *st = (tuner_state_t *)u;
    st->com_z_off += (dir < 0) ? -0.10f : 0.10f;
    if (st->com_z_off > 0.41f) st->com_z_off = -0.60f;
    if (st->com_z_off < -0.61f) st->com_z_off = 0.40f;
    if (st->menu.api) apply_to_current_veh(st->menu.api, 0);
}
static void m_autofix(int dir, void *u) { (void)dir; ((tuner_state_t *)u)->autofix_on ^= 1; }
static void m_hud(int dir, void *u)     { (void)dir; ((tuner_state_t *)u)->hud_on ^= 1; }
static void m_repair(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    if (st->menu.api) repair_and_dump(st->menu.api);
}
static void m_restore(int dir, void *u) {
    (void)dir;
    tuner_state_t *st = (tuner_state_t *)u;
    if (st->menu.api) restore_all_saved(st->menu.api, 1);
}

static const char *g_preset(void *u)    { return PRESETS[((tuner_state_t *)u)->preset_idx % NUM_PRESETS].name; }
static const char *g_speed(void *u)     { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->speed_mult, 2); return g_val_buf; }
static const char *g_turbo(void *u)     { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->turbo_mult, 2); return g_val_buf; }
static const char *g_brake(void *u)     { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->brake_mult, 2); return g_val_buf; }
static const char *g_downforce(void *u) { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->downforce, 2);  return g_val_buf; }
static const char *g_drift(void *u)     { return ((tuner_state_t *)u)->drift_on   ? "ON" : "OFF"; }
static const char *g_mass(void *u)      { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->mass_mult, 2);  return g_val_buf; }
static const char *g_comz(void *u)      { g6_f32_to_str(g_val_buf, ((tuner_state_t *)u)->com_z_off, 2);  return g_val_buf; }
static const char *g_autofix(void *u)   { return ((tuner_state_t *)u)->autofix_on ? "ON" : "OFF"; }
static const char *g_hud(void *u)       { return ((tuner_state_t *)u)->hud_on     ? "ON" : "OFF"; }

static const g6_menu_item_t TUNER_ITEMS[] = {
    { "Preset: ",              g_preset,    m_preset    },
    { "Top Speed Mult: ",      g_speed,     m_speed     },
    { "Turbo Accel: ",         g_turbo,     m_turbo     },
    { "Super Brakes: ",        g_brake,     m_brake     },
    { "Downforce Grip: ",      g_downforce, m_downforce },
    { "Drift Mode: ",          g_drift,     m_drift     },
    { "Mass Mult: ",           g_mass,      m_mass      },
    { "CoM Z Offset: ",        g_comz,      m_comz      },
    { "Auto-Fix Body: ",       g_autofix,   m_autofix   },
    { "Telemetry HUD: ",       g_hud,       m_hud       },
    { "Repair & Dump Info",    NULL,        m_repair    },
    { "Restore Stock",         NULL,        m_restore   },
};

static int vt_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_vt, 0, sizeof(g_vt));
    g_vt.speed_mult = 1.0f;
    g_vt.mass_mult  = 1.0f;
    g_vt.hud_on     = 0;
    *ctx = &g_vt;

    uint64_t base = api->eboot_base;
    g_vt.sl_speed = g6_settings_register_float_slider(
        base, TUNER_TAG, "Car Top Speed Mult", "CHandlingData top speed multiplier (0.5x - 3.0x)",
        1.0f, 0.5f, 3.0f, 0.1f, G6_EXT_FLAG_PLUGIN);
    g_vt.sl_turbo = g6_settings_register_float_slider(
        base, TUNER_TAG, "Car Turbo Accel", "Live Havok forward thrust while holding R2 (0.0x - 3.0x)",
        0.0f, 0.0f, 3.0f, 0.25f, G6_EXT_FLAG_PLUGIN);
    g_vt.sl_downforce = g6_settings_register_float_slider(
        base, TUNER_TAG, "Car Downforce Grip", "Live aerodynamic downforce gluing car to corners (0.0x - 3.0x)",
        0.0f, 0.0f, 3.0f, 0.25f, G6_EXT_FLAG_PLUGIN);
    g_vt.tg_drift = g6_settings_register_toggle(
        base, TUNER_TAG, "Car Drift Mode", "Lowers yaw inertia & adds smooth rear-slide drift physics",
        0u, G6_EXT_FLAG_PLUGIN);
    g_vt.tg_autofix = g6_settings_register_toggle(
        base, TUNER_TAG, "Car Auto-Fix", "Automatically repairs vehicle body deformation while driving",
        0u, G6_EXT_FLAG_PLUGIN);
    g_vt.act_restore = g6_settings_register_action(
        base, TUNER_TAG, "Restore Car Stock", "Restore original handling & reset all tuner multipliers",
        G6_EXT_FLAG_PLUGIN);

    g6_menu_init(&g_vt.menu, "VICE TUNER GARAGE", "L/R: Tune  X: Apply  L3: Nitro",
                 TUNER_ITEMS, (uint32_t)(sizeof(TUNER_ITEMS) / sizeof(TUNER_ITEMS[0])),
                 G6_BTN_R1, G6_BTN_RIGHT, &g_vt);
    api->log("[vice_tuner] v2.3.0 ready (Settings->MOD OPTIONS, R1+Right Garage, L3 Nitro)");
    return 0;
}

static void vt_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    tuner_state_t *st = (tuner_state_t *)ctx;
    g6_menu_pad(&st->menu, pad);
    if (!pad->connected) {
        st->l3_hold = 0u;
        __atomic_store_n(&st->pad_r2, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->pad_l2, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->pad_lx, 128u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->pad_nitro, 0u, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&st->pad_r2, (uint32_t)pad->r2, __ATOMIC_RELEASE);
    __atomic_store_n(&st->pad_l2, (uint32_t)pad->l2, __ATOMIC_RELEASE);
    __atomic_store_n(&st->pad_lx, (uint32_t)pad->lx, __ATOMIC_RELEASE);
    /* Hold L3 ~200ms while driving (excluding combos; keep R2/L2 allowed!) for Nitro Boost */
    uint32_t nitro = 0u;
    if (!st->menu.open && (pad->buttons & G6_BTN_L3) &&
        !(pad->buttons & (G6_BTN_R1 | G6_BTN_L1 | G6_BTN_R3 | G6_BTN_DPAD |
                          G6_BTN_CROSS | G6_BTN_CIRCLE | G6_BTN_TRIANGLE | G6_BTN_SQUARE))) {
        if (st->l3_hold < 6u) st->l3_hold++;
        if (st->l3_hold >= 6u) nitro = 1u;
    } else {
        st->l3_hold = 0u;
    }
    __atomic_store_n(&st->pad_nitro, nitro, __ATOMIC_RELEASE);
}

static void vt_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    tuner_state_t *st = (tuner_state_t *)ctx;
    uint64_t base = api->eboot_base;

    g6_menu_tick(&st->menu, api);

    /* Sync all 6 Settings -> MOD OPTIONS controls */
    if (st->sl_speed >= 0) {
        float v = 1.0f; uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_speed, &v, &seq) == 0 && seq != st->seq_speed) {
            st->seq_speed = seq;
            if (v >= 0.4f && v <= 3.1f) { st->speed_mult = v; st->pending_apply = 1; }
        }
    }
    if (st->sl_turbo >= 0) {
        float v = 0.0f; uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_turbo, &v, &seq) == 0 && seq != st->seq_turbo) {
            st->seq_turbo = seq;
            if (v >= 0.0f && v <= 3.1f) st->turbo_mult = v;
        }
    }
    if (st->sl_downforce >= 0) {
        float v = 0.0f; uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_downforce, &v, &seq) == 0 && seq != st->seq_downforce) {
            st->seq_downforce = seq;
            if (v >= 0.0f && v <= 3.1f) st->downforce = v;
        }
    }
    if (st->tg_drift >= 0) {
        uint32_t seq = 0u;
        int v = g6_settings_read_toggle(base, st->tg_drift, &seq);
        if (v >= 0 && seq != st->seq_drift) {
            st->seq_drift = seq;
            st->drift_on = v ? 1 : 0;
            st->pending_apply = 1;
        }
    }
    if (st->tg_autofix >= 0) {
        uint32_t seq = 0u;
        int v = g6_settings_read_toggle(base, st->tg_autofix, &seq);
        if (v >= 0 && seq != st->seq_autofix) {
            st->seq_autofix = seq;
            st->autofix_on = v ? 1 : 0;
        }
    }
    if (st->act_restore >= 0 && g6_settings_poll_action(base, st->act_restore, &st->seq_restore)) {
        st->pending_restore = 1;
        api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
    }

    if (fr->paused || !fr->local_ped || fr->ped_dead) return;

    if (st->pending_restore) {
        st->pending_restore = 0;
        restore_all_saved(api, 1);
    }
    if (st->pending_apply) {
        st->pending_apply = 0;
        apply_to_current_veh(api, 1);
    }

    gta6_handle_t vh = { 0ULL, 0ULL };
    uint64_t vp = get_current_veh_ptr(api, &vh);
    if (!vp) {
        st->last_veh_ptr = 0ULL;
        st->speed_mps    = 0.0f;
        return;
    }

    /* Frame-rate-independent dt from GET_FRAME_TIME, clamped [0.008s, 0.10s] */
    uint64_t dummy = 0ULL;
    union { uint32_t u; float f; } dt_u = { (uint32_t)api->nat(G6_NAT_GET_FRAME_TIME, &dummy) };
    float dt = (g6_f32_finite(dt_u.f) && dt_u.f > 0.0f) ? g6_clampf(dt_u.f, 0.008f, 0.10f) : (1.0f / 30.0f);
    float sc = dt * 30.0f;

    /* Auto-apply active CHandlingData tune when entering a new vehicle */
    g6_vec4_t cur = g6_entity_get_pos_fast(vp);
    if (vp != st->last_veh_ptr) {
        st->last_veh_ptr = vp;
        st->prev_pos[0]  = cur.x;
        st->prev_pos[1]  = cur.y;
        st->prev_pos[2]  = cur.z;
        st->speed_mps    = 0.0f;
        if (st->speed_mult != 1.0f || st->mass_mult != 1.0f || st->com_z_off != 0.0f || st->drift_on) {
            apply_to_current_veh(api, 1);
        }
    } else {
        float dx = cur.x - st->prev_pos[0];
        float dy = cur.y - st->prev_pos[1];
        float dz = cur.z - st->prev_pos[2];
        float step_mps = vt_sqrtf(dx * dx + dy * dy + dz * dz) / dt;
        if (step_mps <= 150.0f) st->speed_mps = st->speed_mps * 0.75f + step_mps * 0.25f;
        st->prev_pos[0] = cur.x;
        st->prev_pos[1] = cur.y;
        st->prev_pos[2] = cur.z;
    }

    /* Read vehicle forward direction in world space (exact live-verified vector) */
    g6_vec4_t fwd = { 0.0f, 1.0f, 0.0f, 0.0f };
    api->nat_out(G6_NAT_GET_ENTITY_FWD_VEC, &vh, &fwd);

    uint32_t r2    = __atomic_load_n(&st->pad_r2, __ATOMIC_ACQUIRE);
    uint32_t l2    = __atomic_load_n(&st->pad_l2, __ATOMIC_ACQUIRE);
    uint32_t lx    = __atomic_load_n(&st->pad_lx, __ATOMIC_ACQUIRE);
    uint32_t nitro = __atomic_load_n(&st->pad_nitro, __ATOMIC_ACQUIRE);

    float fx = 0.0f, fy = 0.0f, fz = 0.0f;

    /* Live Turbo Acceleration (R2 throttle thrust, capped by speed_mult) */
    float max_mps = 52.0f * st->speed_mult;
    if (st->turbo_mult > 0.01f && r2 > 30u && st->speed_mps < max_mps) {
        float thr = (float)(r2 - 30u) / 225.0f;
        float boost = st->turbo_mult * thr * 0.55f * sc;
        fx += fwd.x * boost;
        fy += fwd.y * boost;
        fz += fwd.z * boost;
    }

    /* Instant L3 Nitro Boost */
    if (nitro && st->speed_mps < max_mps * 1.45f) {
        fx += fwd.x * 1.45f * sc;
        fy += fwd.y * 1.45f * sc;
        fz += fwd.z * 0.35f * sc;
        g6_set_pad_shake(api, 60, 180);
    }

    /* Super Brakes (L2 while moving fast) */
    if (st->brake_mult > 0.01f && l2 > 35u && st->speed_mps > 3.5f) {
        float brk = ((float)(l2 - 35u) / 220.0f) * st->brake_mult * 0.65f * sc;
        fx -= fwd.x * brk;
        fy -= fwd.y * brk;
    }

    /* Aerodynamic Downforce Grip (scales with speed, glues tires to road) */
    if (st->downforce > 0.01f && st->speed_mps > 4.0f) {
        float sp_f = st->speed_mps / 40.0f;
        if (sp_f > 2.0f) sp_f = 2.0f;
        fz -= st->downforce * sp_f * 0.42f * sc;
    }

    if (fx != 0.0f || fy != 0.0f || fz != 0.0f) {
        g6_apply_force_to_entity(api, vh, 1, fx, fy, fz,
                                 0.0f, 0.0f, 0.0f, 0, 0, 0, 1, 0, 1);
    }

    /* Drift Mode: smooth rear-end lateral whip when steering hard under throttle */
    if (st->drift_on && r2 > 45u && st->speed_mps > 5.0f) {
        float steer = ((float)lx - 128.0f) / 128.0f;
        if (steer > 0.30f || steer < -0.30f) {
            /* Right vector in XY plane = (fwd.y, -fwd.x) */
            float side = -steer * 0.32f * sc;
            g6_apply_force_to_entity(api, vh, 1,
                                     fwd.y * side, -fwd.x * side, 0.0f,
                                     -fwd.x * 1.6f, -fwd.y * 1.6f, 0.0f,
                                     0, 0, 0, 1, 0, 1);
        }
    }

    /* Auto-Fix Body Deformation */
    if (st->autofix_on && (++st->autofix_ticks >= 30u)) {
        st->autofix_ticks = 0u;
        g6_fix_vehicle_deformation(api, vh);
    }

    /* Quiet bottom-center Telemetry HUD & Nitro hairline */
    if ((nitro || st->hud_on) && g6_draw_guard_begin(api, &st->draw_guard, fr->game_frame)) {
        if (nitro) {
            uint32_t ph = fr->script_frame & 15u;
            int na = 120 + (int)(((ph < 8u) ? ph : (15u - ph)) * 10u);
            g6_draw_rect(api, 0.5f, 0.945f, 0.14f, 0.003f, 65, 225, 255, na);
        }
        if (st->hud_on) {
            if (nitro) {
                g6_draw_banner_micro_ex(api, "NITRO", 0.5f, 0.958f, 0.0135f, 242, 242, 238, 205, 56);
            } else {
                uint32_t mph = (uint32_t)(st->speed_mps * 2.237f + 0.5f);
                char line[40], num[16];
                char *p = line, *end = line + sizeof(line) - 1u;
                g6_f32_to_str(num, (float)mph, 0);
                p = g6_menu_append(p, end, num);
                p = g6_menu_append(p, end, " mph ");
                p = g6_menu_append(p, end, st->drift_on ? "DRIFT" : PRESETS[st->preset_idx % NUM_PRESETS].name);
                *p = '\0';
                g6_draw_banner_micro_ex(api, line, 0.5f, 0.958f, 0.0135f, 242, 242, 238, 205, 56);
            }
        }
    }
}

static void vt_unload(const gta6_api_t *api, void *ctx) {
    tuner_state_t *st = (tuner_state_t *)ctx;
    uint64_t base = api->eboot_base;
    g6_menu_unload(&st->menu, api);
    restore_all_saved(api, 0);
    g6_settings_unregister_toggle(base, st->sl_speed,     TUNER_TAG);
    g6_settings_unregister_toggle(base, st->sl_turbo,     TUNER_TAG);
    g6_settings_unregister_toggle(base, st->sl_downforce, TUNER_TAG);
    g6_settings_unregister_toggle(base, st->tg_drift,     TUNER_TAG);
    g6_settings_unregister_toggle(base, st->tg_autofix,   TUNER_TAG);
    g6_settings_unregister_toggle(base, st->act_restore,  TUNER_TAG);
}

G6MOD_DEFINE(
    .name        = "Vice Tuner",
    .version     = "2.3.0",
    .author      = "ClumsyPandali",
    .description = "Deep car tuner: Presets, Top Speed, Turbo Accel, Super Brakes, Downforce, Drift Mode, Auto-Fix, L3 Nitro! Menu: R1+Right.",
    .on_init     = vt_init,
    .on_pad      = vt_pad,
    .on_tick     = vt_tick,
    .on_unload   = vt_unload,
);
