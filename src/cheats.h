#pragma once
#include <stdint.h>

// All persistent user state. Plain ints so config save/load can use offsetof().
struct FeatureState {
    // [1] self & player
    int god, semi_god, inf_stamina, inf_deadeye, inf_eagle_eye, never_wanted;
    int super_run, super_run_speed, super_jump, no_ragdoll, invisibility, off_radar;
    int wanted_level;
    // [2] weapons & combat
    int infinite_ammo, no_reload, explosive_ammo, fire_ammo, lightning_ammo;
    int teleport_gun, delete_gun, launch_gun, one_hit_kill, rapid_fire, max_accuracy;
    // [4] horse
    int horse_god, horse_inf_stamina, horse_refill_cores, horse_super_speed, auto_bond_max;
    // [3] companions
    int companion_loadout, auto_companion_horses;
    // [7] world
    int weather_idx, lock_weather, hour, minute, freeze_time, gravity_mode, blackout;
    // [6] vehicles
    int vehicle_god, vehicle_speed_boost, vehicle_auto_repair, vehicle_tint;
    // [9] ped spawner
    int npc_model_idx, npc_weapon_idx, npc_behavior;
    // [11] recovery & menu
    int disable_oob_sniper, reveal_map, noclip, show_debug, menu_theme, menu_x, menu_y;
};

extern FeatureState g_feat;

void cheats_defaults(void);
void cheats_apply_all(void);       // once per rendered frame
void cheats_disable_all(void);     // turn every toggle off and undo persistent effects
bool plugin_is_active(void);
void plugin_set_active(bool on);
void plugin_request_unload(void);  // "Unload Plugin Safely" menu action

// ---- security kill switch ----
bool security_online_detected(void);
bool security_engage_kill_switch(void);   // returns true if the kill switch fired

// ---- actions ----
void action_clean_player(void);
void action_honor_max(void);
void action_honor_min(void);
void action_apply_wanted_level(void);
void action_clear_wanted(void);
void action_request_player_model(const char *name);   // "mp_male", "player_zero", ...
void action_restore_player_model(void);

void action_give_all_weapons(void);
void action_fill_all_ammo(void);
void action_max_upgrade_weapons(void);

void action_clean_horse(void);
void action_teleport_horse(void);
void action_horse_bond_max(void);

void action_apply_weather(void);
void action_apply_time(void);
void action_sync_system_clock(void);
void action_clear_area(void);

void action_add_cash(int dollars);
void action_reset_cash(void);
void action_max_satchel(void);
void action_unlock_outfits(void);
void action_unlock_reinforced(void);
void action_unlock_compendium(void);

// ---- runtime helpers shared with other modules ----
void set_entity_god(int entity, int on);
void clean_ped_all(int ped);
void build_debug_lines(void);
bool global_slot_write(int index, int value);  // EU only (global table offset is CUSA08519)
int  global_slot_read(int index);
