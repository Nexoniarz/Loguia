/* ======================================================================================
   LOGUIA_WINDOW: a native window, drawn with the software module
   ====================================================================================== */
static struct {
    int open, w, h;             /* w, h: the window in pixels */
    int idle;                   /* frames still to draw before it may sleep */
    float scale;                /* pixels per interface unit */
    unsigned char *px;          /* the picture, w * h * 4 bytes */
    char *clip;                 /* text copied or pasted last */
} lg__w;

static void lg__w_size(int w, int h) {
    lg__w.w = w < 1 ? 1 : w; lg__w.h = h < 1 ? 1 : h;
    lg__w.px = (unsigned char *)LOGUIA_REALLOC(lg__w.px, (size_t)lg__w.w * (size_t)lg__w.h * 4);
    lg__w.idle = 3;
}
static void lg__w_finish(void) {
    lg_end_frame();
#ifdef LOGUIA_ATSPI
    lg_atspi_frame();           /* what changed, for screen readers */
#endif
    if (lg_wants_frame() && lg__w.idle < 1) lg__w.idle = 1;     /* a popup opened from code shows at once */
}
/* ends the frame and draws it; bgr: the system wants blue first */
static void lg__w_draw(unsigned int bg, int bgr) {
    unsigned char *p = lg__w.px, *end = p + (size_t)lg__w.w * (size_t)lg__w.h * 4, t;
    lg__w_finish();
    for (; p < end; p += 4) { p[0] = (unsigned char)(bg >> 24); p[1] = (unsigned char)(bg >> 16); p[2] = (unsigned char)(bg >> 8); p[3] = 255; }
    lg_soft_render(lg__w.px, lg__w.w, lg__w.h);
    if (bgr) for (p = lg__w.px; p < end; p += 4) { t = p[0]; p[0] = p[2]; p[2] = t; }
}
static void lg__w_begin(float dt) {
    if (lg__w.idle > 0) lg__w.idle--;
    lg_set_pixel_scale(lg__w.scale);
    lg_begin_frame((float)lg__w.w / lg__w.scale, (float)lg__w.h / lg__w.scale, dt);
}
#ifdef LOGUIA_GL3
/* the parts of an OpenGL window that are the same on every system */
#ifdef _WIN32
#define LG__WGPU_CALL __stdcall
#else
#define LG__WGPU_CALL
#endif
static struct {
    lg_gl3 *renderer;
    void (LG__WGPU_CALL *viewport)(int, int, int, int);
    void (LG__WGPU_CALL *clear_color)(float, float, float, float);
    void (LG__WGPU_CALL *clear)(unsigned int);
    void (LG__WGPU_CALL *disable)(unsigned int);
} lg__wgpu;

static int lg__wgpu_wanted(void) {          /* -1: no, 1: yes even on a software driver, 0: if the driver is real */
    const char *v = getenv("LOGUIA_RENDERER");
    if (v && !strcmp(v, "software")) return -1;
    return v && !strcmp(v, "opengl");
}
/* a function pointer from an address, without a cast that strict compilers refuse */
static lg_gl3_proc lg__wgpu_proc(void *address) {
    lg_gl3_proc f;
    memcpy(&f, &address, sizeof f);
    return f;
}
/* the context is current: 1 when it is worth using and the renderer is ready */
static int lg__wgpu_start(lg_gl3_load load) {
    const unsigned char *(LG__WGPU_CALL *get_string)(unsigned int);
    lg_gl3_proc f;
    const char *name;
    f = load("glGetString"); memcpy(&get_string, &f, sizeof f);
    f = load("glViewport"); memcpy(&lg__wgpu.viewport, &f, sizeof f);
    f = load("glClearColor"); memcpy(&lg__wgpu.clear_color, &f, sizeof f);
    f = load("glClear"); memcpy(&lg__wgpu.clear, &f, sizeof f);
    f = load("glDisable"); memcpy(&lg__wgpu.disable, &f, sizeof f);
    if (!get_string || !lg__wgpu.viewport || !lg__wgpu.clear_color || !lg__wgpu.clear || !lg__wgpu.disable) return 0;
    name = (const char *)get_string(0x1F01 /* renderer */);
    /* drawing GL on the processor is slower than the software module */
    if (lg__wgpu_wanted() == 0 && name && (strstr(name, "llvmpipe") || strstr(name, "softpipe") ||
        strstr(name, "Software Rasterizer") || strstr(name, "GDI Generic"))) return 0;
    lg__wgpu.renderer = lg_gl3_create(load, 0);
    return lg__wgpu.renderer != 0;
}
static void lg__wgpu_draw(unsigned int bg) {
    lg__w_finish();
    lg__wgpu.viewport(0, 0, lg__w.w, lg__w.h);
    lg__wgpu.disable(0x0C11 /* scissor test */);
    lg__wgpu.clear_color((float)(bg >> 24) / 255, (float)((bg >> 16) & 255) / 255, (float)((bg >> 8) & 255) / 255, 1);
    lg__wgpu.clear(0x4000 /* colour buffer */);
    lg_gl3_render(lg__wgpu.renderer, lg__w.w, lg__w.h);
}
#endif
LGDEF const char *lg_window_renderer(void) {
#ifdef LOGUIA_GL3
    if (lg__wgpu.renderer) return "opengl";
#endif
    return "software";
}
/* with OpenGL the pointer is the texture's number, otherwise an lg_soft_image with its pixels */
LGDEF void *lg_window_texture(void *texture, const unsigned char *rgba, int w, int h) {
    lg_soft_image *im;
    size_t bytes;
    if (!lg__w.open || !rgba || w < 1 || h < 1 || w > 16384 || h > 16384) return NULL;
    bytes = (size_t)w * (size_t)h * 4;
#ifdef LOGUIA_GL3
    if (lg__wgpu.renderer) {
        lg_gl3 *g = lg__wgpu.renderer;
        unsigned int id = (unsigned int)(uintptr_t)texture;
        int before = 0;
        if (!id) g->GenTextures(1, &id);
        if (!id) return NULL;
        g->GetIntegerv(0x8069 /* 2D texture binding */, &before);
        g->BindTexture(LG__GL_TEXTURE, id);
        g->TexParameteri(LG__GL_TEXTURE, 0x2801 /* min filter */, 0x2601 /* linear */);
        g->TexParameteri(LG__GL_TEXTURE, 0x2800 /* mag filter */, 0x2601);
        g->TexImage2D(LG__GL_TEXTURE, 0, 0x8058 /* RGBA8 */, w, h, 0, 0x1908 /* RGBA */, LG__GL_UNSIGNED_BYTE, rgba);
        g->BindTexture(LG__GL_TEXTURE, (unsigned int)before);
        return (void *)(uintptr_t)id;
    }
#endif
    im = (lg_soft_image *)LOGUIA_REALLOC(texture, sizeof *im + bytes);
    if (!im) return NULL;
    memcpy(im + 1, rgba, bytes);
    im->width = w; im->height = h; im->rgba = (const unsigned char *)(im + 1);
    return im;
}
LGDEF void lg_window_texture_free(void *texture) {
    if (!texture) return;
#ifdef LOGUIA_GL3
    if (lg__wgpu.renderer) {
        unsigned int id = (unsigned int)(uintptr_t)texture;
        lg__wgpu.renderer->DeleteTextures(1, &id);
        return;
    }
#endif
    LOGUIA_FREE(texture);
}
#define LG__WATCH_MAX 4
static int lg__watch_fd[LG__WATCH_MAX], lg__watch_n;
LGDEF void lg_window_watch_fd(int fd) {
    if (fd < 0) { lg__watch_n = 0; return; }
    for (int i = 0; i < lg__watch_n; i++) if (lg__watch_fd[i] == fd) return;
    if (lg__watch_n < LG__WATCH_MAX) lg__watch_fd[lg__watch_n++] = fd;
}
static int lg__borderless_wanted, lg__borderless;
static int lg__panel_edge, lg__panel_x, lg__panel_y, lg__panel_reserve;
enum { LG__WINDOW_DRAG, LG__WINDOW_MINIMIZE, LG__WINDOW_MAXIMIZE };
static void lg__window_command(int command, int what);     /* by each window system */
static void lg__window_set_icon(const unsigned char *rgba, int w, int h);
static void lg__window_place(int x, int y, int w, int h);
static int lg__window_screen(int *w, int *h);
static int lg__window_focus(void);
LGDEF void lg_window_icon(const unsigned char *rgba, int w, int h) {
    if (lg__w.open && rgba && w > 0 && h > 0 && w <= 1024 && h <= 1024) lg__window_set_icon(rgba, w, h);
}
static unsigned char *lg__clip_picture;
static int lg__clip_picture_size;
static void lg__window_get_picture(void);                   /* fills the two above */
LGDEF const void *lg_window_clipboard_picture(int *size) {
    LOGUIA_FREE(lg__clip_picture);
    lg__clip_picture = 0; lg__clip_picture_size = 0;
    if (lg__w.open) lg__window_get_picture();
    if (size) *size = lg__clip_picture_size;
    return lg__clip_picture;
}
LGDEF void lg_window_borderless(int borderless) { lg__borderless_wanted = borderless != 0; }
LGDEF void lg_window_panel(int edge, int x, int y, int reserve) {
    lg__panel_edge = edge; lg__panel_x = x; lg__panel_y = y; lg__panel_reserve = reserve;
    if (lg__w.open && edge && lg__w.scale > 0) lg__window_place(x, y, (int)((float)lg__w.w / lg__w.scale), (int)((float)lg__w.h / lg__w.scale));
}
LGDEF void lg_window_set_rect(int x, int y, int w, int h) { if (lg__w.open && w > 0 && h > 0) lg__window_place(x, y, w, h); }
LGDEF int lg_window_focused(void) { return lg__w.open ? lg__window_focus() : 0; }
LGDEF int lg_window_screen_size(int *w, int *h) {
    int sw = 0, sh = 0, ok = lg__w.open && lg__window_screen(&sw, &sh);
    if (w) *w = ok ? sw : 0;
    if (h) *h = ok ? sh : 0;
    return ok;
}
LGDEF int lg_window_is_borderless(void) { return lg__borderless; }
LGDEF void lg_window_drag(int what) { if (lg__w.open && what >= 0 && what <= 8) lg__window_command(LG__WINDOW_DRAG, what); }
LGDEF void lg_window_minimize(void) { if (lg__w.open) lg__window_command(LG__WINDOW_MINIMIZE, 0); }
LGDEF void lg_window_toggle_maximize(void) { if (lg__w.open) lg__window_command(LG__WINDOW_MAXIMIZE, 0); }
LGDEF void lg_window_quit(void) { lg__w.open = 0; }
static int lg__fixed_size;              /* lg_window_fixed_size, for the next window */
LGDEF void lg_window_fixed_size(int fixed) { lg__fixed_size = fixed != 0; }

static int lg__window_open(const char *title, int width, int height);
static int lg__window_begin_frame(void);
static void lg__window_end_frame(unsigned int background_rgba);
static void lg__window_close(void);

LGDEF int lg_window_open(const char *title, int width, int height) {
    if (lg__native_context || lg__c.frame_open) return 0;
    lg__native_context = lg__current;
    if (lg__window_open(title, width, height)) return 1;
    lg__native_context = NULL;
    return 0;
}
LGDEF int lg_window_begin_frame(void) {
    if (!lg__native_context || lg__native_context->state.frame_open) return 0;
    lg_context_set(lg__native_context);
    return lg__window_begin_frame();
}
LGDEF void lg_window_end_frame(unsigned int background_rgba) {
    lg_context *previous;
    if (!lg__native_context || !lg__native_context->state.frame_open) return;
    previous = lg_context_set(lg__native_context);
    lg__window_end_frame(background_rgba);
    lg_context_set(previous);
}
LGDEF void lg_window_close(void) {
    lg_context *previous;
    if (!lg__native_context) return;
    previous = lg_context_set(lg__native_context);
    lg__window_close();
    lg__native_context = NULL;
    lg_context_set(previous);
}
