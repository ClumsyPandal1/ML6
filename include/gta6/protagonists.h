/* SPDX-License-Identifier: MIT
 * ML6 SDK — Verified Jason & Lucia Protagonist Identity, Duo Relationship
 * Manager & Group Interaction API for GTA VI PS5 (PPSA38500 v01.002.001).
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/memory_map.h>

/* ==================== Confirmed Jason & Lucia Hashes ==================== */
#define G6_CHAR_JASON_JOAAT             0x257E5BACu
#define G6_CHAR_LUCIA_JOAAT             0x2FE5AF54u

#define G6_MODEL_JASON                  0xFBF1DAE41545B75DULL /* Live-verified ArchetypeMap */
#define G6_MODEL_LUCIA                  0x6B13B6B43F959856ULL /* Live-verified ArchetypeMap */

/* ==================== Duo / Relationship Manager Global ==================== */
/* This global is a POINTER to the heap manager (NULL until it is created), not the struct itself.
 * Some native paths dereference it without a NULL check. */
#define G6_DUO_MGR_RVA                  0x0C31F340u
#define G6_DUO_OFF_METER                0x17Cu /* int32_t combined meter (clamped to [mgr+0x18C, mgr+0x188]) */
#define G6_DUO_OFF_JASON_VAL            0x180u /* int32_t Jason value */
#define G6_DUO_OFF_LUCIA_VAL            0x184u /* int32_t Lucia value */
#define G6_DUO_OFF_LEVEL                0x194u /* int32_t relationship tier (1..3) */

/* ==================== Confirmed Protagonist & Duo Natives ==================== */
#define G6_NAT_GET_OTHER_PROTAGONIST    0x06C7C390u /* () -> handle16 partner ped (Jason<->Lucia) */
#define G6_NAT_GET_CHARACTER_HASH       0x06CAF400u /* (handle16 ped) -> u32 character hash or 0 */
#define G6_NAT_GET_DUO_FLAG             0x06C7C4F0u /* () -> u8 */
#define G6_NAT_APPLY_DUO_EVENT          0x06CADE50u /* (u32 eventHash, i32 delta) -> void */
#define G6_NAT_APPLY_DUO_EVENT_2        0x06CAEA90u /* (u32 eventHash) -> void */
#define G6_NAT_CLEAR_DUO_METER_MIN      0x06CAF360u /* () -> void */

/* ==================== Confirmed Ped Group Natives ==================== */
#define G6_NAT_IS_PED_IN_GROUP          0x06C33C50u /* (handle16 ped) -> bool */
#define G6_NAT_ARE_PEDS_IN_SAME_GROUP   0x06C33F00u /* (handle16 a, handle16 b) -> bool */

/* ==================== Inline Helpers ==================== */

/* Read 64-bit Murmur3 model hash of the local player ped directly from CPed->archetype+0x60 */
static inline uint64_t g6_get_local_ped_model(const gta6_api_t *api) {
    uint64_t ped = api->local_ped();
    if (ped < 0x400000ULL || ped >= 0x0000800000000000ULL) return 0ULL;
    uint64_t arch = *(const volatile uint64_t *)(ped + 0x20u);
    if (arch < 0x400000ULL || arch >= 0x0000800000000000ULL) return 0ULL;
    return *(const volatile uint64_t *)(arch + 0x60u);
}

static inline int g6_is_playing_jason(const gta6_api_t *api) {
    return g6_get_local_ped_model(api) == G6_MODEL_JASON;
}

static inline int g6_is_playing_lucia(const gta6_api_t *api) {
    return g6_get_local_ped_model(api) == G6_MODEL_LUCIA;
}

/* Direct readers require valid live game state; canonical checks do not protect heap lifetime. */
static inline uint64_t g6_get_duo_mgr(const gta6_api_t *api) {
    uint64_t mgr = *(const volatile uint64_t *)(api->eboot_base + G6_DUO_MGR_RVA);
    return (mgr >= 0x400000ULL && mgr < 0x0000800000000000ULL) ? mgr : 0u;
}

static inline uint32_t g6_get_character_hash(const gta6_api_t *api, gta6_handle_t ped) {
    if (!g6_get_duo_mgr(api)) return 0u;
    return (uint32_t)api->nat(G6_NAT_GET_CHARACTER_HASH, &ped);
}

/* Returns the partner protagonist ped handle (Lucia when playing Jason, Jason when playing Lucia) */
static inline gta6_handle_t g6_get_other_protagonist_ped(const gta6_api_t *api) {
    uint64_t dummy = 0;
    gta6_handle_t out = { 0, 0 };
    api->nat_out(G6_NAT_GET_OTHER_PROTAGONIST, &dummy, &out);
    return out;
}

static inline int32_t g6_duo_read_i32(const gta6_api_t *api, uint32_t off) {
    uint64_t mgr = *(const volatile uint64_t *)(api->eboot_base + G6_DUO_MGR_RVA);
    if (mgr < 0x400000ULL || mgr >= 0x0000800000000000ULL) return 0;
    return *(const volatile int32_t *)(mgr + off);
}

/* Both return 0 while the manager does not exist (title / loading screen) */
static inline int32_t g6_get_duo_meter(const gta6_api_t *api) {
    return g6_duo_read_i32(api, G6_DUO_OFF_METER);
}

static inline int32_t g6_get_duo_level(const gta6_api_t *api) {
    return g6_duo_read_i32(api, G6_DUO_OFF_LEVEL);
}

static inline int g6_is_ped_in_group(const gta6_api_t *api, gta6_handle_t ped) {
    return (int)(api->nat(G6_NAT_IS_PED_IN_GROUP, &ped) & 1u);
}

static inline int g6_are_peds_in_same_group(const gta6_api_t *api, gta6_handle_t a, gta6_handle_t b) {
    struct { gta6_handle_t pa, pb; } args = { a, b };
    return (int)(api->nat(G6_NAT_ARE_PEDS_IN_SAME_GROUP, &args) & 1u);
}
