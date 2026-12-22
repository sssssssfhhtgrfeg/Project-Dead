# Security and IP Policy

## Scope

This repository contains only original source code (C++), build scripts, documentation, and community-derived identifiers (native hashes, model names, script names). It does **not** host or distribute:

- retail game binaries (`eboot.bin`) or any extracted game assets,
- proprietary Sony SDK headers or leaked libraries,
- PSN / Social Club bypasses, authentication tokens, or online cheat code,
- `NETWORK::*` session manipulation natives or multi-user server hooks.

## Offline guarantee

The plugin checks `NETWORK_IS_SESSION_STARTED()` and `NETWORK_IS_IN_SESSION()` in its per-frame hook. When either reports an online session, the kill-switch disables all features, clears spawns, closes the UI, and stops hook processing. The plugin refuses to load if its critical natives (including both session checks) cannot be resolved.

## Security contact

Please report security issues privately using **GitHub Security Advisories** for this repository (Security tab -> "Report a vulnerability"). If advisories are unavailable, open a GitHub issue with the title `SECURITY` and no exploit details, and a maintainer will provide a private channel.

We aim to acknowledge reports within 72 hours and ship a fix or mitigation as fast as practical.

## IP / DMCA contact

If you are a rights holder and believe content in this repository infringes your copyright or other rights:

1. Open a GitHub issue titled `IP / DMCA Takedown Request` on this repository, or use GitHub's standard DMCA / trademark reporting process for the repository.
2. Identify the exact file(s) and the material at issue, and explain your rights.
3. We will review the request promptly and remove or modify the disputed material while the claim is resolved.

We respond to valid requests rapidly, normally within a few business days, and we cooperate fully with legitimate rights-holder requests.

## Repository hygiene

- `*.prx`, `*.elf`, `*.o`, `*.a`, `*.bin`, `*.pkg`, `*.sfo`, `build/`, `dist/`, `.env` and local test overrides are excluded via `.gitignore`.
- Build artifacts must never be committed; use GitHub Actions artifacts or Releases instead.
