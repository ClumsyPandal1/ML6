/* SPDX-License-Identifier: MIT
 * ML6 SDK — Memory Map for PPSA38500 v01.002.001.
 *
 * Boot-only .ctors caves and RW arenas catalogued for this title build.
 * See database/memory_map.json for cave bounds and community mod reservations.
 */
#pragma once
#include <stdint.h>

/* Hook sites & verified engine RVAs */
#define G6_PAD_HOOK_RVA             0x08412402u /* cmp dword ptr [rbx+0x5b0], 0 (7 bytes) */
#define G6_PAD_RET_RVA              0x08412409u /* js 0x841245e */
#define G6_PAD0_RVA                 0x0E063630u /* primary CPad object */
#define G6_SCRIPT_HOOK_RVA          0x06C7C29Bu /* GET_PLAYER_PED: call 0x1050 (5 bytes) */
#define G6_SCRIPT_HOOK2_RVA         0x06C7C1FBu /* PLAYER_PED_ID:  call 0x1050 (5 bytes) */
#define G6_MUTEX_LOCK_RVA           0x00001050u

/* Native Settings Menu & Text Resolver hook sites (Hub v7, PPSA38500 v01.002.001) */
#define G6_TEXT_FIND_HOOK_RVA       0x01F6B340u /* TextDb::Find prologue (6 bytes -> jmp5+nop) */
#define G6_TEXT_FIND_RET_RVA        0x01F6B346u /* TextDb::Find resume after push r15 */
#define G6_TEXT_ENTRY_VTBL_RVA      0x0A3B7D20u /* Engine literal text entry vtable ({vtbl, char*}) */
#define G6_SETTINGS_POP_HOOK_RVA    0x052BF070u /* CSettingsPage::Populate: call 0x08C42A40 (5 bytes) */
#define G6_SETTINGS_ENUM_ORIG_RVA   0x08C42A40u /* Original member enumeration called at 0x052BF070 */
#define G6_SETTINGS_TAB_HOOK_RVA    0x051D2470u /* CSettingsMenuApp::OnOpen: call 0x021C6600 after Audio tab (5 bytes) */
#define G6_SETTINGS_TAB_ALLOC_RVA   0x0006B700u /* Engine heap alloc(size_t) for 0x40-byte tab entry */
#define G6_SETTINGS_TAB_CTOR_RVA    0x00AB31A0u /* Tab entry base ctor(void*) */
#define G6_SETTINGS_TAB_VT00_RVA    0x0A0DD8C0u /* Tab entry +0x00 vtable */
#define G6_SETTINGS_TAB_VT10_RVA    0x0A0CCF00u /* Tab entry +0x10 vtable */
#define G6_SETTINGS_TAB_PUSH_RVA    0x021C6600u /* CUIList::PushBack(list*, entry*) */
#define G6_SETTINGS_GROW_GRPS_RVA   0x0301F040u /* GroupVec::Grow(GroupVec*, u32 newCap) */
#define G6_SETTINGS_GROW_ROWS_RVA   0x05276980u /* RowGroup::AllocRows(RowGroup*, u32 cap) */
#define G6_SETTINGS_NOTIFY_RVA      0x0241B340u /* CUIDataModelMgr::Notify(mgr*, field*, &0x18872D8F, 0) */
#define G6_SETTINGS_ROW_VT_PRI_RVA  0x0A31EA48u /* Toggle row primary vtable (copy from -0x10) */
#define G6_SETTINGS_ROW_VT_08_RVA   0x0A0DD990u /* Toggle row +0x08 sub-vtable (copy from -0x10) */
#define G6_SETTINGS_ROW_VT_10_RVA   0x0A0DD9D0u /* Toggle row +0x10 sub-vtable (copy from -0x10) */
#define G6_SETTINGS_ROW_VT_40_RVA   0x0A0DDA30u /* Toggle row +0x40 listener sub-vtable (copy from -0x10) */
#define G6_SETTINGS_S32_VT_PRI_RVA  0x0A0E0AF0u /* s32 slider primary vtable (copy from -0x10) */
#define G6_SETTINGS_S32_VT_60_RVA   0x0A0E0B90u /* s32 slider +0x60 listener sub-vtable (copy from -0x10) */
#define G6_SETTINGS_F32_VT_PRI_RVA  0x0A0E0E30u /* f32 slider primary vtable (copy from -0x10) */
#define G6_SETTINGS_F32_VT_60_RVA   0x0A0E0ED0u /* f32 slider +0x60 listener sub-vtable (copy from -0x10) */
#define G6_SETTINGS_TYPE_VT20_RVA   0x052E95A0u /* Plain row vtbl+0x20 (prevents Restore Defaults deref on sliders) */
#define G6_SETTINGS_TYPE_VT28_RVA   0x052E95C0u
#define G6_SETTINGS_TYPE_VT30_RVA   0x051DB240u
#define G6_SETTINGS_TYPE_VT38_RVA   0x04575990u
#define G6_FN_NOOP_RET_RVA          0x000012D0u /* Engine trivial `ret` gadget */
#define G6_FN_RET1_RVA              0x000DB310u /* Engine trivial `mov eax, 1; ret` gadget */

#define G6_LOCAL_PED_RVA            0x0DCDBCB0u /* CPed* local player */
#define G6_LIFE_STATE_TBL_RVA       0x0B0F6398u /* uint8_t* entity life state (5=dying, 6=dead) */
#define G6_UI_APP_MGR_RVA           0x0E76F518u /* CUIAppMgr* singleton */
#define G6_RENDER_CAM_RVA           0x0ADB8DD0u /* camInterface::ms_RenderingCamera */
#define G6_UI_REGISTRY_RVA          0x0E7688C0u /* SwissTable UI type registry */

/* fwTimer pause & clock globals */
#define G6_TIMER_CODE_PAUSED_RVA    0x0E799700u /* uint8_t fwTimer::sm_bCodePaused */
#define G6_TIMER_USER_PAUSED_RVA    0x0E799701u /* uint8_t fwTimer::sm_bUserPaused */
#define G6_TIMER_SYS_PAUSED_RVA     0x0E7586B2u /* uint8_t fwTimer::sm_bSystemPaused */
#define G6_TIMER_GAME_MS_RVA        0x0E799610u /* uint32_t fwTimer::sm_gameTimeInMilliseconds */
#define G6_TIMER_GAME_FRAME_RVA     0x0E799614u /* uint32_t fwTimer::sm_gameFrameCount */

/* Direct C++ engine calls (create_object_raw uses XMM0) */
#define G6_FN_CREATE_OBJ_RAW_RVA    0x06C2BF10u
#define G6_FN_PROMISE_INIT_RVA      0x032DB790u
#define G6_FN_PROMISE_DTOR_RVA      0x032DBEB0u
#define G6_FN_PLAY_SOUND_FE_RVA     0x0494A800u /* void(uint32 soundHash, const char *setStr, uint8 bLoad) */

/* Verified UI Toast natives */
#define G6_NAT_UI_TOAST1_POST_RVA   0x06D53A10u /* Type 1 OEM Header+Subheader (ch=1) */
#define G6_NAT_UI_TOAST_DISMISS_RVA 0x06D52620u /* Clear toast channel (arg0 = ch) */
#define G6_NAT_UI_TOAST_DISM_H_RVA  0x06D52730u /* Dismiss active toast (ch, handle) */

/* Verified PPSA38500 v01.002.001 Type 1 Toast descriptor constants */
#define G6_UI_T1_HASH               0x4EF5FD08u
#define G6_UI_T1_HDR_OFF            0x28u
#define G6_UI_T1_SUB_OFF            0x18u
#define G6_UI_PARENT_HASH           0xB6F1FDC2u
#define G6_UI_PARENT_DUR_OFF        0x04u

/* ML6 Hub fixed allocation (ZERO overlap with Money Spread 0x04740000 / 0x0E7C5500) */
#define G6_HUB_CAVE_RVA             0x04790000u /* Lower 16 KiB of CAVE_A01 (0x0478F8E0..0x0479B5E0) */
#define G6_HUB_CAVE_MAX             0x00004000u /* 16,384 bytes */
#define G6_HUB_PAD_ENTRY_OFF        0x00000000u
#define G6_HUB_STR_GET_OFF          0x000000A0u
#define G6_HUB_SCRIPT_ENTRY_OFF     0x000000C0u
#define G6_HUB_TEXT_FIND_OFF        0x00000100u
#define G6_HUB_SETTINGS_POP_OFF     0x00000180u
#define G6_HUB_ROW_VT80_OFF         0x000001C0u
#define G6_HUB_IF40_VT10_OFF        0x00000200u
#define G6_HUB_SETTINGS_TAB_OFF     0x00000240u
#define G6_HUB_SLIDER_VT80_OFF      0x00000280u
#define G6_HUB_IF60_VT10_OFF        0x000002C0u

/* 256 KiB Plugin RW Arena + 16 KiB Native Settings UI & G6SB + 8 KiB Hub v7 State
 * all inside the verified 496 KiB static .bss coredump scratch buffer (0x0E068000..0x0E0E4000).
 * NOTE: 0x0E7C6F80..0x0E7C8000 (past PT_LOAD[3] MemSiz 0x0E7C54E8) is actively used at runtime
 * by PS5/GTA VI (MMENOL08 allocator); keeping Hub state at 0x0E0AC000 avoids any collision. */
#define G6_PLUGIN_ARENA_RVA         0x0E068000u
#define G6_PLUGIN_SLOT_BSS_SIZE     0x00004000u /* 16 KiB RW (.rodata+.data+.bss+.got) per plugin */
#define G6_MAX_SLOTS                16u         /* 16 simultaneous plugins = 256 KiB total RW BSS */
#define G6_SETTINGS_UI_RVA          0x0E0A8000u /* 16 KiB Hub v7 Settings UI + G6SB (0x0E0A8000..0x0E0AC000) */
#define G6_SETTINGS_UI_MAX          0x00004000u /* 16,384 bytes */
#define G6_HUB_BSS_RVA              0x0E0AC000u /* 8 KiB Hub v7 state (0x0E0AC000..0x0E0AE000) */
#define G6_HUB_BSS_MAX              0x00002000u /* 8,192 bytes */
#define G6_HUB_UI_OWNER_OFF         0x00000040u /* volatile uint32_t ui_owner_slot: 0=free, address-derived SDK menu tokens, 0xFF=Mod Loader */
#define G6_HUB_UI_OWNER_FREE        0u
#define G6_HUB_UI_OWNER_MGR         0xFFu

typedef struct {
    uint32_t code_rva;
    uint32_t code_size;
    uint32_t bss_rva;
    uint32_t bss_size;
} g6_slot_mem_t;

/* 28 catalogued boot-only .ctors caves (see database/memory_map.json;
 * loader uses 16 slots = 180 KiB). */
