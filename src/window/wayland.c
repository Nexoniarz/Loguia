/* ---------------------------------------------------------------- Wayland (Linux, BSD) */
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>

/* The messages Loguia uses from protocols that libwayland does not carry itself. A tool
   (wayland-scanner) normally writes these tables; the few that are needed are written out here.
   Only the first requests of each list are there: the ones up to the last that is used. */
static const struct wl_interface *lg__wl_no[4];
#define LG__WL_M(name, args) { name, args, lg__wl_no }
static const struct wl_message lg__xdg_wm_base_req[] = { LG__WL_M("destroy", ""), LG__WL_M("create_positioner", "n"), LG__WL_M("get_xdg_surface", "no"), LG__WL_M("pong", "u") };
static const struct wl_message lg__xdg_wm_base_ev[] = { LG__WL_M("ping", "u") };
static const struct wl_interface lg__xdg_wm_base_if = { "xdg_wm_base", 1, 4, lg__xdg_wm_base_req, 1, lg__xdg_wm_base_ev };
static const struct wl_message lg__xdg_surface_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_toplevel", "n"), LG__WL_M("get_popup", "n?oo"), LG__WL_M("set_window_geometry", "iiii"), LG__WL_M("ack_configure", "u") };
static const struct wl_message lg__xdg_surface_ev[] = { LG__WL_M("configure", "u") };
static const struct wl_interface lg__xdg_surface_if = { "xdg_surface", 1, 5, lg__xdg_surface_req, 1, lg__xdg_surface_ev };
static const struct wl_message lg__xdg_toplevel_req[] = { LG__WL_M("destroy", ""), LG__WL_M("set_parent", "?o"), LG__WL_M("set_title", "s"), LG__WL_M("set_app_id", "s"),
                                                           LG__WL_M("show_window_menu", "ouii"), LG__WL_M("move", "ou"), LG__WL_M("resize", "ouu"),
                                                           LG__WL_M("set_max_size", "ii"), LG__WL_M("set_min_size", "ii") };
static const struct wl_message lg__xdg_toplevel_ev[] = { LG__WL_M("configure", "iia"), LG__WL_M("close", "") };
static const struct wl_interface lg__xdg_toplevel_if = { "xdg_toplevel", 1, 9, lg__xdg_toplevel_req, 2, lg__xdg_toplevel_ev };
static const struct wl_message lg__deco_mgr_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_toplevel_decoration", "no") };
static const struct wl_interface lg__deco_mgr_if = { "zxdg_decoration_manager_v1", 1, 2, lg__deco_mgr_req, 0, 0 };
static const struct wl_message lg__deco_req[] = { LG__WL_M("destroy", ""), LG__WL_M("set_mode", "u") };
static const struct wl_message lg__deco_ev[] = { LG__WL_M("configure", "u") };
static const struct wl_interface lg__deco_if = { "zxdg_toplevel_decoration_v1", 1, 2, lg__deco_req, 1, lg__deco_ev };
static const struct wl_message lg__viewporter_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_viewport", "no") };
static const struct wl_interface lg__viewporter_if = { "wp_viewporter", 1, 2, lg__viewporter_req, 0, 0 };
static const struct wl_message lg__viewport_req[] = { LG__WL_M("destroy", ""), LG__WL_M("set_source", "ffff"), LG__WL_M("set_destination", "ii") };
static const struct wl_interface lg__viewport_if = { "wp_viewport", 1, 3, lg__viewport_req, 0, 0 };
static const struct wl_message lg__frac_mgr_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_fractional_scale", "no") };
static const struct wl_interface lg__frac_mgr_if = { "wp_fractional_scale_manager_v1", 1, 2, lg__frac_mgr_req, 0, 0 };
static const struct wl_message lg__frac_req[] = { LG__WL_M("destroy", "") };
static const struct wl_message lg__frac_ev[] = { LG__WL_M("preferred_scale", "u") };
static const struct wl_interface lg__frac_if = { "wp_fractional_scale_v1", 1, 1, lg__frac_req, 1, lg__frac_ev };
static const struct wl_message lg__shape_mgr_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_pointer", "no") };
static const struct wl_interface lg__shape_mgr_if = { "wp_cursor_shape_manager_v1", 1, 2, lg__shape_mgr_req, 0, 0 };
static const struct wl_message lg__shape_req[] = { LG__WL_M("destroy", ""), LG__WL_M("set_shape", "uu") };
static const struct wl_interface lg__shape_if = { "wp_cursor_shape_device_v1", 1, 2, lg__shape_req, 0, 0 };

/* input methods: the program tells where the caret is, the compositor tells what is being composed */
static const struct wl_message lg__ti_mgr_req[] = { LG__WL_M("destroy", ""), LG__WL_M("get_text_input", "no") };
static const struct wl_interface lg__ti_mgr_if = { "zwp_text_input_manager_v3", 1, 2, lg__ti_mgr_req, 0, 0 };
static const struct wl_message lg__ti_req[] = { LG__WL_M("destroy", ""), LG__WL_M("enable", ""), LG__WL_M("disable", ""),
    LG__WL_M("set_surrounding_text", "sii"), LG__WL_M("set_text_change_cause", "u"), LG__WL_M("set_content_type", "uu"),
    LG__WL_M("set_cursor_rectangle", "iiii"), LG__WL_M("commit", "") };
static const struct wl_message lg__ti_ev[] = { LG__WL_M("enter", "o"), LG__WL_M("leave", "o"), LG__WL_M("preedit_string", "?sii"),
    LG__WL_M("commit_string", "?s"), LG__WL_M("delete_surrounding_text", "uu"), LG__WL_M("done", "u") };
static const struct wl_interface lg__ti_if = { "zwp_text_input_v3", 1, 8, lg__ti_req, 6, lg__ti_ev };

typedef struct { struct wl_buffer *buf; unsigned char *data; size_t size; int w, h, busy; } lg__wl_buf;

static struct {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct wl_keyboard *keyboard;
    struct wl_surface *surface;
    struct wl_data_device_manager *data_mgr;
    struct wl_data_device *data_dev;
    struct wl_data_source *source;          /* set while the clipboard holds our text */
    struct wl_data_offer *offer, *fresh;    /* the clipboard of another program; the offer that was announced last */
    int offer_png, fresh_png;               /* they have a picture */
    struct wl_proxy *wm_base, *xdg_surface, *toplevel, *deco_mgr, *deco, *viewporter, *viewport, *frac_mgr, *frac, *shape_mgr, *shape;
    struct wl_proxy *ti_mgr, *ti;
    int ti_in, ti_on, ti_caret, ti_rect[4];
    char *ti_pre, *ti_commit;           /* what arrived since the last "done" */
    struct xkb_context *xkb;
    struct xkb_keymap *keymap;
    struct xkb_state *state;
    lg__wl_buf bufs[3];
    int lw, lh, want_w, want_h;             /* the window in the compositor's units; the size it asked for */
    int configured, out_scale, comp_version, offer_text, fresh_text, rate, delay;
    unsigned int serial, repeat_key;
    unsigned int press_serial;              /* the left button's last press: a drag out of the window starts with it */
    int dev_version;                        /* the data device's: 3 knows copy and move */
    /* drag and drop */
    char *fresh_types[16];                  /* the types of the offer announced last */
    int nfresh;
    struct wl_data_offer *dnd;              /* another program's drag over us */
    char *dnd_types[LOGUIA_DRAG_TYPES];     /* its types as Loguia's programs name them ... */
    char *dnd_mimes[LOGUIA_DRAG_TYPES];     /* ... and as it named them */
    int ndnd, dnd_due, dnd_self;            /* dnd_self: it is our own drag, come back */
    int dnd_dropped;                        /* let go just now: the "leave" that follows must not move the pointer away from where it went */
    unsigned int dnd_serial;
    struct wl_data_source *drag;            /* our drag, out over other programs */
    int drag_action;
    double repeat_at, last;
    struct wl_registry_listener registry_l;
    struct wl_seat_listener seat_l;
    struct wl_pointer_listener pointer_l;
    struct wl_keyboard_listener keyboard_l;
    struct wl_output_listener output_l;
    struct wl_buffer_listener buffer_l;
    struct wl_data_device_listener device_l;
    struct wl_data_offer_listener offer_l;
    struct wl_data_source_listener source_l;
} lg__wl;

static double lg__wl_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}
static unsigned int lg__wl_ver(struct wl_proxy *p) { return wl_proxy_get_version(p); }
static void lg__wl_resize(void) {
    int w = (int)((float)lg__wl.lw * lg__w.scale + 0.5f), h = (int)((float)lg__wl.lh * lg__w.scale + 0.5f);
    if (w != lg__w.w || h != lg__w.h || !lg__w.px) lg__w_size(w, h);
    lg__w.idle = 3;
}

/* --- input methods */
static char *lg__wl_copy(const char *t) {
    size_t n = t ? strlen(t) : 0;
    char *c = (char *)LOGUIA_MALLOC(n + 1);
    if (n) memcpy(c, t, n);
    c[n] = 0;
    return c;
}
static void lg__wl_ti_enter(void *d, struct wl_proxy *t, struct wl_surface *s) { (void)d; (void)t; (void)s; lg__wl.ti_in = 1; lg__wl.ti_on = 0; lg__w.idle = 3; }
static void lg__wl_ti_leave(void *d, struct wl_proxy *t, struct wl_surface *s) {
    (void)d; (void)s;
    if (lg__wl.ti_on) { wl_proxy_marshal_flags(t, 2, 0, 1, 0); wl_proxy_marshal_flags(t, 7, 0, 1, 0); }       /* disable, commit */
    lg__wl.ti_in = lg__wl.ti_on = 0;
    lg_input_compose(0, 0);
    lg__w.idle = 3;
}
static void lg__wl_ti_preedit(void *d, struct wl_proxy *t, const char *text, int32_t begin, int32_t end) {
    (void)d; (void)t; (void)end;
    LOGUIA_FREE(lg__wl.ti_pre);
    lg__wl.ti_pre = text ? lg__wl_copy(text) : 0;
    lg__wl.ti_caret = begin;
}
static void lg__wl_ti_commit(void *d, struct wl_proxy *t, const char *text) {
    (void)d; (void)t;
    LOGUIA_FREE(lg__wl.ti_commit);
    lg__wl.ti_commit = text ? lg__wl_copy(text) : 0;
}
static void lg__wl_ti_delete(void *d, struct wl_proxy *t, uint32_t before, uint32_t after) { (void)d; (void)t; (void)before; (void)after; }
static void lg__wl_ti_done(void *d, struct wl_proxy *t, uint32_t serial) {
    (void)d; (void)t; (void)serial;
    if (lg__wl.ti_commit) {             /* the finished text, typed as if from the keyboard */
        const char *p = lg__wl.ti_commit, *e = p + strlen(p);
        while (p < e) { unsigned int cp; p = lg__utf8(p, e, &cp); lg_input_char(cp); }
    }
    lg_input_compose(lg__wl.ti_pre, lg__wl.ti_pre ? lg__wl.ti_caret : 0);
    LOGUIA_FREE(lg__wl.ti_pre); LOGUIA_FREE(lg__wl.ti_commit);
    lg__wl.ti_pre = lg__wl.ti_commit = 0;
    lg__w.idle = 3;
}
static void (*lg__wl_ti_l[])(void) = { (void (*)(void))lg__wl_ti_enter, (void (*)(void))lg__wl_ti_leave, (void (*)(void))lg__wl_ti_preedit,
                                       (void (*)(void))lg__wl_ti_commit, (void (*)(void))lg__wl_ti_delete, (void (*)(void))lg__wl_ti_done };
/* turned on while a text field is being typed into, with the caret's place for the list of candidates */
static void lg__wl_ime(void) {
    float x = 0, y = 0, w = 0, h = 0;
    int on = lg__wl.ti && lg__wl.ti_in && lg_ime_rect(&x, &y, &w, &h), changed = 0, r[4];
    if (!lg__wl.ti) return;
    if (on != lg__wl.ti_on) {
        wl_proxy_marshal_flags(lg__wl.ti, on ? 1 : 2, 0, 1, 0);
        lg__wl.ti_on = on; changed = 1;
        lg__wl.ti_rect[2] = -1;
    }
    r[0] = (int)x; r[1] = (int)y; r[2] = (int)w + 1; r[3] = (int)h;
    if (on && memcmp(r, lg__wl.ti_rect, sizeof r) != 0) {
        wl_proxy_marshal_flags(lg__wl.ti, 6, 0, 1, 0, r[0], r[1], r[2], r[3]);
        memcpy(lg__wl.ti_rect, r, sizeof r);
        changed = 1;
    }
    if (changed) wl_proxy_marshal_flags(lg__wl.ti, 7, 0, 1, 0);
}

/* --- the window */
static void lg__wl_ping(void *d, struct wl_proxy *base, uint32_t serial) { (void)d; wl_proxy_marshal_flags(base, 3, 0, lg__wl_ver(base), 0, serial); }
static void lg__wl_surface_configure(void *d, struct wl_proxy *surface, uint32_t serial) {
    (void)d;
    wl_proxy_marshal_flags(surface, 4, 0, lg__wl_ver(surface), 0, serial);     /* ack_configure */
    if (lg__wl.want_w > 0 && lg__wl.want_h > 0) { lg__wl.lw = lg__wl.want_w; lg__wl.lh = lg__wl.want_h; }
    lg__wl.configured = 1;
    lg__wl_resize();
}
static void lg__wl_toplevel_configure(void *d, struct wl_proxy *top, int32_t w, int32_t h, struct wl_array *states) {
    (void)d; (void)top; (void)states;
    lg__wl.want_w = w; lg__wl.want_h = h;       /* 0 means: whatever size the program likes */
}
static void lg__wl_toplevel_close(void *d, struct wl_proxy *top) { (void)d; (void)top; lg__w.open = 0; lg__w.idle = 3; }
static void lg__wl_deco_configure(void *d, struct wl_proxy *deco, uint32_t mode) { (void)d; (void)deco; (void)mode; }
static void lg__wl_frac_scale(void *d, struct wl_proxy *frac, uint32_t scale) {       /* in 120ths: 150 is 125 % */
    (void)d; (void)frac;
    lg__w.scale = (float)scale / 120.0f;
    if (lg__w.scale < 0.5f) lg__w.scale = 1;
    if (lg__wl.configured) lg__wl_resize();
}
static void (*lg__wl_base_l[])(void) = { (void (*)(void))lg__wl_ping };
static void (*lg__wl_surface_l[])(void) = { (void (*)(void))lg__wl_surface_configure };
static void (*lg__wl_toplevel_l[])(void) = { (void (*)(void))lg__wl_toplevel_configure, (void (*)(void))lg__wl_toplevel_close };
static void (*lg__wl_deco_l[])(void) = { (void (*)(void))lg__wl_deco_configure };
static void (*lg__wl_frac_l[])(void) = { (void (*)(void))lg__wl_frac_scale };

/* --- the picture: shared memory that the compositor reads */
static void lg__wl_buffer_release(void *d, struct wl_buffer *b) { (void)b; ((lg__wl_buf *)d)->busy = 0; }
static void lg__wl_buffer_free(lg__wl_buf *b) {
    if (b->buf) wl_buffer_destroy(b->buf);
    if (b->data) munmap(b->data, b->size);
    memset(b, 0, sizeof *b);
}
static lg__wl_buf *lg__wl_buffer(int w, int h) {
    static unsigned int count;
    int i, fd;
    for (i = 0; i < 3; i++) {
        lg__wl_buf *b = &lg__wl.bufs[i];
        struct wl_shm_pool *pool;
        char name[64];
        if (b->busy) continue;                  /* the compositor is still showing it */
        if (b->buf && b->w == w && b->h == h) return b;
        lg__wl_buffer_free(b);
        b->size = (size_t)w * (size_t)h * 4;
        snprintf(name, sizeof name, "/loguia-%d-%u", (int)getpid(), count++);
        fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd < 0) return 0;
        shm_unlink(name);
        if (ftruncate(fd, (off_t)b->size) != 0) { close(fd); return 0; }
        b->data = (unsigned char *)mmap(0, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (b->data == MAP_FAILED) { b->data = 0; close(fd); return 0; }
        pool = wl_shm_create_pool(lg__wl.shm, fd, (int32_t)b->size);
        b->buf = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_XRGB8888);
        wl_shm_pool_destroy(pool);
        close(fd);
        wl_buffer_add_listener(b->buf, &lg__wl.buffer_l, b);
        b->w = w; b->h = h;
        return b;
    }
    return 0;
}

/* --- the mouse */
static void lg__wl_drag_out(void);         /* drag and drop: below, with the clipboard */
static void lg__wl_pointer_enter(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) {
    (void)d; (void)s;
    lg__wl.serial = serial;
    lg__w.idle = 3;
    lg_input_mouse_pos((float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
    /* a Wayland program has to say which cursor it wants; 1 is the ordinary arrow */
    if (!lg__wl.shape && lg__wl.shape_mgr) lg__wl.shape = wl_proxy_marshal_flags(lg__wl.shape_mgr, 1, &lg__shape_if, lg__wl_ver(lg__wl.shape_mgr), 0, (void *)0, p);
    if (lg__wl.shape) wl_proxy_marshal_flags(lg__wl.shape, 1, 0, lg__wl_ver(lg__wl.shape), 0, serial, 1u);
}
static void lg__wl_pointer_leave(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s) {
    (void)d; (void)p; (void)serial; (void)s;
    lg__w.idle = 3;
    if (lg_drag_types(0, 0) > 0) lg__wl_drag_out();
    lg_input_mouse_pos(-1000, -1000);
}
static void lg__wl_pointer_motion(void *d, struct wl_pointer *p, uint32_t time, wl_fixed_t x, wl_fixed_t y) {
    float fx = (float)wl_fixed_to_double(x), fy = (float)wl_fixed_to_double(y);
    (void)d; (void)p; (void)time;
    lg__w.idle = 3;
    lg_input_mouse_pos(fx, fy);
    /* a drag from here that leaves the window: other programs may take it now */
    if ((fx < 0 || fy < 0 || fx >= (float)lg__wl.lw || fy >= (float)lg__wl.lh) && lg_drag_types(0, 0) > 0) lg__wl_drag_out();
}
static void lg__wl_pointer_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t time, uint32_t button, uint32_t state) {
    (void)d; (void)p; (void)time;
    lg__wl.serial = serial;
    lg__w.idle = 3;
    if (button == 0x110 && state) lg__wl.press_serial = serial;          /* a drag out of the window would start with this press */
    if (button >= 0x110 && button <= 0x112) lg_input_mouse_button(button == 0x110 ? 0 : button == 0x111 ? 1 : 2, state != 0);    /* left, right, middle */
}
static void lg__wl_pointer_axis(void *d, struct wl_pointer *p, uint32_t time, uint32_t axis, wl_fixed_t value) {
    (void)d; (void)p; (void)time;
    lg__w.idle = 3;
    if (axis == 0) lg_input_scroll(0, (float)wl_fixed_to_double(value) / -15.0f);       /* one notch of a wheel is 15 */
}
static void lg__wl_pointer_frame(void *d, struct wl_pointer *p) { (void)d; (void)p; }
static void lg__wl_pointer_source(void *d, struct wl_pointer *p, uint32_t source) { (void)d; (void)p; (void)source; }
static void lg__wl_pointer_stop(void *d, struct wl_pointer *p, uint32_t time, uint32_t axis) { (void)d; (void)p; (void)time; (void)axis; }
static void lg__wl_pointer_discrete(void *d, struct wl_pointer *p, uint32_t axis, int32_t n) { (void)d; (void)p; (void)axis; (void)n; }

/* --- the keyboard */
static int lg__wl_key(xkb_keysym_t k) {
    switch (xkb_keysym_to_lower(k)) {
    case XKB_KEY_Left: return LG_KEY_LEFT;              case XKB_KEY_Right: return LG_KEY_RIGHT;
    case XKB_KEY_Up: return LG_KEY_UP;                  case XKB_KEY_Down: return LG_KEY_DOWN;
    case XKB_KEY_Home: return LG_KEY_HOME;              case XKB_KEY_End: return LG_KEY_END;
    case XKB_KEY_BackSpace: return LG_KEY_BACKSPACE;    case XKB_KEY_Delete: return LG_KEY_DELETE;
    case XKB_KEY_Return: case XKB_KEY_KP_Enter: return LG_KEY_ENTER;
    case XKB_KEY_Tab: case XKB_KEY_ISO_Left_Tab: return LG_KEY_TAB;
    case XKB_KEY_Escape: return LG_KEY_ESCAPE;          case XKB_KEY_space: return LG_KEY_SPACE;
    case XKB_KEY_Prior: return LG_KEY_PAGE_UP;          case XKB_KEY_Next: return LG_KEY_PAGE_DOWN;
    case XKB_KEY_a: return LG_KEY_A;                    case XKB_KEY_c: return LG_KEY_C;
    case XKB_KEY_v: return LG_KEY_V;                    case XKB_KEY_x: return LG_KEY_X;
    case XKB_KEY_z: return LG_KEY_Z;                    case XKB_KEY_y: return LG_KEY_Y;
    case XKB_KEY_n: return LG_KEY_N;                    case XKB_KEY_p: return LG_KEY_P;
    case XKB_KEY_comma: return LG_KEY_COMMA;
    case XKB_KEY_s: return LG_KEY_S;
    }
    return LG_KEY_NONE;
}
/* a key went down, or is held and repeats: the key itself, and the text it types */
static void lg__wl_press(unsigned int code) {
    char text[32];
    const char *p = text, *end;
    int n;
    if (!lg__wl.state) return;
    lg_input_key(lg__wl_key(xkb_state_key_get_one_sym(lg__wl.state, code)), 1);
    n = xkb_state_key_get_utf8(lg__wl.state, code, text, sizeof text);
    if (n < 0 || n >= (int)sizeof text) n = 0;
    for (end = text + n; p < end;) { unsigned int cp; p = lg__utf8(p, end, &cp); lg_input_char(cp); }
}
static void lg__wl_keymap(void *d, struct wl_keyboard *k, uint32_t format, int32_t fd, uint32_t size) {
    char *map;
    (void)d; (void)k;
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && (map = (char *)mmap(0, size, PROT_READ, MAP_PRIVATE, fd, 0)) != MAP_FAILED) {
        if (lg__wl.state) xkb_state_unref(lg__wl.state);
        if (lg__wl.keymap) xkb_keymap_unref(lg__wl.keymap);
        lg__wl.keymap = xkb_keymap_new_from_string(lg__wl.xkb, map, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
        lg__wl.state = lg__wl.keymap ? xkb_state_new(lg__wl.keymap) : 0;
        munmap(map, size);
    }
    close(fd);
}
static void lg__wl_key_enter(void *d, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s, struct wl_array *keys) {
    (void)d; (void)k; (void)s; (void)keys;
    lg__wl.serial = serial;
    lg__w.idle = 3;
#ifdef LOGUIA_ATSPI
    lg_atspi_window(0, 0, lg__w.scale, 1);      /* Wayland keeps where windows are to itself */
#endif
}
static void lg__wl_key_leave(void *d, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s) {
    (void)d; (void)k; (void)serial; (void)s;
    lg__wl.repeat_key = 0;
    lg__w.idle = 3;
    lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0);
#ifdef LOGUIA_ATSPI
    lg_atspi_window(0, 0, lg__w.scale, 0);
#endif
}
static void lg__wl_key_event(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t time, uint32_t key, uint32_t state) {
    unsigned int code = key + 8;        /* xkb counts keys from 8 */
    (void)d; (void)k; (void)time;
    lg__wl.serial = serial;
    lg__w.idle = 3;
    if (!lg__wl.state) return;
    if (state) {
        lg__wl_press(code);
        if (lg__wl.rate > 0 && xkb_keymap_key_repeats(lg__wl.keymap, code)) { lg__wl.repeat_key = code; lg__wl.repeat_at = lg__wl_now() + lg__wl.delay / 1000.0; }
    } else {
        lg_input_key(lg__wl_key(xkb_state_key_get_one_sym(lg__wl.state, code)), 0);
        if (lg__wl.repeat_key == code) lg__wl.repeat_key = 0;
    }
}
static void lg__wl_key_mods(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t down, uint32_t latched, uint32_t locked, uint32_t group) {
    (void)d; (void)k; (void)serial;
    if (!lg__wl.state) return;
    xkb_state_update_mask(lg__wl.state, down, latched, locked, 0, 0, group);
    /* Ctrl and Shift are read from here, not from their keys: this is also right for sticky keys and remapped ones */
    lg_input_key(LG_KEY_CTRL, xkb_state_mod_name_is_active(lg__wl.state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0);
    lg_input_key(LG_KEY_SHIFT, xkb_state_mod_name_is_active(lg__wl.state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0);
}
static void lg__wl_key_repeat(void *d, struct wl_keyboard *k, int32_t rate, int32_t delay) { (void)d; (void)k; lg__wl.rate = rate; lg__wl.delay = delay; }

static void lg__wl_seat_caps(void *d, struct wl_seat *seat, uint32_t caps) {
    (void)d;
    /* mice and keyboards come and go (a plug is pulled, the last one is switched off): each time there is a new object */
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !lg__wl.pointer) {
        lg__wl.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(lg__wl.pointer, &lg__wl.pointer_l, 0);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && lg__wl.pointer) {
        if (lg__wl.shape) wl_proxy_marshal_flags(lg__wl.shape, 0, 0, lg__wl_ver(lg__wl.shape), WL_MARSHAL_FLAG_DESTROY);
        wl_pointer_destroy(lg__wl.pointer);
        lg__wl.pointer = 0; lg__wl.shape = 0;
        lg_input_mouse_button(0, 0); lg_input_mouse_button(1, 0); lg_input_mouse_button(2, 0);
    }
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !lg__wl.keyboard) {
        lg__wl.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(lg__wl.keyboard, &lg__wl.keyboard_l, 0);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && lg__wl.keyboard) {
        wl_keyboard_destroy(lg__wl.keyboard);
        lg__wl.keyboard = 0; lg__wl.repeat_key = 0;
        lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0);
    }
    lg__w.idle = 3;
}
static void lg__wl_seat_name(void *d, struct wl_seat *seat, const char *name) { (void)d; (void)seat; (void)name; }

/* --- screens: only their scale matters, and only when the compositor cannot tell a finer one */
static void lg__wl_out_geometry(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sub, const char *make, const char *model, int32_t turn) {
    (void)d; (void)o; (void)x; (void)y; (void)pw; (void)ph; (void)sub; (void)make; (void)model; (void)turn;
}
static void lg__wl_out_mode(void *d, struct wl_output *o, uint32_t flags, int32_t w, int32_t h, int32_t refresh) { (void)d; (void)o; (void)flags; (void)w; (void)h; (void)refresh; }
static void lg__wl_out_done(void *d, struct wl_output *o) { (void)d; (void)o; }
static void lg__wl_out_scale(void *d, struct wl_output *o, int32_t scale) { (void)d; (void)o; if (scale > lg__wl.out_scale) lg__wl.out_scale = scale; }

/* --- the clipboard, and drag and drop: both come as offers from the data device */
static char *lg__wl_strdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = (char *)LOGUIA_MALLOC(n);
    if (p) memcpy(p, s, n);
    return p;
}
static void lg__wl_fresh_forget(void) { while (lg__wl.nfresh > 0) LOGUIA_FREE(lg__wl.fresh_types[--lg__wl.nfresh]); }
static void lg__wl_dnd_forget(void) {
    int i;
    for (i = 0; i < lg__wl.ndnd; i++) { LOGUIA_FREE(lg__wl.dnd_types[i]); LOGUIA_FREE(lg__wl.dnd_mimes[i]); }
    lg__wl.ndnd = 0;
    if (lg__wl.dnd) wl_data_offer_destroy(lg__wl.dnd);
    lg__wl.dnd = 0;
    lg__wl.dnd_due = lg__wl.dnd_self = 0;
}
static int lg__wl_is_text(const char *m) {
    return !strcmp(m, "text/plain;charset=utf-8") || !strcmp(m, "text/plain;charset=UTF-8") || !strcmp(m, "UTF8_STRING") ||
           !strcmp(m, "text/plain") || !strcmp(m, "STRING") || !strcmp(m, "TEXT");
}
static void lg__wl_offer_type(void *d, struct wl_data_offer *o, const char *mime) {
    (void)d;
    if (o != lg__wl.fresh) return;
    if (lg__wl.nfresh < 16) lg__wl.fresh_types[lg__wl.nfresh++] = lg__wl_strdup(mime);
    if (strcmp(mime, "text/plain;charset=utf-8") == 0) lg__wl.fresh_text = 1;
    else if (strcmp(mime, "text/plain") == 0 && !lg__wl.fresh_text) lg__wl.fresh_text = 2;
    if (strcmp(mime, "image/png") == 0) lg__wl.fresh_png = 1;
}
static void lg__wl_device_offer(void *d, struct wl_data_device *dev, struct wl_data_offer *o) {
    (void)d; (void)dev;
    lg__wl.fresh = o; lg__wl.fresh_text = 0; lg__wl.fresh_png = 0;
    lg__wl_fresh_forget();
    wl_data_offer_add_listener(o, &lg__wl.offer_l, 0);
}
static void lg__wl_offer_actions(void *d, struct wl_data_offer *o, uint32_t actions) { (void)d; (void)o; (void)actions; }
static void lg__wl_offer_action(void *d, struct wl_data_offer *o, uint32_t action) { (void)d; (void)o; (void)action; }

/* something is dragged in over the window */
static void lg__wl_device_enter(void *d, struct wl_data_device *dev, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *o) {
    const char *names[LOGUIA_DRAG_TYPES];
    int i, text = -1;
    (void)d; (void)dev; (void)s;
    lg__wl_dnd_forget();
    lg__w.idle = 3;
    lg_input_mouse_pos((float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
    if (!o) return;
    if (o == lg__wl.fresh) lg__wl.fresh = 0;
    lg__wl.dnd = o;
    lg__wl.dnd_serial = serial;
    lg__wl.dnd_due = 1;
    if (lg__wl.drag) {                  /* our own drag, back over us: our own targets take it */
        lg__wl.dnd_self = 1;
        lg__wl_fresh_forget();
        lg_drag_returned();
        return;
    }
    for (i = 0; i < lg__wl.nfresh && lg__wl.ndnd < LOGUIA_DRAG_TYPES; i++) {
        const char *m = lg__wl.fresh_types[i];
        if (!m) continue;
        if (lg__wl_is_text(m)) {        /* one text/plain, the UTF-8 one if there is one */
            if (text >= 0) {
                if (strstr(m, "utf-8") || strstr(m, "UTF-8") || !strcmp(m, "UTF8_STRING")) {
                    LOGUIA_FREE(lg__wl.dnd_mimes[text]);
                    lg__wl.dnd_mimes[text] = lg__wl_strdup(m);
                }
                continue;
            }
            text = lg__wl.ndnd;
            lg__wl.dnd_types[lg__wl.ndnd] = lg__wl_strdup("text/plain");
        } else lg__wl.dnd_types[lg__wl.ndnd] = lg__wl_strdup(m);
        lg__wl.dnd_mimes[lg__wl.ndnd] = lg__wl_strdup(m);
        names[lg__wl.ndnd] = lg__wl.dnd_types[lg__wl.ndnd];
        lg__wl.ndnd++;
    }
    lg__wl_fresh_forget();
    lg_input_drag_enter(names, lg__wl.ndnd);
}
static const char *lg__wl_dnd_mime(const char *type) {
    int i;
    for (i = 0; type && i < lg__wl.ndnd; i++) if (!strcmp(lg__wl.dnd_types[i], type)) return lg__wl.dnd_mimes[i];
    return 0;
}
/* after a frame: tell the other program whether it can be let go where the pointer is */
static void lg__wl_dnd_answer(void) {
    int action = 0;
    const char *want, *mime;
    if (!lg__wl.dnd || !lg__wl.dnd_due) return;
    lg__wl.dnd_due = 0;
    want = lg_drop_wanted(&action);
    if (lg__wl.dnd_self) mime = want ? "application/x-loguia-self" : 0;
    else mime = lg__wl_dnd_mime(want);
    wl_data_offer_accept(lg__wl.dnd, lg__wl.dnd_serial, mime);
    if (lg__wl.dev_version >= 3)
        wl_data_offer_set_actions(lg__wl.dnd, mime ? WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY | WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE : 0,
                                  !mime ? 0 : action == LG_DROP_MOVE ? WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE : WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
}
static void lg__wl_device_leave(void *d, struct wl_data_device *dev) {
    (void)d; (void)dev;
    if (lg__wl.dnd && !lg__wl.dnd_self) lg_input_drag_leave();
    lg__wl_dnd_forget();
    if (!lg__wl.dnd_dropped) lg_input_mouse_pos(-1000, -1000);
    lg__wl.dnd_dropped = 0;
    lg__w.idle = 3;
}
static void lg__wl_device_motion(void *d, struct wl_data_device *dev, uint32_t time, wl_fixed_t x, wl_fixed_t y) {
    (void)d; (void)dev; (void)time;
    lg_input_mouse_pos((float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
    lg__wl.dnd_due = 1;
    lg__w.idle = 3;
}
/* let go over us: fetch the data (another program writes it into a pipe) and give it to the target */
static void lg__wl_device_drop(void *d, struct wl_data_device *dev) {
    int action = 0, fds[2];
    const char *want = lg_drop_wanted(&action), *mime;
    char *data = 0;
    size_t n = 0, cap = 0;
    (void)d; (void)dev;
    lg__w.idle = 3;
    lg__wl.dnd_dropped = 1;
    if (lg__wl.dnd_self) {              /* our own drag: Loguia sees the button let go, as without Wayland in between */
        lg_input_mouse_button(0, 0);
        lg__wl_dnd_forget();
        return;
    }
    mime = lg__wl_dnd_mime(want);
    if (!lg__wl.dnd || !mime || pipe(fds) != 0) { lg_input_drag_leave(); lg__wl_dnd_forget(); return; }
    wl_data_offer_receive(lg__wl.dnd, mime, fds[1]);
    close(fds[1]);
    wl_display_flush(lg__wl.display);
    for (;;) {                          /* until the other program closes the pipe (or is silent for two seconds) */
        struct pollfd fd;
        ssize_t got;
        fd.fd = fds[0]; fd.events = POLLIN;
        if (poll(&fd, 1, 2000) <= 0) break;
        if (n + 4096 > cap) {
            char *more = (char *)LOGUIA_REALLOC(data, cap * 2 + 8192);
            if (!more) break;
            data = more; cap = cap * 2 + 8192;
        }
        got = read(fds[0], data + n, 4096);
        if (got <= 0) break;
        n += (size_t)got;
    }
    close(fds[0]);
    lg_input_drop(want, data ? data : "", (int)n);
    LOGUIA_FREE(data);
    if (lg__wl.dev_version >= 3) wl_data_offer_finish(lg__wl.dnd);
    lg__wl_dnd_forget();
}

/* our drag leaves the window: the compositor carries it to other programs from now on */
static void lg__wl_drag_out(void) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n, i;
    if (lg__wl.drag || !lg__wl.data_mgr || !lg__wl.data_dev || !lg__wl.press_serial) return;
    n = lg_drag_types(types, LOGUIA_DRAG_TYPES);
    if (n <= 0) return;
    lg__wl.drag = wl_data_device_manager_create_data_source(lg__wl.data_mgr);
    wl_data_source_add_listener(lg__wl.drag, &lg__wl.source_l, 0);
    for (i = 0; i < n; i++) {
        if (!strcmp(types[i], "text/plain")) {
            wl_data_source_offer(lg__wl.drag, "text/plain;charset=utf-8");
            wl_data_source_offer(lg__wl.drag, "UTF8_STRING");
        }
        wl_data_source_offer(lg__wl.drag, types[i]);
    }
    wl_data_source_offer(lg__wl.drag, "application/x-loguia-self");
    if (lg__wl.dev_version >= 3)
        wl_data_source_set_actions(lg__wl.drag, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY | (lg_drag_allows_move() ? WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE : 0));
    lg__wl.drag_action = 0;
    wl_data_device_start_drag(lg__wl.data_dev, lg__wl.drag, lg__wl.surface, 0, lg__wl.press_serial);
    lg_drag_outside();
}
/* our drag is over: what became of it */
static void lg__wl_drag_over(int action) {
    if (!lg__wl.drag) return;
    wl_data_source_destroy(lg__wl.drag);
    lg__wl.drag = 0;
    lg_input_mouse_button(0, 0);        /* the button was let go somewhere else */
    lg_drag_outside_done(action);
    lg__w.idle = 3;
}
static void lg__wl_device_selection(void *d, struct wl_data_device *dev, struct wl_data_offer *o) {
    (void)d; (void)dev;
    if (o == lg__wl.fresh) lg__wl_fresh_forget();
    if (lg__wl.offer && lg__wl.offer != o) wl_data_offer_destroy(lg__wl.offer);
    lg__wl.offer = o;
    lg__wl.offer_text = o && o == lg__wl.fresh ? lg__wl.fresh_text : 0;
    lg__wl.offer_png = o && o == lg__wl.fresh ? lg__wl.fresh_png : 0;
}
static void lg__wl_source_target(void *d, struct wl_data_source *s, const char *mime) { (void)d; (void)s; (void)mime; }
/* another program pastes what we copied, or takes what we drag */
static void lg__wl_source_send(void *d, struct wl_data_source *s, const char *mime, int32_t fd) {
    const char *p = lg__w.clip ? lg__w.clip : "";
    size_t left = strlen(p);
    void (*old)(int) = signal(SIGPIPE, SIG_IGN);        /* it may stop reading half-way */
    (void)d;
    if (s == lg__wl.drag) {
        int size = 0;
        p = (const char *)lg_drag_data(mime, &size);
        if (!p && lg__wl_is_text(mime)) p = (const char *)lg_drag_data("text/plain", &size);
        if (!p) size = 0, p = "";
        left = (size_t)size;
    }
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n <= 0) break;
        p += n; left -= (size_t)n;
    }
    close(fd);
    signal(SIGPIPE, old);
}
static void lg__wl_source_dropped(void *d, struct wl_data_source *s) { (void)d; (void)s; }
static void lg__wl_source_finished(void *d, struct wl_data_source *s) {           /* the other program took what we dragged */
    (void)d;
    if (s == lg__wl.drag) lg__wl_drag_over(lg__wl.drag_action == WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE ? LG_DROP_MOVE : LG_DROP_COPY);
}
static void lg__wl_source_action(void *d, struct wl_data_source *s, uint32_t action) { (void)d; if (s == lg__wl.drag) lg__wl.drag_action = (int)action; }
static void lg__wl_source_cancelled(void *d, struct wl_data_source *s) {      /* somebody else copied something; or our drag was let go where nobody took it */
    (void)d;
    if (s == lg__wl.drag) { lg__wl_drag_over(0); return; }
    if (lg__wl.source == s) lg__wl.source = 0;
    wl_data_source_destroy(s);
}
static void lg__wl_set_clip(void *user, const char *text) {
    (void)user;
    lg__w_keep(text, strlen(text));
    if (!lg__wl.data_mgr || !lg__wl.data_dev) return;
    if (lg__wl.source) wl_data_source_destroy(lg__wl.source);
    lg__wl.source = wl_data_device_manager_create_data_source(lg__wl.data_mgr);
    wl_data_source_add_listener(lg__wl.source, &lg__wl.source_l, 0);
    wl_data_source_offer(lg__wl.source, "text/plain;charset=utf-8");
    wl_data_source_offer(lg__wl.source, "text/plain");
    wl_data_source_offer(lg__wl.source, "UTF8_STRING");
    wl_data_device_set_selection(lg__wl.data_dev, lg__wl.source, lg__wl.serial);
}
/* what another program has copied, as mime; LOGUIA_FREE it. NULL when it gave nothing. */
static char *lg__wl_receive(const char *mime, size_t *size) {
    char *all = 0;
    size_t n = 0, cap = 0;
    int fds[2], whole = 0;
    *size = 0;
    if (pipe(fds) != 0) return 0;
    wl_data_offer_receive(lg__wl.offer, mime, fds[1]);
    close(fds[1]);
    wl_display_flush(lg__wl.display);
    while (n < (64u << 20)) {   /* the other program writes into the pipe; half a second of silence gives up */
        struct pollfd fd;
        ssize_t got;
        fd.fd = fds[0]; fd.events = POLLIN;
        if (poll(&fd, 1, 500) <= 0) break;
        if (n + 65536 > cap) {
            char *more = (char *)LOGUIA_REALLOC(all, cap * 2 + 131072);
            if (!more) break;
            all = more; cap = cap * 2 + 131072;
        }
        got = read(fds[0], all + n, 65536);
        if (got <= 0) { whole = got == 0; break; }
        n += (size_t)got;
    }
    close(fds[0]);
    if (!whole || !n) { LOGUIA_FREE(all); return 0; }
    *size = n;
    return all;
}
static const char *lg__wl_get_clip(void *user) {
    char *text;
    size_t n;
    (void)user;
    if (lg__wl.source) return lg__w.clip ? lg__w.clip : "";        /* it is our own text */
    if (!lg__wl.offer || !lg__wl.offer_text) return "";
    text = lg__wl_receive(lg__wl.offer_text == 1 ? "text/plain;charset=utf-8" : "text/plain", &n);
    lg__w_keep(text ? text : "", n);
    LOGUIA_FREE(text);
    return lg__w.clip ? lg__w.clip : "";
}
static void lg__wl_get_picture(void) {
    size_t n;
    if (lg__wl.source || !lg__wl.offer || !lg__wl.offer_png) return;
    lg__clip_picture = (unsigned char *)lg__wl_receive("image/png", &n);
    lg__clip_picture_size = (int)n;
}

static void lg__wl_global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t ver) {
    (void)d;
    if (strcmp(iface, "wl_compositor") == 0) {
        lg__wl.comp_version = ver < 4 ? (int)ver : 4;
        lg__wl.compositor = (struct wl_compositor *)wl_registry_bind(r, name, &wl_compositor_interface, (uint32_t)lg__wl.comp_version);
    } else if (strcmp(iface, "wl_shm") == 0) lg__wl.shm = (struct wl_shm *)wl_registry_bind(r, name, &wl_shm_interface, 1);
    else if (strcmp(iface, "wl_seat") == 0 && !lg__wl.seat) {
        lg__wl.seat = (struct wl_seat *)wl_registry_bind(r, name, &wl_seat_interface, ver < 5 ? ver : 5);
        wl_seat_add_listener(lg__wl.seat, &lg__wl.seat_l, 0);
    } else if (strcmp(iface, "wl_output") == 0 && ver >= 2) {
        wl_output_add_listener((struct wl_output *)wl_registry_bind(r, name, &wl_output_interface, 2), &lg__wl.output_l, 0);
    } else if (strcmp(iface, "wl_data_device_manager") == 0) {
        lg__wl.dev_version = ver < 3 ? (int)ver : 3;           /* 3: drags can copy or move */
        lg__wl.data_mgr = (struct wl_data_device_manager *)wl_registry_bind(r, name, &wl_data_device_manager_interface, (uint32_t)lg__wl.dev_version);
    }
    else if (strcmp(iface, "xdg_wm_base") == 0) lg__wl.wm_base = (struct wl_proxy *)wl_registry_bind(r, name, &lg__xdg_wm_base_if, 1);
    else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0) lg__wl.deco_mgr = (struct wl_proxy *)wl_registry_bind(r, name, &lg__deco_mgr_if, 1);
    else if (strcmp(iface, "wp_viewporter") == 0) lg__wl.viewporter = (struct wl_proxy *)wl_registry_bind(r, name, &lg__viewporter_if, 1);
    else if (strcmp(iface, "wp_fractional_scale_manager_v1") == 0) lg__wl.frac_mgr = (struct wl_proxy *)wl_registry_bind(r, name, &lg__frac_mgr_if, 1);
    else if (strcmp(iface, "wp_cursor_shape_manager_v1") == 0) lg__wl.shape_mgr = (struct wl_proxy *)wl_registry_bind(r, name, &lg__shape_mgr_if, 1);
    else if (strcmp(iface, "zwp_text_input_manager_v3") == 0) lg__wl.ti_mgr = (struct wl_proxy *)wl_registry_bind(r, name, &lg__ti_mgr_if, 1);
}
static void lg__wl_global_gone(void *d, struct wl_registry *r, uint32_t name) { (void)d; (void)r; (void)name; }

static void lg__wl_close(void) {
    int i;
    if (lg__wl.display) {
        for (i = 0; i < 3; i++) lg__wl_buffer_free(&lg__wl.bufs[i]);
        if (lg__wl.state) xkb_state_unref(lg__wl.state);
        if (lg__wl.keymap) xkb_keymap_unref(lg__wl.keymap);
        if (lg__wl.xkb) xkb_context_unref(lg__wl.xkb);
        if (lg__wl.source) wl_data_source_destroy(lg__wl.source);
        if (lg__wl.offer) wl_data_offer_destroy(lg__wl.offer);
        if (lg__wl.drag) wl_data_source_destroy(lg__wl.drag);
        lg__wl_dnd_forget();
        lg__wl_fresh_forget();
        LOGUIA_FREE(lg__wl.ti_pre); LOGUIA_FREE(lg__wl.ti_commit);
        if (lg__wl.toplevel) wl_proxy_marshal_flags(lg__wl.toplevel, 0, 0, lg__wl_ver(lg__wl.toplevel), WL_MARSHAL_FLAG_DESTROY);
        if (lg__wl.xdg_surface) wl_proxy_marshal_flags(lg__wl.xdg_surface, 0, 0, lg__wl_ver(lg__wl.xdg_surface), WL_MARSHAL_FLAG_DESTROY);
        if (lg__wl.surface) wl_surface_destroy(lg__wl.surface);
        wl_display_flush(lg__wl.display);
        wl_display_disconnect(lg__wl.display);      /* everything else of the connection goes with it */
    }
    memset(&lg__wl, 0, sizeof lg__wl);
}
static int lg__wl_open(const char *title, int width, int height) {
    struct wl_display *d = wl_display_connect(0);
    int tries;
    memset(&lg__wl, 0, sizeof lg__wl);
    if (!d) return 0;
    lg__wl.display = d;
    lg__wl.out_scale = 1; lg__wl.rate = 25; lg__wl.delay = 400;
    lg__wl.lw = width; lg__wl.lh = height;
    lg__wl.registry_l.global = lg__wl_global; lg__wl.registry_l.global_remove = lg__wl_global_gone;
    lg__wl.seat_l.capabilities = lg__wl_seat_caps; lg__wl.seat_l.name = lg__wl_seat_name;
    lg__wl.pointer_l.enter = lg__wl_pointer_enter; lg__wl.pointer_l.leave = lg__wl_pointer_leave;
    lg__wl.pointer_l.motion = lg__wl_pointer_motion; lg__wl.pointer_l.button = lg__wl_pointer_button;
    lg__wl.pointer_l.axis = lg__wl_pointer_axis; lg__wl.pointer_l.frame = lg__wl_pointer_frame;
    lg__wl.pointer_l.axis_source = lg__wl_pointer_source; lg__wl.pointer_l.axis_stop = lg__wl_pointer_stop;
    lg__wl.pointer_l.axis_discrete = lg__wl_pointer_discrete;
    lg__wl.keyboard_l.keymap = lg__wl_keymap; lg__wl.keyboard_l.enter = lg__wl_key_enter; lg__wl.keyboard_l.leave = lg__wl_key_leave;
    lg__wl.keyboard_l.key = lg__wl_key_event; lg__wl.keyboard_l.modifiers = lg__wl_key_mods; lg__wl.keyboard_l.repeat_info = lg__wl_key_repeat;
    lg__wl.output_l.geometry = lg__wl_out_geometry; lg__wl.output_l.mode = lg__wl_out_mode;
    lg__wl.output_l.done = lg__wl_out_done; lg__wl.output_l.scale = lg__wl_out_scale;
    lg__wl.buffer_l.release = lg__wl_buffer_release;
    lg__wl.device_l.data_offer = lg__wl_device_offer; lg__wl.device_l.enter = lg__wl_device_enter; lg__wl.device_l.leave = lg__wl_device_leave;
    lg__wl.device_l.motion = lg__wl_device_motion; lg__wl.device_l.drop = lg__wl_device_drop; lg__wl.device_l.selection = lg__wl_device_selection;
    lg__wl.offer_l.offer = lg__wl_offer_type;
    lg__wl.offer_l.source_actions = lg__wl_offer_actions; lg__wl.offer_l.action = lg__wl_offer_action;     /* version 3 sends these: none may be left empty */
    lg__wl.source_l.target = lg__wl_source_target; lg__wl.source_l.send = lg__wl_source_send; lg__wl.source_l.cancelled = lg__wl_source_cancelled;
    lg__wl.source_l.dnd_drop_performed = lg__wl_source_dropped; lg__wl.source_l.dnd_finished = lg__wl_source_finished;
    lg__wl.source_l.action = lg__wl_source_action;
    lg__wl.xkb = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    lg__wl.registry = wl_display_get_registry(d);
    wl_registry_add_listener(lg__wl.registry, &lg__wl.registry_l, 0);
    wl_display_roundtrip(d);            /* the list of what the compositor offers... */
    wl_display_roundtrip(d);            /* ...and the first news from the seat and the screens */
    if (!lg__wl.compositor || !lg__wl.shm || !lg__wl.wm_base || !lg__wl.xkb) { lg__wl_close(); return 0; }
#ifndef LOGUIA_NO_X11
    if (!lg__wl.deco_mgr) { lg__wl_close(); return 0; }     /* nobody would draw a title bar: better an X11 window */
#endif
    lg__w.scale = (float)lg__wl.out_scale;
    wl_proxy_add_listener(lg__wl.wm_base, lg__wl_base_l, 0);
    lg__wl.surface = wl_compositor_create_surface(lg__wl.compositor);
    lg__wl.xdg_surface = wl_proxy_marshal_flags(lg__wl.wm_base, 2, &lg__xdg_surface_if, 1, 0, (void *)0, lg__wl.surface);
    wl_proxy_add_listener(lg__wl.xdg_surface, lg__wl_surface_l, 0);
    lg__wl.toplevel = wl_proxy_marshal_flags(lg__wl.xdg_surface, 1, &lg__xdg_toplevel_if, 1, 0, (void *)0);
    wl_proxy_add_listener(lg__wl.toplevel, lg__wl_toplevel_l, 0);
    wl_proxy_marshal_flags(lg__wl.toplevel, 2, 0, 1, 0, title);
    wl_proxy_marshal_flags(lg__wl.toplevel, 3, 0, 1, 0, "loguia");
    if (lg__fixed_size) {               /* set_max_size, set_min_size: the same size, so it cannot be resized */
        wl_proxy_marshal_flags(lg__wl.toplevel, 7, 0, 1, 0, width, height);
        wl_proxy_marshal_flags(lg__wl.toplevel, 8, 0, 1, 0, width, height);
    }
    if (lg__wl.deco_mgr) {              /* ask the compositor to draw the title bar */
        lg__wl.deco = wl_proxy_marshal_flags(lg__wl.deco_mgr, 1, &lg__deco_if, 1, 0, (void *)0, lg__wl.toplevel);
        wl_proxy_add_listener(lg__wl.deco, lg__wl_deco_l, 0);
        wl_proxy_marshal_flags(lg__wl.deco, 1, 0, 1, 0, 2u);
    }
    if (lg__wl.frac_mgr && lg__wl.viewporter) {     /* scales like 125 %: the picture is made at exactly that size */
        lg__wl.frac = wl_proxy_marshal_flags(lg__wl.frac_mgr, 1, &lg__frac_if, 1, 0, (void *)0, lg__wl.surface);
        wl_proxy_add_listener(lg__wl.frac, lg__wl_frac_l, 0);
        lg__wl.viewport = wl_proxy_marshal_flags(lg__wl.viewporter, 1, &lg__viewport_if, 1, 0, (void *)0, lg__wl.surface);
    } else if (lg__wl.comp_version < 3) lg__w.scale = 1;
    if (lg__wl.data_mgr && lg__wl.seat) {
        lg__wl.data_dev = wl_data_device_manager_get_data_device(lg__wl.data_mgr, lg__wl.seat);
        wl_data_device_add_listener(lg__wl.data_dev, &lg__wl.device_l, 0);
    }
    if (lg__wl.ti_mgr && lg__wl.seat) {
        lg__wl.ti = wl_proxy_marshal_flags(lg__wl.ti_mgr, 1, &lg__ti_if, 1, 0, (void *)0, lg__wl.seat);
        wl_proxy_add_listener(lg__wl.ti, lg__wl_ti_l, 0);
    }
    wl_surface_commit(lg__wl.surface);
    for (tries = 0; tries < 20 && !lg__wl.configured; tries++) if (wl_display_roundtrip(d) < 0) break;     /* the compositor says how big the window is */
    if (!lg__wl.configured) { lg__wl_close(); return 0; }
    lg_init();
    lg_set_clipboard(lg__wl_get_clip, lg__wl_set_clip, 0);
    lg__wl_resize();
    lg__wl.last = lg__wl_now();
    lg__w.open = 1;
#ifdef LOGUIA_ATSPI
    lg_atspi_open(title, title);
#endif
    return 1;
}
static int lg__wl_begin_frame(void) {
    struct wl_display *d = lg__wl.display;
    double now;
    if (!lg__w.open) return 0;
    for (;;) {
        struct pollfd fd[2];
        int wait = lg__w.idle > 0 ? 0 : 250, got, nfd = 1;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_read() && lg__w.idle < 1) { lg__w.idle = 1; wait = 0; }
#endif
        while (wl_display_prepare_read(d) != 0) wl_display_dispatch_pending(d);
        wl_display_flush(d);
        if (lg__wl.repeat_key && wait > 0) {        /* a held key repeats: wake up in time for it */
            double left = (lg__wl.repeat_at - lg__wl_now()) * 1000;
            if (left < wait) wait = left > 0 ? (int)left + 1 : 0;
        }
        fd[0].fd = wl_display_get_fd(d); fd[0].events = POLLIN; fd[0].revents = 0;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_fd() >= 0) { fd[1].fd = lg_atspi_fd(); fd[1].events = POLLIN; fd[1].revents = 0; nfd = 2; }
#endif
        got = poll(fd, (nfds_t)nfd, wait);
        if (got > 0 && fd[0].revents) wl_display_read_events(d); else wl_display_cancel_read(d);
        if (got > 0 && !fd[0].revents) got = 0;
        if (wl_display_dispatch_pending(d) < 0) lg__w.open = 0;        /* the compositor is gone */
        now = lg__wl_now();
        if (lg__wl.repeat_key && now >= lg__wl.repeat_at) {
            lg__wl_press(lg__wl.repeat_key);
            lg__wl.repeat_at = now + 1.0 / (lg__wl.rate > 0 ? lg__wl.rate : 25);
            lg__w.idle = 3;
        }
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
        if (got == 0) lg__w.idle = 1;               /* nothing happened: one frame, so the caret blinks */
    }
    now = lg__wl_now();
    lg__w_begin((float)(now - lg__wl.last));
    lg__wl.last = now;
    return 1;
}
static void lg__wl_end_frame(unsigned int background_rgba) {
    lg__wl_buf *b;
    lg__w_draw(background_rgba, 1);
    lg__wl_dnd_answer();
    b = lg__wl_buffer(lg__w.w, lg__w.h);
    if (b) {
        memcpy(b->data, lg__w.px, b->size);
        wl_surface_attach(lg__wl.surface, b->buf, 0, 0);
        wl_surface_damage(lg__wl.surface, 0, 0, 0x7FFFFFFF, 0x7FFFFFFF);
        if (lg__wl.viewport) wl_proxy_marshal_flags(lg__wl.viewport, 2, 0, 1, 0, lg__wl.lw, lg__wl.lh);        /* shown at the window's size, whatever the scale */
        else if (lg__wl.comp_version >= 3) wl_surface_set_buffer_scale(lg__wl.surface, (int32_t)lg__w.scale);
        wl_surface_commit(lg__wl.surface);
        b->busy = 1;
    }
    lg__wl_ime();
    wl_display_flush(lg__wl.display);
}
