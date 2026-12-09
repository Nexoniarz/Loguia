/* ---------------------------------------------------------------- optional modules */

/* With LOGUIA_STATIC only the modules that are switched on are declared. */
#if !defined(LOGUIA_STATIC) || defined(LOGUIA_SHAPING)
enum { LG_TEXT_AUTO, LG_TEXT_LTR, LG_TEXT_RTL };
/* LOGUIA_SHAPING shapes a single UTF-8 line using the current loaded font.
   The same direction must be used for measuring and drawing. */
LGDEF float lg_shaped_text_width(const char *text, int direction);
LGDEF void lg_draw_shaped_text(float x, float y, const char *text, int direction, unsigned int rgba);
LGDEF void lg_shaped_label(const char *text, int direction);
#endif
#if !defined(LOGUIA_STATIC) || defined(LOGUIA_GL)
/* LOGUIA_GL */
LGDEF void lg_gl_init(void);                                    /* needs a current GL context */
LGDEF void lg_gl_render(int framebuffer_w, int framebuffer_h);
LGDEF void lg_gl_shutdown(void);
#endif

#if !defined(LOGUIA_STATIC) || defined(LOGUIA_GL3)
/* LOGUIA_GL3: OpenGL 3.3 core or OpenGL ES 3.0. Supply your window system's
   function loader. Call create, render and destroy while its GL context is current. */
typedef struct lg_gl3 lg_gl3;
typedef void (*lg_gl3_proc)(void);
typedef lg_gl3_proc (*lg_gl3_load)(const char *name);
LGDEF lg_gl3 *lg_gl3_create(lg_gl3_load load, int embedded_gl);
LGDEF void lg_gl3_render(lg_gl3 *renderer, int framebuffer_w, int framebuffer_h);
LGDEF void lg_gl3_destroy(lg_gl3 *renderer);
#endif

#if !defined(LOGUIA_STATIC) || defined(LOGUIA_METAL)
typedef struct lg_metal lg_metal;
typedef struct lg_metal_target {
    unsigned long color_format, depth_format, stencil_format;  /* MTLPixelFormat values, zero for absent attachments */
    unsigned long samples;                                     /* zero means one sample */
} lg_metal_target;
/* device, encoder and lg_image textures are Metal objects passed as opaque pointers.
   The command buffer must retain the resources it uses. */
LGDEF lg_metal *lg_metal_create(void *device, lg_metal_target target);
LGDEF int lg_metal_render(lg_metal *renderer, void *encoder, int framebuffer_w, int framebuffer_h);
LGDEF void lg_metal_destroy(lg_metal *renderer);
#endif

#if !defined(LOGUIA_STATIC) || defined(LOGUIA_GLFW)
/* LOGUIA_GLFW */
struct GLFWwindow;
LGDEF void lg_glfw_init(struct GLFWwindow *window);            /* installs GLFW callbacks */
LGDEF void lg_glfw_begin_frame(void);                          /* instead of lg_begin_frame */
#endif

/* LOGUIA_SOFTWARE: blends the interface over a w*h picture, 4 bytes (R,G,B,A) per pixel.
   The picture may be bigger than the interface (HiDPI): the interface is stretched to fill it.
   A texture (for lg_image and lg_draw_image) is a pointer to an lg_soft_image: a picture of
   width*height pixels, 4 bytes (R,G,B,A, not premultiplied) each. It is drawn tinted by the
   colour given with it (0xFFFFFFFF for the picture as it is). */
typedef struct lg_soft_image {
    int width, height;
    const unsigned char *rgba;
} lg_soft_image;
#if !defined(LOGUIA_STATIC) || defined(LOGUIA_SOFTWARE) || defined(LOGUIA_WINDOW)
LGDEF void lg_soft_render(unsigned char *rgba, int w, int h);
#endif

/* LOGUIA_WINDOW: a window, its input, the clipboard and the drawing, with nothing but the
   system's own library.
       if (!lg_window_open("Title", 900, 600)) return 1;      (calls lg_init itself)
       while (lg_window_begin_frame()) {
           ... the interface ...
           lg_window_end_frame(0x0E1116FF);                   (background colour)
       }
       lg_window_close();
   lg_window_begin_frame sleeps while nothing happens, so an idle program uses no CPU.
   Linking: -lX11 on Linux and BSD, -lgdi32 on Windows, -framework Cocoa on macOS.
   With LOGUIA_WAYLAND also -lwayland-client -lxkbcommon: the window is then a real Wayland
   window (sharp on screens scaled to 125 % or 150 %), and an X11 one only when there is no
   Wayland or the compositor does not draw title bars for its programs (GNOME). */
#if !defined(LOGUIA_STATIC) || defined(LOGUIA_WINDOW)
LGDEF void lg_window_fixed_size(int fixed);                    /* before lg_window_open: 1 = the user cannot resize it */
LGDEF int lg_window_open(const char *title, int width, int height);
/* With LOGUIA_GL3 also defined, the X11 and Windows windows draw with OpenGL 3.3 and fall back
   to software when there is no such driver, or only a software one. The environment variable
   LOGUIA_RENDERER set to "software" or "opengl" overrides the choice. This says what is in use:
   "opengl" or "software". */
LGDEF const char *lg_window_renderer(void);
LGDEF int lg_window_begin_frame(void);                         /* 0 once the window was closed */
LGDEF void lg_window_end_frame(unsigned int background_rgba);
LGDEF void lg_window_close(void);
/* A picture of w*h pixels, 4 bytes (R,G,B,A) each, as a texture for lg_image and
   lg_draw_image in this window, whichever way it draws. Pass NULL to make one, or an earlier
   texture to replace what it shows (the size may differ); use the pointer returned. The
   pixels are copied. NULL when it fails. Free it only after the frame that drew it ended. */
LGDEF void *lg_window_texture(void *texture, const unsigned char *rgba, int w, int h);
LGDEF void lg_window_texture_free(void *texture);
/* A window whose title bar the program draws itself. Ask before lg_window_open; afterwards
   lg_window_is_borderless() says whether the system agreed (X11 and Windows do; Wayland and
   macOS keep their own frame, so draw no window buttons there). */
LGDEF void lg_window_borderless(int borderless);
/* A panel: a dock, bar or launcher that stays at a screen edge, with other windows kept clear of it.
   Call before lg_window_open, which gives the size. x, y: where the window goes, in screen pixels from
   the top left. reserve: how many pixels from that edge other windows must leave free (0: none, the
   panel floats over them). The panel has no frame, is on every desktop and stays out of task lists.
   Called again once the window is open, it moves the panel to another edge or strip (a dock that
   changes sides), keeping its size. X11 only: on other systems the window opens as usual. */
enum { LG_PANEL_NONE = 0, LG_PANEL_LEFT, LG_PANEL_RIGHT, LG_PANEL_TOP, LG_PANEL_BOTTOM };
LGDEF void lg_window_panel(int edge, int x, int y, int reserve);
/* Move and resize the window after it is open (x, y, w, h in logical pixels; for a panel the strip it
   keeps free follows). Wayland clients cannot do this: there it does nothing. */
LGDEF void lg_window_set_rect(int x, int y, int w, int h);
/* The size of the screen in logical pixels. Returns 0 (and sets 0, 0) where this is not known. */
LGDEF int lg_window_screen_size(int *w, int *h);
/* Wake the frame loop when this descriptor is readable (up to 4; a negative fd forgets them all), for
   a program that listens to something else, such as a second X connection or a socket. Read what is
   there during the frame: while it stays readable the loop does not sleep. X11 only. */
LGDEF void lg_window_watch_fd(int fd);
/* Does the window have the keyboard focus? (A popup that closes when you click elsewhere asks this.) */
LGDEF int lg_window_focused(void);
LGDEF int lg_window_is_borderless(void);
/* For that title bar. Call lg_window_drag while the left button is being pressed on it: the
   system then moves the window (LG_EDGE_MOVE) or resizes it from an edge or corner. */
enum { LG_EDGE_MOVE, LG_EDGE_TOP_LEFT, LG_EDGE_TOP, LG_EDGE_TOP_RIGHT, LG_EDGE_RIGHT,
       LG_EDGE_BOTTOM_RIGHT, LG_EDGE_BOTTOM, LG_EDGE_BOTTOM_LEFT, LG_EDGE_LEFT };
LGDEF void lg_window_drag(int what);
LGDEF void lg_window_minimize(void);
LGDEF void lg_window_toggle_maximize(void);
LGDEF void lg_window_quit(void);        /* the next lg_window_begin_frame returns 0 */
/* The picture of the window in task bars: w * h RGBA pixels, after lg_window_open. X11 and
   Windows; on Wayland and macOS the icon comes from the .desktop file or the app bundle. */
LGDEF void lg_window_icon(const unsigned char *rgba, int w, int h);
/* A picture copied in another program, as the bytes of a PNG file (on Windows a BMP file when
   that is all there is), its length in *size. NULL when the clipboard holds none. Valid until
   the next call. */
LGDEF const void *lg_window_clipboard_picture(int *size);
#endif

/* LOGUIA_ATSPI: screen readers on Linux and BSD (Orca and others), over AT-SPI. The window
   module does all of it by itself (LOGUIA_NO_ATSPI leaves it out). With a window of your own:
       lg_atspi_open("Program", "Window title");      after lg_init: 0 when there is no desktop bus
       in your loop, wait for lg_atspi_fd() to be readable as well as for your window's events
       (ask for the fd every time: it changes once a screen reader is switched on), and then
       call lg_atspi_read(): 1 means a screen reader asked for something, so draw a frame;
       after each lg_end_frame: lg_atspi_frame(), which tells screen readers what changed;
       lg_atspi_window(x, y, scale, active) when the window moves on the screen (in pixels),
       its pixel scale changes, or it gets or loses the keyboard.
   It joins the accessibility bus only once the desktop says assistive technology is on; until
   then nothing is described and it costs nothing. LOGUIA_ACCESSIBILITY=1 in the environment
   joins anyway, LOGUIA_ACCESSIBILITY=0 never does. */
#if !defined(LOGUIA_STATIC) || defined(LOGUIA_ATSPI)
LGDEF int lg_atspi_open(const char *app_name, const char *window_title);
LGDEF void lg_atspi_title(const char *window_title);          /* the window's title changed */
LGDEF int lg_atspi_fd(void);                                  /* -1 when there is nothing to wait for */
LGDEF int lg_atspi_read(void);
LGDEF void lg_atspi_frame(void);
LGDEF void lg_atspi_window(float x, float y, float scale, int active);
LGDEF int lg_atspi_listening(void);                           /* 1 while on the accessibility bus */
LGDEF void lg_atspi_close(void);
#endif

/* ---------------------------------------------------------------- LOGUIA_FILES: choosing files */

/* A file manager for "open" and "choose a folder": favourites, pinned folders, disks and network
   mounts; columns or a list; facts and a text preview; new folder, rename, copy, cut, paste, move
   to trash (never a plain delete) and pinning. Define LOGUIA_FILES with LOGUIA_IMPLEMENTATION.
       lg_files *f = lg_files_open(0, 0);
       ...every frame, inside a window:
       int done = lg_files_show(f, 900, 520);
       if (done > 0) use(lg_files_path(f, 0));
       if (done) { lg_files_close(f); f = 0; }                                                   */
typedef struct lg_files lg_files;
enum { LG_FILES_FOLDER = 1, LG_FILES_MULTIPLE = 2, LG_FILES_SAVE = 4 };
LGDEF lg_files *lg_files_open(const char *folder, int flags);     /* folder: where to start, 0 for home */
LGDEF int lg_files_show(lg_files *f, float w, float h);          /* 0 still choosing, 1 chosen, -1 cancelled */
LGDEF int lg_files_count(const lg_files *f);                     /* how many were chosen */
LGDEF const char *lg_files_path(lg_files *f, int i);             /* UTF-8; valid until the next call */
LGDEF const char *lg_files_folder(const lg_files *f);            /* the folder being looked at */
LGDEF void lg_files_go(lg_files *f, const char *folder);
LGDEF void lg_files_close(lg_files *f);
LGDEF void lg_files_set_name(lg_files *f, const char *name);   /* LG_FILES_SAVE: the name offered */
/* Labels in another language: return the text for an English one, or 0 to keep it. */
LGDEF void lg_files_translate(const char *(*translate)(const char *english));

/* PNG pictures (define LOGUIA_PNG in the file that has LOGUIA_IMPLEMENTATION). lg_png_decode turns a PNG
   file in memory into w * h * 4 bytes of RGBA, ready for lg_window_texture; NULL if it is not a PNG
   it can read (interlaced ones are not). Give the result to lg_png_free. */
LGDEF unsigned char *lg_png_decode(const void *data, int size, int *w, int *h);
LGDEF void lg_png_free(unsigned char *rgba);
