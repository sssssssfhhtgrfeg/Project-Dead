// Host tests: joaat, native hash table, ELF anchor scanner, data tables, kill-switch logic.
#define NATIVE_HASH_TABLE
#include "native_invoker.h"
#include "cheats.h"
#include "menu_ui.h"
#include "menu_pages.h"
#include "native_tables.h"
#include "teleports.h"
#include "spawner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#if defined(__x86_64__)
#include <stdint.h>
#endif

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); g_fail++; } } while (0)

// ---------- fake ELF64 image builder ----------
static void put16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

static const NativeId kCritical[] = {
    NAT_GET_FRAME_COUNT, NAT_GET_PLAYER_PED, NAT_PLAYER_ID, NAT_PLAYER_PED_ID,
    NAT_DOES_ENTITY_EXIST, NAT_DRAW_RECT, NAT_VAR_STRING, NAT_BG_DISPLAY_TEXT,
    NAT_IS_DISABLED_CONTROL_JUST_PRESSED, NAT_DISABLE_CONTROL_ACTION,
    NAT_SET_INPUT_EXCLUSIVE, NAT_NETWORK_IS_SESSION_STARTED, NAT_NETWORK_IS_IN_SESSION,
};

static uint8_t *build_fake_elf(const NativeId *ids, int count) {
    const size_t size = 0x4000;
    uint8_t *mem = (uint8_t *)calloc(1, size);
    if (!mem) return NULL;
    mem[0] = 0x7f; mem[1] = 'E'; mem[2] = 'L'; mem[3] = 'F';
    mem[4] = 2;          // ELFCLASS64
    mem[5] = 1;          // ELFDATA2LSB
    mem[6] = 1;          // EV_CURRENT
    put16(mem + 16, 2);  // ET_EXEC
    put16(mem + 18, 62); // x86-64
    put32(mem + 20, 1);
    put64(mem + 32, 64); // e_phoff
    put16(mem + 52, 64); // e_ehsize
    put16(mem + 54, 56); // e_phentsize
    put16(mem + 56, 1);  // e_phnum: one PT_LOAD (R+X) covering 0..size
    uint8_t *ph = mem + 64;
    put32(ph + 0, 1);          // PT_LOAD
    put32(ph + 4, 5);          // PF_R | PF_X
    put64(ph + 8, 0);          // p_offset
    put64(ph + 16, 0);         // p_vaddr
    put64(ph + 24, 0);         // p_paddr
    put64(ph + 32, size);      // p_filesz
    put64(ph + 40, size);      // p_memsz
    put64(ph + 48, 0x1000);    // p_align

    const uint64_t handlerOff = 0x800;   // fake native handler target
    for (int i = 0; i < count; i++) {
        uint64_t anchor = 0x1000 + (uint64_t)i * 32;
        uint8_t *a = mem + anchor;
        a[0] = 0x48; a[1] = 0xB9;
        uint64_t hash = 0;
        for (int k = 0; k < NAT_COUNT; k++)
            if (kNativeHashInfo[k].id == ids[i]) { hash = kNativeHashInfo[k].hash; break; }
        put64(a + 2, hash);
        a[10] = 0x48; a[11] = 0x8D; a[12] = 0x15;
        int64_t rel = (int64_t)handlerOff - (int64_t)(anchor + 17);
        put32(a + 13, (uint32_t)(int32_t)rel);
    }
    return mem;
}

static void test_joaat(void) {
    CHECK(joaat("weapon_revolver_cattleman") == 0x169F59F7u, "joaat cattleman revolver");
    CHECK(joaat("mp_male") == 0xF5C1611Eu, "joaat mp_male");
    CHECK(joaat("mp_female") == 0xA7AF20C0u, "joaat mp_female");
    CHECK(joaat("player_zero") == 0x0D7114C9u, "joaat player_zero");
    CHECK(joaat("INPUT_MOVE_UP") == 0x8795C4EDu, "joaat INPUT_MOVE_UP");
    CHECK(joaat("ADD_REASON_DEFAULT") == 0x2CD419DCu, "joaat ADD_REASON_DEFAULT");
    CHECK(joaat("Weapon_Revolver_Cattleman") == joaat("weapon_revolver_cattleman"), "joaat is case insensitive");
    CHECK(joaat("") == 0, "joaat empty");
    CHECK(joaat(NULL) == 0, "joaat null");
    CHECK(joaat("weapon_revolver_cattleman") != joaat("weapon_revolver_schofield"), "joaat distinct");
}

static void test_native_table(void) {
    int netIds = 0;
    for (int i = 0; i < NAT_COUNT; i++) {
        CHECK(kNativeHashInfo[i].id == i, "native table row order matches enum");
        CHECK(kNativeHashInfo[i].hash != 0, "native hash nonzero");
        CHECK(kNativeHashInfo[i].name != NULL && kNativeHashInfo[i].name[0], "native name present");
        if (strncmp(kNativeHashInfo[i].name, "NETWORK_", 8) == 0) {
            const char *n = kNativeHashInfo[i].name;
            bool allowed = strcmp(n, "NETWORK_IS_SESSION_STARTED") == 0 ||
                           strcmp(n, "NETWORK_IS_IN_SESSION") == 0 ||
                           strcmp(n, "NETWORK_IS_SESSION_ACTIVE") == 0;
            CHECK(allowed, "only read-only session query NETWORK natives are present");
            netIds++;
        }
        for (int j = i + 1; j < NAT_COUNT; j++)
            CHECK(kNativeHashInfo[i].hash != kNativeHashInfo[j].hash, "native hashes are unique");
    }
    CHECK(netIds >= 2, "offline kill-switch natives are in the table");
    int foundStarted = 0, foundIn = 0;
    for (int i = 0; i < NAT_COUNT; i++) {
        if (kNativeHashInfo[i].id == NAT_NETWORK_IS_SESSION_STARTED) foundStarted = 1;
        if (kNativeHashInfo[i].id == NAT_NETWORK_IS_IN_SESSION) foundIn = 1;
    }
    CHECK(foundStarted && foundIn, "both kill-switch natives present");
}

static void test_tables(void) {
    CHECK(COUNT_OF(kStoryModels) == 7, "7 story character models");
    CHECK(COUNT_OF(kRdoModels) == 2, "2 offline RDO models");
    CHECK(COUNT_OF(kAnimalModels) == 9, "9 animal/special models");
    CHECK(COUNT_OF(kCompanionDefs) == 9, "9 companion choices");
    CHECK(COUNT_OF(kRareHorses) == 10, "10 rare horses");
    CHECK(COUNT_OF(kVehicles) == 12, "12 vehicles / wagons / boats / train");
    CHECK(COUNT_OF(kLegendaryAnimals) == 12, "12 legendary animals");
    CHECK(COUNT_OF(kNpcModels) == 8, "8 story/RDO NPC models");
    CHECK(COUNT_OF(kWeathers) == 18, "18 weather types");
    CHECK(COUNT_OF(kTeleports) == 18, "18 teleport presets");
    CHECK(COUNT_OF(kStoryScripts) == 13, "13 story scripts");
    CHECK(COUNT_OF(kRdoOfflineScripts) == 12, "12 offline RDO scripts");
    CHECK(COUNT_OF(kWeaponNames) >= 40, "full weapon list");
    CHECK(COUNT_OF(kLoadoutWeapons) == COUNT_OF(kLoadoutLabels), "companion loadout tables match");
    CHECK(COUNT_OF(kNpcWeapons) == COUNT_OF(kNpcWeaponLabels), "npc weapon tables match");
    for (int i = 0; i < COUNT_OF(kTeleports); i++) {
        CHECK(kTeleports[i].label && kTeleports[i].label[0], "teleport label present");
        CHECK(kTeleports[i].x > -10000.0f && kTeleports[i].x < 10000.0f, "teleport x sane");
        CHECK(kTeleports[i].y > -10000.0f && kTeleports[i].y < 10000.0f, "teleport y sane");
    }
    for (int i = 0; i < COUNT_OF(kWeathers); i++)
        CHECK(kWeathers[i].weather[0] >= 'A' && kWeathers[i].weather[0] <= 'Z', "weather hash name uppercase");
    CHECK(COMPANION_MAX == 7, "companion limit 7");
}

static void test_resolver(void) {
    // 1) complete anchor set on a US image resolves all critical natives via the hash scan
    uint8_t *img = build_fake_elf(kCritical, (int)(sizeof kCritical / sizeof kCritical[0]));
    CHECK(img != NULL, "fake image allocated");
    uint64_t base = (uint64_t)(uintptr_t)img;
    int hits = native_resolver_scan_image(base);
    CHECK(hits >= (int)(sizeof kCritical / sizeof kCritical[0]), "scanner finds every anchor");
    CHECK(g_native_off[NAT_GET_FRAME_COUNT] == 0x800, "scanner resolves handler offset");
    CHECK(g_native_off[NAT_PLAYER_ID] == 0x800, "scanner resolves player id offset");
    char report[192];
    CHECK(native_resolver_init(base, "CUSA03041", report, (int)sizeof report), "US resolver succeeds when all critical anchors are present");
    CHECK(strstr(report, "CUSA03041") != NULL, "resolver report names title");
    CHECK(g_native_off[NAT_NETWORK_IS_SESSION_STARTED] == 0x800, "network native resolved for US");

    // 2) fail closed: US image missing critical anchor(s) must fail init
    NativeId partial[1] = { NAT_GET_FRAME_COUNT };
    uint8_t *img2 = build_fake_elf(partial, 1);
    CHECK(native_resolver_init((uint64_t)(uintptr_t)img2, "CUSA03041", report, (int)sizeof report) == false,
          "US resolver fails closed when critical natives are missing");
    free(img2);

    // 3) non-ELF image is rejected by the scanner
    uint8_t junk[128] = { 0 };
    CHECK(native_resolver_scan_image((uint64_t)(uintptr_t)junk) == -1, "scanner rejects non-ELF memory");

    // restore clean resolver state for later tests
    memset(g_native_off, 0, sizeof g_native_off);
    g_base = 0;
    free(img);
}

#if defined(__x86_64__)
static void write_stub(uint8_t *page, int off, uint32_t value) {
    // mov rax, [rdi] ; mov qword ptr [rax], imm32 ; ret
    // rdi = NativeCtx*, [rdi] = ctx->ret pointer, result is stored through it
    page[off + 0] = 0x48; page[off + 1] = 0x8B; page[off + 2] = 0x07;
    page[off + 3] = 0x48; page[off + 4] = 0xC7; page[off + 5] = 0x00;
    memcpy(page + off + 6, &value, 4);
    page[off + 10] = 0xC3;
}

static void test_kill_switch(void) {
    uint8_t *page = (uint8_t *)mmap(NULL, 0x1000, PROT_READ | PROT_WRITE | PROT_EXEC,
                                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(page != MAP_FAILED, "executable stub page allocated");
    if (page == MAP_FAILED) return;
    memset(page, 0xC3, 0x1000); // default: ret (writes nothing, return value stays 0)
    write_stub(page, 0x100, 0);
    write_stub(page, 0x140, 0);
    g_base = (uint64_t)(uintptr_t)page;
    memset(g_native_off, 0, sizeof g_native_off);
    g_native_off[NAT_NETWORK_IS_SESSION_STARTED] = 0x100;
    g_native_off[NAT_NETWORK_IS_IN_SESSION] = 0x140;

    CHECK(security_online_detected() == false, "offline: no session started / not in session");
    write_stub(page, 0x100, 1);
    CHECK(security_online_detected() == true, "online detected via NETWORK_IS_SESSION_STARTED");
    write_stub(page, 0x100, 0);
    write_stub(page, 0x140, 1);
    CHECK(security_online_detected() == true, "online detected via NETWORK_IS_IN_SESSION");
    write_stub(page, 0x140, 0);
    CHECK(security_online_detected() == false, "both clear -> offline again");

    // engage kill switch with features enabled
    cheats_defaults();
    spawner_init();
    plugin_set_active(true);
    g_feat.god = 1;
    g_feat.semi_god = 1;
    g_feat.inf_deadeye = 1;
    g_feat.never_wanted = 1;
    g_feat.super_run = 1;
    g_feat.infinite_ammo = 1;
    g_feat.explosive_ammo = 1;
    g_feat.horse_god = 1;
    g_feat.vehicle_god = 1;
    g_feat.lock_weather = 1;
    g_feat.freeze_time = 1;
    g_feat.gravity_mode = 2;
    g_feat.blackout = 1;
    g_feat.reveal_map = 1;
    g_feat.noclip = 1;
    g_feat.show_debug = 1;
    ui_set_root(pages_build_root);
    CHECK(plugin_is_active(), "plugin active before kill switch");
    CHECK(security_engage_kill_switch() == true, "kill switch fires");
    CHECK(plugin_is_active() == false, "kill switch deactivates the plugin");
    CHECK(g_feat.god == 0 && g_feat.semi_god == 0 && g_feat.inf_deadeye == 0 && g_feat.never_wanted == 0 &&
          g_feat.super_run == 0 && g_feat.infinite_ammo == 0 && g_feat.explosive_ammo == 0 &&
          g_feat.horse_god == 0 && g_feat.vehicle_god == 0 && g_feat.lock_weather == 0 &&
          g_feat.freeze_time == 0 && g_feat.gravity_mode == 0 && g_feat.blackout == 0 &&
          g_feat.reveal_map == 0 && g_feat.noclip == 0 && g_feat.show_debug == 0,
          "kill switch disables every cheat toggle");
    CHECK(ui_is_open() == false, "kill switch unloads the UI");
    munmap(page, 0x1000);
    memset(g_native_off, 0, sizeof g_native_off);
    g_base = 0;
}
#endif

int main(void) {
    test_joaat();
    test_native_table();
    test_tables();
    test_resolver();
    CHECK(ui_is_open() == false, "menu starts closed");
#if defined(__x86_64__)
    test_kill_switch();
#else
    puts("kill-switch stub tests skipped (not x86_64 host)");
#endif
    puts(g_fail ? "core tests: FAILED" : "core tests: ok");
    return g_fail ? 1 : 0;
}
