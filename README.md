# RDR2 Offline Sandbox (v1.32, PS4 / GoldHEN)

> **Notice:** This is an independent, non-commercial, educational open-source modification strictly for **offline single-player Story Mode** and **local sandbox testing**. It is **not affiliated with, endorsed by, or connected to Rockstar Games, Take-Two Interactive, or Sony Interactive Entertainment**. This repository contains **zero copyrighted game files**, no retail binaries (`eboot.bin`), no proprietary Sony SDK headers, no PSN/Social Club bypasses, and no online multiplayer features. See [DISCLAIMER.md](DISCLAIMER.md) and [SECURITY.md](SECURITY.md).

A modular C++ GoldHEN `.prx` plugin for Red Dead Redemption 2 **v1.32** on PS4 Pro, supporting **CUSA03041 (US)** and **CUSA08519 (EU)**, with an on-screen mod menu for offline Story Mode and local (single-player) RDO-style sandbox testing.

**Build artifact:** `rdr2_offline_sandbox_132.prx` (produced by the `build plugin` GitHub Actions workflow on every push to `main`).

> **Testing status:** host unit tests pass (`make test`). The plugin has **not** been run on a PS4 console in this workspace, so in-game behavior is unverified. Back up your saves before use and keep the plugin strictly offline.

## Legal and offline protections

- `LICENSE`: MIT License with the standard uppercase **AS IS** warranty disclaimer.
- `DISCLAIMER.md`: independent / non-commercial / educational notice and no-affiliation statement.
- `SECURITY.md`: security contact and IP / DMCA contact procedure.
- `.gitignore`: excludes `*.prx`, `*.elf`, `*.o`, `*.a`, `*.bin`, `*.pkg`, `*.sfo`, `build/`, `dist/`, `.env`, local config files and local test overrides.
- **Hard offline kill-switch** (`src/main.cpp` + `src/cheats_loop.cpp`): on every frame tick, before anything else, the hook calls `NETWORK_IS_SESSION_STARTED()` and `NETWORK_IS_IN_SESSION()`. If either reports an active online session, the plugin immediately disables all cheats, restores persistent state, clears and deletes active spawns and companions, closes the UI, and stops processing in the hook. The plugin contains **no** `NETWORK::*` session manipulation natives, PSN bypasses, or server hooks. It refuses to load if the session-check natives cannot be resolved.

## Architecture

```
src/
  main.cpp                  GoldHEN module entry, EBoot resolver init, per-frame tick hook, kill-switch
  native_hashes_132.h       197 RDR2 1.32 native hashes + verified CUSA08519 fallback offsets
  native_invoker.h/.cpp     scrNativeCallContext ABI, ELF64 hash-anchor resolver, joaat()
  native_tables.h           Weapons, models, horses, vehicles, weather, teleports, scripts
  menu_ui.h/.cpp            Scrollable UI: 12 rows/page, [x/N] counter, hold-to-scroll, breadcrumbs, toasts, 4 themes, XY offset, debug overlay
  cheats.h / cheats_loop.cpp  All per-frame feature logic, actions, honor/money, kill-switch cleanup
  companions.h/.cpp         Up to 7 AI gang companions, loadouts, matching horses, commands
  spawner.h/.cpp            Pending model-streaming spawner for peds, animals, vehicles, horses; vehicle cheats
  teleports.h/.cpp          Waypoint teleport with ground-Z loop, forward step, presets, noclip, aim raycast
  missions_rdo_offline.h/.cpp  Story/RDO offline script launcher, objective helpers, offline RDO sandbox combos
  menu_pages.h/.cpp         All 11 submenus and their pages
  config.h/.cpp             INI save/load for every FeatureState field
tests/                      Host tests: config roundtrip, joaat, native table, ELF anchor scan, kill-switch
```

**Native resolving:** `native_invoker.cpp` scans the loaded ELF64 image for the registration anchor `48 B9 <hash64> 48 8D 15 <rel32>` (handler offset = target − base). On CUSA08519, verified base offsets are used as a fallback when the scan does not find a handler. CUSA03041 relies on the runtime scan. If any critical native (including the two session checks) is unresolved, the plugin fails closed and does not hook.

**Safety:** entity, ped, vehicle and horse calls are guarded with `DOES_ENTITY_EXIST` / `IS_ENTITY_DEAD` (or `IS_PED_DEAD_OR_DYING`), and persistent effects are reverted on toggle-off, on shutdown and in the kill-switch.

## Menu usage

- Open / close: **R1 + O** (hold R1 and press O).
- Navigate: D-Pad Up / Down (hold for smooth repeat). Change values: D-Pad Left / Right or X.
- Select: X. Back: O. Root + O closes the menu.
- 12 rows per page, cursor counter in the title bar (`[ 3 / 50 ]`), breadcrumb trail top-left, toast popups at the bottom.
- Config file: `/data/GoldHEN/plugins/rdr2_custom_config.ini` (save, delete and reload from menu 11 / on plugin load).

## Features (11 submenus)

1. **Self & Player** — God Mode (invincible + proofs), Semi-God (per-frame health/stamina/deadeye refill), Infinite Stamina, Infinite Deadeye, Infinite Eagle Eye, Never Wanted, Wanted Level slider (0–5) + Apply, Clear Wanted Level, Super Run (1x–5x), Super Jump, No Ragdoll/Seatbelt, Invisibility, Off Radar (`SET_EVERYONE_IGNORE_PLAYER`), Clean Ped, Max Honor (+320), Min Honor (−320), Change Player Model (7 story characters, MP_MALE/MP_FEMALE, animals & specials) + Restore Default Skin.
2. **Weapons & Combat** — Give All Weapons (every story + offline RDO revolver, pistol, repeater, rifle, sniper, shotgun, bow, melee, throwable), Fill All Ammo, Max Upgrade All Weapons, Infinite Ammo, No Reload (infinite clip), Explosive Ammo, Fire Ammo, Lightning Strike Ammo, Teleport Gun, Delete Gun, Gravity/Launch Gun, One-Hit Kill, Rapid Fire, No Spread / Max Accuracy.
3. **Gang & AI Companions** — Spawn up to 7 companions (John, Charles, Sadie, Dutch, Micah, Bill, Javier, RDO MP_MALE/MP_FEMALE partner) via `CREATE_PED` + group membership, loadout selector (Repeater, Dual Revolvers, Shotgun, Sniper, Bow), auto-spawn and mount matching gang horses, Follow Me, Hold Position, Attack Nearest Hostiles, Heal/Revive, Dismiss All.
4. **Horse & Stable** — Horse God Mode, Infinite Horse Stamina, Auto-Refill Horse Cores, Super Horse Speed, Auto-Bond Level 4, Clean & Brush Horse, Teleport Horse to Player, Bond Current Horse, Spawn Rare Horses (White/Rose Grey Bay/Black Arabian, Missouri Fox Trotter, Turkoman, Norfolk Roadster, Breton, Kladruber, Buell, Tiger Striped Mustang).
5. **Missions & RDO Offline** — Story mission script launcher (`REQUEST_SCRIPT` / `START_NEW_SCRIPT`), offline RDO script launcher (`fme_*_offline`), Offline RDO Sandbox (MP male/female, RDO weapons & ammo, RDO horse, bounty hunters + wanted 2, camp setup), Clear/Skip Objective via UILOG helpers, Mark Last Mission Complete, Clear Mission Area, Refill All Cores & Ammo.
6. **Vehicle & Wagon Spawner** — Stagecoach, Gatling Gun Maxim Wagon, War Wagon, Prison Wagon, Oil Wagon, Bounty Hunter Wagon, Hunting Wagon, Hot Air Balloon, Steamboat, Rowboat, Canoe, Train Handcar; Vehicle God Mode, R2 Speed Boost, Auto-Repair, Tint 0–15 + Apply, Repair, Clear All Spawned Entities.
7. **World, Weather & Time** — Hour (00–23), Minute (00–59), Apply Time, Freeze Time, Sync to System Clock, 18 weather types, Apply Weather, Lock Weather, Gravity (Normal / Low-Moon / Zero), Blackout Mode, Clear Area (50 m).
8. **Teleport Manager** — Teleport to Waypoint (ground-Z loop from Z=100 to Z=1000 via `GET_GROUND_Z_FOR_3D_COORD`), Teleport Forward (2.5 m noclip-style step for interiors/locked doors), 18 presets (Valentine, Saint Denis, Rhodes, Strawberry, Blackwater, Tumbleweed, Armadillo, Annesburg, Van Horn, Guarma, Sisika, Tempest Rim, Mount Hagen, Beecher's Hope, Horseshoe Overlook, Clemens Point, Shady Belle, Beaver Hollow), Free Cam / Noclip toggle.
9. **Ped & Animal Spawner** — 12 legendary animal spawns; 8 story/RDO NPC models with selectable weapon and Friendly / Bodyguard / Hostile behavior.
10. **Economy, Items & Unlocks** — Add $100 / $1,000 / $10,000 / $100,000, Reset Cash to $0, Max All Satchel Items, Unlock All Outfits, Unlock Reinforced Equipment, Unlock Compendium Entries.
11. **Recovery, Debug & Settings** — Disable Out-of-Bounds / Guarma / New Austin Sniper, Reveal Full Map (clear fog of war), Free Cam / Noclip, On-Screen Debug overlay (X/Y/Z/Heading, FPS, active script name, title ID, companion count, theme), Menu Themes (Outlaw Red, GoldHEN Gold, Midnight Blue, Classic Monochrome), Menu X/Y position adjuster, Save Config to INI, Delete Config, Unload Plugin Safely.

## Install on PS4 Pro (GoldHEN)

1. Install GoldHEN on your PS4 Pro (firmware supported by GoldHEN).
2. Download `rdr2_offline_sandbox_132.prx` from the GitHub Actions build artifact or a Release.
3. Copy the file to `/data/GoldHEN/plugins/rdr2_offline_sandbox_132.prx` (FTP or USB).
4. Add the plugin under the matching title in `/data/GoldHEN/plugins/plugins.ini`:
   ```ini
   [CUSA08519]
   rdr2_offline_sandbox_132.prx=1

   [CUSA03041]
   rdr2_offline_sandbox_132.prx=1
   ```
5. Reboot / reload GoldHEN plugins, start Red Dead Redemption 2 v1.32 **offline in Story Mode**, and press **R1 + O**.
6. Settings are stored in `/data/GoldHEN/plugins/rdr2_custom_config.ini`.

## Build

### GitHub Actions (recommended)

`.github/workflows/build.yml` builds the plugin in the OpenOrbis + GoldHEN Docker container on every push to `main` and uploads `rdr2_offline_sandbox_132.prx` as the `rdr2_offline_sandbox_132` artifact. `release.yml` does the same and attaches the `.prx` to a GitHub Release.

### Local / Docker

```sh
make docker        # builds Dockerfile (OpenOrbis toolchain + GoldHEN SDK), runs make all test inside
# or, with OO_PS4_TOOLCHAIN + GoldHEN SDK already installed:
make               # produces rdr2_offline_sandbox_132.prx
make test          # host unit tests (config, joaat, native table, ELF scanner, kill-switch)
```

## Region notes and experimental features

- **Honor + Out-of-Bounds / Guarma / New Austin sniper**: these write script-VM globals using CUSA08519 (EU) block-table offsets from the base repository. On CUSA03041 (US) the menu reports that they are EU-only and leaves them off; everything else uses region-independent hash-anchor resolution.
- **Experimental / best-effort** (no console verification in this workspace): unlocks (Outfits, Reinforced Equipment, Compendium), Max All Satchel Items, Rapid Fire / Max Accuracy, impact-triggered ammo effects (explosive/fire/lightning/teleport/delete/launch), noclip camera direction, low/zero gravity, vehicle tint, audio/visual tuning values, and mission script launching (`START_NEW_SCRIPT` may conflict with active mission state — save first and test on a throwaway save). The satchel/outfits/compendium actions use best-effort native calls and may be no-ops until item/unlock hashes are verified on console.
- **Companion/vehicle horse mounting and AI tasks** depend on script state and may need a moment or open ground.

## Credits

- Based on the architecture and verified CUSA08519 offsets of [ricardoofnl/cowboy-menu](https://github.com/ricardoofnl/cowboy-menu) (MIT).
- Native hashes from community RDR2 native databases; model/weapon/script identifiers from community RDR3 discoveries.
- Red Dead Redemption 2 is a trademark of Take-Two Interactive. This project is not affiliated with or endorsed by them.
