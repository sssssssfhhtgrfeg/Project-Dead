// Host test: config save/load round trip through INI (no PS4 needed).
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "cheats.h"
#include "menu_ui.h"

FeatureState g_feat;
void cheats_defaults(void) {
    memset(&g_feat, 0, sizeof g_feat);
    g_feat.super_run_speed = 3;
    g_feat.hour = 12;
    g_feat.minute = 0;
    g_feat.companion_loadout = 0;
    g_feat.menu_theme = 0;
    g_feat.npc_behavior = 0;
}
void ui_notify(const char *msg) { (void)msg; }

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); g_fail++; } } while (0)

int main(void) {
    config_delete();
    cheats_defaults();

    g_feat.god = 1;
    g_feat.semi_god = 1;
    g_feat.inf_deadeye = 1;
    g_feat.never_wanted = 1;
    g_feat.super_run_speed = 5;
    g_feat.wanted_level = 3;
    g_feat.explosive_ammo = 1;
    g_feat.lightning_ammo = 1;
    g_feat.delete_gun = 1;
    g_feat.horse_god = 1;
    g_feat.auto_bond_max = 1;
    g_feat.companion_loadout = 3;
    g_feat.auto_companion_horses = 1;
    g_feat.weather_idx = 7;
    g_feat.lock_weather = 1;
    g_feat.hour = 23;
    g_feat.minute = 59;
    g_feat.gravity_mode = 2;
    g_feat.vehicle_god = 1;
    g_feat.vehicle_tint = 9;
    g_feat.npc_model_idx = 5;
    g_feat.npc_weapon_idx = 4;
    g_feat.npc_behavior = 2;
    g_feat.disable_oob_sniper = 1;
    g_feat.show_debug = 1;
    g_feat.menu_theme = 2;
    g_feat.menu_x = 12;
    g_feat.menu_y = 7;
    config_save();

    memset(&g_feat, 0xAA, sizeof g_feat);
    config_load();
    CHECK(g_feat.god == 1, "god loaded");
    CHECK(g_feat.semi_god == 1, "semi_god loaded");
    CHECK(g_feat.inf_deadeye == 1, "inf_deadeye loaded");
    CHECK(g_feat.never_wanted == 1, "never_wanted loaded");
    CHECK(g_feat.super_run_speed == 5, "super_run_speed loaded");
    CHECK(g_feat.wanted_level == 3, "wanted_level loaded");
    CHECK(g_feat.explosive_ammo == 1 && g_feat.lightning_ammo == 1 && g_feat.delete_gun == 1, "weapon toggles loaded");
    CHECK(g_feat.horse_god == 1 && g_feat.auto_bond_max == 1, "horse toggles loaded");
    CHECK(g_feat.companion_loadout == 3 && g_feat.auto_companion_horses == 1, "companion settings loaded");
    CHECK(g_feat.weather_idx == 7 && g_feat.lock_weather == 1, "weather loaded");
    CHECK(g_feat.hour == 23 && g_feat.minute == 59 && g_feat.gravity_mode == 2, "time / gravity loaded");
    CHECK(g_feat.vehicle_god == 1 && g_feat.vehicle_tint == 9, "vehicle settings loaded");
    CHECK(g_feat.npc_model_idx == 5 && g_feat.npc_weapon_idx == 4 && g_feat.npc_behavior == 2, "npc settings loaded");
    CHECK(g_feat.disable_oob_sniper == 1 && g_feat.show_debug == 1, "debug settings loaded");
    CHECK(g_feat.menu_theme == 2 && g_feat.menu_x == 12 && g_feat.menu_y == 7, "menu settings loaded");
    CHECK(g_feat.noclip == 0 && g_feat.god == 1, "unset keys stay default");

    // unknown keys and junk lines must be ignored
    FILE *f = fopen(CONFIG_PATH, "w");
    CHECK(f != NULL, "write corrupt config");
    if (f) {
        fprintf(f, "god=abc\nhour=5\nunknown_key=123\n# comment\n\nminute = 42\nmenu_theme=99\n");
        fclose(f);
    }
    config_load();
    CHECK(g_feat.hour == 5, "valid key parsed after junk");
    CHECK(g_feat.minute == 42, "whitespace around = accepted");
    CHECK(g_feat.god == 0, "non-numeric value ignored, default kept");
    CHECK(g_feat.menu_theme == 99, "raw value kept (clamped later at runtime)");

    config_delete();
    puts(g_fail ? "config tests: FAILED" : "config tests: ok");
    return g_fail ? 1 : 0;
}
