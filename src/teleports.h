#pragma once
#include "native_invoker.h"

// Teleports (waypoint with ground-Z loop, forward step, presets), noclip and aim raycast.
void teleports_to_waypoint(void);
void teleports_forward(void);
void teleports_to_location(int idx);
void teleports_player_to(float x, float y, float z);
void teleports_horse_to_player(void);
bool teleports_aim_raycast(Vec3 *outEnd, int *outEntity);
void teleports_tick(void);
void teleports_shutdown(void);
