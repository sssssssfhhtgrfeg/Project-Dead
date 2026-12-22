#include <string.h>
#include "menu_pages.h"
#include "menu_ui.h"
#include "cheats.h"
#include "config.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "companions.h"
#include "spawner.h"
#include "teleports.h"
#include "missions_rdo_offline.h"

// ---- label arrays (same order as the tables in native_tables.h) ----
static const char *const kWeatherLabels[] = {
    "Sunny", "Clear", "Clouds", "Overcast", "Rain", "Thunderstorm",
    "Snow", "Blizzard", "Fog", "Misty", "Sandstorm", "Hurricane",
    "Drizzle", "Hail", "Snow Light", "Whiteout", "Overcast Dark", "Ground Blizzard",
};
static const char *const kStoryModelLabels[] = {
    "Arthur Morgan", "John Marston", "Micah Bell", "Dutch van der Linde",
    "Sadie Adler", "Charles Smith", "Jack Marston",
};
static const char *const kRdoModelLabels[] = { "RDO MP Male", "RDO MP Female" };
static const char *const kAnimalModelLabels[] = {
    "Eagle", "Bear", "Wolf", "Cougar", "Panther", "Alligator",
    "Skeleton", "Vampire", "Night Folk",
};
static const char *const kCompanionLabels[] = {
    "John Marston", "Charles Smith", "Sadie Adler", "Dutch van der Linde",
    "Micah Bell", "Bill Williamson", "Javier Escuella",
    "RDO Partner (Male)", "RDO Partner (Female)",
};
static const char *const kRareHorseLabels[] = {
    "White Arabian", "Rose Grey Bay Arabian", "Black Arabian",
    "Missouri Fox Trotter", "Turkoman", "Norfolk Roadster", "Breton",
    "Kladruber", "Buell", "Tiger Striped Mustang",
};
static const char *const kVehicleLabels[] = {
    "Stagecoach", "Gatling Gun Maxim Wagon", "War Wagon", "Prison Wagon",
    "Oil Wagon", "Bounty Hunter Wagon", "Hunting Wagon", "Hot Air Balloon",
    "Steamboat", "Rowboat", "Canoe", "Train Handcar",
};
static const char *const kLegendaryLabels[] = {
    "Legendary Bear", "Bull Gator", "White Bison", "Legendary Panther",
    "Legendary Cougar", "Legendary Wolf", "Legendary Buck", "Legendary Elk",
    "Legendary Moose", "Legendary Fox", "Legendary Beaver", "Legendary Boar",
};
static const char *const kNpcLabels[] = {
    "Lawman", "Bounty Hunter", "O'Driscoll", "Pinkerton",
    "Army Soldier", "RDO Male", "RDO Female", "Vampire",
};
static const char *const kStoryScriptLabels[] = {
    "Ch1: winter1", "Ch1: winter2", "Ch1: winter4", "Ch1: cornwall1",
    "Ch2: feud1", "Ch2: laramie1", "Ch3: braithwaites1", "Ch3: braithwaites2",
    "Ch3: braithwaites3", "Ch?: abigail2_1", "Ch?: industry1_intro",
    "Epilogue: beechers2_2", "Finale: finale1",
};
static const char *const kRdoScriptLabels[] = {
    "RDO Offline: Dead Drop", "RDO Offline: Escaped Convicts",
    "RDO Offline: Golden Hat", "RDO Offline: Hot Property",
    "RDO Offline: King of the Castle", "RDO Offline: King of the Rails",
    "RDO Offline: Protect Legendary", "RDO Offline: Round Up",
    "RDO Offline: Supply Train", "RDO Offline: Treasure Hunt",
    "RDO Offline: Wildlife Photo", "RDO Offline: Wreckage",
};
static const char *const kTeleportLabels[] = {
    "Valentine", "Saint Denis", "Rhodes", "Strawberry", "Blackwater",
    "Tumbleweed", "Armadillo", "Annesburg", "Van Horn", "Guarma Island",
    "Sisika Penitentiary", "Tempest Rim (approx)", "Mount Hagen Peak",
    "Beecher's Hope", "Horseshoe Overlook", "Clemens Point",
    "Shady Belle", "Beaver Hollow",
};

// ---- selection indices for scroller pages ----
static int s_storyModelIdx, s_rdoModelIdx, s_animalModelIdx;
static int s_companionIdx, s_rareHorseIdx, s_vehicleIdx;
static int s_storyScriptIdx, s_rdoScriptIdx;
static int s_teleportIdx, s_legendaryIdx;

// ---- action wrappers ----
static void act_apply_story_model(void) {
    if (s_storyModelIdx >= 0 && s_storyModelIdx < COUNT_OF(kStoryModels))
        action_request_player_model(kStoryModels[s_storyModelIdx].model);
}
static void act_apply_rdo_model(void) {
    if (s_rdoModelIdx >= 0 && s_rdoModelIdx < COUNT_OF(kRdoModels))
        action_request_player_model(kRdoModels[s_rdoModelIdx].model);
}
static void act_apply_animal_model(void) {
    if (s_animalModelIdx >= 0 && s_animalModelIdx < COUNT_OF(kAnimalModels))
        action_request_player_model(kAnimalModels[s_animalModelIdx].model);
}
static void act_spawn_companion(void) {
    companions_request_spawn(s_companionIdx);
}
static void act_spawn_rare_horse(void) {
    if (s_rareHorseIdx >= 0 && s_rareHorseIdx < COUNT_OF(kRareHorses))
        spawner_request_horse(kRareHorses[s_rareHorseIdx].model, true);
}
static void act_spawn_vehicle(void) {
    if (s_vehicleIdx >= 0 && s_vehicleIdx < COUNT_OF(kVehicles))
        spawner_request_vehicle(kVehicles[s_vehicleIdx].model);
}
static void act_start_story_script(void) {
    if (s_storyScriptIdx >= 0 && s_storyScriptIdx < COUNT_OF(kStoryScripts))
        missions_request_script(kStoryScripts[s_storyScriptIdx].script);
}
static void act_start_rdo_script(void) {
    if (s_rdoScriptIdx >= 0 && s_rdoScriptIdx < COUNT_OF(kRdoOfflineScripts))
        missions_request_script(kRdoOfflineScripts[s_rdoScriptIdx].script);
}
static void act_teleport_preset(void) {
    teleports_to_location(s_teleportIdx);
}
static void act_spawn_legendary(void) {
    if (s_legendaryIdx >= 0 && s_legendaryIdx < COUNT_OF(kLegendaryAnimals))
        spawner_request_ped(kLegendaryAnimals[s_legendaryIdx].model, 0, 0);
}
static void act_spawn_npc(void) {
    int mi = g_feat.npc_model_idx, wi = g_feat.npc_weapon_idx, bi = g_feat.npc_behavior;
    if (mi < 0 || mi >= COUNT_OF(kNpcModels)) return;
    if (wi < 0 || wi >= COUNT_OF(kNpcWeapons)) wi = 0;
    if (bi < 0 || bi >= 3) bi = 0;
    spawner_request_ped(kNpcModels[mi].model, joaat(kNpcWeapons[wi]), bi);
}
static void act_add_100(void)    { action_add_cash(100); }
static void act_add_1000(void)   { action_add_cash(1000); }
static void act_add_10000(void)  { action_add_cash(10000); }
static void act_add_100000(void) { action_add_cash(100000); }

// ---- [1] Self & Player ----
static void page_model_story(void) {
    ui_title("Story Characters");
    ui_scroll_opt("Character", &s_storyModelIdx, kStoryModelLabels, COUNT_OF(kStoryModels));
    ui_action("Apply Story Character Model", act_apply_story_model);
}
static void page_model_rdo(void) {
    ui_title("Offline RDO Models");
    ui_scroll_opt("RDO Model", &s_rdoModelIdx, kRdoModelLabels, COUNT_OF(kRdoModels));
    ui_action("Apply RDO Model", act_apply_rdo_model);
}
static void page_model_animals(void) {
    ui_title("Animals & Specials");
    ui_scroll_opt("Animal / Special", &s_animalModelIdx, kAnimalModelLabels, COUNT_OF(kAnimalModels));
    ui_action("Apply Animal / Special Model", act_apply_animal_model);
}
static void page_model(void) {
    ui_title("Change Player Model");
    ui_submenu("Story Characters", page_model_story);
    ui_submenu("Offline RDO Models", page_model_rdo);
    ui_submenu("Animals & Specials", page_model_animals);
    ui_action("Restore Default Skin", action_restore_player_model);
}
static void page_player(void) {
    ui_title("1. Self & Player");
    ui_toggle("God Mode (Invincible + Proofs)", &g_feat.god);
    ui_toggle("Semi-God Mode (auto-refill cores)", &g_feat.semi_god);
    ui_toggle("Infinite Stamina", &g_feat.inf_stamina);
    ui_toggle("Infinite Deadeye", &g_feat.inf_deadeye);
    ui_toggle("Infinite Eagle Eye", &g_feat.inf_eagle_eye);
    ui_toggle("Never Wanted", &g_feat.never_wanted);
    ui_scroll_int("Wanted Level Slider", &g_feat.wanted_level, 0, 5, 1);
    ui_action("Apply Wanted Level", action_apply_wanted_level);
    ui_action("Clear Wanted Level", action_clear_wanted);
    ui_toggle("Super Run", &g_feat.super_run);
    ui_scroll_int("Super Run Speed", &g_feat.super_run_speed, 1, 5, 1);
    ui_toggle("Super Jump", &g_feat.super_jump);
    ui_toggle("No Ragdoll / Seatbelt", &g_feat.no_ragdoll);
    ui_toggle("Invisibility", &g_feat.invisibility);
    ui_toggle("Off Radar", &g_feat.off_radar);
    ui_action("Clean Ped", action_clean_player);
    ui_action("Max Honor (+320)", action_honor_max);
    ui_action("Min Honor (-320)", action_honor_min);
    ui_submenu("Change Player Model", page_model);
}

// ---- [2] Weapons & Combat ----
static void page_weapons(void) {
    ui_title("2. Weapons & Combat");
    ui_action("Give All Weapons", action_give_all_weapons);
    ui_action("Fill All Ammo", action_fill_all_ammo);
    ui_action("Max Upgrade All Weapons", action_max_upgrade_weapons);
    ui_toggle("Infinite Ammo", &g_feat.infinite_ammo);
    ui_toggle("No Reload (Infinite Clip)", &g_feat.no_reload);
    ui_toggle("Explosive Ammo", &g_feat.explosive_ammo);
    ui_toggle("Fire Ammo", &g_feat.fire_ammo);
    ui_toggle("Lightning Strike Ammo", &g_feat.lightning_ammo);
    ui_toggle("Teleport Gun", &g_feat.teleport_gun);
    ui_toggle("Delete Gun", &g_feat.delete_gun);
    ui_toggle("Gravity / Launch Gun", &g_feat.launch_gun);
    ui_toggle("One-Hit Kill", &g_feat.one_hit_kill);
    ui_toggle("Rapid Fire", &g_feat.rapid_fire);
    ui_toggle("No Spread / Max Accuracy", &g_feat.max_accuracy);
}

// ---- [3] Gang & AI Companions ----
static void page_companion_spawn(void) {
    ui_title("Spawn Companion");
    ui_scroll_opt("Gang Member / Partner", &s_companionIdx, kCompanionLabels, COUNT_OF(kCompanionDefs));
    ui_action("Spawn Companion", act_spawn_companion);
}
static void page_companions(void) {
    ui_title("3. Gang & AI Companions");
    ui_submenu("Spawn Companion (max 7)", page_companion_spawn);
    ui_scroll_opt("Companion Loadout", &g_feat.companion_loadout, kLoadoutLabels, COUNT_OF(kLoadoutWeapons));
    ui_toggle("Auto-Spawn Matching Gang Horses", &g_feat.auto_companion_horses);
    ui_action("Follow Me", companions_follow);
    ui_action("Hold Position", companions_hold);
    ui_action("Attack Nearest Hostiles", companions_attack);
    ui_action("Heal / Revive Companions", companions_heal);
    ui_action("Dismiss All", companions_dismiss_all);
}

// ---- [4] Horse & Stable ----
static void page_spawn_horse(void) {
    ui_title("Spawn Rare Horse");
    ui_scroll_opt("Horse", &s_rareHorseIdx, kRareHorseLabels, COUNT_OF(kRareHorses));
    ui_action("Spawn Rare Horse (bond level 4 if Auto-Bond on)", act_spawn_rare_horse);
}
static void page_horse(void) {
    ui_title("4. Horse & Stable");
    ui_toggle("Horse God Mode", &g_feat.horse_god);
    ui_toggle("Infinite Horse Stamina", &g_feat.horse_inf_stamina);
    ui_toggle("Auto-Refill Horse Cores", &g_feat.horse_refill_cores);
    ui_toggle("Super Horse Speed", &g_feat.horse_super_speed);
    ui_toggle("Auto-Bond Level 4", &g_feat.auto_bond_max);
    ui_action("Clean & Brush Horse", action_clean_horse);
    ui_action("Teleport Horse to Player", action_teleport_horse);
    ui_action("Bond Current Horse to Level 4", action_horse_bond_max);
    ui_submenu("Spawn Rare Story & RDO Horses", page_spawn_horse);
}

// ---- [5] Offline RDO & Story Mission Tester ----
static void page_story_scripts(void) {
    ui_title("Story Mission Launcher");
    ui_scroll_opt("Story Script", &s_storyScriptIdx, kStoryScriptLabels, COUNT_OF(kStoryScripts));
    ui_action("Start Story Script (offline)", act_start_story_script);
}
static void page_rdo_scripts(void) {
    ui_title("Offline RDO Scripts");
    ui_scroll_opt("RDO Script", &s_rdoScriptIdx, kRdoScriptLabels, COUNT_OF(kRdoOfflineScripts));
    ui_action("Start Offline RDO Script", act_start_rdo_script);
}
static void page_rdo_sandbox(void) {
    ui_title("Offline RDO Sandbox");
    ui_action("Switch to RDO MP Male", rdo_switch_to_mp_male);
    ui_action("Switch to RDO MP Female", rdo_switch_to_mp_female);
    ui_action("Give Offline RDO Weapons & Ammo", rdo_give_weapons_and_ammo);
    ui_action("Spawn RDO Horse", rdo_spawn_horse);
    ui_action("Spawn Bounty Hunters + Wanted 2", rdo_spawn_bounty_hunters);
    ui_action("Spawn Offline Camp Setup", rdo_spawn_camp);
}
static void page_missions(void) {
    ui_title("5. Missions & RDO Offline");
    ui_submenu("Story Chapter & Mission Launcher", page_story_scripts);
    ui_submenu("Offline RDO Script Launcher", page_rdo_scripts);
    ui_submenu("Offline RDO Sandbox Mode", page_rdo_sandbox);
    ui_action("Clear / Skip Current Objective (UILOG)", missions_clear_objective);
    ui_action("Mark Last Script Mission Complete", missions_mark_last_complete);
    ui_action("Clear Mission Area (50m)", action_clear_area);
    ui_action("Refill All Cores & Ammo", rdo_refill_all);
}

// ---- [6] Vehicle & Wagon Spawner ----
static void page_vehicle_spawn(void) {
    ui_title("Spawn Vehicle / Wagon");
    ui_scroll_opt("Vehicle", &s_vehicleIdx, kVehicleLabels, COUNT_OF(kVehicles));
    ui_action("Spawn Vehicle", act_spawn_vehicle);
}
static void page_vehicles(void) {
    ui_title("6. Vehicle & Wagon Spawner");
    ui_submenu("Spawn Wagon / Watercraft / Train", page_vehicle_spawn);
    ui_toggle("Vehicle God Mode", &g_feat.vehicle_god);
    ui_toggle("R2 Speed Boost", &g_feat.vehicle_speed_boost);
    ui_toggle("Auto-Repair", &g_feat.vehicle_auto_repair);
    ui_scroll_int("Vehicle Tint", &g_feat.vehicle_tint, 0, 15, 1);
    ui_action("Apply Custom Tint", action_apply_vehicle_tint);
    ui_action("Repair Current / Last Vehicle", action_vehicle_repair);
    ui_action("Clear All Spawned Entities", spawner_clear_all);
}

// ---- [7] World, Weather & Time ----
static void page_world(void) {
    ui_title("7. World, Weather & Time");
    ui_scroll_int("Hour (00-23)", &g_feat.hour, 0, 23, 1);
    ui_scroll_int("Minute (00-59)", &g_feat.minute, 0, 59, 1);
    ui_action("Apply Time", action_apply_time);
    ui_toggle("Freeze Time", &g_feat.freeze_time);
    ui_action("Sync to System Clock", action_sync_system_clock);
    ui_scroll_opt("Weather", &g_feat.weather_idx, kWeatherLabels, COUNT_OF(kWeathers));
    ui_action("Apply Weather", action_apply_weather);
    ui_toggle("Lock Weather", &g_feat.lock_weather);
    ui_scroll_opt("Gravity", &g_feat.gravity_mode, kGravityLabels, 3);
    ui_toggle("Blackout Mode", &g_feat.blackout);
    ui_action("Clear Area (50m)", action_clear_area);
}

// ---- [8] Teleport Manager ----
static void page_teleport_presets(void) {
    ui_title("Preset Locations");
    ui_scroll_opt("Location", &s_teleportIdx, kTeleportLabels, COUNT_OF(kTeleports));
    ui_action("Teleport to Location", act_teleport_preset);
}
static void page_teleports(void) {
    ui_title("8. Teleport Manager");
    ui_action("Teleport to Waypoint", teleports_to_waypoint);
    ui_action("Teleport Forward (2.5m step)", teleports_forward);
    ui_submenu("Preset Locations (18)", page_teleport_presets);
    ui_toggle("Free Cam / Noclip Mode", &g_feat.noclip);
}

// ---- [9] Ped & Animal Spawner ----
static void page_legendary(void) {
    ui_title("Legendary Animals");
    ui_scroll_opt("Animal", &s_legendaryIdx, kLegendaryLabels, COUNT_OF(kLegendaryAnimals));
    ui_action("Spawn Legendary Animal", act_spawn_legendary);
}
static void page_npc_spawn(void) {
    ui_title("Spawn Story / RDO NPC");
    ui_scroll_opt("NPC Model", &g_feat.npc_model_idx, kNpcLabels, COUNT_OF(kNpcModels));
    ui_scroll_opt("Weapon", &g_feat.npc_weapon_idx, kNpcWeaponLabels, COUNT_OF(kNpcWeapons));
    ui_scroll_opt("Behavior", &g_feat.npc_behavior, kNpcBehaviorLabels, 3);
    ui_action("Spawn NPC", act_spawn_npc);
}
static void page_ped_spawner(void) {
    ui_title("9. Ped & Animal Spawner");
    ui_submenu("Legendary Animals (12)", page_legendary);
    ui_submenu("Story / RDO NPCs with Loadout", page_npc_spawn);
}

// ---- [10] Economy, Items & Unlocks ----
static void page_economy(void) {
    ui_title("10. Economy, Items & Unlocks");
    ui_action("Add Story Cash: $100", act_add_100);
    ui_action("Add Story Cash: $1,000", act_add_1000);
    ui_action("Add Story Cash: $10,000", act_add_10000);
    ui_action("Add Story Cash: $100,000", act_add_100000);
    ui_action("Reset Cash to $0", action_reset_cash);
    ui_action("Max All Satchel Items", action_max_satchel);
    ui_action("Unlock All Outfits", action_unlock_outfits);
    ui_action("Unlock Reinforced Equipment", action_unlock_reinforced);
    ui_action("Unlock Compendium Entries", action_unlock_compendium);
}

// ---- [11] Recovery, Debug & Menu Settings ----
static void page_recovery(void) {
    ui_title("11. Recovery, Debug & Settings");
    ui_toggle("Disable OOB / Guarma / New Austin Sniper", &g_feat.disable_oob_sniper);
    ui_toggle("Reveal Full Map (Clear Fog of War)", &g_feat.reveal_map);
    ui_toggle("Free Cam / Noclip Mode", &g_feat.noclip);
    ui_toggle("On-Screen Debug (Coords, FPS, Script)", &g_feat.show_debug);
    ui_scroll_opt("Menu Theme", &g_feat.menu_theme, kThemeLabels, 4);
    ui_scroll_int("Menu X Position", &g_feat.menu_x, 0, 30, 1);
    ui_scroll_int("Menu Y Position", &g_feat.menu_y, 0, 30, 1);
    ui_action("Save Config to INI", config_save);
    ui_action("Delete Config INI", config_delete);
    ui_action("Unload Plugin Safely", plugin_request_unload);
}

void pages_build_root(void) {
    ui_title("RDR2 Offline Sandbox v1.32");
    ui_submenu("1. Self & Player", page_player);
    ui_submenu("2. Weapons & Combat", page_weapons);
    ui_submenu("3. Gang & AI Companions", page_companions);
    ui_submenu("4. Horse & Stable", page_horse);
    ui_submenu("5. Missions & RDO Offline", page_missions);
    ui_submenu("6. Vehicle & Wagon Spawner", page_vehicles);
    ui_submenu("7. World, Weather & Time", page_world);
    ui_submenu("8. Teleport Manager", page_teleports);
    ui_submenu("9. Ped & Animal Spawner", page_ped_spawner);
    ui_submenu("10. Economy, Items & Unlocks", page_economy);
    ui_submenu("11. Recovery, Debug & Settings", page_recovery);
}
