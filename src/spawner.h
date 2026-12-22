#pragma once
#include <stdint.h>

// Ped / animal / vehicle / horse spawner with model streaming and entity tracking.
void spawner_init(void);
void spawner_request_ped(const char *model, uint32_t weapon, int behavior);
void spawner_request_vehicle(const char *model);
void spawner_request_horse(const char *model, bool makePlayerHorse);
void spawner_tick(void);
void spawner_apply_vehicle_cheats(void);
void spawner_clear_all(void);
void action_vehicle_repair(void);
void action_apply_vehicle_tint(void);
int  spawner_last_vehicle(void);
