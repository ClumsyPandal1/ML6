/* SPDX-License-Identifier: MIT
 * ML6 SDK — Cooperative Script Fibers (ScriptHookV WAIT() / RPH GameFiber parity).
 *
 * Lets .g6mod plugins write clean linear missions, spawn sequences, and multi-stage routines
 * using g6_fiber_wait_ms(fb, ms) instead of hand-written frame-counter state machines.
 *
 * Safety rules:
 *   - Call g6_fiber_tick() ONLY from the script thread (on_tick).
 *   - Never yield while holding a game lock or across a game callback frame.
 *   - Stack lives inside the plugin's own 16 KiB RW BSS (minimum 1024 B, recommend >= 8192 B for RAGE calls).
 *   - On on_unload(), simply stop resuming the fiber (or call g6_fiber_cancel()); zero threads leaked.
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>

#define G6_FIBER_IDLE       0u
#define G6_FIBER_RUNNING    1u
#define G6_FIBER_YIELDED    2u
#define G6_FIBER_DONE       3u

typedef struct g6_fiber_s g6_fiber_t;
typedef void (*g6_fiber_fn_t)(g6_fiber_t *fb, const gta6_api_t *api, void *user);

struct g6_fiber_s {
    uint64_t          caller_rsp;   /* +0x00: saved script-thread RSP while fiber runs */
    uint64_t          fiber_rsp;    /* +0x08: saved fiber RSP while yielded */
    g6_fiber_fn_t     entry;        /* +0x10 */
    void             *user;         /* +0x18 */
    const gta6_api_t *api;          /* +0x20 */
    const gta6_frame_t *frame;      /* +0x28: latest gta6_frame_t on resume */
    uint32_t          state;        /* +0x30: G6_FIBER_* */
    uint32_t          wake_ms;      /* +0x34: fwTimer game_time_ms target (0 = next tick) */
    uint32_t          wait_active;  /* +0x38: 1 if waiting for wake_ms */
    uint32_t          canary;       /* +0x3C: stack-overflow guard */
    uint8_t          *stack_base;   /* +0x40 */
    uint32_t          stack_size;   /* +0x48 */
    uint32_t          reserved;     /* +0x4C */
};

/* Low-level SysV x86-64 callee-saved context switch (rbx, rbp, r12..r15, rsp).
 * Marked naked so no compiler/opt level can inject a frame prologue/epilogue. */
static __attribute__((naked, noinline, unused)) void g6_fiber_swap(
    uint64_t *from_rsp __attribute__((unused)),
    uint64_t *to_rsp __attribute__((unused))) {
    __asm__ volatile(
        "pushq %%rbx\n\t"
        "pushq %%rbp\n\t"
        "pushq %%r12\n\t"
        "pushq %%r13\n\t"
        "pushq %%r14\n\t"
        "pushq %%r15\n\t"
        "movq %%rsp, (%%rdi)\n\t"
        "movq (%%rsi), %%rsp\n\t"
        "popq %%r15\n\t"
        "popq %%r14\n\t"
        "popq %%r13\n\t"
        "popq %%r12\n\t"
        "popq %%rbp\n\t"
        "popq %%rbx\n\t"
        "retq\n\t"
        ::: "memory"
    );
}

static __attribute__((noinline, unused)) void g6_fiber_trampoline_c(g6_fiber_t *fb) {
    if (fb->entry) {
        fb->entry(fb, fb->api, fb->user);
    }
    fb->state = G6_FIBER_DONE;
    g6_fiber_swap(&fb->fiber_rsp, &fb->caller_rsp);
}

/* Naked landing pad: entered with RSP % 16 == 0 (after g6_fiber_swap retq pops boot_stub),
 * so callq *%r13 enters g6_fiber_trampoline_c with SysV ABI RSP % 16 == 8.
 * r12 = fb, r13 = &g6_fiber_trampoline_c (C11 & C++17 symbol-mangling safe). */
static __attribute__((naked, noinline, unused)) void g6_fiber_boot_stub(void) {
    __asm__ volatile(
        "movq %%r12, %%rdi\n\t"
        "callq *%%r13\n\t"
        "ud2\n\t"
        ::: "memory"
    );
}

/* Initialize a fiber over caller-owned RW stack storage (recommend >= 8192 B for RAGE calls). */
static inline int g6_fiber_start(g6_fiber_t *fb, uint8_t *stack_mem, uint32_t stack_bytes,
                                 g6_fiber_fn_t fn, void *user) {
    if (!fb || !stack_mem || stack_bytes < 1024u || !fn) return -1;
    uintptr_t top = ((uintptr_t)(stack_mem + stack_bytes)) & ~(uintptr_t)0xFu;
    uint64_t *sp = (uint64_t *)top;
    /* retq in g6_fiber_swap pops boot_stub leaving RSP == top (16-byte aligned before callq) */
    sp -= 1; *sp = (uint64_t)(uintptr_t)&g6_fiber_boot_stub;    /* top - 8: ret target */
    sp -= 1; *sp = 0ULL;                                        /* rbx */
    sp -= 1; *sp = 0ULL;                                        /* rbp */
    sp -= 1; *sp = (uint64_t)(uintptr_t)fb;                     /* r12 = fb */
    sp -= 1; *sp = (uint64_t)(uintptr_t)&g6_fiber_trampoline_c; /* r13 = C trampoline */
    sp -= 1; *sp = 0ULL;                                        /* r14 */
    sp -= 1; *sp = 0ULL;                                        /* r15 */

    fb->caller_rsp  = 0ULL;
    fb->fiber_rsp   = (uint64_t)(uintptr_t)sp;
    fb->entry       = fn;
    fb->user        = user;
    fb->api         = (const gta6_api_t *)0;
    fb->frame       = (const gta6_frame_t *)0;
    fb->state       = G6_FIBER_YIELDED;
    fb->wake_ms     = 0u;
    fb->wait_active = 0u;
    fb->canary      = 0x47364642u; /* "G6FB" */
    fb->stack_base  = stack_mem;
    fb->stack_size  = stack_bytes;
    uint32_t c_val = 0x47364642u;
    __builtin_memcpy(stack_mem, &c_val, sizeof(c_val));
    return 0;
}

static inline void g6_fiber_cancel(g6_fiber_t *fb) {
    /* Guard against cancelling from inside the currently executing fiber (would skip context switch). */
    if (!fb || fb->state == G6_FIBER_RUNNING) return;
    fb->state = G6_FIBER_IDLE;
    fb->wait_active = 0u;
}

static inline int g6_fiber_is_active(const g6_fiber_t *fb) {
    return (fb && (fb->state == G6_FIBER_YIELDED || fb->state == G6_FIBER_RUNNING)) ? 1 : 0;
}

/* Yield control back to GTA VI's script thread for `ms` game-time milliseconds (0 = next tick).
 * Call ONLY from inside a running fiber! */
static inline void g6_fiber_wait_ms(g6_fiber_t *fb, uint32_t ms) {
    if (!fb || fb->state != G6_FIBER_RUNNING) return;
    if (ms > 0u && fb->frame) {
        fb->wake_ms = fb->frame->game_time_ms + ms;
        fb->wait_active = 1u;
    } else {
        fb->wait_active = 0u;
    }
    fb->state = G6_FIBER_YIELDED;
    g6_fiber_swap(&fb->fiber_rsp, &fb->caller_rsp);
}

/* Step a cooperative fiber once per on_tick(). Returns 1 if active/yielded, 0 if idle/done. */
static inline int g6_fiber_tick(g6_fiber_t *fb, const gta6_api_t *api, const gta6_frame_t *fr) {
    if (!fb || fb->state != G6_FIBER_YIELDED) return 0;
    if (fb->stack_base) {
        uint32_t c_cur = 0u;
        __builtin_memcpy(&c_cur, fb->stack_base, sizeof(c_cur));
        if (c_cur != 0x47364642u) {
            fb->state = G6_FIBER_DONE; /* stack overflow canary tripped */
            return 0;
        }
    }
    if (fb->wait_active && fr) {
        if ((int32_t)(fr->game_time_ms - fb->wake_ms) < 0) return 1;
        fb->wait_active = 0u;
    }
    fb->api   = api;
    fb->frame = fr;
    fb->state = G6_FIBER_RUNNING;
    g6_fiber_swap(&fb->caller_rsp, &fb->fiber_rsp);
    return (fb->state == G6_FIBER_YIELDED) ? 1 : 0;
}
