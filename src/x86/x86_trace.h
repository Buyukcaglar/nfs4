/* Force-included into all lifted code: every guest function entry records itself for crash
 * reports and is a scheduling point for guest threads (runtime/sched.c). Required, not optional.
 * The common case is inline: one store into the trace ring and one test. Every 64th entry, or
 * every entry while a debug aid needs them (profiler, NFS4_WATCH), goes to x86_enter_slow. */
#ifndef X86_TRACE_H
#define X86_TRACE_H
struct Cpu;
#define X86_TRACE_N 64u
extern unsigned int x86_trace_ring[X86_TRACE_N];
extern unsigned int x86_trace_pos;
extern volatile int x86_enter_all;
void x86_enter_slow(struct Cpu *c, unsigned int addr);
void x86_trace_enter(struct Cpu *c, unsigned int addr);   /* the same, as a function (natives) */
#ifdef __PPU__
/* PS3: the game's frame allocator starts over (0x510a00): the SPUs' polygon runs have to be done reading. The
 * address is a constant at each entry, so only that one function has the call. */
extern int ps3_run_on;
void ps3_run_sync(void);
#define X86_ENTER_HOOK(a) do { if (__builtin_constant_p(a) && (a) == 0x510a00u && ps3_run_on) ps3_run_sync(); } while (0)
#elif !defined(__vita__)
/* PC: one tick's input is about to go out (0x4df880): an H-shifter's shifts (dinput.c, #6); a turn about the
 * z axis is made into a matrix (0x546d10): the cockpit's steering wheel is one of them (dinput.c, #7) */
void rt_input_tick(void);
void rt_wheel_turn(struct Cpu *c);
#define X86_ENTER_HOOK(a) do {                                                             \
        if (__builtin_constant_p(a) && (a) == 0x4df880u) rt_input_tick();                  \
        if (__builtin_constant_p(a) && (a) == 0x546d10u) rt_wheel_turn(c);                 \
    } while (0)
#else
#define X86_ENTER_HOOK(a) ((void)0)
#endif
#define X86_ENTER(a) do {                                                                  \
        unsigned int p_ = ++x86_trace_pos;                                                 \
        x86_trace_ring[p_ & (X86_TRACE_N - 1u)] = (a);                                     \
        X86_ENTER_HOOK(a);                                                                 \
        if (__builtin_expect(x86_enter_all | !(p_ & 63u), 0)) x86_enter_slow(c, (a));      \
    } while (0)
#endif
