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
/* ends the frame and draws it; bgr: the system wants blue first */
static void lg__w_draw(unsigned int bg, int bgr) {
    unsigned char *p = lg__w.px, *end = p + (size_t)lg__w.w * (size_t)lg__w.h * 4, t;
    lg_end_frame();
#ifdef LOGUIA_ATSPI
    lg_atspi_frame();           /* what changed, for screen readers */
#endif
    if (lg_wants_frame() && lg__w.idle < 1) lg__w.idle = 1;     /* a popup opened from code shows at once */
    for (; p < end; p += 4) { p[0] = (unsigned char)(bg >> 24); p[1] = (unsigned char)(bg >> 16); p[2] = (unsigned char)(bg >> 8); p[3] = 255; }
    lg_soft_render(lg__w.px, lg__w.w, lg__w.h);
    if (bgr) for (p = lg__w.px; p < end; p += 4) { t = p[0]; p[0] = p[2]; p[2] = t; }
}
static void lg__w_begin(float dt) {
    if (lg__w.idle > 0) lg__w.idle--;
    lg_set_pixel_scale(lg__w.scale);
    lg_begin_frame((float)lg__w.w / lg__w.scale, (float)lg__w.h / lg__w.scale, dt);
}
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
