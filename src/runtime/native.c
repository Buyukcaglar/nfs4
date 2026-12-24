/* Native versions of hot game routines, listed in NATIVE in tools/lifter/emit.py. The lifted body of
 * each stays in the build as the fallback: a native version returns 0 when it declines a call (for
 * example when its output would overlap its input), and the lifted code then runs instead.
 *
 * Why: on the PS3 every guest float the lifted code reads goes lwbrx (integer register) -> stack ->
 * lfs, and every float it writes the other way round. The Cell stalls about 40 cycles on each of these
 * load-hit-stores. Here the guest words are copied in bulk into host buffers first, the float maths
 * reads them from there well after they were stored, and the results go back the same way. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "x86.h"
#include "plat.h"
void x86_trace_enter(struct Cpu *c, unsigned int addr);   /* a scheduling point too: keep */

#define CHUNK 32

static inline int overlaps(uint32_t a, uint32_t alen, uint32_t b, uint32_t blen) {
    return a < b + blen && b < a + alen;
}

static inline void native_ret(Cpu *c, uint32_t pop) {
    c->r[4] += 4u + pop;
    if (x86_prof_on) x86_prof_ret(c);
}

/* counters of the split projection loop (none here yet; the renderers log them) */
uint64_t native_split_calls, native_split_points, native_whole_points, native_split_back, native_split_busy;
int native_split_on;
void rt_log(const char *fmt, ...);
extern int x86_det;

/* 0x54bb10: n points (12 bytes) through a 3x3 matrix, no translation: eax n, edx points, ebx matrix,
 * ecx output (may be the input itself). Each sum as the x87 code forms it: (x*M0 + y*M3) + z*M6 and
 * so on, in double like the lifted code, rounded to float on the store. Registers as the original
 * leaves them. Declines when the output overlaps the input other than exactly, or the matrix. */
static int native_54bb10_(Cpu *c) {
    uint8_t *const m = x86_mem;
    int32_t n = (int32_t)c->r[0];
    uint32_t src = c->r[2], mat = c->r[3], dst = c->r[1], i, k;
    uint32_t w[9], in[CHUNK * 3], ob[CHUNK * 3];
    float f[9], pin[CHUNK * 3], out[CHUNK * 3];
    double M[9];
    if (n <= 0) {                                      /* eax = edx, nothing else changes */
        x86_trace_enter(c, 0x54bb10u);
        c->r[0] = src;
        native_ret(c, 0);
        return 1;
    }
    if ((uint32_t)n > 0x01000000u || (dst != src && overlaps(dst, 12u * (uint32_t)n, src, 12u * (uint32_t)n)) ||
        overlaps(dst, 12u * (uint32_t)n, mat, 36))
        return 0;
    x86_trace_enter(c, 0x54bb10u);
    for (i = 0; i < 9; i++) w[i] = x86_ld32_(m, mat + 4u * i);
    memcpy(f, w, sizeof f);
    for (i = 0; i < 9; i++) M[i] = f[i];
    for (i = 0; i < (uint32_t)n;) {
        uint32_t cnt = (uint32_t)n - i > CHUNK ? CHUNK : (uint32_t)n - i;
        for (k = 0; k < cnt * 3; k++) in[k] = x86_ld32_(m, src + 12u * i + 4u * k);
        memcpy(pin, in, cnt * 12u);
        for (k = 0; k < cnt; k++) {
            double x = pin[3 * k], y = pin[3 * k + 1], z = pin[3 * k + 2];
            out[3 * k] = (float)((x * M[0] + y * M[3]) + z * M[6]);
            out[3 * k + 1] = (float)((x * M[1] + y * M[4]) + z * M[7]);
            out[3 * k + 2] = (float)((x * M[2] + y * M[5]) + z * M[8]);
        }
        memcpy(ob, out, cnt * 12u);
        for (k = 0; k < cnt * 3; k++) x86_st32_(m, dst + 12u * i + 4u * k, ob[k]);
        i += cnt;
    }
    c->r[0] = src + 12u * (uint32_t)n;
    c->r[3] = dst + 12u * ((uint32_t)n - 1u);
    c->r[1] = dst + 12u * (uint32_t)n;
    c->r[2] = mat;
    native_ret(c, 0);
    return 1;
}

/* 0x5470e0: n dot products of 12-byte vectors with one vector: eax n, edx vectors, ebx the vector,
 * ecx output floats. (x*v0 + y*v1) + z*v2 in double, rounded to float. Registers as the original
 * leaves them. Declines when the output overlaps the inputs. */
static int native_5470e0_(Cpu *c) {
    uint8_t *const m = x86_mem;
    int32_t n = (int32_t)c->r[0];
    uint32_t src = c->r[2], vec = c->r[3], dst = c->r[1], i, k;
    uint32_t w[3], in[CHUNK * 3], ob[CHUNK];
    float f[3], pin[CHUNK * 3], out[CHUNK];
    double V[3];
    if (n <= 0) {
        x86_trace_enter(c, 0x5470e0u);
        native_ret(c, 0);
        return 1;
    }
    if ((uint32_t)n > 0x01000000u || overlaps(dst, 4u * (uint32_t)n, src, 12u * (uint32_t)n) || overlaps(dst, 4u * (uint32_t)n, vec, 12))
        return 0;
    x86_trace_enter(c, 0x5470e0u);
    for (i = 0; i < 3; i++) w[i] = x86_ld32_(m, vec + 4u * i);
    memcpy(f, w, sizeof f);
    for (i = 0; i < 3; i++) V[i] = f[i];
    for (i = 0; i < (uint32_t)n;) {
        uint32_t cnt = (uint32_t)n - i > CHUNK ? CHUNK : (uint32_t)n - i;
        for (k = 0; k < cnt * 3; k++) in[k] = x86_ld32_(m, src + 12u * i + 4u * k);
        memcpy(pin, in, cnt * 12u);
        for (k = 0; k < cnt; k++) {
            double x = pin[3 * k], y = pin[3 * k + 1], z = pin[3 * k + 2];
            out[k] = (float)((x * V[0] + y * V[1]) + z * V[2]);
        }
        memcpy(ob, out, cnt * 4u);
        for (k = 0; k < cnt; k++) x86_st32_(m, dst + 4u * (i + k), ob[k]);
        i += cnt;
    }
    c->r[0] = src + 12u * ((uint32_t)n - 1u);
    c->r[2] = vec;
    c->r[1] = dst + 4u * (uint32_t)n;
    native_ret(c, 0);
    return 1;
}

void nfs4_0054bb10(Cpu *c);
void nfs4_005470e0(Cpu *c);

/* 0x564869: the game's MMX copy (behind its memmove): ebx bytes from
 * edx to eax. Aligns the destination with a byte, a word and a dword, then copies 128-byte, 32-byte
 * and 8-byte blocks through mm0-mm6 and the rest with a dword, a word and a byte. Here one copy, then
 * eax and edx past the end, ebx 0 and the MMX registers holding what the last block of each size
 * loaded, as the original leaves them; ecx kept. Declines on overlapping ranges, a negative count
 * or a wrap. */
static int native_564869_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t d = c->r[0], s = c->r[2], n = c->r[3], k;
    if ((int32_t)n < 0 || n > 0x4000000u || d + n < d || s + n < s || overlaps(d, n, s, n)) return 0;
    x86_trace_enter(c, 0x564869u);
    x86_copy_(m, d, s, n);
    if (d & 7) {                                       /* the alignment steps, as far as the count allows */
        if ((d & 1) && n >= 1) { d += 1; s += 1; n -= 1; }
        if ((d & 2) && n >= 2) { d += 2; s += 2; n -= 2; }
        if ((d & 4) && n >= 4) { d += 4; s += 4; n -= 4; }
    }
    k = n / 128u;
    if (k) {
        uint32_t b = s + 128u * (k - 1u);
        c->mm[0] = x86_ld64_(m, b); c->mm[4] = x86_ld64_(m, b + 0x20u); c->mm[5] = x86_ld64_(m, b + 0x40u);
        c->mm[6] = x86_ld64_(m, b + 0x60u); c->mm[1] = x86_ld64_(m, b + 0x68u); c->mm[2] = x86_ld64_(m, b + 0x70u);
        c->mm[3] = x86_ld64_(m, b + 0x78u);
    }
    s += 128u * k; n -= 128u * k;
    k = n / 32u;
    if (k) {
        uint32_t b = s + 32u * (k - 1u);
        c->mm[0] = x86_ld64_(m, b); c->mm[1] = x86_ld64_(m, b + 8u); c->mm[2] = x86_ld64_(m, b + 0x10u); c->mm[3] = x86_ld64_(m, b + 0x18u);
    }
    s += 32u * k; n -= 32u * k;
    k = n / 8u;
    if (k) c->mm[0] = x86_ld64_(m, s + 8u * (k - 1u));
    c->r[0] = c->r[0] + c->r[3];
    c->r[2] = c->r[2] + c->r[3];
    c->r[3] = 0;
    native_ret(c, 0);
    return 1;
}

/* 0x57a02d: mix 16-bit samples into a stereo 16-bit buffer (cdecl: volumes, count, samples, output).
 * The volumes are eight words: mm0 the left of lanes 0-3, mm1 the right. Four samples at a time:
 * left/right of sample i += (volume i * sample) >> 16 (pmulhw), with signed saturation (paddsw); the
 * last count mod 4 one at a time with lane 0. The counting is the original's own (a count of 0 would
 * mix five samples; counts <= 0 are left to it). Registers all kept (pushal/popal); mm2-mm4 and mm6
 * end as the original leaves them. Declines when the output overlaps the samples or the volumes. */
static inline uint16_t mix_mulh(uint16_t a, uint16_t b) { return (uint16_t)(((int32_t)(int16_t)a * (int16_t)b) >> 16); }
static inline uint16_t mix_adds(uint16_t a, uint16_t b) {
    int32_t v = (int32_t)(int16_t)a + (int16_t)b;
    return (uint16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}
static inline uint64_t mix_pack(uint16_t a, uint16_t b, uint16_t c2, uint16_t d) {
    return (uint64_t)a | (uint64_t)b << 16 | (uint64_t)c2 << 32 | (uint64_t)d << 48;
}

static int native_57a02d_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t S = c->r[4], vol = x86_ld32_(m, S + 4u), n = x86_ld32_(m, S + 8u), in = x86_ld32_(m, S + 12u), out = x86_ld32_(m, S + 16u);
    uint64_t v0, v1, m2 = 0, m3 = 0, m4 = 0, m6 = 0;
    uint16_t a[4], b[4];
    int32_t ecx = (int32_t)n;
    int k;
    if (ecx <= 0 || n > 0x1000000u || overlaps(out, 4u * n, in, 2u * n) || overlaps(out, 4u * n, vol, 16)) return 0;
    x86_trace_enter(c, 0x57a02du);
    v0 = x86_ld64_(m, vol); v1 = x86_ld64_(m, vol + 8u);
    for (k = 0; k < 4; k++) { a[k] = (uint16_t)(v0 >> 16 * k); b[k] = (uint16_t)(v1 >> 16 * k); }
    if ((n & 3u) && (ecx -= 4) < 0) goto tail;
    do {                                               /* four samples */
        uint64_t sm = x86_ld64_(m, in), o0 = x86_ld64_(m, out), o1 = x86_ld64_(m, out + 8u);
        uint16_t l[4], r[4];
        for (k = 0; k < 4; k++) { uint16_t x = (uint16_t)(sm >> 16 * k); l[k] = mix_mulh(a[k], x); r[k] = mix_mulh(b[k], x); }
        m2 = mix_pack(mix_adds((uint16_t)o0, l[0]), mix_adds((uint16_t)(o0 >> 16), r[0]),
                      mix_adds((uint16_t)(o0 >> 32), l[1]), mix_adds((uint16_t)(o0 >> 48), r[1]));
        m3 = mix_pack(mix_adds((uint16_t)o1, l[2]), mix_adds((uint16_t)(o1 >> 16), r[2]),
                      mix_adds((uint16_t)(o1 >> 32), l[3]), mix_adds((uint16_t)(o1 >> 48), r[3]));
        m4 = mix_pack(r[0], r[1], r[2], r[3]);
        m6 = sm;
        x86_st64_(m, out, m2); x86_st64_(m, out + 8u, m3);
        in += 8u; out += 16u;
        ecx -= 4;
    } while (ecx > 0);
    if (ecx == 0) goto done;
tail:
    ecx = -(ecx + 4);
    do {                                               /* one sample, lane 0 */
        uint16_t x = x86_ld16_(m, in), l = mix_mulh(a[0], x), r = mix_mulh(b[0], x);
        uint32_t o = x86_ld32_(m, out);
        m3 = mix_pack(mix_adds((uint16_t)o, l), mix_adds((uint16_t)(o >> 16), r), 0, 0);
        m2 = mix_pack(l, r, 0, 0);
        m4 = r;
        m6 = x;
        x86_st32_(m, out, (uint32_t)m3);
        in += 2u; out += 4u;
    } while (++ecx < 0);
done:
    c->mm[0] = v0; c->mm[1] = v1; c->mm[2] = m2; c->mm[3] = m3; c->mm[4] = m4; c->mm[6] = m6;
    native_ret(c, 0);
    return 1;
}


/* 0x438f10: the nearest of every fourth road node to a point (eax: x at +0, z at +8). The nodes are
 * 84 bytes from the pointer at 0x64f1a4, their count at 0x65a9d0; node 0 is the first guess and nodes
 * 4, 8, ... below the count are tried. Each distance is (dz*dz + dx*dx) in double, as the lifted x87
 * code forms it, rounded to float; a node wins unless its distance is >= the best one (so a NaN wins,
 * as the x87 compare leaves it). eax the index; the status word as the last compare leaves it. */
static int native_438f10_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t p = c->r[0], nodes = x86_ld32_(m, 0x64f1a4u), best_i = 0, i;
    int32_t n = (int32_t)x86_ld32_(m, 0x65a9d0u);
    double px, pz, d;
    float best;
    x86_trace_enter(c, 0x438f10u);
    px = x86_ldf32_(m, p); pz = x86_ldf32_(m, p + 8u);
    d = (pz - (double)x86_ldf32_(m, nodes + 8u)) * (pz - (double)x86_ldf32_(m, nodes + 8u));
    d = d + (px - (double)x86_ldf32_(m, nodes)) * (px - (double)x86_ldf32_(m, nodes));
    best = (float)d;
    for (i = 4; (int32_t)i < n; i += 4) {
        uint32_t a = nodes + 84u * i;
        double dz = pz - (double)x86_ldf32_(m, a + 8u), dx = px - (double)x86_ldf32_(m, a);
        float f;
        if (i + 8 < (uint32_t)n) __builtin_prefetch(m + nodes + 84u * (i + 8));
        f = (float)(dz * dz + dx * dx);
        c->fsw = x87_cmp(f, best);
        if (!(f >= best)) { best = f; best_i = i; }
    }
    c->r[0] = best_i;
    native_ret(c, 0);
    return 1;
}

/* 0x523810: join the 256 lists of the table at 0x86fab4 (8 bytes each: first, last), and with eax
 * set also the 4000 at 0x877fac going down, into one list: each non-empty list's first entry is
 * written over the link the list so far ends with (the word its last pointer points at). The result
 * (first, last) goes to esi, which comes back in eax. With 0x8287c8 clear, the pair at 0x829058 is
 * copied instead. esi ends 0x20 below the entry stack pointer (the original's frame copies); the
 * other registers are kept. Every load and store in the original's order. */
static int native_523810_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t out = c->r[6], head, tail, i, p;
    if (c->df) return 0;
    x86_trace_enter(c, 0x523810u);
    if (!x86_ld32_(m, 0x8287c8u)) {
        head = x86_ld32_(m, 0x829058u); tail = x86_ld32_(m, 0x82905cu);
    } else {
        head = x86_ld32_(m, 0x86fab4u); tail = x86_ld32_(m, 0x86fab8u);
        for (i = 1; i < 0x100u; i++) {
            p = 0x86fab4u + 8u * i;
            if (head) {
                uint32_t f = x86_ld32_(m, p);
                if (f) { x86_st32_(m, tail, f); tail = x86_ld32_(m, p + 4u); }
            } else { head = x86_ld32_(m, p); tail = x86_ld32_(m, p + 4u); }
        }
        if (c->r[0])
            for (i = 0, p = 0x877facu; i < 0xfa0u; i++, p -= 8u) {
                if (head) {
                    uint32_t f = x86_ld32_(m, p);
                    if (f) { x86_st32_(m, tail, f); tail = x86_ld32_(m, p + 4u); }
                } else { head = x86_ld32_(m, p); tail = x86_ld32_(m, p + 4u); }
            }
    }
    x86_st32_(m, out, head); x86_st32_(m, out + 4u, tail);
    c->r[0] = out;
    c->r[6] = c->r[4] - 0x20u;
    native_ret(c, 0);
    return 1;
}

/* 0x54c3d0: the C library's strstr (eax haystack, edx needle; eax the match or 0). edx as the
 * original leaves it: unchanged for an empty needle; its low byte the needle's character for a
 * one-character needle; else 0 (the original loads DS into it), then the last place the first
 * character was found, or 0 when the search ran out of places. Other registers kept. */
static int native_54c3d0_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t h = c->r[0], nd = c->r[2], end, nlen, s, k;
    uint8_t c0;
    if (c->df) return 0;
    x86_trace_enter(c, 0x54c3d0u);
    {   /* its frame as the original leaves it below the stack: later code reads such leftovers */
        uint32_t S = c->r[4];
        x86_st32_(m, S - 4u, c->r[3]); x86_st32_(m, S - 8u, c->r[1]); x86_st32_(m, S - 12u, c->r[6]);
        x86_st32_(m, S - 16u, c->r[7]); x86_st32_(m, S - 20u, c->r[5]);
    }
    c0 = m[nd];
    if (!c0) { native_ret(c, 0); return 1; }                       /* eax = haystack */
    if (!m[nd + 1]) {
        uint32_t r = 0;
        for (s = h;; s++) { uint8_t ch = m[s]; if (ch == c0) { r = s; break; } if (!ch) break; }
        c->r[2] = (c->r[2] & 0xffffff00u) | c0;
        c->r[0] = r;
        native_ret(c, 0);
        return 1;
    }
    for (end = h; m[end]; end++) ;
    for (nlen = 0; m[nd + nlen]; nlen++) ;
    c->r[2] = 0;                                       /* mov edx, ds (the lifter's DS reads 0) */
    x86_st32_(m, c->r[4] - 24u, end);                  /* the end pointer in its local; push es leaves 0 below */
    x86_st32_(m, c->r[4] - 28u, 0);
    s = h;
    for (;;) {
        uint32_t room = end - s, cand = 0;
        if (room < nlen) { c->r[0] = 0; break; }
        for (k = 0; k < room; k++) if (m[s + k] == c0) { cand = s + k; break; }
        c->r[2] = cand;
        if (!cand) { c->r[0] = 0; break; }
        for (k = 0; k < nlen && m[cand + k] == m[nd + k]; k++) ;
        if (k == nlen) { c->r[0] = cand; break; }
        s = cand + 1;
    }
    native_ret(c, 0);
    return 1;
}

/* 0x454100: transform, project and outcode n points (eax n, edx 12-byte points, ebx a 3x3 matrix,
 * ecx a translation, the stack argument 32-byte output records; ret 4). Each point:
 *   x' = ((x*M0 + y*M3) + z*M6) + T0 (and so on, in double, rounded to float) at +0, +4, +8, a z' of
 *   exactly 1.0 replaced by the bits 0x37800080; r = 1/z' (float) at +0xc; the screen point
 *   ((K0*r)*x' + C0, (K1*r)*y' + C1) over x', y' (K at 0x5b0950, C at 0x680f98); the outcode byte at
 *   +0x14: 0x10 when r's bits are negative or >= 0x680f94's, else 8/4 for y below/above 0x680f80/84
 *   and 1/2 for x below/above 0x680f78/7c, all compared as integers as the original does.
 * The original runs it as a pipeline (point i+1 transformed before point i is projected); with the
 * inputs apart from the output that is the same. eax, ebx, ecx and edx end as the last point's outcode
 * test leaves them. Declines when the output overlaps the points, matrix, translation or constants. */
static int native_454100_(Cpu *c) {
    uint8_t *const m = x86_mem;
    int32_t n = (int32_t)c->r[0];
    uint32_t src = c->r[2], mat = c->r[3], tr = c->r[1], dst = x86_ld32_(m, c->r[4] + 4u), i, k;
    uint32_t w[9], in[CHUNK * 3], ow[CHUNK * 5], lim[5], last_r = 0, last_x = 0, last_y = 0, last_z = 0, code = 0;
    float f[9], t[3], pin[CHUNK * 3], of[CHUNK * 4], K0, K1, C0, C1;
    double M[9], T[3];
    if (n <= 0) { x86_trace_enter(c, 0x454100u); native_ret(c, 4); return 1; }
    if ((uint32_t)n > 0x00100000u || overlaps(dst, 32u * (uint32_t)n, src, 12u * (uint32_t)n) || overlaps(dst, 32u * (uint32_t)n, mat, 36) ||
        overlaps(dst, 32u * (uint32_t)n, tr, 12) || overlaps(dst, 32u * (uint32_t)n, 0x5b0950u, 8) || overlaps(dst, 32u * (uint32_t)n, 0x680f78u, 0x28))
        return 0;
    x86_trace_enter(c, 0x454100u);
    for (i = 0; i < 9; i++) w[i] = x86_ld32_(m, mat + 4u * i);
    memcpy(f, w, sizeof f);
    for (i = 0; i < 9; i++) M[i] = f[i];
    for (i = 0; i < 3; i++) w[i] = x86_ld32_(m, tr + 4u * i);
    w[3] = x86_ld32_(m, 0x5b0950u); w[4] = x86_ld32_(m, 0x5b0954u); w[5] = x86_ld32_(m, 0x680f98u); w[6] = x86_ld32_(m, 0x680f9cu);
    memcpy(t, w, sizeof t); memcpy(&K0, &w[3], 4); memcpy(&K1, &w[4], 4); memcpy(&C0, &w[5], 4); memcpy(&C1, &w[6], 4);
    for (i = 0; i < 3; i++) T[i] = t[i];
    lim[0] = x86_ld32_(m, 0x680f94u); lim[1] = x86_ld32_(m, 0x680f80u); lim[2] = x86_ld32_(m, 0x680f84u);
    lim[3] = x86_ld32_(m, 0x680f78u); lim[4] = x86_ld32_(m, 0x680f7cu);
    for (i = 0; i < (uint32_t)n;) {
        uint32_t cnt = (uint32_t)n - i > CHUNK ? CHUNK : (uint32_t)n - i;
        for (k = 0; k < cnt * 3; k++) in[k] = x86_ld32_(m, src + 12u * i + 4u * k);
        memcpy(pin, in, cnt * 12u);
        for (k = 0; k < cnt; k++) {
            double x = pin[3 * k], y = pin[3 * k + 1], z = pin[3 * k + 2];
            float X = (float)(((x * M[0] + y * M[3]) + z * M[6]) + T[0]);
            float Y = (float)(((x * M[1] + y * M[4]) + z * M[7]) + T[1]);
            float Z = (float)(((x * M[2] + y * M[5]) + z * M[8]) + T[2]), R;
            if (Z == 1.0f) { uint32_t b = 0x37800080u; memcpy(&Z, &b, 4); }
            R = (float)(1.0 / (double)Z);
            of[4 * k] = (float)(((double)K0 * (double)R) * (double)X + (double)C0);
            of[4 * k + 1] = (float)(((double)K1 * (double)R) * (double)Y + (double)C1);
            of[4 * k + 2] = Z;
            of[4 * k + 3] = R;
        }
        memcpy(ow, of, cnt * 16u);
        for (k = 0; k < cnt; k++) {
            uint32_t d = dst + 32u * (i + k), sx = ow[4 * k], sy = ow[4 * k + 1], r = ow[4 * k + 3];
            x86_st32_(m, d, sx); x86_st32_(m, d + 4u, sy); x86_st32_(m, d + 8u, ow[4 * k + 2]); x86_st32_(m, d + 12u, r);
            if ((r & 0x80000000u) || (int32_t)r >= (int32_t)lim[0]) code = 0x10;
            else {
                code = 0;
                if ((sy & 0x80000000u) || (int32_t)sy < (int32_t)lim[1]) code |= 8;
                else if ((int32_t)sy > (int32_t)lim[2]) code |= 4;
                if ((sx & 0x80000000u) || (int32_t)sx < (int32_t)lim[3]) code |= 1;
                else if ((int32_t)sx > (int32_t)lim[4]) code |= 2;
            }
            m[d + 0x14u] = (uint8_t)code;
            last_r = r; last_x = sx; last_z = ow[4 * k + 2]; (void)last_y;
        }
        i += cnt;
    }
    if (code == 0x10) { c->r[0] = last_r; c->r[3] = 0x10; c->r[1] = lim[0]; c->r[2] = last_z; }
    else { c->r[0] = last_x; c->r[3] = code; c->r[1] = lim[3]; c->r[2] = lim[4]; }
    native_ret(c, 4);
    return 1;
}

/* ---- natives that call the driver and other guest routines ----------------------------------- */
/* the guest call sites of the original tick the deterministic clock (x86.h X86_TICK) */
void x86_det_tick(Cpu *c);
#define NATIVE_TICK() do { if (x86_det) x86_det_tick(c); } while (0)

static inline uint32_t fpu_copy(uint32_t v) {          /* fld dword; fstp dword: a signalling NaN comes out quiet */
    if ((v & 0x7f800000u) == 0x7f800000u && (v & 0x7fffffu) && !(v & 0x400000u)) v |= 0x400000u;
    return v;
}

/* a stdcall driver entry through its import slot, called from a frame whose esp is sp: the arguments
 * and the return address as the original pushes them; the driver pops its arguments */
static void drv_call(Cpu *c, uint32_t sp, uint32_t slot, uint32_t ret, const uint32_t *args, int n) {
    uint8_t *const m = x86_mem;
    int i;
    for (i = 0; i < n; i++) x86_st32_(m, sp - 4u * (uint32_t)(n - i), args[i]);   /* args[0] lowest (pushed last) */
    x86_st32_(m, sp - 4u * (uint32_t)n - 4u, ret);
    c->r[4] = sp - 4u * (uint32_t)n - 4u;
    NATIVE_TICK();
    x86_icall(c, x86_ld32_(m, slot));
    c->r[4] = sp;
}
static void setstate_at(Cpu *c, uint32_t sp, uint32_t ret, uint32_t state, uint32_t value) {
    uint32_t a[2]; a[0] = state; a[1] = value;
    drv_call(c, sp, 0x9e800cu, ret, a, 2);
}

/* the depth the driver gets for a car vertex: ((1 - w) * K + C), each step rounded to float as the
 * x87 code stores it, w at +0xc, the result at +8 (K, C at 0x5b0830, 0x5b0834) */
static inline void car_depth(uint8_t *m, uint32_t v, double K, double C) {
    float a = (float)(1.0 - (double)x86_ldf32_(m, v + 0xcu));
    a = (float)(K * (double)a);
    a = (float)(C + (double)a);
    x86_stf32_(m, v + 8u, a);
}

void nfs4_00454cd0(Cpu *c);
/* The polygon runs walk linked nodes scattered over memory, and the PS3's in-order CPU stalls some hundred cycles on
 * each cache miss. While a node is drawn, the next node's vertices and the node after it are fetched. Only hints:
 * no value is read early for use, and a hint on a bad address does nothing. n: vertices of the next node. */
static inline void prefetch_node(const uint8_t *m, uint32_t node, uint32_t end, uint32_t n) {
    uint32_t nx = x86_ld32_(m, node), k, nn;
    if (!nx) return;
    for (k = 0; k < n; k++) __builtin_prefetch(m + x86_ld32_(m, nx + 8u + 4u * k), 1);
    nn = x86_ld32_(m, nx);
    if (nn) { __builtin_prefetch(m + nn, 0); __builtin_prefetch(m + nn + end, 0); }
}

/* ---- polygon runs handed to the driver whole (thrash.c thrash_run; on the PS3 the SPUs draw them) ---- */
#define PR_LD32(a) x86_ld32_(x86_mem, (a))
#ifdef NFS4_PC_CHECKS
static uint32_t sw_cl[2];              /* triangles clipped: at the near limit, at the window only */
#define PR_CLIPPED(all) (sw_cl[!((all) & 0x10)]++)
#endif
#include "../thrash/polyrun.h"
int thrash_runs(void);
int thrash_run(int kind, uint32_t node, uint32_t n, const PrClip *clip, uint32_t known, uint32_t blend, uint32_t tex);
void thrash_run_end(uint32_t blend, uint32_t tex);
uint32_t thrash_run_ticks(void);
static void run_clip(PrClip *p) {
    const uint8_t *m = x86_mem;
    p->k0 = x86_ldf32_(m, 0x5b0830u); p->k1 = x86_ldf32_(m, 0x5b0834u);
    p->x0 = x86_ldf32_(m, 0x680f68u); p->x1 = x86_ldf32_(m, 0x680f6cu); p->y0 = x86_ldf32_(m, 0x680f70u); p->y1 = x86_ldf32_(m, 0x680f74u);
    p->near_ = x86_ldf32_(m, 0x680f8cu);
}
/* The rest of 0x46afa0 once its states are set: only the texture changes inside the run. The vertices do not
 * get their texture coordinates and depths. Returns 1 with the node the run stopped at. */
static int run_track(Cpu *c, uint32_t *at, uint32_t fl) {
    uint8_t *const m = x86_mem;
    uint32_t node = *at, last, n = 0, calls = 0, cur = x86_ld32_(m, 0x5b2b90u), t, h, first;
    PrClip p;
    t = x86_ld32_(m, node + 0x18u); first = t ? x86_ld32_(m, t + 4u) : 0;
    h = cur;
    do {
        __builtin_prefetch(m + node + 256u);
        if (x86_det) { uint32_t g; t = x86_ld32_(m, node + 0x18u); g = t ? x86_ld32_(m, t + 4u) : 0; if (g != h) { h = g; calls++; } }
        n++; last = node;
        node = x86_ld32_(m, node);
    } while (node && !x86_ld16_(m, node + 4u) && x86_ld16_(m, node + 6u) == fl);
    t = x86_ld32_(m, last + 0x18u); h = t ? x86_ld32_(m, t + 4u) : 0;
    run_clip(&p);
    if (!thrash_run(0, *at, n, &p, 1u | (uint32_t)(first == cur) << 1, fl & 1u, first)) return 0;
    x86_st32_(m, 0x5b2b90u, h);
    thrash_run_end(fl & 1u, h);
    if (x86_det) for (calls += thrash_run_ticks(); calls; calls--) NATIVE_TICK();
    *at = node;
    return 1;
}
/* 0x46c310 the same way, from its start. A shine without a texture of its own (never seen) is left to the original:
 * its texture coordinates are what an earlier triangle left in the vertices. */
static int run_cars(Cpu *c, uint32_t *at) {
    uint8_t *const m = x86_mem;
    uint32_t start = *at, node = start, n = 0, own = 0, shine = 0, f0 = 0, s0 = 0, calls = 1, f, cur, h, tex, blend, first;
    PrClip p;
    do {
        __builtin_prefetch(m + node + 264u); __builtin_prefetch(m + node + 264u + 128u);
        f = m[node + 7u];
        if (f & 0x80) { own = node; if (!f0) f0 = node; }
        if (f & 0x40) { if (!x86_ld32_(m, node + 0x50u)) return 0; shine = node; if (!s0) s0 = node; }
        n++;
        node = x86_ld32_(m, node);
    } while (node && x86_ld16_(m, node + 4u) == 3);
    if (!own && !shine) return 0;
    cur = x86_ld32_(m, 0x5b2b90u); blend = x86_ld32_(m, 0x5b2b94u);
    first = own ? x86_ld32_(m, f0 + 0x18u) : x86_ld32_(m, s0 + 0x50u);
    tex = shine ? x86_ld32_(m, shine + 0x50u) : x86_ld32_(m, own + 0x18u);
    if (x86_det) {                      /* the state calls: 0x68 to 0 unless it is, to 1, and the textures */
        uint32_t pass, e;
        if (blend) calls++;
        for (h = cur, pass = 0; pass < 2; pass++)
            for (e = start; e != node; e = x86_ld32_(m, e))
                if (m[e + 7u] & (pass ? 0x40 : 0x80)) { uint32_t g = x86_ld32_(m, e + (pass ? 0x50u : 0x18u)); if (g != h) { h = g; calls++; } }
    }
    run_clip(&p);
    if (!thrash_run(1, start, n, &p, (uint32_t)(own && !blend) | (uint32_t)(first == cur) << 1, 0, first)) return 0;
    x86_st32_(m, 0x5b2b94u, 1); x86_st32_(m, 0x5b2b90u, tex);
    thrash_run_end(1, tex);
    if (x86_det) for (calls += thrash_run_ticks(); calls; calls--) NATIVE_TICK();
    *at = node;
    return 1;
}

#ifdef NFS4_PC_CHECKS
extern volatile int x86_enter_all;
void rt_log(const char *fmt, ...);
/* NFS4_RUN_CHECK=1 (PC): how long a polygon run's inputs stay as they were, the question before the runs can be
 * drawn by other processors. Each node drawn by 0x46afa0 and 0x46c310 is noted with a hash of what drawing it reads; at the frame
 * allocator's reset (0x510a00) and at each present every noted node is hashed again, and a difference is
 * logged. What the runs themselves write (depths; texture coordinates and colours that come from the node)
 * is not an input. */
int run_check_on = -1;
static struct { uint32_t node, kind, h; } *rc_n;
static uint32_t rc_kinds[2], rc_cnt, rc_total, rc_bad, rc_waits, rc_lost;
#define RC_MAX 65536u
static uint32_t rc_mix(uint32_t h, uint32_t v) { h = (h ^ v) * 0x01000193u; return h ^ h >> 15; }
static uint32_t rc_hash(uint32_t node, uint32_t kind) {
    const uint8_t *m = x86_mem;
    uint32_t h = 0x811c9dc5u, i, nv = kind ? 3 : 4, fl = x86_ld16_(m, node + 6u), tr = x86_ld32_(m, node + 0x18u), nx = x86_ld32_(m, node);
    h = rc_mix(h, nx);
    h = rc_mix(h, x86_ld32_(m, node + 4u) & (kind ? 0xbfffffffu : 0xffffffffu));    /* the car run clears that bit itself */
    if (nx) h = rc_mix(h, x86_ld32_(m, nx + 4u) & 0xbfffffffu);
    for (i = 8; i < (kind ? 0x80u : 0x40u); i += 4) h = rc_mix(h, x86_ld32_(m, node + i));
    if (!kind && tr) h = rc_mix(h, x86_ld32_(m, tr + 4u));
    for (i = 0; i < nv; i++) {
        uint32_t v = x86_ld32_(m, node + 8u + 4u * i);
        h = rc_mix(h, x86_ld32_(m, v)); h = rc_mix(h, x86_ld32_(m, v + 4u)); h = rc_mix(h, x86_ld32_(m, v + 0xcu)); h = rc_mix(h, m[v + 0x14u]);
        if (!kind) h = rc_mix(h, x86_ld32_(m, v + 0x10u));
        if (!kind && tr && !(fl & 4) && (fl & 2)) { h = rc_mix(h, x86_ld32_(m, v + 0x18u)); h = rc_mix(h, x86_ld32_(m, v + 0x1cu)); }
    }
    return h;
}
static void run_check_note(uint32_t node, uint32_t kind) {
    const uint8_t *m = x86_mem;
    uint32_t fl = x86_ld16_(m, node + 6u);
    if (!rc_n) rc_n = malloc(RC_MAX * sizeof *rc_n);
    for (;;) {
        if (rc_cnt < RC_MAX) { rc_n[rc_cnt].node = node; rc_n[rc_cnt].kind = kind; rc_n[rc_cnt++].h = rc_hash(node, kind); rc_total++; } else rc_lost++;
        node = x86_ld32_(m, node);
        if (!node || x86_ld16_(m, node + 4u) != (kind ? 3u : 0u) || (!kind && x86_ld16_(m, node + 6u) != fl)) break;
    }
}
void run_check_wait(const char *where) {
    uint32_t i, bad[2] = {0, 0};
    if (run_check_on <= 0) return;
    rc_kinds[where[0] == 'p']++;
    /* NFS4_RUN_CHECK=2, the control: checked only at every other present, when the next frame has been drawn
     * over the noted one, so changes must show */
    if (run_check_on == 2 && (where[0] != 'p' || rc_kinds[1] % 2)) return;
    for (i = 0; i < rc_cnt; i++) if (rc_hash(rc_n[i].node, rc_n[i].kind) != rc_n[i].h) {
        if (rc_bad++ < 40) rt_log("run check: %s node %08x changed before the %s (%u of %u since the last wait)", rc_n[i].kind ? "car" : "track", rc_n[i].node, where, i, rc_cnt);
        bad[rc_n[i].kind]++;
    }
    rc_cnt = 0;
    if (++rc_waits % 200 == 0) rt_log("run check: %u nodes, %u resets, %u presents, %u changed, %u not noted", rc_total, rc_kinds[0], rc_kinds[1], rc_bad, rc_lost);
}
#define RUN_CHECK(node, kind) do { if (run_check_on < 0) { run_check_on = getenv("NFS4_RUN_CHECK") ? atoi(getenv("NFS4_RUN_CHECK")) : 0; if (run_check_on) x86_enter_all = 1; } \
        if (run_check_on) run_check_note(node, kind); } while (0)
/* NFS4_RUN_SHADOW=1 (PC): polyrun.h against the game. Before a run is drawn, polyrun.h works out its primitives; each one
 * the driver then gets is compared with them, word for word (texture coordinates only when there is a
 * texture), with the texture and state 0x68 in force. NFS4_RUN_SHADOW=2: a control, one bit of the expected words is wrong. */
typedef struct { uint32_t w[32], n, tex, st; } SwPrim;
extern void (*thrash_prim_check)(const uint32_t *w, int n);
static SwPrim *sw_p;
static uint32_t sw_n, sw_at, sw_bad, sw_prims, sw_runs[2], sw_skip[2], sw_ctl, sw_planted;
static int sw_on = -1, sw_active;
#define SW_MAX 32768u
static void sw_sink(void *ctx, const uint32_t *w, int n, uint32_t tex, uint32_t st) {
    (void)ctx;
    if (sw_n >= SW_MAX) return;
    memcpy(sw_p[sw_n].w, w, 32u * (uint32_t)n); sw_p[sw_n].n = (uint32_t)n; sw_p[sw_n].tex = tex; sw_p[sw_n].st = st;
    if (sw_on == 2 && ++sw_ctl % 100000 == 0) { sw_p[sw_n].w[8] ^= 1; sw_planted++; }
    sw_n++;
}
static void sw_fail(const char *what, uint32_t a, uint32_t b) { if (sw_bad++ < 40) rt_log("run shadow: %s, primitive %u of %u: game %08x, polyrun %08x", what, sw_at, sw_n, a, b); }
static void sw_prim(const uint32_t *w, int n) {
    int i;
    SwPrim *e;
    if (!sw_active) return;
    if (sw_at >= sw_n) { sw_fail("one primitive too many", (uint32_t)n, 0); return; }
    e = &sw_p[sw_at];
    if (e->n != (uint32_t)n) sw_fail("corners", (uint32_t)n, e->n);
    else {
        if (LD32(0x5b2b90u) != e->tex) sw_fail("texture", LD32(0x5b2b90u), e->tex);
        if (LD32(0x5b2b94u) != e->st) sw_fail("state 0x68", LD32(0x5b2b94u), e->st);
        for (i = 0; i < 8 * n; i++) if (w[i] != e->w[i] && ((i & 7) < 6 || e->tex)) { char t[24]; snprintf(t, sizeof t, "corner %d word %d", i / 8, i & 7); sw_fail(t, w[i], e->w[i]); break; }
    }
    sw_at++; sw_prims++;
}
static void run_shadow_begin(uint32_t node, uint32_t kind) {
    PrClip p;
    PrSink o = {NULL, sw_sink};
    uint32_t tex = LD32(0x5b2b90u);
    int odd = 0;
    if (sw_on < 0) { sw_on = getenv("NFS4_RUN_SHADOW") ? atoi(getenv("NFS4_RUN_SHADOW")) : 0; if (sw_on) { sw_p = malloc(SW_MAX * sizeof *sw_p); thrash_prim_check = sw_prim; } }
    sw_active = 0;
    if (!sw_on) return;
    sw_n = sw_at = 0;
    if (!kind && x86_ld16_(x86_mem, node + 6u) & 0x20) { sw_skip[0]++; return; }
    p.k0 = x86_ldf32_(x86_mem, 0x5b0830u); p.k1 = x86_ldf32_(x86_mem, 0x5b0834u);
    p.x0 = x86_ldf32_(x86_mem, 0x680f68u); p.x1 = x86_ldf32_(x86_mem, 0x680f6cu); p.y0 = x86_ldf32_(x86_mem, 0x680f70u); p.y1 = x86_ldf32_(x86_mem, 0x680f74u);
    p.near_ = x86_ldf32_(x86_mem, 0x680f8cu);
    if (kind) pr_car_run(&p, &o, node, ~0u, &tex, &odd); else pr_track_run(&p, &o, node, ~0u, &tex);
    if (odd) { sw_skip[1]++; return; }
    sw_active = 1;
    if (++sw_runs[kind] && (sw_runs[0] + sw_runs[1]) % 10000 == 0)
        rt_log("run shadow: %u track and %u car runs, %u primitives (clipped: %u near, %u window), %u differences (%u planted); left to the game: %u track (0x20), %u car", sw_runs[0], sw_runs[1], sw_prims, sw_cl[0], sw_cl[1], sw_bad, sw_planted, sw_skip[0], sw_skip[1]);
}
static void run_shadow_end(void) {
    if (sw_active && sw_at != sw_n) sw_fail("primitives missing", sw_at, sw_n);
    sw_active = 0;
}
#else
#define RUN_CHECK(node, kind) ((void)0)
#define run_shadow_begin(node, kind) ((void)0)
#define run_shadow_end() ((void)0)
#endif

/* 0x46c310: draw a run of car triangles (eax the first node; nodes linked at +0, the run continues
 * while the next node's word at +4 is 3) in two passes. Pass 1, nodes with bit 0x80 of +7: colours
 * (+0x40..) to the three vertices (+8, +0xc, +0x10; colour at +0x10, texture coordinates at +0x18),
 * texture coordinates (+0x20..) and texture (+0x18; driver state 1, cached at 0x5b2b90) when there is
 * one; pass 2, nodes with bit 0x40 (cleared): the second colours (+0x74..) and, with a texture at
 * +0x50, its coordinates (+0x54..). A triangle whose three vertex outcodes (+0x14) are clear goes to
 * the driver's triangle entry with depths from car_depth; any other to 0x454cd0 (clipping). Driver
 * state 0x68 is 0 for pass 1 and 1 for pass 2 (cached at 0x5b2b94). Calls go out as the original's,
 * with its frame, registers and return addresses; eax ends the node the run stopped at, the other
 * registers kept. */
static int native_46c310_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t s = c->r[4], ebp = s - 24u, sp = s - 36u, start = c->r[0], node, keep[8];
    double K, C;
    memcpy(keep, c->r, sizeof keep);
    x86_trace_enter(c, 0x46c310u);
    RUN_CHECK(start, 1);
    run_shadow_begin(start, 1);
    if (thrash_runs() >= 2) {
        node = start;
        if (run_cars(c, &node)) { memcpy(c->r, keep, sizeof keep); c->r[0] = node; native_ret(c, 0); return 1; }
    }
    x86_st32_(m, s - 4u, keep[3]); x86_st32_(m, s - 8u, keep[1]); x86_st32_(m, s - 12u, keep[2]);
    x86_st32_(m, s - 16u, keep[6]); x86_st32_(m, s - 20u, keep[7]); x86_st32_(m, s - 24u, keep[5]);
    x86_st32_(m, ebp - 0xcu, start); x86_st32_(m, ebp - 8u, start);
    c->r[5] = ebp; c->r[4] = sp;
    K = x86_ldf32_(m, 0x5b0830u); C = x86_ldf32_(m, 0x5b0834u);
    if (x86_ld32_(m, 0x5b2b94u)) { c->r[1] = 0; x86_st32_(m, 0x5b2b94u, 0); setstate_at(c, sp, 0x46c33eu, 0x68, 0); }
    node = start;
    for (;;) {                                         /* pass 1 */
        prefetch_node(m, node, 0x7cu, 3);
        if (m[node + 7u] & 0x80) {
            uint32_t v0, v1, v2, tex, c0, c1, c2;
            x86_st32_(m, x86_ld32_(m, node + 8u) + 0x10u, x86_ld32_(m, node + 0x40u));
            x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x10u, x86_ld32_(m, node + 0x44u));
            x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x10u, x86_ld32_(m, node + 0x48u));
            tex = x86_ld32_(m, node + 0x18u);
            c->r[3] = tex;
            if (tex) {
                x86_st32_(m, x86_ld32_(m, node + 8u) + 0x18u, x86_ld32_(m, node + 0x20u));
                x86_st32_(m, x86_ld32_(m, node + 8u) + 0x1cu, x86_ld32_(m, node + 0x24u));
                x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x18u, x86_ld32_(m, node + 0x28u));
                x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x1cu, x86_ld32_(m, node + 0x2cu));
                x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x18u, x86_ld32_(m, node + 0x30u));
                x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x1cu, x86_ld32_(m, node + 0x34u));
                if (x86_ld32_(m, 0x5b2b90u) != x86_ld32_(m, node + 0x18u)) {
                    uint32_t t = x86_ld32_(m, node + 0x18u);
                    x86_st32_(m, 0x5b2b90u, t);
                    c->r[7] = t;
                    setstate_at(c, sp, 0x46c408u, 1, t);
                }
            } else if (x86_ld32_(m, 0x5b2b90u)) { x86_st32_(m, 0x5b2b90u, 0); setstate_at(c, sp, 0x46c422u, 1, 0); }
            v0 = x86_ld32_(m, node + 8u); v1 = x86_ld32_(m, node + 0xcu); v2 = x86_ld32_(m, node + 0x10u);
            c0 = m[v0 + 0x14u]; c1 = m[v1 + 0x14u]; c2 = m[v2 + 0x14u];
            if (!(c0 | c1 | c2)) {
                uint32_t a[3];
                car_depth(m, v0, K, C); car_depth(m, v1, K, C); car_depth(m, v2, K, C);
                c->r[0] = node; c->r[1] = v2; c->r[2] = v1; c->r[3] = v1; c->r[6] = v0;
                a[0] = v0; a[1] = v1; a[2] = v2;
                drv_call(c, sp, 0x9e8014u, 0x46c4ecu, a, 3);
            } else {
                c->r[0] = v0; c->r[2] = v1; c->r[3] = v2; c->r[6] = c0 | c1; c->r[1] = c0 | c1 | c2; c->r[5] = ebp;
                x86_st32_(m, sp - 4u, 0x46c4f3u);
                c->r[4] = sp - 4u;
                NATIVE_TICK();
                nfs4_00454cd0(c);
                c->r[4] = sp;
            }
        }
        node = x86_ld32_(m, node);
        x86_st32_(m, ebp - 0xcu, node);
        if (!node || x86_ld16_(m, node + 4u) != 3) break;
    }
    node = start;
    x86_st32_(m, ebp - 0xcu, node);
    if (x86_ld32_(m, 0x5b2b94u) != 1) { c->r[2] = 1; x86_st32_(m, 0x5b2b94u, 1); setstate_at(c, sp, 0x46c542u, 0x68, 1); }
    for (;;) {                                         /* pass 2 */
        if (m[node + 7u] & 0x40) {
            uint32_t v0, v1, v2, c0, c1, c2;
            m[node + 7u] &= 0xbf;
            x86_st32_(m, x86_ld32_(m, node + 8u) + 0x10u, x86_ld32_(m, node + 0x74u));
            x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x10u, x86_ld32_(m, node + 0x78u));
            x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x10u, x86_ld32_(m, node + 0x7cu));
            if (x86_ld32_(m, node + 0x50u)) {
                x86_st32_(m, x86_ld32_(m, node + 8u) + 0x18u, x86_ld32_(m, node + 0x54u));
                x86_st32_(m, x86_ld32_(m, node + 8u) + 0x1cu, x86_ld32_(m, node + 0x58u));
                x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x18u, x86_ld32_(m, node + 0x5cu));
                x86_st32_(m, x86_ld32_(m, node + 0xcu) + 0x1cu, x86_ld32_(m, node + 0x60u));
                x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x18u, x86_ld32_(m, node + 0x64u));
                x86_st32_(m, x86_ld32_(m, node + 0x10u) + 0x1cu, fpu_copy(x86_ld32_(m, node + 0x68u)));
                c->r[0] = x86_ld32_(m, 0x5b2b90u);
                if (c->r[0] != x86_ld32_(m, node + 0x50u)) {
                    uint32_t t = x86_ld32_(m, node + 0x50u);
                    x86_st32_(m, 0x5b2b90u, t);
                    c->r[6] = t;
                    setstate_at(c, sp, 0x46c611u, 1, t);
                }
            }
            v0 = x86_ld32_(m, node + 8u); v1 = x86_ld32_(m, node + 0xcu); v2 = x86_ld32_(m, node + 0x10u);
            c0 = m[v0 + 0x14u]; c1 = m[v1 + 0x14u]; c2 = m[v2 + 0x14u];
            if (!(c0 | c1 | c2)) {
                uint32_t a[3];
                car_depth(m, v0, K, C); car_depth(m, v1, K, C); car_depth(m, v2, K, C);
                c->r[0] = node; c->r[1] = v0; c->r[2] = v1; c->r[3] = v2; c->r[6] = c0 | c1; c->r[7] = v2;
                a[0] = v0; a[1] = v1; a[2] = v2;
                drv_call(c, sp, 0x9e8014u, 0x46c6dbu, a, 3);
            } else {
                c->r[0] = v0; c->r[2] = v1; c->r[3] = v2; c->r[6] = c0 | c1; c->r[1] = c0 | c1 | c2; c->r[5] = ebp;
                x86_st32_(m, sp - 4u, 0x46c6e2u);
                c->r[4] = sp - 4u;
                NATIVE_TICK();
                nfs4_00454cd0(c);
                c->r[4] = sp;
            }
        }
        node = x86_ld32_(m, node);
        x86_st32_(m, ebp - 0xcu, node);
        if (!node || x86_ld16_(m, node + 4u) != 3) break;
    }
    run_shadow_end();
    memcpy(c->r, keep, sizeof keep);
    c->r[0] = node;
    native_ret(c, 0);
    return 1;
}

void nfs4_00456000(Cpu *c);
void nfs4_00454e60(Cpu *c);
/* 0x46afa0: draw a run of track quads (eax the first node; the run goes on while the next node's
 * word at +4 is 0 and its flags, the word at +6, are the first node's). The flags set driver states
 * once (cached at 0x5b2b94..0x5b2bac): 0x68 from bit 1, 0x15 (0 with bit 8, else 0x8287d0's value),
 * 0x6a from bit 0x80 while 0x5b2ba0 > 0, 0xd from bit 0x40. Each quad (vertices at +8..+0x14):
 * texture coordinates from +0x20.. (bit 4) or the unit square (unless bit 2) when it has a texture
 * record (+0x18, its driver texture at +4; state 1 cached at 0x5b2b90); then 0x456000 (bit 0x20),
 * 0x454e60 (some vertex outcode set) or the driver's quad entry with depths from car_depth. Calls go
 * out as the original's; eax ends the node the run stopped at, the other registers kept. */
static int native_46afa0_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t s = c->r[4], ebp = s - 24u, sp = s - 48u, node = c->r[0], fl, keep[8], v;
    double K, C;
    memcpy(keep, c->r, sizeof keep);
    x86_trace_enter(c, 0x46afa0u);
    RUN_CHECK(node, 0);
    run_shadow_begin(node, 0);
    x86_st32_(m, s - 4u, keep[3]); x86_st32_(m, s - 8u, keep[1]); x86_st32_(m, s - 12u, keep[2]);
    x86_st32_(m, s - 16u, keep[6]); x86_st32_(m, s - 20u, keep[7]); x86_st32_(m, s - 24u, keep[5]);
    c->r[5] = ebp; c->r[4] = sp;
    fl = x86_ld16_(m, node + 6u);
    x86_st32_(m, ebp - 0x18u, node); x86_st32_(m, ebp - 0x14u, fl);
    if (fl & 1) {
        if (x86_ld32_(m, 0x5b2b94u) != 1) { c->r[3] = 1; x86_st32_(m, 0x5b2b94u, 1); setstate_at(c, sp, 0x46afdfu, 0x68, 1); }
    } else if (x86_ld32_(m, 0x5b2b94u)) { c->r[7] = 0; x86_st32_(m, 0x5b2b94u, 0); setstate_at(c, sp, 0x46affbu, 0x68, 0); }
    if (fl & 8) {
        if (x86_ld32_(m, 0x5b2b98u)) { c->r[1] = 0; x86_st32_(m, 0x5b2b98u, 0); setstate_at(c, sp, 0x46b01cu, 0x15, 0); }
    } else {
        v = x86_ld32_(m, 0x8287d0u);
        c->r[3] = v;
        if (v != x86_ld32_(m, 0x5b2b98u)) { x86_st32_(m, 0x5b2b98u, v); setstate_at(c, sp, 0x46b03bu, 0x15, v); }
    }
    c->r[7] = fl;
    if (fl & 0x80) {
        if (x86_ld32_(m, 0x5b2bacu) && (int32_t)x86_ld32_(m, 0x5b2ba0u) > 0) {
            c->r[1] = 0; x86_st32_(m, 0x5b2bacu, 0); setstate_at(c, sp, 0x46b068u, 0x6a, 0);
        }
    } else if (x86_ld32_(m, 0x5b2bacu) != 1 && (int32_t)x86_ld32_(m, 0x5b2ba0u) > 0) {
        c->r[7] = 1; x86_st32_(m, 0x5b2bacu, 1); setstate_at(c, sp, 0x46b090u, 0x6a, 1);
    }
    if (fl & 0x40) {
        if (x86_ld32_(m, 0x5b2b9cu) != 1) { c->r[1] = 1; x86_st32_(m, 0x5b2b9cu, 1); setstate_at(c, sp, 0x46b0b4u, 0xd, 1); }
    } else if (x86_ld32_(m, 0x5b2b9cu)) { c->r[6] = 0; x86_st32_(m, 0x5b2b9cu, 0); setstate_at(c, sp, 0x46b0d0u, 0xd, 0); }
    if (!(fl & 0x20) && thrash_runs() && run_track(c, &node, fl)) { memcpy(c->r, keep, sizeof keep); c->r[0] = node; native_ret(c, 0); return 1; }
    K = x86_ldf32_(m, 0x5b0830u); C = x86_ldf32_(m, 0x5b0834u);
    for (;;) {
        uint32_t v0 = x86_ld32_(m, node + 8u), v1 = x86_ld32_(m, node + 0xcu), v2 = x86_ld32_(m, node + 0x10u), v3 = x86_ld32_(m, node + 0x14u);
        uint32_t tr = x86_ld32_(m, node + 0x18u);
        prefetch_node(m, node, 0x3cu, 4);
        x86_st32_(m, ebp - 0x10u, v0); x86_st32_(m, ebp - 0xcu, v1); x86_st32_(m, ebp - 8u, v2); x86_st32_(m, ebp - 4u, v3);
        c->r[7] = tr;
        if (tr) {
            uint32_t h;
            if (fl & 4) {
                x86_st32_(m, v0 + 0x18u, fpu_copy(x86_ld32_(m, node + 0x20u))); x86_st32_(m, v0 + 0x1cu, fpu_copy(x86_ld32_(m, node + 0x24u)));
                x86_st32_(m, v1 + 0x18u, fpu_copy(x86_ld32_(m, node + 0x28u))); x86_st32_(m, v1 + 0x1cu, fpu_copy(x86_ld32_(m, node + 0x2cu)));
                x86_st32_(m, v2 + 0x18u, fpu_copy(x86_ld32_(m, node + 0x30u))); x86_st32_(m, v2 + 0x1cu, fpu_copy(x86_ld32_(m, node + 0x34u)));
                x86_st32_(m, v3 + 0x18u, fpu_copy(x86_ld32_(m, node + 0x38u))); x86_st32_(m, v3 + 0x1cu, fpu_copy(x86_ld32_(m, node + 0x3cu)));
            } else {
                c->r[2] = fl;
                if (!(fl & 2)) {
                    x86_st32_(m, v0 + 0x18u, 0); x86_st32_(m, v0 + 0x1cu, 0);
                    x86_st32_(m, v1 + 0x18u, 0x3f800000u); x86_st32_(m, v1 + 0x1cu, 0);
                    x86_st32_(m, v2 + 0x18u, 0x3f800000u); x86_st32_(m, v2 + 0x1cu, 0x3f800000u);
                    x86_st32_(m, v3 + 0x18u, 0); x86_st32_(m, v3 + 0x1cu, 0x3f800000u);
                }
            }
            tr = x86_ld32_(m, node + 0x18u);
            h = x86_ld32_(m, tr + 4u);
            c->r[0] = tr; c->r[2] = x86_ld32_(m, 0x5b2b90u); c->r[1] = h;
            if (c->r[2] != h) { x86_st32_(m, 0x5b2b90u, h); setstate_at(c, sp, 0x46b1e5u, 1, h); }
        } else if (x86_ld32_(m, 0x5b2b90u)) { x86_st32_(m, 0x5b2b90u, 0); setstate_at(c, sp, 0x46b1ffu, 1, 0); }
        if (fl & 0x20) {
            c->r[0] = v0; c->r[2] = v1; c->r[3] = v2; c->r[1] = v3; c->r[5] = ebp;
            x86_st32_(m, sp - 4u, 0x46b217u); c->r[4] = sp - 4u;
            NATIVE_TICK();
            nfs4_00456000(c);
            c->r[4] = sp;
        } else {
            uint32_t c012 = (uint32_t)m[v0 + 0x14u] | m[v1 + 0x14u] | m[v2 + 0x14u];
            if (c012 | m[v3 + 0x14u]) {
                c->r[0] = v0; c->r[2] = v1; c->r[3] = v2; c->r[1] = v3; c->r[5] = ebp;
                x86_st32_(m, sp - 4u, 0x46b32cu); c->r[4] = sp - 4u;
                NATIVE_TICK();
                nfs4_00454e60(c);
                c->r[4] = sp;
            } else {
                uint32_t a[4];
                car_depth(m, v0, K, C); car_depth(m, v1, K, C); car_depth(m, v2, K, C); car_depth(m, v3, K, C);
                c->r[0] = v0; c->r[2] = c012;
                a[0] = v0; a[1] = v1; a[2] = v2; a[3] = v3;
                drv_call(c, sp, 0x9e7fecu, 0x46b319u, a, 4);
            }
        }
        node = x86_ld32_(m, node);
        x86_st32_(m, ebp - 0x18u, node);
        if (!node || x86_ld16_(m, node + 4u) || x86_ld16_(m, node + 6u) != fl) break;
    }
    run_shadow_end();
    memcpy(c->r, keep, sizeof keep);
    c->r[0] = node;
    native_ret(c, 0);
    return 1;
}

/* 0x57a117: mix stereo 16-bit samples into a stereo 16-bit buffer (cdecl: volumes, count, samples,
 * output). mm0 the four volume words (left, right, left, right); each 8-byte pair of stereo samples:
 * out += (volume * sample) >> 16 lane by lane (pmulhw), with signed saturation (paddsw); eight
 * samples (32 bytes) a block, then one at a time with lanes 0 and 1, by the original's own counting.
 * Registers all kept (pushal/popal); mm0-mm4 as the original leaves them. Declines a count <= 0 and
 * an output overlapping the samples or the volumes. */
static int native_57a117_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t S = c->r[4], vol = x86_ld32_(m, S + 4u), n = x86_ld32_(m, S + 8u), in = x86_ld32_(m, S + 12u), out = x86_ld32_(m, S + 16u);
    uint64_t v, r[4];
    uint16_t a[4];
    int32_t ecx = (int32_t)n;
    int k, q;
    if (ecx <= 0 || n > 0x1000000u || overlaps(out, 4u * n + 32u, in, 4u * n + 32u) || overlaps(out, 4u * n + 32u, vol, 8)) return 0;
    x86_trace_enter(c, 0x57a117u);
    v = x86_ld64_(m, vol);
    for (k = 0; k < 4; k++) a[k] = (uint16_t)(v >> 16 * k);
    c->mm[0] = v;
    if ((n & 7u) && (ecx -= 8) < 0) goto tail;
    do {                                               /* eight stereo samples */
        for (q = 0; q < 4; q++) {
            uint64_t sm = x86_ld64_(m, in + 8u * q), o = x86_ld64_(m, out + 8u * q);
            r[q] = mix_pack(mix_adds((uint16_t)o, mix_mulh(a[0], (uint16_t)sm)),
                            mix_adds((uint16_t)(o >> 16), mix_mulh(a[1], (uint16_t)(sm >> 16))),
                            mix_adds((uint16_t)(o >> 32), mix_mulh(a[2], (uint16_t)(sm >> 32))),
                            mix_adds((uint16_t)(o >> 48), mix_mulh(a[3], (uint16_t)(sm >> 48))));
        }
        for (q = 0; q < 4; q++) x86_st64_(m, out + 8u * q, r[q]);
        c->mm[1] = r[0]; c->mm[2] = r[1]; c->mm[3] = r[2]; c->mm[4] = r[3];
        in += 32u; out += 32u;
        ecx -= 8;
    } while (ecx > 0);
    if (ecx == 0) goto done;
tail:
    ecx = -(ecx + 8);
    do {                                               /* one stereo sample, lanes 0 and 1 */
        uint32_t sm = x86_ld32_(m, in), o = x86_ld32_(m, out);
        uint64_t res = mix_pack(mix_adds((uint16_t)o, mix_mulh((uint16_t)sm, a[0])),
                                mix_adds((uint16_t)(o >> 16), mix_mulh((uint16_t)(sm >> 16), a[1])), 0, 0);
        x86_st32_(m, out, (uint32_t)res);
        c->mm[1] = res; c->mm[2] = o;
        in += 4u; out += 4u;
    } while (++ecx < 0);
done:
    native_ret(c, 0);
    return 1;
}

/* 0x456c00: clip a triangle against the near plane, the top and bottom and the left and right edges, and
 * hand the result to the driver as a fan (drawtrifan through 0x9e8000). eax: three vertex pointers (records
 * of 0x454100), edx: their outcodes, bl: the outcodes or'ed. Returns -1 when a pass leaves fewer than three
 * vertices, else 0. Each pass is the original's loop: a vertex inside the plane is kept, an edge crossing it
 * adds a vertex at 0x67f3c8 + 36 n; the lists grow from 0x67f2b0 (pointers) and 0x680f20 (outcodes). Every
 * float step rounds as the x87 code stores it; the frame's locals, ebx and edx end as the original leaves them. */
typedef struct {
    uint8_t *m; Cpu *c; uint32_t fb;                     /* fb: the original's ebp, its locals at fb + offset */
    uint32_t ol, oc, list, codes, n, nv, f36, f7a, f3a, ebx, edx;
} ClipSt;
#define CL(o) (s->fb + (uint32_t)(o))

static inline float clip_lerp(uint8_t *m, uint32_t a, uint32_t b, uint32_t off, double t) {
    double av = (double)x86_ldf32_(m, a + off);
    return (float)(av - (av - (double)x86_ldf32_(m, b + off)) * t);
}

/* the vertex where edge a-b crosses the plane: field f (0 x, 4 y, 8 R) becomes the limit at lim; its outcode */
static uint8_t clip_new(ClipSt *s, uint32_t d, uint32_t a, uint32_t b, uint32_t f, uint32_t lim, uint32_t prevcode, uint32_t bit) {
    uint8_t *const m = s->m;
    uint32_t i;
    float t;
    uint8_t code;
    if (f == 8u) {                                        /* near plane: 1/(a.R - b.R), then t */
        float inv = (float)(1.0 / ((double)x86_ldf32_(m, a + 8u) - (double)x86_ldf32_(m, b + 8u)));
        uint32_t tb;
        x86_stf32_(m, CL(0x76), inv);
        t = (float)(((double)x86_ldf32_(m, a + 8u) - (double)x86_ldf32_(m, lim)) * (double)inv);
        x86_stf32_(m, CL(0x62), t);
        x86_stf32_(m, d + 0u, clip_lerp(m, a, b, 0u, t));
        x86_stf32_(m, d + 4u, clip_lerp(m, a, b, 4u, t));
        x86_stf32_(m, d + 0xcu, clip_lerp(m, a, b, 0xcu, t));
        x86_stf32_(m, d + 0x10u, clip_lerp(m, a, b, 0x10u, t));
        memcpy(&tb, &t, 4);                               /* the colours' t: a.R / (a.R - b.R) when t is past 1 (bits) or below 0 */
        if ((int32_t)tb > 0x3f800000) t = (float)((double)x86_ldf32_(m, a + 8u) * (double)inv);
        else {
            s->c->fsw = x87_cmp(0.0, (double)t);
            if (0.0 > (double)t) t = (float)((double)x86_ldf32_(m, a + 8u) * (double)inv);
        }
        x86_stf32_(m, CL(0x62), t);
    } else {
        double af = (double)x86_ldf32_(m, a + f);
        t = (float)((af - (double)x86_ldf32_(m, lim)) / (af - (double)x86_ldf32_(m, b + f)));
        x86_stf32_(m, CL(0x62), t);
        for (i = 0; i <= 0x10u; i += 4u) if (i != f) x86_stf32_(m, d + i, clip_lerp(m, a, b, i, t));
    }
    if (s->f36) {
        if (s->f7a) x86_stf32_(m, d + 0x14u, clip_lerp(m, a, b, 0x14u, t));
        else x86_st32_(m, d + 0x14u, fpu_copy(x86_ld32_(m, a + 0x14u)));
        for (i = 0x18u; i <= 0x20u; i += 4u)
            if (s->f3a) x86_stf32_(m, d + i, clip_lerp(m, a, b, i, t));
            else x86_st32_(m, d + i, fpu_copy(x86_ld32_(m, a + i)));
    } else for (i = 0x14u; i <= 0x20u; i += 4u) x86_st32_(m, d + i, fpu_copy(x86_ld32_(m, a + i)));
    x86_st32_(m, d + f, fpu_copy(x86_ld32_(m, lim)));
    if (f == 8u) {                                        /* near plane: 0x10 and the y tests */
        double y = (double)x86_ldf32_(m, d + 4u), y0 = (double)x86_ldf32_(m, 0x680f70u), y1 = (double)x86_ldf32_(m, 0x680f74u);
        code = 0x10;
        s->c->fsw = x87_cmp(y, y0);
        if (!(y >= y0)) code |= 8;
        else { s->c->fsw = x87_cmp(y, y1); if (y > y1) code |= 4; }
    } else code = (uint8_t)((prevcode & (f == 0u ? 0xfcu : 0xf0u)) | bit);
    if (f != 0u) {                                        /* the x tests (near and y planes) */
        double x = (double)x86_ldf32_(m, d + 0u), x0 = (double)x86_ldf32_(m, 0x680f68u), x1 = (double)x86_ldf32_(m, 0x680f6cu);
        s->c->fsw = x87_cmp(x, x0);
        if (!(x >= x0)) code |= 1;
        else { s->c->fsw = x87_cmp(x, x1); if (x > x1) code |= 2; }
    }
    return code;
}

/* one pass (the loop at 0x456ef6, 0x457220, ...): 0 when fewer than three vertices are left */
static int clip_pass(ClipSt *s, uint32_t bit, uint32_t f, uint32_t lim) {
    uint8_t *const m = s->m;
    uint32_t o = 0, k = s->n, prev = s->n - 1u, cur = 0, pc, cc;
    x86_st32_(m, CL(0x66), 0); x86_st32_(m, CL(0x2a), prev); x86_st32_(m, CL(0x5e), 0);
    for (;;) {
        pc = m[s->codes + prev];
        if (!(pc & bit)) {                                /* inside: kept */
            x86_st32_(m, s->ol + 4u * o, x86_ld32_(m, s->list + 4u * prev));
            m[s->oc + o] = (uint8_t)pc;
            if (bit != 0x10u) s->ebx = s->oc + o;
            o++;
        }
        cc = m[s->codes + cur];
        s->edx = pc;
        if ((pc ^ cc) & bit) {                            /* the edge crosses: a vertex on the plane */
            uint32_t a = x86_ld32_(m, s->list + 4u * prev), b = x86_ld32_(m, s->list + 4u * cur);
            uint32_t d = 0x67f3c8u + 36u * s->nv;
            x86_st32_(m, CL(0x6e), a); x86_st32_(m, CL(0x72), b); x86_st32_(m, CL(0x3e), d);
            m[s->oc + o] = clip_new(s, d, a, b, f, lim, pc, bit);
            x86_st32_(m, s->ol + 4u * o, d);
            s->edx = s->ol + 4u * o;
            o++; s->nv++;
        }
        prev = cur; cur++;
        if ((int32_t)--k <= 0) break;
    }
    x86_st32_(m, CL(0x66), o); x86_st32_(m, CL(0x2a), prev); x86_st32_(m, CL(0x5e), cur);
    x86_st32_(m, CL(0x2e), 0); x86_st32_(m, CL(0x22), s->nv);
    if ((int32_t)o < 3) return 0;
    s->list = s->ol; s->codes = s->oc; s->n = o;
    s->ol += 4u * o; s->oc += o;
    x86_st32_(m, CL(0x5a), s->list); x86_st32_(m, CL(0x1a), s->codes); x86_st32_(m, CL(0x2e), o);
    x86_st32_(m, CL(0x1e), s->ol); x86_st32_(m, CL(0x6a), s->oc);
    return 1;
}

/* the outcodes of the list or'ed again ([ebp+0x7e]; the loop at 0x4571db) */
static uint8_t clip_or(ClipSt *s) {
    uint32_t i;
    uint8_t v = 0;
    for (i = 0; i < s->n; i++) v |= s->m[s->codes + i];
    x86_st32_(s->m, CL(0x66), 0);
    return v;
}

static int native_456c00_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t S = c->r[4], keep[8], i, P, col, fb = S - 0x92u, q, nout, out;
    uint8_t or7e;
    ClipSt st, *s = &st;
    static const uint32_t vstore[3] = {0x67f060u, 0x67f084u, 0x67f0a8u};
    x86_trace_enter(c, 0x456c00u);
    memcpy(keep, c->r, sizeof keep);
    x86_st32_(m, S - 4u, keep[1]); x86_st32_(m, S - 8u, keep[6]); x86_st32_(m, S - 12u, keep[7]); x86_st32_(m, S - 16u, keep[5]);
    s->m = m; s->c = c; s->fb = fb;
    or7e = (uint8_t)keep[3];
    x86_st32_(m, CL(0x56), keep[0]); x86_st32_(m, CL(0x26), keep[2]); m[CL(0x7e)] = or7e;
    s->codes = keep[2]; s->list = 0x5b080cu; s->n = 3; s->nv = 0;
    x86_st32_(m, CL(0x1a), s->codes); x86_st32_(m, CL(0x5a), s->list); x86_st32_(m, CL(0x2e), 3);
    x86_st32_(m, CL(0x22), 0); x86_st32_(m, CL(0x32), 0);
    s->f36 = s->f7a = s->f3a = 1;
    /* the three vertices as clip records: x, y, R, u R, v R, a, r, g, b */
    for (i = 0; i < 3; i++) {
        uint32_t d = vstore[i];
        float A, B;
        P = x86_ld32_(m, keep[0] + 4u * i);
        A = (float)((double)x86_ldf32_(m, P + 0x18u) * (double)x86_ldf32_(m, P + 0xcu));
        B = (float)((double)x86_ldf32_(m, P + 0x1cu) * (double)x86_ldf32_(m, P + 0xcu));
        x86_st32_(m, d + 0u, fpu_copy(x86_ld32_(m, P + 0u)));
        x86_st32_(m, d + 4u, fpu_copy(x86_ld32_(m, P + 4u)));
        x86_st32_(m, d + 8u, fpu_copy(x86_ld32_(m, P + 0xcu)));
        x86_stf32_(m, d + 0xcu, A); x86_stf32_(m, d + 0x10u, B);
        col = x86_ld32_(m, P + 0x10u);
        x86_stf32_(m, d + 0x14u, (float)(col >> 24)); x86_stf32_(m, d + 0x18u, (float)((col >> 16) & 0xffu));
        x86_stf32_(m, d + 0x1cu, (float)((col >> 8) & 0xffu)); x86_stf32_(m, d + 0x20u, (float)(col & 0xffu));
    }
    {   /* the colour bytes' qwords as the prologue leaves them */
        uint32_t c1 = x86_ld32_(m, x86_ld32_(m, keep[0] + 4u) + 0x10u), c2 = x86_ld32_(m, x86_ld32_(m, keep[0] + 8u) + 0x10u);
        x86_st32_(m, CL(-6), c1 >> 24); x86_st32_(m, CL(-2), 0);
        x86_st32_(m, CL(2), (c2 >> 16) & 0xffu); x86_st32_(m, CL(6), 0);
        x86_st32_(m, CL(0xa), (c2 >> 8) & 0xffu); x86_st32_(m, CL(0xe), 0);
        x86_st32_(m, CL(0x12), c2 & 0xffu); x86_st32_(m, CL(0x16), 0);
    }
    {   /* which colour channels need interpolating */
        uint32_t c0 = x86_ld32_(m, x86_ld32_(m, keep[0]) + 0x10u);
        uint32_t c1 = x86_ld32_(m, x86_ld32_(m, keep[0] + 4u) + 0x10u), c2 = x86_ld32_(m, x86_ld32_(m, keep[0] + 8u) + 0x10u);
        if (c0 == c1 && c0 == c2) s->f36 = 0;
        else {
            if ((c0 & 0xff000000u) == (c1 & 0xff000000u) && (c0 & 0xff000000u) == (c2 & 0xff000000u)) s->f7a = 0;
            if ((c0 & 0xffffffu) == (c1 & 0xffffffu) && (c0 & 0xffffffu) == (c2 & 0xffffffu)) s->f3a = 0;
        }
        x86_st32_(m, CL(0x36), s->f36); x86_st32_(m, CL(0x7a), s->f7a); x86_st32_(m, CL(0x3a), s->f3a);
    }
    s->ebx = x86_ld32_(m, keep[0] + 4u);                  /* ebx: the second vertex */
    s->edx = c->r[2];
    s->ol = 0x67f2b0u; s->oc = 0x680f20u;
    x86_st32_(m, CL(0x1e), s->ol); x86_st32_(m, CL(0x6a), s->oc);
    if (or7e & 0x10) {
        if (!clip_pass(s, 0x10u, 8u, 0x680f8cu)) goto fail;
        or7e = clip_or(s); m[CL(0x7e)] = or7e;
    }
    if (or7e & 0xc) {
        if ((or7e & 4) && !clip_pass(s, 4u, 4u, 0x680f74u)) goto fail;
        if ((or7e & 8) && !clip_pass(s, 8u, 4u, 0x680f70u)) goto fail;
        or7e = clip_or(s); m[CL(0x7e)] = or7e;
    }
    if (or7e & 3) {
        if ((or7e & 1) && !clip_pass(s, 1u, 0u, 0x680f68u)) goto fail;
        if ((or7e & 2) && !clip_pass(s, 2u, 0u, 0x680f6cu)) goto fail;
    }
    /* the fan: projected again, the colours packed; vertices with a default NaN left out */
    x86_st32_(m, CL(0x42), 0); x86_st32_(m, CL(0x46), 0x680660u);
    nout = 0; out = 0x680660u;
    P = x86_ld32_(m, s->list);
    for (i = 0; i < 3; i++) {
        uint32_t v = x86_ld32_(m, P + 4u * i) | 0x80000000u;
        if (i < 2) s->edx = v;
        if (v == 0xffc00000u) {
            c->r[0] = 0; c->r[2] = s->edx; c->r[3] = s->ebx;
            native_ret(c, 0);
            return 1;
        }
    }
    {
        double K = (double)x86_ldf32_(m, 0x5b0830u), C = (double)x86_ldf32_(m, 0x5b0834u);
        uint32_t L = s->list;
        for (q = s->n; q; q--) {
            float inv, w, R;
            uint32_t Rb, a, r, g, b;
            P = x86_ld32_(m, L);
            x86_st32_(m, CL(0x4a), P);
            R = x86_ldf32_(m, P + 8u); Rb = x86_ld32_(m, P + 8u);
            inv = (float)(1.0 / (double)R);
            x86_stf32_(m, CL(0x4e), inv);
            x86_st32_(m, out + 0xcu, fpu_copy(Rb));
            if ((Rb & 0x80000000u) || (int32_t)Rb > 0x3f800000) w = 0.0f;
            else w = (float)(1.0 - (double)R);
            x86_stf32_(m, CL(0x52), w);
            x86_st32_(m, out + 0u, fpu_copy(x86_ld32_(m, P + 0u)));
            w = (float)(K * (double)w);
            x86_st32_(m, out + 4u, fpu_copy(x86_ld32_(m, P + 4u)));
            x86_stf32_(m, out + 0x18u, (float)((double)x86_ldf32_(m, P + 0xcu) * (double)inv));
            a = (uint32_t)x87_toint_i(c, (double)x86_ldf32_(m, P + 0x14u), 32);
            r = (uint32_t)x87_toint_i(c, (double)x86_ldf32_(m, P + 0x18u), 32);
            g = (uint32_t)x87_toint_i(c, (double)x86_ldf32_(m, P + 0x1cu), 32);
            b = (uint32_t)x87_toint_i(c, (double)x86_ldf32_(m, P + 0x20u), 32);
            s->ebx = ((a & 0xffu) << 24) | ((r & 0xffu) << 16) | ((g & 0xffu) << 8) | (b & 0xffu);
            s->edx = b & 0xffu;
            x86_st32_(m, out + 0x10u, s->ebx);
            x86_stf32_(m, out + 0x1cu, (float)((double)x86_ldf32_(m, P + 0x10u) * (double)inv));
            x86_stf32_(m, out + 8u, (float)(C + (double)w));
            x86_st32_(m, out + 0x14u, 0);
            L += 4u;
            if ((x86_ld32_(m, out + 0u) | 0x80000000u) != 0xffc00000u && (x86_ld32_(m, out + 4u) | 0x80000000u) != 0xffc00000u &&
                (x86_ld32_(m, out + 8u) | 0x80000000u) != 0xffc00000u && (x86_ld32_(m, out + 0xcu) | 0x80000000u) != 0xffc00000u) {
                nout++; out += 0x20u;
            }
        }
        x86_st32_(m, CL(0x5a), L); x86_st32_(m, CL(0x2e), 0);
        x86_st32_(m, CL(0x42), nout); x86_st32_(m, CL(0x46), out);
    }
    {
        uint32_t args[3];
        args[0] = nout - 2u; args[1] = 0x680660u; args[2] = 0x5b0838u;
        c->r[0] = nout - 2u; c->r[2] = s->edx; c->r[3] = s->ebx;
        drv_call(c, S - 0x98u, 0x9e8000u, 0x457ed7u, args, 3);
    }
    c->r[0] = 0; c->r[1] = keep[1]; c->r[4] = S; c->r[5] = keep[5]; c->r[6] = keep[6]; c->r[7] = keep[7];
    native_ret(c, 0);
    return 1;
fail:
    c->r[0] = 0xffffffffu; c->r[2] = s->edx; c->r[3] = s->ebx;
    native_ret(c, 0);
    return 1;
}
#undef CL

/* 0x4f0a70: set up a car part's polygons for drawing. eax: the car's model, edx: the part, ebx: the
 * environment map (0: none). Each of the part's polygons (132 bytes each, the first at [eax+4] plus
 * [eax+0x620+4 part] of them, [eax+0x720+4 part] in all): facing away (the 2D cross product, one polygon
 * ahead, against [0x823c88]) or wholly beyond one edge, it is left out; else it joins the list at
 * 0x823c94/98 and gets its texture, colours and environment-map coordinates. The frame's locals, ebx and
 * edx end as the original leaves them. */
static uint32_t carpoly_face(Cpu *c, uint8_t *m, uint32_t p, uint32_t *ebx, uint32_t *edx, int first) {
    uint32_t v0, v1, v2;
    double A, B;
    if (m[p + 7u] & 1u) return 0;
    v0 = x86_ld32_(m, p + 8u); v1 = x86_ld32_(m, p + 0xcu); v2 = x86_ld32_(m, p + 0x10u);
    if (first) { *ebx = v0; *edx = v2; } else { *ebx = v2; *edx = v0; }   /* the first is tested with them the other way round */
    if ((m[v0 + 0x14u] | m[v1 + 0x14u] | m[v2 + 0x14u]) & 0x10u) return 0;
    A = ((double)x86_ldf32_(m, v2 + 4u) - (double)x86_ldf32_(m, v1 + 4u)) * ((double)x86_ldf32_(m, v0) - (double)x86_ldf32_(m, v1));
    B = ((double)x86_ldf32_(m, v0 + 4u) - (double)x86_ldf32_(m, v1 + 4u)) * ((double)x86_ldf32_(m, v2) - (double)x86_ldf32_(m, v1));
    c->fsw = x87_cmp(B, A);
    return ((B > A ? 1u : 0u) ^ x86_ld32_(m, 0x823c88u)) ? 1u : 0u;
}

static int native_4f0a70_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t S = c->r[4], fb = S - 16u, obj = c->r[0], part = c->r[2], env = c->r[3];
    uint32_t ebx = c->r[3], edx = c->r[2], cnt, cur, next, f18, f14, i;
    x86_trace_enter(c, 0x4f0a70u);
    x86_st32_(m, S - 4u, c->r[1]); x86_st32_(m, S - 8u, c->r[6]); x86_st32_(m, S - 12u, c->r[7]); x86_st32_(m, S - 16u, c->r[5]);
    x86_st32_(m, fb - 0x10u, obj); x86_st32_(m, fb - 0x1cu, part); x86_st32_(m, fb - 0x24u, env);
    cnt = x86_ld32_(m, obj + 4u * part + 0x720u);
    x86_st32_(m, fb - 4u, cnt);
    if (cnt == 0) { c->r[0] = 0; c->r[2] = edx; c->r[3] = ebx; native_ret(c, 0); return 1; }
    cur = x86_ld32_(m, obj + 4u) + x86_ld32_(m, obj + 4u * part + 0x620u) * 0x84u;
    next = cur;
    f18 = carpoly_face(c, m, cur, &ebx, &edx, 1);
    f14 = x86_ld32_(m, fb - 0x14u);                      /* not written before the second polygon */
    for (i = 0; (int32_t)i < (int32_t)cnt; i++) {
        if ((int32_t)(cnt - 1u) > (int32_t)i) {
            next += 0x84u;
            f14 = carpoly_face(c, m, next, &ebx, &edx, 0);
        }
        if (!f18 && (!(m[cur + 7u] & 0x20u) || x86_ld32_(m, 0x823c90u) == 1)) {
            uint32_t v0 = x86_ld32_(m, cur + 8u), v1 = x86_ld32_(m, cur + 0xcu), v2 = x86_ld32_(m, cur + 0x10u);
            edx = (uint32_t)m[v0 + 0x14u] & (uint32_t)m[v1 + 0x14u];
            if (!(edx & m[v2 + 0x14u])) {
                if (!x86_ld32_(m, 0x823c94u)) x86_st32_(m, 0x823c94u, cur);
                else { edx = x86_ld32_(m, 0x823c98u); x86_st32_(m, edx, cur); }
                x86_st32_(m, 0x823c98u, cur);
                m[cur + 7u] |= 0x80u;
                edx = x86_ld32_(m, obj + ((uint32_t)m[cur + 6u] & 0x3fu) * 4u + 0x1f38u);
                x86_st32_(m, cur + 0x18u, edx);
                if (m[cur + 7u] & 0x10u) { edx = x86_ld32_(m, 0x823cacu); x86_st32_(m, cur + 0x18u, edx); }
                if (!(m[cur + 7u] & 2u)) {
                    x86_st32_(m, cur + 0x40u, x86_ld32_(m, v0 + 0x10u));
                    x86_st32_(m, cur + 0x44u, x86_ld32_(m, v1 + 0x10u));
                    edx = x86_ld32_(m, v2 + 0x10u);
                    x86_st32_(m, cur + 0x48u, edx);
                } else {
                    x86_st32_(m, cur + 0x40u, x86_ld32_(m, 0x5bd010u) | (x86_ld32_(m, v0 + 0x10u) & 0xffffffu));
                    x86_st32_(m, cur + 0x44u, x86_ld32_(m, 0x5bd010u) | (x86_ld32_(m, v1 + 0x10u) & 0xffffffu));
                    x86_st32_(m, cur + 0x48u, x86_ld32_(m, 0x5bd010u) | (x86_ld32_(m, v2 + 0x10u) & 0xffffffu));
                    edx = cur;
                }
                if (!env) m[cur + 7u] &= 0xbfu;
                else if (!(m[cur + 7u] & 4u)) {
                    m[cur + 7u] |= 0x40u;
                    x86_st32_(m, cur + 0x54u, fpu_copy(x86_ld32_(m, v0 + 0x18u)));
                    x86_st32_(m, cur + 0x58u, fpu_copy(x86_ld32_(m, v0 + 0x1cu)));
                    x86_st32_(m, cur + 0x5cu, fpu_copy(x86_ld32_(m, v1 + 0x18u)));
                    x86_st32_(m, cur + 0x60u, fpu_copy(x86_ld32_(m, v1 + 0x1cu)));
                    x86_st32_(m, cur + 0x64u, fpu_copy(x86_ld32_(m, v2 + 0x18u)));
                    x86_st32_(m, cur + 0x68u, fpu_copy(x86_ld32_(m, v2 + 0x1cu)));
                    x86_st32_(m, cur + 0x50u, env);
                    edx = x86_ld32_(m, (m[cur + 7u] & 8u) ? 0x5bd008u : 0x5bcffcu);
                    x86_st32_(m, cur + 0x74u, edx); x86_st32_(m, cur + 0x78u, edx); x86_st32_(m, cur + 0x7cu, edx);
                }
            }
        }
        cur = next; f18 = f14;
    }
    x86_st32_(m, fb - 8u, i); x86_st32_(m, fb - 0xcu, next); x86_st32_(m, fb - 0x14u, f14);
    x86_st32_(m, fb - 0x18u, f18); x86_st32_(m, fb - 0x20u, cur);
    c->r[0] = i; c->r[2] = edx; c->r[3] = ebx;
    native_ret(c, 0);
    return 1;
}

/* 0x434690: a track section's polygons for drawing. eax the section, edx the slice, ebx the vertices
 * (32 bytes: x, y, z, colour at +0x10, outcode byte at +0x14), ecx the list's tail pointer; [esp+4]
 * the list head to set when the tail is empty, [esp+8] flags for +6. The slice's 13-byte records
 * (vertex indices at +0, +2, +4, +6, texture at +8, uv and flags at +0xa/+0xb, animation at +0xc)
 * become 64-byte entries at the cursor [0x828fd8]: far ones (A.z above the limit), ones out on one
 * side of the screen and back faces are dropped; the kept ones are linked and the cursor moves on,
 * aligned to 32. Declined when the cursor could overrun its block (the original reports that) or a
 * record's animation would divide by zero. */
static inline double ld_f64(uint8_t *m, uint32_t a) { uint64_t u = x86_ld64_(m, a); double d; memcpy(&d, &u, 8); return d; }
static int native_434690_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t S = c->r[4], bp = S - 12u, sec = c->r[0], sl = c->r[2], base = c->r[3], pp = c->r[1];
    uint32_t rec, p, n, i, cnt = 0, old, out, fog, ecx = 0, ebx = base, A = 0, B = 0, C = 0, D = 0, t = 0, head;
    uint32_t arghead = x86_ld32_(m, S + 4u), argfl = x86_ld32_(m, S + 8u), bf = x86_ld32_(m, 0x686370u);
    double k28d = ld_f64(m, 0x59288du), kfog = ld_f64(m, 0x592895u);
    rec = 0x5e05b4u + sec * 0x5e8u;
    p = x86_ld32_(m, rec + sl * 4u + 0x2cu);
    n = x86_ld32_(m, rec + sl * 4u);
    old = x86_ld32_(m, 0x828fd8u);
    if ((int32_t)n > 0) {
        uint32_t q;
        if (n > 0x100000u) return 0;
        q = (old + n * 64u + 31u) & ~31u;
        if ((int32_t)(q - x86_ld32_(m, 0x828fd0u)) > (int32_t)x86_ld32_(m, 0x828fd4u) || q < old) return 0;
        for (i = 0; i < n; i++) {
            uint32_t r = p + 13u * i, b = m[r + 0xcu];
            if (b && !(m[r + 0xbu] & 0x20u) && (b < 8u || !(b & 7u))) return 0;
        }
    }
    x86_trace_enter(c, 0x434690u);
    x86_st32_(m, S - 4u, c->r[6]); x86_st32_(m, S - 8u, c->r[7]); x86_st32_(m, S - 12u, c->r[5]);
    x86_st32_(m, bp - 0x14u, sec); x86_st32_(m, bp - 0x10u, sl); x86_st32_(m, bp - 0xcu, base); x86_st32_(m, bp - 8u, pp);
    x86_st32_(m, bp - 0x38u, rec);
    x86_st32_(m, bp - 0x4cu, n);
    fog = ((m[0x8287c0u] & 1u) && x86_ld32_(m, 0x7c3d58u)) ? 1u : 0u;
    x86_st32_(m, bp - 0x50u, fog);
    x86_st32_(m, bp - 0x58u, old);
    out = old;
    for (i = 0; (int32_t)i < (int32_t)n; i++, p += 13u) {
        double zl;
        A = base + ((uint32_t)x86_ld16_(m, p + 2u) << 5); x86_st32_(m, out + 8u, A);
        B = base + ((uint32_t)x86_ld16_(m, p) << 5); x86_st32_(m, out + 0xcu, B);
        C = base + ((uint32_t)x86_ld16_(m, p + 6u) << 5); x86_st32_(m, out + 0x10u, C);
        D = base + ((uint32_t)x86_ld16_(m, p + 4u) << 5); x86_st32_(m, out + 0x14u, D);
        ecx = D;
        zl = (double)x86_ldf32_(m, x86_ld32_(m, 0x655b94u) + 0x2cu);
        c->fsw = x87_cmp((double)x86_ldf32_(m, A + 8u), zl);
        if ((double)x86_ldf32_(m, A + 8u) > zl) continue;               /* jbe: also kept when unordered */
        {
            uint32_t ca = m[A + 0x14u], cb = m[B + 0x14u], cc = m[C + 0x14u], cd = m[D + 0x14u];
            ecx = ca; ebx = cd;
            if (ca & cb & cc & cd) continue;
            if (!(m[p + 0xbu] & 0x80u) && !((ca | cb | cc | cd) & 0x10u)) {
                double ax = x86_ldf32_(m, A), ay = x86_ldf32_(m, A + 4u), bx = x86_ldf32_(m, B), by = x86_ldf32_(m, B + 4u);
                double cx = x86_ldf32_(m, C), cy = x86_ldf32_(m, C + 4u), dx = x86_ldf32_(m, D), dy = x86_ldf32_(m, D + 4u);
                double t1 = (cy - by) * (ax - bx), t2 = (ay - by) * (cx - bx);
                uint32_t r;
                c->fsw = x87_cmp(t2, t1);
                r = (t2 >= t1) ? 0u : 1u;
                if (r ^ bf) {
                    double t3 = (dy - cy) * (ax - cx), t4 = (ay - cy) * (dx - cx);
                    c->fsw = x87_cmp(t4, t3);
                    r = (t4 >= t3) ? 0u : 1u;
                    if (r ^ bf) continue;
                }
            }
        }
        /* kept */
        x86_st32_(m, out, out + 0x40u);
        x86_st32_(m, out + 0x18u, 0x64f9d0u + (uint32_t)x86_ld16_(m, p + 8u) * 12u);
        t = (uint32_t)x86_ld16_(m, p + 0xau) & 0x1fcu;
        {
            uint32_t uv = x86_ld32_(m, 0x5b036cu) + t * 8u, k;
            for (k = 0; k < 8u; k++) x86_st32_(m, out + 0x20u + 4u * k, fpu_copy(x86_ld32_(m, uv + 4u * k)));
        }
        {
            uint16_t fl = 4u;
            if (t >= 0x40u) fl |= 0x40u;
            if (m[p + 0xbu] & 0x40u) fl |= 8u;
            fl |= (uint16_t)argfl;
            x86_st16_(m, out + 6u, fl);
        }
        x86_st16_(m, out + 4u, 0);
        if (fog) {
            double s = ((((double)x86_ldf32_(m, A + 8u) + x86_ldf32_(m, B + 8u)) + x86_ldf32_(m, C + 8u)) + x86_ldf32_(m, D + 8u)) * k28d;
            c->fsw = x87_cmp(s, kfog);
            if (!(s >= kfog)) m[out + 6u] |= 0x10u;
        }
        if (m[p + 0xcu]) {
            if (m[p + 0xbu] & 0x20u) {
                uint32_t tk = x86_ld32_(m, 0x853b5cu) & 0x3ffu, k;
                float f20, f1c;
                x86_st32_(m, bp - 0x24u, 0x41700000u);
                x86_st32_(m, bp - 4u, tk);
                f20 = (float)((double)(int32_t)tk * (double)x86_ldf32_(m, 0x59289du));
                x86_stf32_(m, bp - 0x20u, f20);
                f1c = (float)((double)f20 * 15.0);
                x86_stf32_(m, bp - 0x1cu, f1c);
                for (k = 0x24u; k <= 0x3cu; k += 8u) x86_stf32_(m, out + k, (float)((double)x86_ldf32_(m, out + k) + (double)f1c));
                m[out + 6u] |= 0x40u;
            } else {
                int32_t b = m[p + 0xcu], q = (int32_t)x86_ld32_(m, 0x853b5cu) / (b >> 3), r = q % (b & 7);
                x86_st32_(m, bp - 0x18u, (uint32_t)r);
                x86_st32_(m, out + 0x18u, 0x64f9d0u + ((uint32_t)r + (uint32_t)x86_ld16_(m, p + 8u)) * 12u);
            }
        }
        ecx = x86_ld32_(m, out + 0x18u);
        {
            uint32_t tex = ecx;
            if (m[tex + 8u] & 0x40u) {
                double s = ((((double)x86_ldf32_(m, A + 8u) + x86_ldf32_(m, B + 8u)) + x86_ldf32_(m, C + 8u)) + x86_ldf32_(m, D + 8u)) * k28d;
                x86_stf32_(m, out + 0x1cu, (float)s);
                if (m[x86_ld32_(m, out + 0x18u) + 8u] & 2u) {
                    x86_st32_(m, A + 0x10u, 0x7f7f7f7fu); x86_st32_(m, B + 0x10u, 0x7f7f7f7fu);
                    x86_st32_(m, C + 0x10u, 0x7f7f7f7fu); x86_st32_(m, D + 0x10u, 0x7f7f7f7fu);
                    m[out + 6u] |= 0x81u;
                }
            }
        }
        x86_st32_(m, bp - 0x30u, t);
        cnt++;
        out += 0x40u;
    }
    x86_st32_(m, bp - 0x2cu, (int32_t)n > 0 ? n : 0u);
    x86_st32_(m, bp - 0x34u, p);
    x86_st32_(m, bp - 0x3cu, cnt);
    if ((int32_t)n > 0) {
        x86_st32_(m, bp - 0x48u, A); x86_st32_(m, bp - 0x54u, B); x86_st32_(m, bp - 0x44u, C); x86_st32_(m, bp - 0x40u, D);
    }
    head = x86_ld32_(m, pp);
    if (cnt) {
        uint32_t cur = (old + cnt * 64u + 0x1fu) & ~0x1fu;
        x86_st32_(m, 0x828fd8u, cur);
        ecx = x86_ld32_(m, 0x828fd4u);
        x86_st32_(m, head ? head : arghead, old);
        head = cur - 0x40u;
    }
    x86_st32_(m, bp - 0x28u, head);
    x86_st32_(m, pp, head);
    c->r[0] = cnt; c->r[1] = ecx; c->r[2] = pp; c->r[3] = ebx;
    native_ret(c, 8);
    return 1;
}

/* NFS4_NATIVE_OFF=1 (PC, main_pc.c): every native declines, so the lifted bodies run alone; a list
 * of hex addresses (54bb10,564869) turns off just those. A
 * deterministic run (tools/det_check.py) with it gives the reference that the natives must match. */
int native_off;                     /* 1: all off */
uint32_t native_off_list[16];       /* else these addresses only */
extern uint32_t rt_nat_ab[16];      /* core.c: the A/B list and its current half */
extern int rt_nat_ab_old;
static int nat_off(uint32_t a) {
    int i;
    if (native_off) return 1;
    for (i = 0; i < 16 && native_off_list[i]; i++) if (native_off_list[i] == a) return 1;
    if (rt_nat_ab_old) for (i = 0; i < 16 && rt_nat_ab[i]; i++) if (rt_nat_ab[i] == a) return 1;
    return 0;
}

/* 0x582a90: the sound mixer's resampler (MMX). cdecl (n, src, dst, &pos, &frac, step, stepfrac): for each
 * output sample, the 16-bit pair at src + pos*2 weighted by (~f, f) (f the position's fraction, halved),
 * pmaddwd, >> 15, stored as a word; the position steps by step.stepfrac. At least one sample even when
 * n <= 0 (the loop tests at its end). All general registers come back (pushal/popal); the MMX registers
 * mm0-mm5 keep the loop's last values. */
static int native_582a90_(Cpu *c) {
    uint8_t *const m = x86_mem;
    uint32_t sp = c->r[4];
    int32_t n = (int32_t)x86_ld32_(m, sp + 4u);
    uint32_t src = x86_ld32_(m, sp + 8u), dst = x86_ld32_(m, sp + 0xcu);
    uint32_t pp = x86_ld32_(m, sp + 0x10u), fp = x86_ld32_(m, sp + 0x14u);
    uint32_t step = x86_ld32_(m, sp + 0x18u), sf = x86_ld32_(m, sp + 0x1cu);
    uint32_t cnt = n > 0 ? (uint32_t)n : 1u, pos, frac, w, inc, i;
    uint64_t mm0 = 0, mm2 = 0;
    if (cnt > 0x100000u || overlaps(dst, 2u * cnt, sp - 48u, 0x70u)) return 0;
    x86_trace_enter(c, 0x582a90u);
    /* the frame: push ebp, pushal, push ebp, and the loop's push ecx (its last value) */
    x86_st32_(m, sp - 4u, c->r[5]);
    x86_st32_(m, sp - 8u, c->r[0]);  x86_st32_(m, sp - 12u, c->r[1]);
    x86_st32_(m, sp - 16u, c->r[2]); x86_st32_(m, sp - 20u, c->r[3]);
    x86_st32_(m, sp - 24u, sp - 4u); x86_st32_(m, sp - 28u, sp - 4u);
    x86_st32_(m, sp - 32u, c->r[6]); x86_st32_(m, sp - 36u, c->r[7]);
    x86_st32_(m, sp - 40u, sp - 4u);
    x86_st32_(m, sp - 44u, n > 0 ? 1u : (uint32_t)n);
    frac = x86_ld32_(m, fp);
    pos = x86_ld32_(m, pp);
    w = ((frac >> 16) | frac) ^ 0xffffu;                       /* words (w0, w1); the upper dword stays 0 */
    inc = (((sf - 1u) >> 16) | sf) ^ 0xffffu;
    for (i = 0; i < cnt; i++) {
        uint32_t smp = x86_ld32_(m, src + pos * 2u), h, nf;
        int32_t d;
        h = ((w & 0xffffu) >> 1) | (((w >> 16) >> 1) << 16);   /* psrlw 1 */
        d = (int32_t)(int16_t)smp * (int16_t)(h & 0xffffu) + (int32_t)(int16_t)(smp >> 16) * (int16_t)(h >> 16);
        mm0 = (uint64_t)(uint32_t)d >> 15;
        mm2 = h;
        x86_st16_(m, dst + 2u * i, (uint16_t)mm0);
        w = ((w + inc) & 0xffffu) | (((w >> 16) + (inc >> 16)) << 16);   /* paddw */
        nf = frac + sf;
        pos = pos + step + (nf < frac);
        frac = nf;
    }
    x86_st32_(m, fp, frac);
    x86_st32_(m, pp, pos);
    c->mm[0] = mm0; c->mm[1] = w; c->mm[2] = mm2; c->mm[3] = 0xffffu; c->mm[4] = inc; c->mm[5] = sf;
    native_ret(c, 0);
    return 1;
}


/* Native differential log (PC reference build; NFS4_NATLOG=1 in a deterministic run). Each call of a
 * native routine, whether the native version or the lifted body runs it, folds the routine's address,
 * the registers it was entered with and what it leaves behind (the eight registers, so the stack
 * pointer too, the x87 stack top and control word, the direction flag, and ST(0) when the stack depth
 * changed) into a hash; each frame's line carries it as "nat <hash> n <calls>". A run with natives and
 * a run with them off (NFS4_NATIVE_OFF) must print the same stream: then the natives match the lifted
 * code call for call in registers, x87 state and stack effects, beside the guest memory and the
 * renderer commands the other two hashes cover. NFS4_NATLOG=<file> also writes each call of the frames
 * NFS4_NATLOG_FRAMES=a-b (or n: the first n; default 2), to find where two runs part.
 * Only the registers the caller can still read are compared: by return address, the lifter's table
 * nfs4_native_retlive (emit.py native_return_live), else the routine's return mask nfs4_native_rneed
 * (its lifted body writes back to the Cpu only those; the others stay stale there and differ from the
 * native's without meaning anything), less the cases in natlog_dead. The registers a routine is
 * entered with are not mixed in: a difference that matters shows in an output or in guest memory,
 * and a dead one would only repeat an earlier caller's dead register. Each guest thread has its own
 * hash (the sound thread's calls fall between the game thread's at other points when natives change
 * the instruction count between scheduler ticks); a frame's line carries their XOR.
 * NFS4_NATLOG_MASK=<hex> (bit i = r[i], default ff) narrows the comparison further, for a case that
 * has been shown and noted. */
#ifdef NFS4_PC_CHECKS
#include <stdio.h>
#include <stdlib.h>
#include "rt.h"
static int natlog_on = -1;
#define NATLOG_SEED 0xcbf29ce484222325ull
#define NATLOG_THREADS 16
static Cpu *natlog_cpu[NATLOG_THREADS];
static uint64_t natlog_th[NATLOG_THREADS];
static uint64_t natlog_h = NATLOG_SEED;   /* the calling thread's, while one call is folded in */
static uint32_t natlog_n, natlog_frame = 1, natlog_from = 1, natlog_frames = 2, natlog_mask = 0xff;
static FILE *natlog_f;
extern const unsigned nfs4_native_rneed[][2], nfs4_native_rneed_n, nfs4_native_retlive[][2], nfs4_native_retlive_n;
/* Return addresses after which a register is dead though the lifter cannot tell: {address, mask} */
static const uint32_t natlog_dead[][2] = {{0u, 0u}};
static uint32_t natlog_live(uint32_t a, uint32_t ret) {
    unsigned lo = 0, hi = nfs4_native_retlive_n, i;
    uint32_t m = 0;
    while (lo < hi) {                                  /* the return address's mask (sorted table) */
        unsigned mid = (lo + hi) / 2;
        if (nfs4_native_retlive[mid][0] < ret) lo = mid + 1; else hi = mid;
    }
    if (lo < nfs4_native_retlive_n && nfs4_native_retlive[lo][0] == ret) m = nfs4_native_retlive[lo][1];
    else for (i = 0; i < nfs4_native_rneed_n; i++) if (nfs4_native_rneed[i][0] == a) m = nfs4_native_rneed[i][1];
    if (!m) m = 0xff;                                  /* called indirectly from elsewhere: everything */
    for (i = 0; i < sizeof natlog_dead / sizeof natlog_dead[0]; i++) if (natlog_dead[i][0] == ret) m &= ~natlog_dead[i][1];
    return m;
}
static int natlog_thread(Cpu *c) {
    int i;
    for (i = 0; i < NATLOG_THREADS && natlog_cpu[i]; i++) if (natlog_cpu[i] == c) return i;
    if (i == NATLOG_THREADS) return NATLOG_THREADS - 1;      /* more threads than slots: they share the last */
    natlog_cpu[i] = c; natlog_th[i] = NATLOG_SEED;
    return i;
}
static uint64_t natlog_take(uint32_t *n) {
    uint64_t r = 0;
    int i;
    for (i = 0; i < NATLOG_THREADS && natlog_cpu[i]; i++) { r ^= natlog_th[i]; natlog_th[i] = NATLOG_SEED; }
    if (n) *n = natlog_n;
    natlog_n = 0; natlog_frame++;
    return r;
}
static void natlog_mix(uint64_t v) { natlog_h = (natlog_h ^ v) * 0x100000001B3ull; natlog_h ^= natlog_h >> 29; }
static int natlog_init(void) {
    const char *e = getenv("NFS4_NATLOG"), *m = getenv("NFS4_NATLOG_MASK"), *fr = getenv("NFS4_NATLOG_FRAMES");
    natlog_on = e && *e && strcmp(e, "0") != 0;
    if (!natlog_on) return 0;
    if (m) natlog_mask = (uint32_t)strtoul(m, NULL, 16);
    if (fr) { char *e2; natlog_from = (uint32_t)strtoul(fr, &e2, 10); natlog_frames = *e2 ? (uint32_t)strtoul(e2 + 1, NULL, 10) : natlog_from; if (!*e2) natlog_from = 1; }
    if (strcmp(e, "1") != 0) natlog_f = fopen(e, "w");
    rt_det_nat_hook = natlog_take;
    rt_log("native log: on, register mask %02x", natlog_mask);
    return 1;
}
static int nat_logged(Cpu *c, uint32_t a, int (*fn)(Cpu *), void (*lifted)(Cpu *)) {
    uint32_t in[8], ftop0 = c->ftop, i, mask = natlog_mask & natlog_live(a, x86_ld32_(x86_mem, c->r[4]));
    uint64_t st0 = 0;
    int native, th;
    memcpy(in, c->r, sizeof in);
    native = !nat_off(a) && fn(c);
    if (!native) lifted(c);
    th = natlog_thread(c);
    natlog_h = natlog_th[th];
    natlog_mix(a);
    for (i = 0; i < 8; i++) if (mask >> i & 1) natlog_mix(c->r[i]);
    if (c->ftop != ftop0) memcpy(&st0, &c->st[c->ftop & 7], 8);
    natlog_mix(c->ftop & 7u); natlog_mix(c->fcw); natlog_mix(c->df); natlog_mix(st0);
    natlog_th[th] = natlog_h;
    natlog_n++;
    if (natlog_f && natlog_frame >= natlog_from && natlog_frame <= natlog_frames)
        fprintf(natlog_f, "%u %u t%d mask %02x %x in %08x %08x %08x %08x %08x %08x %08x %08x out %08x %08x %08x %08x %08x %08x %08x %08x ftop %u>%u st0 %016llx\n",
                natlog_frame, natlog_n, th, mask, a, in[0], in[1], in[2], in[3], in[4], in[5], in[6], in[7],
                c->r[0], c->r[1], c->r[2], c->r[3], c->r[4], c->r[5], c->r[6], c->r[7], ftop0 & 7u, c->ftop & 7u, (unsigned long long)st0);
    return 1;                           /* the lifted body has run where the native one declined */
}

#define NATIVE(a8, ah, fn) void nfs4_##a8##_lifted(Cpu *c);     int native_##a8(Cpu *c) {         if (__builtin_expect(natlog_on, 0)) { if (natlog_on > 0 || natlog_init()) return nat_logged(c, ah, fn, nfs4_##a8##_lifted); }         return !nat_off(ah) && fn(c); }
void native_natlog_start(void) { if (natlog_on < 0) natlog_init(); }    /* at start, so every frame line has the stream */
#else
#define NATIVE(a8, ah, fn) int native_##a8(Cpu *c) { return !nat_off(ah) && fn(c); }
void native_natlog_start(void) {}
#endif

/* The sun sample. At the end of a race frame, about every eighth, 0x46ca20 reads the 2x2 pixels under the sun
 * and leaves their summed colour in 0x687bbc; the glare (0x4e41b0) looks at it in later frames, hidden when the
 * sun is behind something. Reading at once means waiting until the GPU has drawn the whole frame. The driver
 * skips a read that cannot matter, or only starts the copy (thrash.c, thrash_defer) and a mark is left in
 * 0x687bbc; the glare collects the pixels first. The game's own resets of 0x687bbc overwrite the mark, and with it the sample, as they
 * would the value. Nothing else reads it. */
#define SUN_COLOUR 0x687bbcu
#define SUN_PENDING 0x5afe5a1eu         /* not a colour the game makes: its top byte is 0 */
extern int thrash_defer;
const uint32_t *thrash_defer_finish(void);
void nfs4_0046ca20_lifted(Cpu *c);
static int native_46ca20_(Cpu *c) {
    thrash_defer = 1;
    nfs4_0046ca20_lifted(c);
    if (thrash_defer == 2) ST32(SUN_COLOUR, SUN_PENDING);
    thrash_defer = 0;
    return 1;
}
static int native_4e41b0_(Cpu *c) {     /* the glare itself stays the lifted code */
    if (LD32(SUN_COLOUR) == SUN_PENDING) {
        const uint32_t *p = thrash_defer_finish();
        uint32_t r = 0, g = 0, b = 0;
        int i;
        for (i = 0; i < 4; i++) { r += p[i] >> 16 & 0xFFu; g += p[i] >> 8 & 0xFFu; b += p[i] & 0xFFu; }
        ST32(SUN_COLOUR, r >> 2 << 16 | g >> 2 << 8 | b >> 2);      /* as the game averages 32-bit pixels */
    }
    return 0;
}

NATIVE(0054bb10, 0x54bb10u, native_54bb10_)
NATIVE(0046ca20, 0x46ca20u, native_46ca20_)
NATIVE(004e41b0, 0x4e41b0u, native_4e41b0_)
NATIVE(005470e0, 0x5470e0u, native_5470e0_)
NATIVE(00564869, 0x564869u, native_564869_)
NATIVE(0057a02d, 0x57a02du, native_57a02d_)
NATIVE(00438f10, 0x438f10u, native_438f10_)
NATIVE(00523810, 0x523810u, native_523810_)
NATIVE(0054c3d0, 0x54c3d0u, native_54c3d0_)
NATIVE(00454100, 0x454100u, native_454100_)
NATIVE(0046c310, 0x46c310u, native_46c310_)
NATIVE(0046afa0, 0x46afa0u, native_46afa0_)
NATIVE(0057a117, 0x57a117u, native_57a117_)
NATIVE(00456c00, 0x456c00u, native_456c00_)
NATIVE(004f0a70, 0x4f0a70u, native_4f0a70_)
NATIVE(00434690, 0x434690u, native_434690_)
NATIVE(00582a90, 0x582a90u, native_582a90_)
