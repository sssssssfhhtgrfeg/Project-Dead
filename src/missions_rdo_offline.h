#pragma once
#include "native_invoker.h"

// Offline story / RDO mission script launcher and local RDO sandbox helpers.
void missions_request_script(const char *name);
void missions_tick(void);
void missions_clear_objective(void);
void missions_mark_last_complete(void);
const char *missions_active_script_name(void);
void missions_clear_pending(void);

// Offline RDO sandbox combos (no network, single player only)
void rdo_switch_to_mp_male(void);
void rdo_switch_to_mp_female(void);
void rdo_give_weapons_and_ammo(void);
void rdo_spawn_horse(void);
void rdo_spawn_bounty_hunters(void);
void rdo_spawn_camp(void);
void rdo_refill_all(void);
