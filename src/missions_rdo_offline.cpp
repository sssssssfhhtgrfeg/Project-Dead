#include <stdio.h>
#include <string.h>
#include "missions_rdo_offline.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "spawner.h"
#include "cheats.h"
#include "menu_ui.h"

static char s_pending[64];
static char s_lastStarted[64];
static int  s_waitFrames = 0;

void missions_request_script(const char *name) {
    if (!name || !name[0]) return;
    snprintf(s_pending, sizeof s_pending, "%s", name);
    s_waitFrames = 0;
    NCall(NAT_REQUEST_SCRIPT, ptrbits(s_pending));
    char msg[112];
    snprintf(msg, sizeof msg, "loading script: %s", name);
    ui_notify(msg);
}

void missions_clear_pending(void) {
    s_pending[0] = '\0';
    s_waitFrames = 0;
}

const char *missions_active_script_name(void) {
    return s_lastStarted[0] ? s_lastStarted : "none";
}

void missions_tick(void) {
    if (!s_pending[0]) return;
    s_waitFrames++;
    if (NCall(NAT_DOES_SCRIPT_EXIST, ptrbits(s_pending))) {
        NCall(NAT_START_NEW_SCRIPT, ptrbits(s_pending), (uint32_t)1024);
        snprintf(s_lastStarted, sizeof s_lastStarted, "%s", s_pending);
        char msg[112];
        snprintf(msg, sizeof msg, "script started: %s", s_pending);
        ui_notify(msg);
        s_pending[0] = '\0';
        s_waitFrames = 0;
        return;
    }
    if ((s_waitFrames % 30) == 0) NCall(NAT_REQUEST_SCRIPT, ptrbits(s_pending));
    if (s_waitFrames > 600) {   // ~10 seconds: give up instead of retrying forever
        char msg[112];
        snprintf(msg, sizeof msg, "script not found: %s", s_pending);
        ui_notify(msg);
        s_pending[0] = '\0';
        s_waitFrames = 0;
    }
}

void missions_clear_objective(void) {
    NCall(NAT_UILOG_CLEAR_CACHED_OBJECTIVE);
    NCall(NAT_UILOG_CLEAR_ALL_ENTRIES);
    ui_notify("objective and UILOG entries cleared");
}

void missions_mark_last_complete(void) {
    if (!s_lastStarted[0]) { ui_notify("start a script first"); return; }
    NCall(NAT_UILOG_MARK_MISSION_COMPLETED, joaat(s_lastStarted));
    char msg[112];
    snprintf(msg, sizeof msg, "UILOG complete: %s", s_lastStarted);
    ui_notify(msg);
}

// ---- offline RDO sandbox combos (strictly local, no network calls) ----
void rdo_switch_to_mp_male(void)   { action_request_player_model("mp_male"); }
void rdo_switch_to_mp_female(void) { action_request_player_model("mp_female"); }

void rdo_give_weapons_and_ammo(void) {
    action_give_all_weapons();
    action_fill_all_ammo();
    ui_notify("offline RDO weapons and ammo given");
}

void rdo_spawn_horse(void) {
    spawner_request_horse("a_c_horse_norfolkroadster_black", true);
}

void rdo_spawn_bounty_hunters(void) {
    uint32_t w = joaat("weapon_repeater_winchester");
    spawner_request_ped("cs_mp_bountyhunter", w, 2);
    spawner_request_ped("cs_mp_bountyhunter", w, 2);
    spawner_request_ped("cs_mp_bountyhunter", w, 2);
    int player = player_id();
    NCall(NAT_SET_PLAYER_WANTED_LEVEL, (uint32_t)player, (uint32_t)2, (uint32_t)0);
    ui_notify("offline bounty hunters spawned");
}

void rdo_spawn_camp(void) {
    spawner_request_vehicle("supplywagon");
    spawner_request_vehicle("wagonwork01x");
    spawner_request_vehicle("huntercart01");
    ui_notify("offline camp setup spawning");
}

void rdo_refill_all(void) {
    int ped = player_ped();
    int player = player_id();
    if (!entity_exists(ped)) return;
    action_fill_all_ammo();
    int maxHealth = (int)NCall(NAT_GET_ENTITY_MAX_HEALTH, (uint32_t)ped, (uint32_t)0);
    if (maxHealth <= 0) maxHealth = 100;
    NCall(NAT_SET_ENTITY_HEALTH, (uint32_t)ped, (uint32_t)maxHealth, (uint32_t)0);
    for (uint32_t core = 0; core < 3; core++)
        NCall(NAT_SET_ATTRIBUTE_CORE_VALUE, (uint32_t)ped, core, (uint32_t)100);
    NCall(NAT_RESTORE_PLAYER_STAMINA, (uint32_t)player, fbits(100.0f));
    NCall(NAT_SPECIAL_ABILITY_RESTORE_BY_AMOUNT, (uint32_t)player, fbits(100.0f), (uint32_t)0, (uint32_t)0, (uint32_t)0);
    NCall(NAT_SPECIAL_ABILITY_RESTORE_OUTER_RING, (uint32_t)player, fbits(100.0f));
    ui_notify("cores, health and ammo refilled");
}
