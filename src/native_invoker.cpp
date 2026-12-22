#define NATIVE_HASH_TABLE
#include "native_hashes_132.h"
#include "native_invoker.h"
#include <stdio.h>

uint64_t g_base = 0;
const char *g_title_id = "";
uint64_t g_native_off[NAT_COUNT] = { 0 };
static bool s_eu = false;

uint32_t joaat(const char *str) {
    uint32_t h = 0;
    if (!str) return 0;
    for (; *str; str++) {
        unsigned char c = (unsigned char)*str;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        h += c;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

// ---- minimal ELF64 structures (no elf.h needed in the PS4 sysroot) ----
struct Elf64Ehdr {
    unsigned char e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};
struct Elf64Phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
};
struct LoadSeg { uint64_t start, end; uint32_t flags; };
struct ScanHit { int id; uint64_t off; };

static int find_native_by_hash(uint64_t hash) {
    for (int i = 0; i < NAT_COUNT; i++)
        if (kNativeHashInfo[i].hash == hash) return i;
    return -1;
}

int native_resolver_scan_image(uint64_t base) {
    if (!base) return -1;
    const Elf64Ehdr *eh = (const Elf64Ehdr *)(uintptr_t)base;
    if (eh->e_ident[0] != 0x7f || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L' || eh->e_ident[3] != 'F') return -1;
    if (eh->e_ident[4] != 2 || eh->e_ident[5] != 1) return -1;   // ELF64 little endian
    if (eh->e_phentsize != sizeof(Elf64Phdr) || eh->e_phnum == 0 || eh->e_phnum > 32) return -1;

    LoadSeg segs[32];
    int nseg = 0;
    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        const Elf64Phdr *ph = (const Elf64Phdr *)(uintptr_t)(base + eh->e_phoff + (uint64_t)i * eh->e_phentsize);
        if (ph->p_type != 1 || ph->p_memsz == 0) continue;                 // PT_LOAD only
        if (ph->p_vaddr > (1ULL << 40) || ph->p_memsz > (256ULL << 20)) continue; // sanity
        segs[nseg].start = base + ph->p_vaddr;
        segs[nseg].end = segs[nseg].start + ph->p_memsz;
        segs[nseg].flags = ph->p_flags;
        nseg++;
    }
    if (!nseg) return -1;

    static unsigned char s_seen[NAT_COUNT];
    memset(s_seen, 0, sizeof s_seen);
    ScanHit hits[64];
    int nhits = 0;

    for (int s = 0; s < nseg; s++) {
        if (!(segs[s].flags & 1)) continue;                  // PF_X
        const unsigned char *p = (const unsigned char *)(uintptr_t)segs[s].start;
        uint64_t size = segs[s].end - segs[s].start;
        if (size < 17) continue;
        for (uint64_t i = 0; i + 17 <= size; i++) {
            if (p[i] != 0x48 || p[i + 1] != 0xB9) continue;
            uint64_t hash;
            memcpy(&hash, p + i + 2, 8);
            int id = find_native_by_hash(hash);
            if (id < 0) continue;
            // lea rdx, [rip+rel32]  ->  48 8D 15 <rel32>
            if (p[i + 10] != 0x48 || p[i + 11] != 0x8D || p[i + 12] != 0x15) continue;
            int32_t rel;
            memcpy(&rel, p + i + 13, 4);
            uint64_t anchor = segs[s].start + i;
            uint64_t target = (uint64_t)((int64_t)(anchor + 17) + (int64_t)rel);
            bool in_image = false;
            for (int k = 0; k < nseg; k++) {
                if (target >= segs[k].start && target < segs[k].end) { in_image = true; break; }
            }
            if (!in_image) continue;
            if (s_seen[id]) continue;
            s_seen[id] = 1;
            uint64_t off = target - base;
            g_native_off[id] = off;
            if (nhits < (int)(sizeof hits / sizeof hits[0])) {
                hits[nhits].id = id;
                hits[nhits].off = off;
                nhits++;
            }
        }
    }
    return nhits;
}

bool native_resolver_init(uint64_t base, const char *titleid, char *report, int report_cap) {
    g_base = base;
    g_title_id = titleid ? titleid : "";
    s_eu = (strcmp(g_title_id, "CUSA08519") == 0);

    int fallback = 0;
    for (int i = 0; i < NAT_COUNT; i++) {
        g_native_off[i] = s_eu ? kNativeHashInfo[i].eu_fallback_off : 0;
        if (g_native_off[i]) fallback++;
    }
    int scanned = native_resolver_scan_image(base);
    if (scanned < 0) scanned = 0;

    static const NativeId critical[] = {
        NAT_GET_FRAME_COUNT, NAT_GET_PLAYER_PED, NAT_PLAYER_ID, NAT_PLAYER_PED_ID,
        NAT_DOES_ENTITY_EXIST, NAT_DRAW_RECT, NAT_VAR_STRING, NAT_BG_DISPLAY_TEXT,
        NAT_IS_DISABLED_CONTROL_JUST_PRESSED, NAT_DISABLE_CONTROL_ACTION,
        NAT_SET_INPUT_EXCLUSIVE, NAT_NETWORK_IS_SESSION_STARTED, NAT_NETWORK_IS_IN_SESSION,
    };
    int ok = 0, total = 0, resolved = 0;
    for (int i = 0; i < NAT_COUNT; i++) if (g_native_off[i]) resolved++;
    for (unsigned i = 0; i < sizeof critical / sizeof critical[0]; i++) {
        total++;
        if (g_native_off[critical[i]]) ok++;
    }
    if (report && report_cap > 0) {
        snprintf(report, (size_t)report_cap,
                 "native resolver: title=%s scan=%d fallback=%d resolved=%d/%d critical=%d/%d",
                 g_title_id, scanned, fallback, resolved, (int)NAT_COUNT, ok, total);
    }
    return ok == total && total > 0;
}

bool native_is_eu(void) { return s_eu; }
