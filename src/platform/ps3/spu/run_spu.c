/* SPU program: polygon runs (run_ps3.h). The geometry is src/thrash/polyrun.h, compared on the PC with
 * the game's own path; culling, scaling and fog are src/thrash/vjob.h's, as in thrash.c. */
#include <spu_intrinsics.h>
#include <spu_mfcio.h>
#include <stdint.h>
#include <string.h>

static inline float vj_round(double v) { return (float)v; }
#define VJ_ADD(a, b) vj_round((double)(a) + (double)(b))
#define VJ_SUB(a, b) vj_round((double)(a) - (double)(b))
#define VJ_MUL(a, b) vj_round((double)(a) * (double)(b))
#include "vjob.h"
#include <stdint.h>
static uint32_t ld32(uint32_t a);       /* guest memory, below */
static void shine_done(uint32_t node, uint32_t w);
#define PR_LD32(a) ld32(a)
#define PR_SHINE_DONE(node, w) shine_done(node, w)
#include "run_ps3.h"

void spu_thread_exit(int status);

static RunCtl ctl __attribute__((aligned(128)));
static RunJob job __attribute__((aligned(128)));
static RunTmpl tmpl __attribute__((aligned(128)));
static uint64_t tmpl_ea; static uint32_t tmpl_gen;

enum { TAG = 1, TAG_OUT = 2 };
static void wait_on(uint32_t mask) { mfc_write_tag_mask(mask); mfc_read_tag_status_all(); }

/* ---- guest memory: a direct-mapped cache of 128-byte lines, read only, emptied for every job -------- */
#define LINES 256u                      /* 32 KB: the program, tables and buffers fill the rest of the local store */
static uint8_t cache[LINES][128] __attribute__((aligned(128)));
static uint32_t cache_at[LINES];
static inline const uint8_t *line(uint32_t a) {
    uint32_t l = a >> 7, i = l & (LINES - 1u);
    if (__builtin_expect(cache_at[i] != l + 1u, 0)) {
        mfc_get(cache[i], job.mem_ea + ((uint64_t)l << 7), 128, TAG, 0, 0);
        wait_on(1u << TAG);
        cache_at[i] = l + 1u;
    }
    return cache[i] + (a & 127u);
}
static inline uint32_t swap32(uint32_t v) { return v >> 24 | (v >> 8 & 0xff00u) | (v & 0xff00u) << 8 | v << 24; }
static inline uint32_t ld32(uint32_t a) {               /* guest words are little-endian, the game's are aligned */
    if (__builtin_expect(a & 3u, 0)) return (uint32_t)*line(a) | (uint32_t)*line(a + 1) << 8 | (uint32_t)*line(a + 2) << 16 | (uint32_t)*line(a + 3) << 24;
    return swap32(*(const uint32_t *)line(a));
}

/* ---- fog tables (vjob_spu.c) and texture templates --------------------------------------------- */
#define NTAB 2
static uint8_t tabs[NTAB][VJ_TABLE] __attribute__((aligned(128)));
static uint64_t tab_ea[NTAB];
static uint32_t tab_gen[NTAB], tab_last;
static const uint8_t *table(uint64_t ea) {
    uint32_t i;
    for (i = 0; i < NTAB; i++) if (tab_ea[i] == ea && tab_gen[i] == job.tgen) { tab_last = i; return tabs[i]; }
    i = tab_last ^ 1u;
    mfc_get(tabs[i], ea, 16384, TAG, 0, 0);
    mfc_get(tabs[i] + 16384, ea + 16384, 16384, TAG, 0, 0);
    wait_on(1u << TAG);
    tab_ea[i] = ea; tab_gen[i] = job.tgen; tab_last = i;
    return tabs[i];
}
#define NTEX 64u
static RunTex texs[NTEX] __attribute__((aligned(128)));
static uint32_t tex_at[NTEX], tex_gen;
static const RunTex *texture(uint32_t index) {
    uint32_t i = index & (NTEX - 1u);
    if (tex_at[i] != index + 1u) {
        mfc_get(&texs[i], job.tex_ea + (uint64_t)index * sizeof(RunTex), sizeof(RunTex), TAG, 0, 0);
        wait_on(1u << TAG);
        tex_at[i] = index + 1u;
    }
    return &texs[i];
}

/* ---- output: the commands (two halves, one on its way out) and the open draw's vertices -------------- */
#define CB 1024u                        /* words a half */
static uint32_t cb[2][CB] __attribute__((aligned(128)));
static uint32_t cb_half, cb_n, cb_done, failed, ticks;
static uint32_t first_word[4] __attribute__((aligned(16)));

static void cb_out(void) {              /* the half (or, last, its used part) to memory */
    uint32_t bytes = (cb_n * 4u + 127u) & ~127u;
    if (!cb_n) return;
    if (cb_done + bytes / 4u > job.cmd_max) { failed = 1; cb_n = 0; return; }
    if (!cb_done) cb[cb_half][0] = RUN_JUMP | first_word[1];    /* still closed */
    wait_on(1u << TAG_OUT);
    mfc_put(cb[cb_half], job.cmd_ea + cb_done * 4u, bytes, TAG_OUT, 0, 0);
    cb_done += cb_n; cb_half ^= 1u; cb_n = 0;
}
static inline void put(uint32_t w) { cb[cb_half][cb_n++] = w; if (cb_n == CB) cb_out(); }
static void put_cmd(const RunCmd *c, uint32_t at, uint32_t v) {
    uint32_t i;
    for (i = 0; i < c->n; i++) put(i == at ? v : c->w[i]);
}

static uint32_t vb[2][RUN_VBATCH * 8u] __attribute__((aligned(128)));
static uint32_t vb_half, vb_n, vb_done;
static uint32_t vb_mx, vb_out;          /* the largest positive finite rhw; a u or v outside [0, 1] */
static struct { uint32_t blend, tex, fog, clamp, scale; } sent;         /* in the segment so far (~0: nothing) */
static uint32_t st_blend, st_tex, st_fog, st_alphas;

static inline uint32_t uv_out(uint32_t b) {             /* thrash.c */
    uint32_t a = b & 0x7fffffffu;
    return a > (0x3f800800u - (b >> 31) * (0x3f800800u - 0x39800000u));
}

static void draw(void) {
    uint32_t n = vb_n, clamp, scale, first, i;
    int32_t ex = 0;
    if (!n) return;
    vb_n = 0;
    if (vb_done + n > job.vert_max) { failed = 1; return; }
    wait_on(1u << TAG_OUT);
    for (i = 0; i < n * 32u; i += 16384u)
        mfc_put((uint8_t *)vb[vb_half] + i, job.vert_ea + vb_done * 32u + i, n * 32u - i > 16384u ? 16384u : n * 32u - i, TAG_OUT, 0, 0);
    vb_half ^= 1u;
    clamp = (job.flags & RUN_WRAP) && st_tex && !vb_out;
    if (vb_mx >= 0x00800000u) ex = (int32_t)(vb_mx >> 23) - 126;        /* gfx_ps3.c gfx_draw: a power of two */
    scale = (uint32_t)(127 - ex) << 23;
    if (scale != sent.scale) { put_cmd(&tmpl.scale, tmpl.scale_at, scale); sent.scale = scale; }
    if (st_blend != sent.blend) { put_cmd(&tmpl.blend[st_blend], ~0u, 0); sent.blend = st_blend; }
    if (st_tex != sent.tex || clamp != sent.clamp) {
        const RunTex *t = texture(st_tex);
        put_cmd(clamp ? &t->clamp : &t->wrap, ~0u, 0);
        sent.tex = st_tex; sent.clamp = clamp;
    }
    if (st_fog != sent.fog) { put_cmd(&tmpl.fog[st_fog], ~0u, 0); sent.fog = st_fog; }
    first = job.vert_first + vb_done;
    vb_done += n;
    while (n) {                         /* 256 vertices a batch word: whole triangles, 255 */
        uint32_t k = n > 255u ? 255u : n;
        put_cmd(&tmpl.draw, tmpl.draw_at, (k - 1u) << 24 | first);
        first += k; n -= k;
    }
    vb_mx = 0; vb_out = 0;
}

static VJob vj;                         /* the vertex state as vjob.h takes it */
static const uint8_t *fz, *fr;
static void vertex_state(void) {
    vj.flags = (job.flags & RUN_SCALED ? VJ_SCALED : 0) | (job.flags & RUN_FLAT ? VJ_FLAT : 0);
    if (st_alphas) { vj.flags |= VJ_FOG_Z; fz = table(job.fz_ea); }
    else if ((job.flags & RUN_FOGMODE) && st_fog) { vj.flags |= VJ_FOG_RHW; fr = table(job.fr_ea); }
}
static uint32_t *room(uint32_t n) {
    uint32_t *p;
    if (vb_n + n > RUN_VBATCH) draw();
    p = vb[vb_half] + vb_n * 8u;
    vb_n += n;
    return p;
}
static inline void emit(const uint32_t *w, uint32_t *o) {
    vj_vertex(&vj, o, w, fz, fr);
    if ((int32_t)w[3] > (int32_t)vb_mx && w[3] < 0x7f800000u) vb_mx = w[3];
    vb_out |= uv_out(w[6]) | uv_out(w[7]);
}
static void sink_tri(void *x, const uint32_t *w) {      /* thrash.c r_tri */
    float cr = vj_cross(w, w + 8, w + 16);
    uint32_t *o;
    (void)x;
    if (!vj_visible(&vj, cr) || vj_gpu_culled(&vj, cr)) return;
    o = room(3);
    emit(w, o); emit(w + 8, o + 8); emit(w + 16, o + 16);
}
static void sink_quad(void *x, const uint32_t *w) {     /* thrash.c r_quad */
    float c1 = vj_cross(w, w + 8, w + 16);
    int g1, g2;
    uint32_t *o;
    (void)x;
    if (!vj_visible(&vj, c1)) return;
    g1 = vj_gpu_culled(&vj, c1);
    g2 = vj_gpu_culled(&vj, vj_cross(w, w + 16, w + 24));
    if (g1 && g2) return;
    if (g1 || g2) {
        o = room(3);
        emit(w, o);
        if (g1) { emit(w + 16, o + 8); emit(w + 24, o + 16); }
        else { emit(w + 8, o + 8); emit(w + 16, o + 16); }
        return;
    }
    o = room(6);
    emit(w, o); emit(w + 8, o + 8); emit(w + 16, o + 16); emit(w + 24, o + 40);
    vj_copy8(o + 24, o); vj_copy8(o + 32, o + 16);
}

static inline void set_state(uint32_t blend, uint32_t tex, uint32_t fog) {
    if (blend == st_blend && tex == st_tex && fog == st_fog) return;
    draw();
    st_blend = blend; st_tex = tex;
    if (fog != st_fog) { if (!fog) st_alphas = 0; st_fog = fog; vertex_state(); }
}
static inline uint32_t handle_tex(uint32_t h) {         /* the driver's index in a texture block */
    uint32_t tex = h ? ld32(h + 60u) : 0;
    return tex > RUN_TEXTURES ? 0 : tex;
}

static uint32_t last_h, last_i;
static void sink_prim(void *x, const uint32_t *w, int n, uint32_t h, uint32_t blend) {
    if (h != last_h) { last_i = handle_tex(h); last_h = h; }
    set_state(blend, last_i, job.fogval);
    if (n == 3) sink_tri(x, w); else sink_quad(x, w);
}
static const PrSink sink = {0, sink_prim};
/* 0x46c310 clears flag 0x40 of a car triangle once its shine is drawn: the one thing a job writes there */
static void shine_done(uint32_t node, uint32_t w) {
    static uint8_t b[16] __attribute__((aligned(16)));
    uint32_t at = (node + 7u) & 15u;
    wait_on(1u << TAG);
    b[at] = (uint8_t)(w >> 24 & 0xbfu);
    mfc_put(b + at, job.mem_ea + node + 7u, 1, TAG, 0, 0);
}

static void run(void) {
    uint32_t gen = job.tex_gen, tex = 0;
    int odd = 0;
    memset(cache_at, 0, sizeof cache_at);               /* the guest has written since the last job */
    if (gen != tex_gen) { memset(tex_at, 0, sizeof tex_at); tex_gen = gen; }
    if (job.tmpl_ea != tmpl_ea || job.tmpl_gen != tmpl_gen) {
        mfc_get(&tmpl, job.tmpl_ea, sizeof tmpl, TAG, 0, 0);
        wait_on(1u << TAG);
        tmpl_ea = job.tmpl_ea; tmpl_gen = job.tmpl_gen;
    }
    cb_half = cb_n = cb_done = vb_half = vb_n = vb_done = vb_mx = vb_out = failed = ticks = 0;
    memset(&sent, 0xff, sizeof sent);
    vj.ox = job.ox; vj.oy = job.oy; vj.sc = job.sc; vj.bias = job.bias; vj.cull = job.cull; vj.fz0 = job.fz0;
    st_blend = st_tex = 0; st_fog = ~0u; st_alphas = (job.flags & RUN_ALPHAS) != 0;
    put(RUN_NOP);                                       /* the gate (cb_out closes it until the end) */
    last_h = ~0u;
    if (job.kind == RUN_CARS) { ticks = pr_car_run(&job.clip, &sink, job.node, job.n, &tex, &odd); wait_on(1u << TAG); }
    else ticks = pr_track_run(&job.clip, &sink, job.node, job.n, &tex);
    draw();
    put(RUN_RETURN);
    cb_out();
    /* everything of the run in memory, then the gate opens (a run out of room: an empty segment) */
    wait_on(1u << TAG_OUT);
    if (failed) {
        first_word[0] = RUN_RETURN;
    } else first_word[0] = RUN_NOP;
    mfc_putf(first_word, job.cmd_ea, 4, TAG_OUT, 0, 0);
    wait_on(1u << TAG_OUT);
}

static int take(uint64_t ea) {                          /* vjob_spu.c */
    for (;;) {
        spu_writech(SPU_WrEventMask, MFC_LLR_LOST_EVENT);
        for (;;) {
            if (spu_readchcnt(SPU_RdEventStat)) spu_writech(SPU_WrEventAck, spu_readch(SPU_RdEventStat));
            mfc_getllar(&ctl, ea, 0, 0);
            mfc_read_atomic_status();
            if (ctl.quit) { spu_writech(SPU_WrEventMask, 0); return -1; }
            if (ctl.next != ctl.head) {
                uint32_t n = ctl.next;
                ctl.next = n + 1;
                mfc_putllc(&ctl, ea, 0, 0);
                if (mfc_read_atomic_status() & MFC_PUTLLC_STATUS) continue;
                spu_writech(SPU_WrEventMask, 0);
                if (spu_readchcnt(SPU_RdEventStat)) spu_writech(SPU_WrEventAck, spu_readch(SPU_RdEventStat));
                return (int)(n & 0x7fffffffu);
            }
            spu_writech(SPU_WrEventAck, spu_readch(SPU_RdEventStat));
        }
    }
}

int main(uint64_t ea, uint64_t index, uint64_t a2, uint64_t a3) {
    (void)index; (void)a2; (void)a3;
    for (;;) {
        int n = take(ea);
        if (n < 0) break;
        mfc_get(&job, ctl.jobs_ea + (uint64_t)((uint32_t)n % RUN_JOBS) * sizeof(RunJob), sizeof(RunJob), TAG, 0, 0);
        wait_on(1u << TAG);
        /* the PPU left the gate's jump in the segment's first word: kept as it is until the end */
        mfc_get(first_word, job.cmd_ea, 16, TAG, 0, 0);
        wait_on(1u << TAG);
        first_word[1] = first_word[0] & 0x1fffffffu;
        run();
        do {
            mfc_getllar(&ctl, ea, 0, 0);
            mfc_read_atomic_status();
            ctl.finished++;
            ctl.failed += failed;
            ctl.ticks += ticks;
            mfc_putllc(&ctl, ea, 0, 0);
        } while (mfc_read_atomic_status() & MFC_PUTLLC_STATUS);
    }
    spu_thread_exit(0);
    return 0;
}
