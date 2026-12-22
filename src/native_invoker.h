#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "native_hashes_132.h"

// RDR2 script-native ABI (scrNativeCallContext).
// ret points at the return slot(s); args is an array of 8-byte slots.
typedef struct {
    void*    ret;   // +0x00
    uint32_t argc;  // +0x08
    uint32_t _pad;  // +0x0c
    void*    args;  // +0x10
} NativeCtx;

typedef void (*NativeFn)(NativeCtx*);

// RAGE scrVector3 used by RDR2 native args/out params: one component per 8-byte slot.
struct ScrVec3 { float x; uint32_t _p0; float y; uint32_t _p1; float z; uint32_t _p2; };
struct Vec3 { float x, y, z; };

extern uint64_t g_base;                    // running eboot base
extern const char *g_title_id;             // CUSA08519 (EU) or CUSA03041 (US)
extern uint64_t g_native_off[NAT_COUNT];   // resolved handler offsets from g_base

// Scan the loaded ELF image for native registration anchors
// (48 B9 <hash64> 48 8D 15 <rel32>) and fill g_native_off.
// Returns the number of handlers found, or -1 if the image is not a valid ELF64.
int  native_resolver_scan_image(uint64_t base);

// Resolve all natives for the given eboot. Uses the verified CUSA08519 offsets as a
// fallback and the hash-anchor scan for both regions. Returns true when every
// critical native resolved.
bool native_resolver_init(uint64_t base, const char *titleid, char *report, int report_cap);

bool native_is_eu(void);
inline bool native_has(NativeId id) { return g_native_off[id] != 0; }

// ---- argument helpers ----
inline uint64_t fbits(float f) { union { float f; uint32_t u; } u; u.f = f; return (uint64_t)u.u; }
inline uint64_t ptrbits(const void *p) { return (uint64_t)(uintptr_t)p; }
inline uint64_t u32(uint32_t v) { return (uint64_t)v; }
inline uint64_t i32(int v) { return (uint64_t)(uint32_t)v; }

inline uint64_t nat_raw(uint64_t off, const uint64_t *args, uint32_t count) {
    if (!off) return 0;
    uint64_t ret[3] = { 0, 0, 0 };   // room for Vector3 returns
    uint64_t argbuf[16];
    memset(argbuf, 0, sizeof argbuf);
    for (uint32_t i = 0; i < count && i < 16; i++) argbuf[i] = args[i];
    NativeCtx ctx;
    ctx.ret = ret;
    ctx.argc = count;
    ctx._pad = 0;
    ctx.args = argbuf;
    ((NativeFn)(uintptr_t)(g_base + off))(&ctx);
    return ret[0];
}

// Generic call with up to 16 arguments. Cast every argument to uint64_t at the call site:
// integers as (uint32_t)x, floats through fbits(x), pointers through ptrbits(p).
template <typename... Args>
inline uint64_t NCall(NativeId id, Args... args) {
    uint64_t a[(sizeof...(Args) ? sizeof...(Args) : 1)] = { (uint64_t)args... };
    return nat_raw(g_native_off[id], a, (uint32_t)sizeof...(Args));
}

// Call a Vector3-returning native. Components sit in the low 32 bits of 3 qwords.
template <typename... Args>
inline Vec3 NCallVec3(NativeId id, Args... args) {
    Vec3 v = { 0.0f, 0.0f, 0.0f };
    uint64_t off = g_native_off[id];
    if (!off) return v;
    uint64_t a[(sizeof...(Args) ? sizeof...(Args) : 1)] = { (uint64_t)args... };
    uint64_t out[3] = { 0, 0, 0 };
    NativeCtx ctx;
    ctx.ret = out;
    ctx.argc = (uint32_t)sizeof...(Args);
    ctx._pad = 0;
    ctx.args = a;
    ((NativeFn)(uintptr_t)(g_base + off))(&ctx);
    uint32_t x = (uint32_t)out[0], y = (uint32_t)out[1], z = (uint32_t)out[2];
    memcpy(&v.x, &x, 4); memcpy(&v.y, &y, 4); memcpy(&v.z, &z, 4);
    return v;
}

// ---- common entity/player helpers ----
inline int player_id(void) { return (int)NCall(NAT_PLAYER_ID); }
inline int player_ped(void) {
    int p = (int)NCall(NAT_PLAYER_PED_ID);
    if (!p) p = (int)NCall(NAT_GET_PLAYER_PED, (uint32_t)0xFF);
    return p;
}
inline bool entity_exists(int e) {
    return e != 0 && NCall(NAT_DOES_ENTITY_EXIST, (uint32_t)e) != 0;
}
inline bool entity_alive(int e) {
    return entity_exists(e) && NCall(NAT_IS_ENTITY_DEAD, (uint32_t)e) == 0;
}
inline Vec3 entity_coords(int e) { return NCallVec3(NAT_GET_ENTITY_COORDS, (uint32_t)e, 1, 0); }
inline float entity_heading(int e) { return (float)(uint32_t)NCall(NAT_GET_ENTITY_HEADING, (uint32_t)e); }
inline void scrvec_from_vec(const Vec3 &v, ScrVec3 *o) {
    memset(o, 0, sizeof *o); o->x = v.x; o->y = v.y; o->z = v.z;
}
inline Vec3 vec_from_scrvec(const ScrVec3 &s) { Vec3 v = { s.x, s.y, s.z }; return v; }
inline void scrvec_to_float_out(const ScrVec3 &s, float *x, float *y, float *z) {
    if (x) *x = s.x;
    if (y) *y = s.y;
    if (z) *z = s.z;
}

// joaat (Jenkins one-at-a-time, lowercased) for model, weapon, weather and input names.
uint32_t joaat(const char *str);
