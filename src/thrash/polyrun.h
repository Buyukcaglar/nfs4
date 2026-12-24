/* Polygon runs away from the game thread: what 0x46afa0 (a run of track quads), 0x46c310 (a run of car
 * triangles) and what they call (0x454e60, 0x454cd0, the clipper 0x456c00) send to the driver, worked out on
 * copies: guest memory is only read. Runs of quads with flag 0x20 (0x456000) are not covered.
 * After NFS3's polyrun.h, whose clipper takes the same steps; here a crossing's parameter is rounded to float
 * at every edge, the window's edges are clipped too, and a wholly visible polygon's depth is not clamped.
 *
 * A vertex is its eight words in host order: x, y, z, rhw, colour, clip flags (low byte; the driver sees the word
 * as the specular), u, v. The arithmetic is the x87's as the lifted code does it: double, rounded to float
 * where the original stores a float. PR_LD32(address) reads guest memory; define it before including for the
 * runs themselves. They and pr_tri return the guest calls the original would have made (the test clock counts
 * them), without its state changes. PR_SHINE_DONE(node, word at +4): where the original clears flag 0x40. */
#ifndef POLYRUN_H
#define POLYRUN_H

#include <stdint.h>

typedef struct PrClip {
    float k0, k1;                       /* 0x5b0830, 0x5b0834: depth = k1 + k0 * (1 - rhw) */
    float x0, x1, y0, y1, near_;        /* 0x680f68, 6c, 70, 74, 8c: the clip window, the nearest rhw */
} PrClip;

static inline float pr_f(uint32_t u) { union { uint32_t u; float f; } x; x.u = u; return x.f; }
static inline uint32_t pr_u(float f) { union { uint32_t u; float f; } x; x.f = f; return x.u; }
static inline int pr_bad(uint32_t w) { return (w | 0x80000000u) == 0xffc00000u; }      /* the x87's default NaN */

static inline uint32_t pr_depth(const PrClip *p, uint32_t rhw, int clamp) {
    float t = clamp && ((rhw & 0x80000000u) || (int32_t)rhw > 0x3f800000) ? 0.0f : (float)(1.0 - (double)pr_f(rhw));
    t = (float)((double)p->k0 * (double)t);
    return pr_u((float)((double)p->k1 + (double)t));
}

/* a clipped corner: x, y, rhw, u * rhw, v * rhw, alpha, red, green, blue */
enum { PR_X, PR_Y, PR_W, PR_UW, PR_VW, PR_A, PR_R, PR_G, PR_B, PR_N };
typedef struct PrPoint { float c[PR_N]; } PrPoint;
#define PR_MAXC 16

static inline float pr_mix(float a, float b, float t) { return (float)((double)a - ((double)a - (double)b) * (double)t); }
static inline uint32_t pr_byte(float f) {               /* fistp, & 255: to the nearest, ties to even */
    union { double d; uint64_t u; } x;
    x.d = (double)f + 6755399441055744.0;
    return (uint32_t)x.u & 0xffu;
}

/* Clips the corners in[0..n-1] (flags fl) against one edge; returns the number of corners in out. */
static inline int pr_edge(const PrClip *p, int bit, int axis, float lim, const PrPoint **in, const uint8_t *fl, int n,
                          PrPoint *pool, int *npool, const PrPoint **out, uint8_t *ofl) {
    int i, j = n - 1, k = 0, a;
    for (i = 0; i < n; j = i++) {
        const PrPoint *s = in[j], *e = in[i];
        PrPoint *o;
        float t;
        uint8_t code;
        if (!(fl[j] & bit)) { out[k] = s; ofl[k++] = fl[j]; }
        if (!((fl[j] ^ fl[i]) & bit)) continue;
        o = &pool[(*npool)++];
        if (bit == 0x10) {
            float inv = (float)(1.0 / ((double)s->c[PR_W] - (double)e->c[PR_W]));
            t = (float)(((double)s->c[PR_W] - (double)lim) * (double)inv);
            o->c[PR_X] = pr_mix(s->c[PR_X], e->c[PR_X], t);
            o->c[PR_Y] = pr_mix(s->c[PR_Y], e->c[PR_Y], t);
            o->c[PR_UW] = pr_mix(s->c[PR_UW], e->c[PR_UW], t);
            o->c[PR_VW] = pr_mix(s->c[PR_VW], e->c[PR_VW], t);
            if ((int32_t)pr_u(t) > 0x3f800000 || 0.0f > t) t = (float)((double)s->c[PR_W] * (double)inv);
            for (a = PR_A; a < PR_N; a++) o->c[a] = pr_mix(s->c[a], e->c[a], t);
            code = 0x10;
        } else {
            t = (float)(((double)s->c[axis] - (double)lim) / ((double)s->c[axis] - (double)e->c[axis]));
            for (a = 0; a < PR_N; a++) if (a != axis) o->c[a] = pr_mix(s->c[a], e->c[a], t);
            code = (uint8_t)((fl[j] & (axis == PR_Y ? 0xf0 : 0xfc)) | bit);
        }
        o->c[axis] = lim;
        if (bit == 0x10) {
            if (!(o->c[PR_Y] >= p->y0)) code |= 8;
            else if (o->c[PR_Y] > p->y1) code |= 4;
        }
        if (axis != PR_X) {
            if (!(o->c[PR_X] >= p->x0)) code |= 1;
            else if (o->c[PR_X] > p->x1) code |= 2;
        }
        out[k] = o; ofl[k++] = code;
    }
    return k;
}

/* 0x456c00: a triangle clipped to the near limit and the window; the corners of the fan go to out. Returns
 * how many; fewer than 3: nothing is drawn. */
static inline int pr_clip(const PrClip *p, const uint32_t *const v[3], uint32_t out[PR_MAXC][8]) {
    static const uint8_t BIT[5] = {0x10, 4, 8, 1, 2}, AX[5] = {PR_W, PR_Y, PR_Y, PR_X, PR_X};
    const float lim[5] = {p->near_, p->y1, p->y0, p->x0, p->x1};
    PrPoint pool[3 + 5 * 8];
    const PrPoint *la[PR_MAXC], *lb[PR_MAXC], **in = la, **o = lb;
    uint8_t fa[PR_MAXC], fb[PR_MAXC], *fi = fa, *fo = fb, all = 0;
    int n = 3, np = 3, i, s, k = 0;
    for (i = 0; i < 3; i++) {
        uint32_t c = v[i][4];
        double w = pr_f(v[i][3]);
        PrPoint *q = &pool[i];
        q->c[PR_X] = pr_f(v[i][0]); q->c[PR_Y] = pr_f(v[i][1]); q->c[PR_W] = pr_f(v[i][3]);
        q->c[PR_UW] = (float)((double)pr_f(v[i][6]) * w); q->c[PR_VW] = (float)((double)pr_f(v[i][7]) * w);
        q->c[PR_A] = (float)(int32_t)(c >> 24); q->c[PR_R] = (float)(int32_t)(c >> 16 & 255);
        q->c[PR_G] = (float)(int32_t)(c >> 8 & 255); q->c[PR_B] = (float)(int32_t)(c & 255);
        in[i] = q; fi[i] = (uint8_t)v[i][5]; all |= fi[i];
    }
    for (s = 0; s < 5; s++) {
        const PrPoint **tl; uint8_t *tf;
        if (!(all & BIT[s])) continue;
        n = pr_edge(p, BIT[s], AX[s], lim[s], in, fi, n, pool, &np, o, fo);
        if (n < 3) return 0;
        tl = in; in = o; o = tl; tf = fi; fi = fo; fo = tf;
        if (s < 3) for (i = 0, all = 0; i < n; i++) all |= fi[i];  /* the sides go by the flags from before them */
    }
    if (pr_bad(pr_u(in[0]->c[PR_X])) || pr_bad(pr_u(in[0]->c[PR_Y])) || pr_bad(pr_u(in[0]->c[PR_W]))) return 0;
    for (i = 0; i < n; i++) {
        const PrPoint *q = in[i];
        uint32_t *w = out[k];
        float inv = (float)(1.0 / (double)q->c[PR_W]);
        w[0] = pr_u(q->c[PR_X]); w[1] = pr_u(q->c[PR_Y]); w[3] = pr_u(q->c[PR_W]);
        w[2] = pr_depth(p, w[3], 1);
        w[4] = pr_byte(q->c[PR_A]) << 24 | pr_byte(q->c[PR_R]) << 16 | pr_byte(q->c[PR_G]) << 8 | pr_byte(q->c[PR_B]);
        w[5] = 0;
        w[6] = pr_u((float)((double)q->c[PR_UW] * (double)inv));
        w[7] = pr_u((float)((double)q->c[PR_VW] * (double)inv));
        if (!pr_bad(w[0]) && !pr_bad(w[1]) && !pr_bad(w[2]) && !pr_bad(w[3])) k++;
    }
    return k;
}

/* Where the primitives go: n corners (3 or 4) of 8 words each, with the driver texture and state 0x68. */
typedef struct PrSink { void *ctx; void (*prim)(void *ctx, const uint32_t *w, int n, uint32_t tex, uint32_t st68); } PrSink;

static inline uint32_t pr_tri(const PrClip *p, const PrSink *o, const uint32_t *a, const uint32_t *b, const uint32_t *c,
                          int check, uint32_t tex, uint32_t st) {
    const uint32_t *v[3];
    uint32_t w[24];
    uint8_t all = (uint8_t)a[5] | (uint8_t)b[5] | (uint8_t)c[5];
    int i, k;
    if ((uint8_t)a[5] & (uint8_t)b[5] & (uint8_t)c[5]) return 0;
    v[0] = a; v[1] = b; v[2] = c;
    if (!all) {
        for (i = 0; i < 3; i++) for (k = 0; k < 8; k++) w[8 * i + k] = v[i][k];
        for (i = 0; i < 3; i++) w[8 * i + 2] = pr_depth(p, w[8 * i + 3], check);
        if (check) for (i = 0; i < 3; i++) for (k = 0; k < 8; k++) if (k != 4 && k != 5 && pr_bad(w[8 * i + k])) return 0;
        o->prim(o->ctx, w, 3, tex, st);
        return 1;
    } else {
        uint32_t f[PR_MAXC][8];
        int n = pr_clip(p, v, f);
#ifdef PR_CLIPPED
        PR_CLIPPED(all);
#endif
        for (i = 0; i + 2 < n; i++) {
            for (k = 0; k < 8; k++) { w[k] = f[0][k]; w[8 + k] = f[i + 1][k]; w[16 + k] = f[i + 2][k]; }
            o->prim(o->ctx, w, 3, tex, st);
        }
        return n < 3 ? 1 : 2;           /* the clipper, the driver's fan */
    }
}

#ifdef PR_LD32
#ifndef PR_SHINE_DONE
#define PR_SHINE_DONE(node, w) ((void)0)
#endif
/* A polygon may name one vertex twice. The original writes into the vertices one after the other, so every
 * corner on the same vertex ends with the later one's values: words from first to last. */
static inline void pr_shared(const uint32_t *v, uint32_t *w, int n, int first, int last) {
    int a, b, k;
    for (a = 0; a < n - 1; a++)
        for (b = n - 1; b > a; b--)
            if (v[a] == v[b]) { for (k = first; k <= last; k++) w[8 * a + k] = w[8 * b + k]; break; }
}
static inline void pr_vertex(uint32_t a, uint32_t *w) { int k; for (k = 0; k < 8; k++) w[k] = PR_LD32(a + 4u * (uint32_t)k); }

/* 0x46afa0, at most max quads. *tex: the driver texture last set (0x5b2b90), kept up to date. */
static inline uint32_t pr_track_run(const PrClip *p, const PrSink *o, uint32_t node, uint32_t max, uint32_t *tex) {
    uint32_t calls = 0, tf = PR_LD32(node + 4u), fl = tf >> 16;
    static const uint32_t UNIT[8] = {0, 0, 0x3f800000u, 0, 0x3f800000u, 0x3f800000u, 0, 0x3f800000u};
    for (;;) {
        uint32_t v[4], w[32], tr = PR_LD32(node + 0x18u), all, both;
        int i;
        for (i = 0; i < 4; i++) { v[i] = PR_LD32(node + 8u + 4u * (uint32_t)i); pr_vertex(v[i], w + 8 * i); }
        if (tr) {
            if (fl & 4) for (i = 0; i < 4; i++) { w[8 * i + 6] = PR_LD32(node + 0x20u + 8u * (uint32_t)i); w[8 * i + 7] = PR_LD32(node + 0x24u + 8u * (uint32_t)i); }
            else if (!(fl & 2)) for (i = 0; i < 4; i++) { w[8 * i + 6] = UNIT[2 * i]; w[8 * i + 7] = UNIT[2 * i + 1]; }
            pr_shared(v, w, 4, 6, 7);
            *tex = PR_LD32(tr + 4u);
        } else *tex = 0;
        all = (w[5] | w[13] | w[21] | w[29]) & 0xffu; both = w[5] & w[13] & w[21] & w[29] & 0xffu;
        calls++;
        if (!all) {
            for (i = 0; i < 4; i++) w[8 * i + 2] = pr_depth(p, w[8 * i + 3], 0);
            o->prim(o->ctx, w, 4, *tex, fl & 1);
        } else if (!both) {
            calls += pr_tri(p, o, w, w + 8, w + 16, 1, *tex, fl & 1);
            calls += pr_tri(p, o, w, w + 16, w + 24, 1, *tex, fl & 1);
        }
        node = PR_LD32(node);
        if (!node || !--max) break;
        tf = PR_LD32(node + 4u);
        if ((tf & 0xffffu) || tf >> 16 != fl) break;
    }
    return calls;
}

/* 0x46c310: pass 0 (bit 0x80 of +7, colours +0x40, texture +0x18, UVs +0x20), then pass 1 (bit 0x40,
 * colours +0x74, texture +0x50, UVs +0x54), which keeps the texture when it has none of its own. A vertex
 * without new UVs keeps the ones it has, which an earlier triangle of the run may have written: *odd counts
 * those, and such a run has to be drawn by the original. */
static inline uint32_t pr_car_run(const PrClip *p, const PrSink *o, uint32_t start, uint32_t max, uint32_t *tex, int *odd) {
    uint32_t calls = 0;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        uint32_t node = start, left = max, col = pass ? 0x74u : 0x40u, tx = pass ? 0x50u : 0x18u, uv = pass ? 0x54u : 0x20u;
        for (;;) {
            uint32_t f = PR_LD32(node + 4u);
            if (f >> 24 & (pass ? 0x40u : 0x80u)) {
                uint32_t v[3], w[24], t = PR_LD32(node + tx);
                int i;
                for (i = 0; i < 3; i++) {
                    v[i] = PR_LD32(node + 8u + 4u * (uint32_t)i);
                    pr_vertex(v[i], w + 8 * i);
                    w[8 * i + 4] = PR_LD32(node + col + 4u * (uint32_t)i);
                    if (t) { w[8 * i + 6] = PR_LD32(node + uv + 8u * (uint32_t)i); w[8 * i + 7] = PR_LD32(node + uv + 4u + 8u * (uint32_t)i); }
                }
                pr_shared(v, w, 3, 4, 4);
                if (t) { pr_shared(v, w, 3, 6, 7); *tex = t; }
                else { if (!pass) *tex = 0; if (*tex) ++*odd; }
                if (pass) PR_SHINE_DONE(node, f);
                if (((w[5] | w[13] | w[21]) & 0xffu)) calls++;             /* 0x454cd0 */
                calls += pr_tri(p, o, w, w + 8, w + 16, 0, *tex, (uint32_t)pass);
            }
            node = PR_LD32(node);
            if (!node || !--left || (PR_LD32(node + 4u) & 0xffffu) != 3) break;
        }
    }
    return calls;
}
#endif
#endif
