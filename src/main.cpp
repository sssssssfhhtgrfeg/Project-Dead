#include <string.h>
#include <stdio.h>
#include <GoldHEN/Common.h>
#include "native_invoker.h"
#include "native_hashes_132.h"
#include "cheats.h"
#include "config.h"
#include "menu_ui.h"
#include "menu_pages.h"
#include "companions.h"
#include "spawner.h"
#include "teleports.h"
#include "missions_rdo_offline.h"

#ifndef attr_public
#define attr_public __attribute__((visibility("default")))
#endif

extern "C" {
attr_public const char *g_pluginName    = "rdr2_offline_sandbox";
attr_public const char *g_pluginDesc    = "RDR2 Offline Sandbox v1.32 (Story Mode + local sandbox only)";
attr_public const char *g_pluginAuth    = "Project-Dead contributors";
attr_public uint32_t    g_pluginVersion = 0x00010000;
}

static Detour   g_detour;
static int      g_hooked = 0;
static unsigned g_lastFrame = 0xFFFFFFFFu;
static bool     s_inHook = false;

typedef void (*get_player_ped_t)(NativeCtx *);

// Per-frame tick on the script thread. GET_PLAYER_PED is called constantly by the game;
// we gate the work down to once per rendered frame with GET_FRAME_COUNT.
// HARD OFFLINE KILL-SWITCH: if an online session is ever detected, all cheats are disabled,
// active spawns are cleared, the UI unloads and this hook stops doing any work.
static void hk_tick(NativeCtx *ctx) {
    // Always let the original fill ctx->ret first so the game keeps running normally.
    Detour_Stub(&g_detour, get_player_ped_t, ctx);
    if (s_inHook) return;
    s_inHook = true;

    if (plugin_is_active()) {
        if (security_online_detected()) {
            security_engage_kill_switch();
            s_inHook = false;
            return;
        }

        unsigned f = (unsigned)NCall(NAT_GET_FRAME_COUNT);
        if (f != g_lastFrame) {
            g_lastFrame = f;

            ui_toggle_open_with_r1_o();
            if (ui_is_open()) ui_tick();

            if (plugin_is_active()) {
                cheats_apply_all();
                spawner_tick();
                companions_tick();
                teleports_tick();
                missions_tick();
                ui_draw_debug_overlay();
            }
        }
    }
    s_inHook = false;
}

static bool supported_title(const char *titleid) {
    return titleid && (strcmp(titleid, "CUSA08519") == 0 || strcmp(titleid, "CUSA03041") == 0);
}

extern "C" int32_t module_start(size_t argc, const void *args) {
    (void)argc;
    (void)args;
    struct proc_info pi;
    memset(&pi, 0, sizeof pi);
    if (sys_sdk_proc_info(&pi) != 0) return 0;
    if (!supported_title(pi.titleid)) return 0;         // RDR2 EU (CUSA08519) or US (CUSA03041)
    if (!strstr(pi.version, "1.32")) return 0;          // natives pinned to game 1.32
    if (pi.base_address == 0) return 0;

    char report[192];
    report[0] = '\0';
    // Runtime hash-anchor scan of the loaded eboot. Fail closed when critical natives are missing.
    if (!native_resolver_init(pi.base_address, pi.titleid, report, (int)sizeof report)) return 0;
    if (!g_native_off[NAT_GET_PLAYER_PED]) return 0;

    g_base = pi.base_address;
    plugin_set_active(true);
    ui_set_root(pages_build_root);
    config_load();
    spawner_init();

    Detour_Construct(&g_detour, DetourMode_x64);
    Detour_DetourFunction(&g_detour, g_base + g_native_off[NAT_GET_PLAYER_PED], (void *)hk_tick);
    g_hooked = 1;
    return 0;
}

extern "C" int32_t module_stop(size_t argc, const void *args) {
    (void)argc;
    (void)args;
    if (g_hooked) {
        Detour_RestoreFunction(&g_detour);
        Detour_Destroy(&g_detour);
        g_hooked = 0;
    }
    if (g_base) {
        cheats_disable_all();
        teleports_shutdown();
        companions_delete_all();
        spawner_clear_all();
        missions_clear_pending();
        ui_force_close();
    }
    return 0;
}
