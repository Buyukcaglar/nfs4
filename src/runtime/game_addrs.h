/* Addresses in the translated program (the Modern Patch v0.1.0 nfs4.exe) that the port reads or
 * writes by hand. 0: not found yet, and the feature that needs it stays off. None may be carried
 * over from another game's exe unchecked; ROADMAP.md says how each was found. */
#ifndef GAME_ADDRS_H
#define GAME_ADDRS_H

/* the race's cars and road (autopilot.c, the rumble effects in dinput.c). A car's record: position at
 * CAR_POS, velocity at CAR_VEL (x, y, z, float, metres), forward vector at CAR_FWD, its road node at
 * CAR_NODE. The road is AP_NODES records of AP_NODE_SIZE bytes, a float position first. Found from
 * snapshots of the record during a race (NFS4_PEEK) and a search of memory for the car's position. */
#define CARS_HUMAN 0x661ac8u            /* pointers to the players' cars */
#define CARS_ALL 0x661a88u              /* pointers to all cars in the race */
#define CAR_POS 0x08u
#define CAR_VEL 0x14u
#define CAR_FWD 0x4cu
#define CAR_NODE 0xf8u
#define AP_ROAD 0x64f1a4u               /* pointer to the road nodes */
#define AP_NODES 0x65a9d0u              /* number of road nodes: a lap */
#define AP_NODE_SIZE 84u
#define GA_SCREEN_BITS 0x8539acu        /* bits a pixel of the mode as the game takes it: 32, though the race runs 16-bit */
/* the front end's pointer (dinput.c): box left, top, right, bottom; position */
#define PTR_BOX 0x689500u              /* from 0x46d630, which moves the pointer inside its box */
#define PTR_X 0x689510u
#define PTR_Y 0x689514u
/* the panel over the replay after a race (Race Summary): 0x51ec70 lets the mouse alone work its (-) / (+) button.
 * PANEL_SLIDE: 0 shown, -74 hidden, in between on its way; the button negates it, or makes 0 into -1. */
#define PANEL_SLIDE 0x853b6cu
#define PANEL_BLOCKED 0x853b24u        /* not 0: another menu is open */
#define PANEL_MODE 0x7c4be4u           /* 2: the replay after a race */
#define PANEL_READY 0x853b74u          /* 0: no input taken */
/* the Controllers screen's remap prompt (dinput.c): 0x477620 reads the joysticks through 0x46dda0, whose
 * frame holds one of these return addresses REMAP_RET_OFF above the arguments of GetDeviceState */
#define REMAP_RET_A 0x477650u
#define REMAP_RET_B 0x4776d3u
#define REMAP_RET_OFF 0x38u
/* the control bindings, copied by 0x4e04d0: BIND_N words for one player, or 2 x BIND_N in split screen
 * (flag 1); a button is 2 | number << 8 | joystick << 28 */
#define BIND_SPLIT 0x7c4becu
#define BIND_N 19
#define BIND_TAB 0x7c4724u
#define BIND_TAB_SPLIT 0x7c4770u
/* the wait for every joystick button's release before the Controllers screen opens: 0x479b20's read */
#define RELEASE_RET 0x479b5du
/* One tick's input, about to be sent by 0x4df880 (dinput.c, an H-shifter): player 1's record is steering, gas,
 * brake and buttons, a byte each, filled by 0x4df090. The buttons' low four bits are one action's number, 0 for none:
 * SHIFT_UP and SHIFT_DOWN step the gear by one (0x4df460). 0x4df400 takes a number only after a tick with none. */
#define TICK_BUTTONS 0x81ac3bu
#define ACT_SHIFT_UP 3u
#define ACT_SHIFT_DOWN 4u
#define LOCAL_PLAYER 0x7c4d24u
#define MENU_IN_RACE 0x853b2cu         /* not 0, as PANEL_BLOCKED: the race stands still */
#define PLAYER_AUTO 0x7c4d84u          /* 1: automatic gearbox; one every PLAYER_SIZE bytes, by CAR_DRIVER */
#define PLAYER_SIZE 112u
#define CAR_DRIVER 0x1e8u
#define CAR_GEAR 0x453u                /* byte: 0 R, 1 N, 2 first ... */
#define CAR_SPECS 0x474u               /* pointer: +SPECS_GEARS their number, R and N too */
#define SPECS_GEARS 0x0cu
/* 0x4fe7a0 puts a car in 4th or higher back in 3rd while CAR_REV < SPECS_SLOW (an int) * CAR_RATIO */
#define SPECS_SLOW 0x178u
#define CAR_RATIO 0x4a0u
#define CAR_REV 0x43cu
/* The cockpit's steering wheel (_W, 0x4d23bd): it turns by -60 * CAR_STEER / 65536 of a whole turn, 42 degrees
 * each way at full lock (CAR_STEER 128); WHEEL_TURN_RET is where 0x546d10 returns to when it makes that turn */
#define CAR_STEER 0x464u
#define WHEEL_TURN_RET 0x4d23ceu
#define WHEEL_TURN_FULL (60.0f * 128.0f / 65536.0f)
/* the name edit (dinput.c, on-screen keyboard), opened by 0x4820f0, its keys in 0x482470 */
#define EDIT_OPEN 0x726c10u             /* byte: a front-end dialog is open */
#define EDIT_TYPE 0x726c14u             /* dword: its type, 3 = text edit */
#define EDIT_MAX 0x726d10u              /* dword: maximum length */
#define EDIT_TEXT 0x726d18u             /* the text */
/* the race resolution in the loaded settings (thrash.c) */
#define CFG_RES_IDX 0x7c3d20u           /* place in the resolution list, 0x487840 */
#define CFG_RES_W 0x7c3d24u             /* width and depth, from which 0x51a530 picks the mode again */
#define CFG_RES_BPP 0x7c3d28u
/* the resolution list 0x487810 builds: its length, its text ids (16-bit, RES_TEXT + n), its entries */
#define RES_COUNT 0x727524u
#define RES_IDS 0x7274f8u
#define RES_LIST 0x727528u
#define RES_TEXT 0x95au
#define CFG_LETTERBOX 0x7c3d5cu         /* Graphics: letterboxed race view, half the width high */
/* the display mode in use, a copy of the driver's 40-byte entry (0x51a710) */
#define MODE_W 0x8539a4u
#define MODE_H 0x8539a8u
/* the width HUD sizes are taken from: a word of the port's own, in the unused rest of the page
 * after .bss (patched reads in tools/lifter/analysis.py) */
#define HUD_W 0xa1eff0u
/* the C library's thread start (sched.c, names threads in the log): its parameter is a record with the
 * thread's function at +8, or at +12 with an argument at +16 (0x5465a0, 0x546680) */
#define CRT_THREAD_START 0x5464f0u

#endif
