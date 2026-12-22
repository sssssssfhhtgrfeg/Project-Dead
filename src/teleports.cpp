#include <math.h>
#include <stdio.h>
#include <string.h>
#include "teleports.h"
#include "native_invoker.h"
#include "native_tables.h"
#include "cheats.h"
#include "menu_ui.h"

#define TP_PI 3.14159265358979f

static bool s_noclipActive = false;
static int  s_noclipEnt = 0;

// Cast downward through the Z range 100..1000 in steps; the first ray that hits
// returns the ground height. This keeps waypoint teleports from dropping the player
// under the map when the waypoint Z is 0 or sits inside terrain.
bool teleports_ground_z(float x, float y, float *outZ) {
    for (float z = 100.0f; z <= 1000.0f; z += 50.0f) {
        float gz = 0.0f;
        int ok = (int)NCall(NAT_GET_GROUND_Z_FOR_3D_COORD, fbits(x), fbits(y), fbits(z),
                            ptrbits(&gz), (uint32_t)0);
        if (ok) {
            if (outZ) *outZ = gz;
            return true;
        }
    }
    return false;
}

static int player_transport(int ped) {
    if (!entity_exists(ped)) return 0;
    if (NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped)) {
        int m = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
        if (entity_exists(m)) return m;
    }
    int v = (int)NCall(NAT_GET_VEHICLE_PED_IS_USING, (uint32_t)ped);
    if (entity_exists(v)) return v;
    return ped;
}

void teleports_player_to(float x, float y, float z) {
    int player = player_id();
    int ped = player_ped();
    if (!entity_exists(ped)) { ui_notify("player not ready"); return; }
    float gz = 0.0f;
    float useZ = teleports_ground_z(x, y, &gz) ? gz + 1.0f : z + 1.0f;
    int ent = player_transport(ped);
    if (!ent) ent = ped;
    NCall(NAT_SET_ENTITY_COORDS, (uint32_t)ent, fbits(x), fbits(y), fbits(useZ),
          (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)1);
    (void)player;
}

void teleports_to_waypoint(void) {
    if (!NCall(NAT_IS_WAYPOINT_ACTIVE)) { ui_notify("no waypoint on the map"); return; }
    Vec3 wp = NCallVec3(NAT_GET_WAYPOINT_COORDS);
    if (wp.x == 0.0f && wp.y == 0.0f) { ui_notify("no waypoint on the map"); return; }
    teleports_player_to(wp.x, wp.y, wp.z);
    ui_notify("teleported to waypoint");
}

void teleports_forward(void) {
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    int ent = player_transport(ped);
    if (!ent) ent = ped;
    Vec3 c = entity_coords(ent);
    float h = entity_heading(ent);
    float rad = h * (TP_PI / 180.0f);
    float tx = c.x - sinf(rad) * 2.5f;
    float ty = c.y + cosf(rad) * 2.5f;
    // direct step: no ground snap, so interior floors and locked-door bypasses keep their height
    NCall(NAT_SET_ENTITY_COORDS, (uint32_t)ent, fbits(tx), fbits(ty), fbits(c.z + 0.35f),
          (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)0);
    ui_notify("stepped forward 2.5m");
}

void teleports_to_location(int idx) {
    if (idx < 0 || idx >= COUNT_OF(kTeleports)) return;
    const TeleportSpot &t = kTeleports[idx];
    teleports_player_to(t.x, t.y, t.z);
    char msg[96];
    snprintf(msg, sizeof msg, "teleported: %s", t.label);
    ui_notify(msg);
}

void teleports_horse_to_player(void) {
    int player = player_id();
    int ped = player_ped();
    if (!entity_exists(ped)) return;
    int horse = 0;
    if (NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped))
        horse = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
    if (!entity_exists(horse))
        horse = (int)NCall(NAT_GET_SADDLE_HORSE_FOR_PLAYER, (uint32_t)player);
    if (!entity_exists(horse)) { ui_notify("no horse found"); return; }
    Vec3 pc = entity_coords(ped);
    float h = entity_heading(ped);
    float rad = h * (TP_PI / 180.0f);
    float hx = pc.x + cosf(rad) * 2.5f;
    float hy = pc.y + sinf(rad) * 2.5f;
    float gz = 0.0f;
    float hz = teleports_ground_z(hx, hy, &gz) ? gz + 0.5f : pc.z;
    NCall(NAT_SET_ENTITY_COORDS, (uint32_t)horse, fbits(hx), fbits(hy), fbits(hz),
          (uint32_t)0, (uint32_t)0, (uint32_t)0, (uint32_t)1);
    ui_notify("horse teleported to player");
}

bool teleports_aim_raycast(Vec3 *outEnd, int *outEntity) {
    if (outEnd) { outEnd->x = 0.0f; outEnd->y = 0.0f; outEnd->z = 0.0f; }
    if (outEntity) *outEntity = 0;
    Vec3 cam = NCallVec3(NAT_GET_GAMEPLAY_CAM_COORD);
    Vec3 rot = NCallVec3(NAT_GET_GAMEPLAY_CAM_ROT, (uint32_t)2);
    float yaw = rot.z * (TP_PI / 180.0f);
    float pitch = rot.x * (TP_PI / 180.0f);
    float cp = cosf(pitch), sp = sinf(pitch), sy = sinf(yaw), cy = cosf(yaw);
    float dx = -sy * cp, dy = cy * cp, dz = sp;
    float ex = cam.x + dx * 150.0f, ey = cam.y + dy * 150.0f, ez = cam.z + dz * 150.0f;
    int ped = player_ped();
    int handle = (int)NCall(NAT_START_SHAPE_TEST_LOS_PROBE,
                            fbits(cam.x), fbits(cam.y), fbits(cam.z),
                            fbits(ex), fbits(ey), fbits(ez),
                            (uint32_t)0xFFFFFFFFu, (uint32_t)ped, (uint32_t)7);
    if (handle == 0) return false;
    int hit = 0, ent = 0;
    ScrVec3 end, norm;
    memset(&end, 0, sizeof end);
    memset(&norm, 0, sizeof norm);
    int status = (int)NCall(NAT_GET_SHAPE_TEST_RESULT, (uint32_t)handle, ptrbits(&hit),
                            ptrbits(&end), ptrbits(&norm), ptrbits(&ent));
    if (status == 0) return false;
    if (outEnd) *outEnd = vec_from_scrvec(end);
    if (outEntity) *outEntity = ent;
    return hit != 0;
}

static void noclip_release(void) {
    if (!s_noclipActive) return;
    int ent = s_noclipEnt;
    if (entity_exists(ent)) {
        NCall(NAT_SET_ENTITY_COLLISION, (uint32_t)ent, (uint32_t)1, (uint32_t)1);
        NCall(NAT_SET_PED_GRAVITY, (uint32_t)ent, (uint32_t)1);
        NCall(NAT_PLACE_ENTITY_ON_GROUND_PROPERLY, (uint32_t)ent, (uint32_t)1);
    }
    s_noclipActive = false;
    s_noclipEnt = 0;
}

void teleports_shutdown(void) {
    noclip_release();
}

void teleports_tick(void) {
    bool want = g_feat.noclip != 0;
    if (want && !s_noclipActive) {
        int ped = player_ped();
        if (!entity_exists(ped)) { g_feat.noclip = 0; return; }
        int ent = ped;
        if (NCall(NAT_IS_PED_ON_MOUNT, (uint32_t)ped)) {
            int m = (int)NCall(NAT_GET_MOUNT, (uint32_t)ped);
            if (entity_exists(m)) ent = m;
        }
        s_noclipEnt = ent;
        NCall(NAT_SET_ENTITY_COLLISION, (uint32_t)ent, (uint32_t)0, (uint32_t)0);
        NCall(NAT_SET_PED_GRAVITY, (uint32_t)ent, (uint32_t)0);
        NCall(NAT_SET_ENTITY_VELOCITY, (uint32_t)ent, fbits(0.0f), fbits(0.0f), fbits(0.0f));
        s_noclipActive = true;
        ui_notify("noclip ON: left stick move, R2 up, L2 down");
        return;
    }
    if (!want && s_noclipActive) {
        noclip_release();
        ui_notify("noclip off");
        return;
    }
    if (!s_noclipActive) return;
    int ent = s_noclipEnt;
    if (!entity_exists(ent)) { s_noclipActive = false; g_feat.noclip = 0; return; }

    Vec3 rot = NCallVec3(NAT_GET_GAMEPLAY_CAM_ROT, (uint32_t)2);
    float yaw = rot.z * (TP_PI / 180.0f);
    float pitch = rot.x * (TP_PI / 180.0f);
    float cp = cosf(pitch), sp = sinf(pitch), sy = sinf(yaw), cy = cosf(yaw);
    float fx = -sy * cp, fy = cy * cp, fz = sp;   // camera forward
    float rx = cy, ry = sy;                       // camera right (flat)

    static const uint32_t cUp = 0x8795C4EDu;      // INPUT_MOVE_UP
    float mvUp = (float)(int)NCall(NAT_GET_CONTROL_VALUE, (uint32_t)0, cUp) / 255.0f;
    float mvDn = (float)(int)NCall(NAT_GET_CONTROL_VALUE, (uint32_t)0, joaat("INPUT_MOVE_DOWN")) / 255.0f;
    float mvLt = (float)(int)NCall(NAT_GET_CONTROL_VALUE, (uint32_t)0, joaat("INPUT_MOVE_LEFT")) / 255.0f;
    float mvRt = (float)(int)NCall(NAT_GET_CONTROL_VALUE, (uint32_t)0, joaat("INPUT_MOVE_RIGHT")) / 255.0f;
    float asc = (float)NCall(NAT_IS_CONTROL_PRESSED, (uint32_t)0, joaat("INPUT_ATTACK"));
    float desc = (float)NCall(NAT_IS_CONTROL_PRESSED, (uint32_t)0, joaat("INPUT_AIM"));
    float fwd = mvUp - mvDn;
    float side = mvRt - mvLt;
    float vert = asc - desc;

    const float speed = 0.45f;
    Vec3 c = entity_coords(ent);
    float nx = c.x + (fx * fwd + rx * side) * speed;
    float ny = c.y + (fy * fwd + ry * side) * speed;
    float nz = c.z + (fz * fwd + vert) * speed;
    NCall(NAT_SET_ENTITY_VELOCITY, (uint32_t)ent, fbits(0.0f), fbits(0.0f), fbits(0.0f));
    NCall(NAT_SET_ENTITY_COORDS_NO_OFFSET, (uint32_t)ent, fbits(nx), fbits(ny), fbits(nz),
          (uint32_t)0, (uint32_t)0, (uint32_t)0);
}
