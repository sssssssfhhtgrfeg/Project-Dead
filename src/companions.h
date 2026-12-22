#pragma once
#include <stdint.h>

// Offline gang companions: up to 7 AI peds in the player's group with matching horses.
void companions_request_spawn(int defIndex);
void companions_tick(void);
void companions_follow(void);
void companions_hold(void);
void companions_attack(void);
void companions_heal(void);
void companions_dismiss_all(void);
void companions_delete_all(void);
int  companions_count(void);
bool companions_is_companion(int ped);
