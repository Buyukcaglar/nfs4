/* Test autopilot for unattended benchmark races (key script code 0x206, keyq.h): drives the player's
 * car along the road, so a benchmark race goes round the track with the field instead of into the
 * first fence. Same inputs every time; it only reads guest memory, and touches nothing but the pad.
 *
 * What it reads is described in game_addrs.h: the player's car and the road nodes.
 * Steering right (stick +x) turns the heading atan2(forward.x, forward.z) up. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "x86.h"
#include "autopilot.h"
#include "game_addrs.h"
#include "plat.h"
#include "rt.h"

#define AP_CARS 8u                      /* cars in a race, at most */

/* Test aid for finding a record's fields: NFS4_PEEK=ptr,size (hex) appends the record that the pointer
 * at ptr names to peek.bin ten times a second, each time after a 4-byte time in ms, and all guest
 * memory to mem.bin once, with the race 10 s old. */
static void peek(void) {
    static int on = -1;
    static uint32_t ptr, size, last, t0;
    static FILE *f;
    uint32_t now, rec;
    if (on < 0) {
        const char *e = getenv("NFS4_PEEK");
        on = e && sscanf(e, "%x,%x", &ptr, &size) == 2 && (f = fopen("peek.bin", "wb")) != NULL;
    }
    if (!on || !rt_race_display) return;
    now = plat_ticks_ms();
    if (now - last < 100u) return;
    last = now;
    rec = LD32(ptr);
    if (rec < 0x10000u) return;
    fwrite(&now, 4, 1, f);
    fwrite(X86_PTR(rec), 1, size, f);
    fflush(f);
    if (!t0) t0 = now;
    if (t0 != 1 && now - t0 > 10000u) {
        FILE *m = fopen("mem.bin", "wb");
        t0 = 1;
        if (m) { fwrite(x86_mem, 1, g_arena_size, m); fclose(m); }
    }
}

int autopilot_carlog_on;
uint32_t autopilot_hitch_ms;
void autopilot_carlog(void) {
    static uint32_t last;
    uint32_t road, n, now, i;
    char line[512];
    int k = 0;
    if (x86_mem) peek();
    if (!autopilot_carlog_on || !x86_mem) return;
    now = plat_ticks_ms();
    if (autopilot_hitch_ms && rt_race_display) {
        static uint32_t race_t0, next;
        if (!race_t0) { race_t0 = now; next = now + 20000u; }
        if ((int32_t)(now - next) >= 0) {
            rt_log("cars: holding this frame %u ms (USER/carlog)", (unsigned)autopilot_hitch_ms);
            plat_sleep_ms(autopilot_hitch_ms);
            next = plat_ticks_ms() + 20000u;
            last = 0;                   /* the cars right after it */
            now = plat_ticks_ms();
        }
    }
    if (now - last < 500u) return;
    last = now;
    road = LD32(AP_ROAD);
    n = LD32(AP_NODES);
    if (road < 0x10000u || n < 16u || n > 20000u) return;
    for (i = 0; i < AP_CARS && k < (int)sizeof line - 64; i++) {
        uint32_t c = LD32(CARS_ALL + 4u * i), node, a, b;
        double cx, cz, rx, rz, len, side, fx, fz, head, v;
        if (c < 0x10000u) break;
        node = LD32(c + CAR_NODE);
        if (node >= n) { k += snprintf(line + k, sizeof line - (size_t)k, " | -"); continue; }
        a = road + node * AP_NODE_SIZE;
        b = road + ((node + 1u) % n) * AP_NODE_SIZE;
        rx = (double)LDF32(b) - LDF32(a); rz = (double)LDF32(b + 8) - LDF32(a + 8);
        len = sqrt(rx * rx + rz * rz);
        if (len < 1e-6) len = 1e-6;
        cx = (double)LDF32(c + CAR_POS) - LDF32(a); cz = (double)LDF32(c + CAR_POS + 8) - LDF32(a + 8);
        side = (cx * rz - cz * rx) / len;                       /* + right of the centre line */
        fx = LDF32(c + CAR_FWD); fz = LDF32(c + CAR_FWD + 8);
        head = (atan2(fx, fz) - atan2(rx, rz)) * 180.0 / M_PI;
        while (head > 180.0) head -= 360.0;
        while (head < -180.0) head += 360.0;
        v = sqrt((double)LDF32(c + CAR_VEL) * LDF32(c + CAR_VEL) + (double)LDF32(c + CAR_VEL + 8) * LDF32(c + CAR_VEL + 8));
        k += snprintf(line + k, sizeof line - (size_t)k, " | %u %+.1f %+.0f %.0f", (unsigned)node, side, head, v);
    }
    rt_log("cars %.1f s (node, metres right of centre, heading vs road in degrees, m/s):%s", now / 1000.0, line);
}

int autopilot_drive(InputPad *pad) {
    uint32_t car, road, n, node, k, t;
    double cx, cz, fx, fz, vx, vz, v, dx, dz, err, steer;
    if (!x86_mem || (car = LD32(CARS_HUMAN)) < 0x10000u) return 0;
    road = LD32(AP_ROAD);
    n = LD32(AP_NODES);
    node = LD32(car + CAR_NODE);
    if (road < 0x10000u || n < 16u || n > 20000u || node >= n) return 0;   /* not racing */
    cx = LDF32(car + CAR_POS);
    cz = LDF32(car + CAR_POS + 8);
    fx = LDF32(car + CAR_FWD);
    fz = LDF32(car + CAR_FWD + 8);
    vx = LDF32(car + CAR_VEL);
    vz = LDF32(car + CAR_VEL + 8);
    if (!(fx * fx + fz * fz > 0.25) || !(fabs(cx) < 1e6) || !(fabs(cz) < 1e6)) return 0;
    v = sqrt(vx * vx + vz * vz);
    /* aim at a node further ahead the faster the car goes (nodes are about 4-5 m apart) */
    k = 3u + (uint32_t)(v * 0.3);
    if (k > 24u) k = 24u;
    t = road + ((node + k) % n) * AP_NODE_SIZE;
    dx = LDF32(t) - cx;
    dz = LDF32(t + 8) - cz;
    err = atan2(dx, dz) - atan2(fx, fz);
    while (err > M_PI) err -= 2 * M_PI;
    while (err < -M_PI) err += 2 * M_PI;
    steer = err * 3.0;
    if (steer > 1.0) steer = 1.0;
    if (steer < -1.0) steer = -1.0;
    pad->connected = 1;
    pad->lx = (int16_t)(steer * 32767.0);
    /* full gas, but brake into sharp bends at speed */
    if (fabs(err) > 0.45 && v > 22.0) {
        pad->l2 = 255; pad->buttons |= 1u << PAD_L2;
    } else {
        pad->r2 = 255; pad->buttons |= 1u << PAD_R2;
    }
    return 1;
}
