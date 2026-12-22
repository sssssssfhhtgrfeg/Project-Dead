#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "config.h"
#include "cheats.h"
#include "menu_ui.h"

struct ConfigField { const char *name; size_t offset; };

static const ConfigField kFields[] = {
    { "god", offsetof(FeatureState, god) },
    { "semi_god", offsetof(FeatureState, semi_god) },
    { "inf_stamina", offsetof(FeatureState, inf_stamina) },
    { "inf_deadeye", offsetof(FeatureState, inf_deadeye) },
    { "inf_eagle_eye", offsetof(FeatureState, inf_eagle_eye) },
    { "never_wanted", offsetof(FeatureState, never_wanted) },
    { "super_run", offsetof(FeatureState, super_run) },
    { "super_run_speed", offsetof(FeatureState, super_run_speed) },
    { "super_jump", offsetof(FeatureState, super_jump) },
    { "no_ragdoll", offsetof(FeatureState, no_ragdoll) },
    { "invisibility", offsetof(FeatureState, invisibility) },
    { "off_radar", offsetof(FeatureState, off_radar) },
    { "wanted_level", offsetof(FeatureState, wanted_level) },
    { "infinite_ammo", offsetof(FeatureState, infinite_ammo) },
    { "no_reload", offsetof(FeatureState, no_reload) },
    { "explosive_ammo", offsetof(FeatureState, explosive_ammo) },
    { "fire_ammo", offsetof(FeatureState, fire_ammo) },
    { "lightning_ammo", offsetof(FeatureState, lightning_ammo) },
    { "teleport_gun", offsetof(FeatureState, teleport_gun) },
    { "delete_gun", offsetof(FeatureState, delete_gun) },
    { "launch_gun", offsetof(FeatureState, launch_gun) },
    { "one_hit_kill", offsetof(FeatureState, one_hit_kill) },
    { "rapid_fire", offsetof(FeatureState, rapid_fire) },
    { "max_accuracy", offsetof(FeatureState, max_accuracy) },
    { "horse_god", offsetof(FeatureState, horse_god) },
    { "horse_inf_stamina", offsetof(FeatureState, horse_inf_stamina) },
    { "horse_refill_cores", offsetof(FeatureState, horse_refill_cores) },
    { "horse_super_speed", offsetof(FeatureState, horse_super_speed) },
    { "auto_bond_max", offsetof(FeatureState, auto_bond_max) },
    { "companion_loadout", offsetof(FeatureState, companion_loadout) },
    { "auto_companion_horses", offsetof(FeatureState, auto_companion_horses) },
    { "weather_idx", offsetof(FeatureState, weather_idx) },
    { "lock_weather", offsetof(FeatureState, lock_weather) },
    { "hour", offsetof(FeatureState, hour) },
    { "minute", offsetof(FeatureState, minute) },
    { "freeze_time", offsetof(FeatureState, freeze_time) },
    { "gravity_mode", offsetof(FeatureState, gravity_mode) },
    { "blackout", offsetof(FeatureState, blackout) },
    { "vehicle_god", offsetof(FeatureState, vehicle_god) },
    { "vehicle_speed_boost", offsetof(FeatureState, vehicle_speed_boost) },
    { "vehicle_auto_repair", offsetof(FeatureState, vehicle_auto_repair) },
    { "vehicle_tint", offsetof(FeatureState, vehicle_tint) },
    { "npc_model_idx", offsetof(FeatureState, npc_model_idx) },
    { "npc_weapon_idx", offsetof(FeatureState, npc_weapon_idx) },
    { "npc_behavior", offsetof(FeatureState, npc_behavior) },
    { "disable_oob_sniper", offsetof(FeatureState, disable_oob_sniper) },
    { "reveal_map", offsetof(FeatureState, reveal_map) },
    { "noclip", offsetof(FeatureState, noclip) },
    { "show_debug", offsetof(FeatureState, show_debug) },
    { "menu_theme", offsetof(FeatureState, menu_theme) },
    { "menu_x", offsetof(FeatureState, menu_x) },
    { "menu_y", offsetof(FeatureState, menu_y) },
};

static int *field_ptr(const ConfigField &f) {
    return (int *)((char *)&g_feat + f.offset);
}

void config_load(void) {
    FILE *f = fopen(CONFIG_PATH, "r");
    if (!f) return;
    cheats_defaults();
    char line[160];
    while (fgets(line, sizeof line, f)) {
        char key[80];
        int v = 0;
        if (sscanf(line, "%79[^= \t\r\n] = %d", key, &v) != 2) continue;
        for (unsigned i = 0; i < sizeof kFields / sizeof kFields[0]; i++) {
            if (strcmp(key, kFields[i].name) == 0) {
                *field_ptr(kFields[i]) = v;
                break;
            }
        }
    }
    fclose(f);
}

void config_save(void) {
    FILE *f = fopen(CONFIG_PATH, "w");
    if (!f) {
        ui_notify("config save failed (no write access)");
        return;
    }
    fprintf(f, "; RDR2 Offline Sandbox v1.32 config\n");
    for (unsigned i = 0; i < sizeof kFields / sizeof kFields[0]; i++)
        fprintf(f, "%s=%d\n", kFields[i].name, *field_ptr(kFields[i]));
    fclose(f);
    ui_notify("config saved to rdr2_custom_config.ini");
}

void config_delete(void) {
    remove(CONFIG_PATH);
    ui_notify("config deleted");
}
