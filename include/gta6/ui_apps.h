/* SPDX-License-Identifier: MIT
 * ML6 SDK — Verified RAGE 9 CUIAppMgr, Settings Menu & UIPROMPT Native API
 * for GTA VI PS5 (PPSA38500 v01.002.001).
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/memory_map.h>

/* ==================== Verified CUIAppMgr & Settings Menu Globals ==================== */
#define G6_UI_DATAMODEL_MGR_RVA         0x0E76F540u /* CUIDataModelMgr* (MVVM Scaleform notifier) */
#define G6_UI_DATABINDING_MGR_RVA       0x0C31F988u /* CUIDataBindingMgr* (RDR2-style data tree) */
#define G6_UI_EVENT_MGR_RVA             0x0DCECDE0u /* CUIEventMgr* */
#define G6_GAME_SETTINGS_MGR_RVA        0x0E76F510u /* CGameSettingsMgr* */
#define G6_SETTING_ITEM_POOL_RVA        0x0AFAC7B0u /* CSettingItem fixed-stride 0x90 pool */

/* Verified Settings Menu & Pause Menu C++ Engine RVAs (research / advanced hooking) */
#define G6_FN_UIAPP_LAUNCH_QUEUED_RVA   0x08C1B000u /* u32(CUIAppMgr*, u32 appHash, LaunchParams*) */
#define G6_FN_UIAPP_CLOSE_HASH_RVA      0x04049CA0u /* void(CUIAppMgr*, u32 appHash, bool, bool) */
#define G6_FN_UILIST_PUSHBACK_RVA       0x021C6600u /* void(CUIList*, CUIDataItem*) */
#define G6_FN_SETTINGS_ON_OPEN_RVA      0x051D1D60u /* CSettingsMenuApp::OnOpen */
#define G6_FN_SETTINGS_PAGE_POP_RVA     0x052BEE60u /* CSettingsPage::Populate(page*, u32 pageHash) */
#define G6_FN_SETTINGS_ADD_TOGGLE_RVA   0x052C9180u /* CSettingsGroup::AddToggle(grp*, u8 def, u32 valH, u32 idH, u32 lblH) */

/* GTA VI Settings Menu Page Hashes (8 active pages pushed by CSettingsMenuApp::OnOpen @ 0x051D1D60:
 * Controls, Inputs, Gameplay, Display, UI, Camera, Audio, and conditional Account.
 * GENERAL and GRAPHICS exist as legacy hashes but have 0 populated entries in v01.002.001.) */
#define G6_SETTINGS_PAGE_GENERAL        0x16C6CA54u /* unused in v01.002.001 */
#define G6_SETTINGS_PAGE_GAMEPLAY       0xBD09C566u /* tab 2: plain list, always present */
#define G6_SETTINGS_PAGE_GRAPHICS       0x7A62CA2Du /* unused in v01.002.001 */
#define G6_SETTINGS_PAGE_DISPLAY        0x8CB118F1u /* tab 3 */
#define G6_SETTINGS_PAGE_AUDIO          0xB86613FFu /* tab 6 */
#define G6_SETTINGS_PAGE_CAMERA         0xB2A81841u /* tab 5 */
#define G6_SETTINGS_PAGE_CONTROLS       0x1B243ADFu /* tab 0 */
#define G6_SETTINGS_PAGE_INPUTS         0x85556C49u /* tab 1 */
#define G6_SETTINGS_PAGE_UI             0xE1FAE40Bu /* tab 4 */
#define G6_SETTINGS_PAGE_ACCOUNT        0x5926D505u /* tab 7 (conditional) */

/* ==================== Verified Native Bottom-Right Prompts (UIPROMPT) ==================== */
#define G6_NAT_UI_PROMPT_REG_BEGIN      0x06C8D920u /* () -> i32 handle */
#define G6_NAT_UI_PROMPT_REG_END        0x06C8D430u /* (i32 handle) -> void */
#define G6_NAT_UI_PROMPT_SET_CONTROL    0x06C8D070u /* (i32 handle, u32 controlHash) -> void */
#define G6_NAT_UI_PROMPT_SET_VISIBLE    0x06C8BFF0u /* (i32 handle, bool visible) -> void */
#define G6_NAT_UI_PROMPT_SET_ENABLED    0x06C8C100u /* (i32 handle, bool enabled) -> void */
#define G6_NAT_UI_PROMPT_IS_VALID       0x06C8B9D0u /* (i32 handle) -> bool */
#define G6_NAT_UI_PROMPT_IS_VISIBLE     0x06C8BB40u /* (i32 handle) -> bool */
#define G6_NAT_UI_PROMPT_SET_STANDARD   0x06C8E140u /* (i32 handle) -> void */
#define G6_NAT_UI_PROMPT_SET_HOLD_MODE  0x06C8DDC0u /* (i32 handle, i32 durationMs >= 500) -> void */
#define G6_NAT_UI_PROMPT_HAS_COMPLETED  0x06C8DF20u /* (i32 handle) -> bool */

/* Verified UIApp & Databinding Natives */
#define G6_NAT_LAUNCH_UIAPP_BY_HASH     0x06D5EA60u /* (u32 appHash, ...) -> bool */
#define G6_NAT_DATABIND_READ_INT        0x06D5F500u /* (u32 handle) -> i32 */
#define G6_NAT_DATABIND_READ_BOOL       0x06D5F5F0u /* (u32 handle) -> bool */
#define G6_NAT_DATABIND_WRITE_INT       0x06D5F690u /* (u32 handle, i32 val) -> void */
#define G6_NAT_DATABIND_WRITE_FLOAT     0x06D5FA70u /* (u32 handle, f32 val) -> void */

/* ==================== CUIAppMgr Live Active Query (Zero Hook / Read-Only) ==================== */

/* Returns the CUIApp* wrapper pointer for app_hash (0 if not registered). */
static inline uint64_t g6_find_ui_app(const gta6_api_t *api, uint32_t app_hash) {
    uint64_t mgr = *(const volatile uint64_t *)(api->eboot_base + G6_UI_APP_MGR_RVA);
    if (mgr < 0x400000ULL || mgr >= 0x0000800000000000ULL) return 0ULL;
    uint64_t arr = *(const volatile uint64_t *)(mgr + 0x20u);
    uint16_t cnt = *(const volatile uint16_t *)(mgr + 0x28u);
    if (arr < 0x400000ULL || arr >= 0x0000800000000000ULL || cnt == 0u || cnt > 128u) return 0ULL;
    /* Sorted binary search over { u32 hash, u32 pad, CUIApp *app } (stride 0x10) */
    uint32_t lo = 0u, hi = cnt;
    while (lo < hi) {
        uint32_t mid = lo + ((hi - lo) >> 1);
        uint32_t h = *(const volatile uint32_t *)(arr + (uint64_t)mid * 0x10u);
        if (h == app_hash) {
            uint64_t app = *(const volatile uint64_t *)(arr + (uint64_t)mid * 0x10u + 8u);
            if (app < 0x400000ULL || app >= 0x0000800000000000ULL) return 0ULL;
            return app;
        }
        if (h < app_hash) lo = mid + 1u;
        else hi = mid;
    }
    return 0ULL;
}

/* Obtain UiAppBase* via the app's virtual getter at vtbl+0x38 (matches 0x047EA450).
 * Works uniformly across apps whose UiAppBase sits at app+0x00 (e.g. pause_menu)
 * or app+0x18 (e.g. weapon_wheel). */
typedef uint64_t (*g6_uiapp_get_base_fn_t)(uint64_t app);

static inline uint64_t g6_get_ui_app_base(uint64_t app) {
    if (app < 0x400000ULL || app >= 0x0000800000000000ULL) return 0ULL;
    uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)app;
    if (vtbl < 0x400000ULL || vtbl >= 0x0000800000000000ULL) return 0ULL;
    uint64_t fn = *(const volatile uint64_t *)(uintptr_t)(vtbl + 0x38u);
    if (fn < 0x400000ULL || fn >= 0x0000800000000000ULL) return 0ULL;
    uint64_t ubase = ((g6_uiapp_get_base_fn_t)(uintptr_t)fn)(app);
    if (ubase < 0x400000ULL || ubase >= 0x0000800000000000ULL) return 0ULL;
    return ubase;
}

/* Returns 1 if the given CUIApp (e.g. G6_UIAPP_MAP, G6_UIAPP_PAUSE_MENU, G6_UIAPP_SETTINGS_MENU)
 * is currently open & running (UiAppBase suspend u16 @ +0x20 == 0, state u8 @ +0x22 == 2). */
static inline int g6_is_ui_app_active(const gta6_api_t *api, uint32_t app_hash) {
    uint64_t app = g6_find_ui_app(api, app_hash);
    if (!app) return 0;
    uint64_t ubase = g6_get_ui_app_base(app);
    if (!ubase) return 0;
    uint16_t susp = *(const volatile uint16_t *)(uintptr_t)(ubase + 0x20u);
    uint8_t  st   = *(const volatile uint8_t  *)(uintptr_t)(ubase + 0x22u);
    return (st == 2u && susp == 0u) ? 1 : 0;
}

/* Matches IsWeaponWheelOpen (0x047EA450) disassembly: hud_quick_select stays in state 2 during
 * gameplay and toggles its visible/focused state when (*(u32*)(ubase+0x1C) & 3) != 1.
 * The auxiliary flag at [0x0D827498]+0x0C independently reports an open wheel. */
static inline int g6_is_weapon_wheel_open(const gta6_api_t *api) {
    uint64_t aux = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + 0x0D827498u);
    if (aux >= 0x400000ULL && aux < 0x0000800000000000ULL &&
        *(const volatile uint8_t *)(uintptr_t)(aux + 0x0Cu)) return 1;
    uint64_t app = g6_find_ui_app(api, 0x2C790E9Cu);
    if (!app) return 0;
    uint64_t ubase = g6_get_ui_app_base(app);
    if (!ubase) return 0;
    uint16_t susp = *(const volatile uint16_t *)(uintptr_t)(ubase + 0x20u);
    uint8_t  st   = *(const volatile uint8_t  *)(uintptr_t)(ubase + 0x22u);
    return st == 2u && susp == 0u &&
           (*(const volatile uint32_t *)(uintptr_t)(ubase + 0x1Cu) & 3u) != 1u;
}

/* ==================== UIPROMPT Inline Wrappers ==================== */

/* Calls 0x028D14D0 through REG_BEGIN and requires an active RAGE script handler.
 * Prompts belong to whichever game script ticked that frame. */
static inline int32_t g6_prompt_begin(const gta6_api_t *api) {
    uint64_t dummy = 0;
    return (int32_t)api->nat(G6_NAT_UI_PROMPT_REG_BEGIN, &dummy);
}

static inline void g6_prompt_end(const gta6_api_t *api, int32_t handle) {
    api->nat1(G6_NAT_UI_PROMPT_REG_END, (uint64_t)(uint32_t)handle);
}

static inline void g6_prompt_set_control(const gta6_api_t *api, int32_t handle, uint32_t control_hash) {
    uint64_t args[2] = { (uint64_t)(uint32_t)handle, (uint64_t)control_hash };
    api->nat(G6_NAT_UI_PROMPT_SET_CONTROL, args);
}

static inline void g6_prompt_set_visible(const gta6_api_t *api, int32_t handle, int visible) {
    uint64_t args[2] = { (uint64_t)(uint32_t)handle, visible ? 1ULL : 0ULL };
    api->nat(G6_NAT_UI_PROMPT_SET_VISIBLE, args);
}

static inline void g6_prompt_set_enabled(const gta6_api_t *api, int32_t handle, int enabled) {
    uint64_t args[2] = { (uint64_t)(uint32_t)handle, enabled ? 1ULL : 0ULL };
    api->nat(G6_NAT_UI_PROMPT_SET_ENABLED, args);
}

static inline void g6_prompt_set_standard(const gta6_api_t *api, int32_t handle) {
    api->nat1(G6_NAT_UI_PROMPT_SET_STANDARD, (uint64_t)(uint32_t)handle);
}

static inline void g6_prompt_set_hold(const gta6_api_t *api, int32_t handle, int32_t dur_ms) {
    if (dur_ms < 500) dur_ms = 500;
    uint64_t args[2] = { (uint64_t)(uint32_t)handle, (uint64_t)(uint32_t)dur_ms };
    api->nat(G6_NAT_UI_PROMPT_SET_HOLD_MODE, args);
}

static inline int g6_prompt_has_completed(const gta6_api_t *api, int32_t handle) {
    return (int)(api->nat1(G6_NAT_UI_PROMPT_HAS_COMPLETED, (uint64_t)(uint32_t)handle) & 1u);
}
