/* SPDX-License-Identifier: MIT
 * Made by ClumsyPandali.
 * ML6 Core — Drop-In & LAN Hot-Reload Multi-Mod Plugin + .g6patch Loader for GTA VI PS5
 * (PPSA38500 v01.002.001, 100% ptrace-free DMAP, split-section XOM ELF64 relocator, Hub v7
 * dedicated MODS tab, Native Settings UI & Shared Settings Bridge G6SB v2).
 *
 * NOTE: Compiled PS5 loader binaries link with GPL-3.0-only ptwalk.c and ps5-payload-dev/sdk
 * (see LICENSE and LICENSE-GPL3). This source file itself is MIT-licensed.
 *
 * Build targets:
 *   gta6_modloader.elf (ML6.elf) — One-shot drop-in loader (/data/ML6, /mnt/usb0..1/ML6 & gta6_mods)
 *   gta6_modloader_daemon.elf    — Drop-in loader + persistent TCP:9096 LAN server & live .g6patch/config service (-DG6_DAEMON_MODE)
 */
#include <arpa/inet.h>
#include <dirent.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include <gta6/plugin.h>
#include <gta6/memory_map.h>
#include <gta6/settings_bridge.h>
#include <gta6/mesh_swap.h>
#include <gta6/ptwalk.h>
#include "g6_hub_shared.h"
#include "g6_hub_rt_blob.h"
#include "g6_patch.h"
#include "g6_script.h"

int sceKernelGetAppInfo(pid_t pid, void *info);

#ifndef R_X86_64_PC64
#define R_X86_64_PC64           24
#endif
#ifndef R_X86_64_GOTPCRELX
#define R_X86_64_GOTPCRELX      41
#endif
#ifndef R_X86_64_REX_GOTPCRELX
#define R_X86_64_REX_GOTPCRELX  42
#endif

#define G6_DAEMON_PORT  9096
#define G6_BUILD_STR    "PPSA38500_01002001"
#define G6_PEER_FILE    "/data/gta6_mods/daemon_peers.txt"
#define G6_CONFIG_FILE  "/data/gta6_mods/config.ini"
#define G6_CONFIG_TMP   "/data/gta6_mods/config.ini.tmp"

/* Verified original context & hook bytes (PPSA38500 v01.002.001) */
static const uint8_t ORIG_PAD_CTX_BEFORE[5]   = { 0xE8, 0x8E, 0x4F, 0xB5, 0x00 };
static const uint8_t ORIG_PAD_HOOK[7]         = { 0x83, 0xBB, 0xB0, 0x05, 0x00, 0x00, 0x00 };
static const uint8_t ORIG_SCR_CTX_BEFORE[5]   = { 0x3D, 0x75, 0xAC, 0xA3, 0x07 };
static const uint8_t ORIG_SCR_HOOK[5]         = { 0xE8, 0xB0, 0x4D, 0x38, 0xF9 };
static const uint8_t ORIG_SCR2_CTX_BEFORE[5]  = { 0x3D, 0x15, 0xAD, 0xA3, 0x07 };
static const uint8_t ORIG_SCR2_HOOK[5]        = { 0xE8, 0x50, 0x4E, 0x38, 0xF9 };
static const uint8_t ORIG_TXT_CTX_BEFORE[4]   = { 0xCC, 0xCC, 0xCC, 0xCC };
static const uint8_t ORIG_TXT_HOOK[8]         = { 0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56 };
static const uint8_t ORIG_POP_CTX_BEFORE[5]   = { 0x10, 0x48, 0x89, 0x4E, 0x18 };
static const uint8_t ORIG_POP_HOOK[5]         = { 0xE8, 0xCB, 0x39, 0x98, 0x03 };
static const uint8_t ORIG_TAB_CTX_BEFORE[5]   = { 0x0F, 0x94, 0x44, 0x24, 0x38 };
static const uint8_t ORIG_TAB_HOOK[5]         = { 0xE8, 0x8B, 0x41, 0xFF, 0xFC };

/* Verified original 16-byte signature at G6_HUB_CAVE_RVA (0x04790000 inside CAVE_A01) */
static const uint8_t ORIG_HUB_CAVE_SIG[16] = {
    0x4c, 0x8d, 0x15, 0xc1, 0xf4, 0x62, 0x06, 0x4c,
    0x89, 0x0d, 0xca, 0xf4, 0x62, 0x06, 0x4c, 0x89
};

/* 16 Machine-Verified Boot-Faulted DMAP Executable Plugin Caves (184,304 B = 180 KiB total) */
static const g6_slot_mem_t G6_SLOT_MEM[G6_MAX_SLOTS] = {
    { 0x04794000u, 16384u, G6_PLUGIN_ARENA_RVA +  0u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x04834600u, 24928u, G6_PLUGIN_ARENA_RVA +  1u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x04df43d0u, 18784u, G6_PLUGIN_ARENA_RVA +  2u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x08893330u, 13904u, G6_PLUGIN_ARENA_RVA +  3u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x045cff80u, 11856u, G6_PLUGIN_ARENA_RVA +  4u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x052a6440u, 11600u, G6_PLUGIN_ARENA_RVA +  5u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x0673a970u, 10048u, G6_PLUGIN_ARENA_RVA +  6u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x07c5e2b0u,  9424u, G6_PLUGIN_ARENA_RVA +  7u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x0585f360u,  8240u, G6_PLUGIN_ARENA_RVA +  8u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x04e27e60u,  5856u, G6_PLUGIN_ARENA_RVA +  9u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x065f7f40u,  5456u, G6_PLUGIN_ARENA_RVA + 10u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x07a77860u, 16256u, G6_PLUGIN_ARENA_RVA + 11u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x07b86240u, 12784u, G6_PLUGIN_ARENA_RVA + 12u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x04601ed0u,  7664u, G6_PLUGIN_ARENA_RVA + 13u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x089ac6c0u,  5664u, G6_PLUGIN_ARENA_RVA + 14u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
    { 0x08c53dc0u,  5456u, G6_PLUGIN_ARENA_RVA + 15u * G6_PLUGIN_SLOT_BSS_SIZE, G6_PLUGIN_SLOT_BSS_SIZE },
};

/* Protected RVA ranges that .g6patch files are forbidden to overlap */
static const g6_rva_range_t G6_PROTECTED_RANGES[] = {
    { G6_HUB_CAVE_RVA,          G6_HUB_CAVE_RVA + G6_HUB_CAVE_MAX,              "Hub XOM cave" },
    { G6_HUB_BSS_RVA,           G6_HUB_BSS_RVA + G6_HUB_BSS_MAX,                "Hub bootstrap BSS" },
    { G6_PLUGIN_ARENA_RVA,      G6_PLUGIN_ARENA_RVA + G6_MAX_SLOTS * G6_PLUGIN_SLOT_BSS_SIZE, "Plugin RW arena" },
    { G6_SETTINGS_UI_RVA,       G6_SETTINGS_UI_RVA + G6_SETTINGS_UI_MAX,        "Settings UI / G6SB" },
    { G6_PAD_HOOK_RVA,          G6_PAD_HOOK_RVA + 7u,                           "Hub PAD hook" },
    { G6_SCRIPT_HOOK_RVA,       G6_SCRIPT_HOOK_RVA + 5u,                        "Hub SCRIPT1 hook" },
    { G6_SCRIPT_HOOK2_RVA,      G6_SCRIPT_HOOK2_RVA + 5u,                       "Hub SCRIPT2 hook" },
    { G6_TEXT_FIND_HOOK_RVA,    G6_TEXT_FIND_HOOK_RVA + 6u,                     "Hub TextDb::Find hook" },
    { G6_SETTINGS_POP_HOOK_RVA, G6_SETTINGS_POP_HOOK_RVA + 5u,                  "Hub Settings Populate hook" },
    { G6_SETTINGS_TAB_HOOK_RVA, G6_SETTINGS_TAB_HOOK_RVA + 5u,                  "Hub Settings MODS Tab hook" },
    /* All 16 plugin code caves */
    { 0x04794000u, 0x04794000u + 16384u, "Plugin cave 0" },
    { 0x04834600u, 0x04834600u + 24928u, "Plugin cave 1" },
    { 0x04df43d0u, 0x04df43d0u + 18784u, "Plugin cave 2" },
    { 0x08893330u, 0x08893330u + 13904u, "Plugin cave 3" },
    { 0x045cff80u, 0x045cff80u + 11856u, "Plugin cave 4" },
    { 0x052a6440u, 0x052a6440u + 11600u, "Plugin cave 5" },
    { 0x0673a970u, 0x0673a970u + 10048u, "Plugin cave 6" },
    { 0x07c5e2b0u, 0x07c5e2b0u +  9424u, "Plugin cave 7" },
    { 0x0585f360u, 0x0585f360u +  8240u, "Plugin cave 8" },
    { 0x04e27e60u, 0x04e27e60u +  5856u, "Plugin cave 9" },
    { 0x065f7f40u, 0x065f7f40u +  5456u, "Plugin cave 10" },
    { 0x07a77860u, 0x07a77860u + 16256u, "Plugin cave 11" },
    { 0x07b86240u, 0x07b86240u + 12784u, "Plugin cave 12" },
    { 0x04601ed0u, 0x04601ed0u +  7664u, "Plugin cave 13" },
    { 0x089ac6c0u, 0x089ac6c0u +  5664u, "Plugin cave 14" },
    { 0x08c53dc0u, 0x08c53dc0u +  5456u, "Plugin cave 15" },
    /* Known community mod reservations from database/memory_map.json */
    { 0x04740000u, 0x04744000u, "Community: Money Spread code" },
    { 0x0E7C5500u, 0x0E7C6500u, "Community: Money Spread BSS" },
};

static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

static uint32_t fnv1a_32(const uint8_t *data, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) { h ^= data[i]; h *= 16777619u; }
    return h;
}

static size_t align_up(size_t v, size_t a) {
    if (a <= 1u) return v;
    return (v + (a - 1u)) & ~(a - 1u);
}

static int proc_read(pid_t pid, uint64_t va, void *dst, size_t len) {
    if (mdbg_copyout((int)pid, (intptr_t)va, dst, len) == 0) return 0;
    for (size_t i = 0, n; i < len; i += n) {
        n = 0x1000u - ((va + i) & 0xFFFu);
        if (n > len - i) n = len - i;
        if (kernel_proc_copyout(pid, (intptr_t)(va + i), (uint8_t *)dst + i, n) != 0) return -1;
    }
    return 0;
}

static int proc_write_rw(pid_t pid, uint64_t va, const void *src, size_t len) {
    if (mdbg_copyin((int)pid, src, (intptr_t)va, len) == 0) return 0;
    for (size_t i = 0, n; i < len; i += n) {
        n = 0x1000u - ((va + i) & 0xFFFu);
        if (n > len - i) n = len - i;
        if (kernel_proc_copyin(pid, (const uint8_t *)src + i, (intptr_t)(va + i), n) != 0) return -1;
    }
    return 0;
}

static int proc_write_exec(pid_t pid, uint64_t va, const void *src, size_t len) {
    if (ptwalk_write((uint32_t)pid, va, src, (uint64_t)len) == PTWALK_OK) return 0;
    if (mdbg_copyin((int)pid, src, (intptr_t)va, len) == 0) return 0;
    return -1;
}

static int verify_bytes(pid_t pid, uint64_t va, const void *want, size_t len) {
    uint8_t tmp[256];
    for (size_t off = 0; off < len; ) {
        size_t chunk = len - off;
        if (chunk > sizeof(tmp)) chunk = sizeof(tmp);
        if (proc_read(pid, va + off, tmp, chunk) != 0) return -1;
        if (memcmp(tmp, (const uint8_t *)want + off, chunk) != 0) return -1;
        off += chunk;
    }
    return 0;
}

static int restore_exec(pid_t pid, uint64_t va, const uint8_t *orig, size_t len) {
    if (verify_bytes(pid, va, orig, len) == 0) return 0;
    if (proc_write_exec(pid, va, orig, len) != 0) return -1;
    return verify_bytes(pid, va, orig, len);
}

static int build_call5(uint8_t out[5], uint64_t site_rva, uint64_t target_rva) {
    int64_t diff = (int64_t)target_rva - (int64_t)(site_rva + 5ULL);
    if (diff < INT32_MIN || diff > INT32_MAX) return -1;
    int32_t rel = (int32_t)diff;
    out[0] = 0xE8;
    memcpy(out + 1, &rel, 4);
    return 0;
}

static int build_jmp7(uint8_t out[7], uint64_t site_rva, uint64_t target_rva) {
    int64_t diff = (int64_t)target_rva - (int64_t)(site_rva + 5ULL);
    if (diff < INT32_MIN || diff > INT32_MAX) return -1;
    int32_t rel = (int32_t)diff;
    out[0] = 0xE9;
    memcpy(out + 1, &rel, 4);
    out[5] = 0x90;
    out[6] = 0x90;
    return 0;
}

/* Aligned 8-byte detour for 0x01F6B340: E9 rel32 90 + preserved bytes 41 56 at +6..+7 */
static int build_jmp6_qword(uint8_t out[8], uint64_t site_rva, uint64_t target_rva,
                            uint8_t tail6, uint8_t tail7) {
    int64_t diff = (int64_t)target_rva - (int64_t)(site_rva + 5ULL);
    if (diff < INT32_MIN || diff > INT32_MAX) return -1;
    int32_t rel = (int32_t)diff;
    out[0] = 0xE9;
    memcpy(out + 1, &rel, 4);
    out[5] = 0x90;
    out[6] = tail6;
    out[7] = tail7;
    return 0;
}

static int extract_title_id(const uint8_t *info, size_t len, char out[10]) {
    for (size_t i = 0; i + 9 <= len; ++i) {
        if (memcmp(info + i, "PPSA", 4) == 0) {
            int ok = 1;
            for (int j = 4; j < 9; ++j)
                if (info[i + j] < '0' || info[i + j] > '9') { ok = 0; break; }
            if (ok) { memcpy(out, info + i, 9); out[9] = '\0'; return 1; }
        }
    }
    return 0;
}

static pid_t find_gtavi_pid(uint64_t *out_base) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t sz = 0;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) != 0 || sz == 0) return -1;
    char *buf = (char *)malloc(sz);
    if (!buf) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0) != 0) { free(buf); return -1; }

    pid_t found = -1;
    for (char *p = buf; p < buf + sz;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (strcmp(ki->ki_comm, "eboot.bin") != 0 || ki->ki_pid <= 0) continue;
        uint8_t info[256] = {0};
        if (sceKernelGetAppInfo(ki->ki_pid, info) != 0) continue;
        char tid[10] = {0};
        if (!extract_title_id(info, sizeof(info), tid)) continue;
        /* Strictly gate to PPSA38500 (our verified offset build target) */
        if (strcmp(tid, G6MOD_TITLE_ID) != 0) continue;
        uint64_t base = (uint64_t)kernel_dynlib_mapbase_addr(ki->ki_pid, 0);
        if (base != 0) { *out_base = base; found = ki->ki_pid; break; }
    }
    free(buf);
    return found;
}

/* ==================== Persistent Config (/data/gta6_mods/config.ini) ==================== */

typedef struct {
    char key[48]; /* "plugin.<slug>" or "patch.<id>" */
    int  enabled; /* 0=off, 1=on */
} g6_cfg_entry_t;

static g6_cfg_entry_t g_cfg[64];
static size_t g_cfg_count = 0;

static int config_lookup_enabled(const char *prefix, const char *id, int fallback) {
    char full[48];
    snprintf(full, sizeof(full), "%s.%s", prefix, id);
    for (size_t i = 0; i < g_cfg_count; ++i) {
        if (strcmp(g_cfg[i].key, full) == 0) return g_cfg[i].enabled;
    }
    return fallback;
}

static void config_set_entry(const char *prefix, const char *id, int enabled) {
    char full[48];
    snprintf(full, sizeof(full), "%s.%s", prefix, id);
    for (size_t i = 0; i < g_cfg_count; ++i) {
        if (strcmp(g_cfg[i].key, full) == 0) { g_cfg[i].enabled = enabled ? 1 : 0; return; }
    }
    if (g_cfg_count < 64u) {
        snprintf(g_cfg[g_cfg_count].key, sizeof(g_cfg[g_cfg_count].key), "%s", full);
        g_cfg[g_cfg_count].enabled = enabled ? 1 : 0;
        g_cfg_count++;
    }
}

/* Must be called while process rootdir is system root (inside load_all_disk_mods or helper) */
static void load_config_ini_sysroot(void) {
    g_cfg_count = 0;
    int fd = open("/data/ML6/config.ini", O_RDONLY);
    if (fd < 0) fd = open(G6_CONFIG_FILE, O_RDONLY);
    if (fd < 0) return;
    char buf[4096];
    ssize_t n = read(fd, buf, sizeof(buf) - 1u);
    close(fd);
    if (n <= 0) return;
    buf[n] = '\0';

    int in_sec = 0;
    char want_sec[48];
    snprintf(want_sec, sizeof(want_sec), "[enabled.%s]", G6_BUILD_STR);

    char *p = buf;
    while (*p) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = '\0';
        while (*p == ' ' || *p == '\t' || *p == '\r') p++;
        size_t len = strlen(p);
        while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t' || p[len - 1] == '\r')) p[--len] = '\0';
        if (p[0] == '[') {
            in_sec = (strcmp(p, want_sec) == 0);
        } else if (in_sec && p[0] != '\0' && p[0] != '#' && p[0] != ';') {
            char *eq = strchr(p, '=');
            if (eq) {
                *eq = '\0';
                char *k = p, *v = eq + 1;
                while (*v == ' ' || *v == '\t') v++;
                if ((strncmp(k, "plugin.", 7) == 0 || strncmp(k, "patch.", 6) == 0) && g_cfg_count < 64u) {
                    int on = (strcmp(v, "on") == 0 || strcmp(v, "1") == 0);
                    snprintf(g_cfg[g_cfg_count].key, sizeof(g_cfg[g_cfg_count].key), "%s", k);
                    g_cfg[g_cfg_count].enabled = on;
                    g_cfg_count++;
                }
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
}

#ifdef G6_DAEMON_MODE
static void save_config_ini(void) {
    pid_t self = getpid();
    intptr_t saved_root = kernel_get_proc_rootdir(self);
    intptr_t sys_root = kernel_get_root_vnode();
    if (saved_root == 0 || sys_root == 0 || kernel_set_proc_rootdir(self, sys_root) != 0) return;

    mkdir("/data/gta6_mods", 0777);
    int fd = open(G6_CONFIG_TMP, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd >= 0) {
        char out[4096];
        size_t pos = 0;
        pos += (size_t)snprintf(out + pos, sizeof(out) - pos,
                                "# Auto-saved by ML6 Core\n[config]\nformat=1\n\n[enabled.%s]\n",
                                G6_BUILD_STR);
        for (size_t i = 0; i < g_cfg_count && pos + 64 < sizeof(out); ++i) {
            pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "%s=%s\n",
                                    g_cfg[i].key, g_cfg[i].enabled ? "on" : "off");
        }
        ssize_t w = write(fd, out, pos);
        int fs_rc = fsync(fd);
        close(fd);
        if (w == (ssize_t)pos && fs_rc == 0) {
            (void)rename(G6_CONFIG_TMP, G6_CONFIG_FILE);
        }
    }
    (void)kernel_set_proc_rootdir(self, saved_root);
}
#endif

/* ==================== Toast Resolution ==================== */

static int resolve_ui_toast(pid_t pid, uint64_t base, g6_hub_state_t *hub, int require_live) {
    uint64_t hub_va = base + G6_HUB_BSS_RVA;
    uint32_t t1_hash = 0u, t1_hdr = 0xFFFFFFFFu, t1_sub = 0xFFFFFFFFu;
    uint32_t parent_hash = 0u, off_dur = 0xFFFFFFFFu;

    uint64_t reg = 0;
    if (proc_read(pid, base + G6_UI_REGISTRY_RVA, &reg, 8) == 0 && reg >= 0x400000ULL) {
        uint32_t ng = 0;
        uint64_t grps = 0;
        if (proc_read(pid, reg + 0x10u, &ng, 4) == 0 &&
            proc_read(pid, reg + 0x20u, &grps, 8) == 0 &&
            ng > 0u && ng <= 4096u && grps >= 0x400000ULL) {
            uint8_t *buf  = (uint8_t *)malloc((size_t)ng * 0x110u);
            uint8_t *fbuf = (uint8_t *)malloc(64u * 0x210u);
            if (buf && fbuf && proc_read(pid, grps, buf, (size_t)ng * 0x110u) == 0) {
                for (uint32_t g = 0; g < ng; ++g) {
                    uint8_t *grp = buf + (size_t)g * 0x110u;
                    for (int s = 0; s < 16; ++s) {
                        if (grp[s] & 0x80u) continue;
                        uint32_t thash = *(uint32_t *)(grp + 0x10 + s * 16);
                        uint64_t tinfo = *(uint64_t *)(grp + 0x10 + s * 16 + 8);
                        if (tinfo < 0x400000ULL) continue;
                        uint32_t fng = 0; uint64_t fgrps = 0;
                        if (proc_read(pid, tinfo + 0x00u, &fng, 4) != 0 ||
                            proc_read(pid, tinfo + 0x10u, &fgrps, 8) != 0) continue;
                        fng &= 0x0FFFFFFFu;
                        if (fng == 0u || fng > 64u || fgrps < 0x400000ULL) continue;
                        if (proc_read(pid, fgrps, fbuf, (size_t)fng * 0x210u) != 0) continue;

                        uint32_t bh_mask = 0, th_mask = 0;
                        uint32_t cd = 0xFFFFFFFFu, ch = 0xFFFFFFFFu, cs = 0xFFFFFFFFu;
                        for (uint32_t fg = 0; fg < fng; ++fg) {
                            uint8_t *fgrp = fbuf + (size_t)fg * 0x210u;
                            for (int fs = 0; fs < 16; ++fs) {
                                if (fgrp[fs] & 0x80u) continue;
                                const uint32_t *fw = (const uint32_t *)(fgrp + 0x10 + fs * 32);
                                if (fw[0] == 0xe2003103u) { bh_mask |= 1u; cd = fw[4]; }
                                else if (fw[0] == 0x9bf4bf46u) { bh_mask |= 2u; }
                                else if (fw[0] == 0x4843dbb2u) { th_mask |= 1u; ch = fw[4]; }
                                else if (fw[0] == 0x193262b0u) { th_mask |= 2u; cs = fw[4]; }
                                else if (fw[0] == 0xa82595bbu) { th_mask |= 4u; }
                            }
                        }
                        if (bh_mask == 3u && cd != 0xFFFFFFFFu && parent_hash == 0u) { parent_hash = thash; off_dur = cd; }
                        if (th_mask == 7u && ch != 0xFFFFFFFFu && cs != 0xFFFFFFFFu && t1_hash == 0u) { t1_hash = thash; t1_hdr = ch; t1_sub = cs; }
                    }
                }
            }
            free(fbuf);
            free(buf);
        }
    }

    int live_ok = (t1_hash != 0u && parent_hash != 0u);
    if (require_live && !live_ok) return 0;

    if (t1_hash == 0u)     { t1_hash = G6_UI_T1_HASH; t1_hdr = G6_UI_T1_HDR_OFF; t1_sub = G6_UI_T1_SUB_OFF; }
    if (parent_hash == 0u) { parent_hash = G6_UI_PARENT_HASH; off_dur = G6_UI_PARENT_DUR_OFF; }

    hub->toast_channel = 1u;
    hub->toast_dur_off = off_dur;
    hub->str_vtbl[8]   = (void *)(uintptr_t)(base + G6_HUB_CAVE_RVA + G6_HUB_STR_GET_OFF);
    hub->title_inner.vtbl = (void *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, str_vtbl));
    hub->title_inner.text = (const char *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, active_title));
    hub->title_obj.inner  = (g6_str_inner_t *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, title_inner));
    hub->body_inner.vtbl  = (void *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, str_vtbl));
    hub->body_inner.text  = (const char *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, active_body));
    hub->body_obj.inner   = (g6_str_inner_t *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, body_inner));

    hub->toast_parent.type_hash = parent_hash;
    hub->toast_parent.parent    = NULL;
    hub->toast_type.type_hash   = t1_hash;
    hub->toast_type.parent      = (void *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, toast_parent));
    hub->toast_obj.type_desc    = (g6_ui_type_desc_t *)(uintptr_t)(hub_va + __builtin_offsetof(g6_hub_state_t, toast_type));

    memset(hub->toast_obj.data, 0, sizeof(hub->toast_obj.data));
    uint64_t title_va = hub_va + __builtin_offsetof(g6_hub_state_t, title_obj);
    uint64_t body_va  = hub_va + __builtin_offsetof(g6_hub_state_t, body_obj);
    if (t1_hdr <= sizeof(hub->toast_obj.data) - 8u) memcpy(hub->toast_obj.data + t1_hdr, &title_va, 8);
    if (t1_sub <= sizeof(hub->toast_obj.data) - 8u) memcpy(hub->toast_obj.data + t1_sub, &body_va,  8);
    uint32_t neg1 = f2u(-1.0f);
    if (off_dur <= sizeof(hub->toast_obj.data) - 4u) memcpy(hub->toast_obj.data + off_dur, &neg1, 4);
    return 1;
}

static int hub_post_toast(pid_t pid, uint64_t base, const char *title, const char *body, float dur_sec) {
    char tbuf[48] = {0}, bbuf[256] = {0};
    snprintf(tbuf, sizeof(tbuf), "%s", title);
    snprintf(bbuf, sizeof(bbuf), "%s", body);
    uint32_t dur = f2u(dur_sec), req = 1u;
    uint64_t hva = base + G6_HUB_BSS_RVA;
    if (proc_write_rw(pid, hva + __builtin_offsetof(g6_hub_state_t, host_title), tbuf, sizeof(tbuf)) != 0 ||
        proc_write_rw(pid, hva + __builtin_offsetof(g6_hub_state_t, host_body),  bbuf, sizeof(bbuf)) != 0 ||
        proc_write_rw(pid, hva + __builtin_offsetof(g6_hub_state_t, toast_req_dur_bits), &dur, 4) != 0 ||
        proc_write_rw(pid, hva + __builtin_offsetof(g6_hub_state_t, toast_req), &req, 4) != 0) return -1;
    return 0;
}

/* ==================== Install / Verify Hub v6 (5-Hook Patch Journal) ==================== */

typedef struct {
    const char *name;
    uint32_t    site_rva;
    uint8_t     ctx_len;
    uint8_t     len;
    uint8_t     attempted;
    uint8_t     pad;
    uint8_t     ctx_before[8];
    uint8_t     orig[8];
    uint8_t     repl[8];
} g6_hook_patch_t;

static int wait_arena_ready(pid_t pid, uint64_t base) {
    uint32_t ready = 0, ui_ready = 0;
    for (int i = 0; i < 60; ++i) {
        if (proc_read(pid, base + G6_HUB_BSS_RVA + __builtin_offsetof(g6_hub_state_t, arena_ready), &ready, 4) == 0 && ready) {
            if (proc_read(pid, base + G6_SETTINGS_UI_RVA + __builtin_offsetof(g6_settings_bridge_t, ready), &ui_ready, 4) == 0 && ui_ready)
                return 0;
        }
        usleep(50000);
    }
    printf("[gta6-modloader] ERROR: Hub installed but script thread not ticking (no tick within 3s). Enter Story Mode and send again.\n");
    return -1;
}

static int ensure_hub_installed(pid_t pid, uint64_t base) {
    /* Refuse a blob whose fixed entry points do not match our assembled Hub v7 stubs */
    static const uint8_t PAD_SIG[4] = { 0x50, 0x48, 0x8D, 0x3D };
    static const uint8_t SCR_SIG[4] = { 0x48, 0x83, 0xEC, 0x08 };
    static const uint8_t TXT_SIG[4] = { 0x8D, 0x86, 0x00, 0xCA };
    static const uint8_t POP_SIG[4] = { 0x48, 0x83, 0xEC, 0x08 };
    static const uint8_t TAB_SIG[4] = { 0x57, 0x48, 0x8D, 0x05 };
    if (sizeof(G6_HUB_RT_BLOB) <= G6_HUB_IF60_VT10_OFF + 4u ||
        memcmp(G6_HUB_RT_BLOB + G6_HUB_PAD_ENTRY_OFF,    PAD_SIG, 4) != 0 ||
        memcmp(G6_HUB_RT_BLOB + G6_HUB_SCRIPT_ENTRY_OFF, SCR_SIG, 4) != 0 ||
        memcmp(G6_HUB_RT_BLOB + G6_HUB_TEXT_FIND_OFF,    TXT_SIG, 4) != 0 ||
        memcmp(G6_HUB_RT_BLOB + G6_HUB_SETTINGS_POP_OFF, POP_SIG, 4) != 0 ||
        memcmp(G6_HUB_RT_BLOB + G6_HUB_SETTINGS_TAB_OFF, TAB_SIG, 4) != 0) {
        printf("[gta6-modloader] ERROR: embedded Hub v%u blob layout mismatch; rebuild loader\n", G6_HUB_VERSION);
        return -1;
    }

    g6_hook_patch_t hooks[6];
    memset(hooks, 0, sizeof(hooks));

    hooks[0].name = "PAD";
    hooks[0].site_rva = G6_PAD_HOOK_RVA; hooks[0].ctx_len = 5; hooks[0].len = 7;
    memcpy(hooks[0].ctx_before, ORIG_PAD_CTX_BEFORE, 5);
    memcpy(hooks[0].orig, ORIG_PAD_HOOK, 7);
    if (build_jmp7(hooks[0].repl, G6_PAD_HOOK_RVA, G6_HUB_CAVE_RVA + G6_HUB_PAD_ENTRY_OFF) != 0) return -1;

    hooks[1].name = "SCR1";
    hooks[1].site_rva = G6_SCRIPT_HOOK_RVA; hooks[1].ctx_len = 5; hooks[1].len = 5;
    memcpy(hooks[1].ctx_before, ORIG_SCR_CTX_BEFORE, 5);
    memcpy(hooks[1].orig, ORIG_SCR_HOOK, 5);
    if (build_call5(hooks[1].repl, G6_SCRIPT_HOOK_RVA, G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF) != 0) return -1;

    hooks[2].name = "SCR2";
    hooks[2].site_rva = G6_SCRIPT_HOOK2_RVA; hooks[2].ctx_len = 5; hooks[2].len = 5;
    memcpy(hooks[2].ctx_before, ORIG_SCR2_CTX_BEFORE, 5);
    memcpy(hooks[2].orig, ORIG_SCR2_HOOK, 5);
    if (build_call5(hooks[2].repl, G6_SCRIPT_HOOK2_RVA, G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF) != 0) return -1;

    hooks[3].name = "TEXT_FIND";
    hooks[3].site_rva = G6_TEXT_FIND_HOOK_RVA; hooks[3].ctx_len = 4; hooks[3].len = 8;
    memcpy(hooks[3].ctx_before, ORIG_TXT_CTX_BEFORE, 4);
    memcpy(hooks[3].orig, ORIG_TXT_HOOK, 8);
    if (build_jmp6_qword(hooks[3].repl, G6_TEXT_FIND_HOOK_RVA, G6_HUB_CAVE_RVA + G6_HUB_TEXT_FIND_OFF,
                         ORIG_TXT_HOOK[6], ORIG_TXT_HOOK[7]) != 0) return -1;

    hooks[4].name = "SETTINGS_POP";
    hooks[4].site_rva = G6_SETTINGS_POP_HOOK_RVA; hooks[4].ctx_len = 5; hooks[4].len = 5;
    memcpy(hooks[4].ctx_before, ORIG_POP_CTX_BEFORE, 5);
    memcpy(hooks[4].orig, ORIG_POP_HOOK, 5);
    if (build_call5(hooks[4].repl, G6_SETTINGS_POP_HOOK_RVA, G6_HUB_CAVE_RVA + G6_HUB_SETTINGS_POP_OFF) != 0) return -1;

    hooks[5].name = "SETTINGS_TAB";
    hooks[5].site_rva = G6_SETTINGS_TAB_HOOK_RVA; hooks[5].ctx_len = 5; hooks[5].len = 5;
    memcpy(hooks[5].ctx_before, ORIG_TAB_CTX_BEFORE, 5);
    memcpy(hooks[5].orig, ORIG_TAB_HOOK, 5);
    if (build_call5(hooks[5].repl, G6_SETTINGS_TAB_HOOK_RVA, G6_HUB_CAVE_RVA + G6_HUB_SETTINGS_TAB_OFF) != 0) return -1;

    int all_ours = 1, all_orig = 1;
    for (int i = 0; i < 6; ++i) {
        uint8_t ctx[8] = {0}, cur[8] = {0};
        if (proc_read(pid, base + hooks[i].site_rva - hooks[i].ctx_len, ctx, hooks[i].ctx_len) != 0 ||
            proc_read(pid, base + hooks[i].site_rva, cur, hooks[i].len) != 0) {
            printf("[gta6-modloader] ERROR: failed reading hook site %s (0x%x)\n", hooks[i].name, hooks[i].site_rva);
            return -1;
        }
        if (memcmp(ctx, hooks[i].ctx_before, hooks[i].ctx_len) != 0) {
            printf("[gta6-modloader] ERROR: binary context mismatch at %s (0x%x); expected %s\n",
                   hooks[i].name, hooks[i].site_rva, G6_BUILD_STR);
            return -1;
        }
        if (memcmp(cur, hooks[i].repl, hooks[i].len) != 0) all_ours = 0;
        if (memcmp(cur, hooks[i].orig, hooks[i].len) != 0) all_orig = 0;
    }

    g6_hub_state_t cur_hub;
    memset(&cur_hub, 0, sizeof(cur_hub));
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &cur_hub, sizeof(cur_hub)) != 0) {
        printf("[gta6-modloader] ERROR: failed reading hub state\n");
        return -1;
    }

    if (all_ours && cur_hub.magic == G6_HUB_MAGIC && cur_hub.version == G6_HUB_VERSION) {
        static uint8_t live[sizeof(G6_HUB_RT_BLOB)];
        if (proc_read(pid, base + G6_HUB_CAVE_RVA, live, sizeof(live)) != 0 ||
            memcmp(live, G6_HUB_RT_BLOB, sizeof(live)) != 0) {
            printf("[gta6-modloader] ERROR: a different build of Hub v%u is already installed; restart GTA VI\n",
                   cur_hub.version);
            return -1;
        }
        printf("[gta6-modloader] Hub v%u already active (arena=%u pad_f=%u scr_f=%u)\n",
               cur_hub.version, cur_hub.arena_ready, cur_hub.pad_frames, cur_hub.script_frames);
        return wait_arena_ready(pid, base);
    }

    if (!all_orig) {
        if (cur_hub.magic == G6_HUB_MAGIC && cur_hub.version != G6_HUB_VERSION) {
            printf("[gta6-modloader] ERROR: Hub v%u is already installed (this loader requires v%u); close and relaunch GTA VI\n",
                   cur_hub.version, G6_HUB_VERSION);
            return -1;
        }
        printf("[gta6-modloader] ERROR: one or more hook sites already patched by another mod.\n");
        printf("[gta6-modloader]        Launch a clean GTA VI session to install Hub v%u.\n", G6_HUB_VERSION);
        return -1;
    }

    /* Verify clean hub cave signature & zeroed bootstrap BSS */
    uint8_t sig[16] = {0};
    if (proc_read(pid, base + G6_HUB_CAVE_RVA, sig, 16) != 0 || memcmp(sig, ORIG_HUB_CAVE_SIG, 16) != 0) {
        printf("[gta6-modloader] ERROR: hub cave 0x%x signature mismatch\n", G6_HUB_CAVE_RVA);
        return -1;
    }
    uint8_t bss_chk[sizeof(g6_hub_state_t)];
    if (proc_read(pid, base + G6_HUB_BSS_RVA, bss_chk, sizeof(bss_chk)) != 0) return -1;
    for (size_t i = 0; i < sizeof(bss_chk); ++i) {
        if (bss_chk[i] != 0) {
            printf("[gta6-modloader] ERROR: hub BSS collision at 0x%x+0x%zx (0x%02x)\n",
                   G6_HUB_BSS_RVA, i, bss_chk[i]);
            return -1;
        }
    }

    g6_hub_state_t want;
    memset(&want, 0, sizeof(want));
    want.magic = G6_HUB_MAGIC;
    want.version = G6_HUB_VERSION;
    want.enabled = 1u;
    want.last_script_pad_f = 0xFFFFFFFFu;
    want.eboot_base = base;
    snprintf(want.str.title,       sizeof(want.str.title),       "MOD LOADER");
    snprintf(want.str.tab_title,   sizeof(want.str.tab_title),   "MODS");
    snprintf(want.str.ctrl_title,  sizeof(want.str.ctrl_title),  "MOD OPTIONS");
    snprintf(want.str.soundset,    sizeof(want.str.soundset),    "FRONTEND_MENU_SOUNDS");
    snprintf(want.str.empty_lbl,   sizeof(want.str.empty_lbl),   "No mods loaded");
    snprintf(want.str.empty_desc,  sizeof(want.str.empty_desc),  "Copy .g6mod or .g6patch files to /data/ML6 or USB /ML6");
    snprintf(want.str.no_opt_lbl,  sizeof(want.str.no_opt_lbl),  "No active mod options");
    snprintf(want.str.no_opt_desc, sizeof(want.str.no_opt_desc), "Enable a mod in MODS to see its sliders & toggles here");
    snprintf(want.str.panic_msg,   sizeof(want.str.panic_msg),   "All mods turned OFF (Panic Reset)");
    snprintf(want.str.st_active,  sizeof(want.str.st_active),  "Active");
    snprintf(want.str.st_off,     sizeof(want.str.st_off),     "Disabled");
    snprintf(want.str.st_pend,    sizeof(want.str.st_pend),    "Updating...");
    snprintf(want.str.by_pfx,     sizeof(want.str.by_pfx),     " by ");
    snprintf(want.str.sep_pfx,    sizeof(want.str.sep_pfx),    " - ");
    snprintf(want.str.err_pfx,    sizeof(want.str.err_pfx),    "Init failed: ");
    snprintf(want.str.patch_pfx,  sizeof(want.str.patch_pfx),  "[Patch] ");
    resolve_ui_toast(pid, base, &want, 0);

    printf("[gta6-modloader] Installing Hub v%u (%zu/%u B @ 0x%x, 6 hooks, MODS tab + Settings UI @ 0x%x)...\n",
           G6_HUB_VERSION, sizeof(G6_HUB_RT_BLOB), G6_HUB_CAVE_MAX, G6_HUB_CAVE_RVA, G6_SETTINGS_UI_RVA);

    static uint8_t cave_orig[sizeof(G6_HUB_RT_BLOB)];
    if (proc_read(pid, base + G6_HUB_CAVE_RVA, cave_orig, sizeof(cave_orig)) != 0) return -1;

    if (kill(pid, SIGSTOP) != 0) {
        printf("[gta6-modloader] ERROR: cannot stop GTA VI (pid=%d errno=%d); nothing was written\n", (int)pid, errno);
        return -1;
    }
    usleep(50000);

    int fail = 0;
    int bss_written = 0, cave_written = 0;
    if (proc_write_rw(pid, base + G6_HUB_BSS_RVA, &want, sizeof(want)) != 0 ||
        verify_bytes(pid, base + G6_HUB_BSS_RVA, &want, 16) != 0) {
        fail = 1;
    } else {
        bss_written = 1;
        if (proc_write_exec(pid, base + G6_HUB_CAVE_RVA, G6_HUB_RT_BLOB, sizeof(G6_HUB_RT_BLOB)) != 0 ||
            verify_bytes(pid, base + G6_HUB_CAVE_RVA, G6_HUB_RT_BLOB, sizeof(G6_HUB_RT_BLOB)) != 0) {
            fail = 2;
        } else {
            cave_written = 1;
            for (int i = 0; i < 6; ++i) {
                hooks[i].attempted = 1;
                if (proc_write_exec(pid, base + hooks[i].site_rva, hooks[i].repl, hooks[i].len) != 0 ||
                    verify_bytes(pid, base + hooks[i].site_rva, hooks[i].repl, hooks[i].len) != 0) {
                    fail = 10 + i;
                    break;
                }
            }
        }
    }

    if (fail != 0) {
        int u = 0;
        for (int i = 5; i >= 0; --i) {
            if (hooks[i].attempted) u |= restore_exec(pid, base + hooks[i].site_rva, hooks[i].orig, hooks[i].len);
        }
        if (u == 0 && cave_written) u |= restore_exec(pid, base + G6_HUB_CAVE_RVA, cave_orig, sizeof(cave_orig));
        if (u == 0 && bss_written) {
            static const g6_hub_state_t zero;
            u |= proc_write_rw(pid, base + G6_HUB_BSS_RVA, &zero, sizeof(zero));
        }
        if (u != 0) {
            printf("[gta6-modloader] [CRITICAL] Hub install failed (rc=%d) AND rollback failed; leaving GTA VI stopped — close it from PS5 menu\n", fail);
            return -1;
        }
        (void)kill(pid, SIGCONT);
        printf("[gta6-modloader] ERROR: Hub install failed (rc=%d); cleanly rolled back\n", fail);
        return -1;
    }

    if (kill(pid, SIGCONT) != 0) {
        printf("[gta6-modloader] [CRITICAL] cannot resume GTA VI (pid=%d errno=%d), close it from PS5 menu\n",
               (int)pid, errno);
        return -1;
    }

    if (wait_arena_ready(pid, base) != 0) return -1;
    printf("[gta6-modloader] Hub v%u online! 256 KiB arena + Native Settings UI & G6SB ready.\n", G6_HUB_VERSION);
    return 0;
}

/* ==================== Drop-In .g6patch Runtime Engine ==================== */

static g6_patch_t g_patches[G6_PATCH_MAX_LOADED];
static size_t g_patch_count = 0;

static g6_patch_t *find_loaded_patch(const char *id) {
    for (size_t i = 0; i < g_patch_count; ++i) {
        if (g_patches[i].id[0] != '\0' && strcmp(g_patches[i].id, id) == 0) return &g_patches[i];
    }
    return NULL;
}

static int apply_or_revert_patch_mem(pid_t pid, uint64_t base, g6_patch_t *p, int want_apply,
                                     char *err, size_t err_sz) {
    /* Pass 1: verify EVERY write matches expected source bytes before changing anything */
    for (uint32_t i = 0; i < p->write_count; ++i) {
        const g6_patch_write_t *w = &p->writes[i];
        const uint8_t *expect = want_apply ? w->orig : w->patch;
        if (verify_bytes(pid, base + w->rva, expect, w->len) != 0) {
            snprintf(err, err_sz, "ERR: '%s' byte verification mismatch at 0x%x (expected %s bytes)",
                     p->id, w->rva, want_apply ? "orig" : "patched");
            return -1;
        }
    }

    int need_stop = (p->has_text_writes || p->write_count > 1u);
    if (need_stop) {
        if (kill(pid, SIGSTOP) != 0) {
            snprintf(err, err_sz, "ERR: '%s' failed SIGSTOP (errno=%d)", p->id, errno);
            return -1;
        }
        usleep(40000);
        /* Re-verify while stopped */
        for (uint32_t i = 0; i < p->write_count; ++i) {
            const g6_patch_write_t *w = &p->writes[i];
            const uint8_t *expect = want_apply ? w->orig : w->patch;
            if (verify_bytes(pid, base + w->rva, expect, w->len) != 0) {
                (void)kill(pid, SIGCONT);
                snprintf(err, err_sz, "ERR: '%s' bytes changed before SIGSTOP at 0x%x", p->id, w->rva);
                return -1;
            }
        }
    }

    int failed_idx = -1;
    for (uint32_t i = 0; i < p->write_count; ++i) {
        const g6_patch_write_t *w = &p->writes[i];
        const uint8_t *src = want_apply ? w->patch : w->orig;
        int rc = (w->segment == G6_PATCH_SEG_TEXT)
                     ? proc_write_exec(pid, base + w->rva, src, w->len)
                     : proc_write_rw(pid, base + w->rva, src, w->len);
        if (rc != 0 || verify_bytes(pid, base + w->rva, src, w->len) != 0) {
            failed_idx = (int)i;
            break;
        }
    }

    if (failed_idx >= 0) {
        int rb_fail = 0;
        for (int i = failed_idx; i >= 0; --i) {
            const g6_patch_write_t *w = &p->writes[i];
            const uint8_t *old_b = want_apply ? w->orig : w->patch;
            int rc = (w->segment == G6_PATCH_SEG_TEXT)
                         ? restore_exec(pid, base + w->rva, old_b, w->len)
                         : (proc_write_rw(pid, base + w->rva, old_b, w->len) | verify_bytes(pid, base + w->rva, old_b, w->len));
            rb_fail |= rc;
        }
        if (need_stop) {
            if (rb_fail != 0) {
                snprintf(err, err_sz, "CRITICAL: '%s' write AND rollback failed; leaving GTA VI stopped", p->id);
                return -1;
            }
            (void)kill(pid, SIGCONT);
        }
        snprintf(err, err_sz, "ERR: '%s' write failed at entry %d; rolled back cleanly", p->id, failed_idx);
        return -1;
    }

    if (need_stop && kill(pid, SIGCONT) != 0) {
        snprintf(err, err_sz, "CRITICAL: '%s' applied but SIGCONT failed", p->id);
        return -1;
    }

    p->applied = want_apply ? 1u : 0u;
    return 0;
}

static uint32_t g_patch_claim_seq = 0u;

static int register_patch_bridge(pid_t pid, uint64_t base, g6_patch_t *p) {
    g6_settings_bridge_t sb;
    if (proc_read(pid, base + G6_SETTINGS_UI_RVA, &sb, sizeof(sb)) != 0 ||
        !sb.ready || sb.magic != G6_SETTINGS_BRIDGE_MAGIC)
        return -1;

    uint32_t lim = sb.max_toggles;
    if (lim > G6_MAX_EXT_TOGGLES) lim = G6_MAX_EXT_TOGGLES;

    /* Claim exclusively from external/daemon slots [8..11] using nonce-verify so in-process
     * plugins (CAS over [0..7]) can NEVER race with host-managed .g6patch entries. */
    for (uint32_t slot = G6_EXT_EXTERNAL_FIRST; slot < lim; ++slot) {
        if (sb.ext[slot].state != G6_EXT_FREE) continue;

        uint64_t ent_va = base + G6_SETTINGS_UI_RVA +
                          __builtin_offsetof(g6_settings_bridge_t, ext) +
                          (uint64_t)slot * sizeof(g6_ext_toggle_t);
        uint32_t nonce = G6_TAG4('G', '6', 'P', (uint8_t)(0x30u + (++g_patch_claim_seq & 0x3Fu)));
        uint32_t st_claim = G6_EXT_CLAIMING;
        if (proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, owner_tag), &nonce, 4) != 0) continue;
        if (proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, state), &st_claim, 4) != 0) continue;
        usleep(20000);

        g6_ext_toggle_t chk;
        if (proc_read(pid, ent_va, &chk, sizeof(chk)) != 0) continue;
        if (chk.state != G6_EXT_CLAIMING || chk.owner_tag != nonce) continue;

        g6_ext_toggle_t ent;
        memset(&ent, 0, sizeof(ent));
        ent.state      = G6_EXT_CLAIMING;
        ent.value      = p->applied ? 1u : 0u;
        ent.applied    = p->applied ? G6_EXT_APPLIED_ON : G6_EXT_APPLIED_OFF;
        ent.flags      = G6_EXT_FLAG_G6PATCH;
#ifndef G6_DAEMON_MODE
        /* One-shot loader exits immediately, so mark toggle read-only unless daemon is resident */
        ent.flags     |= G6_EXT_FLAG_READONLY;
#else
        if (p->toggle_mode == G6_PATCH_TOG_NONE) ent.flags |= G6_EXT_FLAG_READONLY;
#endif
        ent.owner_tag  = nonce;
        ent.generation = chk.generation + 1u;
        snprintf(ent.name, sizeof(ent.name), "%s", p->name);
        snprintf(ent.desc, sizeof(ent.desc), "%s", p->description);

        if (proc_write_rw(pid, ent_va, &ent, sizeof(ent)) != 0) continue;
        if (proc_read(pid, ent_va, &chk, sizeof(chk)) != 0) continue;
        if (chk.state != G6_EXT_CLAIMING || chk.owner_tag != nonce) continue;

        uint32_t act = G6_EXT_ACTIVE;
        if (proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, state), &act, 4) != 0) continue;
        uint32_t dseq = 0u;
        if (proc_read(pid, base + G6_SETTINGS_UI_RVA + __builtin_offsetof(g6_settings_bridge_t, ext_dirty_seq), &dseq, 4) == 0) {
            dseq++;
            (void)proc_write_rw(pid, base + G6_SETTINGS_UI_RVA + __builtin_offsetof(g6_settings_bridge_t, ext_dirty_seq), &dseq, 4);
        }
        p->bridge_slot  = (int8_t)slot;
        p->bridge_owner = nonce;
        p->bridge_gen   = ent.generation;
        return (int)slot;
    }
    return -1;
}

#ifdef G6_DAEMON_MODE
static void unregister_patch_bridge(pid_t pid, uint64_t base, g6_patch_t *p) {
    if (p->bridge_slot < 0 || p->bridge_slot >= (int)G6_MAX_EXT_TOGGLES) return;
    uint64_t ent_va = base + G6_SETTINGS_UI_RVA +
                      __builtin_offsetof(g6_settings_bridge_t, ext) +
                      (uint64_t)p->bridge_slot * sizeof(g6_ext_toggle_t);
    g6_ext_toggle_t chk;
    if (proc_read(pid, ent_va, &chk, sizeof(chk)) == 0 &&
        chk.state == G6_EXT_ACTIVE &&
        chk.owner_tag == p->bridge_owner &&
        chk.generation == p->bridge_gen) {
        uint32_t gen = chk.generation + 1u;
        uint32_t st_free = G6_EXT_FREE;
        (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, generation), &gen, 4);
        (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, state), &st_free, 4);
        uint32_t dseq = 0u;
        if (proc_read(pid, base + G6_SETTINGS_UI_RVA + __builtin_offsetof(g6_settings_bridge_t, ext_dirty_seq), &dseq, 4) == 0) {
            dseq++;
            (void)proc_write_rw(pid, base + G6_SETTINGS_UI_RVA + __builtin_offsetof(g6_settings_bridge_t, ext_dirty_seq), &dseq, 4);
        }
    }
    p->bridge_slot  = -1;
    p->bridge_owner = 0u;
    p->bridge_gen   = 0u;
}
#endif

static int install_g6patch_buf(pid_t pid, uint64_t base, const char *text, size_t len,
                               int force_apply, char *msg, size_t msg_sz) {
    g6_patch_t parsed;
    if (g6_patch_parse(text, len, G6_BUILD_STR, &parsed, msg, msg_sz) != 0) return -1;

    if (find_loaded_patch(parsed.id) != NULL) {
        snprintf(msg, msg_sz, "ERR: patch '%s' is already loaded (unpatch it first)", parsed.id);
        return -1;
    }
    if (g_patch_count >= G6_PATCH_MAX_LOADED) {
        snprintf(msg, msg_sz, "ERR: max %u .g6patch files loaded", G6_PATCH_MAX_LOADED);
        return -1;
    }
    if (g6_patch_check_overlaps(&parsed, G6_PROTECTED_RANGES,
                                sizeof(G6_PROTECTED_RANGES) / sizeof(G6_PROTECTED_RANGES[0]),
                                g_patches, g_patch_count, msg, msg_sz) != 0)
        return -1;

    int want_on = force_apply ? 1 : config_lookup_enabled("patch", parsed.id, 0);
    if (want_on) {
        if (apply_or_revert_patch_mem(pid, base, &parsed, 1, msg, msg_sz) != 0) return -1;
    } else {
        /* Still verify orig bytes match so broken patches fail loudly at load time */
        for (uint32_t i = 0; i < parsed.write_count; ++i) {
            if (verify_bytes(pid, base + parsed.writes[i].rva, parsed.writes[i].orig, parsed.writes[i].len) != 0) {
                snprintf(msg, msg_sz, "ERR: '%s' orig mismatch at 0x%x", parsed.id, parsed.writes[i].rva);
                return -1;
            }
        }
    }

    size_t idx = g_patch_count;
    for (size_t i = 0; i < g_patch_count; ++i) {
        if (g_patches[i].id[0] == '\0') { idx = i; break; }
    }
    if (idx == g_patch_count) g_patch_count++;
    g_patches[idx] = parsed;
    (void)register_patch_bridge(pid, base, &g_patches[idx]);
    config_set_entry("patch", parsed.id, g_patches[idx].applied);

    snprintf(msg, msg_sz, "OK: patch '%s' %s (%u write(s), bridge=%d)",
             parsed.id, g_patches[idx].applied ? "APPLIED" : "STAGED OFF",
             parsed.write_count, (int)g_patches[idx].bridge_slot);
    return 0;
}

#ifdef G6_DAEMON_MODE
static int unpatch_by_id(pid_t pid, uint64_t base, const char *id, char *msg, size_t msg_sz) {
    g6_patch_t *p = find_loaded_patch(id);
    if (!p) {
        snprintf(msg, msg_sz, "ERR: patch '%s' is not loaded", id);
        return -1;
    }
    if (p->applied) {
        if (apply_or_revert_patch_mem(pid, base, p, 0, msg, msg_sz) != 0) return -1;
    }
    unregister_patch_bridge(pid, base, p);
    config_set_entry("patch", p->id, 0);
    char saved_id[32];
    snprintf(saved_id, sizeof(saved_id), "%s", p->id);
    memset(p, 0, sizeof(*p));
    p->bridge_slot = -1;
    snprintf(msg, msg_sz, "OK: reverted and unloaded patch '%s'", saved_id);
    return 0;
}

/* Poll Shared Settings Bridge & plugin states so in-game toggles drive .g6patch + config.ini */
static uint32_t g_last_ext_dirty_seq = 0xFFFFFFFFu;
static uint8_t  g_last_slot_on[G6_MAX_SLOTS];
static int      g_cfg_dirty = 0;
static time_t   g_cfg_dirty_since = 0;

static void daemon_poll_settings_bridge(pid_t pid, uint64_t base) {
    g6_settings_bridge_t sb;
    if (proc_read(pid, base + G6_SETTINGS_UI_RVA, &sb, sizeof(sb)) != 0 ||
        !sb.ready || sb.magic != G6_SETTINGS_BRIDGE_MAGIC)
        return;

    if (sb.ext_dirty_seq != g_last_ext_dirty_seq) {
        g_last_ext_dirty_seq = sb.ext_dirty_seq;
        for (size_t i = 0; i < g_patch_count; ++i) {
            g6_patch_t *p = &g_patches[i];
            if (p->id[0] == '\0' || p->bridge_slot < 0 || p->toggle_mode == G6_PATCH_TOG_NONE) continue;
            const g6_ext_toggle_t *ext = &sb.ext[p->bridge_slot];
            if (ext->state != G6_EXT_ACTIVE) continue;
            int want = (ext->value & 1u) ? 1 : 0;
            if (want != (int)p->applied) {
                char err[192] = {0};
                uint64_t ent_va = base + G6_SETTINGS_UI_RVA +
                                  __builtin_offsetof(g6_settings_bridge_t, ext) +
                                  (uint64_t)p->bridge_slot * sizeof(g6_ext_toggle_t);
                uint32_t pend = G6_EXT_APPLIED_PENDING;
                (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, applied), &pend, 4);
                if (apply_or_revert_patch_mem(pid, base, p, want, err, sizeof(err)) == 0) {
                    uint32_t st_ok = p->applied ? G6_EXT_APPLIED_ON : G6_EXT_APPLIED_OFF;
                    (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, applied), &st_ok, 4);
                    config_set_entry("patch", p->id, p->applied);
                    g_cfg_dirty = 1;
                    g_cfg_dirty_since = time(NULL);
                    printf("[gta6-modloader] Settings toggled patch '%s' -> %s\n", p->id, p->applied ? "ON" : "OFF");
                } else {
                    uint32_t st_err = G6_EXT_APPLIED_ERROR;
                    uint32_t cur_v  = p->applied ? 1u : 0u;
                    (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, value), &cur_v, 4);
                    (void)proc_write_rw(pid, ent_va + __builtin_offsetof(g6_ext_toggle_t, applied), &st_err, 4);
                    printf("[gta6-modloader] %s\n", err);
                }
            }
        }
    }

    /* Detect plugin ON/OFF toggles from Settings menu and persist to config.ini */
    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0 && hub.magic == G6_HUB_MAGIC) {
        for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
            uint32_t s = hub.slots[i].state;
            if (s != G6_SLOT_ACTIVE && s != G6_SLOT_DISABLED) continue;
            uint8_t on = (s == G6_SLOT_ACTIVE) ? 1u : 0u;
            if (g_last_slot_on[i] != (uint8_t)(on + 1u)) {
                if (g_last_slot_on[i] != 0u) {
                    config_set_entry("plugin", hub.slots[i].slug, on);
                    g_cfg_dirty = 1;
                    g_cfg_dirty_since = time(NULL);
                }
                g_last_slot_on[i] = (uint8_t)(on + 1u);
            }
        }
    }

    if (g_cfg_dirty && (time(NULL) - g_cfg_dirty_since) >= 1) {
        save_config_ini();
        g_cfg_dirty = 0;
    }
}
#endif

/* ==================== Split-Section ELF64 (.g6mod) Relocator ==================== */

static uint64_t slot_meta_va(uint64_t base, uint32_t slot_idx) {
    return base + G6_SETTINGS_UI_RVA +
           __builtin_offsetof(g6_settings_ui_t, slot_meta) +
           (uint64_t)slot_idx * sizeof(g6_slot_meta_t);
}

static int wait_slot_state(pid_t pid, uint64_t base, uint32_t slot_idx, uint32_t target_state, int max_ms) {
    uint64_t st_va = base + G6_HUB_BSS_RVA +
                     __builtin_offsetof(g6_hub_state_t, slots) +
                     (uint64_t)slot_idx * sizeof(g6_slot_t) +
                     __builtin_offsetof(g6_slot_t, state);
    for (int t = 0; t < max_ms; t += 20) {
        uint32_t cur = 0;
        if (proc_read(pid, st_va, &cur, 4) == 0 && cur == target_state) return 0;
        usleep(20000);
    }
    return -1;
}

static int unload_slot(pid_t pid, uint64_t base, uint32_t slot_idx, char *err, size_t err_sz) {
    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) != 0) {
        snprintf(err, err_sz, "ERR: failed reading hub state");
        return -1;
    }
    g6_slot_t *sl = &hub.slots[slot_idx];
    if (sl->state == G6_SLOT_EMPTY || sl->state == G6_SLOT_UNLOADED) return 0;

    /* Mark slot retiring in Settings sidecar so stale rows reject toggles immediately */
    uint32_t one = 1u;
    (void)proc_write_rw(pid, slot_meta_va(base, slot_idx) + __builtin_offsetof(g6_slot_meta_t, retiring), &one, 4);

    uint64_t st_va = base + G6_HUB_BSS_RVA +
                     __builtin_offsetof(g6_hub_state_t, slots) +
                     (uint64_t)slot_idx * sizeof(g6_slot_t) +
                     __builtin_offsetof(g6_slot_t, state);
    uint32_t pend = G6_SLOT_PENDING_UNLOAD;
    if (sl->state != G6_SLOT_PENDING_UNLOAD && sl->state != G6_SLOT_INITIALIZING && sl->state != G6_SLOT_STOPPING) {
        if (proc_write_rw(pid, st_va, &pend, 4) != 0) {
            snprintf(err, err_sz, "ERR: failed arming unload of slot %u", slot_idx);
            return -1;
        }
    }
    if (wait_slot_state(pid, base, slot_idx, G6_SLOT_UNLOADED, 800) != 0) {
        snprintf(err, err_sz, "ERR: slot %u unload still pending (script thread not ticking); '%s' unloads on next tick",
                 slot_idx, sl->slug);
        return -1;
    }
    uint32_t empty = G6_SLOT_EMPTY;
    if (proc_write_rw(pid, st_va, &empty, 4) != 0) {
        snprintf(err, err_sz, "ERR: slot %u unloaded, but clearing its state failed", slot_idx);
        return -1;
    }
    return 0;
}

static int quiesce_slot(pid_t pid, uint64_t base, uint32_t slot_idx, char *msg, size_t msg_sz) {
    uint64_t st_va = base + G6_HUB_BSS_RVA + __builtin_offsetof(g6_hub_state_t, slots) +
                     (uint64_t)slot_idx * sizeof(g6_slot_t) + __builtin_offsetof(g6_slot_t, state);
    uint32_t st = G6_SLOT_PENDING_INIT;
    for (int t = 0; t < 600; t += 20) {
        if (proc_read(pid, st_va, &st, 4) != 0) { snprintf(msg, msg_sz, "ERR: failed reading slot state"); return -1; }
        if (st != G6_SLOT_PENDING_INIT && st != G6_SLOT_INITIALIZING && st != G6_SLOT_STOPPING)
            return unload_slot(pid, base, slot_idx, msg, msg_sz);
        usleep(20000);
    }
    snprintf(msg, msg_sz, "ERR: slot %u is busy (script thread not ticking); push again later", slot_idx);
    return -1;
}

static int range_ok(uint64_t off, uint64_t len, uint64_t total) {
    return off <= total && len <= total - off;
}

static int load_plugin_into_slot(pid_t pid, uint64_t base, uint32_t slot_idx, uint32_t old_idx,
                                 const char *slug, const uint8_t *elf, size_t elf_len,
                                 int start_enabled, char *msg, size_t msg_sz) {
    if (elf_len < sizeof(Elf64_Ehdr)) { snprintf(msg, msg_sz, "ERR: truncated ELF"); return -1; }
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)elf;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 ||
        eh->e_ident[EI_CLASS] != ELFCLASS64 || eh->e_ident[EI_DATA] != ELFDATA2LSB ||
        eh->e_ident[EI_VERSION] != EV_CURRENT ||
        eh->e_type != ET_REL || eh->e_machine != EM_X86_64) {
        snprintf(msg, msg_sz, "ERR: '%s' is not a little-endian x86-64 ET_REL .g6mod ELF", slug);
        return -1;
    }
    if (eh->e_shentsize != sizeof(Elf64_Shdr) || (eh->e_shoff & 7u) != 0 ||
        !range_ok(eh->e_shoff, (uint64_t)eh->e_shnum * sizeof(Elf64_Shdr), elf_len)) {
        snprintf(msg, msg_sz, "ERR: corrupt section table");
        return -1;
    }

    const Elf64_Shdr *shdrs = (const Elf64_Shdr *)(elf + eh->e_shoff);
    const Elf64_Shdr *sym_sh = NULL;
    uint32_t symtab_idx = 0;
    for (uint16_t i = 0; i < eh->e_shnum; ++i) {
        if (shdrs[i].sh_flags & SHF_TLS) { snprintf(msg, msg_sz, "ERR: TLS section %u is not supported", i); return -1; }
        if (shdrs[i].sh_type == SHT_REL && shdrs[i].sh_info < eh->e_shnum &&
            (shdrs[shdrs[i].sh_info].sh_flags & SHF_ALLOC)) {
            snprintf(msg, msg_sz, "ERR: SHT_REL section %u is not supported (RELA only)", i);
            return -1;
        }
        if (!sym_sh && shdrs[i].sh_type == SHT_SYMTAB) { sym_sh = &shdrs[i]; symtab_idx = i; }
    }
    if (!sym_sh || sym_sh->sh_link >= eh->e_shnum) {
        snprintf(msg, msg_sz, "ERR: missing .symtab");
        return -1;
    }
    const Elf64_Shdr *str_sh = &shdrs[sym_sh->sh_link];
    if (sym_sh->sh_entsize != sizeof(Elf64_Sym) || (sym_sh->sh_size % sizeof(Elf64_Sym)) != 0 ||
        (sym_sh->sh_offset & 7u) != 0 ||
        !range_ok(sym_sh->sh_offset, sym_sh->sh_size, elf_len) ||
        str_sh->sh_type != SHT_STRTAB || str_sh->sh_size == 0 ||
        !range_ok(str_sh->sh_offset, str_sh->sh_size, elf_len) ||
        elf[str_sh->sh_offset + str_sh->sh_size - 1u] != 0) {
        snprintf(msg, msg_sz, "ERR: corrupt symbol table");
        return -1;
    }
    const Elf64_Sym *syms = (const Elf64_Sym *)(elf + sym_sh->sh_offset);
    size_t nsyms = sym_sh->sh_size / sizeof(Elf64_Sym);
    const char *strtab = (const char *)(elf + str_sh->sh_offset);
    for (size_t i = 0; i < nsyms; ++i) {
        if (syms[i].st_name >= str_sh->sh_size) { snprintf(msg, msg_sz, "ERR: corrupt symbol name"); return -1; }
        uint16_t sx = syms[i].st_shndx;
        if (sx != SHN_UNDEF && sx < SHN_LORESERVE && sx < eh->e_shnum && syms[i].st_value > shdrs[sx].sh_size) {
            snprintf(msg, msg_sz, "ERR: symbol '%s' lies outside its section", strtab + syms[i].st_name);
            return -1;
        }
    }

    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) != 0 || !hub.arena_ready) {
        snprintf(msg, msg_sz, "ERR: hub not ready");
        return -1;
    }

    const g6_slot_mem_t *mem = &G6_SLOT_MEM[slot_idx];
    uint64_t sec_va[256] = {0};
    uint32_t sec_off[256] = {0};
    uint8_t  sec_is_exec[256] = {0};
    if (eh->e_shnum > 256) { snprintf(msg, msg_sz, "ERR: too many sections"); return -1; }

    size_t code_cur = 0, bss_cur = 0;
    for (uint16_t i = 0; i < eh->e_shnum; ++i) {
        const Elf64_Shdr *s = &shdrs[i];
        if (!(s->sh_flags & SHF_ALLOC) || s->sh_size == 0) continue;
        size_t al = (s->sh_addralign > 0) ? (size_t)s->sh_addralign : 1u;
        if ((al & (al - 1u)) != 0 || al > 0x4000u) { snprintf(msg, msg_sz, "ERR: bad section alignment"); return -1; }
        if (s->sh_flags & SHF_EXECINSTR) {
            code_cur = align_up(mem->code_rva + code_cur, al) - mem->code_rva;
            if (!range_ok(code_cur, s->sh_size, mem->code_size)) {
                snprintf(msg, msg_sz, "ERR: '%s' .text (%zu B) exceeds slot %u budget (%u B)",
                         slug, code_cur + (size_t)s->sh_size, slot_idx, mem->code_size);
                return -1;
            }
            sec_off[i] = (uint32_t)code_cur;
            sec_va[i]  = base + mem->code_rva + code_cur;
            sec_is_exec[i] = 1u;
            code_cur += (size_t)s->sh_size;
        } else {
            bss_cur = align_up(bss_cur, al);
            if (!range_ok(bss_cur, s->sh_size, mem->bss_size)) {
                snprintf(msg, msg_sz, "ERR: '%s' RW data (%zu B) exceeds slot %u budget (%u B)",
                         slug, bss_cur + (size_t)s->sh_size, slot_idx, mem->bss_size);
                return -1;
            }
            sec_off[i] = (uint32_t)bss_cur;
            sec_va[i]  = base + mem->bss_rva + bss_cur;
            sec_is_exec[i] = 0u;
            bss_cur += (size_t)s->sh_size;
        }
    }

    uint8_t *code_buf = (uint8_t *)calloc(1, code_cur ? code_cur : 1);
    uint8_t *bss_buf  = (uint8_t *)calloc(1, mem->bss_size);
    if (!code_buf || !bss_buf) { free(code_buf); free(bss_buf); snprintf(msg, msg_sz, "ERR: OOM"); return -1; }

    for (uint16_t i = 0; i < eh->e_shnum; ++i) {
        const Elf64_Shdr *s = &shdrs[i];
        if (!(s->sh_flags & SHF_ALLOC) || s->sh_size == 0 || s->sh_type == SHT_NOBITS) continue;
        if (!range_ok(s->sh_offset, s->sh_size, elf_len)) {
            free(code_buf); free(bss_buf);
            snprintf(msg, msg_sz, "ERR: section %u out of bounds", i);
            return -1;
        }
        memcpy((sec_is_exec[i] ? code_buf : bss_buf) + sec_off[i], elf + s->sh_offset, (size_t)s->sh_size);
    }

    size_t got_cur = align_up(bss_cur, 8u);
    uint64_t desc_va = 0;
    size_t desc_bss_off = 0;
    int desc_has_summary = 0;

    for (size_t i = 0; i < nsyms; ++i) {
        const char *nm = strtab + syms[i].st_name;
        if (strcmp(nm, "g6mod_desc") == 0 && syms[i].st_shndx != SHN_UNDEF && syms[i].st_shndx < eh->e_shnum) {
            if (sec_is_exec[syms[i].st_shndx]) {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: g6mod_desc must live in RW data/rodata, not .text");
                return -1;
            }
            const Elf64_Shdr *ds = &shdrs[syms[i].st_shndx];
            if (sec_va[syms[i].st_shndx] == 0 ||
                (syms[i].st_size > 0 && syms[i].st_size < G6MOD_DESC_MIN_SIZE) ||
                !range_ok(syms[i].st_value, G6MOD_DESC_MIN_SIZE, ds->sh_size) ||
                ((sec_off[syms[i].st_shndx] + syms[i].st_value) & 7u) != 0) {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: g6mod_desc out of bounds");
                return -1;
            }
            desc_bss_off = sec_off[syms[i].st_shndx] + (size_t)syms[i].st_value;
            desc_va = sec_va[syms[i].st_shndx] + syms[i].st_value;
            desc_has_summary = (syms[i].st_size >= sizeof(g6mod_desc_t) &&
                                range_ok(syms[i].st_value, sizeof(g6mod_desc_t), ds->sh_size)) ? 1 : 0;
            break;
        }
    }
    if (desc_va == 0) {
        free(code_buf); free(bss_buf);
        snprintf(msg, msg_sz, "ERR: '%s' does not export g6mod_desc (use G6MOD_DEFINE)", slug);
        return -1;
    }

    for (uint16_t i = 0; i < eh->e_shnum; ++i) {
        const Elf64_Shdr *rs = &shdrs[i];
        if (rs->sh_type != SHT_RELA) continue;
        uint32_t t_idx = rs->sh_info;
        if (t_idx >= eh->e_shnum || !(shdrs[t_idx].sh_flags & SHF_ALLOC) || shdrs[t_idx].sh_size == 0) continue;

        uint8_t *t_buf = (sec_is_exec[t_idx] ? code_buf : bss_buf) + sec_off[t_idx];
        uint64_t t_va  = sec_va[t_idx];
        if (rs->sh_link != symtab_idx || rs->sh_entsize != sizeof(Elf64_Rela) ||
            (rs->sh_size % sizeof(Elf64_Rela)) != 0 || (rs->sh_offset & 7u) != 0 ||
            !range_ok(rs->sh_offset, rs->sh_size, elf_len)) {
            free(code_buf); free(bss_buf);
            snprintf(msg, msg_sz, "ERR: corrupt relocation section %u", i);
            return -1;
        }
        const Elf64_Rela *relas = (const Elf64_Rela *)(elf + rs->sh_offset);
        size_t nrel = rs->sh_size / sizeof(Elf64_Rela);

        for (size_t r = 0; r < nrel; ++r) {
            uint32_t rtype = ELF64_R_TYPE(relas[r].r_info);
            uint32_t rsym  = ELF64_R_SYM(relas[r].r_info);
            if (rtype == R_X86_64_NONE) continue;
            if (rsym >= nsyms) {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: bad sym index %u", rsym);
                return -1;
            }
            const Elf64_Sym *sym = &syms[rsym];
            uint64_t S = 0;
            if (sym->st_shndx == SHN_UNDEF) {
                const char *nm = strtab + sym->st_name;
                if (strcmp(nm, "memcpy") == 0)       S = (uint64_t)(uintptr_t)hub.api.memcpy_fn;
                else if (strcmp(nm, "memset") == 0)  S = (uint64_t)(uintptr_t)hub.api.memset_fn;
                else if (strcmp(nm, "memmove") == 0) S = (uint64_t)(uintptr_t)hub.api.memmove_fn;
                else {
                    free(code_buf); free(bss_buf);
                    snprintf(msg, msg_sz, "ERR: undefined external symbol '%s' in '%s'", nm, slug);
                    return -1;
                }
            } else if (sym->st_shndx == SHN_ABS) {
                S = sym->st_value;
            } else if (sym->st_shndx < eh->e_shnum && sec_va[sym->st_shndx] != 0) {
                S = sec_va[sym->st_shndx] + sym->st_value;
            } else {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: unsupported st_shndx %u", sym->st_shndx);
                return -1;
            }

            uint64_t width = (rtype == R_X86_64_64 || rtype == R_X86_64_PC64) ? 8u : 4u;
            if (!range_ok(relas[r].r_offset, width, shdrs[t_idx].sh_size)) {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: relocation outside section %u", t_idx);
                return -1;
            }
            uint64_t A = (uint64_t)relas[r].r_addend;
            uint64_t P = t_va + relas[r].r_offset;
            uint8_t *patch = t_buf + relas[r].r_offset;

            if (rtype == R_X86_64_64) {
                uint64_t val = S + A;
                memcpy(patch, &val, 8);
            } else if (rtype == R_X86_64_PC32 || rtype == R_X86_64_PLT32) {
                int64_t diff = (int64_t)(S + A - P);
                if (diff < INT32_MIN || diff > INT32_MAX) {
                    free(code_buf); free(bss_buf);
                    snprintf(msg, msg_sz, "ERR: PC32 overflow");
                    return -1;
                }
                int32_t d32 = (int32_t)diff;
                memcpy(patch, &d32, 4);
            } else if (rtype == R_X86_64_PC64) {
                int64_t diff = (int64_t)(S + A - P);
                memcpy(patch, &diff, 8);
            } else if (rtype == R_X86_64_GOTPCREL || rtype == R_X86_64_GOTPCRELX || rtype == R_X86_64_REX_GOTPCRELX) {
                if (got_cur + 8u > mem->bss_size) {
                    free(code_buf); free(bss_buf);
                    snprintf(msg, msg_sz, "ERR: synthetic .got overflow in slot %u", slot_idx);
                    return -1;
                }
                uint64_t got_va = base + mem->bss_rva + got_cur;
                memcpy(bss_buf + got_cur, &S, 8);
                got_cur += 8u;
                int64_t diff = (int64_t)(got_va + A - P);
                if (diff < INT32_MIN || diff > INT32_MAX) {
                    free(code_buf); free(bss_buf);
                    snprintf(msg, msg_sz, "ERR: GOTPCREL overflow");
                    return -1;
                }
                int32_t d32 = (int32_t)diff;
                memcpy(patch, &d32, 4);
            } else {
                free(code_buf); free(bss_buf);
                snprintf(msg, msg_sz, "ERR: unsupported reloc type %u in '%s'", rtype, slug);
                return -1;
            }
        }
    }

    const g6mod_desc_t *desc_chk = (const g6mod_desc_t *)(bss_buf + desc_bss_off);
    if (desc_chk->magic != G6MOD_MAGIC || desc_chk->abi_version != G6MOD_ABI_VERSION) {
        snprintf(msg, msg_sz, "ERR: bad g6mod_desc magic=0x%x abi=%u", desc_chk->magic, desc_chk->abi_version);
        free(code_buf); free(bss_buf);
        return -1;
    }

    const uint64_t code_lo = base + mem->code_rva, rw_lo = base + mem->bss_rva;
    const uint64_t cbs[4] = {
        (uint64_t)(uintptr_t)desc_chk->on_init, (uint64_t)(uintptr_t)desc_chk->on_pad,
        (uint64_t)(uintptr_t)desc_chk->on_tick, (uint64_t)(uintptr_t)desc_chk->on_unload,
    };
    const uint64_t strs[4] = {
        (uint64_t)(uintptr_t)desc_chk->name, (uint64_t)(uintptr_t)desc_chk->version,
        (uint64_t)(uintptr_t)desc_chk->author,
        desc_has_summary ? (uint64_t)(uintptr_t)desc_chk->description : 0ULL,
    };
    const char *bad_ptr = NULL;
    for (int i = 0; i < 4; ++i) {
        if (cbs[i] != 0 && (cbs[i] < code_lo || cbs[i] - code_lo >= code_cur)) bad_ptr = "callback";
    }
    for (int i = 0; i < 4; ++i) {
        if (strs[i] != 0 && (strs[i] < rw_lo || strs[i] - rw_lo >= got_cur ||
                             !memchr(bss_buf + (strs[i] - rw_lo), 0, got_cur - (size_t)(strs[i] - rw_lo))))
            bad_ptr = "string";
    }
    if (bad_ptr) {
        snprintf(msg, msg_sz, "ERR: '%s' g6mod_desc has a %s pointer outside the plugin", slug, bad_ptr);
        free(code_buf); free(bss_buf);
        return -1;
    }

    /* Extract safe sidecar metadata strings BEFORE freeing bss_buf */
    g6_slot_meta_t nmeta;
    memset(&nmeta, 0, sizeof(nmeta));
    g6_slot_meta_t old_meta;
    memset(&old_meta, 0, sizeof(old_meta));
    (void)proc_read(pid, slot_meta_va(base, slot_idx), &old_meta, sizeof(old_meta));
    nmeta.generation = old_meta.generation + 1u;
    nmeta.desired_on = start_enabled ? 1u : 0u;
    nmeta.retiring   = 0u;
    snprintf(nmeta.name, sizeof(nmeta.name), "%s",
             strs[0] ? (const char *)(bss_buf + (strs[0] - rw_lo)) : slug);
    if (strs[1]) snprintf(nmeta.version, sizeof(nmeta.version), "%s", (const char *)(bss_buf + (strs[1] - rw_lo)));
    if (strs[2]) snprintf(nmeta.author,  sizeof(nmeta.author),  "%s", (const char *)(bss_buf + (strs[2] - rw_lo)));
    if (strs[3]) snprintf(nmeta.desc,    sizeof(nmeta.desc),    "%s", (const char *)(bss_buf + (strs[3] - rw_lo)));

    if (quiesce_slot(pid, base, slot_idx, msg, msg_sz) != 0 ||
        (old_idx != slot_idx && quiesce_slot(pid, base, old_idx, msg, msg_sz) != 0)) {
        free(code_buf); free(bss_buf);
        return -1;
    }

    int w_rw = proc_write_rw(pid, base + mem->bss_rva, bss_buf, got_cur ? got_cur : 1);
    int w_ex = (w_rw == 0 && code_cur > 0) ? proc_write_exec(pid, base + mem->code_rva, code_buf, code_cur) : w_rw;
    free(code_buf);
    free(bss_buf);
    if (w_rw != 0 || w_ex != 0) {
        snprintf(msg, msg_sz, "ERR: failed writing slot %u memory (rw=%d ex=%d)", slot_idx, w_rw, w_ex);
        return -1;
    }

    /* Publish safe Settings sidecar metadata BEFORE arming slot state */
    if (proc_write_rw(pid, slot_meta_va(base, slot_idx), &nmeta, sizeof(nmeta)) != 0) {
        snprintf(msg, msg_sz, "ERR: failed writing slot %u Settings metadata", slot_idx);
        return -1;
    }

    g6_slot_t nslot;
    memset(&nslot, 0, sizeof(nslot));
    nslot.state     = G6_SLOT_UNLOADED;
    nslot.init_rc   = G6_INIT_NOT_RUN;
    nslot.code_rva  = mem->code_rva;
    nslot.code_size = (uint32_t)code_cur;
    nslot.bss_rva   = mem->bss_rva;
    nslot.bss_size  = (uint32_t)got_cur;
    nslot.fnv_hash  = fnv1a_32(elf, elf_len);
    nslot.desc      = (const g6mod_desc_t *)(uintptr_t)desc_va;
    snprintf(nslot.slug, sizeof(nslot.slug), "%s", slug);

    uint64_t slot_va = base + G6_HUB_BSS_RVA +
                       __builtin_offsetof(g6_hub_state_t, slots) +
                       (uint64_t)slot_idx * sizeof(g6_slot_t);
    uint32_t target_st = start_enabled ? G6_SLOT_PENDING_INIT : G6_SLOT_DISABLED;
    if (proc_write_rw(pid, slot_va, &nslot, sizeof(nslot)) != 0 ||
        proc_write_rw(pid, slot_va + __builtin_offsetof(g6_slot_t, state), &target_st, 4) != 0) {
        snprintf(msg, msg_sz, "ERR: failed arming slot %u", slot_idx);
        return -1;
    }

    if (!start_enabled) {
        snprintf(msg, msg_sz, "OK: loaded '%s' OFF in slot %u (.text=%zu/%u B, rw=%zu/%u B)",
                 slug, slot_idx, code_cur, mem->code_size, got_cur, mem->bss_size);
        return 0;
    }

    for (int t = 0; t < 600; t += 20) {
        usleep(20000);
        g6_slot_t live_sl;
        if (proc_read(pid, slot_va, &live_sl, sizeof(live_sl)) == 0) {
            if (live_sl.state == G6_SLOT_ACTIVE) {
                snprintf(msg, msg_sz, "OK: loaded '%s' in slot %u (.text=%zu/%u B, rw=%zu/%u B)",
                         slug, slot_idx, code_cur, mem->code_size, got_cur, mem->bss_size);
                return 0;
            }
            if (live_sl.state == G6_SLOT_FAILED) {
                snprintf(msg, msg_sz, "ERR: '%s' on_init() returned %d", slug, live_sl.init_rc);
                return -1;
            }
            if (live_sl.state == G6_SLOT_DISABLED) {
                snprintf(msg, msg_sz, "WARN: '%s' is in slot %u but was turned OFF in-game", slug, slot_idx);
                return 1;
            }
        }
    }
    snprintf(msg, msg_sz, "WARN: '%s' staged in slot %u (pending init, script thread not ticking)", slug, slot_idx);
    return 1;
}

static int find_or_alloc_slot(pid_t pid, uint64_t base, const char *slug, size_t need_code,
                              uint32_t *out_idx, uint32_t *old_idx) {
    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) != 0) return -1;
    uint32_t live = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < G6_MAX_SLOTS && live == 0xFFFFFFFFu; ++i) {
        if (hub.slots[i].state != G6_SLOT_EMPTY && hub.slots[i].state != G6_SLOT_UNLOADED &&
            strcmp(hub.slots[i].slug, slug) == 0) live = i;
    }
    if (live != 0xFFFFFFFFu && G6_SLOT_MEM[live].code_size >= need_code) {
        *out_idx = *old_idx = live;
        return 0;
    }
    uint32_t best = 0xFFFFFFFFu, best_sz = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
        if ((hub.slots[i].state == G6_SLOT_EMPTY || hub.slots[i].state == G6_SLOT_UNLOADED) &&
            G6_SLOT_MEM[i].code_size >= need_code && G6_SLOT_MEM[i].code_size < best_sz) {
            best = i;
            best_sz = G6_SLOT_MEM[i].code_size;
        }
    }
    if (best == 0xFFFFFFFFu) return -1;
    *out_idx = best;
    *old_idx = (live != 0xFFFFFFFFu) ? live : best;
    return 0;
}

static size_t g6mod_code_size(const uint8_t *elf, size_t elf_len) {
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)elf;
    if (elf_len < sizeof(*eh) || eh->e_shentsize != sizeof(Elf64_Shdr) || (eh->e_shoff & 7u) != 0 ||
        !range_ok(eh->e_shoff, (uint64_t)eh->e_shnum * sizeof(Elf64_Shdr), elf_len)) return 0;
    const Elf64_Shdr *s = (const Elf64_Shdr *)(elf + eh->e_shoff);
    size_t cur = 0;
    for (uint16_t i = 0; i < eh->e_shnum; ++i) {
        size_t al = (size_t)s[i].sh_addralign;
        if (!(s[i].sh_flags & SHF_ALLOC) || !(s[i].sh_flags & SHF_EXECINSTR)) continue;
        if ((al & (al - 1u)) != 0 || al > 0x4000u || s[i].sh_size > 0x10000u) return 0;
        cur = align_up(cur, al) + (al > 16u ? al : 0u) + (size_t)s[i].sh_size;
    }
    return cur;
}

static int place_plugin(pid_t pid, uint64_t base, const char *slug, const uint8_t *elf, size_t elf_len,
                        int start_enabled, char *msg, size_t msg_sz) {
    size_t need = g6mod_code_size(elf, elf_len);
    uint32_t idx = 0, old = 0;
    if (find_or_alloc_slot(pid, base, slug, need, &idx, &old) != 0) {
        snprintf(msg, msg_sz, "ERR: no free slot for '%s' (%zu B of code)", slug, need);
        return -1;
    }
    return load_plugin_into_slot(pid, base, idx, old, slug, elf, elf_len, start_enabled, msg, msg_sz);
}

/* ==================== Drop-In Directory Scanner (.g6mod + .g6patch) ==================== */

static int read_file_full(int fd, void *dst, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    size_t got = 0;
    while (got < n) {
        ssize_t r = read(fd, p + got, n - got);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return -1;
        got += (size_t)r;
    }
    return 0;
}

static int cmp_str_ptr(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int g_scan_failed, g_scan_pending, g_scan_patches;
static char g_scan_bad[32];

static void scan_fail(const char *slug) {
    if (g_scan_failed++ == 0) snprintf(g_scan_bad, sizeof(g_scan_bad), "%s", slug);
}

static int scan_and_load_dir(pid_t pid, uint64_t base, const char *dir_path) {
    DIR *d = opendir(dir_path);
    if (!d) return 0;

    char *mod_names[64], *patch_names[32];
    int n_mod = 0, n_patch = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        const char *nm = ent->d_name;
        if (nm[0] == '.' || nm[0] == '_') continue;
        size_t len = strlen(nm);
        if (len > 6 && strcmp(nm + len - 6, ".g6mod") == 0 && n_mod < 64) {
            mod_names[n_mod] = strdup(nm);
            if (mod_names[n_mod]) n_mod++;
            else scan_fail(nm);
        } else if (len > 8 && strcmp(nm + len - 8, ".g6patch") == 0 && n_patch < 32) {
            patch_names[n_patch] = strdup(nm);
            if (patch_names[n_patch]) n_patch++;
            else scan_fail(nm);
        }
    }
    closedir(d);
    if (n_mod > 1) qsort(mod_names, (size_t)n_mod, sizeof(char *), cmp_str_ptr);
    if (n_patch > 1) qsort(patch_names, (size_t)n_patch, sizeof(char *), cmp_str_ptr);

    int loaded = 0;
    for (int i = 0; i < n_mod; ++i) {
        char path[256], slug[32] = {0};
        snprintf(path, sizeof(path), "%s/%s", dir_path, mod_names[i]);
        size_t stem_len = strlen(mod_names[i]) - 6;
        if (stem_len >= sizeof(slug)) {
            printf("[gta6-modloader] ERR: '%s' skipped, name too long\n", mod_names[i]);
            scan_fail(mod_names[i]);
            free(mod_names[i]);
            continue;
        }
        memcpy(slug, mod_names[i], stem_len);

        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= 256 * 1024) {
                uint8_t *buf = (uint8_t *)malloc((size_t)st.st_size);
                if (buf && read_file_full(fd, buf, (size_t)st.st_size) == 0) {
                    uint32_t h = fnv1a_32(buf, (size_t)st.st_size);
                    g6_hub_state_t hub;
                    int unchanged = 0;
                    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0) {
                        for (uint32_t k = 0; k < G6_MAX_SLOTS; ++k)
                            if ((hub.slots[k].state == G6_SLOT_ACTIVE || hub.slots[k].state == G6_SLOT_DISABLED) &&
                                strcmp(hub.slots[k].slug, slug) == 0 &&
                                hub.slots[k].fnv_hash == h) unchanged = 1;
                    }
                    if (unchanged) {
                        printf("[gta6-modloader] '%s' unchanged -> keeping state\n", slug);
                        loaded++;
                    } else {
                        int want_on = config_lookup_enabled("plugin", slug, 0);
                        char msg[192] = {0};
                        int rc = place_plugin(pid, base, slug, buf, (size_t)st.st_size, want_on, msg, sizeof(msg));
                        if (rc == 0) loaded++;
                        else if (rc > 0) g_scan_pending++;
                        else scan_fail(slug);
                        printf("[gta6-modloader] %s\n", msg);
                    }
                } else {
                    printf("[gta6-modloader] ERR: failed reading '%s'\n", path);
                    scan_fail(slug);
                }
                free(buf);
            } else {
                printf("[gta6-modloader] ERR: '%s' empty or >256 KiB\n", path);
                scan_fail(slug);
            }
            close(fd);
        } else {
            printf("[gta6-modloader] ERR: cannot open '%s' (errno=%d)\n", path, errno);
            scan_fail(slug);
        }
        free(mod_names[i]);
    }

    for (int i = 0; i < n_patch; ++i) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", dir_path, patch_names[i]);
        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= (off_t)G6_PATCH_MAX_FILE) {
                char *buf = (char *)malloc((size_t)st.st_size + 1u);
                if (buf && read_file_full(fd, buf, (size_t)st.st_size) == 0) {
                    buf[st.st_size] = '\0';
                    char msg[192] = {0};
                    if (install_g6patch_buf(pid, base, buf, (size_t)st.st_size, 0, msg, sizeof(msg)) == 0) {
                        g_scan_patches++;
                    } else {
                        scan_fail(patch_names[i]);
                    }
                    printf("[gta6-modloader] %s\n", msg);
                }
                free(buf);
            } else {
                printf("[gta6-modloader] ERR: '%s' empty or >64 KiB\n", path);
                scan_fail(patch_names[i]);
            }
            close(fd);
        }
        free(patch_names[i]);
    }

    return loaded;
}

#ifdef G6_DAEMON_MODE
static uint32_t g_peers[8];
static int g_n_peers;
static int g_peers_file_present = 1;

static void load_daemon_peers(void) {
    char buf[4096] = {0};
    g_n_peers = 0;
    g_peers_file_present = 1;
    int fd = open(G6_PEER_FILE, O_RDONLY);
    if (fd < 0) {
        g_peers_file_present = (errno != ENOENT);
        return;
    }
    ssize_t len = read(fd, buf, sizeof(buf) - 1u);
    close(fd);
    if (len > 0 && (size_t)len < sizeof(buf) - 1u) {
        buf[len] = '\0';
        char *p = buf;
        while (*p && g_n_peers < 8) {
            char *nl = strchr(p, '\n');
            if (nl) *nl = '\0';
            /* Strip comments starting at '#' before parsing IPv4 peer entries */
            char *comment = strchr(p, '#');
            if (comment) *comment = '\0';
            char *save = NULL;
            for (char *t = strtok_r(p, " \t\r", &save); t && g_n_peers < 8; t = strtok_r(NULL, " \t\r", &save)) {
                struct in_addr a;
                if (inet_pton(AF_INET, t, &a) == 1) g_peers[g_n_peers++] = a.s_addr;
            }
            if (!nl) break;
            p = nl + 1;
        }
    }
}
#endif

/* ==================== Drop-In .g6s Script Compiler & Mailbox Delivery ==================== */

static uint32_t g_next_script_slot = 0u;

static int find_script_vm_mailbox(pid_t pid, uint64_t base, uint64_t *out_mbox_va) {
    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) != 0) return -1;
    static const uint32_t SIG[4] = {
        G6S_MBOX_MAGIC0, G6S_MBOX_MAGIC1, G6S_MBOX_MAGIC2, G6S_MBOX_MAGIC3
    };
    uint8_t slice[G6_PLUGIN_SLOT_BSS_SIZE];
    for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
        if (hub.slots[i].state != G6_SLOT_ACTIVE && hub.slots[i].state != G6_SLOT_PENDING_INIT) continue;
        if (strstr(hub.slots[i].slug, "script_vm") == NULL) continue;
        uint64_t bss_va = base + G6_SLOT_MEM[i].bss_rva;
        if (proc_read(pid, bss_va, slice, sizeof(slice)) != 0) continue;
        for (size_t off = 0; off + sizeof(g6s_mailbox_t) <= sizeof(slice); off += 4u) {
            if (memcmp(slice + off, SIG, sizeof(SIG)) == 0) {
                *out_mbox_va = bss_va + off;
                return 0;
            }
        }
    }
    return -1;
}

static int install_g6s_buf(pid_t pid, uint64_t base, const char *src, size_t src_len,
                           char *msg, size_t msg_sz) {
    g6s_compiled_t comp;
    if (g6s_compile_text(src, src_len, &comp, msg, msg_sz) != 0) return -1;

    uint64_t mbox_va = 0;
    if (find_script_vm_mailbox(pid, base, &mbox_va) != 0) {
        snprintf(msg, msg_sz, "ERR: vice_script_vm.g6mod is not loaded (push vice_script_vm first)");
        return -1;
    }

    g6s_mailbox_t mb;
    memset(&mb, 0, sizeof(mb));
    int idle = 0;
    for (int t = 0; t < 35; ++t) {
        if (proc_read(pid, mbox_va, &mb, sizeof(mb)) != 0) {
            snprintf(msg, msg_sz, "ERR: failed reading script VM mailbox");
            return -1;
        }
        if (mb.seq == mb.ack_seq) { idle = 1; break; }
        usleep(15000);
    }
    if (!idle) {
        snprintf(msg, msg_sz, "ERR: script VM mailbox busy (previous script still pending)");
        return -1;
    }

    /* Prefer an unoccupied script slot before wrapping round-robin */
    uint32_t slot = G6S_MAX_SCRIPTS;
    for (uint32_t i = 0u; i < G6S_MAX_SCRIPTS; ++i) {
        if ((mb.loaded_mask & (1u << i)) == 0u) { slot = i; break; }
    }
    if (slot >= G6S_MAX_SCRIPTS) {
        slot = g_next_script_slot % G6S_MAX_SCRIPTS;
        g_next_script_slot++;
    }
    uint32_t next_seq = mb.seq + 1u;
    if (next_seq == 0u) next_seq = 1u;

    uint32_t cmd_pair[2] = { 1u /* LOAD_SLOT */, slot };
    char sname[32] = {0};
    snprintf(sname, sizeof(sname), "%s", comp.name);

    /* Write cmd/target_slot and staging fields WITHOUT clobbering VM-owned loaded_mask/running_mask,
     * then bump seq LAST so script thread observes a complete transaction! */
    if (proc_write_rw(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, cmd), cmd_pair, sizeof(cmd_pair)) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, staging_name), sname, sizeof(sname)) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, staging_bytes), &comp.total_bytes, 4u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, staging), comp.bytes, comp.total_bytes) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, seq), &next_seq, 4u) != 0) {
        snprintf(msg, msg_sz, "ERR: failed writing script VM mailbox");
        return -1;
    }

    for (int t = 0; t < 40; ++t) {
        uint32_t ack = 0, st = 0;
        if (proc_read(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, ack_seq), &ack, 4u) == 0 && ack == next_seq) {
            (void)proc_read(pid, mbox_va + __builtin_offsetof(g6s_mailbox_t, last_status), &st, 4u);
            if (st == 0u) {
                snprintf(msg, msg_sz, "OK: script '%s' loaded in VM slot %u (%u B bytecode)",
                         comp.name, slot, comp.total_bytes);
                return 0;
            }
            snprintf(msg, msg_sz, "ERR: script VM rejected '%s' (code=%u)", comp.name, st);
            return -1;
        }
        usleep(15000);
    }
    snprintf(msg, msg_sz, "WARN: script '%s' staged in VM slot %u (will commit on next script tick)", comp.name, slot);
    return 0;
}

static void scan_and_load_scripts_dir(pid_t pid, uint64_t base, const char *dir_path) {
    DIR *d = opendir(dir_path);
    if (!d) return;
    char *names[G6S_MAX_SCRIPTS];
    int n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < (int)G6S_MAX_SCRIPTS) {
        size_t len = strlen(de->d_name);
        if (len < 5 || de->d_name[0] == '.' || de->d_name[0] == '_') continue;
        if (strcmp(de->d_name + len - 4, ".g6s") != 0) continue;
        char *dup = strdup(de->d_name);
        if (dup) names[n++] = dup;
    }
    closedir(d);
    if (n > 1) qsort(names, (size_t)n, sizeof(names[0]), cmp_str_ptr);
    for (int i = 0; i < n; ++i) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", dir_path, names[i]);
        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= 32768) {
                char *buf = (char *)malloc((size_t)st.st_size + 1u);
                if (buf && read_file_full(fd, buf, (size_t)st.st_size) == 0) {
                    buf[st.st_size] = '\0';
                    char msg[192] = {0};
                    (void)install_g6s_buf(pid, base, buf, (size_t)st.st_size, msg, sizeof(msg));
                    printf("[gta6-modloader] %s\n", msg);
                }
                free(buf);
            }
            close(fd);
        }
        free(names[i]);
    }
}

/* ==================== Drop-In .g6mesh Custom 3D Model Importer Delivery ==================== */

static int find_mesh_importer_mailbox(pid_t pid, uint64_t base, uint64_t *out_mbox_va) {
    g6_hub_state_t hub;
    if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) != 0) return -1;
    static const uint32_t SIG[2] = { G6_MMBOX_MAGIC0, G6_MMBOX_MAGIC1 };
    uint8_t slice[G6_PLUGIN_SLOT_BSS_SIZE];
    for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
        /* ACTIVE only: a PENDING_INIT slot has not run mi_init yet, so its mailbox
         * would not be serviced (or could be re-initialised under us). */
        if (hub.slots[i].state != G6_SLOT_ACTIVE) continue;
        if (strstr(hub.slots[i].slug, "mesh") == NULL) continue;
        uint64_t bss_va = base + G6_SLOT_MEM[i].bss_rva;
        if (proc_read(pid, bss_va, slice, sizeof(slice)) != 0) continue;
        for (size_t off = 0; off + sizeof(g6_mesh_mailbox_t) <= sizeof(slice); off += 4u) {
            if (memcmp(slice + off, SIG, sizeof(SIG)) == 0) {
                *out_mbox_va = bss_va + off;
                return 0;
            }
        }
    }
    return -1;
}

/* Donor hash that never names a real swap: RESTORE with it only runs the importer's
 * mi_drop_staged() (releases staged VB/MSLT GPU buffers, clears pending_commit) without
 * reverting any live swap. Never 0 (0 = restore ALL). */
#define G6_MESH_DROP_STAGED_DONOR 0xD60FFD60FFD60FFDULL

/* Best-effort cancel of a staged (ALLOC'd but not committed) upload after a daemon-side failure. */
static void g6mesh_drop_staged(pid_t pid, uint64_t mbox_va) {
    uint64_t sentinel = G6_MESH_DROP_STAGED_DONOR;
    int32_t idle = G6_MMBOX_ST_IDLE;
    uint32_t cmd = G6_MMBOX_CMD_RESTORE;
    if (proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, hdr) +
                           __builtin_offsetof(g6_mesh_hdr_t, donor_hash), &sentinel, 8u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, status), &idle, 4u) != 0)
        return;
    (void)proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, cmd), &cmd, 4u);
}

/* Full read-back of an uploaded GPU buffer. Returns 0 on match, else -1 with *bad_off set
 * to the first mismatching byte offset (or the chunk start if the read itself failed). */
static int g6mesh_verify_upload(pid_t pid, uint64_t va, const uint8_t *want, size_t len,
                                size_t *bad_off, int *read_failed) {
    uint8_t tmp[4096];
    *read_failed = 0;
    for (size_t off = 0; off < len; ) {
        size_t chunk = len - off;
        if (chunk > sizeof(tmp)) chunk = sizeof(tmp);
        if (proc_read(pid, va + off, tmp, chunk) != 0) {
            *bad_off = off;
            *read_failed = 1;
            return -1;
        }
        if (memcmp(tmp, want + off, chunk) != 0) {
            size_t k = 0;
            while (k < chunk && tmp[k] == want[off + k]) ++k;
            *bad_off = off + k;
            return -1;
        }
        off += chunk;
    }
    return 0;
}

static int install_g6mesh_buf(pid_t pid, uint64_t base, const uint8_t *buf, size_t len,
                              char *msg, size_t msg_sz) {
    if (len < sizeof(g6_mesh_hdr_t)) {
        snprintf(msg, msg_sz, "ERR: truncated .g6mesh (%zu B)", len);
        return -1;
    }
    g6_mesh_hdr_t hdr;
    memcpy(&hdr, buf, sizeof(hdr));
    hdr.name[sizeof(hdr.name) - 1u] = '\0';
    if (g6_mesh_validate_hdr(&hdr) != 0) {
        snprintf(msg, msg_sz, "ERR: invalid .g6mesh header (magic=0x%08x v%u vb=%u mslt=%u)",
                 hdr.magic, hdr.version, hdr.vb_bytes, hdr.mslt_bytes);
        return -1;
    }
    if ((size_t)hdr.vb_bytes > len - sizeof(g6_mesh_hdr_t) ||
        (size_t)hdr.mslt_bytes > len - sizeof(g6_mesh_hdr_t) - (size_t)hdr.vb_bytes) {
        snprintf(msg, msg_sz, "ERR: .g6mesh size mismatch (vb=%u mslt=%u len=%zu)",
                 hdr.vb_bytes, hdr.mslt_bytes, len);
        return -1;
    }
    uint64_t mbox_va = 0;
    if (find_mesh_importer_mailbox(pid, base, &mbox_va) != 0) {
        snprintf(msg, msg_sz, "ERR: mesh_importer.g6mod is not loaded (push mesh_importer first)");
        return -1;
    }

    /* Step 1: Ask script thread to allocate unified PS5 GPU buffers for VB & MSLT */
    int32_t idle = G6_MMBOX_ST_IDLE;
    uint32_t cmd_alloc = G6_MMBOX_CMD_ALLOC;
    if (proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, hdr), &hdr, sizeof(hdr)) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, status), &idle, 4u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, cmd), &cmd_alloc, 4u) != 0) {
        snprintf(msg, msg_sz, "ERR: failed writing mesh mailbox (ALLOC)");
        return -1;
    }
    g6_mesh_mailbox_t mb;
    memset(&mb, 0, sizeof(mb));
    int got_alloc = 0;
    for (int t = 0; t < 80; ++t) {
        usleep(15000);
        if (proc_read(pid, mbox_va, &mb, sizeof(mb)) == 0 && mb.status != G6_MMBOX_ST_IDLE) {
            got_alloc = 1;
            break;
        }
    }
    if (!got_alloc || mb.status != G6_MMBOX_ST_READY_COPY ||
        !g6_pool_ptr_valid(mb.vb_gpu_ptr) || !g6_pool_ptr_valid(mb.mslt_gpu_ptr)) {
        /* READY_COPY with bogus pointers still holds staged buffers on the plugin side */
        if (got_alloc && mb.status == G6_MMBOX_ST_READY_COPY) g6mesh_drop_staged(pid, mbox_va);
        snprintf(msg, msg_sz, "ERR: PS5 GPU buffer alloc failed (status=%d)", got_alloc ? mb.status : -99);
        return -1;
    }

    /* Step 2: Copy VB and MSLT directly into GTA VI's unified PS5 GPU memory */
    const uint8_t *vb_src   = buf + sizeof(g6_mesh_hdr_t);
    const uint8_t *mslt_src = vb_src + hdr.vb_bytes;
    if (proc_write_rw(pid, mb.vb_gpu_ptr, vb_src, hdr.vb_bytes) != 0 ||
        proc_write_rw(pid, mb.mslt_gpu_ptr, mslt_src, hdr.mslt_bytes) != 0) {
        g6mesh_drop_staged(pid, mbox_va);
        snprintf(msg, msg_sz, "ERR: failed uploading VB/MSLT to PS5 GPU memory");
        return -1;
    }

    /* Step 2b: Verify every uploaded byte BEFORE arming COMMIT (never swap in a torn mesh) */
    {
        size_t bad_off = 0;
        int read_failed = 0;
        const char *which = "VB";
        int rc = g6mesh_verify_upload(pid, mb.vb_gpu_ptr, vb_src, hdr.vb_bytes, &bad_off, &read_failed);
        if (rc == 0) {
            which = "MSLT";
            rc = g6mesh_verify_upload(pid, mb.mslt_gpu_ptr, mslt_src, hdr.mslt_bytes, &bad_off, &read_failed);
        }
        if (rc != 0) {
            g6mesh_drop_staged(pid, mbox_va);
            snprintf(msg, msg_sz, "ERR: GPU upload read-back %s at %s off=0x%zx",
                     read_failed ? "failed" : "mismatch", which, bad_off);
            return -1;
        }
    }

    /* Step 3: Commit live swap on script thread. Wait 450*20ms = 9s, which exceeds
     * mesh_importer's 240-tick (8s @ 30Hz) donor-stream timeout, so the plugin always
     * reports DONE/ERR_DONOR before we give up. */
    uint32_t cmd_commit = G6_MMBOX_CMD_COMMIT;
    if (proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, status), &idle, 4u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, cmd), &cmd_commit, 4u) != 0) {
        g6mesh_drop_staged(pid, mbox_va);
        snprintf(msg, msg_sz, "ERR: failed arming mesh COMMIT");
        return -1;
    }
    for (int t = 0; t < 450; ++t) {
        usleep(20000);
        if (proc_read(pid, mbox_va, &mb, sizeof(mb)) == 0 &&
            mb.status != G6_MMBOX_ST_IDLE && mb.status != G6_MMBOX_ST_WAIT_MODEL) {
            if (mb.status == G6_MMBOX_ST_DONE) {
                snprintf(msg, msg_sz,
                         "OK: custom 3D model '%s' LIVE (%u verts, %u tris, %u meshlets -> donor 0x%016llx)",
                         hdr.name, hdr.num_verts, hdr.num_tris, hdr.num_meshlets,
                         (unsigned long long)hdr.donor_hash);
                return 0;
            }
            snprintf(msg, msg_sz, "ERR: mesh_importer rejected '%s' (status=%d)", hdr.name, mb.status);
            return -1;
        }
    }
    snprintf(msg, msg_sz, "WARN: '%s' timed out waiting for donor model to stream", hdr.name);
    return -1;
}

#ifdef G6_DAEMON_MODE
static int restore_g6mesh(pid_t pid, uint64_t base, uint64_t donor_hash, char *msg, size_t msg_sz) {
    uint64_t mbox_va = 0;
    if (find_mesh_importer_mailbox(pid, base, &mbox_va) != 0) {
        snprintf(msg, msg_sz, "ERR: mesh_importer.g6mod is not loaded");
        return -1;
    }
    int32_t idle = G6_MMBOX_ST_IDLE;
    uint32_t cmd = G6_MMBOX_CMD_RESTORE;
    if (proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, hdr) +
                           __builtin_offsetof(g6_mesh_hdr_t, donor_hash), &donor_hash, 8u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, status), &idle, 4u) != 0 ||
        proc_write_rw(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, cmd), &cmd, 4u) != 0) {
        snprintf(msg, msg_sz, "ERR: failed writing mesh restore command");
        return -1;
    }
    for (int t = 0; t < 60; ++t) {
        usleep(15000);
        int32_t st = 0;
        if (proc_read(pid, mbox_va + __builtin_offsetof(g6_mesh_mailbox_t, status), &st, 4u) == 0 &&
            st == G6_MMBOX_ST_DONE) {
            snprintf(msg, msg_sz, "OK: restored stock Rockstar 3D model(s)");
            return 0;
        }
    }
    snprintf(msg, msg_sz, "WARN: mesh restore queued for next script tick");
    return 0;
}
#endif

static void scan_and_load_meshes_dir(pid_t pid, uint64_t base, const char *dir_path) {
    DIR *d = opendir(dir_path);
    if (!d) return;
    char *names[4];
    int n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < 4) {
        size_t len = strlen(de->d_name);
        if (len < 8 || de->d_name[0] == '.' || de->d_name[0] == '_') continue;
        if (strcmp(de->d_name + len - 7, ".g6mesh") != 0) continue;
        char *dup = strdup(de->d_name);
        if (dup) names[n++] = dup;
    }
    closedir(d);
    if (n > 1) qsort(names, (size_t)n, sizeof(names[0]), cmp_str_ptr);
    for (int i = 0; i < n; ++i) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", dir_path, names[i]);
        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= 4 * 1024 * 1024) {
                uint8_t *buf = (uint8_t *)malloc((size_t)st.st_size);
                if (buf && read_file_full(fd, buf, (size_t)st.st_size) == 0) {
                    char msg[192] = {0};
                    (void)install_g6mesh_buf(pid, base, buf, (size_t)st.st_size, msg, sizeof(msg));
                    printf("[gta6-modloader] %s\n", msg);
                }
                free(buf);
            }
            close(fd);
        }
        free(names[i]);
    }
}

static int load_all_disk_mods(pid_t pid, uint64_t base) {
    pid_t self = getpid();
    intptr_t saved_root = kernel_get_proc_rootdir(self);
    intptr_t sys_root = kernel_get_root_vnode();
    if (saved_root == 0 || sys_root == 0 || kernel_set_proc_rootdir(self, sys_root) != 0) {
        printf("[gta6-modloader] ERROR: cannot switch to system root, disk mods skipped\n");
        return 0;
    }

    mkdir("/data/ML6", 0777);
    mkdir("/data/gta6_mods", 0777);
    load_config_ini_sysroot();
#ifdef G6_DAEMON_MODE
    load_daemon_peers();
#endif
    int total = 0;
    g_scan_failed = g_scan_pending = g_scan_patches = 0;
    total += scan_and_load_dir(pid, base, "/data/ML6");
    total += scan_and_load_dir(pid, base, "/mnt/usb0/ML6");
    total += scan_and_load_dir(pid, base, "/mnt/usb1/ML6");
    total += scan_and_load_dir(pid, base, "/data/gta6_mods");
    total += scan_and_load_dir(pid, base, "/mnt/usb0/gta6_mods");
    total += scan_and_load_dir(pid, base, "/mnt/usb1/gta6_mods");
    scan_and_load_scripts_dir(pid, base, "/data/ML6/scripts");
    scan_and_load_scripts_dir(pid, base, "/mnt/usb0/ML6/scripts");
    scan_and_load_scripts_dir(pid, base, "/mnt/usb1/ML6/scripts");
    scan_and_load_scripts_dir(pid, base, "/data/gta6_mods/scripts");
    scan_and_load_scripts_dir(pid, base, "/mnt/usb0/gta6_mods/scripts");
    scan_and_load_scripts_dir(pid, base, "/mnt/usb1/gta6_mods/scripts");
    scan_and_load_meshes_dir(pid, base, "/data/ML6/meshes");
    scan_and_load_meshes_dir(pid, base, "/mnt/usb0/ML6/meshes");
    scan_and_load_meshes_dir(pid, base, "/mnt/usb1/ML6/meshes");
    scan_and_load_meshes_dir(pid, base, "/data/gta6_mods/meshes");
    scan_and_load_meshes_dir(pid, base, "/mnt/usb0/gta6_mods/meshes");
    scan_and_load_meshes_dir(pid, base, "/mnt/usb1/gta6_mods/meshes");

    if (kernel_set_proc_rootdir(self, saved_root) != 0)
        printf("[gta6-modloader] ERROR: failed restoring root directory\n");
    return total;
}

#ifdef G6_DAEMON_MODE
/* ==================== Persistent LAN Hot-Reload & Settings Bridge Daemon (TCP:9096) ==================== */

static int read_exact(int fd, void *dst, size_t n, time_t deadline) {
    uint8_t *p = (uint8_t *)dst;
    size_t got = 0;
    while (got < n) {
        ssize_t r = recv(fd, p + got, n - got, 0);
        if (r <= 0 || time(NULL) > deadline) return -1;
        got += (size_t)r;
    }
    return 0;
}

static int send_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t w = send(fd, p, len, MSG_NOSIGNAL);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return -1;
        p += (size_t)w;
        len -= (size_t)w;
    }
    return 0;
}

static int is_private_lan_ip(uint32_t net_ip) {
    uint32_t h = ntohl(net_ip);
    uint8_t a = (uint8_t)(h >> 24), b = (uint8_t)(h >> 16);
    if (a == 10u || a == 127u) return 1;
    if (a == 192u && b == 168u) return 1;
    if (a == 172u && b >= 16u && b <= 31u) return 1;
    return 0;
}

static void run_lan_daemon(pid_t pid, uint64_t base) {
    if (g_n_peers == 0 && g_peers_file_present) {
        printf("[gta6-modloader] ERROR: %s exists (or unreadable) with no valid IPv4 peer; daemon not started.\n",
               G6_PEER_FILE);
        return;
    } else if (g_n_peers == 0) {
        printf("[gta6-modloader] SECURITY WARNING: %s not found. ANY device on private LAN (RFC1918) can reach TCP:%d.\n",
               G6_PEER_FILE, G6_DAEMON_PORT);
    } else {
        printf("[gta6-modloader] Restricting TCP:%d to %d peer(s) from %s\n", G6_DAEMON_PORT, g_n_peers, G6_PEER_FILE);
    }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { printf("[gta6-modloader] ERROR: socket() failed\n"); return; }
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(G6_DAEMON_PORT);
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(srv, 4) != 0) {
        printf("[gta6-modloader] ERROR: bind/listen TCP:%d failed\n", G6_DAEMON_PORT);
        close(srv);
        return;
    }
    printf("[gta6-modloader] LAN Hot-Reload + Settings Bridge Daemon listening on TCP:%d\n", G6_DAEMON_PORT);

    for (;;) {
        /* Poll Shared Settings Bridge & config persistence every ~200ms while waiting for LAN clients */
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(srv, &rfds);
        struct timeval tv = { .tv_sec = 0, .tv_usec = 200000 };
        int sel = select(srv + 1, &rfds, NULL, NULL, &tv);
        if (sel < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (sel == 0) {
            if (kill(pid, 0) != 0 && errno == ESRCH) {
                printf("[gta6-modloader] GTA VI exited; stopping daemon.\n");
                break;
            }
            daemon_poll_settings_bridge(pid, base);
            continue;
        }

        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        memset(&peer, 0, sizeof(peer));
        int cli = accept(srv, (struct sockaddr *)&peer, &peer_len);
        if (cli < 0) {
            if (errno == EINTR || errno == ECONNABORTED) continue;
            break;
        }
        struct timeval tmo = { .tv_sec = 5, .tv_usec = 0 };
        setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tmo, sizeof(tmo));
        setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, &tmo, sizeof(tmo));
        time_t deadline = time(NULL) + 20;

        int allowed = 0;
        if (g_n_peers > 0) {
            for (int i = 0; i < g_n_peers; ++i) if (g_peers[i] == peer.sin_addr.s_addr) allowed = 1;
        } else if (g_peers_file_present) {
            close(cli);
            break;
        } else {
            allowed = is_private_lan_ip(peer.sin_addr.s_addr);
        }
        if (!allowed) {
            printf("[gta6-modloader] refused peer (check %s)\n", G6_PEER_FILE);
            close(cli);
            continue;
        }

        uint8_t hdr[16];
        char resp[2048] = {0};
        if (read_exact(cli, hdr, 16, deadline) == 0 && memcmp(hdr, "G6LP", 4) == 0) {
            uint8_t cmd = hdr[4];
            uint32_t name_len = 0, pay_len = 0;
            memcpy(&name_len, hdr + 8, 4);
            memcpy(&pay_len,  hdr + 12, 4);
            char slug[sizeof(((g6_slot_t *)0)->slug)] = {0};
            uint64_t cur_base = 0;
            pid_t cur_pid = find_gtavi_pid(&cur_base);

            if (cmd != 6 && (cur_pid != pid || cur_base != base)) {
                snprintf(resp, sizeof(resp), "ERR: GTA VI exited or restarted; send the daemon ELF again\n");
                (void)send_all(cli, resp, strlen(resp));
                close(cli);
                if (cur_pid >= 0 || (kill(pid, 0) != 0 && errno == ESRCH)) break;
                continue;
            } else if (name_len >= sizeof(slug)) {
                snprintf(resp, sizeof(resp), "ERR: name too long (max %zu bytes)\n", sizeof(slug) - 1u);
            } else if (pay_len > ((cmd == 12) ? (4u * 1024u * 1024u) : (256u * 1024u))) {
                snprintf(resp, sizeof(resp), "ERR: payload too large\n");
            } else if (name_len > 0 && (read_exact(cli, slug, name_len, deadline) != 0 || strlen(slug) != name_len)) {
                snprintf(resp, sizeof(resp), "ERR: bad name\n");
            } else if (cmd == 1 /* PUSH .g6mod */ && (name_len == 0 || pay_len == 0)) {
                snprintf(resp, sizeof(resp), "ERR: push needs a name and a payload\n");
            } else if (cmd == 1 /* PUSH .g6mod (hdr[5] bit 0 = start OFF) */) {
                uint8_t *buf = (uint8_t *)malloc(pay_len);
                int start_on = (hdr[5] & 1u) ? 0 : 1;
                if (buf && read_exact(cli, buf, pay_len, deadline) == 0) {
                    place_plugin(pid, base, slug, buf, pay_len, start_on, resp, sizeof(resp));
                } else {
                    snprintf(resp, sizeof(resp), "ERR: failed reading payload\n");
                }
                free(buf);
            } else if (cmd == 2 /* UNLOAD .g6mod */) {
                g6_hub_state_t hub;
                int found = 0;
                if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0) {
                    for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
                        if (hub.slots[i].state != G6_SLOT_EMPTY && strcmp(hub.slots[i].slug, slug) == 0) {
                            if (unload_slot(pid, base, i, resp, sizeof(resp)) == 0)
                                snprintf(resp, sizeof(resp), "OK: unloaded '%s' (slot %u)\n", slug, i);
                            found = 1;
                            break;
                        }
                    }
                }
                if (!found) snprintf(resp, sizeof(resp), "ERR: mod '%s' not loaded\n", slug);
            } else if (cmd == 3 /* LIST */) {
                g6_hub_state_t hub;
                size_t pos = 0;
                if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0) {
                    static const char *const ST_NAMES[10] = {
                        "EMPTY", "P_INIT", "ACTIVE", "P_UNLD", "UNLD", "FAILED", "OFF", "P_OFF", "INIT..", "STOP.."
                    };
                    pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "SLOT  STATE   TEXT    RW      TICKS   MOD\n");
                    for (uint32_t i = 0; i < G6_MAX_SLOTS && pos + 96 < sizeof(resp); ++i) {
                        const g6_slot_t *sl = &hub.slots[i];
                        if (sl->state == G6_SLOT_EMPTY) continue;
                        const char *sn = (sl->state < 10u) ? ST_NAMES[sl->state] : "?";
                        pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "%-5u %-7s %-7u %-7u %-7u %s\n",
                                                i, sn, sl->code_size, sl->bss_size, sl->ticks_run, sl->slug);
                    }
                }
            } else if (cmd == 4 /* STATUS */) {
                g6_hub_state_t hub;
                g6_settings_bridge_t sb;
                memset(&sb, 0, sizeof(sb));
                if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0) {
                    (void)proc_read(pid, base + G6_SETTINGS_UI_RVA, &sb, sizeof(sb));
                    uint32_t active = 0, off = 0, ext_act = 0, p_on = 0, p_tot = 0;
                    for (uint32_t i = 0; i < G6_MAX_SLOTS; ++i) {
                        if (hub.slots[i].state == G6_SLOT_ACTIVE) active++;
                        else if (hub.slots[i].state == G6_SLOT_DISABLED) off++;
                    }
                    for (uint32_t e = 0; e < G6_MAX_EXT_TOGGLES; ++e) {
                        if (sb.ext[e].state == G6_EXT_ACTIVE) ext_act++;
                    }
                    for (size_t p = 0; p < g_patch_count; ++p) {
                        if (g_patches[p].id[0] != '\0') {
                            p_tot++;
                            if (g_patches[p].applied) p_on++;
                        }
                    }
                    snprintf(resp, sizeof(resp),
                             "OK: Hub v%u pid=%d active=%u/16 off=%u patches=%u/%u ext=%u/%u pad_f=%u scr_f=%u "
                             "paused=%u pauseUi=%u tab=%u pop=%u/%u txt=%u tog=%u sld=%u page=0x%08x rcx=0x%x\n",
                             hub.version, (int)pid, active, off, p_on, p_tot, ext_act, G6_MAX_EXT_TOGGLES,
                             hub.pad_frames, hub.script_frames, hub.game_paused, hub.in_pause_menu,
                             sb.tab_hits, sb.pop_hits, sb.pop_injected, sb.text_hits,
                             sb.toggle_hits, sb.slider_hits, sb.last_page_hash, sb.last_rcx_diff);
                }
            } else if (cmd == 5 /* RELOAD_DISK */) {
                int cnt = load_all_disk_mods(pid, base);
                snprintf(resp, sizeof(resp), "OK: disk scan complete (%d mods, %d patches, %d failed, %d pending)\n",
                         cnt, g_scan_patches, g_scan_failed, g_scan_pending);
            } else if (cmd == 6 /* QUIT */) {
                snprintf(resp, sizeof(resp), "OK: daemon stopping (mods stay loaded!)\n");
                (void)send_all(cli, resp, strlen(resp));
                close(cli);
                break;
            } else if (cmd == 7 /* LOGS */) {
                g6_hub_state_t hub;
                if (proc_read(pid, base + G6_HUB_BSS_RVA, &hub, sizeof(hub)) == 0) {
                    uint32_t wp = hub.log_write_pos;
                    uint32_t len = (wp < G6_LOG_BUF_SIZE) ? wp : G6_LOG_BUF_SIZE;
                    uint32_t start = (wp < G6_LOG_BUF_SIZE) ? 0u : (wp & (G6_LOG_BUF_SIZE - 1u));
                    char lbuf[G6_LOG_BUF_SIZE + 64];
                    int hlen = snprintf(lbuf, 64, "--- ML6 Core Logs (%u lines) ---\n", hub.log_total_lines);
                    if (hlen < 0) hlen = 0;
                    for (uint32_t k = 0; k < len; ++k) {
                        lbuf[hlen + k] = hub.log_buf[(start + k) & (G6_LOG_BUF_SIZE - 1u)];
                    }
                    (void)send_all(cli, lbuf, (size_t)hlen + len);
                    close(cli);
                    continue;
                } else {
                    snprintf(resp, sizeof(resp), "ERR: failed reading hub logs\n");
                }
            } else if (cmd == 8 /* PATCH */) {
                if (pay_len == 0 || pay_len > G6_PATCH_MAX_FILE) {
                    snprintf(resp, sizeof(resp), "ERR: patch payload empty or >64 KiB\n");
                } else {
                    char *buf = (char *)malloc(pay_len + 1u);
                    if (buf && read_exact(cli, buf, pay_len, deadline) == 0) {
                        buf[pay_len] = '\0';
                        install_g6patch_buf(pid, base, buf, pay_len, 1, resp, sizeof(resp));
                        save_config_ini();
                    } else {
                        snprintf(resp, sizeof(resp), "ERR: failed reading patch payload\n");
                    }
                    free(buf);
                }
            } else if (cmd == 9 /* UNPATCH */) {
                if (name_len == 0) {
                    snprintf(resp, sizeof(resp), "ERR: specify patch id to unpatch\n");
                } else {
                    unpatch_by_id(pid, base, slug, resp, sizeof(resp));
                    save_config_ini();
                }
            } else if (cmd == 10 /* LIST_PATCHES */) {
                size_t pos = 0;
                pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "STATE    WRITES  BRIDGE  ID / NAME\n");
                for (size_t i = 0; i < g_patch_count && pos + 96 < sizeof(resp); ++i) {
                    const g6_patch_t *p = &g_patches[i];
                    if (p->id[0] == '\0') continue;
                    pos += (size_t)snprintf(resp + pos, sizeof(resp) - pos, "%-8s %-7u %-7d %s (%s)\n",
                                            p->applied ? "APPLIED" : "OFF",
                                            p->write_count, (int)p->bridge_slot, p->id, p->name);
                }
            } else if (cmd == 11 /* SCRIPT */) {
                if (pay_len == 0 || pay_len > 32768u) {
                    snprintf(resp, sizeof(resp), "ERR: script payload empty or >32 KiB\n");
                } else {
                    char *buf = (char *)malloc(pay_len + 1u);
                    if (buf && read_exact(cli, buf, pay_len, deadline) == 0) {
                        buf[pay_len] = '\0';
                        install_g6s_buf(pid, base, buf, pay_len, resp, sizeof(resp));
                    } else {
                        snprintf(resp, sizeof(resp), "ERR: failed reading script payload\n");
                    }
                    free(buf);
                }
            } else if (cmd == 12 /* MESH .g6mesh */) {
                if (pay_len < sizeof(g6_mesh_hdr_t) || pay_len > 4u * 1024u * 1024u) {
                    snprintf(resp, sizeof(resp), "ERR: .g6mesh payload invalid size (%u B)\n", pay_len);
                } else {
                    uint8_t *buf = (uint8_t *)malloc(pay_len);
                    if (buf && read_exact(cli, buf, pay_len, deadline) == 0) {
                        install_g6mesh_buf(pid, base, buf, pay_len, resp, sizeof(resp));
                    } else {
                        snprintf(resp, sizeof(resp), "ERR: failed reading .g6mesh payload\n");
                    }
                    free(buf);
                }
            } else if (cmd == 13 /* UNMESH */) {
                uint64_t dh = 0ULL;
                if (name_len > 0) {
                    char *ep = NULL;
                    errno = 0;
                    unsigned long long parsed = strtoull(slug, &ep, 0);
                    if (errno != 0 || !ep || ep == slug || *ep != '\0') {
                        snprintf(resp, sizeof(resp), "ERR: invalid donor hash '%s'\n", slug);
                    } else {
                        dh = (uint64_t)parsed;
                        restore_g6mesh(pid, base, dh, resp, sizeof(resp));
                    }
                } else {
                    restore_g6mesh(pid, base, 0ULL, resp, sizeof(resp));
                }
            } else {
                snprintf(resp, sizeof(resp), "ERR: unknown command %u\n", cmd);
            }
            (void)send_all(cli, resp, strlen(resp));
        }
        close(cli);
    }
    close(srv);
}
#endif

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("[ml6-core] ML6 Core Loader v%u (16 slots, Native Settings UI, G6SB, .g6patch, 100%% ptrace-free)\n",
           G6_HUB_VERSION);

    uint64_t base = 0;
    pid_t pid = -1;
    int ready = 0;
    for (int wait_s = 0; wait_s < 300; ++wait_s) {
        pid = find_gtavi_pid(&base);
        if (pid >= 0) {
            uint64_t ped = 0;
            g6_hub_state_t tmp;
            memset(&tmp, 0, sizeof(tmp));
            int ped_ok = (proc_read(pid, base + G6_LOCAL_PED_RVA, &ped, 8) == 0 && ped >= 0x400000ULL);
            int ui_ok  = ped_ok && resolve_ui_toast(pid, base, &tmp, 1);
            if (ped_ok && (ui_ok || wait_s >= 15)) { ready = 1; break; }
        }
        if (wait_s % 5 == 0) {
            printf("[gta6-modloader] Waiting for GTA VI Story Mode (%s) to load... (%ds)\n", G6MOD_TITLE_ID, wait_s);
        }
        sleep(1);
    }
    if (pid < 0 || !ready) {
        printf("[gta6-modloader] ERROR: GTA VI Story Mode did not load within 300s.\n");
        return 1;
    }
    printf("[gta6-modloader] Attached to GTA VI pid=%d base=0x%llx\n", (int)pid, (unsigned long long)base);

    if (ensure_hub_installed(pid, base) != 0) return 1;

    int count = load_all_disk_mods(pid, base);
    char body[256];
    if (g_scan_failed > 0) {
        snprintf(body, sizeof(body), "%d mod(s), %d patch(es), %d FAILED (%s)\nPause -> Settings -> MODS",
                 count, g_scan_patches, g_scan_failed, g_scan_bad);
    } else if (count + g_scan_pending + g_scan_patches > 0) {
        snprintf(body, sizeof(body), "%d mod(s), %d patch(es) ready\nPause -> Settings -> MODS",
                 count, g_scan_patches);
    } else {
        snprintf(body, sizeof(body), "Active! Copy .g6mod to /data/ML6 or USB /ML6\nPause -> Settings -> MODS");
    }
    if (hub_post_toast(pid, base, "ML6 BY CLUMSYPANDALI", body, 4.5f) != 0)
        printf("[gta6-modloader] WARN: could not post the in-game status toast\n");
    printf("[gta6-modloader] Ready! %d mod(s), %d patch(es) loaded.\n", count, g_scan_patches);

#ifdef G6_DAEMON_MODE
    run_lan_daemon(pid, base);
#endif
    return 0;
}
