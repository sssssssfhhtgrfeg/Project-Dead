#include <math.h>
#include <string.h>
#include "spawner.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "cheats.h"
#include "menu_ui.h"
#include "companions.h"

#define ADD_REASON_DEFAULT 0x2CD419DCu
#define MAX_PENDING 8
#define MAX_TRACKED 64

enum { SPAWN_PED = 0, SPAWN_VEHICLE = 1, SPAWN_HORSE = 2 };

struct PendingSpawn {
    int type;
    uint32_t model;
    float x, y, z, heading;
    uint32_t weapon;
    int behavior;        // 0 friendly, 1 bodyguard, 2 hostile
    int makePlayerHorse;
    const char *label;
};

struct TrackedEntity {
    int handle;
    int isVehicle;
};

static PendingSpawn s_pending[MAX_PENDING];
static TrackedEntity s_tracked[MAX_TRACKED];
static int s_frames = 0;
static int s_prevVehicleGod = 0;

static void track_entity(int handle, int isVehicle) {
    if (!handle) return;
    for (int i = 0; i < MAX_TRACKED; i++) {
        if (s_tracked[i].handle == 0) {
            s_tracked[i].handle = handle;
            s_tracked[i].isVehicle = isVehicle;
            return;
        }
    }
}

static PendingSpawn *queue_spot(int type, uint32_t model, float x, float y, float z, float heading,
                                const char *label) {
    for (int i = 0; i < MAX_PENDING; i++) {
        if (s_pending[i].type < 0) {
            PendingSpawn *p = &s_pending[i];
            p->type = type;
            p->model = model;
            p->x = x; p->y = y; p->z = z; p->heading = heading;
            p->weapon = 0; p->behavior = 0; p->makePlayerHorse = 0; p->label = label;
            NCall(NAT_REQUEST_MODEL, model, (uint32_t)1);
            return p;
        }
    }
    ui_notify("spawn queue is full");
    return 0;
}

static void spawn_ahead(float dist, float side, float *x, float *y, float *z, float *h) {
    int ped = player_ped();
    Vec3 pc = entity_coords(ped);
    float hd = entity_heading(ped);
    float rad = hd * 0.017453292f;
    float fx = -sinf(rad), fy = cosf(rad);
    float rx = cosf(rad), ry = sinf(rad);
    *x = pc.x + fx * dist + rx * side;
    *y = pc.y + fy * dist + ry * side;
    *z = pc.z;
    *h = hd;
}

void spawner_request_ped(const char *model, uint32_t weapon, int behavior) {
    if (!model) return;
    float x, y, z, h;
    spawn_ahead(3.0f, 1.0f, &x, &y, &z, &h);
    PendingSpawn *p = queue_spot(SPAWN_PED, joaat(model), x, y, z, h, model);
    if (p) { p->weapon = weapon; p->behavior = behavior; }
}

void spawner_request_vehicle(const char *model) {
    if (!model) return;
    float x, y, z, h;
    spawn_ahead(5.5f, 0.0f, &x, &y, &z, &h);
    queue_spot(SPAWN_VEHICLE, joaat(model), x, y, z, h, model);
}

void spawner_request_horse(const char *model, bool makePlayerHorse) {
    if (!model) return;
    float x, y, z, h;
    spawn_ahead(1.5f, 2.6f, &x, &y, &z, &h);
    PendingSpawn *p = queue_spot(SPAWN_HORSE, joaat(model), x, y, z, h, model);
    if (p) p->makePlayerHorse = makePlayerHorse ? 1 : 0;
}

static void give_npc_weapon(int ped, uint32_t weapon) {
    if (!weapon) return;
    NCall(NAT_GIVE_WEAPON_TO_PED, (uint32_t)ped, weapon, (uint32_t)200,
          (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0, fbits(0.5f), fbits(1.0f),
          (uint32_t)ADD_REASON_DEFAULT, (uint32_t)1, fbits(0.0f), (uint32_t)0);
    NCall(NAT_SET_PED_AMMO, (uint32_t)ped, weapon, (uint32_t)200);
    NCall(NAT_SET_CURRENT_PED_WEAPON, (uint32_t)ped, weapon, (uint32_t)1, (uint32_t)0,
          (uint32_t)0, (uint32_t)0, (uint32_t)0);
}

static void setup_spawned_ped(int ped, const PendingSpawn &p, int playerPed) {
    if (!entity_exists(ped)) return;
    if (p.behavior == 1 || p.behavior == 0) {
        int player = player_id();
        int group = (int)NCall(NAT_GET_PLAYER_GROUP, (uint32_t)player);
        uint32_t rel = (uint32_t)NCall(NAT_GET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)playerPed);
        if (rel) NCall(NAT_SET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)ped, rel);
        if (p.behavior == 1) {
            NCall(NAT_SET_PED_AS_GROUP_MEMBER, (uint32_t)ped, (uint32_t)group);
            NCall(NAT_SET_PED_CAN_TELEPORT_TO_GROUP_LEADER, (uint32_t)ped, (uint32_t)group, (uint32_t)1);
            NCall(NAT_SET_PED_COMBAT_ATTRIBUTES, (uint32_t)ped, (uint32_t)46, (uint32_t)1);
            NCall(NAT_SET_PED_COMBAT_ATTRIBUTES, (uint32_t)ped, (uint32_t)5, (uint32_t)1);
            NCall(NAT_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, (uint32_t)ped, (uint32_t)playerPed,
                  fbits(-1.5f), fbits(-2.0f), fbits(0.0f), fbits(2.0f), (uint32_t)0xFFFFFFFFu,
                  fbits(3.0f), (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
        }
        NCall(NAT_SET_PED_ACCURACY, (uint32_t)ped, (uint32_t)80);
        give_npc_weapon(ped, p.weapon);
        NCall(NAT_SET_PED_KEEP_TASK, (uint32_t)ped, (uint32_t)1);
    } else {
        give_npc_weapon(ped, p.weapon);
        NCall(NAT_TASK_COMBAT_PED, (uint32_t)ped, (uint32_t)playerPed, (uint32_t)0, (uint32_t)0);
        NCall(NAT_SET_PED_KEEP_TASK, (uint32_t)ped, (uint32_t)1);
    }
}

void spawner_tick(void) {
    s_frames++;
    for (int i = 0; i < MAX_TRACKED; i++)
        if (s_tracked[i].handle && !entity_exists(s_tracked[i].handle)) s_tracked[i].handle = 0;

    for (int i = 0; i < MAX_PENDING; i++) {
        PendingSpawn &p = s_pending[i];
        if (p.type < 0) continue;
        if (!NCall(NAT_HAS_MODEL_LOADED, p.model)) {
            if ((s_frames % 30) == 0) NCall(NAT_REQUEST_MODEL, p.model, (uint32_t)1);
            continue;
        }
        int playerPed = player_ped();
        int player = player_id();
        if (p.type == SPAWN_PED) {
            int ped = (int)NCall(NAT_CREATE_PED, p.model, fbits(p.x), fbits(p.y), fbits(p.z),
                                 fbits(p.heading), (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0);
            if (ped) {
                setup_spawned_ped(ped, p, playerPed);
                track_entity(ped, 0);
                ui_notify(p.behavior == 2 ? "hostile spawned" : (p.behavior == 1 ? "bodyguard spawned" : "ped spawned"));
            }
        } else if (p.type == SPAWN_VEHICLE) {
            int veh = (int)NCall(NAT_CREATE_VEHICLE, p.model, fbits(p.x), fbits(p.y), fbits(p.z),
                                 fbits(p.heading), (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0);
            if (veh) {
                NCall(NAT_SET_VEHICLE_ON_GROUND_PROPERLY, (uint32_t)veh, (uint32_t)1);
                track_entity(veh, 1);
                ui_notify("vehicle spawned");
            }
        } else if (p.type == SPAWN_HORSE) {
            int horse = (int)NCall(NAT_CREATE_PED, p.model, fbits(p.x), fbits(p.y), fbits(p.z),
                                   fbits(p.heading), (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0);
            if (horse) {
                uint32_t rel = (uint32_t)NCall(NAT_GET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)playerPed);
                if (rel) NCall(NAT_SET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)horse, rel);
                if (p.makePlayerHorse) {
                    NCall(NAT_SET_PED_AS_TEMP_PLAYER_HORSE, (uint32_t)player, (uint32_t)horse);
                    if (g_feat.auto_bond_max) {
                        NCall(NAT_SET_ATTRIBUTE_BASE_RANK, (uint32_t)horse, (uint32_t)7, (uint32_t)4);
                        NCall(NAT_SET_MOUNT_BONDING_LEVEL, (uint32_t)horse, (uint32_t)4);
                    }
                }
                track_entity(horse, 0);
                ui_notify("horse spawned");
            }
        }
        NCall(NAT_SET_MODEL_AS_NO_LONGER_NEEDED, p.model);
        p.type = -1;
    }
}

static int current_vehicle(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return 0;
    return (int)NCall(NAT_GET_VEHICLE_PED_IS_USING, (uint32_t)ped);
}

int spawner_last_vehicle(void) {
    int v = current_vehicle();
    if (v) return v;
    for (int i = MAX_TRACKED - 1; i >= 0; i--)
        if (s_tracked[i].handle && s_tracked[i].isVehicle && entity_exists(s_tracked[i].handle))
            return s_tracked[i].handle;
    return 0;
}

void spawner_apply_vehicle_cheats(void) {
    if (!g_base) return;
    int targets[2];
    int nt = 0;
    int cur = current_vehicle();
    if (cur) targets[nt++] = cur;
    if (!g_feat.vehicle_god && s_prevVehicleGod) {
        // undo god mode on the current vehicle and every tracked vehicle
        if (cur) set_entity_god(cur, 0);
        for (int i = 0; i < MAX_TRACKED; i++)
            if (s_tracked[i].handle && s_tracked[i].isVehicle && entity_exists(s_tracked[i].handle))
                set_entity_god(s_tracked[i].handle, 0);
    }
    for (int t = 0; t < nt; t++) {
        int veh = targets[t];
        if (!entity_exists(veh)) continue;
        if (g_feat.vehicle_god) set_entity_god(veh, 1);
        if (g_feat.vehicle_auto_repair) {
            // health values arrive as float bits in the low dword
            uint32_t ebits = (uint32_t)NCall(NAT_GET_VEHICLE_ENGINE_HEALTH, (uint32_t)veh);
            uint32_t bbits = (uint32_t)NCall(NAT_GET_VEHICLE_BODY_HEALTH, (uint32_t)veh);
            float e = 0.0f, b = 0.0f;
            memcpy(&e, &ebits, 4); memcpy(&b, &bbits, 4);
            if (e < 400.0f || b < 400.0f) {
                NCall(NAT_SET_VEHICLE_FIXED, (uint32_t)veh);
                NCall(NAT_SET_VEHICLE_ENGINE_HEALTH, (uint32_t)veh, fbits(1000.0f));
                NCall(NAT_SET_VEHICLE_BODY_HEALTH, (uint32_t)veh, fbits(1000.0f));
            }
        }
        if (g_feat.vehicle_speed_boost) {
            int r2 = (int)NCall(NAT_IS_CONTROL_PRESSED, (uint32_t)0, joaat("INPUT_ATTACK"));
            if (r2) {
                uint32_t sbits = (uint32_t)NCall(NAT_GET_ENTITY_SPEED, (uint32_t)veh);
                float sp = 0.0f; memcpy(&sp, &sbits, 4);
                if (sp < 45.0f) NCall(NAT_SET_VEHICLE_FORWARD_SPEED, (uint32_t)veh, fbits(sp + 1.5f));
            }
        }
    }
    s_prevVehicleGod = g_feat.vehicle_god;
}

void action_vehicle_repair(void) {
    int veh = spawner_last_vehicle();
    if (!veh) { ui_notify("no vehicle in use or spawned"); return; }
    NCall(NAT_SET_VEHICLE_FIXED, (uint32_t)veh);
    NCall(NAT_SET_VEHICLE_ENGINE_HEALTH, (uint32_t)veh, fbits(1000.0f));
    NCall(NAT_SET_VEHICLE_BODY_HEALTH, (uint32_t)veh, fbits(1000.0f));
    NCall(NAT_SET_ENTITY_HEALTH, (uint32_t)veh, (uint32_t)1000, (uint32_t)0);
    ui_notify("vehicle repaired");
}

void action_apply_vehicle_tint(void) {
    int veh = spawner_last_vehicle();
    if (!veh) { ui_notify("no vehicle in use or spawned"); return; }
    int tint = g_feat.vehicle_tint;
    if (tint < 0) tint = 0;
    if (tint > 15) tint = 15;
    NCall(NAT_SET_VEHICLE_TINT, (uint32_t)veh, (uint32_t)tint);
    ui_notify("vehicle tint applied");
}

void spawner_clear_all(void) {
    for (int i = 0; i < MAX_PENDING; i++) {
        if (s_pending[i].type >= 0) {
            NCall(NAT_SET_MODEL_AS_NO_LONGER_NEEDED, s_pending[i].model);
            s_pending[i].type = -1;
        }
    }
    for (int i = 0; i < MAX_TRACKED; i++) {
        int e = s_tracked[i].handle;
        if (!e) continue;
        if (entity_exists(e)) {
            int local = e;
            if (s_tracked[i].isVehicle) NCall(NAT_SET_VEHICLE_AS_NO_LONGER_NEEDED, ptrbits(&local));
            NCall(NAT_DELETE_ENTITY, ptrbits(&local));
        }
        s_tracked[i].handle = 0;
    }
}

void spawner_init(void) {
    for (int i = 0; i < MAX_PENDING; i++) s_pending[i].type = -1;
    for (int i = 0; i < MAX_TRACKED; i++) s_tracked[i].handle = 0;
}
