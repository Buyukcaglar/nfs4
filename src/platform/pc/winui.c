/* The host window's Windows parts (winui.h). The design and much of the code are those of the owner's Civ64 port
 * (claude/port/platform/win32/host_win32.c, MIT): the title bar, the system menu, the About box and the message
 * boxes are dark when the system's app mode is dark (AppsUseLightTheme 0) and light otherwise, and a change of
 * the setting applies at once. The title bar is DWM's documented attribute; the menus use uxtheme's undocumented
 * ordinals, only from Windows 10 1903 on and only when all are there, else they stay light.
 * NFS4_THEME=dark or light overrides the system's setting (tests). */
#include "winui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>

#define CAPTION "Need for Speed: High Stakes"

#if !defined(_WIN32)
void winui_attach(SDL_Window *win) { (void)win; }
int winui_fullscreen_asked(void) { return 0; }
void winui_error(const char *text) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, CAPTION, text, NULL); }
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <SDL2/SDL_syswm.h>

#include "version.h"

#define WIDE2(s) L##s
#define WIDE(s) WIDE2(s)
#define ABOUT_URL L"https://github.com/Buyukcaglar/nfs4"

/* system menu commands: below 0xF000, the low four bits are Windows' own */
#define SC_FULL 0x0110
#define SC_ABOUT 0x0120

#define IDC_ICON_ 201
#define IDC_LINK 202
#define IDC_TEXT 203
#define RES_ICON 1
#define RES_NOTICES 3

#define DARK_BG RGB(32, 32, 32)
#define DARK_FIELD RGB(43, 43, 43)
#define DARK_TEXT RGB(255, 255, 255)
#define DARK_LINK RGB(96, 205, 255)

/* ---- the theme -------------------------------------------------------------------------- */
typedef int(WINAPI *ModeFn)(int);
typedef BOOL(WINAPI *WindowFn)(HWND, BOOL);
typedef void(WINAPI *VoidFn)(void);
static ModeFn ux_mode;          /* 135 SetPreferredAppMode */
static WindowFn ux_window;      /* 133 AllowDarkModeForWindow */
static VoidFn ux_refresh;       /* 104 RefreshImmersiveColorPolicyState */
static VoidFn ux_flush;         /* 136 FlushMenuThemes */
static DWORD os_build;

static FARPROC proc(HMODULE m, const char *name) { return m ? GetProcAddress(m, name) : NULL; }

static void theme_load(void) {
    typedef LONG(WINAPI *VersionFn)(OSVERSIONINFOW *);
    static int tried;
    OSVERSIONINFOW v;
    VersionFn fn;
    HMODULE ux;
    if (tried) return;
    tried = 1;
    fn = (VersionFn)(void *)proc(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    memset(&v, 0, sizeof v);
    v.dwOSVersionInfoSize = sizeof v;
    if (fn && fn(&v) == 0 && v.dwMajorVersion >= 10) os_build = v.dwBuildNumber;
    if (os_build < 18362 || !(ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32))) return;
    ux_mode = (ModeFn)(void *)proc(ux, MAKEINTRESOURCEA(135));
    ux_window = (WindowFn)(void *)proc(ux, MAKEINTRESOURCEA(133));
    ux_refresh = (VoidFn)(void *)proc(ux, MAKEINTRESOURCEA(104));
    ux_flush = (VoidFn)(void *)proc(ux, MAKEINTRESOURCEA(136));
    if (!ux_mode || !ux_window || !ux_refresh || !ux_flush) { ux_mode = NULL; ux_window = NULL; ux_refresh = ux_flush = NULL; }
}

static int theme_dark(void) {
    const char *e = getenv("NFS4_THEME");
    DWORD v = 1, n = sizeof v;
    if (e && !strcmp(e, "dark")) return 1;
    if (e && !strcmp(e, "light")) return 0;
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &n) == ERROR_SUCCESS && v == 0;
}

/* whether a WM_SETTINGCHANGE reports a change of the colours */
static int theme_changed(LPARAM l) {
    return l && CompareStringOrdinal((LPCWCH)l, -1, L"ImmersiveColorSet", -1, TRUE) == CSTR_EQUAL;
}

static void theme_window(HWND h, int dark) {
    BOOL on = dark != 0;
    theme_load();
    if (ux_window) ux_window(h, on);
    if (os_build >= 17763) DwmSetWindowAttribute(h, os_build >= 18985 ? 20 : 19, &on, sizeof on);
}

/* the menus' colours, for the whole program */
static void theme_menus(int dark) {
    theme_load();
    if (!ux_mode) return;
    ux_mode(dark ? 2 : 3);                      /* ForceDark, ForceLight */
    ux_refresh();
    ux_flush();
}

/* ---- the boxes -------------------------------------------------------------------------- */
typedef struct Box {
    const wchar_t *text;        /* the scrolling text (About) */
    int dark;
    HBRUSH bg, field;
} Box;

static void box_theme(HWND dlg, Box *b) {
    HWND c = GetDlgItem(dlg, IDC_TEXT);
    b->dark = theme_dark();
    theme_window(dlg, b->dark);
    if (c) {                                    /* its scroll bar */
        if (ux_window) ux_window(c, b->dark);
        SetWindowTheme(c, b->dark ? L"DarkMode_Explorer" : NULL, NULL);
        SendMessageW(c, WM_THEMECHANGED, 0, 0);
    }
    RedrawWindow(dlg, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

/* OK, owner-drawn: Windows has no dark push button of its own for this */
static void box_button(const DRAWITEMSTRUCT *di, const Box *b) {
    RECT r = di->rcItem;
    wchar_t text[32] = L"";
    int pressed = (di->itemState & ODS_SELECTED) != 0, focus = (di->itemState & ODS_FOCUS) != 0;
    HFONT font = (HFONT)SendMessageW(di->hwndItem, WM_GETFONT, 0, 0);
    HGDIOBJ old = font ? SelectObject(di->hDC, font) : NULL;
    GetWindowTextW(di->hwndItem, text, (int)(sizeof text / sizeof text[0]));
    if (b->dark) {
        HBRUSH face = CreateSolidBrush(pressed ? RGB(45, 45, 45) : RGB(60, 60, 60));
        HBRUSH edge = CreateSolidBrush(focus ? DARK_LINK : RGB(100, 100, 100));
        FillRect(di->hDC, &r, face);
        FrameRect(di->hDC, &r, edge);
        DeleteObject(face);
        DeleteObject(edge);
        SetTextColor(di->hDC, DARK_TEXT);
    } else {
        HTHEME th = OpenThemeData(di->hwndItem, L"BUTTON");
        FillRect(di->hDC, &r, GetSysColorBrush(COLOR_BTNFACE));
        if (th) {
            DrawThemeBackground(th, di->hDC, BP_PUSHBUTTON, pressed ? PBS_PRESSED : PBS_DEFAULTED, &r, NULL);
            CloseThemeData(th);
        } else DrawFrameControl(di->hDC, &r, DFC_BUTTON, DFCS_BUTTONPUSH | (pressed ? DFCS_PUSHED : 0));
        SetTextColor(di->hDC, GetSysColor(COLOR_BTNTEXT));
        if (focus && !(di->itemState & ODS_NOFOCUSRECT)) {
            RECT f = r;
            InflateRect(&f, -3, -3);
            DrawFocusRect(di->hDC, &f);
        }
    }
    SetBkMode(di->hDC, TRANSPARENT);
    DrawTextW(di->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (old) SelectObject(di->hDC, old);
}

static INT_PTR CALLBACK box_proc(HWND dlg, UINT msg, WPARAM w, LPARAM l) {
    Box *b = (Box *)GetWindowLongPtrW(dlg, GWLP_USERDATA);
    HWND link = GetDlgItem(dlg, IDC_LINK);
    if (msg == WM_INITDIALOG) {
        HICON icon;
        b = (Box *)l;
        SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)b);
        icon = b->text ? (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(RES_ICON), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED)
                       : LoadIconW(NULL, (LPCWSTR)IDI_ERROR);
        if (icon) SendDlgItemMessageW(dlg, IDC_ICON_, STM_SETICON, (WPARAM)icon, 0);
        if (b->text) {
            HWND c = GetDlgItem(dlg, IDC_TEXT);  /* a flat edge: the dialog's 3-D one is bright in dark colours */
            SetWindowLongPtrW(c, GWL_EXSTYLE, GetWindowLongPtrW(c, GWL_EXSTYLE) & ~(LONG_PTR)WS_EX_CLIENTEDGE);
            SetWindowPos(c, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            SetWindowTextW(c, b->text);
        }
        b->bg = CreateSolidBrush(DARK_BG);
        b->field = CreateSolidBrush(DARK_FIELD);
        box_theme(dlg, b);
        SetFocus(GetDlgItem(dlg, IDOK));
        return FALSE;                           /* the focus is set */
    }
    if (!b) return FALSE;
    switch (msg) {
    case WM_DESTROY:
        DeleteObject(b->bg);
        DeleteObject(b->field);
        b->bg = b->field = NULL;
        b->dark = 0;
        break;
    case WM_SETTINGCHANGE:
        if (theme_changed(l)) box_theme(dlg, b);
        break;
    case WM_DRAWITEM:
        if (w == IDOK) { box_button((const DRAWITEMSTRUCT *)l, b); return TRUE; }
        break;
    case WM_CTLCOLORDLG:
        if (b->dark) return (INT_PTR)b->bg;
        break;
    case WM_CTLCOLORSTATIC:                     /* the labels, the icon and the read-only text */
        if (link && (HWND)l == link) {
            SetTextColor((HDC)w, b->dark ? DARK_LINK : RGB(0, 0, 204));
            SetBkMode((HDC)w, TRANSPARENT);
            return (INT_PTR)(b->dark ? b->bg : GetSysColorBrush(COLOR_BTNFACE));
        }
        if (b->dark) {
            int field = (HWND)l == GetDlgItem(dlg, IDC_TEXT);
            SetTextColor((HDC)w, DARK_TEXT);
            SetBkColor((HDC)w, field ? DARK_FIELD : DARK_BG);
            return (INT_PTR)(field ? b->field : b->bg);
        }
        break;
    case WM_SETCURSOR:
        if (link && (HWND)w == link) {
            SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND));
            SetWindowLongPtrW(dlg, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }
        break;
    case WM_COMMAND:
        if (LOWORD(w) == IDC_LINK && HIWORD(w) == STN_CLICKED) {
            ShellExecuteW(dlg, L"open", ABOUT_URL, NULL, NULL, SW_SHOWNORMAL);
            return TRUE;
        }
        if (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL) { EndDialog(dlg, 1); return TRUE; }
        break;
    }
    return FALSE;
}

/* a dialog template in memory */
typedef struct Tmpl {
    _Alignas(4) WORD w[2048];
    size_t n;
} Tmpl;

static void t_word(Tmpl *t, unsigned v) { if (t->n < sizeof t->w / sizeof t->w[0]) t->w[t->n++] = (WORD)v; }
static void t_dword(Tmpl *t, DWORD v) { t_word(t, LOWORD(v)); t_word(t, HIWORD(v)); }
static void t_str(Tmpl *t, const wchar_t *s) { do t_word(t, *s); while (*s++); }
static void t_rect(Tmpl *t, int x, int y, int w, int h) {
    t_word(t, (unsigned)x); t_word(t, (unsigned)y); t_word(t, (unsigned)w); t_word(t, (unsigned)h);
}
static void t_open(Tmpl *t, int items, int w, int h, const wchar_t *title) {
    memset(t, 0, sizeof *t);
    t_dword(t, DS_MODALFRAME | DS_SETFONT | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    t_dword(t, 0);
    t_word(t, (unsigned)items);
    t_rect(t, 0, 0, w, h);
    t_word(t, 0);                               /* no menu, the dialog class */
    t_word(t, 0);
    t_str(t, title);
    t_word(t, 9);
    t_str(t, L"Segoe UI");
}
static void t_item(Tmpl *t, DWORD style, int x, int y, int w, int h, unsigned id, unsigned cls, const wchar_t *text) {
    if (t->n & 1) t_word(t, 0);                 /* items start on a DWORD */
    t_dword(t, style | WS_CHILD | WS_VISIBLE);
    t_dword(t, 0);
    t_rect(t, x, y, w, h);
    t_word(t, id);
    t_word(t, 0xFFFF);
    t_word(t, cls);                             /* 0x80 button, 0x81 edit, 0x82 static */
    t_str(t, text);
    t_word(t, 0);
}

static void box_run(const Tmpl *t, HWND owner, Box *b) {
    /* drawn sharp on a scaled screen: the program itself is not DPI aware */
    typedef HANDLE(WINAPI *DpiFn)(HANDLE);
    DpiFn dpi = (DpiFn)(void *)proc(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
    HANDLE was = dpi ? dpi((HANDLE)(LONG_PTR)-4) : NULL;     /* per monitor, version 2 */
    DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)t->w, owner, box_proc, (LPARAM)b);
    if (dpi && was) dpi(was);
}

static const wchar_t license_text[] =
    L"MIT License\r\n\r\n"
    L"Copyright (c) 2026 Onur BUYUKCAGLAR\r\n\r\n"
    L"Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated "
    L"documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation "
    L"the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and "
    L"to permit persons to whom the Software is furnished to do so, subject to the following conditions:\r\n\r\n"
    L"The above copyright notice and this permission notice shall be included in all copies or substantial portions of "
    L"the Software.\r\n\r\n"
    L"THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO "
    L"THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE "
    L"AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF "
    L"CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS "
    L"IN THE SOFTWARE.\r\n\r\n"
    L"The licence covers this port's own code. Need for Speed: High Stakes, its program and its data belong to "
    L"Electronic Arts, with whom this project is not affiliated; the game's data is not part of this software, which "
    L"needs a copy of the original game to run.\r\n\r\n\r\n";

/* the licence and, from the program's resources, THIRD_PARTY_NOTICES.md; the caller frees it */
static wchar_t *about_text(void) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(RES_NOTICES), (LPCWSTR)RT_RCDATA);
    HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    const char *s = g ? (const char *)LockResource(g) : NULL;
    int n = s ? (int)SizeofResource(NULL, r) : 0, m = 0, i;
    size_t k = sizeof license_text / sizeof license_text[0] - 1;
    wchar_t *raw = (wchar_t *)malloc(((size_t)n + 1) * sizeof *raw);
    wchar_t *out = (wchar_t *)malloc((k + 2 * (size_t)n + 1) * sizeof *out);
    if (!raw || !out) { free(raw); free(out); return NULL; }
    memcpy(out, license_text, k * sizeof *out);
    if (n) m = MultiByteToWideChar(CP_UTF8, 0, s, n, raw, n);
    for (i = 0; i < m; i++) {
        if (raw[i] == L'\r') continue;
        if (raw[i] == L'\n') out[k++] = L'\r';
        out[k++] = raw[i];
    }
    out[k] = 0;
    free(raw);
    return out;
}

/* modal on the window's thread: the picture stands still meanwhile, as while the window is moved */
static void about(HWND owner) {
    static Tmpl t;
    Box b;
    wchar_t *text = about_text();
    memset(&b, 0, sizeof b);
    b.text = text ? text : license_text;
    t_open(&t, 7, 260, 196, L"About " WIDE(CAPTION) L" v" WIDE(NFS4_VERSION));
    t_item(&t, SS_ICON, 10, 10, 21, 20, IDC_ICON_, 0x82, L"");
    t_item(&t, SS_LEFT, 42, 10, 208, 9, 0xFFFF, 0x82, L"Native port by Onur BUYUKCAGLAR");
    t_item(&t, SS_LEFT, 42, 21, 208, 9, 0xFFFF, 0x82, L"with Anthropic Claude AI assistance");
    t_item(&t, WS_TABSTOP | SS_LEFT | SS_NOTIFY, 42, 32, 208, 9, IDC_LINK, 0x82, ABOUT_URL);
    t_item(&t, SS_LEFT, 10, 48, 240, 9, 0xFFFF, 0x82, L"Licenses:");
    t_item(&t, WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 10, 59, 240, 108, IDC_TEXT, 0x81, L"");
    t_item(&t, WS_TABSTOP | BS_OWNERDRAW, 200, 174, 50, 15, IDOK, 0x80, L"OK");
    box_run(&t, owner, &b);
    free(text);
}

void winui_error(const char *text) {
    static Tmpl t;
    wchar_t w[1000];
    Box b;
    int lines = 1, col = 0, h;
    const char *p;
    memset(&b, 0, sizeof b);
    if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, w, (int)(sizeof w / sizeof w[0]))) return;
    for (p = text; *p; p++)                     /* about 56 letters fit a line; a word may wrap early */
        if (*p == '\n' || ++col >= 56) { lines++; col = 0; }
    h = lines * 9 + 4;
    if (h < 22) h = 22;
    theme_menus(theme_dark());
    t_open(&t, 3, 260, h + 38, WIDE(CAPTION));
    t_item(&t, SS_ICON, 10, 10, 21, 20, IDC_ICON_, 0x82, L"");
    t_item(&t, SS_LEFT | SS_NOPREFIX, 42, 10, 208, h, 0xFFFF, 0x82, w);
    t_item(&t, WS_TABSTOP | BS_OWNERDRAW, 200, h + 16, 50, 15, IDOK, 0x80, L"OK");
    box_run(&t, NULL, &b);
}

/* ---- the window ------------------------------------------------------------------------- */
static WNDPROC sdl_proc;
static int full_asked, about_open;

static LRESULT CALLBACK window_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_SYSCOMMAND && (w & 0xFFF0) == SC_FULL) { full_asked = 1; return 0; }
    if (msg == WM_SYSCOMMAND && (w & 0xFFF0) == SC_ABOUT) {
        if (!about_open) { about_open = 1; about(h); about_open = 0; }
        return 0;
    }
    if (msg == WM_SETTINGCHANGE && theme_changed(l)) {
        LRESULT r = CallWindowProcW(sdl_proc, h, msg, w, l);
        theme_menus(theme_dark());
        theme_window(h, theme_dark());
        return r;
    }
    return CallWindowProcW(sdl_proc, h, msg, w, l);
}

void winui_attach(SDL_Window *win) {
    SDL_SysWMinfo info;
    HWND h;
    HMENU m;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(win, &info) || info.subsystem != SDL_SYSWM_WINDOWS) return;
    h = info.info.win.window;
    theme_menus(theme_dark());
    theme_window(h, theme_dark());
    SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if ((m = GetSystemMenu(h, FALSE)) != NULL) {                 /* above Close */
        InsertMenuW(m, SC_CLOSE, MF_BYCOMMAND | MF_STRING, SC_FULL, L"&Full screen\tAlt+Enter");
        InsertMenuW(m, SC_CLOSE, MF_BYCOMMAND | MF_STRING, SC_ABOUT, L"&About\u2026");
        InsertMenuW(m, SC_CLOSE, MF_BYCOMMAND | MF_SEPARATOR, 0, NULL);
    }
    sdl_proc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)window_proc);
}

int winui_fullscreen_asked(void) {
    int r = full_asked;
    full_asked = 0;
    return r;
}
#endif
