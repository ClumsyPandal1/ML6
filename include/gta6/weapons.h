/* SPDX-License-Identifier: MIT
 * ML6 SDK — Verified Weapon Wheel, Inventory, CItemInfo, CItemDatabase &
 * Promise-Free Direct Weapon Giving for GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * IMPORTANT: Weapon natives & inventory APIs take 32-bit JOAAT weapon/item hashes
 * (G6_WPN_HASH_*), NOT the 64-bit Murmur3 prop model hashes in <gta6/models.h>.
 *
 * PROMISE-FREE WEAPON GIVING:
 *   Do NOT invoke the raw script native G6_NAT_GIVE_WEAPON_TO_PED (0x06D860F0) from a plugin
 *   (it binds a script promise via 0x032DB970 after calling the engine function).
 *   Instead use g6_give_weapon_direct(), which calls the underlying pure C++ engine function
 *   AddWeaponToInventory (0x03914BF0) directly — verified zero script promises and zero
 *   scrThread TLS reads across 170 reachable callees!
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/memory_map.h>
#include <gta6/natives.h>
#include <gta6/pools.h>

/* ==================== Weapon Wheel (hud_quick_select) ==================== */
#define G6_UIAPP_WEAPON_WHEEL           0x2C790E9Cu /* joaat("hud_quick_select") */
#define G6_FN_IS_WEAPON_WHEEL_OPEN_RVA  0x047EA450u /* bool(void) */
#define G6_WHEEL_EXTRA_FLAG_RVA         0x0D827498u /* *(u8*)(*(base+rva)+0x0C) */
#define G6_EQUIP_ATTACH_TABLE_RVA       0x09E5E480u /* attach_slot -> equip slot index (0/1 for hands) */

/* ==================== Live Item & Weapon Registries ==================== */
/* Registry A: CItemInfo pool registry (binary-searched by u32 m_Hash @ +0x1C) */
#define G6_ITEM_REGISTRY_RVA            0x0D827420u /* R=*(rva); n=u32[R+0x14]; arr=*(R+0x18) */
#define G6_ITEM_PRESETS_RVA             0x0D827428u /* Preset registry, same layout */
#define G6_ITEM_POOL_BASE_RVA           0x0E67DAC0u /* item = *(base+rva) + arr[i]; hash = u32[item+0x1C] */
#define G6_FN_FIND_ITEM_INFO_RVA        0x01AD7BE0u /* CItemInfo*(u32 hash) */

/* Registry B: CItemDatabase (catalog @ db+0x58 stride 0x68; UI labels/icons @ db+0x110 stride 0x30) */
#define G6_ITEM_DATABASE_RVA            0x0DCEDB10u /* *(void**)(base + rva) */
#define G6_ITEM_DATABASE_MTX_RVA        0x0E6B6F10u /* sysCriticalSectionToken */

/* Hub v7 lock-free custom TextDb::Find slots (3 spare hashes: 0x6647363D..0x6647363F) */
#define G6_TEXT_CUSTOM_BASE_HASH        0x6647363Du
#define G6_TEXT_CUSTOM_COUNT            3u
#define G6_TEXT_ENTRIES_OFF             0x0AF0u     /* offsetof(g6_settings_ui_t, text_entries) */
#define G6_TEXT_CUSTOM_SLOT0            61u         /* 61..63 inside ui->text_entries[64] */
#define G6_TEXT_CUSTOM_HASH(idx)        (G6_TEXT_CUSTOM_BASE_HASH + (uint32_t)(idx))

/* CItemDatabase+0x110 LabelGroup type hashes (disassembly, JOAAT & live-PS5 verified) */
#define G6_LABEL_TYPE_LABEL             0x73186832u /* joaat("LABEL_TYPE_LABEL") — primary Wheel name */
#define G6_LABEL_TYPE_ALT_NAME          0x00DCA6E6u /* joaat("LABEL_TYPE_ALT_NAME") — short/alt name */
#define G6_LABEL_TYPE_DESC              0x6BB4C3BCu /* joaat("LABEL_TYPE_DESC") — Wheel description */
#define G6_LABEL_TYPE_ALT_DESC          0x6226C767u /* joaat("LABEL_TYPE_ALT_DESC") — alt description */
#define G6_LABEL_TYPE_BRAND             0x5AE7CC58u /* joaat("LABEL_TYPE_BRAND") — Manufacturer brand */
#define G6_LABEL_TYPE_TICKER            0x1E32A1BBu /* joaat("LABEL_TYPE_TICKER") — HUD/ticker label */
#define G6_LABEL_TYPE_UI_ALT            G6_LABEL_TYPE_TICKER /* backward-compat alias */
#define G6_LABEL_TYPE_CLASS             0x52024954u /* joaat("LABEL_TYPE_CLASS") — weapon class label */
#define G6_LABEL_TYPE_UNK_3             0x15E1EF00u /* script-read UI label group (0x06BF5C70) */
#define G6_LABEL_TYPE_UNK_6             0xB1359FD7u /* script-read UI label group (0x06BF5C70) */
#define G6_RENAME_CLASS                 0x00000001u /* flag: also overwrite LABEL_TYPE_CLASS with name_hash */
#define G6_WPN_BK_MAX                   48u

/* ==================== Verified Inventory & Direct Engine Functions ==================== */
#define G6_NAT_GET_INVENTORY_ID         0x06BE1040u /* (handle16 ped) -> i64 invId or -1 */
#define G6_NAT_REMOVE_WEAPON_BY_GUID    0x06D7C6B0u /* (i32 invId, u32[4]* guid) -> i32 */
#define G6_NAT_REMOVE_ALL_PED_AMMO      0x06D7A600u /* (handle16 ped) -> void */
#define G6_NAT_SET_PED_AMMO_BY_TYPE     0x06D7A720u /* (handle16 ped, u32 ammoHash, i32 amt, u32 reason) */
#define G6_NAT_GET_CUR_WPN_ENTITY       0x06D8D560u /* (handle16 ped, i32 attachSlot) -> handle16 */

#define G6_FN_GET_INV_COMP_RVA          0x01ADFF60u /* void*(u32 pedId) -> invComp* (+0x18 = CPedInventory*) */
#define G6_FN_CAN_ADD_ITEM_RVA          0x056E8F60u /* u8(invHelper*, CItemInfo*, u8 bSameInv) */
#define G6_FN_ADD_WEAPON_INV_RVA        0x03914BF0u /* void(u32* outTx, inv+0x190, params*, emptyCb*) */
#define G6_ADD_WEAPON_SENTINEL_RVA      0x0D796260u /* *(u32*) sentinel returned on fail/already-owned */
#define G6_FN_REMOVE_CLASS_ITEMS_RVA    0x03E2C060u /* (u32* out, CPedInventory*, u32 classHash, u32 reason) */
#define G6_FN_REMOVE_ITEM_ENGINE_RVA    0x040490B0u /* (i32* out, inv+0x190, item*, u32 dest=0, u32 reason) */

/* Inventory class, slot & reason hashes */
#define G6_CLASS_WEAPON_ITEM            0x4DD307D3u /* joaat("CWeaponItem") */
#define G6_CLASS_AMMO_ITEM              0x26A8A803u /* joaat("CAmmoItem") */
#define G6_REASON_DEFAULT               0xE4DF46D5u /* joaat("DEFAULT") */
#define G6_SLOTID_NONE                  0xA1212100u /* joaat("SLOTID_NONE") — required by 0x03914BF0 */
#define G6_SLOTID_TOOL                  0xC4DE1C03u /* joaat("SLOTID_TOOL") -> character container [0] */
#define G6_SLOT_WPN_A                   0x1D2757A5u /* on-person weapon_container [1] slot (1st choice) */
#define G6_SLOT_WPN_B                   0x2AE8F328u /* on-person weapon_container [1] slot (2nd choice) */
#define G6_EQUIP_SLOT_VALID(s)          ((uint32_t)(s) <= 17u && ((0x3C003u >> (uint32_t)(s)) & 1u))

/* ==================== Confirmed 32-bit JOAAT Weapon Wheel Groups ==================== */
#define G6_GROUP_PISTOL                 0x18D5FA97u
#define G6_GROUP_REVOLVER               0xBE5B8969u
#define G6_GROUP_REPEATER               0xDC8FB3E9u
#define G6_GROUP_RIFLE                  0x39D5C192u
#define G6_GROUP_SHOTGUN                0x33431399u
#define G6_GROUP_SMG                    0xC6E9A5C5u
#define G6_GROUP_MG                     0x451B04BCu
#define G6_GROUP_SNIPER                 0xB7BBD827u
#define G6_GROUP_MELEE                  0xD49321D4u
#define G6_GROUP_THROWN                 0x5C4C5883u
#define G6_GROUP_STUNGUN                0x29268262u
#define G6_GROUP_UNARMED                0xA00FC1E4u
#define G6_GROUP_HEAVY                  0xA27A4F9Fu
#define G6_GROUP_BOW                    0xB5FD67CDu
#define G6_GROUP_LAUNCHER               0x992827F7u

/* ==================== Verified 32-bit Weapon Hashes ==================== */
/* Code-referenced immediates (eboot.bin) + live-PS5 CItemInfo/CItemDatabase verified hashes */
#define G6_WPN_HASH_UNARMED             0xA2719263u /* WEAPON_UNARMED */
#define G6_WPN_HASH_MELEE_KNIFE         0xDB21AC8Cu /* WEAPON_MELEE_KNIFE */
#define G6_WPN_HASH_FIREEXTINGUISHER    0x060EC506u /* WEAPON_FIREEXTINGUISHER */
#define G6_WPN_HASH_PETROLCAN           0x34A67B97u /* WEAPON_PETROLCAN */
#define G6_WPN_HASH_THROWN_FLASHBANG    0x19CCE48Bu /* WEAPON_THROWN_FLASHBANG */
#define G6_WPN_HASH_THROWN_SMOKEGRENADE 0x0B903927u /* WEAPON_THROWN_SMOKEGRENADE */
#define G6_WPN_HASH_SNOWBALL            0x0787F0BBu /* WEAPON_SNOWBALL */
#define G6_WPN_HASH_MINIGUN             0x42BF8A85u /* WEAPON_MINIGUN */
#define G6_WPN_HASH_LASSO               0x7A8A724Au /* WEAPON_LASSO */
/* Live-PS5 CItemDatabase verified weapon hashes (matched via m_ModelHash!) */
#define G6_WPN_HASH_SPEARGUN            0x9C7767FEu /* GROUP_LAUNCHER, model w_lr_speargun (0x66a4ce75755e9ea6) */
#define G6_WPN_HASH_LAUNCHER_01         0x1FEF3CBDu /* GROUP_LAUNCHER (ui=9), model 0xccddbdc6e0ed4047 */
#define G6_WPN_HASH_LAUNCHER_02         0x7115D13Au /* GROUP_LAUNCHER (ui=9), model 0x86130770c297aee1 */
#define G6_WPN_HASH_STUNGUN_01          0xF591E1D5u /* GROUP_STUNGUN  (ui=6) */
#define G6_WPN_HASH_PISTOL_01           0x5875B5DCu /* GROUP_PISTOL   (ui=9), model 0xe5630237f799a425 */
#define G6_WPN_HASH_PISTOL_02           0x63701876u /* GROUP_PISTOL   (ui=9), model 0x6b23e85e456cdb5f */
#define G6_WPN_HASH_MOLOTOV             0x517AB3F0u /* GROUP_THROWN, model w_ex_molotov_01 */
#define G6_WPN_HASH_GRENADE             0xC24E18BFu /* GROUP_THROWN, model w_ex_grenade_01 */
#define G6_WPN_HASH_KNIFE_01            0x6B992EEEu /* GROUP_MELEE, model w_me_knife_01 */
#define G6_WPN_HASH_MACHETE_01          0xED6E6008u /* GROUP_MELEE, model w_me_machete_01 */
#define G6_WPN_HASH_POOL_CUE            0x25DCBACCu /* GROUP_MELEE, model prop_am_pool_cue_01a */

/* Loadout hashes */
#define G6_LOADOUT_PLAYER               0x6FCB7456u
#define G6_LOADOUT_DEFAULT              0xAFEF2A99u

/* ==================== Native & Direct Engine Structs ==================== */

typedef struct __attribute__((aligned(8))) {
    uint8_t  bFromExistingItem;  /* +0x00: 0 for giving a new weapon */
    uint8_t  _pad01[0x27];       /* +0x01..+0x27: 0 */
    uint8_t  bHasEquipAction;    /* +0x28: 1 = use equipAction (+0x2C); 0 = auto */
    uint8_t  _pad29[3];
    uint32_t equipAction;        /* +0x2C: 1 = holster/add, 2 = equip immediately */
    uint8_t  itemGuid[16];       /* +0x30..+0x3F: 0 */
    uint8_t  destContainer[16];  /* +0x40..+0x4F: 0 = auto-resolve container */
    void    *pickupObject;       /* +0x50: NULL */
    uint32_t ammoTypeOverride;   /* +0x58: 0 = weapon default ammo */
    uint32_t _unk5C;             /* +0x5C: 0 */
    uint32_t presetHash;         /* +0x60: 0 */
    uint32_t weaponHash;         /* +0x64: 32-bit JOAAT weapon hash */
    uint32_t _unk68;             /* +0x68: 0 */
    uint32_t srcInventoryId;     /* +0x6C: 0 = create new item */
    uint32_t addReason;          /* +0x70: G6_REASON_DEFAULT (0xE4DF46D5) */
    int32_t  ammoCount;          /* +0x74: ammo count */
    uint32_t slotIdHash;         /* +0x78: G6_SLOTID_NONE (0xA1212100) — REQUIRED */
    uint32_t slotFullPolicy;     /* +0x7C: 0 = fail, 1 = drop existing, 2 = delete existing */
    uint8_t  _flag80;            /* +0x80: 0 (read as u32 with +0x81..+0x83) */
    uint8_t  bSkipSlotCheck;     /* +0x81: 1 = bypass slot-full check */
    uint8_t  bPendingFlag82;     /* +0x82: 0 */
    uint8_t  _pad83;             /* +0x83: 0 */
} g6_add_weapon_params_t;        /* size = 0x88 (aligned(8) tail padding) */

#ifdef __cplusplus
static_assert(sizeof(g6_add_weapon_params_t) == 0x88u, "g6_add_weapon_params_t size mismatch");
#else
_Static_assert(sizeof(g6_add_weapon_params_t) == 0x88u, "g6_add_weapon_params_t size mismatch");
#endif

typedef struct __attribute__((aligned(16))) {
    uint8_t data[0x68];          /* all zeros => no-op callback */
} g6_empty_weapon_cb_t;

typedef struct {
    uint32_t  active;
    uint32_t  weapon_hash;
    uint32_t  count;
    uint32_t  pad0;
    uint64_t  hash_ptrs[G6_WPN_BK_MAX];    /* pointers to each patched uint32_t textHashes[j] */
    uint32_t  orig_hashes[G6_WPN_BK_MAX];  /* original TextDb hashes for clean revert */
} g6_wpn_label_backup_t;

/* ==================== Custom TextDb::Find Registration (Hub v7) ==================== */

/* Register (or clear with str == NULL) a custom string in Hub v7's lock-free TextDb::Find
 * spare slots (idx = 0..2 -> hashes 0x6647363D..0x6647363F).
 * Verifies Hub v7 + arena_ready + G6SB ready before writing; returns 0u if unavailable or clearing.
 * NOTE: `str` must remain in static/plugin memory until cleared via g6_text_set_custom(api, idx, NULL)! */
static inline uint32_t g6_text_set_custom(const gta6_api_t *api, uint32_t idx, const char *str) {
    if (!api || idx >= G6_TEXT_CUSTOM_COUNT) return 0u;
    uint64_t base = api->eboot_base;
    const volatile uint32_t *hub = (const volatile uint32_t *)(uintptr_t)(base + G6_HUB_BSS_RVA);
    if (hub[0] != 0x47364842u || hub[1] < 7u ||
        __atomic_load_n(&hub[3], __ATOMIC_ACQUIRE) == 0u)
        return 0u;
    const volatile uint32_t *sb = (const volatile uint32_t *)(uintptr_t)(base + G6_SETTINGS_UI_RVA);
    if (sb[0] != 0x42533647u || sb[1] < 2u ||
        __atomic_load_n(&sb[2], __ATOMIC_ACQUIRE) == 0u)
        return 0u;

    typedef struct { void *vtbl; const char *text; } te_t;
    te_t *te = (te_t *)(uintptr_t)(base + G6_SETTINGS_UI_RVA + G6_TEXT_ENTRIES_OFF +
                                   (uint64_t)(G6_TEXT_CUSTOM_SLOT0 + idx) * 16ULL);
    if (str) {
        te->vtbl = (void *)(uintptr_t)(base + G6_TEXT_ENTRY_VTBL_RVA);
        __atomic_store_n(&te->text, str, __ATOMIC_RELEASE);
        return G6_TEXT_CUSTOM_HASH(idx);
    }
    __atomic_store_n(&te->text, (const char *)0, __ATOMIC_RELEASE);
    return 0u;
}

/* ==================== CItemInfo & CItemDatabase Runtime Helpers ==================== */

static inline uint64_t g6_find_item_info(const gta6_api_t *api, uint32_t weapon_hash) {
    uint64_t base = api->eboot_base;
    uint64_t reg  = *(const volatile uint64_t *)(uintptr_t)(base + G6_ITEM_REGISTRY_RVA);
    uint64_t pb   = *(const volatile uint64_t *)(uintptr_t)(base + G6_ITEM_POOL_BASE_RVA);
    if (!g6_pool_ptr_valid(reg) || !g6_pool_ptr_valid(pb)) return 0ULL;
    uint32_t cnt = *(const volatile uint32_t *)(uintptr_t)(reg + 0x14u);
    uint64_t arr = *(const volatile uint64_t *)(uintptr_t)(reg + 0x18u);
    if (cnt == 0u || cnt > 16384u || !g6_pool_ptr_valid(arr)) return 0ULL;

    const volatile uint32_t *offs = (const volatile uint32_t *)(uintptr_t)arr;
    uint8_t sorted = *(const volatile uint8_t *)(uintptr_t)(reg + 0x20u);
    uint8_t dirty  = *(const volatile uint8_t *)(uintptr_t)(reg + 0x21u);
    if (sorted == 1u && dirty != 1u) {
        uint32_t lo = 0u, hi = cnt;
        while (lo < hi) {
            uint32_t mid = lo + ((hi - lo) >> 1);
            uint32_t off = offs[mid];
            if (!off) break;
            uint64_t item = pb + (uint64_t)off;
            uint32_t h = *(const volatile uint32_t *)(uintptr_t)(item + 0x1Cu);
            if (h == weapon_hash) return item;
            if (h < weapon_hash) lo = mid + 1u;
            else hi = mid;
        }
    }
    for (uint32_t i = 0u; i < cnt; ++i) {
        uint32_t off = offs[i];
        if (!off) continue;
        uint64_t item = pb + (uint64_t)off;
        if (*(const volatile uint32_t *)(uintptr_t)(item + 0x1Cu) == weapon_hash) return item;
    }
    return 0ULL;
}

static inline uint64_t g6_find_itemdb_table(const gta6_api_t *api, uint32_t weapon_hash,
                                            uint32_t arr_off, uint32_t cnt_off, uint32_t stride) {
    uint64_t db = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_ITEM_DATABASE_RVA);
    if (!g6_pool_ptr_valid(db)) return 0ULL;
    uint64_t arr = *(const volatile uint64_t *)(uintptr_t)(db + arr_off);
    uint16_t cnt = *(const volatile uint16_t *)(uintptr_t)(db + cnt_off);
    if (!g6_pool_ptr_valid(arr) || cnt == 0u) return 0ULL;

    uint32_t lo = 0u, hi = (uint32_t)cnt;
    while (lo < hi) {
        uint32_t mid = lo + ((hi - lo) >> 1);
        uint64_t e = arr + (uint64_t)mid * (uint64_t)stride;
        uint32_t h = *(const volatile uint32_t *)(uintptr_t)e;
        if (h == weapon_hash) return e;
        if (h < weapon_hash) lo = mid + 1u;
        else hi = mid;
    }
    return 0ULL;
}

static inline uint64_t g6_find_itemdb_catalog(const gta6_api_t *api, uint32_t weapon_hash) {
    return g6_find_itemdb_table(api, weapon_hash, 0x58u, 0x60u, 0x68u);
}

static inline uint64_t g6_find_itemdb_ui(const gta6_api_t *api, uint32_t weapon_hash) {
    return g6_find_itemdb_table(api, weapon_hash, 0x110u, 0x118u, 0x30u);
}

/* Override a weapon's 3D model hash in BOTH CItemDatabase+0x58 and CItemInfo+0x30. */
static inline int g6_weapon_set_model(const gta6_api_t *api, uint32_t weapon_hash,
                                      uint64_t model_hash, uint64_t *out_orig_db_mdl) {
    uint64_t cat = g6_find_itemdb_catalog(api, weapon_hash);
    if (!cat) return 0;
    if (out_orig_db_mdl) *out_orig_db_mdl = *(const volatile uint64_t *)(uintptr_t)(cat + 0x28u);
    *(volatile uint64_t *)(uintptr_t)(cat + 0x28u) = model_hash;

    uint64_t item = g6_find_item_info(api, weapon_hash);
    if (item) {
        uint32_t nvar = *(const volatile uint32_t *)(uintptr_t)(item + 0x2Cu);
        uint64_t ppv  = *(const volatile uint64_t *)(uintptr_t)(item + 0x30u);
        if (nvar > 0u && g6_pool_ptr_valid(ppv)) {
            uint64_t v0 = *(const volatile uint64_t *)(uintptr_t)ppv;
            if (g6_pool_ptr_valid(v0)) {
                uint64_t d0 = *(const volatile uint64_t *)(uintptr_t)(v0 + 0x10u);
                if (g6_pool_ptr_valid(d0)) {
                    *(volatile uint64_t *)(uintptr_t)(d0 + 0x10u) = model_hash;
                }
            }
        }
    }
    return 1;
}

/* Override CWeaponInfoData+0xD4 (m_BaseDamage) for a weapon (returns 1 on success). */
static inline int g6_weapon_set_base_damage(const gta6_api_t *api, uint32_t weapon_hash,
                                            float new_dmg, float *out_orig_dmg) {
    uint64_t item = g6_find_item_info(api, weapon_hash);
    if (!item) return 0;
    uint64_t wi = *(const volatile uint64_t *)(uintptr_t)(item + 0x28u);
    if (!g6_pool_ptr_valid(wi)) return 0;
    uint64_t wid = *(const volatile uint64_t *)(uintptr_t)(wi + 0x10u);
    if (!g6_pool_ptr_valid(wid)) return 0;
    if (out_orig_dmg) *out_orig_dmg = *(const volatile float *)(uintptr_t)(wid + 0xD4u);
    *(volatile float *)(uintptr_t)(wid + 0xD4u) = new_dmg;
    return 1;
}

#define G6_WPN_BK_MAGIC 0x47365742u /* "G6WB" */

static inline void g6_weapon_restore_wheel(g6_wpn_label_backup_t *bk) {
    if (!bk || bk->active != G6_WPN_BK_MAGIC) return;
    /* Restore in reverse order so even if two groups aliased the same hash slot,
     * the true original stock hash is always recovered cleanly. */
    uint32_t n = (bk->count <= G6_WPN_BK_MAX) ? bk->count : G6_WPN_BK_MAX;
    for (uint32_t i = n; i-- > 0u; ) {
        if (g6_pool_ptr_valid(bk->hash_ptrs[i])) {
            *(volatile uint32_t *)(uintptr_t)bk->hash_ptrs[i] = bk->orig_hashes[i];
        }
    }
    bk->active = 0u;
}

/* Rename a weapon natively on GTA VI's L1 Weapon Wheel (CItemDatabase+0x110).
 * Patches ALL matching label groups and ALL textHashes[j] entries (script native 0x06BF5C70
 * indexes any j < nth, not just j == 0). Pass flags=G6_RENAME_CLASS to also override CLASS.
 * Pass custom hashes returned by g6_text_set_custom() (0 = leave that field unchanged).
 * Callers must zero-initialize `bk` before its first use (or place it in static/zeroed state).
 * Saves all originals into `bk` so g6_weapon_restore_wheel() reverts cleanly on unload! */
static inline int g6_weapon_rename_wheel_ex(const gta6_api_t *api, uint32_t weapon_hash,
                                            uint32_t name_hash, uint32_t desc_hash,
                                            uint32_t brand_hash, uint32_t flags,
                                            g6_wpn_label_backup_t *bk) {
    if (!api) return 0;
    uint64_t ui_e = g6_find_itemdb_ui(api, weapon_hash);
    if (!ui_e) return 0;
    uint64_t lgp = *(const volatile uint64_t *)(uintptr_t)(ui_e + 0x10u);
    uint16_t nl  = *(const volatile uint16_t *)(uintptr_t)(ui_e + 0x18u);
    if (!g6_pool_ptr_valid(lgp) || nl == 0u) return 0;

    if (bk) {
        g6_weapon_restore_wheel(bk);
        api->memset_fn(bk, 0, sizeof(*bk));
        bk->weapon_hash = weapon_hash;
    }
    uint32_t patched = 0u;
    for (uint32_t k = 0u; k < nl && k < 16u; ++k) {
        uint64_t g   = lgp + (uint64_t)k * 0x18ULL;
        uint32_t lt  = *(const volatile uint32_t *)(uintptr_t)g;
        uint64_t thp = *(const volatile uint64_t *)(uintptr_t)(g + 0x08u);
        uint16_t nth = *(const volatile uint16_t *)(uintptr_t)(g + 0x10u);
        if (nth == 0u || !g6_pool_ptr_valid(thp)) continue;

        uint32_t repl = 0u;
        switch (lt) {
        case G6_LABEL_TYPE_LABEL:
        case G6_LABEL_TYPE_ALT_NAME:
        case G6_LABEL_TYPE_TICKER:
        case G6_LABEL_TYPE_UNK_3:
        case G6_LABEL_TYPE_UNK_6:
            repl = name_hash;
            break;
        case G6_LABEL_TYPE_CLASS:
            repl = (flags & G6_RENAME_CLASS) ? name_hash : 0u;
            break;
        case G6_LABEL_TYPE_DESC:
        case G6_LABEL_TYPE_ALT_DESC:
            repl = desc_hash;
            break;
        case G6_LABEL_TYPE_BRAND:
            repl = brand_hash;
            break;
        default:
            break;
        }
        if (!repl) continue;
        for (uint32_t j = 0u; j < nth && j < 8u; ++j) {
            uint64_t p = thp + (uint64_t)j * 4ULL;
            if (bk) {
                if (bk->count >= G6_WPN_BK_MAX) goto done;
                bk->hash_ptrs[bk->count]   = p;
                bk->orig_hashes[bk->count] = *(const volatile uint32_t *)(uintptr_t)p;
                bk->count++;
            }
            *(volatile uint32_t *)(uintptr_t)p = repl;
            patched++;
        }
    }
done:
    if (bk && patched > 0u) bk->active = G6_WPN_BK_MAGIC;
    return (int)patched;
}

static inline int g6_weapon_rename_wheel(const gta6_api_t *api, uint32_t weapon_hash,
                                         uint32_t name_hash, uint32_t desc_hash,
                                         uint32_t brand_hash, g6_wpn_label_backup_t *bk) {
    return g6_weapon_rename_wheel_ex(api, weapon_hash, name_hash, desc_hash, brand_hash, 0u, bk);
}

/* ==================== Promise-Free Direct Weapon Giving ==================== */

/* Extended promise-free weapon giver with decoupled equip_now, slot_full_policy, and
 * diagnostic stage reporting (*out_stage):
 *   1 : transaction enqueued cleanly
 *   0 : invalid ped / hash / invComp / pedInv / invHelper / ped entity type != 3
 *  -1 : FindItemInfo (0x01AD7BE0) returned NULL (weapon_hash unknown)
 *  -2 : CanAddItem (0x056E8F60) returned 0 (missing in CItemDatabase, container full,
 *       incompatible on-foot weapon_container slot tag, or already owned)
 *  -3 : AddWeaponToInventory (0x03914BF0) returned sentinel (e.g. carry slot full with
 *       slot_full_policy=0, or default CAmmoItem missing when ammo_count > 0; retry with
 *       ammo_count = 0 or skip_slot_check = 1!) */
static inline int g6_give_weapon_direct_ex(const gta6_api_t *api, uint64_t ped_ptr,
                                           uint32_t weapon_hash, int32_t ammo_count,
                                           int equip_now, int skip_slot_check,
                                           uint32_t slot_full_policy, int *out_stage) {
    if (out_stage) *out_stage = 0;
    if (!g6_pool_ptr_valid(ped_ptr) || weapon_hash == 0u) return 0;
    uint64_t base  = api->eboot_base;
    uint32_t pedId = *(const volatile uint32_t *)(uintptr_t)(ped_ptr + 0x9Cu);

    typedef void *(*fn_get_inv_comp_t)(uint32_t pedId);
    uint64_t invComp = (uint64_t)(uintptr_t)((fn_get_inv_comp_t)(uintptr_t)(base + G6_FN_GET_INV_COMP_RVA))(pedId);
    if (!g6_pool_ptr_valid(invComp)) return 0;

    uint64_t pedInv = *(const volatile uint64_t *)(uintptr_t)(invComp + 0x18u);
    if (!g6_pool_ptr_valid(pedInv)) return 0;

    /* Sanity-check CPedInventory invariants before invoking 0x03914BF0 */
    uint64_t invHelper = pedInv + 0x190ULL;
    if (*(const volatile uint64_t *)(uintptr_t)(invHelper + 0x08u) != pedInv) return 0;
    uint64_t ownerPed = *(const volatile uint64_t *)(uintptr_t)(pedInv + 0x138u);
    if (!g6_pool_ptr_valid(ownerPed) || *(const volatile uint8_t *)(uintptr_t)(ownerPed + 0x30u) != 3u)
        return 0;

    typedef void *(*fn_find_item_t)(uint32_t hash);
    void *itemInfo = ((fn_find_item_t)(uintptr_t)(base + G6_FN_FIND_ITEM_INFO_RVA))(weapon_hash);
    if (!itemInfo) {
        if (out_stage) *out_stage = -1;
        return 0;
    }
    typedef uint8_t (*fn_can_add_t)(void *invHelper, void *itemInfo, uint8_t bSameInv);
    uint8_t canAdd = ((fn_can_add_t)(uintptr_t)(base + G6_FN_CAN_ADD_ITEM_RVA))(
        (void *)(uintptr_t)invHelper, itemInfo, 0u);

    g6_add_weapon_params_t params;
    g6_empty_weapon_cb_t   cb;
    api->memset_fn(&params, 0, sizeof(params));
    api->memset_fn(&cb,     0, sizeof(cb));

    /* Decouple equip_now from skip_slot_check so bypassed gives can still equip directly */
    params.bHasEquipAction = equip_now ? 1u : (skip_slot_check ? 0u : 1u);
    params.equipAction     = equip_now ? 2u : (skip_slot_check ? 0u : 1u);
    params.weaponHash      = weapon_hash;
    params.addReason       = G6_REASON_DEFAULT;
    params.ammoCount       = ammo_count;
    params.slotIdHash      = G6_SLOTID_NONE;
    params.slotFullPolicy  = slot_full_policy; /* 0 = fail, 1 = drop, 2 = delete */
    params.bSkipSlotCheck  = skip_slot_check ? 1u : 0u;

    uint32_t sentinel = *(const volatile uint32_t *)(uintptr_t)(base + G6_ADD_WEAPON_SENTINEL_RVA);
    uint32_t out_tx   = sentinel;

    typedef void (*fn_add_weapon_t)(uint32_t *, void *, const g6_add_weapon_params_t *, g6_empty_weapon_cb_t *);
    ((fn_add_weapon_t)(uintptr_t)(base + G6_FN_ADD_WEAPON_INV_RVA))(
        &out_tx, (void *)(uintptr_t)invHelper, &params, &cb);
    if (out_tx != sentinel) {
        if (out_stage) *out_stage = 1;
        return 1;
    }
    if (out_stage) *out_stage = canAdd ? -3 : -2;
    return 0;
}

/* Add `weapon_hash` directly into `ped_ptr`'s CPedInventory (appearing natively on the
 * L1 Weapon Wheel!) via the pure C++ engine function AddWeaponToInventory (0x03914BF0).
 * Safe from plugin on_tick() — zero script promises, zero scrThread TLS dependency.
 * Returns 1 if a valid inventory transaction was enqueued, 0 on failure/already-owned. */
static inline int g6_give_weapon_direct(const gta6_api_t *api, uint64_t ped_ptr,
                                        uint32_t weapon_hash, int32_t ammo_count,
                                        int equip_now, int skip_slot_check) {
    return g6_give_weapon_direct_ex(api, ped_ptr, weapon_hash, ammo_count,
                                    equip_now, skip_slot_check, 0u, (int *)0);
}

/* ==================== Existing Weapon & Inventory Native Wrappers ==================== */

static inline int64_t g6_get_inventory_id(const gta6_api_t *api, gta6_handle_t ped) {
    return (int64_t)api->nat(G6_NAT_GET_INVENTORY_ID, &ped);
}

static inline void g6_remove_all_ped_ammo(const gta6_api_t *api, gta6_handle_t ped) {
    api->nat(G6_NAT_REMOVE_ALL_PED_AMMO, &ped);
}

static inline void g6_set_ped_ammo_by_type(const gta6_api_t *api, gta6_handle_t ped,
                                           uint32_t ammo_hash, int32_t amount) {
    struct {
        gta6_handle_t p;
        uint64_t ammo;
        uint64_t amt;
        uint64_t reason;
    } args = { ped, ammo_hash, (uint64_t)(uint32_t)amount, G6_REASON_DEFAULT };
    api->nat(G6_NAT_SET_PED_AMMO_BY_TYPE, &args);
}

static inline uint32_t g6_get_selected_ped_weapon(const gta6_api_t *api, gta6_handle_t ped) {
    return (uint32_t)api->nat(G6_NAT_GET_SELECTED_PED_WEAPON, &ped);
}

static inline int g6_has_ped_got_weapon(const gta6_api_t *api, gta6_handle_t ped, uint32_t weapon_hash) {
    struct { gta6_handle_t p; uint64_t h; } args = { ped, weapon_hash };
    return (int)(api->nat(G6_NAT_HAS_PED_GOT_WEAPON, &args) & 1u);
}

/* Inspect an item's CItemDatabase+0x58 catalog slot tags (verified via 0x02AA8590):
 *   bit 0 (1): G6_SLOTID_TOOL (0xC4DE1C03 -> character container [0], NOT Weapon Wheel!)
 *   bit 1 (2): G6_SLOT_WPN_A  (0x1D2757A5 -> weapon_container [1] on-foot Weapon Wheel)
 *   bit 2 (4): G6_SLOT_WPN_B  (0x2AE8F328 -> weapon_container [1] on-foot Weapon Wheel)
 * Returns -1 if not found in CItemDatabase+0x58. */
static inline int g6_item_slot_tags(const gta6_api_t *api, uint32_t weapon_hash) {
    uint64_t cat = g6_find_itemdb_catalog(api, weapon_hash);
    if (!cat) return -1;
    uint64_t def = *(const volatile uint64_t *)(uintptr_t)(cat + 8u);
    if (!g6_pool_ptr_valid(def)) return -1;
    uint64_t tags = *(const volatile uint64_t *)(uintptr_t)(def + 0x28u);
    uint16_t n    = *(const volatile uint16_t *)(uintptr_t)(def + 0x30u);
    if (!g6_pool_ptr_valid(tags) || n == 0u) return 0;
    int mask = 0;
    for (uint32_t i = 0u; i < (uint32_t)n && i < 256u; ++i) {
        uint32_t t = ((const volatile uint32_t *)(uintptr_t)tags)[i];
        if (t == G6_SLOTID_TOOL) mask |= 1;
        if (t == G6_SLOT_WPN_A)  mask |= 2;
        if (t == G6_SLOT_WPN_B)  mask |= 4;
    }
    return mask;
}

/* Locate `weapon_hash` inside `ped_ptr`'s 13 CPedInventory containers (verified via 0x056B0F10):
 * Returns ((container_idx + 1) << 32) | item_slotId (container 1 = character, 2 = weapon_container),
 * or 0 if not yet present in inventory. */
static inline uint64_t g6_where_is_weapon(const gta6_api_t *api, uint64_t ped_ptr, uint32_t weapon_hash) {
    if (!api || !g6_pool_ptr_valid(ped_ptr) || weapon_hash == 0u) return 0ULL;
    uint32_t pedId = *(const volatile uint32_t *)(uintptr_t)(ped_ptr + 0x9Cu);
    typedef void *(*fn_get_inv_comp_t)(uint32_t);
    uint64_t ic = (uint64_t)(uintptr_t)((fn_get_inv_comp_t)(uintptr_t)(api->eboot_base + G6_FN_GET_INV_COMP_RVA))(pedId);
    if (!g6_pool_ptr_valid(ic)) return 0ULL;
    uint64_t inv = *(const volatile uint64_t *)(uintptr_t)(ic + 0x18u);
    if (!g6_pool_ptr_valid(inv)) return 0ULL;
    for (uint32_t c = 0u; c < 13u; ++c) {
        uint64_t ct = *(const volatile uint64_t *)(uintptr_t)(inv + 0x78u + (uint64_t)c * 8ULL);
        if (!g6_pool_ptr_valid(ct)) continue;
        uint64_t arr = *(const volatile uint64_t *)(uintptr_t)(ct + 0x08u);
        uint16_t n   = *(const volatile uint16_t *)(uintptr_t)(ct + 0x10u);
        if (!g6_pool_ptr_valid(arr) || n == 0u) continue;
        for (uint32_t i = 0u; i < (uint32_t)n && i < 512u; ++i) {
            uint64_t it = ((const volatile uint64_t *)(uintptr_t)arr)[i];
            if (!g6_pool_ptr_valid(it)) continue;
            uint64_t info = *(const volatile uint64_t *)(uintptr_t)(it + 0x78u);
            if (g6_pool_ptr_valid(info) &&
                *(const volatile uint32_t *)(uintptr_t)(info + 0x1Cu) == weapon_hash) {
                uint32_t slt = *(const volatile uint32_t *)(uintptr_t)(it + 0x40u);
                return ((uint64_t)(c + 1u) << 32) | (uint64_t)slt;
            }
        }
    }
    return 0ULL;
}

static inline int g6_set_current_ped_weapon_ex(const gta6_api_t *api, gta6_handle_t ped,
                                               uint32_t weapon_hash, int equip_now,
                                               int32_t attach_slot, int instant,
                                               int force_skip_chk, int defer) {
    if (!G6_EQUIP_SLOT_VALID(attach_slot)) return 0;
    if (!g6_has_ped_got_weapon(api, ped, weapon_hash)) return 0;
    struct {
        gta6_handle_t p;
        uint64_t hash;
        uint64_t equip;
        uint64_t attach_slot; /* engine accepts 0, 1, 14..17 (mask 0x3C003) */
        uint64_t direct;      /* 1 = instant equip (equip_now ignored by 0x06DDB9B0) */
        uint64_t skip_chk;
        uint64_t queue;
    } args = {
        ped, weapon_hash, equip_now ? 1ULL : 0ULL, (uint64_t)(uint32_t)attach_slot,
        instant ? 1ULL : 0ULL, force_skip_chk ? 1ULL : 0ULL, defer ? 1ULL : 0ULL
    };
    api->nat(G6_NAT_SET_CURRENT_PED_WEAPON, &args);
    return 1;
}

static inline int g6_set_current_ped_weapon(const gta6_api_t *api, gta6_handle_t ped,
                                            uint32_t weapon_hash, int equip_now) {
    return g6_set_current_ped_weapon_ex(api, ped, weapon_hash, equip_now, 0, 1, 1, 0);
}

/* attach_slot: valid slots are 0, 1, 2, 3, 9, 10 (mask 0x60F); any other value returns null handle */
static inline gta6_handle_t g6_get_current_weapon_entity(const gta6_api_t *api, gta6_handle_t ped, int32_t attach_slot) {
    gta6_handle_t out = { 0, 0 };
    if (attach_slot < 0 || attach_slot > 10 || ((0x60Fu >> (uint32_t)attach_slot) & 1u) == 0u)
        return out;
    struct { gta6_handle_t p; uint64_t slot; } args = { ped, (uint64_t)(uint32_t)attach_slot };
    api->nat_out(G6_NAT_GET_CUR_WPN_ENTITY, &args, &out);
    return out;
}
