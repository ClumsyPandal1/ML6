/* SPDX-License-Identifier: MIT
 * vice_script_vm.g6mod — No-Compiler Drop-In `.g6s` Register Script VM (G6SC v1).
 *
 * Drop plain-text `.g6s` scripts into `/data/gta6_mods/scripts/` (or USB `gta6_mods/scripts/`,
 * or push live via `python3 tools/gta6_push.py <PS5_IP> script my_script.g6s`) — NO C compiler
 * required on PS5! The loader compiles `.g6s` text into verified G6SC v1 bytecode and delivers
 * it into this plugin's RW mailbox.
 *
 * Safety:
 *   - Full CRC32 + bytecode bounds/jump/string verification before commit.
 *   - 256 instructions/tick cap per script; zero arbitrary RVA execution.
 *   - All WAIT_MS / WAIT_MOVE timers live in per-script context structs on GTA VI's real stack.
 *   - Preserves loaded scripts across Settings OFF/ON toggles (never wipes mailbox in on_init).
 */
#include <gta6/sdk.h>
#include <gta6/script_vm.h>

typedef struct {
    volatile uint32_t valid;
    uint32_t running;
    uint32_t pc;
    uint32_t wake_ms;
    uint32_t wait_mode;    /* 0=none, 1=time, 2=move_dist */
    float    move_dist;
    uint32_t move_deadline;
    float    anchor_x, anchor_y, anchor_z;
    uint32_t regs[G6S_NUM_REGS];
    volatile uint32_t req_start;
    char     name[32];
    g6s_prog_hdr_t hdr;
    uint32_t code[G6S_MAX_INSNS];
    uint8_t  strtab[G6S_MAX_STRTAB];
} vm_slot_t;

/* Compile-time magic so loader can locate mailbox immediately without waiting for on_init */
static g6s_mailbox_t g_mbox = {
    .magic = { G6S_MBOX_MAGIC0, G6S_MBOX_MAGIC1, G6S_MBOX_MAGIC2, G6S_MBOX_MAGIC3 }
};

static vm_slot_t     g_slots[G6S_MAX_SCRIPTS];
static char          g_hud_text[64];
static uint32_t      g_hud_ticks;
static g6_draw_guard_t g_draw_guard;

static inline const char *vm_str(const vm_slot_t *s, uint8_t off4) {
    uint32_t off = (uint32_t)off4 << 2;
    if (off >= s->hdr.str_bytes) return "";
    return (const char *)(s->strtab + off);
}

static inline int vm_pc_in_bitmap(const uint64_t *bm, uint32_t pc) {
    return (pc < G6S_MAX_INSNS) && (((bm[pc >> 6] >> (pc & 63u)) & 1ULL) != 0ULL);
}

static uint32_t vm_verify_program(const gta6_api_t *api, const uint8_t *buf, uint32_t total_len) {
    if (total_len < sizeof(g6s_prog_hdr_t) || total_len > G6S_MAX_PROG_BYTES) return 1u;
    g6s_prog_hdr_t hdr;
    api->memcpy_fn(&hdr, buf, sizeof(hdr));
    const g6s_prog_hdr_t *h = &hdr;
    if (h->magic != G6S_PROG_MAGIC || h->version != G6S_PROG_VERSION) return 2u;
    if (h->code_words == 0u || h->code_words > G6S_MAX_INSNS || h->str_bytes > G6S_MAX_STRTAB) return 3u;
    uint32_t pay = h->code_words * 4u + h->str_bytes;
    if (sizeof(g6s_prog_hdr_t) + pay != total_len) return 4u;
    if (g6s_fnv1a(buf + sizeof(g6s_prog_hdr_t), pay) != h->crc32) return 5u;
    if (h->entry_pc >= h->code_words) return 6u;

    uint32_t code[G6S_MAX_INSNS];
    api->memcpy_fn(code, buf + sizeof(g6s_prog_hdr_t), h->code_words * 4u);
    const uint8_t *strs = buf + sizeof(g6s_prog_hdr_t) + h->code_words * 4u;
    if (h->str_bytes > 0u && strs[h->str_bytes - 1u] != 0u) return 7u;

    /* Pass 1: validate every instruction linearly and record legal instruction-boundary PCs */
    uint64_t valid_pc[(G6S_MAX_INSNS + 63u) / 64u];
    for (uint32_t i = 0u; i < (uint32_t)(sizeof(valid_pc) / sizeof(valid_pc[0])); ++i) valid_pc[i] = 0ULL;

    for (uint32_t pc = 0u; pc < h->code_words; ) {
        valid_pc[pc >> 6] |= (1ULL << (pc & 63u));
        uint32_t w = code[pc++];
        uint8_t op = G6S_OP(w), a = G6S_A(w), b = G6S_B(w), c = G6S_C(w);
        switch (op) {
            case G6S_OP_END: case G6S_OP_NOP: case G6S_OP_YIELD:
            case G6S_OP_WP_CLEAR: case G6S_OP_VEH_FIX: case G6S_OP_MARK_POS:
            case G6S_OP_SET_CLOCK: case G6S_OP_SET_HEALTH: case G6S_OP_WP_OFFSET:
            case G6S_OP_VEH_SPEED: case G6S_OP_RUMBLE: case G6S_OP_WAIT_MOVE:
                break;
            case G6S_OP_LDI:
                if (a >= G6S_NUM_REGS || pc >= h->code_words) return 10u;
                pc++;
                break;
            case G6S_OP_MOV:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS) return 11u;
                break;
            case G6S_OP_ADD: case G6S_OP_SUB: case G6S_OP_MUL:
            case G6S_OP_DIV: case G6S_OP_CMPLT: case G6S_OP_CMPEQ:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) return 12u;
                break;
            case G6S_OP_JMP:
                if (pc >= h->code_words || code[pc] >= h->code_words) return 13u;
                pc++;
                break;
            case G6S_OP_JZ: case G6S_OP_JNZ:
                if (a >= G6S_NUM_REGS || pc >= h->code_words || code[pc] >= h->code_words) return 14u;
                pc++;
                break;
            case G6S_OP_WAIT_MS:
                if (a == 0xFFu) { if (pc >= h->code_words) return 15u; pc++; }
                else if (a >= G6S_NUM_REGS) return 15u;
                break;
            case G6S_OP_SOUND: case G6S_OP_SET_WEATHER: case G6S_OP_SET_TSCALE:
                if (pc >= h->code_words) return 16u;
                pc++;
                break;
            case G6S_OP_SPAWN_VEH:
                if (pc + 1u >= h->code_words) return 17u;
                pc += 2u;
                break;
            case G6S_OP_TOAST:
                if (((uint32_t)a << 2) >= h->str_bytes || ((uint32_t)b << 2) >= h->str_bytes) return 18u;
                break;
            case G6S_OP_HUD_BANNER: case G6S_OP_LOG:
                if (((uint32_t)a << 2) >= h->str_bytes) return 19u;
                break;
            case G6S_OP_SET_WANTED:
                if (b != 0u && a >= G6S_NUM_REGS) return 20u;
                break;
            case G6S_OP_GET_WANTED:
                if (a >= G6S_NUM_REGS) return 21u;
                break;
            default:
                return 22u; /* unknown opcode rejected */
        }
    }

    /* Pass 2: verify entry_pc and all branch targets land on real instruction boundaries (no mid-immediate jump!) */
    if (!vm_pc_in_bitmap(valid_pc, h->entry_pc)) return 23u;
    for (uint32_t pc = 0u; pc < h->code_words; ) {
        uint32_t w = code[pc++];
        uint8_t op = G6S_OP(w), a = G6S_A(w);
        if (op == G6S_OP_JMP || op == G6S_OP_JZ || op == G6S_OP_JNZ) {
            if (!vm_pc_in_bitmap(valid_pc, code[pc])) return 24u;
            pc++;
        } else if (op == G6S_OP_LDI || op == G6S_OP_SOUND || op == G6S_OP_SET_WEATHER || op == G6S_OP_SET_TSCALE) {
            pc++;
        } else if (op == G6S_OP_WAIT_MS && a == 0xFFu) {
            pc++;
        } else if (op == G6S_OP_SPAWN_VEH) {
            pc += 2u;
        }
    }
    return 0u;
}

static void vm_start_slot(vm_slot_t *s) {
    if (!__atomic_load_n(&s->valid, __ATOMIC_ACQUIRE)) return;
    s->running   = 1u;
    s->pc        = s->hdr.entry_pc;
    s->wait_mode = 0u;
    for (uint32_t i = 0u; i < G6S_NUM_REGS; ++i) s->regs[i] = 0u;
}

static void vm_process_mailbox(const gta6_api_t *api) {
    uint32_t seq = __atomic_load_n(&g_mbox.seq, __ATOMIC_ACQUIRE);
    if (seq == g_mbox.ack_seq) return;

    uint32_t slot = g_mbox.target_slot;
    uint32_t cmd  = g_mbox.cmd;
    uint32_t rc   = 0u;

    if (slot >= G6S_MAX_SCRIPTS) {
        rc = 99u;
    } else if (cmd == 1u /* LOAD_SLOT */) {
        uint32_t st_bytes = g_mbox.staging_bytes;
        rc = vm_verify_program(api, g_mbox.staging, st_bytes);
        if (rc == 0u) {
            vm_slot_t *s = &g_slots[slot];
            /* Unpublish slot BEFORE clearing so vm_pad() on pad thread never sees torn hotkey fields */
            __atomic_store_n(&s->valid, 0u, __ATOMIC_RELEASE);
            api->memset_fn(s, 0, sizeof(*s));
            g6s_prog_hdr_t h_copy;
            api->memcpy_fn(&h_copy, g_mbox.staging, sizeof(h_copy));
            s->hdr = h_copy;
            api->memcpy_fn(s->code, g_mbox.staging + sizeof(g6s_prog_hdr_t), h_copy.code_words * 4u);
            if (h_copy.str_bytes > 0u) {
                api->memcpy_fn(s->strtab, g_mbox.staging + sizeof(g6s_prog_hdr_t) + h_copy.code_words * 4u, h_copy.str_bytes);
            }
            api->memcpy_fn(s->name, g_mbox.staging_name, sizeof(s->name));
            s->name[sizeof(s->name) - 1u] = '\0';
            __atomic_store_n(&s->valid, 1u, __ATOMIC_RELEASE);
            if (h_copy.flags & G6S_FLAG_AUTOSTART) vm_start_slot(s);
            api->log("[script_vm] loaded script slot");
        }
    } else if (cmd == 2u /* CLEAR_SLOT */) {
        __atomic_store_n(&g_slots[slot].valid, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&g_slots[slot].req_start, 0u, __ATOMIC_RELEASE);
        g_slots[slot].running = 0u;
    } else if (cmd == 3u /* RUN_SLOT */) {
        if (__atomic_load_n(&g_slots[slot].valid, __ATOMIC_ACQUIRE)) vm_start_slot(&g_slots[slot]);
        else rc = 98u;
    } else {
        rc = 97u;
    }

    uint32_t lmask = 0u, rmask = 0u;
    for (uint32_t i = 0u; i < G6S_MAX_SCRIPTS; ++i) {
        if (__atomic_load_n(&g_slots[i].valid, __ATOMIC_RELAXED)) lmask |= (1u << i);
        if (g_slots[i].running) rmask |= (1u << i);
    }
    g_mbox.loaded_mask  = lmask;
    g_mbox.running_mask = rmask;
    g_mbox.last_status  = rc;
    __atomic_store_n(&g_mbox.ack_seq, seq, __ATOMIC_RELEASE);
}

static void vm_step_slot(vm_slot_t *s, const gta6_api_t *api, const gta6_frame_t *fr) {
    if (!s->valid || !s->running) return;

    if (s->wait_mode == 1u) {
        if ((int32_t)(fr->game_time_ms - s->wake_ms) < 0) return;
        s->wait_mode = 0u;
    } else if (s->wait_mode == 2u) {
        gta6_handle_t me = g6_player_ped_id(api);
        if (me.lo != 0ULL) {
            g6_vec4_t p = g6_get_entity_coords(api, me, 1);
            float dx = p.x - s->anchor_x;
            float dy = p.y - s->anchor_y;
            if (dx * dx + dy * dy >= s->move_dist * s->move_dist) {
                s->wait_mode = 0u;
            } else if ((int32_t)(fr->game_time_ms - s->move_deadline) >= 0) {
                s->wait_mode = 0u;
            } else {
                return;
            }
        } else {
            return;
        }
    }

    for (uint32_t step = 0u; step < G6S_MAX_STEPS_PER_TICK && s->running; ++step) {
        if (s->pc >= s->hdr.code_words) { s->running = 0u; break; }
        uint32_t w = s->code[s->pc++];
        uint8_t op = G6S_OP(w), a = G6S_A(w), b = G6S_B(w), c = G6S_C(w);

        switch (op) {
            case G6S_OP_END:
                if (s->hdr.flags & G6S_FLAG_LOOP) {
                    s->pc = s->hdr.entry_pc;
                    return; /* yield one tick before next loop iteration */
                }
                s->running = 0u;
                return;
            case G6S_OP_NOP: break;
            case G6S_OP_YIELD: return;
            case G6S_OP_LDI:
                if (a >= G6S_NUM_REGS || s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                s->regs[a] = s->code[s->pc++];
                break;
            case G6S_OP_MOV:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = s->regs[b];
                break;
            case G6S_OP_ADD:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = s->regs[b] + s->regs[c];
                break;
            case G6S_OP_SUB:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = s->regs[b] - s->regs[c];
                break;
            case G6S_OP_MUL:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = s->regs[b] * s->regs[c];
                break;
            case G6S_OP_DIV: {
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                int32_t num = (int32_t)s->regs[b];
                int32_t d   = (int32_t)s->regs[c];
                if (d == 0 || (num == (-2147483647 - 1) && d == -1)) s->regs[a] = 0u;
                else s->regs[a] = (uint32_t)(num / d);
                break;
            }
            case G6S_OP_CMPLT:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = ((int32_t)s->regs[b] < (int32_t)s->regs[c]) ? 1u : 0u;
                break;
            case G6S_OP_CMPEQ:
                if (a >= G6S_NUM_REGS || b >= G6S_NUM_REGS || c >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = (s->regs[b] == s->regs[c]) ? 1u : 0u;
                break;
            case G6S_OP_JMP:
                if (s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                s->pc = s->code[s->pc];
                break;
            case G6S_OP_JZ: {
                if (a >= G6S_NUM_REGS || s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                uint32_t tgt = s->code[s->pc++];
                if (s->regs[a] == 0u) s->pc = tgt;
                break;
            }
            case G6S_OP_JNZ: {
                if (a >= G6S_NUM_REGS || s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                uint32_t tgt = s->code[s->pc++];
                if (s->regs[a] != 0u) s->pc = tgt;
                break;
            }
            case G6S_OP_WAIT_MS: {
                uint32_t ms = 0u;
                if (a == 0xFFu) {
                    if (s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                    ms = s->code[s->pc++];
                } else {
                    if (a >= G6S_NUM_REGS) { s->running = 0u; return; }
                    ms = s->regs[a];
                }
                if (ms > 600000u) ms = 600000u;
                s->wake_ms   = fr->game_time_ms + ms;
                s->wait_mode = 1u;
                return;
            }
            case G6S_OP_TOAST:
                gta6_toast_show(api, vm_str(s, a), vm_str(s, b), (float)c * 0.1f);
                step += 64u;
                break;
            case G6S_OP_SOUND: {
                if (s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                uint32_t sh = s->code[s->pc++];
                api->play_sound_fe(sh, "FRONTEND_MENU_SOUNDS");
                step += 32u;
                break;
            }
            case G6S_OP_RUMBLE:
                g6_set_pad_shake(api, (int32_t)a * 10, (int32_t)b);
                break;
            case G6S_OP_HUD_BANNER: {
                const char *src = vm_str(s, a);
                uint32_t i = 0u;
                while (src[i] && i + 1u < sizeof(g_hud_text)) { g_hud_text[i] = src[i]; i++; }
                g_hud_text[i] = '\0';
                g_hud_ticks = (uint32_t)b * 5u;
                break;
            }
            case G6S_OP_LOG:
                api->log(vm_str(s, a));
                break;
            case G6S_OP_SET_WANTED: {
                if (b != 0u && a >= G6S_NUM_REGS) { s->running = 0u; return; }
                int32_t lv = (b == 0u) ? (int32_t)a : (int32_t)s->regs[a];
                if (lv < 0) lv = 0;
                if (lv > 6) lv = 6;
                g6_set_wanted_level(api, lv);
                break;
            }
            case G6S_OP_GET_WANTED:
                if (a >= G6S_NUM_REGS) { s->running = 0u; return; }
                s->regs[a] = (uint32_t)g6_get_wanted_level(api);
                break;
            case G6S_OP_SET_WEATHER: {
                if (s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                uint32_t wh = s->code[s->pc++];
                g6_set_weather_type(api, wh, 0, 0.0f);
                step += 64u;
                break;
            }
            case G6S_OP_SET_CLOCK: {
                int32_t hr = (int32_t)(a % 24u);
                int32_t mn = (int32_t)(b % 60u);
                int32_t sc = (int32_t)(c % 60u);
                g6_set_clock_time(api, hr, mn, sc);
                break;
            }
            case G6S_OP_SET_TSCALE: {
                if (s->pc >= s->hdr.code_words) { s->running = 0u; return; }
                uint32_t u = s->code[s->pc++];
                float f = 1.0f;
                __builtin_memcpy(&f, &u, sizeof(f));
                if (f >= 0.1f && f <= 2.5f) g6_set_time_scale(api, f);
                break;
            }
            case G6S_OP_SET_HEALTH: {
                gta6_handle_t me = g6_player_ped_id(api);
                int32_t hp = (int32_t)a | ((int32_t)b << 8);
                if (hp < 1) hp = 1;
                if (hp > 500) hp = 500;
                if (me.lo != 0ULL) g6_set_entity_health(api, me, hp);
                break;
            }
            case G6S_OP_WP_OFFSET: {
                gta6_handle_t me = g6_player_ped_id(api);
                if (me.lo != 0ULL) {
                    g6_vec4_t p = g6_get_entity_coords(api, me, 1);
                    g6_set_new_waypoint(api, p.x + (float)(int8_t)a * 4.0f, p.y + (float)(int8_t)b * 4.0f, p.z);
                }
                break;
            }
            case G6S_OP_WP_CLEAR:
                g6_clear_waypoint(api);
                break;
            case G6S_OP_VEH_FIX: {
                gta6_handle_t me = g6_player_ped_id(api);
                if (me.lo != 0ULL) {
                    gta6_handle_t vh = g6_get_vehicle_ped_is_in(api, me, 0);
                    if (vh.lo != 0ULL) g6_fix_vehicle_deformation(api, vh);
                }
                break;
            }
            case G6S_OP_VEH_SPEED: {
                gta6_handle_t me = g6_player_ped_id(api);
                if (me.lo != 0ULL) {
                    gta6_handle_t vh = g6_get_vehicle_ped_is_in(api, me, 0);
                    if (vh.lo != 0ULL) g6_set_vehicle_forward_speed(api, vh, (float)a);
                }
                break;
            }
            case G6S_OP_SPAWN_VEH: {
                if (s->pc + 1u >= s->hdr.code_words) { s->running = 0u; return; }
                uint64_t lo = s->code[s->pc++];
                uint64_t hi = s->code[s->pc++];
                uint64_t vh = lo | (hi << 32);
                gta6_handle_t me = g6_player_ped_id(api);
                if (me.lo != 0ULL && vh != 0ULL) {
                    g6_vec4_t p = g6_get_entity_coords(api, me, 1);
                    float hdg = g6_get_entity_heading(api, me);
                    g6_create_vehicle(api, vh, p.x - g6_sinf(hdg) * 5.0f, p.y + g6_cosf(hdg) * 5.0f, p.z + 0.5f, hdg);
                }
                step += 64u;
                break;
            }
            case G6S_OP_MARK_POS: {
                gta6_handle_t me = g6_player_ped_id(api);
                if (me.lo != 0ULL) {
                    g6_vec4_t p = g6_get_entity_coords(api, me, 1);
                    s->anchor_x = p.x; s->anchor_y = p.y; s->anchor_z = p.z;
                }
                break;
            }
            case G6S_OP_WAIT_MOVE:
                s->move_dist     = (float)a;
                s->move_deadline = fr->game_time_ms + (uint32_t)b * 1000u;
                s->wait_mode     = 2u;
                return;
            default:
                s->running = 0u;
                return;
        }
    }
}

static int vm_init(const gta6_api_t *api, void **ctx) {
    /* CRITICAL: NEVER wipe g_mbox or g_slots here so Settings OFF->ON preserves loaded scripts! */
    *ctx = &g_mbox;
    g_hud_ticks = 0u;
    api->log("[script_vm] v1.1.0 ready (drop .g6s scripts in /data/gta6_mods/scripts/)");
    return 0;
}

static void vm_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)ctx;
    if (!pad->connected || api->is_paused()) return;
    for (uint32_t i = 0u; i < G6S_MAX_SCRIPTS; ++i) {
        if (!__atomic_load_n(&g_slots[i].valid, __ATOMIC_ACQUIRE)) continue;
        uint32_t p = g_slots[i].hdr.hotkey_press;
        if (p == 0u) continue;
        uint32_t h = g_slots[i].hdr.hotkey_hold;
        if ((h == 0u || (pad->buttons & h) == h) && (pad->pressed & p)) {
            __atomic_store_n(&g_slots[i].req_start, 1u, __ATOMIC_RELEASE);
            pad->suppress_mask |= p;
        }
    }
}

static void vm_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    (void)ctx;
    vm_process_mailbox(api);
    if (fr->paused || !fr->local_ped || fr->ped_dead) return;

    uint32_t rmask = 0u;
    for (uint32_t i = 0u; i < G6S_MAX_SCRIPTS; ++i) {
        if (__atomic_exchange_n(&g_slots[i].req_start, 0u, __ATOMIC_ACQ_REL)) {
            vm_start_slot(&g_slots[i]);
        }
        vm_step_slot(&g_slots[i], api, fr);
        if (g_slots[i].running) rmask |= (1u << i);
    }
    g_mbox.running_mask = rmask;

    if (g_hud_ticks > 0u) {
        g_hud_ticks--;
        if (g6_draw_guard_begin(api, &g_draw_guard, fr->game_frame)) {
            char clip[29];
            uint32_t n = 0u;
            while (g_hud_text[n] != '\0' && n < 28u) { clip[n] = g_hud_text[n]; n++; }
            clip[n] = '\0';
            int a = (g_hud_ticks < 15u) ? (int)((g_hud_ticks * 205u) / 15u) : 205;
            g6_draw_banner_micro_ex(api, clip, 0.5f, 0.960f, 0.0135f, 242, 242, 238, a, (a * 56) / 205);
        }
    }
}

static void vm_unload(const gta6_api_t *api, void *ctx) {
    (void)api; (void)ctx;
    /* Pause running scripts cleanly; keep compiled programs resident in case re-enabled */
    for (uint32_t i = 0u; i < G6S_MAX_SCRIPTS; ++i) {
        g_slots[i].running = 0u;
        __atomic_store_n(&g_slots[i].req_start, 0u, __ATOMIC_RELEASE);
    }
    g_mbox.running_mask = 0u;
    g_hud_ticks = 0u;
}

G6MOD_DEFINE(
    .name        = "Vice Script VM",
    .version     = "1.1.0",
    .author      = "ClumsyPandali",
    .description = "Runs no-compiler plain-text .g6s scripts dropped in /data/gta6_mods/scripts/ or pushed over LAN.",
    .on_init     = vm_init,
    .on_pad      = vm_pad,
    .on_tick     = vm_tick,
    .on_unload   = vm_unload,
);
