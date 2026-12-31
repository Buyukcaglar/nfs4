/* Widescreen for the 3D views (the Modern Patch leaves High Stakes at 4:3).
 *
 * The game has one focal length for both axes, (view width / 2) / tan(field of view / 2), so on a
 * wide screen it would cut the top and bottom off. Scaling it by K = (4/3) / (screen shape) keeps
 * the height of the 4:3 picture and shows more at the sides ("Hor+"); split-screen views keep their
 * own height the same way, since their width is the screen's.
 *
 * These are hooks on three of the game's routines, through the NATIVE table (tools/lifter/emit.py):
 * two widen the angle they are given and then decline the call, so that the lifted body does the
 * work; the third corrects what the lifted body leaves. On a 4:3 screen, and in the menus (640x480),
 * K is 1 and nothing changes. */
#include <math.h>
#include <string.h>
#include "x86.h"
#include "game_addrs.h"

#define DEG (3.14159265358979323846 / 180.0)

static double wide_k(void) {
    uint32_t w = x86_ld32_(x86_mem, MODE_W), h = x86_ld32_(x86_mem, MODE_H);
    if (!w || !h || w > 16384 || h > 16384 || 3 * w <= 4 * h) return 1.0;
    return 4.0 * h / (3.0 * w);
}
/* half a field of view, in degrees, widened for this screen */
static double widen(double half) {
    double k = wide_k();
    if (k >= 1.0 || !(half > 0.0) || half >= 89.0) return half;
    return atan(tan(half * DEG) / k) / DEG;
}
static float ldf(uint32_t a) { uint32_t v = x86_ld32_(x86_mem, a); float f; memcpy(&f, &v, 4); return f; }
static void stf(uint32_t a, float f) { uint32_t v; memcpy(&v, &f, 4); x86_st32_(x86_mem, a, v); }

/* 0x453f10, the float projection: stack arguments x, y, width, height, half the horizontal field of
 * view in degrees (0: focal length = half the width), half the vertical one, mirrored */
int native_00453f10(Cpu *c) {
    uint32_t a = c->r[4] + 20u;
    float half = ldf(a);
    double wide = widen(half);
    if (wide != (double)half) stf(a, (float)wide);
    return 0;
}

/* 0x560490, the integer view frustum used for culling: eax half the horizontal field of view in
 * whole degrees, edx the vertical one. Rounded up, so that nothing at the edge is dropped. */
int native_00560490(Cpu *c) {
    int32_t half = (int32_t)c->r[0];
    double wide = widen(half);
    if (wide != (double)half) c->r[0] = (uint32_t)ceil(wide);
    return 0;
}

/* 0x539f80, a race camera's view: a camera with a zoom of its own sets the focal length itself,
 * from the view width */
void nfs4_00539f80_lifted(Cpu *c);
int native_00539f80(Cpu *c) {
    uint32_t view = c->r[0], idx = x86_ld32_(x86_mem, view + 4u), cam;
    double k = wide_k();
    int own = x86_ld32_(x86_mem, view) != 1;    /* 1: the mirror, which takes no camera zoom */
    if (k >= 1.0 || !own) return 0;
    nfs4_00539f80_lifted(c);
    cam = x86_ld32_(x86_mem, 0x661958u + 4u * idx);
    if (!cam) cam = x86_ld32_(x86_mem, 0x661950u + 4u * idx);
    if (cam && (x86_ld32_(x86_mem, cam + 0x54u) & 0x7fffffffu)) stf(0x5b0950u, (float)(ldf(0x5b0950u) * k));
    return 1;
}

/* the width of a 4:3 screen as high as this one (HUD_W), or the screen's own if it is narrower;
 * called with each new display mode */
void wide_mode_set(uint32_t w, uint32_t h) {
    uint32_t hud = 3 * w > 4 * h ? (4 * h + 1) / 3 : w;
    x86_st32_(x86_mem, HUD_W, hud);
}

/* 0x4d0550, HUD layout: 5 layouts of 16 panels, each with top, left, bottom, right as fractions of
 * the screen (hud<n>.pos) and then in pixels. The lifted body lays them out on a 4:3 screen HUD_W
 * wide; each panel then goes to the side of the real screen it belongs to, the middle ones to the
 * middle. */
void nfs4_004d0550_lifted(Cpu *c);
int native_004d0550(Cpu *c) {
    uint32_t w = x86_ld32_(x86_mem, MODE_W), hud = x86_ld32_(x86_mem, HUD_W), i, l;
    if (hud >= w) return 0;
    nfs4_004d0550_lifted(c);
    for (l = 0; l < 5; l++)
        for (i = 0; i < 16; i++) {
            uint32_t p = 0x7cb0bcu + 160u * i + 32u * l;
            float mid = (ldf(p + 4u) + ldf(p + 12u)) / 2.0f;
            float shift = mid < 0.4f ? 0.0f : mid > 0.6f ? (float)(w - hud) : (float)((w - hud) / 2);
            stf(p + 0x14u, ldf(p + 0x14u) + shift);
            stf(p + 0x1cu, ldf(p + 0x1cu) + shift);
        }
    return 1;
}

/* 0x4d09b0, the starting lights: always in the middle of a 640-wide screen. Drawn at HUD size, with
 * the picture moved to the middle of the real one. */
void thrash_shift_x(float dx);
void nfs4_004d09b0_lifted(Cpu *c);
int native_004d09b0(Cpu *c) {
    uint32_t w = x86_ld32_(x86_mem, MODE_W), hud = x86_ld32_(x86_mem, HUD_W);
    if (hud >= w) return 0;
    thrash_shift_x((float)((w - hud) / 2));
    nfs4_004d09b0_lifted(c);
    thrash_shift_x(-(float)((w - hud) / 2));
    return 1;
}

/* 0x487810, the resolution list, built from the driver's modes each time it is needed: the TV shapes
 * instead where the port offers them (thrash.c) */
void thrash_shapes_list(void);
void nfs4_00487810_lifted(Cpu *c);
int native_00487810(Cpu *c) {
    nfs4_00487810_lifted(c);
    thrash_shapes_list();
    return 1;
}

/* The game's default graphics settings have its Wide Screen option on, black bands above and below the
 * road. Where a 4:3 screen can be chosen (elsewhere the race is wide and the option forced off) new
 * settings start with it off; the player can still turn it on. */
extern int thrash_screen_shapes;
void nfs4_004c2440_lifted(Cpu *c);
int native_004c2440(Cpu *c) {
    nfs4_004c2440_lifted(c);
    if (thrash_screen_shapes) ST32(CFG_LETTERBOX, 0);
    return 1;
}
