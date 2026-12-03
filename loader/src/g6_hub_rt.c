/* SPDX-License-Identifier: MIT
 * ML6 Hub freestanding XOM-safe in-game runtime (Hub v7) (PPSA38500 v01.002.001).
 *
 * Lives in 0x04790000..0x04794000 (CAVE_A01), strict XOM (0 B .rodata/.data/.bss).
 * Features:
 *   - 16 concurrent .g6mod plugin slots; hot-reload drains on_pad() before on_unload()
 *   - Dedicated native GTA VI Settings tab: Pause -> Settings -> MODS (0x051D2470 hook):
 *       * Group 1: MOD LOADER (ON/OFF toggles for all loaded .g6mod plugins)
 *       * Group 2: MOD CONTROLS & PATCHES (G6SB v2: ON/OFF toggles, int32 & float32 sliders,
 *         and self-resetting action buttons for plugins, .g6patch files & standalone payloads)
 *       * Engine literal text entry hook on TextDb::Find (0x01F6B340) for 0x66473600..0x6647363F
 *       * Zero CSettingItem_Pool usage; cloned vtables with no-op dtors & Restore-Defaults guard
 *   - Emergency Panic All-OFF: hold L1 + Touchpad for 120 pad samples (~2-3.5 s)
 *   - Hub-owned toast staging buffers, button suppression latch, 2 KiB spinlock debug log
 *   - Strict RAX preservation across hooked G6_MUTEX_LOCK_RVA
 */
#include <stddef.h>
#include <stdint.h>
#include "g6_hub_shared.h"

typedef void     (*rage9_native_fn_t)(rage9_native_ctx_t *ctx);
typedef void     (*fn_promise_init_t)(void *out_promise, uint64_t zero, uint64_t *p_ud);
typedef void     (*fn_promise_dtor_t)(void *promise);
typedef void     (*fn_play_sound_fe_t)(uint32_t sound_hash, const char *soundset_str, uint8_t b_load);
typedef uint64_t (*fn_uiapp_get_base_t)(uint64_t app);
typedef void    *(*fn_tab_alloc_t)(uint64_t size);
typedef void     (*fn_tab_ctor_t)(void *entry);
typedef void     (*fn_tab_push_t)(void *list, void *entry);
typedef void     (*fn_ui_notify_t)(void *dm_mgr, void *field_ptr, const uint32_t *hash_ptr, uint32_t flags);

typedef struct {
    uint32_t cap;
    uint32_t cnt;
    void   **rows;
    uint32_t hash;
    uint32_t order;
    uint8_t  visible;
    uint8_t  pad[7];
} g6_row_group_t; /* 0x20 */

typedef struct {
    uint32_t        cap;
    uint32_t        cnt;
    g6_row_group_t *g;
} g6_group_vec_t; /* builder + 0x218 */

typedef void (*fn_grow_groups_t)(g6_group_vec_t *v, uint32_t new_cap);
typedef void (*fn_grow_rows_t)(g6_row_group_t *g, uint32_t new_cap);

_Static_assert(sizeof(g6_row_group_t) == 0x20u, "g6_row_group_t size mismatch");
_Static_assert(__builtin_offsetof(g6_hub_state_t, arena_ready) == 0x0Cu, "arena_ready off changed");
_Static_assert(__builtin_offsetof(g6_settings_bridge_t, ready) == 0x08u, "bridge.ready off changed");
_Static_assert(__builtin_offsetof(g6_settings_bridge_t, text_hits) == 0x1Cu, "bridge.text_hits off changed");

#define LAUNDER(p) __asm__("" : "+r"(p))

#define HUB_SND_CLOSE           0x70C0EB35u
#define HUB_NAT_SET_TIMESCALE   0x06BC4840u /* Verified G6_NAT_SET_TIME_SCALE */
#define HUB_UIAPP_PAUSE_MENU    0x01C46AD2u
#define HUB_UIAPP_SETTINGS_MENU 0x72417E17u
#define HUB_UI_DM_MGR_RVA       0x0E76F540u /* CUIDataModelMgr* */

/* Recover eboot_base via RIP-relative LEA of g6_hub_pad_entry (PIE / XOM-safe) */
extern void g6_hub_pad_entry(void);
static inline uint64_t hub_get_base(void) {
    uint64_t addr;
    __asm__("leaq g6_hub_pad_entry(%%rip), %0" : "=r"(addr));
    return addr - (uint64_t)G6_HUB_CAVE_RVA;
}

static inline g6_hub_state_t *hub_get_state(void) {
    g6_hub_state_t *st = (g6_hub_state_t *)(hub_get_base() + (uint64_t)G6_HUB_BSS_RVA);
    LAUNDER(st);
    return st;
}

static inline g6_settings_ui_t *hub_get_ui(uint64_t base) {
    g6_settings_ui_t *ui = (g6_settings_ui_t *)(base + (uint64_t)G6_SETTINGS_UI_RVA);
    LAUNDER(ui);
    return ui;
}

/* 5-byte fake RAGE 9 script string getter @ hub_cave + G6_HUB_STR_GET_OFF (0xA0) */
__attribute__((section(".text.str_get"), noinline, used))
const char *g6_hub_str_get(const void *inner, int unused) {
    (void)unused;
    return *(const char * const *)((const uint8_t *)inner + 8u);
}

/* ==================== Shared gta6_api_t Implementations ==================== */

__attribute__((noinline, used))
static void api_nat_out(uint32_t rva, void *args, void *ret) {
    g6_hub_state_t *st = hub_get_state();
    rage9_native_ctx_t ctx = { args, ret, 0, 0 };
    ((rage9_native_fn_t)(st->eboot_base + (uint64_t)rva))(&ctx);
}

__attribute__((noinline, used))
static uint64_t api_nat(uint32_t rva, void *args) {
    uint64_t ret = 0;
    api_nat_out(rva, args, &ret);
    return ret;
}

__attribute__((noinline, used))
static uint64_t api_nat1(uint32_t rva, uint64_t a0) {
    return api_nat(rva, &a0);
}

__attribute__((noinline, used))
static void api_play_sound_fe(uint32_t sound_hash, const char *soundset_str) {
    if (!soundset_str) return;
    g6_hub_state_t *st = hub_get_state();
    ((fn_play_sound_fe_t)(st->eboot_base + (uint64_t)G6_FN_PLAY_SOUND_FE_RVA))(sound_hash, soundset_str, 1u);
}

__attribute__((noinline, used))
static void *api_memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; ++i) { d[i] = s[i]; __asm__ volatile("" ::: "memory"); }
    return dst;
}

__attribute__((noinline, used))
static void *api_memset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    for (size_t i = 0; i < n; ++i) { d[i] = (uint8_t)c; __asm__ volatile("" ::: "memory"); }
    return dst;
}

__attribute__((noinline, used))
static void *api_memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if ((uintptr_t)d < (uintptr_t)s) {
        for (size_t i = 0; i < n; ++i) { d[i] = s[i]; __asm__ volatile("" ::: "memory"); }
    } else if ((uintptr_t)d > (uintptr_t)s) {
        for (size_t i = n; i > 0; --i) { d[i - 1] = s[i - 1]; __asm__ volatile("" ::: "memory"); }
    }
    return dst;
}

__attribute__((noinline))
static void call_create_object_raw_asm(uint64_t fn, uint64_t model_hash, void *prom, const uint32_t *pos4) {
    register uint64_t r_fn        __asm__("rax") = fn;
    register uint64_t r_mh        __asm__("rdi") = model_hash;
    register void    *r_prom      __asm__("r10") = prom;
    register const uint32_t *r_pos __asm__("r11") = pos4;
    __asm__ volatile(
        "movdqu (%[pos]),%%xmm0\n\tsubq $24,%%rsp\n\t"
        "movq $0,0(%%rsp)\n\tmovq %[prom],8(%%rsp)\n\t"
        "xorl %%esi,%%esi\n\txorl %%edx,%%edx\n\txorl %%ecx,%%ecx\n\t"
        "xorl %%r8d,%%r8d\n\txorl %%r9d,%%r9d\n\tcallq *%[fn]\n\taddq $24,%%rsp"
        : [fn] "+r"(r_fn), [mh] "+r"(r_mh), [prom] "+r"(r_prom), [pos] "+r"(r_pos)
        :
        : "rcx","rdx","rsi","r8","r9",
          "xmm0","xmm1","xmm2","xmm3","xmm4","xmm5","xmm6","xmm7",
          "xmm8","xmm9","xmm10","xmm11","xmm12","xmm13","xmm14","xmm15",
          "memory","cc"
    );
}

__attribute__((noinline, used))
static void api_create_object_raw(uint64_t model_hash, const float pos3[3]) {
    if (!pos3) return;
    g6_hub_state_t *st = hub_get_state();
    uint64_t base = st->eboot_base;
    uint32_t p4[4];
    api_memcpy(p4, pos3, 12u);
    p4[3] = 0u;
    uint64_t prom[8], zud = 0;
    api_memset(prom, 0, sizeof(prom));
    ((fn_promise_init_t)(base + G6_FN_PROMISE_INIT_RVA))(prom, 0ULL, &zud);
    call_create_object_raw_asm(base + G6_FN_CREATE_OBJ_RAW_RVA, model_hash, prom, p4);
    ((fn_promise_dtor_t)(base + G6_FN_PROMISE_DTOR_RVA))(prom);
}

static void hub_copy_str(char *dst, uint32_t cap, const char *src) {
    if (cap == 0u) return;
    uint32_t i = 0u;
    if (src) {
        for (; i + 1u < cap && src[i] != '\0'; ++i) {
            uint8_t c = (uint8_t)src[i];
            if (c == '\n' || (c >= 0x20u && c <= 0x7Eu)) dst[i] = (char)c;
            else dst[i] = ' ';
        }
    }
    dst[i] = '\0';
}

__attribute__((noinline, used))
static void toast_dismiss_internal(g6_hub_state_t *st) {
    uint64_t ch = st->toast_channel;
    if (st->toast_handle != 0u) {
        uint64_t dargs[2] = { ch, st->toast_handle };
        api_nat(G6_NAT_UI_TOAST_DISM_H_RVA, dargs);
        st->toast_handle = 0u;
    }
    api_nat1(G6_NAT_UI_TOAST_DISMISS_RVA, ch);
    st->toast_auto_ticks = 0u;
}

__attribute__((noinline, used))
static void api_toast_dismiss(void) {
    toast_dismiss_internal(hub_get_state());
}

static uint32_t toast_ticks_from_bits(uint32_t dur_bits) {
    uint32_t exp = (dur_bits >> 23) & 0xFFu;
    if ((dur_bits & 0x80000000u) != 0u || dur_bits == 0u || exp == 0xFFu) return 0u;
    uint32_t secs = 0u;
    if (exp >= 127u + 10u) secs = 1023u;
    else if (exp >= 127u)  secs = ((dur_bits & 0x007FFFFFu) | 0x00800000u) >> (150u - exp);
    uint32_t ticks = secs * 35u + 35u;
    if (ticks < 60u) ticks = 60u;
    if (ticks > 1050u) ticks = 1050u;
    return ticks;
}

__attribute__((noinline, used))
static uint32_t toast_show_bits(g6_hub_state_t *st, const char *title, const char *body, uint32_t dur_bits) {
    toast_dismiss_internal(st);
    hub_copy_str(st->active_title, sizeof(st->active_title), title);
    hub_copy_str(st->active_body,  sizeof(st->active_body),  body);
    st->title_inner.text = st->active_title;
    st->body_inner.text  = st->active_body;
    if (st->toast_dur_off <= sizeof(st->toast_obj.data) - 4u) {
        *(uint32_t *)(st->toast_obj.data + st->toast_dur_off) = dur_bits;
    }
    uint32_t h = (uint32_t)api_nat1(G6_NAT_UI_TOAST1_POST_RVA, (uint64_t)(uintptr_t)&st->toast_obj);
    st->toast_handle = h;
    st->toast_posted_count++;
    st->toast_auto_ticks = toast_ticks_from_bits(dur_bits);
    return h;
}

__attribute__((noinline, used))
static uint32_t api_toast_show_bits(const char *title, const char *body, uint32_t dur_bits) {
    return toast_show_bits(hub_get_state(), title, body, dur_bits);
}

__attribute__((noinline, used))
static uint32_t api_is_paused(void) {
    uint64_t base = hub_get_base();
    return ((*(const volatile uint8_t *)(base + G6_TIMER_CODE_PAUSED_RVA) |
             *(const volatile uint8_t *)(base + G6_TIMER_USER_PAUSED_RVA) |
             *(const volatile uint8_t *)(base + G6_TIMER_SYS_PAUSED_RVA)) != 0u) ? 1u : 0u;
}

__attribute__((noinline, used))
static uint32_t api_game_frame(void) {
    return *(const volatile uint32_t *)(hub_get_base() + G6_TIMER_GAME_FRAME_RVA);
}

__attribute__((noinline, used))
static uint64_t api_local_ped(void) {
    return *(const volatile uint64_t *)(hub_get_base() + G6_LOCAL_PED_RVA);
}

__attribute__((noinline, used))
static int api_is_ped_dead(uint64_t ped_ptr) {
    if (ped_ptr < 0x400000ULL || ped_ptr >= 0x0000800000000000ULL) return 0;
    uint64_t tbl = *(const volatile uint64_t *)(hub_get_base() + G6_LIFE_STATE_TBL_RVA);
    if (tbl < 0x400000ULL || tbl >= 0x0000800000000000ULL) return 0;
    uint8_t ls = *(const volatile uint8_t *)(tbl + ((*(const volatile uint32_t *)(ped_ptr + 0x9Cu)) & 0x1FFFFu));
    return (ls == 5u || ls == 6u);
}

__attribute__((noinline, used))
static void api_log(const char *msg) {
    if (!msg) return;
    g6_hub_state_t *st = hub_get_state();
    uint32_t acquired = 0u;
    for (uint32_t tries = 0u; tries < 1024u; ++tries) {
        if (!__sync_lock_test_and_set(&st->log_lock, 1u)) { acquired = 1u; break; }
        __asm__ volatile("pause" ::: "memory");
    }
    if (!acquired) return;
    uint32_t wp = st->log_write_pos;
    uint32_t mask = G6_LOG_BUF_SIZE - 1u;
    for (uint32_t i = 0u; i < 256u && msg[i] != '\0'; ++i) {
        st->log_buf[wp & mask] = msg[i];
        wp++;
        if (wp >= G6_LOG_BUF_SIZE) st->log_wrapped = 1u;
    }
    st->log_buf[wp & mask] = '\n';
    wp++;
    if (wp >= G6_LOG_BUF_SIZE) st->log_wrapped = 1u;
    st->log_write_pos = wp;
    st->log_total_lines++;
    __sync_lock_release(&st->log_lock);
}

/* ==================== String Formatting Helpers (0 B .rodata) ==================== */

static char *ui_put_ch(char *p, char *end, char c) {
    if (p < end) *p++ = c;
    return p;
}

static char *ui_put_str(char *p, char *end, const char *s, uint32_t max_chars) {
    if (!s) return p;
    uint32_t n = 0u;
    while (*s && p < end && n < max_chars) {
        uint8_t c = (uint8_t)*s++;
        if (c != '\n' && (c == '~' || c == '<' || c == '>' || c < 0x20u || c == 0x7Fu)) c = ' ';
        *p++ = (char)c;
        n++;
    }
    return p;
}

static char *ui_put_u32(char *p, char *end, uint32_t v) {
    char tmp[10];
    uint32_t n = 0u;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 10u);
    while (n > 0u && p < end) *p++ = tmp[--n];
    return p;
}

static char *ui_put_i32(char *p, char *end, int32_t v) {
    uint32_t mag = (v < 0) ? (0u - (uint32_t)v) : (uint32_t)v;
    if (v < 0) p = ui_put_ch(p, end, '-');
    return ui_put_u32(p, end, mag);
}

/* ==================== Native GTA VI Settings Menu (MODS Tab + Sliders + G6SB) ==================== */

static void settings_notify_field(uint64_t base, void *field_ptr) {
    uint64_t dm = *(const volatile uint64_t *)(base + HUB_UI_DM_MGR_RVA);
    if (dm < 0x400000ULL || dm >= 0x0000800000000000ULL) return;
    uint32_t nh = G6_UI_NOTIFY_HASH;
    ((fn_ui_notify_t)(base + G6_SETTINGS_NOTIFY_RVA))((void *)dm, field_ptr, &nh, 0u);
}

static void settings_clone_slider_vt(uint64_t base, uint64_t pri_rva, uint64_t if60_rva,
                                     uint64_t *dst_pri, uint64_t *dst_if60) {
    uint64_t noop_fn = base + G6_FN_NOOP_RET_RVA;
    uint64_t ret1_fn = base + G6_FN_RET1_RVA;
    uint64_t cave    = base + G6_HUB_CAVE_RVA;

    api_memcpy(dst_pri, (const void *)(base + pri_rva - 0x10u), 19u * 8u);
    dst_pri[2 + 1]  = noop_fn;                             /* +0x08 dtor: no-op */
    dst_pri[2 + 4]  = base + G6_SETTINGS_TYPE_VT20_RVA;    /* +0x20 plain row type id (Restore Defaults safe!) */
    dst_pri[2 + 5]  = base + G6_SETTINGS_TYPE_VT28_RVA;    /* +0x28 */
    dst_pri[2 + 6]  = base + G6_SETTINGS_TYPE_VT30_RVA;    /* +0x30 */
    dst_pri[2 + 7]  = base + G6_SETTINGS_TYPE_VT38_RVA;    /* +0x38 */
    dst_pri[2 + 13] = noop_fn;                             /* +0x68 init bounds: no-op */
    dst_pri[2 + 14] = ret1_fn;                             /* +0x70 visibility: always 1 */
    dst_pri[2 + 15] = noop_fn;                             /* +0x78 refresh from member: no-op */
    dst_pri[2 + 16] = cave + G6_HUB_SLIDER_VT80_OFF;       /* +0x80 primary OnValueChanged */

    api_memcpy(dst_if60, (const void *)(base + if60_rva - 0x10u), 5u * 8u);
    dst_if60[2 + 1] = noop_fn;                             /* +0x08 dtor: no-op */
    dst_if60[2 + 2] = cave + G6_HUB_IF60_VT10_OFF;         /* +0x10 listener OnValueChanged */
}

static void settings_init_once(g6_hub_state_t *st, uint64_t base) {
    g6_settings_ui_t *ui = hub_get_ui(base);

    volatile uint8_t *raw = (volatile uint8_t *)ui;
    for (uint32_t off = 0u; off < G6_SETTINGS_UI_MAX; off += 0x1000u) {
        raw[off] = 0u;
    }
    api_memset(ui, 0, G6_SETTINGS_UI_MAX);

    uint64_t noop_fn = base + G6_FN_NOOP_RET_RVA;
    uint64_t ret1_fn = base + G6_FN_RET1_RVA;
    uint64_t cave    = base + G6_HUB_CAVE_RVA;

    /* Clone bool toggle vtables (from -0x10 to preserve offset-to-top) */
    api_memcpy(ui->vt_primary, (const void *)(base + G6_SETTINGS_ROW_VT_PRI_RVA - 0x10u), 19u * 8u);
    ui->vt_primary[2 + 1]  = noop_fn;
    ui->vt_primary[2 + 14] = ret1_fn;
    ui->vt_primary[2 + 15] = noop_fn;
    ui->vt_primary[2 + 16] = cave + G6_HUB_ROW_VT80_OFF;

    api_memcpy(ui->vt_sub08, (const void *)(base + G6_SETTINGS_ROW_VT_08_RVA - 0x10u), 8u * 8u);
    ui->vt_sub08[2 + 1] = noop_fn;

    api_memcpy(ui->vt_sub10, (const void *)(base + G6_SETTINGS_ROW_VT_10_RVA - 0x10u), 12u * 8u);
    ui->vt_sub10[2 + 1] = noop_fn;

    api_memcpy(ui->vt_sub40, (const void *)(base + G6_SETTINGS_ROW_VT_40_RVA - 0x10u), 5u * 8u);
    ui->vt_sub40[2 + 1] = noop_fn;
    ui->vt_sub40[2 + 2] = cave + G6_HUB_IF40_VT10_OFF;

    /* Clone s32 & f32 slider vtables */
    settings_clone_slider_vt(base, G6_SETTINGS_S32_VT_PRI_RVA, G6_SETTINGS_S32_VT_60_RVA, ui->vt_s32, ui->vt_s32_60);
    settings_clone_slider_vt(base, G6_SETTINGS_F32_VT_PRI_RVA, G6_SETTINGS_F32_VT_60_RVA, ui->vt_f32, ui->vt_f32_60);

    api_memcpy(&ui->str, &st->str, sizeof(ui->str));

    void *txt_vtbl = (void *)(base + G6_TEXT_ENTRY_VTBL_RVA);
    ui->text_entries[G6_TEXT_IDX_GROUP].vtbl      = txt_vtbl;
    ui->text_entries[G6_TEXT_IDX_TAB].vtbl        = txt_vtbl;
    ui->text_entries[G6_TEXT_IDX_EMPTY_LBL].vtbl  = txt_vtbl;
    ui->text_entries[G6_TEXT_IDX_EMPTY_DESC].vtbl = txt_vtbl;
    ui->text_entries[G6_TEXT_IDX_CTRL_GROUP].vtbl = txt_vtbl;
    __atomic_store_n(&ui->text_entries[G6_TEXT_IDX_GROUP].text,      ui->str.title,      __ATOMIC_RELEASE);
    __atomic_store_n(&ui->text_entries[G6_TEXT_IDX_TAB].text,        ui->str.tab_title,  __ATOMIC_RELEASE);
    __atomic_store_n(&ui->text_entries[G6_TEXT_IDX_EMPTY_LBL].text,  ui->str.empty_lbl,  __ATOMIC_RELEASE);
    __atomic_store_n(&ui->text_entries[G6_TEXT_IDX_EMPTY_DESC].text, ui->str.empty_desc, __ATOMIC_RELEASE);
    __atomic_store_n(&ui->text_entries[G6_TEXT_IDX_CTRL_GROUP].text, ui->str.ctrl_title, __ATOMIC_RELEASE);

    ui->bridge.magic         = G6_SETTINGS_BRIDGE_MAGIC;
    ui->bridge.abi_version   = G6_SETTINGS_BRIDGE_ABI;
    ui->bridge.max_toggles   = G6_MAX_EXT_TOGGLES;
    ui->bridge.page_hash     = G6_UI_DEFAULT_PAGE;
    ui->bridge.last_rcx_diff = 0xFFFFFFFEu;
    __atomic_store_n(&ui->bridge.ready, 1u, __ATOMIC_RELEASE);
}

static void settings_fill_toggle_row(g6_settings_ui_t *ui, uint32_t k, uint32_t lbl_hash,
                                     uint32_t desc_hash, uint8_t bool_val, uint8_t disabled_flag) {
    uint8_t *r = ui->rows[k];
    api_memset(r, 0, G6_UI_ROW_SIZE);
    *(void **)(r + 0x00u)    = &ui->vt_primary[2];
    *(void **)(r + 0x08u)    = &ui->vt_sub08[2];
    *(void **)(r + 0x10u)    = &ui->vt_sub10[2];
    *(uint32_t *)(r + 0x1Cu) = lbl_hash;
    *(uint32_t *)(r + 0x20u) = desc_hash;
    *(uint32_t *)(r + 0x34u) = G6_UI_WIDGET_BOOL;
    r[0x38u]                 = disabled_flag ? 1u : 0u;
    r[0x39u]                 = disabled_flag ? 0u : 1u;
    *(void **)(r + 0x40u)    = &ui->vt_sub40[2];
    *(uint32_t *)(r + 0x48u) = G6_UI_ROW_CONST_48;
    r[0x4Cu]                 = bool_val & 1u;
}

static void settings_fill_slider_row(g6_settings_ui_t *ui, uint32_t k, uint32_t lbl_hash,
                                     uint32_t desc_hash, const g6_ext_toggle_t *ext,
                                     uint8_t is_float, uint8_t disabled_flag) {
    uint8_t *r = ui->rows[k];
    api_memset(r, 0, G6_UI_ROW_SIZE);
    *(void **)(r + 0x00u)    = is_float ? &ui->vt_f32[2] : &ui->vt_s32[2];
    *(void **)(r + 0x08u)    = &ui->vt_sub08[2];
    *(void **)(r + 0x10u)    = &ui->vt_sub10[2];
    *(uint32_t *)(r + 0x1Cu) = lbl_hash;
    *(uint32_t *)(r + 0x20u) = desc_hash;
    *(uint32_t *)(r + 0x34u) = is_float ? G6_UI_WIDGET_F32 : G6_UI_WIDGET_S32;
    r[0x38u]                 = disabled_flag ? 1u : 0u;
    r[0x39u]                 = disabled_flag ? 0u : 1u;
    /* +0x48 = 1 (odd low byte prevents 0x051BEA90 clobber; +0x40/+0x50 stay 0) */
    *(uint64_t *)(r + 0x48u) = 1ULL;
    if (is_float) *(uint32_t *)(r + 0x58u) = G6_UI_FMT_F32;
    *(void **)(r + 0x60u)    = is_float ? &ui->vt_f32_60[2] : &ui->vt_s32_60[2];

    uint32_t cur_v = __atomic_load_n(&ext->value, __ATOMIC_ACQUIRE);
    *(uint32_t *)(r + 0x68u) = cur_v;
    *(uint32_t *)(r + 0x6Cu) = ext->min_bits;
    *(uint32_t *)(r + 0x70u) = ext->max_bits;
    *(uint32_t *)(r + 0x74u) = ext->step_bits;
    if (!is_float) {
        *(uint32_t *)(r + 0x78u) = cur_v - ext->min_bits;
        *(uint32_t *)(r + 0x7Cu) = ext->max_bits - ext->min_bits;
    } else {
        *(uint32_t *)(r + 0x78u) = ext->last_off_bits;
        *(uint32_t *)(r + 0x7Cu) = ext->range_bits;
    }
}

static int settings_row_index(g6_settings_ui_t *ui, uint8_t *row, uint32_t *out_k) {
    uintptr_t r_base = (uintptr_t)&ui->rows[0][0];
    uintptr_t r_addr = (uintptr_t)row;
    if (r_addr < r_base) return 0;
    uintptr_t diff = r_addr - r_base;
    if (diff >= (uintptr_t)(G6_UI_MAX_ROWS * G6_UI_ROW_SIZE) || (diff % G6_UI_ROW_SIZE) != 0u)
        return 0;
    *out_k = (uint32_t)(diff / G6_UI_ROW_SIZE);
    return 1;
}

__attribute__((noinline, used))
static void settings_on_toggle(uint8_t *row, void *field) {
    uint64_t base = hub_get_base();
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC || !st->enabled ||
        !__atomic_load_n(&st->arena_ready, __ATOMIC_ACQUIRE))
        return;

    g6_settings_ui_t *ui = hub_get_ui(base);
    if (!__atomic_load_n(&ui->bridge.ready, __ATOMIC_ACQUIRE)) return;

    uint32_t k = 0u;
    if (!settings_row_index(ui, row, &k)) return;

    __atomic_fetch_add(&ui->bridge.toggle_hits, 1u, __ATOMIC_RELAXED);
    uint32_t fdiff = field ? (uint32_t)((uintptr_t)field - (uintptr_t)row) : 0xFFFFFFFFu;
    __atomic_store_n(&ui->bridge.last_rcx_diff, fdiff, __ATOMIC_RELAXED);

    if (field != NULL && field != (void *)(row + 0x4Cu)) return;

    uint8_t val = row[0x4Cu] & 1u;
    if (val == ui->row_shadow[k]) return;
    ui->row_shadow[k] = val;

    uint8_t kind = ui->row_kind[k];
    uint8_t tgt  = ui->row_target[k];
    uint32_t gen = ui->row_gen[k];

    if (kind == G6_UI_KIND_PLUGIN && tgt < G6_MAX_SLOTS) {
        g6_slot_meta_t *meta = &ui->slot_meta[tgt];
        if (__atomic_load_n(&meta->generation, __ATOMIC_ACQUIRE) != gen ||
            __atomic_load_n(&meta->retiring, __ATOMIC_ACQUIRE) != 0u)
            return;

        __atomic_store_n(&meta->desired_on, (uint32_t)val, __ATOMIC_SEQ_CST);
        g6_slot_t *sl = &st->slots[tgt];
        for (uint32_t tries = 0u; tries < 4u; ++tries) {
            uint32_t s = __atomic_load_n(&sl->state, __ATOMIC_SEQ_CST);
            if (val == 0u) {
                if (s == G6_SLOT_ACTIVE) {
                    if (__atomic_compare_exchange_n(&sl->state, &s, G6_SLOT_PENDING_DISABLE,
                                                    0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                        break;
                } else if (s == G6_SLOT_PENDING_INIT) {
                    if (__atomic_compare_exchange_n(&sl->state, &s, G6_SLOT_DISABLED,
                                                    0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                        break;
                } else {
                    break;
                }
            } else {
                if (s == G6_SLOT_DISABLED) {
                    if (__atomic_compare_exchange_n(&sl->state, &s, G6_SLOT_PENDING_INIT,
                                                    0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                        break;
                } else if (s == G6_SLOT_PENDING_DISABLE) {
                    if (__atomic_compare_exchange_n(&sl->state, &s, G6_SLOT_ACTIVE,
                                                    0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                        break;
                } else {
                    break;
                }
            }
        }
    } else if (kind == G6_UI_KIND_EXT && tgt < G6_MAX_EXT_TOGGLES) {
        g6_ext_toggle_t *ext = &ui->bridge.ext[tgt];
        if (__atomic_load_n(&ext->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE ||
            __atomic_load_n(&ext->generation, __ATOMIC_ACQUIRE) != gen ||
            (ext->flags & G6_EXT_FLAG_READONLY) != 0u)
            return;
        if (ext->kind == G6_CTRL_ACTION) {
            if (val == 1u) {
                __atomic_fetch_add(&ext->value, 1u, __ATOMIC_RELEASE);
                __atomic_fetch_add(&ext->change_seq, 1u, __ATOMIC_SEQ_CST);
                __atomic_fetch_add(&ui->bridge.ext_dirty_seq, 1u, __ATOMIC_RELEASE);
                row[0x4Cu] = 0u;
                ui->row_shadow[k] = 0u;
                settings_notify_field(base, row + 0x4Cu);
            }
        } else {
            __atomic_store_n(&ext->value, (uint32_t)val, __ATOMIC_RELEASE);
            __atomic_fetch_add(&ext->change_seq, 1u, __ATOMIC_SEQ_CST);
            __atomic_fetch_add(&ui->bridge.ext_dirty_seq, 1u, __ATOMIC_RELEASE);
        }
    }
}

__attribute__((noinline, used))
static void settings_on_slider(uint8_t *row) {
    uint64_t base = hub_get_base();
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC || !st->enabled ||
        !__atomic_load_n(&st->arena_ready, __ATOMIC_ACQUIRE))
        return;

    g6_settings_ui_t *ui = hub_get_ui(base);
    if (!__atomic_load_n(&ui->bridge.ready, __ATOMIC_ACQUIRE)) return;

    uint32_t k = 0u;
    if (!settings_row_index(ui, row, &k)) return;
    __atomic_fetch_add(&ui->bridge.slider_hits, 1u, __ATOMIC_RELAXED);

    uint8_t tgt = ui->row_target[k];
    if (ui->row_kind[k] != G6_UI_KIND_EXT || tgt >= G6_MAX_EXT_TOGGLES) return;
    g6_ext_toggle_t *ext = &ui->bridge.ext[tgt];
    if (__atomic_load_n(&ext->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE ||
        __atomic_load_n(&ext->generation, __ATOMIC_ACQUIRE) != ui->row_gen[k] ||
        (ext->flags & G6_EXT_FLAG_READONLY) != 0u)
        return;

    uint32_t raw_val = *(const volatile uint32_t *)(row + 0x68u);
    uint32_t raw_off = *(const volatile uint32_t *)(row + 0x78u);
    ext->last_off_bits = raw_off;

    if (ext->kind == G6_CTRL_INT) {
        int32_t v   = (int32_t)raw_val;
        int32_t mn  = (int32_t)ext->min_bits;
        int32_t mx  = (int32_t)ext->max_bits;
        if (v < mn) v = mn;
        if (v > mx) v = mx;
        *(int32_t *)(row + 0x68u)  = v;
        *(uint32_t *)(row + 0x78u) = (uint32_t)v - (uint32_t)mn;
        settings_notify_field(base, row + 0x78u);
        uint32_t uv = (uint32_t)v;
        if (uv != __atomic_load_n(&ext->value, __ATOMIC_RELAXED)) {
            __atomic_store_n(&ext->value, uv, __ATOMIC_RELEASE);
            __atomic_fetch_add(&ext->change_seq, 1u, __ATOMIC_SEQ_CST);
            __atomic_fetch_add(&ui->bridge.ext_dirty_seq, 1u, __ATOMIC_RELEASE);
        }
    } else if (ext->kind == G6_CTRL_FLOAT) {
        if (raw_val != __atomic_load_n(&ext->value, __ATOMIC_RELAXED)) {
            __atomic_store_n(&ext->value, raw_val, __ATOMIC_RELEASE);
            __atomic_fetch_add(&ext->change_seq, 1u, __ATOMIC_SEQ_CST);
            __atomic_fetch_add(&ui->bridge.ext_dirty_seq, 1u, __ATOMIC_RELEASE);
        }
    }
}

__attribute__((section(".text.row_vt80"), noinline, used))
void g6_hub_row_vt80(uint8_t *row, const uint32_t *prop_hash, uint8_t prop_type, void *field) {
    (void)prop_hash; (void)prop_type;
    settings_on_toggle(row, field);
}

__attribute__((section(".text.if40_vt10"), noinline, used))
void g6_hub_if40_vt10(uint8_t *ifc, const uint32_t *prop_hash, uint8_t prop_type, void *field) {
    (void)prop_hash; (void)prop_type;
    settings_on_toggle(ifc - 0x40u, field);
}

__attribute__((section(".text.slider_vt80"), noinline, used))
void g6_hub_slider_vt80(uint8_t *row, const uint32_t *prop_hash, uint8_t prop_type, void *field) {
    (void)prop_hash; (void)prop_type; (void)field;
    settings_on_slider(row);
}

__attribute__((section(".text.if60_vt10"), noinline, used))
void g6_hub_if60_vt10(uint8_t *ifc, const uint32_t *prop_hash, uint8_t prop_type, void *field) {
    (void)prop_hash; (void)prop_type; (void)field;
    settings_on_slider(ifc - 0x60u);
}

static void settings_push_tab(uint64_t base, void *list,
                              uint32_t page_hash, uint32_t deeplink_hash, uint32_t title_hash) {
    uint8_t *e = (uint8_t *)((fn_tab_alloc_t)(base + G6_SETTINGS_TAB_ALLOC_RVA))(0x40u);
    if (!e) return;
    api_memset(e, 0, 0x40u);
    ((fn_tab_ctor_t)(base + G6_SETTINGS_TAB_CTOR_RVA))(e);
    *(uint64_t *)(e + 0x18u) = 0ULL;
    *(uint32_t *)(e + 0x20u) = 0u;
    e[0x24u]                 = 0u;
    *(void **)(e + 0x00u)    = (void *)(base + G6_SETTINGS_TAB_VT00_RVA);
    *(void **)(e + 0x10u)    = (void *)(base + G6_SETTINGS_TAB_VT10_RVA);
    *(uint32_t *)(e + 0x28u) = page_hash;
    *(uint32_t *)(e + 0x2Cu) = deeplink_hash;
    *(uint32_t *)(e + 0x30u) = title_hash;
    *(uint32_t *)(e + 0x34u) = 0xE4DF46D5u; /* plain list layout */
    e[0x38u]                 = 0u;

    ((fn_tab_push_t)(base + G6_SETTINGS_TAB_PUSH_RVA))(list, e);
}

/* Called from g6_hub_settings_tab_entry right after pushing Audio tab in CSettingsMenuApp::OnOpen */
__attribute__((noinline, used))
void g6_settings_add_mods_tab(uint64_t base, void *list) {
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC || !st->enabled ||
        !__atomic_load_n(&st->arena_ready, __ATOMIC_ACQUIRE))
        return;

    g6_settings_ui_t *ui = hub_get_ui(base);
    if (!__atomic_load_n(&ui->bridge.ready, __ATOMIC_ACQUIRE)) return;

    /* Push 2 native Rockstar tabs right after AUDIO: MODS (plugin switches) + MOD OPTIONS (sliders/toggles) */
    settings_push_tab(base, list, G6_SETTINGS_PAGE_MODS,
                      G6_SETTINGS_MODS_DEEPLINK, G6_TEXT_HASH_BASE + G6_TEXT_IDX_TAB);
    settings_push_tab(base, list, G6_SETTINGS_PAGE_OPTIONS,
                      G6_SETTINGS_OPTIONS_DEEPLINK, G6_TEXT_HASH_BASE + G6_TEXT_IDX_CTRL_GROUP);
    __atomic_fetch_add(&ui->bridge.tab_hits, 1u, __ATOMIC_RELAXED);
}

static void settings_append_group(uint64_t base, uint8_t *builder, g6_settings_ui_t *ui,
                                  uint32_t group_hash, uint32_t order,
                                  uint32_t start_idx, uint32_t cnt) {
    if (cnt == 0u) return;
    /* Distinct descending sort keys within the group */
    for (uint32_t i = 0u; i < cnt; ++i) {
        *(uint32_t *)(ui->rows[start_idx + i] + 0x18u) = cnt - i;
    }
    g6_group_vec_t *v = (g6_group_vec_t *)(builder + 0x218u);
    if (v->cnt == v->cap) {
        uint32_t c = v->cnt;
        uint32_t new_cap = c + ((c < 3u ? 2u : c) >> 1);
        ((fn_grow_groups_t)(base + G6_SETTINGS_GROW_GRPS_RVA))(v, new_cap);
    }
    if (!v->g || v->cnt >= v->cap) return;

    g6_row_group_t *g = &v->g[v->cnt];
    api_memset(g, 0, sizeof(*g));
    g->hash  = group_hash;
    g->order = order;

    uint32_t rcap = (cnt < 8u) ? 8u : cnt;
    ((fn_grow_rows_t)(base + G6_SETTINGS_GROW_ROWS_RVA))(g, rcap);
    if (!g->rows || g->cap < cnt) return;

    v->cnt++;
    for (uint32_t i = 0u; i < cnt; ++i) {
        g->rows[g->cnt++] = &ui->rows[start_idx + i][0];
    }
}

/* Called from g6_hub_settings_pop_entry right after 0x08C42A40 and before sort/publish */
__attribute__((noinline, used))
void g6_settings_post_enum(uint64_t base, uint8_t *builder, uint32_t page_hash) {
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC || !st->enabled ||
        !__atomic_load_n(&st->arena_ready, __ATOMIC_ACQUIRE))
        return;

    g6_settings_ui_t *ui = hub_get_ui(base);
    if (!__atomic_load_n(&ui->bridge.ready, __ATOMIC_ACQUIRE)) return;

    __atomic_fetch_add(&ui->bridge.pop_hits, 1u, __ATOMIC_RELAXED);
    __atomic_store_n(&ui->bridge.last_page_hash, page_hash, __ATOMIC_RELAXED);
    int is_mods_tab = (page_hash == ui->bridge.page_hash) ? 1 : 0;
    int is_opts_tab = (page_hash == G6_SETTINGS_PAGE_OPTIONS) ? 1 : 0;
    if (!is_mods_tab && !is_opts_tab) return;

    void *txt_vtbl = (void *)(base + G6_TEXT_ENTRY_VTBL_RVA);

    if (is_mods_tab) {
        /* Tab 1 (MODS): Loaded .g6mod plugin switches in disjoint rows [0..15] */
        uint32_t n = 0u;
        for (uint32_t i = 0u; i < G6_MAX_SLOTS && n < G6_MAX_SLOTS; ++i) {
            g6_slot_t *sl = &st->slots[i];
            uint32_t s = __atomic_load_n(&sl->state, __ATOMIC_ACQUIRE);
            if (s == G6_SLOT_EMPTY || s == G6_SLOT_UNLOADED) continue;

            g6_slot_meta_t *meta = &ui->slot_meta[i];
            if (__atomic_load_n(&meta->retiring, __ATOMIC_ACQUIRE) != 0u) continue;
            uint32_t gen = __atomic_load_n(&meta->generation, __ATOMIC_ACQUIRE);

            uint8_t bool_val = 0u;
            if (s == G6_SLOT_ACTIVE || s == G6_SLOT_PENDING_INIT) bool_val = 1u;
            else if ((s == G6_SLOT_INITIALIZING || s == G6_SLOT_STOPPING) &&
                     __atomic_load_n(&meta->desired_on, __ATOMIC_ACQUIRE) != 0u) bool_val = 1u;
            uint8_t disabled_flag = (s == G6_SLOT_FAILED) ? 1u : 0u;

            const char *nm = (meta->name[0] != '\0') ? meta->name : sl->slug;
            char *lp = ui->row_label[n];
            char *le = lp + sizeof(ui->row_label[n]) - 1u;
            lp = ui_put_str(lp, le, nm, 44u);
            *lp = '\0';

            char *dp = ui->plugin_desc[i];
            char *de = dp + sizeof(ui->plugin_desc[i]) - 1u;
            if (s == G6_SLOT_FAILED) {
                dp = ui_put_str(dp, de, ui->str.err_pfx, 16u);
                dp = ui_put_i32(dp, de, sl->init_rc);
            } else {
                if (meta->desc[0] != '\0') {
                    dp = ui_put_str(dp, de, meta->desc, 107u);
                    dp = ui_put_ch(dp, de, '\n');
                    dp = ui_put_ch(dp, de, '\n');
                }
                if (meta->version[0] != '\0') {
                    dp = ui_put_ch(dp, de, 'v');
                    dp = ui_put_str(dp, de, meta->version, 11u);
                }
                if (meta->author[0] != '\0') {
                    dp = ui_put_str(dp, de, ui->str.by_pfx, 8u);
                    dp = ui_put_str(dp, de, meta->author, 23u);
                }
                dp = ui_put_str(dp, de, ui->str.sep_pfx, 8u);
                const char *st_txt = ui->str.st_pend;
                if (s == G6_SLOT_ACTIVE) st_txt = ui->str.st_active;
                else if (s == G6_SLOT_DISABLED) st_txt = ui->str.st_off;
                dp = ui_put_str(dp, de, st_txt, 16u);
            }
            *dp = '\0';

            uint32_t lbl_idx  = G6_TEXT_IDX_ROW_LBL0 + n;
            uint32_t desc_idx = G6_TEXT_IDX_ROW_DESC0 + n;
            ui->text_entries[lbl_idx].vtbl  = txt_vtbl;
            ui->text_entries[desc_idx].vtbl = txt_vtbl;
            __atomic_store_n(&ui->text_entries[lbl_idx].text,  ui->row_label[n],   __ATOMIC_RELEASE);
            __atomic_store_n(&ui->text_entries[desc_idx].text, ui->plugin_desc[i], __ATOMIC_RELEASE);

            ui->row_kind[n]   = G6_UI_KIND_PLUGIN;
            ui->row_target[n] = (uint8_t)i;
            ui->row_shadow[n] = bool_val;
            ui->row_gen[n]    = gen;
            settings_fill_toggle_row(ui, n, G6_TEXT_HASH_BASE + lbl_idx, G6_TEXT_HASH_BASE + desc_idx,
                                     bool_val, disabled_flag);
            n++;
        }

        if (n == 0u) {
            ui->row_kind[0]   = G6_UI_KIND_INFO;
            ui->row_target[0] = 0u;
            ui->row_shadow[0] = 0u;
            ui->row_gen[0]    = 0u;
            settings_fill_toggle_row(ui, 0u,
                                     G6_TEXT_HASH_BASE + G6_TEXT_IDX_EMPTY_LBL,
                                     G6_TEXT_HASH_BASE + G6_TEXT_IDX_EMPTY_DESC,
                                     0u, 1u);
            n = 1u;
        }
        settings_append_group(base, builder, ui, G6_TEXT_HASH_BASE + G6_TEXT_IDX_GROUP,
                              0xFFFFFFFFu, 0u, n);
        __atomic_store_n(&ui->bridge.active_rows, n, __ATOMIC_RELAXED);
        __atomic_fetch_add(&ui->bridge.pop_injected, 1u, __ATOMIC_RELAXED);
        return;
    }

    /* Tab 2 (MOD OPTIONS): G6SB v2 sliders, toggles, actions & .g6patch in disjoint rows [16..27] */
    uint32_t ext_start = G6_MAX_SLOTS;
    uint32_t n = ext_start;
    for (uint32_t e = 0u; e < G6_MAX_EXT_TOGGLES && n < G6_UI_MAX_ROWS; ++e) {
        g6_ext_toggle_t *ext = &ui->bridge.ext[e];
        if (__atomic_load_n(&ext->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) continue;
        uint32_t gen = __atomic_load_n(&ext->generation, __ATOMIC_ACQUIRE);
        uint8_t disabled_flag = (ext->flags & G6_EXT_FLAG_READONLY) ? 1u : 0u;

        char *lp = ui->row_label[n];
        char *le = lp + sizeof(ui->row_label[n]) - 1u;
        if (ext->flags & G6_EXT_FLAG_G6PATCH) {
            lp = ui_put_str(lp, le, ui->str.patch_pfx, 12u);
        }
        lp = ui_put_str(lp, le, ext->name, 40u);
        *lp = '\0';

        char *dp = ui->ext_desc[e];
        char *de = dp + sizeof(ui->ext_desc[e]) - 1u;
        dp = ui_put_str(dp, de, ext->desc, 64u);
        *dp = '\0';

        uint32_t lbl_idx  = G6_TEXT_IDX_ROW_LBL0 + n;
        uint32_t desc_idx = G6_TEXT_IDX_ROW_DESC0 + n;
        ui->text_entries[lbl_idx].vtbl  = txt_vtbl;
        ui->text_entries[desc_idx].vtbl = txt_vtbl;
        __atomic_store_n(&ui->text_entries[lbl_idx].text,  ui->row_label[n], __ATOMIC_RELEASE);
        __atomic_store_n(&ui->text_entries[desc_idx].text, ui->ext_desc[e],  __ATOMIC_RELEASE);

        ui->row_kind[n]   = G6_UI_KIND_EXT;
        ui->row_target[n] = (uint8_t)e;
        ui->row_gen[n]    = gen;

        if (ext->kind == G6_CTRL_INT || ext->kind == G6_CTRL_FLOAT) {
            ui->row_shadow[n] = 0u;
            settings_fill_slider_row(ui, n, G6_TEXT_HASH_BASE + lbl_idx, G6_TEXT_HASH_BASE + desc_idx,
                                     ext, (ext->kind == G6_CTRL_FLOAT) ? 1u : 0u, disabled_flag);
        } else {
            uint8_t bval = (ext->kind == G6_CTRL_ACTION) ? 0u
                               : (uint8_t)(__atomic_load_n(&ext->value, __ATOMIC_ACQUIRE) & 1u);
            ui->row_shadow[n] = bval;
            settings_fill_toggle_row(ui, n, G6_TEXT_HASH_BASE + lbl_idx, G6_TEXT_HASH_BASE + desc_idx,
                                     bval, disabled_flag);
        }
        n++;
    }
    uint32_t ext_cnt = n - ext_start;

    if (ext_cnt == 0u) {
        uint32_t lbl_idx  = G6_TEXT_IDX_ROW_LBL0 + ext_start;
        uint32_t desc_idx = G6_TEXT_IDX_ROW_DESC0 + ext_start;
        ui->text_entries[lbl_idx].vtbl  = txt_vtbl;
        ui->text_entries[desc_idx].vtbl = txt_vtbl;
        __atomic_store_n(&ui->text_entries[lbl_idx].text,  ui->str.no_opt_lbl,  __ATOMIC_RELEASE);
        __atomic_store_n(&ui->text_entries[desc_idx].text, ui->str.no_opt_desc, __ATOMIC_RELEASE);

        ui->row_kind[ext_start]   = G6_UI_KIND_INFO;
        ui->row_target[ext_start] = 0u;
        ui->row_shadow[ext_start] = 0u;
        ui->row_gen[ext_start]    = 0u;
        settings_fill_toggle_row(ui, ext_start,
                                 G6_TEXT_HASH_BASE + lbl_idx,
                                 G6_TEXT_HASH_BASE + desc_idx,
                                 0u, 1u);
        ext_cnt = 1u;
    }

    settings_append_group(base, builder, ui, G6_TEXT_HASH_BASE + G6_TEXT_IDX_CTRL_GROUP,
                          0xFFFFFFFFu, ext_start, ext_cnt);
    __atomic_store_n(&ui->bridge.active_rows, ext_cnt, __ATOMIC_RELAXED);
    __atomic_fetch_add(&ui->bridge.pop_injected, 1u, __ATOMIC_RELAXED);
}

/* ==================== Core Hub Dispatchers ==================== */

static uint32_t hub_is_ui_app_active(uint64_t base, uint32_t app_hash) {
    uint64_t mgr = *(const volatile uint64_t *)(base + G6_UI_APP_MGR_RVA);
    if (mgr < 0x400000ULL || mgr >= 0x0000800000000000ULL) return 0u;
    uint64_t arr = *(const volatile uint64_t *)(mgr + 0x20u);
    uint16_t cnt = *(const volatile uint16_t *)(mgr + 0x28u);
    if (arr < 0x400000ULL || arr >= 0x0000800000000000ULL || cnt == 0u || cnt > 128u) return 0u;
    uint32_t lo = 0u, hi = cnt;
    while (lo < hi) {
        uint32_t mid = lo + ((hi - lo) >> 1);
        uint32_t h = *(const volatile uint32_t *)(arr + (uint64_t)mid * 0x10u);
        if (h == app_hash) {
            uint64_t app = *(const volatile uint64_t *)(arr + (uint64_t)mid * 0x10u + 8u);
            if (app < 0x400000ULL || app >= 0x0000800000000000ULL) return 0u;
            uint64_t vtbl = *(const volatile uint64_t *)app;
            if (vtbl < 0x400000ULL || vtbl >= 0x0000800000000000ULL) return 0u;
            uint64_t fn = *(const volatile uint64_t *)(vtbl + 0x38u);
            if (fn < 0x400000ULL || fn >= 0x0000800000000000ULL) return 0u;
            uint64_t ubase = ((fn_uiapp_get_base_t)fn)(app);
            if (ubase < 0x400000ULL || ubase >= 0x0000800000000000ULL) return 0u;
            uint16_t susp = *(const volatile uint16_t *)(ubase + 0x20u);
            uint8_t  st   = *(const volatile uint8_t  *)(ubase + 0x22u);
            return (st == 2u && susp == 0u) ? 1u : 0u;
        }
        if (h < app_hash) lo = mid + 1u;
        else hi = mid;
    }
    return 0u;
}

static void hub_wire_api(g6_hub_state_t *st, uint64_t base) {
    st->api.abi_version       = G6MOD_ABI_VERSION;
    st->api.title_build       = G6MOD_TITLE_BUILD;
    st->api.eboot_base        = base;
    st->api.nat_out           = api_nat_out;
    st->api.nat               = api_nat;
    st->api.nat1              = api_nat1;
    st->api.play_sound_fe     = api_play_sound_fe;
    st->api.create_object_raw = api_create_object_raw;
    st->api.toast_show_bits   = api_toast_show_bits;
    st->api.toast_dismiss     = api_toast_dismiss;
    st->api.is_paused         = api_is_paused;
    st->api.game_frame        = api_game_frame;
    st->api.local_ped         = api_local_ped;
    st->api.is_ped_dead       = api_is_ped_dead;
    st->api.log               = api_log;
    st->api.memcpy_fn         = api_memcpy;
    st->api.memset_fn         = api_memset;
    st->api.memmove_fn        = api_memmove;
}

static void hub_release_slot_ui(g6_hub_state_t *st, uint64_t base, uint32_t i) {
    const g6_slot_t *sl = &st->slots[i];
    uint32_t owner = __atomic_load_n(&st->ui_owner_slot, __ATOMIC_ACQUIRE);
    if (owner == G6_HUB_UI_OWNER_FREE || owner == G6_HUB_UI_OWNER_MGR) return;
    uint32_t lo_tok = (uint32_t)(((base + sl->bss_rva) >> 3) & 0x7FFFFFFFu);
    uint32_t hi_tok = (uint32_t)(((base + sl->bss_rva + sl->bss_size) >> 3) & 0x7FFFFFFFu);
    int in_range = owner <= 0x7FFFFFFFu &&
                   ((owner - lo_tok) & 0x7FFFFFFFu) < ((hi_tok - lo_tok) & 0x7FFFFFFFu);
    int in_raw = (owner - (uint32_t)(base + sl->bss_rva)) < sl->bss_size;
    if (owner == i + 1u || in_range || in_raw) {
        __atomic_compare_exchange_n(&st->ui_owner_slot, &owner, G6_HUB_UI_OWNER_FREE,
                                    0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    }
}

__attribute__((noinline, used))
void g6_hub_script_tick(uint64_t base) {
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC || !st->enabled) return;
    if (st->last_script_pad_f == st->pad_frames) return;
    uint32_t expected_idle = 0u;
    if (!__atomic_compare_exchange_n(&st->in_script_tick, &expected_idle, 1u,
                                     0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        return;

    st->last_script_pad_f = st->pad_frames;
    st->script_frames++;

    if (!st->arena_ready) {
        hub_wire_api(st, base);
        volatile uint8_t *arena = (volatile uint8_t *)(base + G6_PLUGIN_ARENA_RVA);
        uint32_t total = G6_MAX_SLOTS * G6_PLUGIN_SLOT_BSS_SIZE;
        for (uint32_t off = 0u; off < total; off += 0x1000u) {
            arena[off] = 0u;
        }
        settings_init_once(st, base);
        __atomic_store_n(&st->arena_ready, 1u, __ATOMIC_RELEASE);
    }

    g6_settings_ui_t *ui = hub_get_ui(base);

    if (__atomic_exchange_n(&ui->bridge.panic_req, 0u, __ATOMIC_ACQ_REL) != 0u) {
        for (uint32_t i = 0u; i < G6_MAX_SLOTS; ++i) {
            __atomic_store_n(&ui->slot_meta[i].desired_on, 0u, __ATOMIC_SEQ_CST);
            uint32_t exp = G6_SLOT_ACTIVE;
            if (__atomic_compare_exchange_n(&st->slots[i].state, &exp, G6_SLOT_PENDING_DISABLE,
                                            0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) continue;
            exp = G6_SLOT_PENDING_INIT;
            __atomic_compare_exchange_n(&st->slots[i].state, &exp, G6_SLOT_DISABLED,
                                        0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
        }
        for (uint32_t e = 0u; e < G6_MAX_EXT_TOGGLES; ++e) {
            g6_ext_toggle_t *ext = &ui->bridge.ext[e];
            if (__atomic_load_n(&ext->state, __ATOMIC_ACQUIRE) == G6_EXT_ACTIVE &&
                ext->kind == G6_CTRL_BOOL &&
                !(ext->flags & G6_EXT_FLAG_READONLY) &&
                __atomic_load_n(&ext->value, __ATOMIC_ACQUIRE) != 0u) {
                __atomic_store_n(&ext->value, 0u, __ATOMIC_RELEASE);
                __atomic_fetch_add(&ext->change_seq, 1u, __ATOMIC_SEQ_CST);
                __atomic_fetch_add(&ui->bridge.ext_dirty_seq, 1u, __ATOMIC_RELEASE);
            }
        }
        __atomic_store_n(&st->ui_owner_slot, G6_HUB_UI_OWNER_FREE, __ATOMIC_RELEASE);
        api_nat1(HUB_NAT_SET_TIMESCALE, 0x3F800000ULL);
        api_play_sound_fe(HUB_SND_CLOSE, st->str.soundset);
        toast_show_bits(st, st->str.title, st->str.panic_msg, 0x40800000u);
    }

    uint32_t treq = __atomic_load_n(&st->toast_req, __ATOMIC_ACQUIRE);
    if (treq == 1u) {
        uint32_t dur = st->toast_req_dur_bits;
        toast_show_bits(st, st->host_title, st->host_body, dur);
        __atomic_store_n(&st->toast_req, 0u, __ATOMIC_RELEASE);
    } else if (treq == 2u) {
        toast_dismiss_internal(st);
        __atomic_store_n(&st->toast_req, 0u, __ATOMIC_RELEASE);
    } else if (st->toast_auto_ticks > 0u) {
        st->toast_auto_ticks--;
        if (st->toast_auto_ticks == 0u && st->toast_handle != 0u) {
            toast_dismiss_internal(st);
        }
    }

    uint64_t ped = *(const volatile uint64_t *)(base + G6_LOCAL_PED_RVA);
    st->last_local_ped = ped;
    st->game_paused = api_is_paused();

    uint32_t pm = 0u;
    if (hub_is_ui_app_active(base, HUB_UIAPP_SETTINGS_MENU)) pm = 2u;
    else if (hub_is_ui_app_active(base, HUB_UIAPP_PAUSE_MENU)) pm = 1u;
    __atomic_store_n(&st->in_pause_menu, pm, __ATOMIC_RELEASE);

    gta6_frame_t fr;
    fr.local_ped    = ped;
    fr.script_frame = st->script_frames;
    fr.game_frame   = *(const volatile uint32_t *)(base + G6_TIMER_GAME_FRAME_RVA);
    fr.game_time_ms = *(const volatile uint32_t *)(base + G6_TIMER_GAME_MS_RVA);
    fr.paused       = st->game_paused;
    fr.ped_dead     = api_is_ped_dead(ped);
    fr.reserved     = 0u;

    for (uint32_t i = 0u; i < G6_MAX_SLOTS; ++i) {
        g6_slot_t *sl = &st->slots[i];
        g6_slot_meta_t *meta = &ui->slot_meta[i];
        uint32_t s = __atomic_load_n(&sl->state, __ATOMIC_SEQ_CST);

        if (s == G6_SLOT_PENDING_UNLOAD || s == G6_SLOT_PENDING_DISABLE) {
            uint32_t expect = s;
            if (!__atomic_compare_exchange_n(&sl->state, &expect, G6_SLOT_STOPPING,
                                             0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                continue;
            uint32_t was_unload = (s == G6_SLOT_PENDING_UNLOAD) ? 1u : 0u;
            if (__atomic_load_n(&st->pad_inflight, __ATOMIC_SEQ_CST) != 0u) {
                uint32_t ret_s = (was_unload || __atomic_load_n(&meta->retiring, __ATOMIC_SEQ_CST))
                                     ? G6_SLOT_PENDING_UNLOAD : G6_SLOT_PENDING_DISABLE;
                __atomic_store_n(&sl->state, ret_s, __ATOMIC_SEQ_CST);
                continue;
            }
            if (sl->init_rc == 0 && sl->desc && sl->desc->on_unload) {
                sl->desc->on_unload(&st->api, sl->ctx);
            }
            hub_release_slot_ui(st, base, i);
            sl->ctx = NULL;
            sl->init_rc = G6_INIT_NOT_RUN;

            uint32_t next_s;
            if (was_unload || __atomic_load_n(&meta->retiring, __ATOMIC_SEQ_CST) != 0u) {
                next_s = G6_SLOT_UNLOADED;
            } else if (__atomic_load_n(&meta->desired_on, __ATOMIC_SEQ_CST) != 0u) {
                next_s = G6_SLOT_PENDING_INIT;
            } else {
                next_s = G6_SLOT_DISABLED;
            }
            __atomic_store_n(&sl->state, next_s, __ATOMIC_SEQ_CST);
        } else if (s == G6_SLOT_PENDING_INIT) {
            uint32_t expect = G6_SLOT_PENDING_INIT;
            if (!__atomic_compare_exchange_n(&sl->state, &expect, G6_SLOT_INITIALIZING,
                                             0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                continue;
            int rc = 0;
            sl->ctx = NULL;
            sl->ticks_run = 0u;
            if (sl->desc && sl->desc->on_init) {
                rc = sl->desc->on_init(&st->api, &sl->ctx);
            }
            sl->init_rc = rc;

            uint32_t next_s;
            if (__atomic_load_n(&meta->retiring, __ATOMIC_SEQ_CST) != 0u) {
                next_s = G6_SLOT_PENDING_UNLOAD;
            } else if (rc != 0) {
                next_s = G6_SLOT_FAILED;
            } else if (__atomic_load_n(&meta->desired_on, __ATOMIC_SEQ_CST) == 0u) {
                next_s = G6_SLOT_PENDING_DISABLE;
            } else {
                next_s = G6_SLOT_ACTIVE;
            }
            __atomic_store_n(&sl->state, next_s, __ATOMIC_SEQ_CST);
        } else if (s == G6_SLOT_ACTIVE) {
            if (sl->desc && sl->desc->on_tick) {
                sl->desc->on_tick(&st->api, &fr, sl->ctx);
                sl->ticks_run++;
            }
        }
    }

    __atomic_store_n(&st->in_script_tick, 0u, __ATOMIC_RELEASE);
}

__attribute__((noinline, used))
void g6_hub_pad_tick(uint64_t base, uint8_t *pad_data, uint32_t connected) {
    g6_hub_state_t *st = (g6_hub_state_t *)(base + G6_HUB_BSS_RVA);
    LAUNDER(st);
    if (st->magic != G6_HUB_MAGIC) return;

    st->pad_frames++;
    st->pad_connected = connected;
    if (!st->enabled || !__atomic_load_n(&st->arena_ready, __ATOMIC_ACQUIRE)) return;

    uint32_t buttons = connected ? *(const volatile uint32_t *)(pad_data + 0x00u) : 0u;
    uint8_t  l2_val  = connected ? *(const volatile uint8_t  *)(pad_data + 0x08u) : 0u;
    uint8_t  r2_val  = connected ? *(const volatile uint8_t  *)(pad_data + 0x09u) : 0u;
    uint32_t prev    = st->prev_buttons;
    uint32_t pressed = buttons & ~prev;
    st->prev_buttons = buttons;
    st->last_buttons = buttons;

    uint32_t held_mask = buttons | (l2_val ? G6_BTN_L2 : 0u) | (r2_val ? G6_BTN_R2 : 0u);
    st->suppress_latch &= held_mask;
    uint32_t suppress = st->suppress_latch;

    uint32_t panic_combo = G6_BTN_L1 | G6_BTN_TOUCHPAD;
    if (connected && (buttons & panic_combo) == panic_combo) {
        if (st->panic_frames < 120u) st->panic_frames++;
        if (st->panic_frames == 120u && !st->panic_latched) {
            st->panic_latched = 1u;
            g6_settings_ui_t *ui = hub_get_ui(base);
            for (uint32_t i = 0u; i < G6_MAX_SLOTS; ++i) {
                __atomic_store_n(&ui->slot_meta[i].desired_on, 0u, __ATOMIC_SEQ_CST);
                uint32_t exp = G6_SLOT_ACTIVE;
                if (__atomic_compare_exchange_n(&st->slots[i].state, &exp, G6_SLOT_PENDING_DISABLE,
                                                0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) continue;
                exp = G6_SLOT_PENDING_INIT;
                __atomic_compare_exchange_n(&st->slots[i].state, &exp, G6_SLOT_DISABLED,
                                            0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
            }
            __atomic_store_n(&ui->bridge.panic_req, 1u, __ATOMIC_RELEASE);
            suppress |= panic_combo;
            st->suppress_latch |= panic_combo;
        }
    } else {
        st->panic_frames  = 0u;
        st->panic_latched = 0u;
    }

    gta6_pad_t pad;
    pad.buttons       = buttons;
    pad.prev_buttons  = prev;
    pad.pressed       = pressed;
    pad.lx            = connected ? pad_data[0x04u] : 128u;
    pad.ly            = connected ? pad_data[0x05u] : 128u;
    pad.rx            = connected ? pad_data[0x06u] : 128u;
    pad.ry            = connected ? pad_data[0x07u] : 128u;
    pad.l2            = connected ? pad_data[0x08u] : 0u;
    pad.r2            = connected ? pad_data[0x09u] : 0u;
    pad.suppress_mask = 0u;
    pad.connected     = (uint8_t)connected;
    pad.pad           = 0u;
    pad.pad_frame     = st->pad_frames;

    __atomic_fetch_add(&st->pad_inflight, 1u, __ATOMIC_SEQ_CST);
    for (uint32_t i = 0u; i < G6_MAX_SLOTS; ++i) {
        g6_slot_t *sl = &st->slots[i];
        if (__atomic_load_n(&sl->state, __ATOMIC_ACQUIRE) == G6_SLOT_ACTIVE && sl->desc && sl->desc->on_pad) {
            sl->desc->on_pad(&st->api, &pad, sl->ctx);
        }
    }
    __atomic_fetch_sub(&st->pad_inflight, 1u, __ATOMIC_SEQ_CST);

    if (connected) {
        if (pad.suppress_mask != 0u) {
            suppress |= pad.suppress_mask;
            uint32_t trig_active = (l2_val ? G6_BTN_L2 : 0u) | (r2_val ? G6_BTN_R2 : 0u);
            st->suppress_latch |= (pad.suppress_mask & (pressed | trig_active));
        }
        if (suppress != 0u) {
            *(volatile uint32_t *)(pad_data + 0x00u) = buttons & ~suppress;
            if (suppress & G6_BTN_L2) *(volatile uint8_t *)(pad_data + 0x08u) = 0u;
            if (suppress & G6_BTN_R2) *(volatile uint8_t *)(pad_data + 0x09u) = 0u;
        }
    }
}

/* ==================== Fixed-Offset Naked Hook Entry Stubs ==================== */

/* @ 0x000: Pad hook entry (from G6_PAD_HOOK_RVA = 0x08412402) */
__attribute__((section(".text.entry"), naked, used))
void g6_hub_pad_entry(void) {
    __asm__ volatile(
        "pushq %%rax\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rdi\n\t"
        "subq %[cave_rva], %%rdi\n\t"
        "leaq (%%rdi), %%rcx\n\t"
        "addq %[pad0_rva], %%rcx\n\t"
        "cmpq %%rcx, %%rbx\n\t"
        "jne 1f\n\t"
        "xorl %%edx, %%edx\n\t"
        "testl %%eax, %%eax\n\t"
        "jne 2f\n\t"
        "movzbl -0x54(%%rbp), %%edx\n\t"
        "2:\n\t"
        "leaq -0xA0(%%rbp), %%rsi\n\t"
        "movq %%rsp, %%r11\n\t"
        "andq $-16, %%rsp\n\t"
        "subq $16, %%rsp\n\t"
        "movq %%r11, (%%rsp)\n\t"
        "call g6_hub_pad_tick\n\t"
        "movq (%%rsp), %%rsp\n\t"
        "1:\n\t"
        "popq %%rax\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rcx\n\t"
        "addq %[ret_delta], %%rcx\n\t"
        "cmpl $0, 0x5b0(%%rbx)\n\t"
        "jmpq *%%rcx\n\t"
        :
        : [cave_rva]  "i"(G6_HUB_CAVE_RVA),
          [pad0_rva]  "i"(G6_PAD0_RVA),
          [ret_delta] "i"((int64_t)G6_PAD_RET_RVA - (int64_t)G6_HUB_CAVE_RVA)
    );
}

/* @ 0x0C0: Script hook entry (from G6_SCRIPT_HOOK_RVA / G6_SCRIPT_HOOK2_RVA) */
__attribute__((section(".text.script_entry"), naked, used))
void g6_hub_script_entry(void) {
    __asm__ volatile(
        "subq $8, %%rsp\n\t"
        "leaq g6_hub_script_entry(%%rip), %%rax\n\t"
        "addq %[lock_delta], %%rax\n\t"
        "callq *%%rax\n\t"
        "movq %%rax, (%%rsp)\n\t"
        "leaq g6_hub_script_entry(%%rip), %%rdi\n\t"
        "subq %[entry_rva], %%rdi\n\t"
        "call g6_hub_script_tick\n\t"
        "movq (%%rsp), %%rax\n\t"
        "addq $8, %%rsp\n\t"
        "retq\n\t"
        :
        : [entry_rva]  "i"(G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF),
          [lock_delta] "i"((int64_t)G6_MUTEX_LOCK_RVA - (int64_t)(G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF))
    );
}

/* @ 0x100: TextDb::Find prologue detour (from 0x01F6B340: 55 48 89 E5 41 57) */
__attribute__((section(".text.text_find"), naked, used))
void g6_hub_text_find_entry(void) {
    __asm__ volatile(
        "leal %c[neg_base](%%rsi), %%eax\n\t"
        "cmpl %[hash_cnt], %%eax\n\t"
        "jae 1f\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%r8\n\t"
        "addq %[bss_delta], %%r8\n\t"
        "cmpl $0, 0x0C(%%r8)\n\t"
        "je 1f\n\t"
        "addq %[ui_from_bss], %%r8\n\t"
        "cmpl $0, 0x08(%%r8)\n\t"
        "je 1f\n\t"
        "shll $4, %%eax\n\t"
        "addq %[te_off], %%rax\n\t"
        "addq %%r8, %%rax\n\t"
        "cmpq $0, 8(%%rax)\n\t"
        "je 1f\n\t"
        "lock incl 0x1C(%%r8)\n\t"
        "retq\n\t"
        "1:\n\t"
        "pushq %%rbp\n\t"
        "movq %%rsp, %%rbp\n\t"
        "pushq %%r15\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%r8\n\t"
        "addq %[orig_ret_delta], %%r8\n\t"
        "jmpq *%%r8\n\t"
        :
        : [neg_base]       "i"(-(int32_t)G6_TEXT_HASH_BASE),
          [hash_cnt]       "i"(G6_TEXT_HASH_COUNT),
          [bss_delta]      "i"((int64_t)G6_HUB_BSS_RVA - (int64_t)G6_HUB_CAVE_RVA),
          [ui_from_bss]    "i"((int64_t)G6_SETTINGS_UI_RVA - (int64_t)G6_HUB_BSS_RVA),
          [te_off]         "i"((int64_t)__builtin_offsetof(g6_settings_ui_t, text_entries)),
          [orig_ret_delta] "i"((int64_t)G6_TEXT_FIND_RET_RVA - (int64_t)G6_HUB_CAVE_RVA)
    );
}

/* @ 0x180: CSettingsPage::Populate call wrapper (replaces call 0x08C42A40 @ 0x052BF070) */
__attribute__((section(".text.settings_pop"), naked, used))
void g6_hub_settings_pop_entry(void) {
    __asm__ volatile(
        "subq $8, %%rsp\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rax\n\t"
        "addq %[orig_delta], %%rax\n\t"
        "callq *%%rax\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rdi\n\t"
        "subq %[cave_rva], %%rdi\n\t"
        "movq %%r12, %%rsi\n\t"
        "movl %%r15d, %%edx\n\t"
        "call g6_settings_post_enum\n\t"
        "addq $8, %%rsp\n\t"
        "retq\n\t"
        :
        : [orig_delta] "i"((int64_t)G6_SETTINGS_ENUM_ORIG_RVA - (int64_t)G6_HUB_CAVE_RVA),
          [cave_rva]   "i"(G6_HUB_CAVE_RVA)
    );
}

/* @ 0x240: CSettingsMenuApp::OnOpen Audio push wrapper (replaces call 0x021C6600 @ 0x051D2470) */
__attribute__((section(".text.settings_tab"), naked, used))
void g6_hub_settings_tab_entry(void) {
    __asm__ volatile(
        "pushq %%rdi\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rax\n\t"
        "addq %[push_delta], %%rax\n\t"
        "callq *%%rax\n\t"
        "popq %%rsi\n\t"
        "subq $8, %%rsp\n\t"
        "leaq g6_hub_pad_entry(%%rip), %%rdi\n\t"
        "subq %[cave_rva], %%rdi\n\t"
        "call g6_settings_add_mods_tab\n\t"
        "addq $8, %%rsp\n\t"
        "retq\n\t"
        :
        : [push_delta] "i"((int64_t)G6_SETTINGS_TAB_PUSH_RVA - (int64_t)G6_HUB_CAVE_RVA),
          [cave_rva]   "i"(G6_HUB_CAVE_RVA)
    );
}
