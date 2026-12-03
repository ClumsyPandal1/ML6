/* SPDX-License-Identifier: MIT
 * Made by ClumsyPandali.
 * gta6_probe.c — Live PS5 Diagnostic Probe for GTA VI (PPSA38500 v01.002.001).
 *
 * Reads (read-only, no ptrace) live GTA VI process state:
 *   - PID, Title ID, and ASLR base address
 *   - fwTimer pause flags, FPS, effective timeScale, game/sys clocks
 *   - CClock date/time & LAW wanted score/stars (0..6)
 *   - Local player CPed*, world XYZ coordinates, and life-state (alive/dying/dead)
 *   - CWeather::ms_WeatherTypes live table count & up to 24 JOAAT weather hashes
 *   - Primary CPad handle, rendering camera, CUIAppMgr, UI SwissTable readiness
 *   - Hook site status & ML6 Hub (v7) header counters (if installed)
 *
 * A failed read is reported as <read failed>, never as zero.
 *
 * Build:
 *   prospero-clang -Wall -Wextra -Werror -Os -Iinclude -o tools/gta6_probe.elf tools/gta6_probe.c
 * Run:
 *   python3 tools/gta6_deploy.py <PS5_IP> tools/gta6_probe.elf
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <gta6/memory_map.h>
#include <gta6/protagonists.h>
#include <gta6/weapons.h>
#include <gta6/ui_apps.h>
#include <gta6/settings_bridge.h>
#include <gta6/pools.h>

int sceKernelGetAppInfo(pid_t pid, void *info);

#define RVA_LOCAL_PED       0x0DCDBCB0u
#define RVA_LIFE_STATE_TBL  0x0B0F6398u
#define RVA_PAD0            0x0E063630u
#define RVA_UI_APP_MGR      0x0E76F518u
#define RVA_RENDER_CAM      0x0ADB8DD0u
#define RVA_UI_REGISTRY     0x0E7688C0u
#define RVA_TIMER_CODE_P    0x0E799700u
#define RVA_TIMER_USER_P    0x0E799701u
#define RVA_TIMER_SYS_P     0x0E7586B2u
#define RVA_TIMER_GAME_MS   0x0E799610u
#define RVA_TIMER_GAME_FR   0x0E799614u
#define RVA_TIMER_SYS_MS    0x0E791180u
#define RVA_TIME_SCALE      0x0ABAB478u
#define RVA_CLOCK           0x0DCEC6D0u
#define RVA_WANTED_SCORE    0x0CB25DE0u
#define RVA_WANTED_STARS    0x0CB25DE4u
#define RVA_WEATHER_COUNT   0x0D796A00u
#define RVA_WEATHER_ARRAY   0x0D796A38u

#define G6_HUB_MAGIC        0x47364842u

static inline int ptr_ok(uint64_t p) {
    return (p >= 0x400000ULL && p < 0x0000800000000000ULL) ? 1 : 0;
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

static pid_t find_gtavi(uint64_t *out_base, char out_tid[10]) {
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
        if (strcmp(tid, "PPSA38500") != 0 && strcmp(tid, "PPSA01547") != 0 && strcmp(tid, "PPSA29660") != 0)
            continue;
        uint64_t base = (uint64_t)kernel_dynlib_mapbase_addr(ki->ki_pid, 0);
        if (base != 0) {
            *out_base = base;
            memcpy(out_tid, tid, 10);
            found = ki->ki_pid;
            break;
        }
    }
    free(buf);
    return found;
}

/* One 4 KiB page at a time: the SDK fallback overruns the buffer at a page crossing */
static int rd(pid_t pid, uint64_t va, void *dst, size_t n) {
    for (size_t i = 0, c; i < n; i += c) {
        c = 0x1000u - ((va + i) & 0xFFFu);
        if (c > n - i) c = n - i;
        if (kernel_proc_copyout(pid, (intptr_t)(va + i), (uint8_t *)dst + i, c) != 0) return -1;
    }
    return 0;
}

/* Full hook-site classification: original bytes, the Hub's branch, or anything else */
static const char *hook_state(const uint8_t *cur, size_t n, const uint8_t *orig, uint8_t op,
                              uint32_t site_rva, uint32_t target_rva) {
    uint8_t ours[7] = { op, 0, 0, 0, 0, 0x90, 0x90 };
    int32_t rel = (int32_t)((int64_t)target_rva - ((int64_t)site_rva + 5));
    memcpy(ours + 1, &rel, 4);
    if (memcmp(cur, ours, n) == 0) return "hub";
    if (memcmp(cur, orig, n) == 0) return "original";
    return "foreign";
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    uint64_t base = 0;
    char tid[10] = {0};
    pid_t pid = find_gtavi(&base, tid);
    if (pid < 0) {
        printf("[gta6-probe] GTA VI not running.\n");
        return 1;
    }
    printf("==================================================================\n");
    printf("[gta6-probe] GTA VI %s  pid=%d  base=0x%llx\n", tid, (int)pid, (unsigned long long)base);
    if (strcmp(tid, G6MOD_TITLE_ID) != 0) {
        printf("[gta6-probe] Unsupported title ID '%s' (probe RVAs target %s only); aborting read.\n",
               tid, G6MOD_TITLE_ID);
        printf("==================================================================\n");
        return 2;
    }

    /* fwTimer, Pause State & TimeScale */
    uint8_t pc = 0, pu = 0, ps = 0;
    uint32_t gt0 = 0, gf0 = 0, st0 = 0, gt1 = 0, gf1 = 0, st1 = 0;
    float time_scale = 0.0f;
    int tm_ok = rd(pid, base + RVA_TIMER_CODE_P, &pc, 1) == 0 &&
                rd(pid, base + RVA_TIMER_USER_P, &pu, 1) == 0 &&
                rd(pid, base + RVA_TIMER_SYS_P,  &ps, 1) == 0 &&
                rd(pid, base + RVA_TIMER_GAME_MS, &gt0, 4) == 0 &&
                rd(pid, base + RVA_TIMER_GAME_FR, &gf0, 4) == 0 &&
                rd(pid, base + RVA_TIMER_SYS_MS,  &st0, 4) == 0 &&
                rd(pid, base + RVA_TIME_SCALE, &time_scale, 4) == 0;
    usleep(250000);
    tm_ok = tm_ok && rd(pid, base + RVA_TIMER_GAME_MS, &gt1, 4) == 0 &&
            rd(pid, base + RVA_TIMER_GAME_FR, &gf1, 4) == 0 &&
            rd(pid, base + RVA_TIMER_SYS_MS,  &st1, 4) == 0;
    if (tm_ok) {
        int paused = (pc | pu | ps) != 0;
        printf("[fwTimer]    paused=%d (code=%u user=%u sys=0x%x) | scale=%.3f | +fr=%u (~%.1f FPS) | +gameMs=%u +sysMs=%u\n",
               paused, pc, pu, ps, time_scale, gf1 - gf0, (double)(gf1 - gf0) * 4.0, gt1 - gt0, st1 - st0);
    } else {
        printf("[fwTimer]    <read failed>\n");
    }

    /* CClock & LAW Wanted */
    int32_t clk[7] = {0};
    int32_t w_score = 0, w_stars = 0;
    if (rd(pid, base + RVA_CLOCK, clk, sizeof(clk)) == 0 &&
        rd(pid, base + RVA_WANTED_SCORE, &w_score, 4) == 0 &&
        rd(pid, base + RVA_WANTED_STARS, &w_stars, 4) == 0) {
        printf("[World]      CClock=%04d-%02d-%02d %02d:%02d:%02d (dow=%d) | Wanted=%d stars (score=%d)\n",
               clk[3], clk[2], clk[1], clk[4], clk[5], clk[6], clk[0], w_stars, w_score);
    } else {
        printf("[World]      <read failed>\n");
    }

    /* Local Player CPed* */
    uint64_t ped = 0, life_tbl = 0;
    if (rd(pid, base + RVA_LOCAL_PED, &ped, 8) != 0) {
        printf("[Player]     <read failed>\n");
    } else if (ptr_ok(ped)) {
        struct { float lx, ly, wz; int16_t sx, sy; } p16 = {0};
        uint32_t ent_id = 0;
        uint8_t ls = 0;
        uint64_t arch = 0, model_h = 0;
        int pos_ok = rd(pid, ped + 0x70, &p16, sizeof(p16)) == 0;
        float pos[3] = { (float)p16.sx * 32.0f + p16.lx, (float)p16.sy * 32.0f + p16.ly, p16.wz };
        int ls_ok = rd(pid, ped + 0x9C, &ent_id, 4) == 0 &&
                    rd(pid, base + RVA_LIFE_STATE_TBL, &life_tbl, 8) == 0 && ptr_ok(life_tbl) &&
                    rd(pid, life_tbl + (ent_id & 0x1FFFFu), &ls, 1) == 0;
        int mdl_ok = rd(pid, ped + 0x20, &arch, 8) == 0 &&
                     ptr_ok(arch) &&
                     rd(pid, arch + 0x60, &model_h, 8) == 0;
        printf("[Player]     CPed=0x%llx", (unsigned long long)ped);
        if (mdl_ok) printf("  %s (0x%016llx)", (model_h == G6_MODEL_JASON) ? "JASON" :
                           (model_h == G6_MODEL_LUCIA) ? "LUCIA" : "OTHER", (unsigned long long)model_h);
        else        printf("  model=<read failed>");
        if (pos_ok) printf("  pos=(%.2f, %.2f, %.2f)", pos[0], pos[1], pos[2]);
        else        printf("  pos=<read failed>");
        if (ls_ok)  printf("  life=%u (%s)\n", ls, (ls == 5 || ls == 6) ? "DEAD/DYING" : "ALIVE");
        else        printf("  life=<read failed>\n");
    } else {
        printf("[Player]     CPed=NULL (still on title / loading screen)\n");
    }

    /* Jason & Lucia Duo Manager: the global is a pointer to the heap object */
    uint64_t duo_ptr = 0;
    int32_t duo_meter = 0, duo_j = 0, duo_l = 0, duo_lvl = 0;
    if (rd(pid, base + G6_DUO_MGR_RVA, &duo_ptr, 8) != 0) {
        printf("[DuoMgr]     <read failed>\n");
    } else if (!ptr_ok(duo_ptr)) {
        printf("[DuoMgr]     <null>\n");
    } else if (rd(pid, duo_ptr + G6_DUO_OFF_METER,     &duo_meter, 4) == 0 &&
               rd(pid, duo_ptr + G6_DUO_OFF_JASON_VAL, &duo_j, 4) == 0 &&
               rd(pid, duo_ptr + G6_DUO_OFF_LUCIA_VAL, &duo_l, 4) == 0 &&
               rd(pid, duo_ptr + G6_DUO_OFF_LEVEL,     &duo_lvl, 4) == 0) {
        printf("[DuoMgr]     meter=%d  Jason=%d  Lucia=%d  level=%d\n", duo_meter, duo_j, duo_l, duo_lvl);
    } else {
        printf("[DuoMgr]     0x%llx <read failed>\n", (unsigned long long)duo_ptr);
    }

    /* Live CWeather::ms_WeatherTypes table */
    uint32_t w_cnt = 0;
    uint64_t w_arr = 0;
    if (rd(pid, base + RVA_WEATHER_COUNT, &w_cnt, 4) == 0 && rd(pid, base + RVA_WEATHER_ARRAY, &w_arr, 8) == 0) {
        printf("[Weather]    ms_NumWeatherTypes=%u  array=0x%llx", w_cnt, (unsigned long long)w_arr);
    } else {
        w_arr = 0;
        printf("[Weather]    <read failed>");
    }
    if (ptr_ok(w_arr) && w_cnt > 0 && w_cnt <= 256) {
        uint32_t show = w_cnt < 24u ? w_cnt : 24u;
        printf("\n             first %u/%u hashes:", show, w_cnt);
        for (uint32_t i = 0; i < show; ++i) {
            uint32_t h = 0;
            if ((i % 6u) == 0) printf("\n              ");
            if (rd(pid, w_arr + (uint64_t)i * 0x38ULL, &h, 4) == 0) printf(" [%02u]=0x%08x", i, h);
            else printf(" [%02u]=<read failed>", i);
        }
    }
    printf("\n");

    /* CPad, Camera, UI Registry */
    int32_t pad_h = -1;
    uint64_t cam = 0, ui_mgr = 0, ui_reg = 0;
    uint16_t ui_cnt = 0;
    uint32_t reg_ng = 0;
    printf("[Systems]   ");
    if (rd(pid, base + RVA_PAD0 + 0x5B0, &pad_h, 4) == 0) printf(" CPad0.handle=%d", pad_h);
    else printf(" CPad0.handle=<read failed>");
    if (rd(pid, base + RVA_RENDER_CAM, &cam, 8) == 0) printf("  cam=0x%llx", (unsigned long long)cam);
    else printf("  cam=<read failed>");
    if (rd(pid, base + RVA_UI_APP_MGR, &ui_mgr, 8) == 0 &&
        (!ptr_ok(ui_mgr) || rd(pid, ui_mgr + 0x28, &ui_cnt, 2) == 0)) printf("  CUIAppMgr.apps=%u", ui_cnt);
    else printf("  CUIAppMgr.apps=<read failed>");
    if (rd(pid, base + RVA_UI_REGISTRY, &ui_reg, 8) == 0 &&
        (!ptr_ok(ui_reg) || rd(pid, ui_reg + 0x10, &reg_ng, 4) == 0))
        printf("  UIRegistry=0x%llx(groups=%u)\n", (unsigned long long)ui_reg, reg_ng);
    else printf("  UIRegistry=<read failed>\n");

    /* Live Active CUIApps (pause_menu UiAppBase @ +0x00; most other apps @ +0x18) */
    if (ptr_ok(ui_mgr) && ui_cnt > 0 && ui_cnt <= 128) {
        uint64_t app_arr = 0;
        if (rd(pid, ui_mgr + 0x20, &app_arr, 8) == 0 && ptr_ok(app_arr)) {
            printf("[UIApps]     open(state==2):");
            int found = 0, failed = 0;
            for (uint16_t i = 0; i < ui_cnt; ++i) {
                struct { uint32_t hash, pad; uint64_t ptr; } ent = {0, 0, 0};
                if (rd(pid, app_arr + (uint64_t)i * 16ULL, &ent, 16) != 0) { failed++; continue; }
                if (ptr_ok(ent.ptr)) {
                    uint32_t uoff = (ent.hash == 0x01C46AD2u) ? 0x00u : 0x18u;
                    uint16_t susp = 0;
                    uint8_t st = 0;
                    if (rd(pid, ent.ptr + uoff + 0x20u, &susp, 2) != 0 ||
                        rd(pid, ent.ptr + uoff + 0x22u, &st, 1) != 0) {
                        failed++;
                    } else if (st == 2u && susp == 0u) {
                        const char *nm = (ent.hash == 0x01C46AD2u) ? "pause_menu" :
                                         (ent.hash == 0x72417E17u) ? "settings_menu" :
                                         (ent.hash == 0x8646B488u) ? "map" :
                                         (ent.hash == 0x2C790E9Cu) ? "weapon_wheel" :
                                         (ent.hash == 0xC44A10D7u) ? "cellphone" : "app";
                        printf(" %s(0x%08x)", nm, ent.hash);
                        found++;
                    }
                }
            }
            if (!found) printf(" (none)");
            if (failed) printf(" <%d read(s) failed>", failed);
            printf("\n");
        } else {
            printf("[UIApps]     <read failed>\n");
        }
    }

    /* Live CItemInfo Weapon Registry count */
    uint64_t ireg = 0, ibase = 0;
    uint32_t icnt = 0;
    if (rd(pid, base + G6_ITEM_REGISTRY_RVA, &ireg, 8) == 0 &&
        rd(pid, base + G6_ITEM_POOL_BASE_RVA, &ibase, 8) == 0 &&
        (!ptr_ok(ireg) || rd(pid, ireg + 0x14, &icnt, 4) == 0)) {
        printf("[Weapons]    CItemInfo registry=0x%llx  count=%u  poolBase=0x%llx\n",
               (unsigned long long)ireg, icnt, (unsigned long long)ibase);
    } else {
        printf("[Weapons]    <read failed>\n");
    }

    /* Live Entity Pools (CPed, CVehicle, CObject) */
    {
        static const struct { const char *nm; uint32_t rva; } POOLS[3] = {
            { "Veh", G6_POOL_VEHICLE_RVA },
            { "Ped", G6_POOL_PED_RVA },
            { "Obj", G6_POOL_OBJECT_RVA },
        };
        printf("[Pools]     ");
        for (int i = 0; i < 3; ++i) {
            uint64_t pp = 0;
            g6_pool_t pl;
            memset(&pl, 0, sizeof(pl));
            if (rd(pid, base + POOLS[i].rva, &pp, 8) == 0 && ptr_ok(pp) &&
                rd(pid, pp, &pl, sizeof(pl)) == 0) {
                printf(" %s=%u/%u(sz=0x%x)", POOLS[i].nm, pl.used, pl.max_size, pl.item_size);
            } else {
                printf(" %s=<n/a>", POOLS[i].nm);
            }
        }
        printf("\n");
    }

    /* Hook Sites & ML6 Hub Telemetry */
    static const uint8_t ORIG_PAD[7]  = { 0x83, 0xBB, 0xB0, 0x05, 0x00, 0x00, 0x00 };
    static const uint8_t ORIG_SCR[5]  = { 0xE8, 0xB0, 0x4D, 0x38, 0xF9 };
    static const uint8_t ORIG_SCR2[5] = { 0xE8, 0x50, 0x4E, 0x38, 0xF9 };
    static const uint8_t ORIG_TXT[6]  = { 0x55, 0x48, 0x89, 0xE5, 0x41, 0x57 };
    static const uint8_t ORIG_POP[5]  = { 0xE8, 0xCB, 0x39, 0x98, 0x03 };
    static const uint8_t ORIG_TAB[5]  = { 0xE8, 0x8B, 0x41, 0xFF, 0xFC };
    uint8_t pad_cur[7] = {0}, scr_cur[5] = {0}, scr2_cur[5] = {0}, txt_cur[6] = {0}, pop_cur[5] = {0}, tab_cur[5] = {0};
    uint32_t hub_hdr[8] = {0};
    if (rd(pid, base + G6_PAD_HOOK_RVA, pad_cur, 7) != 0 ||
        rd(pid, base + G6_SCRIPT_HOOK_RVA, scr_cur, 5) != 0 ||
        rd(pid, base + G6_SCRIPT_HOOK2_RVA, scr2_cur, 5) != 0 ||
        rd(pid, base + G6_TEXT_FIND_HOOK_RVA, txt_cur, 6) != 0 ||
        rd(pid, base + G6_SETTINGS_POP_HOOK_RVA, pop_cur, 5) != 0 ||
        rd(pid, base + G6_SETTINGS_TAB_HOOK_RVA, tab_cur, 5) != 0 ||
        rd(pid, base + G6_HUB_BSS_RVA, hub_hdr, sizeof(hub_hdr)) != 0) {
        printf("[ModLoader]  <read failed>\n");
    } else {
        const char *hp  = hook_state(pad_cur, 7, ORIG_PAD, 0xE9, G6_PAD_HOOK_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_PAD_ENTRY_OFF);
        const char *hs  = hook_state(scr_cur, 5, ORIG_SCR, 0xE8, G6_SCRIPT_HOOK_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF);
        const char *hs2 = hook_state(scr2_cur, 5, ORIG_SCR2, 0xE8, G6_SCRIPT_HOOK2_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_SCRIPT_ENTRY_OFF);
        const char *htx = hook_state(txt_cur, 6, ORIG_TXT, 0xE9, G6_TEXT_FIND_HOOK_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_TEXT_FIND_OFF);
        const char *hpo = hook_state(pop_cur, 5, ORIG_POP, 0xE8, G6_SETTINGS_POP_HOOK_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_SETTINGS_POP_OFF);
        const char *htb = hook_state(tab_cur, 5, ORIG_TAB, 0xE8, G6_SETTINGS_TAB_HOOK_RVA,
                                     G6_HUB_CAVE_RVA + G6_HUB_SETTINGS_TAB_OFF);
        int core_hub = strcmp(hp, "hub") == 0 && strcmp(hs, "hub") == 0 && strcmp(hs2, "hub") == 0;
        int all_orig = strcmp(hp, "original") == 0 && strcmp(hs, "original") == 0 && strcmp(hs2, "original") == 0 &&
                       strcmp(htx, "original") == 0 && strcmp(hpo, "original") == 0 && strcmp(htb, "original") == 0;
        if (core_hub && hub_hdr[0] == G6_HUB_MAGIC) {
            printf("[ModLoader]  ACTIVE Hub v%u | enabled=%u arena=%u | padFrames=%u scriptFrames=%u | txt=%s pop=%s tab=%s\n",
                   hub_hdr[1], hub_hdr[2], hub_hdr[3], hub_hdr[4], hub_hdr[5], htx, hpo, htb);
            if (hub_hdr[1] >= 6u && hub_hdr[3] != 0u) {
                g6_settings_bridge_t sb;
                memset(&sb, 0, sizeof(sb));
                if (rd(pid, base + G6_SETTINGS_UI_RVA, &sb, sizeof(sb)) == 0 && sb.magic == G6_SETTINGS_BRIDGE_MAGIC) {
                    if (sb.abi_version == G6_SETTINGS_BRIDGE_ABI) {
                        printf("[SettingsUI] G6SB v%u ready=%u maxExt=%u page=0x%08x tab=%u pop=%u/%u txt=%u tog=%u sld=%u rows=%u rcx=0x%x\n",
                               sb.abi_version, sb.ready, sb.max_toggles, sb.last_page_hash, sb.tab_hits, sb.pop_hits, sb.pop_injected,
                               sb.text_hits, sb.toggle_hits, sb.slider_hits, sb.active_rows, sb.last_rcx_diff);
                    } else {
                        printf("[SettingsUI] G6SB v%u (probe expects ABI v%u) ready=%u maxExt=%u\n",
                               sb.abi_version, G6_SETTINGS_BRIDGE_ABI, sb.ready, sb.max_toggles);
                    }
                }
            }
        } else if (all_orig) {
            printf("[ModLoader]  Not installed (all 6 hook sites original)\n");
        } else {
            printf("[ModLoader]  Inconsistent or foreign hooks: pad=%s scr=%s scr2=%s txt=%s pop=%s tab=%s hubMagic=0x%08x v=%u\n",
                   hp, hs, hs2, htx, hpo, htb, hub_hdr[0], hub_hdr[1]);
        }
    }
    printf("==================================================================\n");
    return 0;
}
