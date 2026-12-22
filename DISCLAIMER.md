# Disclaimer

This project is an **independent, non-commercial, educational open-source modification** strictly for **offline single-player Story Mode** and **local sandbox testing** of Red Dead Redemption 2 on a PlayStation 4 console that you own.

- This project is **not affiliated with, endorsed by, or connected to Rockstar Games, Take-Two Interactive, or Sony Interactive Entertainment**.
- This project contains **zero copyrighted game files**, **no retail binaries (`eboot.bin`)**, **no proprietary Sony SDK headers**, **no PSN or Social Club bypasses**, and **no online multiplayer features**.
- This project does not modify, spoof or interact with Rockstar services, PlayStation Network, or any multi-user server.
- All game model names, native hashes and script names are identifiers only and are derived from public community documentation.

## Hard offline kill-switch

The per-frame hook calls `NETWORK_IS_SESSION_STARTED()` and `NETWORK_IS_IN_SESSION()` before doing any work. If an active online session is ever detected, the plugin:

1. disables all cheats and restores persistent state,
2. clears and deletes active spawns and companions,
3. unloads the on-screen UI, and
4. stops processing inside the hook.

The plugin contains **no** `NETWORK::*` session manipulation natives, **no** PSN bypasses and **no** server hooks. The only network natives referenced are the two read-only session checks above.

## Use at your own risk

The software is provided "AS IS", without warranty of any kind. Use it only with a legally owned copy of the game, offline, for personal education and local testing. You are responsible for complying with all applicable laws and the terms that apply to your console and game.

## Takedown requests

If you are a rights holder and believe any content in this repository infringes your rights, see [SECURITY.md](SECURITY.md). We will act rapidly to resolve valid requests.
