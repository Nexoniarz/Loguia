/* Wayland when it was asked for and is there, X11 otherwise */
static int lg__window_open(const char *title, int width, int height) {
    memset(&lg__w, 0, sizeof lg__w);
#ifdef LOGUIA_WAYLAND
    if (lg__wl_open(title, width, height)) return 1;
#endif
#ifndef LOGUIA_NO_X11
    return lg__x_open(title, width, height);
#else
    (void)title; (void)width; (void)height;
    return 0;
#endif
}
static int lg__window_begin_frame(void) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return lg__wl_begin_frame();
#endif
#ifndef LOGUIA_NO_X11
    return lg__x_begin_frame();
#else
    return 0;
#endif
}
static void lg__window_end_frame(unsigned int background_rgba) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) { lg__wl_end_frame(background_rgba); return; }
#endif
#ifndef LOGUIA_NO_X11
    lg__x_end_frame(background_rgba);
#else
    (void)background_rgba;
#endif
}
static void lg__window_command(int command, int what) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return;
#endif
#ifndef LOGUIA_NO_X11
    lg__x_command(command, what);
#else
    (void)command; (void)what;
#endif
}
static void lg__window_place(int x, int y, int w, int h) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return;        /* Wayland clients cannot place their own windows */
#endif
#ifndef LOGUIA_NO_X11
    lg__x_place(x, y, w, h);
#else
    (void)x; (void)y; (void)w; (void)h;
#endif
}
static int lg__window_focus(void) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return 1;
#endif
#ifndef LOGUIA_NO_X11
    return lg__x.focused;
#else
    return 1;
#endif
}
static int lg__window_screen(int *w, int *h) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return 0;
#endif
#ifndef LOGUIA_NO_X11
    lg__x_screen_size(w, h);
    return 1;
#else
    (void)w; (void)h;
    return 0;
#endif
}
static void lg__window_get_picture(void) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) { lg__wl_get_picture(); return; }
#endif
#ifndef LOGUIA_NO_X11
    lg__x_get_picture();
#endif
}
static void lg__window_set_icon(const unsigned char *rgba, int w, int h) {
#ifdef LOGUIA_WAYLAND
    if (lg__wl.display) return;       /* Wayland takes the icon from the .desktop file */
#endif
#ifndef LOGUIA_NO_X11
    lg__x_set_icon(rgba, w, h);
#else
    (void)rgba; (void)w; (void)h;
#endif
}
static void lg__window_close(void) {
#ifdef LOGUIA_WAYLAND
    lg__wl_close();
#endif
#ifndef LOGUIA_NO_X11
    lg__x_close();
#endif
#ifdef LOGUIA_ATSPI
    lg_atspi_close();
#endif
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    lg_shutdown();
}
