/* SPDX-License-Identifier: MIT
 * vehicle_spawner.c — GTA VI PS5 (.g6mod) 56-Vehicle Categorized Spawner & Garage v2.1.0!
 *
 * Open OEM Type 1 Menu with R3 + D-Pad Right:
 *   - 8 Categories (56 curated vehicles from models.h) via 0x06DDD370
 *   - Vehicle-aware spawn offset, -200m fallback ground snap & named spawn toast
 *   - Fix & Full Heal Car, Nitro Boost (55 m/s), and Toggle Engine On/Off
 */
#include <gta6/sdk.h>

typedef struct {
    const char *name;
    uint64_t    hash;
    float       dist;
} veh_entry_t;

typedef struct {
    const char        *label;
    const veh_entry_t *items;
    uint32_t           count;
} veh_cat_t;

static const veh_entry_t V_SUPER[] = {
    { "Emerus",           G6_VEH_EMERUS,    6.0f },
    { "Thrax",            G6_VEH_THRAX,     6.0f },
    { "Furia",            G6_VEH_FURIA,     6.0f },
    { "Zorrusso",         G6_VEH_ZORRUSSO,  6.0f },
    { "Tempesta",         G6_VEH_TEMPESTA,  6.0f },
    { "Itali RSX",        G6_VEH_ITALIRSX,  6.0f },
    { "Cheetah Classic",  G6_VEH_CHEETAH2,  6.0f },
};
static const veh_entry_t V_SPORTS[] = {
    { "Banshee",          G6_VEH_BANSHEE,   6.0f },
    { "Comet S2",         G6_VEH_COMET7,    6.0f },
    { "Coquette D10",     G6_VEH_COQUETTE4, 6.0f },
    { "Cypher",           G6_VEH_CYPHER,    6.0f },
    { "Elegy RH8",        G6_VEH_ELEGY,     6.0f },
    { "Growler",          G6_VEH_GROWLER,   6.0f },
    { "Jugular",          G6_VEH_JUGULAR,   6.0f },
    { "Infernus Classic", G6_VEH_INFERNUS2, 6.0f },
};
static const veh_entry_t V_MUSCLE[] = {
    { "Dominator GT",     G6_VEH_DOMINATOR9, 6.0f },
    { "Buffalo STX",      G6_VEH_BUFFALO6,   6.0f },
    { "Gauntlet Hellfire",G6_VEH_GAUNTLET5,  6.0f },
    { "Buccaneer",        G6_VEH_BUCCANEER,  6.0f },
    { "Deviant",          G6_VEH_DEVIANT,    6.0f },
    { "Impaler SZ",       G6_VEH_IMPALER6,   6.0f },
    { "Vigero ZX",        G6_VEH_VIGERO3,    6.0f },
    { "Hermes",           G6_VEH_HERMES,     6.0f },
};
static const veh_entry_t V_SUV[] = {
    { "Bison 900",        G6_VEH_BISON900,    7.0f },
    { "Toros",            G6_VEH_TOROS,       7.0f },
    { "Caracara 4x4",     G6_VEH_CARACARA4X4, 7.5f },
    { "Kamacho",          G6_VEH_KAMACHO,     7.5f },
    { "Sandking XT",      G6_VEH_SANDKINGXT,  8.0f },
    { "Jubilee",          G6_VEH_JUBILEE,     7.0f },
    { "Patriot Mil-Spec", G6_VEH_PATRIOT3,    7.5f },
    { "Marshall",         G6_VEH_MARSHALL,    9.5f },
};
static const veh_entry_t V_BIKES[] = {
    { "Double-T",         G6_VEH_DOUBLE,      4.5f },
    { "Carbon RS",        G6_VEH_CARBONRS,    4.5f },
    { "Manchez",          G6_VEH_MANCHEZ,     4.5f },
    { "Cliffhanger",      G6_VEH_CLIFFHANGER, 4.5f },
    { "Sanchez",          G6_VEH_SANCHEZ,     4.5f },
    { "Blazer Street",    G6_VEH_BLAZER4,     5.0f },
};
static const veh_entry_t V_MIL[] = {
    { "Rhino Tank",       G6_VEH_RHINO,       9.5f },
    { "APC",              G6_VEH_APC,         8.5f },
    { "Police Riot",      G6_VEH_RIOT,        8.0f },
    { "Stockade",         G6_VEH_STOCKADE,    8.5f },
    { "Ambulance",        G6_VEH_AMBULANCE2,  8.0f },
    { "Fire Truck",       G6_VEH_FIRETRUK2,   9.0f },
};
static const veh_entry_t V_AIR[] = {
    { "P-996 Lazer",      G6_VEH_LAZER,       15.0f },
    { "Buzzard",          G6_VEH_BUZZARD,     11.0f },
    { "Jet",              G6_VEH_JET2,        16.0f },
    { "Valkyrie",         G6_VEH_VALKYRIE,    12.0f },
    { "Sea Sparrow",      G6_VEH_SEASPARROW,  10.0f },
    { "SuperVolito",      G6_VEH_SUPERVOLITO, 12.0f },
    { "Nimbus",           G6_VEH_NIMBUS,      15.0f },
};
static const veh_entry_t V_BOATS[] = {
    { "Seashark",         G6_VEH_SEASHARK,    5.5f },
    { "Squalo",           G6_VEH_SQUALO,      8.0f },
    { "Dinghy",           G6_VEH_DINGHY,      7.5f },
    { "Marquis",          G6_VEH_MARQUIS,     12.0f },
    { "Pontoon",          G6_VEH_PONTOON,     9.0f },
    { "Seacab",           G6_VEH_SEACAB,      8.5f },
};

static const veh_cat_t CATS[8] = {
    { "Super",         V_SUPER,  7u },
    { "Sports",        V_SPORTS, 8u },
    { "Muscle",        V_MUSCLE, 8u },
    { "SUV & Truck",   V_SUV,    8u },
    { "Bikes",         V_BIKES,  6u },
    { "Emergency/Mil", V_MIL,    6u },
    { "Aircraft",      V_AIR,    7u },
    { "Boats",         V_BOATS,  6u },
};

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          cat_idx;
    uint32_t          veh_idx;
    uint32_t          engine_on;
    char              msg[64];
} spawner_t;

static spawner_t g_sp;

static const veh_cat_t *cur_cat(const spawner_t *sp) { return &CATS[sp->cat_idx & 7u]; }
static const veh_entry_t *cur_veh_ent(const spawner_t *sp) {
    const veh_cat_t *c = cur_cat(sp);
    return &c->items[sp->veh_idx % c->count];
}
static const char *get_cat_name(void *u) { return cur_cat((const spawner_t *)u)->label; }
static const char *get_veh_name(void *u) { return cur_veh_ent((const spawner_t *)u)->name; }

static void spawn_selected(spawner_t *sp) {
    const gta6_api_t  *api = sp->api;
    const veh_entry_t *v   = cur_veh_ent(sp);
    gta6_handle_t ped = g6_player_ped_id(api);
    if (ped.lo == 0ULL) return;

    gta6_handle_t cur_v = g6_get_vehicle_ped_is_in(api, ped, 0);
    gta6_handle_t ref   = (cur_v.lo != 0ULL) ? cur_v : ped;
    float dist = v->dist + ((cur_v.lo != 0ULL) ? 5.5f : 0.0f);

    g6_vec4_t pos = g6_get_entity_coords(api, ref, 1);
    g6_vec4_t fwd = g6_get_entity_forward_vec(api, ref);
    float hdg = g6_get_entity_heading(api, ref);
    float x = pos.x + fwd.x * dist;
    float y = pos.y + fwd.y * dist;
    float gz = 0.0f;
    float z = g6_get_ground_z(api, x, y, pos.z + 2.0f, &gz) ? (gz + 1.0f) : -200.0f;

    uint32_t st = 0u;
    g6_create_vehicle_raw(api, v->hash, x, y, z, hdg, &st);

    if (st == G6_VEH_ST_QUEUED) {
        api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
        g6_set_pad_shake(api, 140, 180);
        char *p = sp->msg, *e = sp->msg + sizeof(sp->msg) - 1u;
        p = g6_str_append(p, e, "Spawning ");
        p = g6_str_append(p, e, v->name);
        p = g6_str_append(p, e, "...");
        *p = '\0';
        g6_menu_close_with_toast(&sp->menu, api, "VEHICLE SPAWNER", sp->msg, 2.5f);
        api->log(sp->msg);
        return;
    }
    const char *why = "Engine rejected the request.";
    if (st == G6_VEH_ST_QUEUE_FULL)         why = "Spawn queue busy. Try again.";
    else if (st == G6_VEH_ST_BAD_REQUEST)   why = "Bad model/position or vehicle limit.";
    else if (st == G6_VEH_ST_NOT_A_VEHICLE) why = "Model is not a vehicle.";
    g6_menu_close_with_toast(&sp->menu, api, "VEHICLE SPAWNER", why, 2.5f);
    api->log(why);
}

static void exec_cycle_cat(int dir, void *u) {
    spawner_t *sp = (spawner_t *)u;
    if (dir == 0) { spawn_selected(sp); return; }
    sp->cat_idx = (sp->cat_idx + ((dir < 0) ? 7u : 1u)) & 7u;
    sp->veh_idx = 0u;
}

static void exec_cycle_veh(int dir, void *u) {
    spawner_t *sp = (spawner_t *)u;
    if (dir == 0) { spawn_selected(sp); return; }
    uint32_t n = cur_cat(sp)->count;
    sp->veh_idx = (sp->veh_idx + ((dir < 0) ? (n - 1u) : 1u)) % n;
}

static gta6_handle_t require_veh(spawner_t *sp) {
    gta6_handle_t ped = g6_player_ped_id(sp->api);
    gta6_handle_t veh = (ped.lo != 0ULL) ? g6_get_vehicle_ped_is_in(sp->api, ped, 0) : (gta6_handle_t){0ULL, 0ULL};
    if (veh.lo == 0ULL) {
        g6_menu_close_with_toast(&sp->menu, sp->api, "VEHICLE SPAWNER", "Get into a vehicle first!", 2.5f);
    }
    return veh;
}

static void exec_fix_car(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t veh = require_veh(sp);
    if (veh.lo == 0ULL) return;
    g6_fix_vehicle_deformation(sp->api, veh);
    int32_t mx = g6_get_entity_max_health(sp->api, veh);
    if (mx > 0) g6_set_entity_health(sp->api, veh, mx);
    g6_set_pad_shake(sp->api, 120, 140);
    g6_menu_close_with_toast(&sp->menu, sp->api, "VEHICLE SPAWNER", "Vehicle repaired & healed!", 2.0f);
}

static void exec_boost(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t veh = require_veh(sp);
    if (veh.lo == 0ULL) return;
    g6_set_vehicle_forward_speed(sp->api, veh, 55.0f);
    g6_set_pad_shake(sp->api, 220, 240);
    sp->api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
}

static void exec_engine(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t veh = require_veh(sp);
    if (veh.lo == 0ULL) return;
    sp->engine_on ^= 1u;
    g6_set_vehicle_engine_on(sp->api, veh, (int)sp->engine_on, 1, 0);
}

static const g6_menu_item_t ITEMS[] = {
    { "Category: ",              get_cat_name, exec_cycle_cat },
    { "Spawn (L/R, X): ",        get_veh_name, exec_cycle_veh },
    { "Fix & Heal Car",          NULL,         exec_fix_car   },
    { "Nitro Boost (55 m/s)",    NULL,         exec_boost     },
    { "Toggle Engine (On/Off)",  NULL,         exec_engine    },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_sp, 0, sizeof(g_sp));
    g_sp.api       = api;
    g_sp.engine_on = 1u;
    g6_menu_init(&g_sp.menu,
                 "VEHICLE SPAWNER",
                 "L/R: Pick  X: Spawn  O: Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_R3, G6_BTN_RIGHT, &g_sp);
    *ctx = &g_sp;
    api->log("[vehicle_spawner] v2.1.0 ready (56 vehicles / 8 categories, R3 + D-Pad Right)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((spawner_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    (void)fr;
    g6_menu_tick(&((spawner_t *)ctx)->menu, api);
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    g6_menu_unload(&((spawner_t *)ctx)->menu, api);
}

G6MOD_DEFINE(
    .name        = "vehicle_spawner",
    .version     = "2.1.0",
    .author      = "ClumsyPandali",
    .description = "Spawn 56 curated vehicles across 8 categories in front of you, heal/fix body, nitro & engine toggle. Menu: R3+Right.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);
