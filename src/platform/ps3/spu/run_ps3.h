/* Polygon runs on the SPUs: what the PPU (src/platform/ps3/spu_run.c) and the SPU program (run_spu.c)
 * share. A job is one run of 0x46afa0's track quads or 0x46c310's car triangles. The SPU walks the guest's list itself, reads records,
 * texture records and vertices by DMA, and writes the run's vertices (into the vertex ring) and its RSX
 * commands (into a segment the command buffer calls).
 *
 * The segment's first word is a jump to itself until everything else is written; then it becomes a NOP.
 * The RSX waits there, the PPU never does, except where the game is about to reuse what a job reads
 * (the frame allocator's reset 0x510a00, the flip).
 *
 * RSX commands are not encoded by hand: the PPU has the library write each kind once into a template
 * (RunTmpl, RunTex) and the SPU copies the words, filling in the scale factor and the draw's range. */
#ifndef RUN_PS3_H
#define RUN_PS3_H

#include <stdint.h>
#include "polyrun.h"

#define RUN_JOBS 256u
#define RUN_THREADS 6u
#define RUN_TEXTURES 4096u              /* the driver's texture table (thrash.c MAX_TEX) */
#define RUN_VMAX 36u                    /* vertices a quad at most: two triangles, each clipped to six at most */
#define RUN_CWORDS 64u                  /* command words a polygon at most (every state changed, one draw) */
#define RUN_CAR_VMAX 36u                /* a car triangle: two passes, each clipped to six triangles at most */
#define RUN_CAR_CWORDS 128u
enum { RUN_POLYS, RUN_CARS };           /* RunJob.kind: 0x46afa0's track quads, 0x46c310's car triangles */
#define RUN_VBATCH 1020u                /* vertices a draw at most (a multiple of 6; local store) */
#define RUN_NOP 0x00000000u
#define RUN_RETURN 0x00020000u
#define RUN_JUMP 0x20000000u            /* | offset */
#define RUN_CALL 0x00000002u            /* | offset */

enum { RUN_SCALED = 1, RUN_FLAT = 2, RUN_ALPHAS = 4, RUN_FOGMODE = 8, RUN_WRAP = 16 };

typedef struct RunCtl {                 /* one lock line, as VJCtl */
    uint32_t head, next, finished, quit;
    uint64_t jobs_ea;
    uint32_t failed;                    /* jobs that ran out of room (their picture is incomplete) */
    uint32_t ticks;                     /* guest calls the finished jobs stand for (deterministic mode's clock) */
    uint8_t pad[128 - 32];
} __attribute__((aligned(128))) RunCtl;

typedef struct RunJob {
    uint64_t mem_ea;                    /* the guest arena */
    uint64_t vert_ea, cmd_ea;           /* room for the vertices, the command segment */
    uint64_t tmpl_ea, tex_ea;           /* RunTmpl, RunTex[] by the driver's texture index */
    uint64_t fz_ea, fr_ea;              /* fog tables */
    uint32_t node, n;                   /* first record, how many */
    uint32_t vert_first, vert_max;      /* the room's first vertex in the ring, its size in vertices */
    uint32_t cmd_max;                   /* the segment's size in words */
    uint32_t tmpl_gen, tex_gen, tgen;   /* bumped when the templates, a texture, a fog table change */
    uint32_t flags, cull, fz0, fogval;  /* fogval: the run's fog state, 0 or 1 */
    float ox, oy, sc, bias;
    PrClip clip;
    uint32_t kind;
    uint8_t pad[256 - 152];
} __attribute__((aligned(128))) RunJob;

typedef struct RunCmd { uint32_t n; uint32_t w[31]; } RunCmd;           /* 128 bytes */
typedef struct RunTmpl {
    RunCmd blend[2];                    /* blend function 0 / 1, with the light pass's depth state */
    RunCmd fog[2];                      /* the fog switch */
    RunCmd scale;                       /* the scale constant; scale_at: the factor's word */
    RunCmd draw;                        /* vertex cache, begin, one batch, end; draw_at: the batch's word */
    uint32_t scale_at, draw_at, pad[30];
} __attribute__((aligned(128))) RunTmpl;
typedef struct RunTex { RunCmd wrap, clamp; } __attribute__((aligned(128))) RunTex;     /* entry 0: no texture */

typedef char run_job_size[sizeof(RunJob) == 256 ? 1 : -1];
typedef char run_ctl_size[sizeof(RunCtl) == 128 ? 1 : -1];

#endif
