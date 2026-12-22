#include <math.h>
#include <string.h>
#include "companions.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "cheats.h"
#include "menu_ui.h"
#include "teleports.h"

#define ADD_REASON_DEFAULT 0x2CD419DCu

struct CompanionSlot {
    int ped;
    int horse;
    const char *modelName;
};

static CompanionSlot s_slots[COMPANION_MAX];
static int s_pendingSlot = -1;
static uint32_t s_pendingModel = 0;
static uint32_t s_pendingHorseModel = 0;
static int s_frames = 0;

static void give_weapon(int ped, uint32_t weapon, int ammo, int inHand) {
    NCall(NAT_GIVE_WEAPON_TO_PED, (uint32_t)ped, weapon, (uint32_t)ammo,
          inHand ? (uint32_t)1 : (uint32_t)0, inHand ? (uint32_t)0 : (uint32_t)1,
          (uint32_t)0, (uint32_t)0, fbits(0.5f), fbits(1.0f), (uint32_t)ADD_REASON_DEFAULT,
          (uint32_t)1, fbits(0.0f), (uint32_t)0);
    NCall(NAT_SET_PED_AMMO, (uint32_t)ped, weapon, (uint32_t)ammo);
}

static void apply_friendly_group(int ped, int follow, int slotIndex) {
    int player = player_id();
    int group = (int)NCall(NAT_GET_PLAYER_GROUP, (uint32_t)player);
    int playerPed = player_ped();
    uint32_t rel = (uint32_t)NCall(NAT_GET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)playerPed);
    if (rel) NCall(NAT_SET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)ped, rel);
    NCall(NAT_SET_PED_AS_GROUP_MEMBER, (uint32_t)ped, (uint32_t)group);
    NCall(NAT_SET_PED_CAN_TELEPORT_TO_GROUP_LEADER, (uint32_t)ped, (uint32_t)group, (uint32_t)1);
    NCall(NAT_SET_PED_ACCURACY, (uint32_t)ped, (uint32_t)85);
    NCall(NAT_SET_PED_COMBAT_ATTRIBUTES, (uint32_t)ped, (uint32_t)46, (uint32_t)1);
    NCall(NAT_SET_PED_COMBAT_ATTRIBUTES, (uint32_t)ped, (uint32_t)5, (uint32_t)1);
    NCall(NAT_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, (uint32_t)ped, (uint32_t)0);
    NCall(NAT_SET_PED_KEEP_TASK, (uint32_t)ped, (uint32_t)1);
    if (follow) {
        float ox = (float)((slotIndex % 3) - 1) * 1.3f;
        float oy = -1.8f - (float)(slotIndex / 3) * 1.3f;
        NCall(NAT_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, (uint32_t)ped, (uint32_t)playerPed,
              fbits(ox), fbits(oy), fbits(0.0f), fbits(2.0f), (uint32_t)0xFFFFFFFFu,
              fbits(3.0f), (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
    }
}

int companions_count(void) {
    int n = 0;
    for (int i = 0; i < COMPANION_MAX; i++) if (entity_alive(s_slots[i].ped)) n++;
    return n;
}

bool companions_is_companion(int ped) {
    if (!ped) return false;
    for (int i = 0; i < COMPANION_MAX; i++) if (s_slots[i].ped == ped) return true;
    return false;
}

void companions_request_spawn(int defIndex) {
    if (defIndex < 0 || defIndex >= COUNT_OF(kCompanionDefs)) return;
    int slot = -1;
    for (int i = 0; i < COMPANION_MAX; i++) if (!entity_exists(s_slots[i].ped)) { slot = i; break; }
    if (slot < 0) { ui_notify("companion limit reached (7)"); return; }
    if (s_pendingSlot >= 0) { ui_notify("a companion is already loading"); return; }
    s_pendingSlot = slot;
    s_pendingModel = joaat(kCompanionDefs[defIndex].model);
    s_pendingHorseModel = joaat(kCompanionDefs[defIndex].horse);
    s_slots[slot].modelName = kCompanionDefs[defIndex].model;
    s_slots[slot].horse = 0;
    NCall(NAT_REQUEST_MODEL, s_pendingModel, (uint32_t)1);
    ui_notify("loading companion model...");
}

void companions_tick(void) {
    s_frames++;
    // clear slots whose ped is gone
    for (int i = 0; i < COMPANION_MAX; i++) {
        if (s_slots[i].ped && !entity_exists(s_slots[i].ped)) {
            s_slots[i].ped = 0;
            if (s_slots[i].horse && !entity_exists(s_slots[i].horse)) s_slots[i].horse = 0;
        }
        if (s_slots[i].horse && !entity_exists(s_slots[i].horse)) s_slots[i].horse = 0;
    }
    // companion ped pending (s_pendingModel != 0)
    if (s_pendingSlot >= 0 && s_pendingModel != 0) {
        if (!NCall(NAT_HAS_MODEL_LOADED, s_pendingModel)) {
            if ((s_frames % 30) == 0) NCall(NAT_REQUEST_MODEL, s_pendingModel, (uint32_t)1);
            return;
        }
        int playerPed = player_ped();
        if (!entity_exists(playerPed)) return;
        Vec3 pc = entity_coords(playerPed);
        float h = entity_heading(playerPed);
        float rad = h * 0.017453292f;
        float rx = cosf(rad), ry = sinf(rad);   // right vector for RDR2 heading
        float sx = pc.x + rx * 2.2f, sy = pc.y + ry * 2.2f, sz = pc.z;
        int ped = (int)NCall(NAT_CREATE_PED, s_pendingModel, fbits(sx), fbits(sy), fbits(sz),
                             fbits(h), (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0);
        int slot = s_pendingSlot;
        if (ped) {
            s_slots[slot].ped = ped;
            s_slots[slot].modelName = 0;
            apply_friendly_group(ped, 1, slot);
            int li = g_feat.companion_loadout;
            if (li < 0 || li >= COUNT_OF(kLoadoutWeapons)) li = 0;
            uint32_t w = joaat(kLoadoutWeapons[li]);
            give_weapon(ped, w, 250, 0);
            if (li == 1) give_weapon(ped, joaat("weapon_revolver_cattleman"), 250, 0);
            NCall(NAT_SET_CURRENT_PED_WEAPON, (uint32_t)ped, w, (uint32_t)1, (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
            if (g_feat.auto_companion_horses) {
                NCall(NAT_REQUEST_MODEL, s_pendingHorseModel, (uint32_t)1);
            }
            ui_notify("companion joined the gang");
        }
        NCall(NAT_SET_MODEL_AS_NO_LONGER_NEEDED, s_pendingModel);
        // schedule the matching horse on the same slot if auto-horses is on
        if (g_feat.auto_companion_horses) {
            s_slots[slot].horse = 0;
            s_pendingSlot = slot;    // keep slot
            s_pendingModel = 0;      // 0 = companion done, horse pending
            NCall(NAT_REQUEST_MODEL, s_pendingHorseModel, (uint32_t)1);
            return;
        }
        s_pendingSlot = -1;
        s_pendingModel = 0;
        return;
    }

    // pending horse for a companion (s_pendingSlot >= 0 and s_pendingModel == 0)
    if (s_pendingSlot >= 0 && s_pendingModel == 0) {
        if (s_pendingSlot >= COMPANION_MAX || !entity_exists(s_slots[s_pendingSlot].ped)) {
            s_pendingSlot = -1;
            s_pendingHorseModel = 0;
            return;
        }
        if (!NCall(NAT_HAS_MODEL_LOADED, s_pendingHorseModel)) {
            if ((s_frames % 30) == 0) NCall(NAT_REQUEST_MODEL, s_pendingHorseModel, (uint32_t)1);
            return;
        }
        int slot = s_pendingSlot;
        int cped = s_slots[slot].ped;
        Vec3 cc = entity_coords(cped);
        float h = entity_heading(cped);
        int horse = (int)NCall(NAT_CREATE_PED, s_pendingHorseModel, fbits(cc.x + 2.0f), fbits(cc.y + 2.0f),
                               fbits(cc.z), fbits(h), (uint32_t)0, (uint32_t)1, (uint32_t)0, (uint32_t)0);
        if (horse) {
            s_slots[slot].horse = horse;
            int playerPed = player_ped();
            uint32_t rel = (uint32_t)NCall(NAT_GET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)playerPed);
            if (rel) NCall(NAT_SET_PED_RELATIONSHIP_GROUP_HASH, (uint32_t)horse, rel);
            NCall(NAT_TASK_MOUNT_ANIMAL, (uint32_t)cped, (uint32_t)horse, (uint32_t)0xFFFFFFFFu,
                  (uint32_t)0, fbits(2.0f), (uint32_t)0, (uint32_t)0, (uint32_t)0);
        }
        NCall(NAT_SET_MODEL_AS_NO_LONGER_NEEDED, s_pendingHorseModel);
        s_pendingSlot = -1;
        s_pendingHorseModel = 0;
    }
}

void companions_follow(void) {
    int playerPed = player_ped();
    int n = 0;
    for (int i = 0; i < COMPANION_MAX; i++) {
        int ped = s_slots[i].ped;
        if (!entity_alive(ped)) continue;
        float ox = (float)((i % 3) - 1) * 1.3f;
        float oy = -1.8f - (float)(i / 3) * 1.3f;
        NCall(NAT_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, (uint32_t)ped, (uint32_t)playerPed,
              fbits(ox), fbits(oy), fbits(0.0f), fbits(2.0f), (uint32_t)0xFFFFFFFFu,
              fbits(3.0f), (uint32_t)1, (uint32_t)1, (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
        n++;
    }
    ui_notify(n ? "companions following" : "no companions");
}

void companions_hold(void) {
    int n = 0;
    for (int i = 0; i < COMPANION_MAX; i++) {
        int ped = s_slots[i].ped;
        if (!entity_alive(ped)) continue;
        NCall(NAT_TASK_GUARD_CURRENT_POSITION, (uint32_t)ped, fbits(8.0f), fbits(8.0f), (uint32_t)1);
        n++;
    }
    ui_notify(n ? "companions holding position" : "no companions");
}

void companions_attack(void) {
    int playerPed = player_ped();
    int target = 0;
    Vec3 end;
    if (teleports_aim_raycast(&end, &target)) {
        if (target == playerPed || companions_is_companion(target) || target == 0) target = 0;
    } else {
        target = 0;
    }
    if (!target) {
        Vec3 pc = entity_coords(playerPed);
        NCall(NAT_GET_CLOSEST_PED, fbits(pc.x), fbits(pc.y), fbits(pc.z), fbits(35.0f),
              (uint32_t)1, (uint32_t)1, ptrbits(&target), (uint32_t)1, (uint32_t)0, (uint32_t)0, (uint32_t)0);
        if (target == playerPed || companions_is_companion(target)) target = 0;
    }
    if (!target) { ui_notify("no target found near player"); return; }
    int n = 0;
    for (int i = 0; i < COMPANION_MAX; i++) {
        int ped = s_slots[i].ped;
        if (!entity_alive(ped)) continue;
        NCall(NAT_TASK_COMBAT_PED, (uint32_t)ped, (uint32_t)target, (uint32_t)0, (uint32_t)0);
        n++;
    }
    ui_notify(n ? "companions attacking target" : "no companions");
}

void companions_heal(void) {
    int n = 0;
    for (int i = 0; i < COMPANION_MAX; i++) {
        int ped = s_slots[i].ped;
        if (!entity_exists(ped)) continue;
        int dead = (int)NCall(NAT_IS_PED_DEAD_OR_DYING, (uint32_t)ped, (uint32_t)1);
        if (dead) NCall(NAT_RESURRECT_PED, (uint32_t)ped);
        int maxHealth = (int)NCall(NAT_GET_ENTITY_MAX_HEALTH, (uint32_t)ped, (uint32_t)0);
        if (maxHealth <= 0) maxHealth = 200;
        NCall(NAT_SET_ENTITY_HEALTH, (uint32_t)ped, (uint32_t)maxHealth, (uint32_t)0);
        n++;
    }
    ui_notify(n ? "companions healed / revived" : "no companions");
}

void companions_dismiss_all(void) {
    for (int i = 0; i < COMPANION_MAX; i++) {
        if (s_slots[i].horse) {
            int h = s_slots[i].horse;
            if (entity_exists(h)) NCall(NAT_SET_PED_AS_NO_LONGER_NEEDED, ptrbits(&h));
            s_slots[i].horse = 0;
        }
        if (s_slots[i].ped) {
            int p = s_slots[i].ped;
            if (entity_exists(p)) NCall(NAT_SET_PED_AS_NO_LONGER_NEEDED, ptrbits(&p));
            s_slots[i].ped = 0;
        }
    }
    s_pendingSlot = -1;
    s_pendingModel = 0;
    s_pendingHorseModel = 0;
    ui_notify("companions dismissed");
}

void companions_delete_all(void) {
    for (int i = 0; i < COMPANION_MAX; i++) {
        if (s_slots[i].horse) {
            int h = s_slots[i].horse;
            if (entity_exists(h)) NCall(NAT_DELETE_ENTITY, ptrbits(&h));
            s_slots[i].horse = 0;
        }
        if (s_slots[i].ped) {
            int p = s_slots[i].ped;
            if (entity_exists(p)) NCall(NAT_DELETE_ENTITY, ptrbits(&p));
            s_slots[i].ped = 0;
        }
    }
    s_pendingSlot = -1;
    s_pendingModel = 0;
    s_pendingHorseModel = 0;
}
