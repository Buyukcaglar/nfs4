/* Windows calls NFS4 (nfs4.exe, Modern Patch v0.1.0) makes beyond the ones NFS3 did. None of these
 * devices exists here: no CD audio (MCI), no system mixer, no DirectDraw (the renderer is native), no
 * other programs to start. Each call fails the way Windows does on a machine without the device, and
 * the game then goes its own way around it. */
#include <string.h>
#include <sys/stat.h>

#include "rt.h"

#define API(name) static void n_##name(Cpu *c)
#define FIXED(name, nargs, value) static void n_##name(Cpu *c) { API_TRACE(#name " -> %x", (unsigned)(value)); RET(nargs, value); }

/* sound devices */
FIXED(mixerGetNumDevs, 0, 0)
FIXED(mixerGetLineInfoA, 3, 2) FIXED(mixerGetLineControlsA, 3, 2)          /* MMSYSERR_BADDEVICEID */
FIXED(mixerGetControlDetailsA, 3, 2) FIXED(mixerSetControlDetails, 3, 2)
API(mciSendStringA) {
    API_TRACE("mciSendStringA(%s)", ARG(0) ? gstr(ARG(0)) : "");
    if (ARG(1) && ARG(2)) ST8(ARG(1), 0);
    RET(4, 263);                                        /* MCIERR_INVALID_DEVICE_NAME: no CD player */
}

/* DirectDraw: hardware detection only */
FIXED(DirectDrawCreate, 3, 0x80004005u)
FIXED(DirectDrawEnumerateA, 2, 0)                       /* DD_OK, the callback never called: no adapters */

/* other programs, other instances */
API(CreateProcessA) {
    rt_log("CreateProcessA(%s, %s): not available", ARG(0) ? gstr(ARG(0)) : "", ARG(1) ? gstr(ARG(1)) : "");
    rt_last_error(2);
    RET(10, 0);
}
API(WinExec) { rt_log("WinExec(%s): not available", gstr(ARG(0))); RET(2, 2); }
API(GetExitCodeProcess) { if (ARG(1)) ST32(ARG(1), 0); RET(2, 1); }
API(OpenMutexA) { API_TRACE("OpenMutexA(%s) -> none", ARG(2) ? gstr(ARG(2)) : ""); rt_last_error(2); RET(3, 0); }
API(GetStartupInfoA) { uint32_t p = ARG(0); memset(X86_PTR(p), 0, 68); ST32(p, 68); RET(1, 0); }
API(RaiseException) {
    rt_fatal(c, "RaiseException(code %08x, flags %x, from %08x)", ARG(0), ARG(1), LD32(ESP));
}

/* drives: one fixed disk, C: */
FIXED(GetLogicalDrives, 0, 4)
API(GetDriveTypeA) { const char *p = gstr(ARG(0)); RET(1, !p || p[0] == 'C' || p[0] == 'c' || p[0] == '\\' ? 3 : 1); }
API(GetLogicalDriveStringsA) {
    uint32_t n = ARG(0), p = ARG(1);
    if (n < 5) RET(2, 5);
    memcpy(X86_PTR(p), "C:\\\0", 5);
    RET(2, 4);
}

/* memory: fixed blocks, so the handle is the address */
API(GlobalAlloc) { uint32_t n = ARG(1); RET(2, galloc(n ? n : 1)); }
API(GlobalFree) { if (ARG(0)) gfree(ARG(0)); RET(1, 0); }

API(Sleep) {
    uint32_t ms = ARG(0);
    if (ms) { rt_fixclock_sleep(ms); rt_sleep(c, ms); }
    else rt_yield(c);
    RET(1, 0);
}

/* files */
void rt_file_time(uint32_t h, uint64_t *t);              /* win_kernel.c */
API(GetFileTime) {
    uint64_t t = 0;
    int i;
    if (!handle_get(ARG(0), H_FILE)) { rt_last_error(6); RET(4, 0); }
    rt_file_time(ARG(0), &t);
    for (i = 1; i < 4; i++) if (ARG(i)) { ST32(ARG(i), (uint32_t)t); ST32(ARG(i) + 4, (uint32_t)(t >> 32)); }
    RET(4, 1);
}
API(CompareFileTime) {
    uint64_t a = LD32(ARG(0)) | (uint64_t)LD32(ARG(0) + 4) << 32, b = LD32(ARG(1)) | (uint64_t)LD32(ARG(1) + 4) << 32;
    RET(2, a < b ? 0xFFFFFFFFu : a > b ? 1u : 0u);
}
/* settings the port fixes or keeps elsewhere: accepted, not written into the game folder */
API(WritePrivateProfileStringA) {
    rt_log("ini: [%s] %s = %s not written", ARG(0) ? gstr(ARG(0)) : "", ARG(1) ? gstr(ARG(1)) : "", ARG(2) ? gstr(ARG(2)) : "");
    RET(4, 1);
}
FIXED(RegSetValueExA, 6, 5)
FIXED(GetFileVersionInfoSizeA, 2, 0) FIXED(GetFileVersionInfoA, 4, 0) FIXED(VerQueryValueA, 4, 0)
FIXED(LoadCursorA, 2, 0x410) FIXED(UnregisterClassA, 2, 1)

const HleEntry hle_nfs4[] = {
#define N(dll, n) {dll, #n, n_##n}
    N("WINMM", mixerGetNumDevs), N("WINMM", mixerGetLineInfoA), N("WINMM", mixerGetLineControlsA),
    N("WINMM", mixerGetControlDetailsA), N("WINMM", mixerSetControlDetails), N("WINMM", mciSendStringA),
    N("DDRAW", DirectDrawCreate), N("DDRAW", DirectDrawEnumerateA),
    N("KERNEL32", CreateProcessA), N("KERNEL32", WinExec), N("KERNEL32", GetExitCodeProcess), N("KERNEL32", OpenMutexA),
    N("KERNEL32", GetStartupInfoA), N("KERNEL32", RaiseException), N("KERNEL32", GetLogicalDrives),
    N("KERNEL32", GetDriveTypeA), N("KERNEL32", GetLogicalDriveStringsA), N("KERNEL32", GlobalAlloc),
    N("KERNEL32", GlobalFree), N("KERNEL32", Sleep), N("KERNEL32", GetFileTime), N("KERNEL32", CompareFileTime),
    N("KERNEL32", WritePrivateProfileStringA),
    N("ADVAPI32", RegSetValueExA), N("VERSION", GetFileVersionInfoSizeA), N("VERSION", GetFileVersionInfoA),
    N("VERSION", VerQueryValueA), N("USER32", LoadCursorA), N("USER32", UnregisterClassA),
    {NULL, NULL, NULL}
};
