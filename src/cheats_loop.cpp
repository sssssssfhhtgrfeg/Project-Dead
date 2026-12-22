#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "cheats.h"
#include "config.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "menu_ui.h"
#include "companions.h"
#include "spawner.h"
#include "teleports.h"
#include "missions_rdo_offline.h"

FeatureState g_feat;

static bool s_active = true;
static uint32_t s_defaultModel = 0;
static uint32_t s_pendingModel = 0;
static int s_pendingModelFrames = 0;

#define ADD_REASON_DEFAULT 0x2CD419DCu
#define FIRING_PATTERN_FULL_AUTO 0xC6EE6B4Cu
#define PRF_INFINITE_STAMINA 6
#define STAT_HASH_HONOR_CURRENT 0x89587B4Eu
#define GLOBAL_HONOR_INDEX 11170
#define GLOBAL_HONOR_UNLOCK_INDEX 7898
#define HONOR_WIDE_RANGE_BIT 6
#define HONOR_NARROW_LIMIT 240
#define HONOR_WIDE_LIMIT 320

// EU (CUSA08519) script VM global block table offsets (from the base repo)
#define OFF_GLOBAL_BLOCK_TABLE_EU  0x940F7B8ULL
#define OFF_GLOBAL_BLOCK_LOADED_EU 0x940F9B8ULL
#define GLOBAL_BLOCK_SHIFT 18
#define GLOBAL_BLOCK_MASK  0x3FFFFu
#define GLOBAL_BLOCK_COUNT 64

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void cheats_defaults(void) {
    memset(&g_feat, 0, sizeof g_feat);
    g_feat.super_run_speed = 3;
    g_feat.hour = 12;
    g_feat.minute = 0;
    g_feat.companion_loadout = 0;
    g_feat.menu_theme = 0;
    g_feat.npc_behavior = 0;
}

// ---- player / ped protection ----
void set_entity_god(int entity, int on) {
    if (!entity_exists(entity)) return;
    NCall(NAT_SET_ENTITY_INVINCIBLE, (uint32_t)entity, on ? (uint32_t)1 : (uint32_t)0);
    NCall(NAT_SET_ENTITY_CAN_BE_DAMAGED, (uint32_t)entity, on ? (uint32_t)0 : (uint32_t)1);
    NCall(NAT_SET_ENTITY_PROOFS, (uint32_t)entity, on ? (uint32_t)0xFFFFFFFFu : (uint32_t)0,
          on ? (uint32_t)1 : (uint32_t)0);
}

struct PedProtection { int ped, god, stamina; };
static PedProtection s_playerProt, s_horseProt;
static int s_godPlayer = -1;
static int s_visionPlayer = -1;

static void apply_ped_protection(PedProtection *st, int ped, int god, int stamina) {
    if (st->ped != ped) {
        if (entity_exists(st->ped)) {
            if (st->god) set_entity_god(st->ped, 0);
            if (st->stamina)
                NCall(NAT_SET_PED_RESET_FLAG, (uint32_t)st->ped, (uint32_t)PRF_INFINITE_STAMINA, (uint32_t)0);
        }
        st->ped = ped;
        st->god = 0;
        st->stamina = 0;
    }
    if (!ped) return;
    if (god || st->god) set_entity_god(ped, god ? 1 : 0);
    if (stamina || st->stamina)
        NCall(NAT_SET_PED_RESET_FLAG, (uint32_t)ped, (uint32_t)PRF_INFINITE_STAMINA,
              stamina ? (uint32_t)1 : (uint32_t)0);
    st->god = god;
    st->stamina = stamina;
}

// ---- global slots (honor, sniper) : only available on CUSA08519 ----
static volatile int *global_slot(int index) {
    if (!g_base || !native_is_eu()) return 0;
    uint32_t block = (uint32_t)index >> GLOBAL_BLOCK_SHIFT;
    const volatile uint8_t *loaded =
        (const volatile uint8_t *)(uintptr_t)(g_base + OFF_GLOBAL_BLOCK_LOADED_EU);
    const volatile uint64_t *table =
        (const volatile uint64_t *)(uintptr_t)(g_base + OFF_GLOBAL_BLOCK_TABLE_EU);
    if (block >= GLOBAL_BLOCK_COUNT || !loaded[block]) return 0;
    uint64_t data = table[block];
    if (!data) return 0;
    return (volatile int *)(uintptr_t)(data + (uint32_t)(index & GLOBAL_BLOCK_MASK) * 8);
}

bool global_slot_write(int index, int value) {
    volatile int *slot = global_slot(index);
    if (!slot) return false;
    *slot = value;
    return true;
}

int global_slot_read(int index) {
    volatile int *slot = global_slot(index);
    return slot ? *slot : 0;
}

static int honor_limit(void) {
    volatile int *unlock = global_slot(GLOBAL_HONOR_UNLOCK_INDEX);
    if (!unlock) return HONOR_NARROW_LIMIT;
    return (*unlock & (1 << HONOR_WIDE_RANGE_BIT)) ? HONOR_WIDE_LIMIT : HONOR_NARROW_LIMIT;
}

static void honor_stat_write(int value) {
    uint64_t stat_id[2] = { STAT_HASH_HONOR_CURRENT, 0 };
    NCall(NAT_STAT_ID_SET_INT, ptrbits(stat_id), (uint32_t)value, (uint32_t)1);
}

static void honor_write(int value, bool widen) {
    if (!native_is_eu()) { ui_notify("honor: EU CUSA08519 global offsets only"); return; }
    volatile int *unlock = global_slot(GLOBAL_HONOR_UNLOCK_INDEX);
    if (unlock && widen) *unlock |= (1 << HONOR_WIDE_RANGE_BIT);
    int limit = honor_limit();
    if (value > limit) value = limit;
    if (value < -limit) value = -limit;
    volatile int *slot = global_slot(GLOBAL_HONOR_INDEX);
    if (!slot) { ui_notify("honor: save not loaded yet"); return; }
    *slot = value;
    honor_stat_write(value);
    char msg[64];
    snprintf(msg, sizeof msg, "honor set to %d", value);
    ui_notify(msg);
}

// ---- per-frame apply ----
void cheats_apply_all(void) {
    if (!g_base) return;
    static FeatureState prev;
    static int prevClip = 0;

    // clamp config-fed scrollers
    g_feat.super_run_speed = clampi(g_feat.super_run_speed, 1, 5);
    g_feat.wanted_level = clampi(g_feat.wanted_level, 0, 5);
    g_feat.hour = clampi(g_feat.hour, 0, 23);
    g_feat.minute = clampi(g_feat.minute, 0, 59);
    g_feat.weather_idx = clampi(g_feat.weather_idx, 0, COUNT_OF(kWeathers) - 1);
    g_feat.gravity_mode = clampi(g_feat.gravity_mode, 0, 2);
    g_feat.menu_theme = clampi(g_feat.menu_theme, 0, 3);
    g_feat.menu_x = clampi(g_feat.menu_x, 0, 30);
    g_feat.menu_y = clampi(g_feat.menu_y, 0, 30);
    g_feat.npc_model_idx = clampi(g_feat.npc_model_idx, 0, COUNT_OF(kNpcModels) - 1);
    g_feat.npc_weapon_idx = clampi(g_feat.npc_weapon_idx, 0, COUNT_OF(kNpcWeapons) - 1);
    g_feat.npc_behavior = clampi(g_feat.npc_behavior, 0, 2);
    g_feat.companion_loadout = clampi(g_feat.companion_loadout, 0, COUNT_OF(kLoadoutWeapons) - 1);
    g_feat.vehicle_tint = clampi(g_feat.vehicle_tint, 0, 15);

    int player = player_id();
    int ped = player_ped();

    // ---- player protection ----
    if (entity_exists(ped)) {
        if (!s_defaultModel)
            s_defaultModel = (uint32_t)NCall(NAT_GET_ENTITY_MODEL, (uint32_t)ped);
        if (s_godPlayer >= 0 && (!g_feat.god || s_godPlayer != player)) {
            NCall(NAT_SET_PLAYER_INVINCIBLE, (uint32_t)s_godPlayer, (uint32_t)0);
            s_godPlayer = -1;
        }
        if (g_feat.god) {
            NCall(NAT_SET_PLAYER_INVINCIBLE, (uint32_t)player, (uint32_t)1);
            s_godPlayer = player;
        }
    }
    apply_ped_protection(&s_playerProt, ped, g_feat.god, g_feat.inf_stamina);

    if (entity_exists(ped)) {
        // semi-god: auto-refill health, stamina, deadeye cores and bars every frame
        if (g_feat.semi_god) {
            int maxHealth = (int)NCall(NAT_GET_ENTITY_MAX_HEALTH, (uint32_t)ped, (uint32_t)0);
            if (maxHealth <= 0) maxHealth = 100;
            NCall(NAT_SET_ENTITY_HEALTH, (uint32_t)ped, (uint32_t)maxHealth, (uint32_t)0);
            for (uint32_t core = 0; core < 3; core++)
                NCall(NAT_SET_ATTRIBUTE_CORE_VALUE, (uint32_t)ped, core, (uint32_t)100);
            NCall(NAT_RESTORE_PLAYER_STAMINA, (uint32_t)player, fbits(100.0f));
            NCall(NAT_SPECIAL_ABILITY_RESTORE_OUTER_RING, (uint32_t)player, fbits(100.0f));
            NCall(NAT_SPECIAL_ABILITY_RESTORE_BY_AMOUNT, (uint32_t)player, fbits(100.0f),
                  (uint32_t)0, (uint32_t)0, (uint32_t)0);
        }

        // infinite deadeye / eagle eye share the engine's trail-vision flag
        int vision = g_feat.inf_deadeye || g_feat.inf_eagle_eye;
        if (vision) {
            if (s_visionPlayer >= 0 && s_visionPlayer != player) {
                NCall(NAT_MODIFY_INFINITE_TRAIL_VISION, (uint32_t)s_visionPlayer, (uint32_t)0);
                s_visionPlayer = -1;
            }
            if (s_visionPlayer != player) {
                NCall(NAT_MODIFY_INFINITE_TRAIL_VISION, (uint32_t)player, (uint32_t)1);
                s_visionPlayer = player;
            }
            if (g_feat.inf_deadeye) {
                NCall(NAT_SET_ATTRIBUTE_CORE_VALUE, (uint32_t)ped, (uint32_t)2, (uint32_t)100);
                NCall(NAT_SPECIAL_ABILITY_RESTORE_BY_AMOUNT, (uint32_t)player, fbits(100.0f),
                      (uint32_t)0, (uint32_t)0, (uint32_t)0);
            }
            if (g_feat.inf_eagle_eye)
                NCall(NAT_SET_ATTRIBUTE_CORE_VALUE, (uint32_t)ped, (uint32_t)2, (uint32_t)100);
        } else if (s_visionPlayer >= 0) {
            NCall(NAT_MODIFY_INFINITE_TRAIL_VISION, (uint32_t)s_visionPlayer, (uint32_t)0);
            s_visionPlayer = -1;
        }

        // super run: forward impulse while actually running/sprinting
        if (g_feat.super_run &&
            !NCall(NAT_IS_PED_RAGDOLL, (uint32_t)ped) &&
            (NCall(NAT_IS_PED_RUNNING, (uint32_t)ped) || NCall(NAT_IS_PED_SPRINTING, (uint32_t)ped))) {
            float impulse = 6.0f + 6.0f * (float)g_feat.super_run_speed;
            NCall(NAT_APPLY_FORCE_TO_ENTITY, (uint32_t)ped, (uint32_t)1, fbits(0.0f), fbits(impulse),
                  fbits(0.0f), fbits(0.0f), fbits(0.0f), fbits(0.0f), (uint32_t)1, (uint32_t)1,
                  (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)1);
        }
        if (g_feat.super_jump)
            NCall(NAT_SET_SUPER_JUMP_THIS_FRAME, (uint32_t)player);

        // no ragdoll / seatbelt
        if (g_feat.no_ragdoll || prev.no_ragdoll) {
            uint32_t on = g_feat.no_ragdoll ? 1u : 0u;
            NCall(NAT_SET_PED_CAN_RAGDOLL, (uint32_t)ped, on);
            NCall(NAT_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE, (uint32_t)ped, g_feat.no_ragdoll ? 0u : 1u);
        }

        // invisibility
        if (g_feat.invisibility) NCall(NAT_SET_ENTITY_VISIBLE, (uint32_t)ped, (uint32_t)0);
        else if (prev.invisibility) NCall(NAT_SET_ENTITY_VISIBLE, (uint32_t)ped, (uint32_t)1);
    }

    // never wanted
    if (g_feat.never_wanted) {
        if (!prev.never_wanted) {
            NCall(NAT_SET_MAX_WANTED_LEVEL, (uint32_t)0);
            NCall(NAT_SET_DISABLE_PLAYER_WANTED_LEVEL, (uint32_t)player, (uint32_t)1);
            NCall(NAT_SET_LAW_DISABLED, (uint32_t)1);
            NCall(NAT_CLEAR_PLAYER_WANTED_LEVEL, (uint32_t)player);
            NCall(NAT_CLEAR_PLAYER_PAST_CRIMES, (uint32_t)player);
        }
        NCall(NAT_CLEAR_WANTED_SCORE, (uint32_t)player);
    } else if (prev.never_wanted) {
        NCall(NAT_SET_MAX_WANTED_LEVEL, (uint32_t)6);
        NCall(NAT_SET_DISABLE_PLAYER_WANTED_LEVEL, (uint32_t)player, (uint32_t)0);
        NCall(NAT_SET_LAW_DISABLED, (uint32_t)0);
    }

    // off radar
    if (g_feat.off_radar) NCall(NAT_SET_EVERYONE_IGNORE_PLAYER, (uint32_t)player, (uint32_t)1);
    else if (prev.off_radar) NCall(NAT_SET_EVERYONE_IGNORE_PLAYER, (uint32_t)player, (uint32_t)0);

    // pending player model swap
    if (s_pendingModel) {
        if (NCall(NAT_HAS_MODEL_LOADED, s_pendingModel)) {
            NCall(NAT_SET_PLAYER_MODEL, (uint32_t)player, s_pendingModel, (uint32_t)1);
            NCall(NAT_SET_MODEL_AS_NO_LONGER_NEEDED, s_pendingModel);
            s_pendingModel = 0;
            s_pendingModelFrames = 0;
            ui_notify("player model changed");
        } else {
            s_pendingModelFrames++;
            if ((s_pendingModelFrames % 30) == 0) NCall(NAT_REQUEST_MODEL, s_pendingModel, (uint32_t)1);
            if (s_pendingModelFrames > 600) {
                s_pendingModel = 0;
                s_pendingModelFrames = 0;
                ui_notify("player model failed to load");
            }
        }
    }

    // ---- weapons & combat ----
    if (entity_exists(ped)) {
        int infClip = g_feat.infinite_ammo || g_feat.no_reload;
        if (infClip || prevClip)
            NCall(NAT_SET_PED_INFINITE_AMMO_CLIP, (uint32_t)ped, infClip ? (uint32_t)1 : (uint32_t)0);
        if (g_feat.infinite_ammo) {
            for (int i = 0; i < COUNT_OF(kWeaponNames); i++)
                NCall(NAT_SET_PED_INFINITE_AMMO, (uint32_t)ped, (uint32_t)1, joaat(kWeaponNames[i]));
        } else if (prev.infinite_ammo) {
            for (int i = 0; i < COUNT_OF(kWeaponNames); i++)
                NCall(NAT_SET_PED_INFINITE_AMMO, (uint32_t)ped, (uint32_t)0, joaat(kWeaponNames[i]));
        }
        prevClip = infClip;

        if (g_feat.one_hit_kill)
            NCall(NAT_SET_PLAYER_WEAPON_DAMAGE_MODIFIER, (uint32_t)player, fbits(1000.0f));
        else if (prev.one_hit_kill)
            NCall(NAT_SET_PLAYER_WEAPON_DAMAGE_MODIFIER, (uint32_t)player, fbits(1.0f));

        if (g_feat.rapid_fire) {
            NCall(NAT_SET_PED_SHOOT_RATE, (uint32_t)ped, (uint32_t)1000);
            NCall(NAT_SET_PED_FIRING_PATTERN, (uint32_t)ped, (uint32_t)FIRING_PATTERN_FULL_AUTO);
        }

        if (g_feat.max_accuracy) {
            NCall(NAT_SET_PLAYER_TOTAL_ACCURACY_MODIFIER, (uint32_t)player, fbits(100.0f));
            NCall(NAT_SET_PED_ACCURACY, (uint32_t)ped, (uint32_t)100);
        } else if (prev.max_accuracy) {
            NCall(NAT_SET_PLAYER_TOTAL_ACCURACY_MODIFIER, (uint32_t)player, fbits(1.0f));
        }
    }

    // impact-triggered ammo effects: dedupe on the last impact coordinate
    {
        static float ilx, ily, ilz;
        static int iPrimed = 0, iAnyPrev = 0;
        bool anyImpact = g_feat.explosive_ammo || g_feat.fire_ammo || g_feat.lightning_ammo || g_feat.teleport_gun;
        if (anyImpact && entity_exists(ped)) {
            if (!iAnyPrev) iPrimed = 0;
            ScrVec3 c;
            memset(&c, 0, sizeof c);
            int hit = (int)NCall(NAT_GET_PED_LAST_WEAPON_IMPACT_COORD, (uint32_t)ped, ptrbits(&c));
            if (hit && (!iPrimed || c.x != ilx || c.y != ily || c.z != ilz)) {
                if (iPrimed) {
                    if (g_feat.explosive_ammo)
                        NCall(NAT_ADD_OWNED_EXPLOSION, (uint32_t)ped, fbits(c.x), fbits(c.y), fbits(c.z),
                              (uint32_t)25, fbits(1.0f), (uint32_t)1, (uint32_t)0, fbits(1.0f));
                    if (g_feat.fire_ammo)
                        NCall(NAT_ADD_OWNED_EXPLOSION, (uint32_t)ped, fbits(c.x), fbits(c.y), fbits(c.z),
                              (uint32_t)4, fbits(1.0f), (uint32_t)1, (uint32_t)0, fbits(1.0f));
                    if (g_feat.lightning_ammo) {
                        NCall(NAT_FORCE_LIGHTNING_FLASH_AT_COORDS, fbits(c.x), fbits(c.y), fbits(c.z), fbits(1.0f));
                        NCall(NAT_ADD_OWNED_EXPLOSION, (uint32_t)ped, fbits(c.x), fbits(c.y), fbits(c.z),
                              (uint32_t)25, fbits(1.0f), (uint32_t)1, (uint32_t)0, fbits(1.0f));
                    }
                    if (g_feat.teleport_gun)
                        NCall(NAT_SET_ENTITY_COORDS, (uint32_t)ped, fbits(c.x), fbits(c.y), fbits(c.z + 1.0f),
                              (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
                }
                ilx = c.x; ily = c.y; ilz = c.z;
                iPrimed = 1;
            }
        } else {
            iPrimed = 0;
        }
        iAnyPrev = anyImpact ? 1 : 0;
    }

    // delete gun / gravity launch gun: on each new trigger press, raycast from the camera
    if ((g_feat.delete_gun || g_feat.launch_gun) && entity_exists(ped)) {
        int fireNow = (int)NCall(NAT_IS_DISABLED_CONTROL_JUST_PRESSED, (uint32_t)0, joaat("INPUT_ATTACK"));
        if (fireNow) {
            Vec3 end;
            int ent = 0;
            if (teleports_aim_raycast(&end, &ent) && ent && ent != ped) {
                int mount = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
                int veh = (int)NCall(NAT_GET_VEHICLE_PED_IS_USING, (uint32_t)ped);
                if (ent != mount && ent != veh && !companions_is_companion(ent)) {
                    if (g_feat.delete_gun) {
                        int local = ent;
                        NCall(NAT_DELETE_ENTITY, ptrbits(&local));
                    } else if (g_feat.launch_gun) {
                        NCall(NAT_APPLY_FORCE_TO_ENTITY, (uint32_t)ent, (uint32_t)1, fbits(0.0f), fbits(0.0f),
                              fbits(35.0f), fbits(0.0f), fbits(0.0f), fbits(0.0f), (uint32_t)0, (uint32_t)0,
                              (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)1);
                    }
                }
            }
        }
    }

    // ---- horse & stable ----
    {
        int anyHorse = g_feat.horse_god || g_feat.horse_inf_stamina || g_feat.horse_refill_cores ||
                       g_feat.horse_super_speed || g_feat.auto_bond_max ||
                       prev.horse_god || prev.horse_inf_stamina;
        int mount = 0;
        if (anyHorse && entity_exists(ped) && NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped))
            mount = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
        int protectedHorse = mount;
        if (!protectedHorse && anyHorse && entity_exists(ped)) {
            protectedHorse = s_horseProt.ped;
            if (!entity_exists(protectedHorse))
                protectedHorse = (int)NCall(NAT_GET_SADDLE_HORSE_FOR_PLAYER, (uint32_t)player);
        }
        apply_ped_protection(&s_horseProt, protectedHorse, g_feat.horse_god, g_feat.horse_inf_stamina);
        int h = mount ? mount : protectedHorse;
        if (h && entity_exists(h) && !NCall(NAT_IS_ENTITY_DEAD, (uint32_t)h)) {
            if (g_feat.horse_refill_cores) {
                for (uint32_t core = 0; core < 3; core++)
                    NCall(NAT_SET_ATTRIBUTE_CORE_VALUE, (uint32_t)h, core, (uint32_t)100);
            }
            if (g_feat.horse_super_speed &&
                !NCall(NAT_IS_PED_RAGDOLL, (uint32_t)h) &&
                (NCall(NAT_IS_PED_RUNNING, (uint32_t)h) || NCall(NAT_IS_PED_SPRINTING, (uint32_t)h))) {
                NCall(NAT_APPLY_FORCE_TO_ENTITY, (uint32_t)h, (uint32_t)1, fbits(0.0f), fbits(22.0f),
                      fbits(0.0f), fbits(0.0f), fbits(0.0f), fbits(0.0f), (uint32_t)1, (uint32_t)1,
                      (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)1);
            }
            if (g_feat.auto_bond_max) {
                NCall(NAT_SET_ATTRIBUTE_BASE_RANK, (uint32_t)h, (uint32_t)7, (uint32_t)4);
                NCall(NAT_SET_MOUNT_BONDING_LEVEL, (uint32_t)h, (uint32_t)4);
            }
        }
    }

    // ---- world, weather, time ----
    if (g_feat.freeze_time && !prev.freeze_time)
        NCall(NAT_PAUSE_CLOCK, (uint32_t)1, (uint32_t)0);
    else if (!g_feat.freeze_time && prev.freeze_time)
        NCall(NAT_PAUSE_CLOCK, (uint32_t)0, (uint32_t)0);

    {
        static int lockedIdx = -1;
        if (g_feat.lock_weather) {
            if (!prev.lock_weather || lockedIdx != g_feat.weather_idx) {
                uint32_t w = joaat(kWeathers[g_feat.weather_idx].weather);
                NCall(NAT_SET_CURR_WEATHER_STATE, w, w, fbits(0.0f), (uint32_t)1);
                NCall(NAT_SET_WEATHER_TYPE, w, (uint32_t)1, (uint32_t)1, (uint32_t)1, fbits(0.0f), (uint32_t)0);
                NCall(NAT_SET_WEATHER_TYPE_FROZEN, (uint32_t)1);
                lockedIdx = g_feat.weather_idx;
            }
        } else if (prev.lock_weather && lockedIdx >= 0) {
            NCall(NAT_SET_WEATHER_TYPE_FROZEN, (uint32_t)0);
            lockedIdx = -1;
        }
    }

    if (g_feat.blackout) {
        if (!prev.blackout) {
            NCall(NAT_DISPLAY_RADAR, (uint32_t)0);
            if (!g_feat.lock_weather) {
                uint32_t w = joaat("OVERCASTDARK");
                NCall(NAT_SET_CURR_WEATHER_STATE, w, w, fbits(0.0f), (uint32_t)1);
                NCall(NAT_SET_WEATHER_TYPE, w, (uint32_t)1, (uint32_t)1, (uint32_t)1, fbits(0.0f), (uint32_t)0);
            }
        }
    } else if (prev.blackout) {
        NCall(NAT_DISPLAY_RADAR, (uint32_t)1);
    }

    // gravity toggle: 0 normal, 1 low/moon, 2 zero
    if (entity_exists(ped)) {
        if (g_feat.gravity_mode != prev.gravity_mode) {
            if (g_feat.gravity_mode == 2) NCall(NAT_SET_PED_GRAVITY, (uint32_t)ped, (uint32_t)0);
            else if (prev.gravity_mode == 2) NCall(NAT_SET_PED_GRAVITY, (uint32_t)ped, (uint32_t)1);
        }
        if (g_feat.gravity_mode == 1) {
            NCall(NAT_APPLY_FORCE_TO_ENTITY, (uint32_t)ped, (uint32_t)1, fbits(0.0f), fbits(0.0f),
                  fbits(6.0f), fbits(0.0f), fbits(0.0f), fbits(0.0f), (uint32_t)1, (uint32_t)1,
                  (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)1);
        }
    }

    // reveal map (clear fog of war)
    if (g_feat.reveal_map) NCall(NAT_SET_MINIMAP_HIDE_FOW, (uint32_t)1);
    else if (prev.reveal_map) NCall(NAT_SET_MINIMAP_HIDE_FOW, (uint32_t)0);

    // disable out-of-bounds / Guarma / New Austin sniper (EU globals only)
    if (g_feat.disable_oob_sniper) {
        if (!native_is_eu()) {
            static bool warned = false;
            if (!warned) { ui_notify("OOB sniper disable: EU CUSA08519 only"); warned = true; }
        } else {
            global_slot_write(1934266 + 56, 1);
        }
    } else if (prev.disable_oob_sniper && native_is_eu()) {
        global_slot_write(1934266 + 56, 0);
    }

    // vehicles (god mode, R2 boost, auto-repair)
    spawner_apply_vehicle_cheats();

    prev = g_feat;

    build_debug_lines();
}

void cheats_disable_all(void) {
    g_feat.god = 0;
    g_feat.semi_god = 0;
    g_feat.inf_stamina = 0;
    g_feat.inf_deadeye = 0;
    g_feat.inf_eagle_eye = 0;
    g_feat.never_wanted = 0;
    g_feat.super_run = 0;
    g_feat.super_jump = 0;
    g_feat.no_ragdoll = 0;
    g_feat.invisibility = 0;
    g_feat.off_radar = 0;
    g_feat.infinite_ammo = 0;
    g_feat.no_reload = 0;
    g_feat.explosive_ammo = 0;
    g_feat.fire_ammo = 0;
    g_feat.lightning_ammo = 0;
    g_feat.teleport_gun = 0;
    g_feat.delete_gun = 0;
    g_feat.launch_gun = 0;
    g_feat.one_hit_kill = 0;
    g_feat.rapid_fire = 0;
    g_feat.max_accuracy = 0;
    g_feat.horse_god = 0;
    g_feat.horse_inf_stamina = 0;
    g_feat.horse_refill_cores = 0;
    g_feat.horse_super_speed = 0;
    g_feat.auto_bond_max = 0;
    g_feat.lock_weather = 0;
    g_feat.freeze_time = 0;
    g_feat.gravity_mode = 0;
    g_feat.blackout = 0;
    g_feat.vehicle_god = 0;
    g_feat.vehicle_speed_boost = 0;
    g_feat.vehicle_auto_repair = 0;
    g_feat.disable_oob_sniper = 0;
    g_feat.reveal_map = 0;
    g_feat.noclip = 0;
    g_feat.show_debug = 0;
    s_pendingModel = 0;
    s_pendingModelFrames = 0;
    // one apply pass turns every option off and lets the edge handlers restore state
    if (g_base) cheats_apply_all();
}

bool plugin_is_active(void) { return s_active; }
void plugin_set_active(bool on) { s_active = on; }

void plugin_request_unload(void) {
    config_save();
    cheats_disable_all();
    teleports_shutdown();
    companions_delete_all();
    spawner_clear_all();
    missions_clear_pending();
    ui_force_close();
    s_active = false;
}

bool security_online_detected(void) {
    if (!g_base) return false;
    if (native_has(NAT_NETWORK_IS_SESSION_STARTED) && NCall(NAT_NETWORK_IS_SESSION_STARTED)) return true;
    if (native_has(NAT_NETWORK_IS_IN_SESSION) && NCall(NAT_NETWORK_IS_IN_SESSION)) return true;
    return false;
}

bool security_engage_kill_switch(void) {
    cheats_disable_all();
    teleports_shutdown();
    companions_delete_all();
    spawner_clear_all();
    missions_clear_pending();
    ui_force_close();
    s_active = false;
    return true;
}

// ---- actions ----
void clean_ped_all(int ped) {
    if (!entity_exists(ped)) return;
    NCall(NAT_CLEAR_PED_ENV_DIRT, (uint32_t)ped);
    NCall(NAT_CLEAR_PED_DAMAGE_DECAL_BY_ZONE, (uint32_t)ped, (uint32_t)10, ptrbits("ALL"));
    NCall(NAT_CLEAR_PED_BLOOD_DAMAGE, (uint32_t)ped);
    NCall(NAT_CLEAR_PED_BLOOD_DAMAGE_FACIAL, (uint32_t)ped, (uint32_t)0);
    for (uint32_t z = 0; z < 10; z++)
        NCall(NAT_CLEAR_PED_BLOOD_DAMAGE_BY_ZONE, (uint32_t)ped, z);
    NCall(NAT_CLEAR_PED_WETNESS, (uint32_t)ped);
    NCall(NAT_SET_PED_DIRT_CLEANED, (uint32_t)ped, fbits(0.0f), (uint32_t)0xFFFFFFFFu,
          (uint32_t)1, (uint32_t)1);
    NCall(NAT_SET_PED_DAMAGE_CLEANLINESS, (uint32_t)ped, (uint32_t)2);
}

void action_clean_player(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    clean_ped_all(ped);
    ui_notify("player cleaned: blood, dirt and wetness removed");
}

void action_honor_max(void) { honor_write(HONOR_WIDE_LIMIT, true); }
void action_honor_min(void) { honor_write(-HONOR_WIDE_LIMIT, true); }

void action_apply_wanted_level(void) {
    int player = player_id();
    int lvl = clampi(g_feat.wanted_level, 0, 5);
    g_feat.wanted_level = lvl;
    NCall(NAT_SET_PLAYER_WANTED_LEVEL, (uint32_t)player, (uint32_t)lvl, (uint32_t)0);
    char msg[64];
    snprintf(msg, sizeof msg, "wanted level set to %d", lvl);
    ui_notify(msg);
}

void action_clear_wanted(void) {
    int player = player_id();
    NCall(NAT_CLEAR_PLAYER_WANTED_LEVEL, (uint32_t)player);
    NCall(NAT_CLEAR_WANTED_SCORE, (uint32_t)player);
    NCall(NAT_CLEAR_PLAYER_PAST_CRIMES, (uint32_t)player);
    NCall(NAT_SET_WANTED_SCORE, (uint32_t)player, (uint32_t)0);
    ui_notify("wanted level cleared");
}

void action_request_player_model(const char *name) {
    if (!name || !name[0]) return;
    s_pendingModel = joaat(name);
    s_pendingModelFrames = 0;
    NCall(NAT_REQUEST_MODEL, s_pendingModel, (uint32_t)1);
    ui_notify("loading player model...");
}

void action_restore_player_model(void) {
    if (s_defaultModel) {
        s_pendingModel = s_defaultModel;
        s_pendingModelFrames = 0;
        NCall(NAT_REQUEST_MODEL, s_pendingModel, (uint32_t)1);
        ui_notify("restoring default player skin...");
    } else {
        action_request_player_model("player_zero");
    }
}

static void give_one_weapon(int ped, uint32_t w, int ammo, int inHand) {
    NCall(NAT_GIVE_WEAPON_TO_PED, (uint32_t)ped, w, (uint32_t)ammo,
          inHand ? (uint32_t)1 : (uint32_t)0, inHand ? (uint32_t)0 : (uint32_t)1,
          (uint32_t)0, (uint32_t)0, fbits(0.5f), fbits(1.0f), (uint32_t)ADD_REASON_DEFAULT,
          (uint32_t)1, fbits(0.0f), (uint32_t)0);
    NCall(NAT_SET_PED_AMMO, (uint32_t)ped, w, (uint32_t)ammo);
}

void action_give_all_weapons(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    for (int i = 0; i < COUNT_OF(kWeaponNames); i++)
        give_one_weapon(ped, joaat(kWeaponNames[i]), 500, 0);
    for (int i = 0; i < COUNT_OF(kRdoWeaponNames); i++)
        give_one_weapon(ped, joaat(kRdoWeaponNames[i]), 500, 0);
    ui_notify("all story and offline RDO weapons given");
}

void action_fill_all_ammo(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    for (int i = 0; i < COUNT_OF(kWeaponNames); i++) {
        uint32_t w = joaat(kWeaponNames[i]);
        give_one_weapon(ped, w, 500, 0);
        NCall(NAT_ENABLE_ALL_SPECIAL_AMMO_FOR_PED, (uint32_t)ped, w);
        uint32_t at = (uint32_t)NCall(NAT_GET_PED_AMMO_TYPE_FROM_WEAPON, (uint32_t)ped, w);
        if (at) NCall(NAT_SET_PED_AMMO_BY_TYPE, (uint32_t)ped, at, (uint32_t)500);
        NCall(NAT_SET_PED_AMMO, (uint32_t)ped, w, (uint32_t)500);
    }
    ui_notify("ammo refilled for every weapon");
}

// ---- max upgrade all weapons (components from the base repo, rdr3_discoveries joaats) ----
static const uint32_t UC_CATTLEMAN[]   = { 0xDC341AAFu, 0x7FD24272u, 0x1B0D8E5Bu };
static const uint32_t UC_SCHOFIELD[]   = { 0xE4297827u, 0x3DC5FDB4u, 0x1AC7DA45u };
static const uint32_t UC_DBLACTION[]   = { 0xF3F3B915u, 0x12CCC827u, 0x07B98DFAu };
static const uint32_t UC_LEMAT[]       = { 0xDAF3F542u, 0xFFC04F8Cu, 0x1D3BC7CBu };
static const uint32_t UC_VOLCANIC[]    = { 0x060E9CC0u, 0x50751553u, 0x9F63E06Fu };
static const uint32_t UC_SEMIPISTOL[]  = { 0x1C1B73B5u, 0xAED91016u, 0x4996CF3Bu, 0x450D34A6u };
static const uint32_t UC_MAUSER[]      = { 0x23EEE15Du, 0xD530C2F5u, 0x1A81703Bu, 0xB668EC21u };
static const uint32_t UC_M1899[]       = { 0x6320A202u, 0xED5F4FD1u, 0x6E10FF97u, 0x1238DDA2u };
static const uint32_t UC_CARBINE[]     = { 0x8E4EEB68u, 0xBE847594u, 0x841D047Eu, 0xF0155D7Bu };
static const uint32_t UC_WINCHESTER[]  = { 0xC0039CB3u, 0x70E491BEu };
static const uint32_t UC_HENRY[]       = { 0x70659657u, 0xBA8F2CB4u };
static const uint32_t UC_EVANS[]       = { 0x992E47B8u, 0x19B9F165u };
static const uint32_t UC_SPRINGFIELD[] = { 0x65768D87u, 0x97DB6895u, 0x920B56D7u };
static const uint32_t UC_BOLTACTION[]  = { 0x4E58B5E0u, 0x4E2B941Cu, 0x920B56D7u };
static const uint32_t UC_VARMINT[]     = { 0xFCEE9E62u, 0x6F011007u, 0xB2B1CA8Du };
static const uint32_t UC_ROLLINGBLOCK[]= { 0x8D6E0798u, 0xDEE616DBu, 0x920B56D7u };
static const uint32_t UC_CARCANO[]     = { 0x570DC440u, 0xEE3095C6u, 0x82A9B7B5u };
static const uint32_t UC_SG_PUMP[]     = { 0xE8218EBCu, 0x16269609u, 0xADA238F1u, 0xF98B3538u };
static const uint32_t UC_SG_DOUBLE[]   = { 0xA1371765u, 0xA2909F48u, 0x575F58BEu, 0x2D6A1AFCu };
static const uint32_t UC_SG_SAWED[]    = { 0xF9AAA5A2u, 0xD2F83D2Du, 0xC69F8FC9u };
static const uint32_t UC_SG_REPEAT[]   = { 0x59D6C67Fu, 0x95688A19u, 0xE963C18Fu };
static const uint32_t UC_SG_SEMI[]     = { 0x79B1589Cu, 0xB57E782Du, 0x099EE88Fu };

struct WeaponUpgrade { uint32_t weapon; const uint32_t *comps; int n; };
#define UG(w, arr) { (w), (arr), COUNT_OF(arr) }
static const WeaponUpgrade kWeaponUpgrades[] = {
    UG(0x169F59F7u, UC_CATTLEMAN),   UG(0x7BBD1FF6u, UC_SCHOFIELD),
    UG(0x0797FBF5u, UC_DBLACTION),   UG(0x5B2D26B5u, UC_LEMAT),
    UG(0x020D13FFu, UC_VOLCANIC),    UG(0x657065D6u, UC_SEMIPISTOL),
    UG(0x8580C63Eu, UC_MAUSER),      UG(0x5B78B8DDu, UC_M1899),
    UG(0xF5175BA1u, UC_CARBINE),     UG(0xA84762ECu, UC_WINCHESTER),
    UG(0x95B24592u, UC_HENRY),       UG(0x7194721Eu, UC_EVANS),
    UG(0x63F46DE6u, UC_SPRINGFIELD), UG(0x772C8DD6u, UC_BOLTACTION),
    UG(0xDDF7BC1Eu, UC_VARMINT),     UG(0xE1D2B317u, UC_ROLLINGBLOCK),
    UG(0x53944780u, UC_CARCANO),     UG(0x31B7B9FEu, UC_SG_PUMP),
    UG(0x6DFA071Bu, UC_SG_DOUBLE),   UG(0x1765A8F8u, UC_SG_SAWED),
    UG(0x63CA782Au, UC_SG_REPEAT),   UG(0x6D9BB970u, UC_SG_SEMI),
};
#undef UG

void action_max_upgrade_weapons(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    for (int i = 0; i < COUNT_OF(kWeaponUpgrades); i++) {
        const WeaponUpgrade *u = &kWeaponUpgrades[i];
        give_one_weapon(ped, u->weapon, 500, 0);
        for (int j = 0; j < u->n; j++)
            NCall(NAT_GIVE_WEAPON_COMPONENT_TO_ENTITY, (uint32_t)ped, u->comps[j], u->weapon, (uint32_t)1);
    }
    ui_notify("weapons upgraded and refilled");
}

static int current_horse(int player, int ped) {
    int mount = 0;
    if (entity_exists(ped) && NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped))
        mount = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
    if (!entity_exists(mount))
        mount = (int)NCall(NAT_GET_SADDLE_HORSE_FOR_PLAYER, (uint32_t)player);
    return entity_exists(mount) ? mount : 0;
}

void action_clean_horse(void) {
    int h = current_horse(player_id(), player_ped());
    if (!h) { ui_notify("no horse found"); return; }
    clean_ped_all(h);
    ui_notify("horse cleaned and brushed");
}

void action_teleport_horse(void) { teleports_horse_to_player(); }

void action_horse_bond_max(void) {
    int h = current_horse(player_id(), player_ped());
    if (!h) { ui_notify("no horse found"); return; }
    NCall(NAT_SET_ATTRIBUTE_BASE_RANK, (uint32_t)h, (uint32_t)7, (uint32_t)4);
    NCall(NAT_SET_MOUNT_BONDING_LEVEL, (uint32_t)h, (uint32_t)4);
    ui_notify("horse bonding maxed (level 4)");
}

void action_apply_weather(void) {
    int wi = clampi(g_feat.weather_idx, 0, COUNT_OF(kWeathers) - 1);
    g_feat.weather_idx = wi;
    uint32_t w = joaat(kWeathers[wi].weather);
    NCall(NAT_SET_CURR_WEATHER_STATE, w, w, fbits(0.0f), (uint32_t)1);
    NCall(NAT_SET_WEATHER_TYPE, w, (uint32_t)1, (uint32_t)1, (uint32_t)1, fbits(0.0f), (uint32_t)0);
    char msg[96];
    snprintf(msg, sizeof msg, "weather set: %s", kWeathers[wi].label);
    ui_notify(msg);
}

void action_apply_time(void) {
    int h = clampi(g_feat.hour, 0, 23);
    int m = clampi(g_feat.minute, 0, 59);
    g_feat.hour = h;
    g_feat.minute = m;
    NCall(NAT_SET_CLOCK_TIME, (uint32_t)h, (uint32_t)m, (uint32_t)0);
    char msg[64];
    snprintf(msg, sizeof msg, "time set to %02d:%02d", h, m);
    ui_notify(msg);
}

void action_sync_system_clock(void) {
    time_t now = time(0);
    struct tm *lt = localtime(&now);
    if (!lt) { ui_notify("system clock unavailable"); return; }
    g_feat.hour = clampi(lt->tm_hour, 0, 23);
    g_feat.minute = clampi(lt->tm_min, 0, 59);
    NCall(NAT_SET_CLOCK_TIME, (uint32_t)g_feat.hour, (uint32_t)g_feat.minute, (uint32_t)0);
    char msg[64];
    snprintf(msg, sizeof msg, "time synced to system clock (%02d:%02d)", g_feat.hour, g_feat.minute);
    ui_notify(msg);
}

void action_clear_area(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    Vec3 c = entity_coords(ped);
    NCall(NAT_CLEAR_AREA, fbits(c.x), fbits(c.y), fbits(c.z), fbits(50.0f), (uint32_t)1);
    ui_notify("area cleared (50m)");
}

void action_add_cash(int dollars) {
    if (dollars <= 0) return;
    uint32_t cents = (uint32_t)dollars * 100u;
    NCall(NAT_MONEY_INCREMENT_CASH_BALANCE, cents, (uint32_t)ADD_REASON_DEFAULT);
    char msg[64];
    snprintf(msg, sizeof msg, "$%d added", dollars);
    ui_notify(msg);
}

void action_reset_cash(void) {
    int bal = (int)(uint32_t)NCall(NAT_MONEY_GET_CASH_BALANCE);
    if (bal > 0)
        NCall(NAT_MONEY_DECREMENT_CASH_BALANCE, (uint32_t)bal);
    ui_notify("cash reset to $0");
}

void action_max_satchel(void) {
    action_fill_all_ammo();
    rdo_refill_all();
    ui_notify("satchel supplies topped up (ammo, cores, consumables)");
}

static void unlock_set_flag(const char *setName) {
    NCall(NAT_UNLOCK_SET_UNLOCKED, joaat(setName), (uint32_t)1);
}

void action_unlock_outfits(void) {
    unlock_set_flag("UNLOCK_OUTFIT");
    unlock_set_flag("UNLOCK_WARDROBE");
    ui_notify("outfit unlocks requested (experimental)");
}

void action_unlock_reinforced(void) {
    unlock_set_flag("UNLOCK_REINFORCED_EQUIPMENT");
    ui_notify("reinforced equipment unlocks requested (experimental)");
}

void action_unlock_compendium(void) {
    uint32_t cat = joaat("ANIMALS");
    int n = (int)NCall(NAT_COMPENDIUM_GET_NUM_ENTRIES_IN_SUBCATEGORY, cat, (uint32_t)0);
    if (n > 0 && n <= 512) {
        for (int i = 0; i < n; i++) {
            int entry = (int)NCall(NAT_COMPENDIUM_GET_ENTRY_BY_INDEX_IN_SUBCATEGORY, cat,
                                   (uint32_t)0, (uint32_t)i);
            if (entry) NCall(NAT_COMPENDIUM_ANIMAL_SET_DISCOVERED, (uint32_t)entry);
        }
        ui_notify("compendium animal entries marked discovered");
    } else {
        unlock_set_flag("UNLOCK_COMPENDIUM");
        ui_notify("compendium unlock requested (experimental)");
    }
}

void build_debug_lines(void) {
    ui_clear_debug_lines();
    if (!g_feat.show_debug) return;
    char buf[160];
    int ped = player_ped();
    if (entity_exists(ped)) {
        Vec3 c = entity_coords(ped);
        snprintf(buf, sizeof buf, "X %.1f  Y %.1f  Z %.1f  H %.0f",
                 c.x, c.y, c.z, entity_heading(ped));
    } else {
        snprintf(buf, sizeof buf, "Player ped not available");
    }
    ui_set_debug_line(0, buf);

    static uint32_t lastTimer = 0;
    static int frames = 0, fps = 0;
    uint32_t now = (uint32_t)NCall(NAT_GET_GAME_TIMER);
    frames++;
    if (now - lastTimer >= 1000) {
        fps = (int)((uint32_t)frames * 1000u / (now - lastTimer));
        frames = 0;
        lastTimer = now;
    }
    snprintf(buf, sizeof buf, "FPS %d   Frame %u", fps, (uint32_t)NCall(NAT_GET_FRAME_COUNT));
    ui_set_debug_line(1, buf);

    snprintf(buf, sizeof buf, "Script: %s", missions_active_script_name());
    ui_set_debug_line(2, buf);

    snprintf(buf, sizeof buf, "Title: %s   Offline kill-switch: armed",
             g_title_id ? g_title_id : "unknown");
    ui_set_debug_line(3, buf);

    snprintf(buf, sizeof buf, "Companions: %d", companions_count());
    ui_set_debug_line(4, buf);

    int th = clampi(g_feat.menu_theme, 0, 3);
    snprintf(buf, sizeof buf, "Theme: %s   Horse: %s", kThemeLabels[th],
             NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped) ? "mounted" : "on foot");
    ui_set_debug_line(5, buf);
}
