/* PC reference build entry point.
 * Usage: nfs4 [--trace-api] [--prof] [--user DIR] <game directory>
 *   --user DIR   keep the game's saves, settings and log in DIR (default: USER beside this program)
 * The game directory may be left out once one has worked: it is remembered in gamefolder.txt in USER.
 * Without one, the program's own folder or the one above it is used when it holds the game.
 * The game directory holds the game with the Modern Patch v0.1.0 (nfs4.exe, data, savedata).
 * Exit codes: 1 no usable game directory, 3 a fatal error in the game (see the log). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include "thrash_vjob.h"
#include "plat.h"
#include "rt.h"
#include "winui.h"

extern const X86Module nfs4_module;
void thrash_register(void);
void eacsnd_register(void);

/* NFS4_STALL_DUMP=s (debug aid): from a host thread, log the recent guest functions every s seconds,
 * which shows where the game sits when its own threads are stuck in a loop */
static int stall_dump(void *arg) {
    int s = atoi((const char *)arg);
    for (;;) { SDL_Delay((uint32_t)s * 1000u); rt_log("stall dump:"); rt_dump(NULL); rt_sched_dump(); }
    return 0;
}

/* the game folder: nfs4.exe (the Modern Patch's, read as data), data and savedata */
static int game_dir_ok(const char *root) {
    static const char *const need[] = {"nfs4.exe", "data", "savedata"};
    char p[1200];
    size_t i;
    for (i = 0; i < sizeof need / sizeof need[0]; i++) {
        snprintf(p, sizeof p, "%s/%s", root, need[i]);
        if (plat_is_dir(p) < 0) return 0;
    }
    return 1;
}

/* the last game folder that worked, so that the program can be started with a double-click (#11) */
static void folder_file(char *out, size_t size) {
    char *base = g_user_root[0] ? NULL : SDL_GetBasePath();
    if (g_user_root[0]) snprintf(out, size, "%s/gamefolder.txt", g_user_root);
    else snprintf(out, size, "%sUSER/gamefolder.txt", base ? base : "./");
    SDL_free(base);
}
static const char *folder_recall(void) {
    static char dir[1024];
    char name[1200];
    FILE *f;
    folder_file(name, sizeof name);
    if (!(f = fopen(name, "r"))) return NULL;
    if (!fgets(dir, sizeof dir, f)) dir[0] = 0;
    fclose(f);
    dir[strcspn(dir, "\r\n")] = 0;
    return dir[0] ? dir : NULL;
}
static void folder_remember(const char *root) {
    char name[1200], full[1024];
    const char *was = folder_recall();
    FILE *f;
    if (!_fullpath(full, root, sizeof full) || (was && !strcmp(was, full))) return;
    folder_file(name, sizeof name);
    if (!(f = fopen(name, "w"))) return;
    fprintf(f, "%s\n", full);
    fclose(f);
}

/* With no folder given or remembered: the folder this program is in, or the one above it, when it
 * holds the game with the Modern Patch's nfs4.exe (as NFS3's #21): the release's folder unpacked into
 * the game folder starts with a double-click. */
static const char *folder_near(void) {
    static char dir[1100];
    static const char *const up[] = {"", ".."};
    char *base = SDL_GetBasePath(), exe[1200];
    size_t i;
    if (!base) return NULL;
    for (i = 0; i < 2; i++) {
        snprintf(dir, sizeof dir, "%s%s", base, up[i]);
        if (!i && dir[0] && (dir[strlen(dir) - 1] == '/' || dir[strlen(dir) - 1] == '\\')) dir[strlen(dir) - 1] = 0;
        snprintf(exe, sizeof exe, "%s/nfs4.exe", dir);
        if (game_dir_ok(dir) && rt_guest_exe_check(exe) == 0) { SDL_free(base); return dir; }
    }
    SDL_free(base);
    return NULL;
}

/* --fullscreen / --windowed, with one or two dashes or a slash, any case: 1, 0; -1 = another option */
static int window_option(const char *a) {
    while (*a == '-' || *a == '/') a++;
    if (!SDL_strcasecmp(a, "fullscreen") || !SDL_strcasecmp(a, "full-screen")) return 1;
    if (!SDL_strcasecmp(a, "windowed") || !SDL_strcasecmp(a, "window")) return 0;
    return -1;
}

int main(int argc, char **argv) {
    extern int gfx_fullscreen;                         /* gfx_gl.c */
    const char *root = NULL, *ignored[8];
    int i, nignored = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--trace-api")) g_log_api = 1;
        else if (!strcmp(argv[i], "--prof")) rt_prof_start();
        else if (!strcmp(argv[i], "--user") && i + 1 < argc) snprintf(g_user_root, sizeof g_user_root, "%s", argv[++i]);
        else if ((argv[i][0] == '-' || argv[i][0] == '/') && window_option(argv[i]) >= 0) gfx_fullscreen = window_option(argv[i]);
        /* The game folder. An option this program does not have (a launcher may add its own) is not one, nor is a
         * word after a folder that is right: taken for the folder, it stopped the start (#3). */
        else if (argv[i][0] == '-' || (root && game_dir_ok(root) && !game_dir_ok(argv[i]))) { if (nignored < 8) ignored[nignored++] = argv[i]; }
        else root = argv[i];
    }
    if (!root) root = folder_recall();
    if (!root || !game_dir_ok(root)) { const char *n = folder_near(); if (n) root = n; }
    if (getenv("NFS4_TIME")) rt_prof_timers(getenv("NFS4_TIME"));
    {                                                  /* natives decline (native.c) */
        extern int native_off; extern uint32_t native_off_list[16];
        const char *e = getenv("NFS4_NATIVE_OFF");
        if (getenv("NFS4_BENCH_FRAMES")) rt_bench_frames = (uint32_t)atoi(getenv("NFS4_BENCH_FRAMES"));   /* core.c: records after N race frames */
        if (getenv("NFS4_FIXCLOCK")) { rt_fixclock = 1; if (atoi(getenv("NFS4_FIXCLOCK")) >= 10) rt_fixclock_fps = atoi(getenv("NFS4_FIXCLOCK")); }   /* frame-locked game clock (core.c); a number: its frame rate */
        { extern int thrash_worker_on; if (getenv("NFS4_WORKER")) thrash_worker_on = atoi(getenv("NFS4_WORKER")) != 0; }   /* driver worker (thrash.c) */
        if (getenv("NFS4_PAR_SOUND")) rt_par_sound = atoi(getenv("NFS4_PAR_SOUND")) != 0;   /* sound mixer beside the game thread (sched.c) */
        if (getenv("NFS4_VJOB") && atoi(getenv("NFS4_VJOB"))) thrash_vjob = &thrash_vjob_cpu;   /* vertex jobs, run at once (testing the PS3's SPU path) */
        int i = 0;
        if (e && !strcmp(e, "1")) native_off = 1;
        else while (e && *e && i < 16) { char *end; native_off_list[i++] = (uint32_t)strtoul(e, &end, 16); e = *end ? end + 1 : end; }
    }
    { void native_natlog_start(void); native_natlog_start(); }    /* NFS4_NATLOG (native.c) */
    { extern int autopilot_carlog_on; extern uint32_t autopilot_hitch_ms; const char *e = getenv("NFS4_CARLOG"); if (e) { autopilot_carlog_on = 1; if (atoi(e) >= 100) autopilot_hitch_ms = (uint32_t)atoi(e); } }   /* autopilot.h, debug aid; a number: the long frame */
    if (getenv("NFS4_DET")) rt_det_start();        /* deterministic mode (core.c) */   /* exact timers (hex addresses) */
    if (root && game_dir_ok(root)) {                 /* the right nfs4.exe: another one crashes at once */
        char exe[1200];
        snprintf(exe, sizeof exe, "%s/nfs4.exe", root);
        if (rt_guest_exe_check(exe) > 0) {
            const char *msg = "The nfs4.exe in this folder is not the one of the Modern Patch v0.1.0: this port runs "
                              "only that one. It is probably the original game's or another patch's.\n\n"
                              "Apply the Modern Patch v0.1.0 to this folder (or pick a folder that has it) and start "
                              "again. See README.txt.";
            fprintf(stderr, "%s\n", msg);
            winui_error(msg);
            return 1;
        }
    }
    if (!root || !game_dir_ok(root)) {
        const char *msg = !root
            ? "Start this program once with your game folder as its argument:\n\n  nfs4.exe \"C:\\Games\\NFS High Stakes\"\n\n"
              "or drag the folder onto nfs4.exe. It is remembered: after that a double-click is enough.\n\n"
              "The folder holds Need for Speed: High Stakes with the Modern Patch v0.1.0 "
              "(nfs4.exe, data, savedata). See README.txt."
            : "The game folder does not hold Need for Speed: High Stakes with the Modern Patch v0.1.0 "
              "(nfs4.exe, data and savedata were not all found). See README.txt.";
        fprintf(stderr, "%s\n", msg);
        winui_error(msg);
        return 1;
    }
    if (!g_user_root[0]) {                             /* USER beside the program, with the log in it */
        char *base = SDL_GetBasePath();
        char log[1100];
        snprintf(g_user_root, sizeof g_user_root, "%sUSER", base ? base : "./");
        SDL_free(base);
        plat_mkdir(g_user_root);
        snprintf(log, sizeof log, "%s/nfs4.log", g_user_root);
        rt_log_open(log);
    }
    plat_mkdir(g_user_root);
    for (i = 0; i < nignored; i++) rt_log("command line: \"%s\" is not an option of this program: ignored", ignored[i]);
    folder_remember(root);
    /* the window takes the exe's icon (resource 1, CMakeLists.txt) when the build has one */
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    {   /* test aid: the PS3's Screen Size option, 16:9 or 4:3 */
        extern int thrash_screen_shapes;
        thrash_screen_shapes = getenv("NFS4_TEST_SHAPES") != NULL;
    }
    if (getenv("NFS4_STALL_DUMP")) SDL_CreateThread(stall_dump, "stall", (void *)getenv("NFS4_STALL_DUMP"));
    thrash_register();
    eacsnd_register();
    rt_start(&nfs4_module, root);
    return 0;
}
