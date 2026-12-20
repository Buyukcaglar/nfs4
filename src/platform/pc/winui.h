/* The Windows side of the program's window (winui.c): its colours follow the system's app theme (dark or light),
 * its system menu has Full screen and About, and its message boxes look the same. Nothing on other systems. */
#ifndef WINUI_H
#define WINUI_H

struct SDL_Window;

void winui_attach(struct SDL_Window *win);   /* on the window's own thread, once it is open */
int winui_fullscreen_asked(void);            /* 1 once after the system menu's Full screen */
void winui_error(const char *text);          /* an error box, before there is a window */

#endif
