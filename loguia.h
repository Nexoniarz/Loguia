/* Loguia - a tiny immediate-mode GUI in one C file.

   Copyright 2026 Nexoniarz
   SPDX-License-Identifier: Apache-2.0
   Licensed under the Apache License, Version 2.0. You may obtain a copy of the License at
   http://www.apache.org/licenses/LICENSE-2.0 (it is also in the LICENSE file next to this one).
   The software is distributed "AS IS", WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND.
   (The built-in font is JetBrains Mono, under the SIL Open Font License 1.1.)

   USING IT
       In every file that calls Loguia:        #include "loguia.h"
       In exactly ONE .c file, before that:    #define LOGUIA_IMPLEMENTATION

   The core knows nothing about your system. You tell it what the mouse and keyboard did,
   you describe the interface every frame, and it gives back a list of triangles to draw:

       lg_init();
       for each frame:
           lg_input_mouse_pos(x, y);  lg_input_mouse_button(0, down);  ...
           lg_begin_frame(width, height, seconds_since_last_frame);
           if (lg_begin("Hello", 20, 20, 300, 200, 0)) {
               lg_text("Some text");
               if (lg_button("Press me")) { ... }
           }
           lg_end();
           lg_end_frame();
           draw lg_get_draw_list() with whatever you like

   OPTIONAL MODULES (define next to LOGUIA_IMPLEMENTATION)
       LOGUIA_GL        lg_gl_*     draws with OpenGL 1.1 (any compatibility / legacy context)
       LOGUIA_GL3       lg_gl3_*    draws with OpenGL 3.3 core or OpenGL ES 3.0
       LOGUIA_VULKAN    lg_vk_*     draws into an application-owned Vulkan pass
       LOGUIA_METAL     lg_metal_*  draws into an application-owned Metal encoder
       LOGUIA_D3D11     lg_d3d11_*  draws into an application-owned Direct3D 11 target
       LOGUIA_D3D12     lg_d3d12_*  records drawing into an application-owned Direct3D 12 command list
       LOGUIA_GLFW      lg_glfw_*   input and timing from a GLFW window
                                    (Linux and BSD on X11 or Wayland, macOS, Windows)
       LOGUIA_SOFTWARE  lg_soft_*   draws into a plain RGBA pixel buffer, no GPU needed
       LOGUIA_WINDOW    lg_window_* a native window with no library at all: Win32 on Windows,
                                    Cocoa on macOS, X11 on Linux and BSD. Draws with LOGUIA_SOFTWARE.
       LOGUIA_WAYLAND   with LOGUIA_WINDOW on Linux and BSD: talk to Wayland directly, and use
                                    X11 only where that is not possible (LOGUIA_NO_X11 leaves X11 out)
       LOGUIA_ATSPI     lg_atspi_*  screen readers on Linux and BSD (AT-SPI, what Orca uses). On by
                                    itself with LOGUIA_WINDOW there; LOGUIA_NO_ATSPI leaves it out
       LOGUIA_SHAPING   HarfBuzz and FriBidi for shaped labels and drawing

   ACCESSIBILITY
       Every frame Loguia also builds a description of the interface: what each widget is (a
       button, a check box, a text field ...), its name, value, state and place on the screen.
       lg_access_nodes() returns it. The native window hands it to screen readers through
       AT-SPI on Linux and BSD, NSAccessibility on macOS, and UI Automation on Windows.
       LOGUIA_NO_UIA leaves the Windows bridge out. lg_access_do() lets screen readers press,
       focus, set values and text. lg_announce() says something out loud. Widgets you draw
       yourself describe themselves with lg_access_item() or lg_access_add().
       lg_style_high_contrast() and lg_set_reduced_motion() are for people who need them.

   FONTS AND LANGUAGES
       The built-in font covers Latin scripts. lg_font_load() reads any TrueType or OpenType font
       at any size, Chinese, Japanese and Korean ones too, and lg_font_fallback() chains them.
       Input methods work in every text field (lg_input_compose, lg_ime_rect; the window module
       connects them to the system).

   COMPILE-TIME SETTINGS (define before the implementation)
       LOGUIA_STATIC                 make every function static (private to one file)
       LOGUIA_MALLOC / LOGUIA_REALLOC / LOGUIA_FREE     your own allocator
       LOGUIA_ASSERT(x)              your own assert
       LOGUIA_NO_DEFAULT_FONT        leave the built-in font out; call lg_set_font yourself
       LOGUIA_NO_FONT_2X             leave out the double-size copy of the font (used on HiDPI screens)
       LOGUIA_NO_STDIO               no <stdio.h>: drops lg_textf
       LOGUIA_MAX_BOXES              windows + panels remembered at once (default 64)
       LOGUIA_STATE_SLOTS            remembered open/closed tree nodes (default 1024, power of two)
       LOGUIA_ID_STACK, LOGUIA_CLIP_STACK                nesting depth (default 32)
       LOGUIA_MAX_POPUPS             popups open inside each other (default 4)
       LOGUIA_MAX_COLUMNS            columns in a table or tracks in a layout (default 16)
       LOGUIA_MAX_LAYOUTS            nested layouts (default 8)
       LOGUIA_MAX_DOCKS              pieces the screen can be split into by docked windows (default 32)
       LOGUIA_UNDO_LEVELS            steps Ctrl+Z can take back in a text field (default 64)
       LOGUIA_GL_HEADER              the OpenGL header to include, e.g. <glad/gl.h>

   RUN-TIME SETTINGS
       lg_get_style() returns every colour and size; change any of them at any time.
       lg_font_load() reads a TrueType or OpenType font at any size; lg_set_font() switches to it.
       lg_set_clipboard() connects copy and paste.

   KEYBOARD
       Tab and Shift+Tab (or Up and Down) walk through the widgets, Enter or Space presses the
       one that is marked, Left and Right move sliders and open or close tree nodes, Escape
       closes a popup. lg_set_keyboard_nav(0) turns this off.
       In text: arrows, Home, End, PageUp, PageDown move; Shift selects; Ctrl+A, C, X, V;
       Ctrl+Z takes a change back, Ctrl+Y or Ctrl+Shift+Z brings it again.

   Colours are written 0xRRGGBBAA, for example 0xFF8800FF is opaque orange.

   Labels are also names: two widgets in one window need different labels. Text after "##"
   is part of the name but is not shown: "Delete##row1", "Delete##row2", or just "##field".
*/
#if defined(LOGUIA_WINDOW) && !defined(_WIN32) && !defined(__APPLE__) && !defined(LOGUIA_NO_ATSPI) && !defined(LOGUIA_ATSPI)
#define LOGUIA_ATSPI        /* the window module on Linux and BSD talks to screen readers */
#endif
#if defined(LOGUIA_IMPLEMENTATION) && (defined(LOGUIA_WINDOW) || defined(LOGUIA_ATSPI)) && !defined(_WIN32) && !defined(__APPLE__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE     /* LOGUIA_WINDOW reads the clock, LOGUIA_ATSPI uses sockets: with -std=c99 that needs this, before any system header */
#endif

/* ======================================================================================
   THE SOURCE
   Loguia is written as the files in src/, one per subject; src/loguia.h lists them in order.
   tools/join puts them together into the one loguia.h that people copy. To change Loguia,
   change those files (the comments in loguia.h say which part came from which), then:
       cc tools/join.c -o join && ./join          (./join --check: is loguia.h up to date?)
   While working, src/loguia.h can be included instead of loguia.h: it finds the parts.
   ====================================================================================== */
#ifndef LOGUIA_H
#define LOGUIA_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------- src/header/core.h */
#ifndef LGDEF
#if defined(LOGUIA_STATIC) && defined(__GNUC__)
#define LGDEF static __attribute__((unused))
#elif defined(LOGUIA_STATIC)
#define LGDEF static
#else
#define LGDEF extern
#endif
#endif

#define LOGUIA_VERSION "0.7.0"

/* ---------------------------------------------------------------- style */

enum {
    LG_COL_TEXT, LG_COL_TEXT_DIM,
    LG_COL_WINDOW, LG_COL_TITLE, LG_COL_TITLE_ACTIVE, LG_COL_BORDER, LG_COL_PANEL,
    LG_COL_BUTTON, LG_COL_BUTTON_HOVER, LG_COL_BUTTON_ACTIVE,
    LG_COL_FRAME, LG_COL_FRAME_HOVER,          /* text fields, sliders, checkboxes */
    LG_COL_ACCENT,                             /* check marks, slider handles, progress, focus */
    LG_COL_SELECTED, LG_COL_HOVER,             /* rows in trees and lists */
    LG_COL_SEPARATOR,
    LG_COL_SCROLLBAR, LG_COL_SCROLL_THUMB, LG_COL_SCROLL_THUMB_HOVER,
    LG_COL_TEXT_SELECT,
    LG_COL_SHADOW,                             /* under popups and tooltips */
    LG_COL_TITLE_TEXT,                         /* the words on a title bar */
    LG_COL_SELECTED_TEXT,                      /* text on a selected row, and on the menu row under the pointer */
    LG_COL_COUNT
};

/* How parts are drawn: the "material" of a look. All zero (what lg_style_dark and lg_style_light
   give) is Loguia's plain look: flat faces. A look of your own, or one of the style packs in
   styles/ (Soft, Classic), fills it in, and every button, field, check box, slider,
   list, menu, popup and tooltip follows. Colours are 0xRRGGBBAA; 0 means none. */
typedef struct lg_material {
    unsigned int outline;       /* a line just outside raised parts and fields */
    unsigned int edge;          /* the line on a raised part's own edge */
    unsigned int highlight;     /* light along the top inside edge of raised parts */
    unsigned int lowlight;      /* shade along the bottom inside edge of raised parts */
    unsigned int sheen_top;     /* laid over raised faces: this at the top ... */
    unsigned int sheen_bottom;  /* ... fading to this at the bottom */
    unsigned int inset;         /* shade inside fields, from their top edge down: they look sunk in */
    unsigned int ledge;         /* a light line under fields: the lip of the hole they sit in */
    float lift;                 /* how far the shadow under raised parts reaches, 0 for none */
    float press;                /* how far a held button's face and text sink, in pixels */
    int bevel;                  /* 1: hard 3D edges, highlight top and left, lowlight bottom and right;
                                   2: two lines deep, as on desktops of the late nineties (with light) */
    unsigned int light;         /* bevel 2: the inner light line, under the highlight */
    unsigned int title_fade;    /* the active title bar fades from LG_COL_TITLE_ACTIVE to this, left to right; 0: no fade */
    int menu_lit;               /* 1: the menu row under the pointer is lit like a selected row (LG_COL_SELECTED,
                                   LG_COL_SELECTED_TEXT); 0: it takes LG_COL_HOVER, as any row */
    int pill;                   /* 1: buttons and fields fully round at their ends */
    float motion;               /* seconds popups and menus take to open and hover takes to fade, 0: at once */
} lg_material;

enum { LG_FONT_BOLD = 1, LG_FONT_ITALIC = 2 };
typedef struct lg_style {
    unsigned int colors[LG_COL_COUNT];  /* 0xRRGGBBAA */
    float padding_x, padding_y;         /* space inside a widget, around its text */
    float spacing_x, spacing_y;         /* space between widgets */
    float window_padding;               /* space between a window's edge and its contents */
    float indent;                       /* how far tree children move right */
    float scrollbar_size;
    float border;                       /* outline thickness, 0 for none */
    float rounding;                     /* corner radius, 0 for square corners */
    float font_scale;                   /* 1 = the size the font was made for; a loaded font draws its
                                           characters again at the new size, so they stay sharp */
    float shadow;                       /* how far the shadow of popups and tooltips reaches, 0 for none */
    lg_material material;               /* how parts are drawn (see lg_material) */
    int font_face;                      /* 0: the font itself; 1 to 7: a face added by lg_font_family */
    int font_style;                     /* LG_FONT_BOLD, LG_FONT_ITALIC or both */
} lg_style;

LGDEF lg_style *lg_get_style(void);

/* A painter draws the frames and faces of the parts itself, for a look the material can't give
   (a theme written in a script, say). Each part is offered to it before it is drawn; it returns 1
   when it has drawn it, 0 for the style's own drawing. Labels, values and icons are still drawn
   on top by Loguia. */
typedef enum lg_part {
    LG_PART_BUTTON, LG_PART_CHECKBOX, LG_PART_SLIDER, LG_PART_SLIDER_KNOB, LG_PART_PROGRESS,
    LG_PART_PROGRESS_FILL, LG_PART_COMBO, LG_PART_FIELD, LG_PART_POPUP, LG_PART_TOOLTIP, LG_PART_COUNT
} lg_part;
typedef struct lg_part_state {
    lg_part part;
    float x, y, w, h;
    float hover;        /* 0 to 1: under the pointer (fading with the material's motion) */
    float open;         /* popups: 0 to 1, how far opened; combos: 1 while their list is open */
    float value;        /* sliders: where the knob is, 0 to 1; progress: how much is done */
    int held;           /* pressed down */
    int focused;        /* typing into it, or reached with the keyboard */
    int checked;        /* check boxes */
} lg_part_state;
typedef int (*lg_painter)(void *user, const lg_part_state *part);
LGDEF void lg_set_painter(lg_painter painter, void *user);
LGDEF void lg_style_dark(void);
LGDEF void lg_style_light(void);
/* For people who see poorly: pure black and white, a strong accent (yellow on black, deep blue
   on white), thick edges, no see-through colours or shadows. */
LGDEF void lg_style_high_contrast(int dark);
LGDEF void lg_set_color(int which, unsigned int rgba);
LGDEF unsigned int lg_rgba(int r, int g, int b, int a);
/* A colour between two others: amount 0 gives a, 1 gives b, 0.5 the colour halfway (alpha too). */
LGDEF unsigned int lg_mix(unsigned int a, unsigned int b, float amount);

/* ---------------------------------------------------------------- font */

/* One character in the font picture. x,y,w,h: where it is in the picture. xo,yo: where to
   put it relative to the pen (top of the line). adv: how far the pen moves afterwards. */
typedef struct lg_glyph {
    unsigned int cp;
    unsigned short x, y, w, h;
    short xo, yo;
    unsigned short adv;
} lg_glyph;

/* pixels: one byte per pixel (0 = empty, 255 = solid). The 2x2 pixels at the top-left corner
   must be 255: Loguia uses them to draw solid rectangles. Glyphs must be sorted by cp.
   Loguia keeps the pointers; the data has to stay alive. */
typedef struct lg_font {
    const unsigned char *pixels;
    int width, height;
    const lg_glyph *glyphs;
    int glyph_count;
    float line_height;
    float scale;        /* how many times bigger than normal the picture is: 2 for a font made at
                           double size for HiDPI screens. 0 means 1. */
    unsigned int version;   /* goes up whenever the picture changes: a renderer of your own uploads it again then */
    void *source;           /* a font from lg_font_load: where its characters come from. NULL otherwise */
} lg_font;

/* A font from a TrueType or OpenType file (.ttf, .otf, or the first font in a .ttc), at a size of
   `pixels`: any size, and it can be loaded again at another one while the program runs. Each
   character is drawn into the font picture the first time it is shown, so a font with tens of
   thousands of them (Chinese, Japanese, Korean) costs only what is on screen. HiDPI screens get
   it drawn sharp at their own scale. The data has to stay alive as long as the font.
   Returns NULL when the data is not a font. Use it with lg_set_font; lg_font_free when done. */
LGDEF lg_font *lg_font_load(const void *data, int size, float pixels);
#ifndef LOGUIA_NO_STDIO
LGDEF lg_font *lg_font_load_file(const char *path, float pixels);
#endif
LGDEF void lg_font_free(lg_font *font);
/* Characters that font does not have are taken from other (also from lg_font_load), at font's
   size and on its line: a Chinese font with a Latin one behind it, for example. Several can be
   chained. other has to stay alive as long as font is used; NULL takes the fallback away. */
LGDEF void lg_font_fallback(lg_font *font, lg_font *other);
/* Gives font another face under a name, for `font-family` in .css: up to seven, drawn into font's
   own picture at its size and line height. Faces named "bold", "italic" and "bold italic" (or
   "mono bold" and so on, for the family "mono") are used for bold and italic text; without them
   the letters are thickened or slanted. Both come from lg_font_load, and face has to stay alive
   as long as font is used. NULL takes the name away. Returns 0 when it cannot. */
LGDEF int lg_font_family(lg_font *font, const char *name, lg_font *face);
/* The built-in font as one that takes faces and fallbacks: use it like a loaded font, and
   lg_font_free it. NULL with LOGUIA_NO_DEFAULT_FONT or without memory. */
LGDEF lg_font *lg_font_builtin(void);

LGDEF void lg_set_font(const lg_font *font);
LGDEF const lg_font *lg_get_font(void);
LGDEF float lg_text_width(const char *text);
LGDEF float lg_line_height(void);
/* How many screen pixels one unit of the interface covers (1.5 on a screen scaled to 150 %).
   Loguia then keeps text and curves sharp: from 1.25 up it uses the double-size built-in font.
   The GLFW and window modules call this for you. */
LGDEF void lg_set_pixel_scale(float scale);

/* ---------------------------------------------------------------- setup and frames */

/* Each context has its own style, input, widgets and draw list. Create initializes a new
   context. Set selects it for subsequent calls and returns the previous one; NULL selects
   the original context. Switch on the UI thread. A frame belongs to the context it began in. */
typedef struct lg_context lg_context;
LGDEF lg_context *lg_context_create(void);
LGDEF lg_context *lg_context_get(void);
LGDEF lg_context *lg_context_set(lg_context *ctx);
/* Returns 0 for the original context, an open frame, or a context still owning a native
   window or an OpenGL font texture. Destroying the current context selects the original. */
LGDEF int lg_context_destroy(lg_context *ctx);
LGDEF void lg_init(void);
LGDEF void lg_shutdown(void);
LGDEF void lg_begin_frame(float width, float height, float dt);
LGDEF void lg_end_frame(void);
LGDEF float lg_anim(const char *id, float target, float seconds);
                                  /* a value that eases toward target, most of the way in `seconds` (fast at
                                     first, settling softly). It starts at target the first time the id is
                                     seen; while it moves, lg_wants_frame() is 1 so the host keeps drawing. */
enum { LG_EASE_LINEAR, LG_EASE_IN, LG_EASE_OUT, LG_EASE_IN_OUT, LG_EASE_SPRING };   /* SPRING overshoots, then settles */
typedef struct lg_animation {
    double when;
    float start, target, duration;
    int curve, initialized;
} lg_animation;
LGDEF float lg_ease(float progress, int curve);
/* Start with a zeroed animation. A new target starts from the value on screen.
   Keep one animation per property, and call once per frame to get the current value. */
LGDEF float lg_animate(lg_animation *animation, float target, float seconds, int curve);
LGDEF double lg_time(void);       /* seconds since lg_init, as frames have counted them */
LGDEF void lg_request_frame(void);  /* something drawn this frame moves: draw another one soon */
LGDEF int lg_wants_frame(void);   /* after lg_end_frame: 1 when the next frame would look different without
                                     any input (a popup opened this frame is shown in the next) */

/* ---------------------------------------------------------------- input */

enum {
    LG_KEY_NONE, LG_KEY_LEFT, LG_KEY_RIGHT, LG_KEY_UP, LG_KEY_DOWN, LG_KEY_HOME, LG_KEY_END,
    LG_KEY_BACKSPACE, LG_KEY_DELETE, LG_KEY_ENTER, LG_KEY_TAB, LG_KEY_ESCAPE,
    LG_KEY_CTRL, LG_KEY_SHIFT, LG_KEY_A, LG_KEY_C, LG_KEY_V, LG_KEY_X,
    LG_KEY_SPACE, LG_KEY_PAGE_UP, LG_KEY_PAGE_DOWN, LG_KEY_Z, LG_KEY_Y,
    LG_KEY_COUNT
};

LGDEF void lg_input_mouse_pos(float x, float y);
LGDEF void lg_input_mouse_button(int button, int down);     /* 0 left, 1 right, 2 middle */
LGDEF void lg_input_scroll(float dx, float dy);
LGDEF void lg_input_key(int key, int down);                 /* call again for key repeats */
LGDEF void lg_input_char(unsigned int codepoint);           /* typed text, as Unicode */
LGDEF void lg_set_clipboard(const char *(*get)(void *user), void (*set)(void *user, const char *text), void *user);
LGDEF int lg_wants_mouse(void);      /* the mouse is over the interface: don't use the click yourself */
LGDEF int lg_wants_keyboard(void);   /* a text field is being typed into, a widget is marked, or a popup is open */
LGDEF int lg_key_down(int key);      /* that key (LG_KEY_SHIFT, LG_KEY_CTRL, ...) is held now */
/* Input methods (Chinese, Japanese, Korean and others). While the user composes a word, its
   text is shown at the caret: pass it here, with the caret as a byte offset into it, and NULL
   or "" when the composing ends. The finished text arrives through lg_input_char as usual.
   lg_ime_rect says where the caret of the field being typed into is, so the system can put its
   list of candidates beside it: 0 when no field is being typed into. The window modules do both. */
LGDEF void lg_input_compose(const char *text, int caret);
LGDEF int lg_ime_rect(float *x, float *y, float *w, float *h);
LGDEF void lg_set_keyboard_nav(int on);     /* Tab / arrows / Enter between widgets; on by default */

/* ---------------------------------------------------------------- windows and panels */

enum {
    LG_WINDOW_NO_TITLE      = 1,
    LG_WINDOW_NO_MOVE       = 2,
    LG_WINDOW_NO_RESIZE     = 4,
    LG_WINDOW_NO_SCROLL     = 8,
    LG_WINDOW_NO_BACKGROUND = 16,
    LG_WINDOW_FILL          = 32,    /* always covers the whole screen, behind every other window */
    LG_WINDOW_DOCK          = 64     /* the user may dock it: see "docking" below */
};

/* x, y, w, h are only where the window starts; the user can move and resize it after that.
   lg_begin returns 0 only for a docked window that is behind another tab: nothing of it is
   shown then, so its contents may be skipped. Always call lg_end(), whatever it returned. */
LGDEF int lg_begin(const char *title, float x, float y, float w, float h, int flags);
LGDEF void lg_end(void);

/* Docking. A window made with LG_WINDOW_DOCK can be dragged by its title onto one of the
   squares that appear then: at an edge of the screen, or beside, above, below or onto (as a
   tab) a window that is already docked. Dragging its title or its tab away makes it float
   again. Windows without the flag are left alone by the mouse. Dropped onto a floating window that
   has the flag too, the two become a group that floats: the strip along its top moves it,
   its corner resizes it.
   lg_dock_window does the same from code, once, for the layout a program starts with:
       lg_dock_window("Files", NULL, LG_DOCK_LEFT, 0.2f);         a fifth of the screen, on the left
       lg_dock_window("Output", NULL, LG_DOCK_BOTTOM, 0.3f);
       lg_dock_window("Problems", "Output", LG_DOCK_TAB, 0);      a tab next to Output
   next_to: the title of another window, or NULL for the whole screen. share: the part of
   that space the window takes, 0 for the usual. LG_DOCK_NONE makes the window float.
   With NULL, LG_DOCK_TAB fills the middle that the docked windows leave free. */
enum { LG_DOCK_NONE, LG_DOCK_LEFT, LG_DOCK_RIGHT, LG_DOCK_TOP, LG_DOCK_BOTTOM, LG_DOCK_TAB };
LGDEF void lg_dock_window(const char *title, const char *next_to, int side, float share);
/* the part of the screen that docked windows and the main menu bar leave free, for your own drawing */
LGDEF void lg_dock_space(float *x, float *y, float *w, float *h);
/* Keeping the layout between runs. lg_dock_save writes what is docked where, and where the
   floating windows are, as text into buffer, and returns how long that text is: when that is
   not below capacity, it did not fit. lg_dock_load puts such a text back (after lg_init, before
   or between frames). Windows are known by their titles; keeping the text in a file is up to you. */
LGDEF int lg_dock_save(char *buffer, int capacity);
LGDEF void lg_dock_load(const char *text);

/* A scrolling area inside a window. w, h: above 0 is a size in pixels, 0 means "all the
   space that is left", below 0 means "all that is left except this much". */
LGDEF void lg_begin_panel(const char *name, float w, float h, int flags);
LGDEF void lg_end_panel(void);

/* A popup floats above everything and closes on a click outside it or on Escape.
       if (lg_button("Menu")) lg_open_popup("menu");
       if (lg_begin_popup("menu")) { if (lg_selectable("Save", 0)) save(); lg_end_popup(); }
   A selectable row closes the popup it is in. Call lg_end_popup() only when begin returned 1. */
LGDEF void lg_open_popup(const char *name);         /* appears at the mouse */
/* appears with its top-left corner at x, y (under a button, for example), moved in to fit the screen */
LGDEF void lg_open_popup_at(const char *name, float x, float y);
LGDEF int lg_begin_popup(const char *name);
LGDEF void lg_end_popup(void);
LGDEF void lg_close_popup(void);                    /* closes the popup being filled */
LGDEF void lg_close_popups(void);                   /* closes every open popup, from anywhere */
LGDEF void lg_tooltip(const char *text);            /* shown while the mouse rests on the last widget */

/* Menus. A menu bar belongs to the window it is called in, right after lg_begin. Called
   outside every window it is the main menu bar along the top of the screen.
       if (lg_begin_menu_bar()) {
           if (lg_begin_menu("File")) {
               if (lg_menu_item("Open...", "Ctrl+O", 0)) open();
               if (lg_begin_menu("Recent")) { ...; lg_end_menu(); }       a menu inside a menu
               lg_end_menu();
           }
           lg_end_menu_bar();
       }
   Call an end function only when its begin returned 1. lg_begin_menu and lg_menu_item also
   work inside any popup. shortcut is only shown (it may be NULL); checked draws a check mark. */
LGDEF int lg_begin_menu_bar(void);
LGDEF void lg_end_menu_bar(void);
LGDEF int lg_begin_menu(const char *label);
LGDEF void lg_end_menu(void);
LGDEF int lg_menu_item(const char *label, const char *shortcut, int checked);       /* 1 when picked */

/* A table: lg_table_next() moves to the next cell (call it before every cell, the first too)
   and starts a new row by itself. widths has one number per column: a width in pixels, or 0
   to share what is left; NULL makes all columns equal. */
enum {
    LG_TABLE_BORDERS = 1,
    LG_TABLE_STRIPES = 2,
    LG_TABLE_HEADER  = 4,     /* the first row is a heading */
    LG_TABLE_RESIZE  = 8,     /* the user can drag the lines between the columns */
    LG_TABLE_SORT    = 16     /* a click on a heading picks the column to sort by (with LG_TABLE_HEADER) */
};
LGDEF void lg_begin_table(const char *name, int columns, const float *widths, int flags);
LGDEF void lg_table_next(void);
LGDEF void lg_end_table(void);
/* Inside a table with LG_TABLE_SORT: the column the user picked and which way. Returns 0 while
   none is picked. Loguia only remembers the choice: put your rows in that order yourself. */
LGDEF int lg_table_sort(int *column, int *descending);

/* ---------------------------------------------------------------- layout */

LGDEF void lg_same_line(void);                 /* put the next widget right of the last one */
LGDEF void lg_set_next_width(float w);         /* same meaning as a panel's w */
/* The next widget takes the keyboard, as if Tab had come to it: a text field starts typing.
   Call it once (when a window opens, for example), not every frame. */
LGDEF void lg_set_keyboard_focus_here(void);
LGDEF void lg_set_next_height(float h);        /* the next widget's height in pixels; its text stays centred */
/* Puts the next widget at x, y on the screen instead of below the last one. The widgets after
   it follow on from there as usual: lg_same_line() continues the same row. */
LGDEF void lg_set_cursor(float x, float y);
LGDEF void lg_spacing(float height);
LGDEF void lg_indent(float w);                 /* 0 = the style's indent */
LGDEF void lg_unindent(float w);
LGDEF void lg_separator(void);
LGDEF float lg_available_width(void);

typedef struct lg_rect { float x, y, w, h; } lg_rect;
enum { LG_HORIZONTAL, LG_VERTICAL };
/* Positive tracks are pixels, zero shares the leftover space, and negative tracks are
   proportional shares (-2 gets twice what 0 or -1 gets). NULL means equal tracks. */
LGDEF int lg_layout_split(lg_rect area, int axis, int count, const float *tracks, float gap, lg_rect *cells);
/* Reserve space in the current window or panel. Step into each cell with lg_layout_next.
   The cells clip their contents and can contain other layouts. Zero dimensions fill the
   space left, as for panels. Finish a successful begin with lg_layout_end. */
LGDEF int lg_layout_begin(const char *id, int axis, float w, float h, int count, const float *tracks, float gap);
LGDEF int lg_layout_next(void);
LGDEF void lg_layout_end(void);

LGDEF void lg_push_id(int n);                  /* use in loops, so repeated labels stay distinct */
LGDEF void lg_push_id_str(const char *s);
LGDEF void lg_pop_id(void);

/* ---------------------------------------------------------------- widgets */

enum { LG_TREE_LEAF = 1, LG_TREE_SELECTED = 2, LG_TREE_DEFAULT_OPEN = 4, LG_TREE_OPEN_ON_ARROW = 8 };
enum { LG_INPUT_CHANGED = 1, LG_INPUT_ENTER = 2 };
enum {
    LG_EDIT_WRAP            = 1,     /* long lines are folded to the width of the editor */
    LG_EDIT_READ_ONLY       = 2,     /* the text can be selected and copied, not changed */
    LG_EDIT_NO_LINE_NUMBERS = 4,
    LG_EDIT_PASSWORD        = 8,     /* one-line fields: every character shows as a dot, nothing is copied */
    LG_EDIT_KEEP_FOCUS      = 16     /* one-line fields: Enter leaves the keyboard in the field, as in a search box */
};

LGDEF void lg_text(const char *text);
LGDEF void lg_text_colored(unsigned int rgba, const char *text);
LGDEF void lg_text_wrapped(const char *text);
#ifndef LOGUIA_NO_STDIO
LGDEF void lg_textf(const char *fmt, ...);
#endif
LGDEF int lg_button(const char *label);                              /* 1 when clicked */
LGDEF int lg_checkbox(const char *label, int *value);                /* 1 when changed */
LGDEF int lg_radio(const char *label, int *selection, int choice);    /* radio buttons share the same selection */
LGDEF int lg_toggle(const char *label, int *value);                   /* an on/off switch */
LGDEF int lg_spin_int(const char *label, int *value, int min, int max, int step);
/* Drag the divider or use the arrow keys. first_size is the width or height of the first
   pane, in pixels. Both output rectangles are optional. */
LGDEF int lg_splitter(const char *id, lg_rect area, int axis, float *first_size, float first_min, float second_min,
                      lg_rect *first, lg_rect *second);
LGDEF void lg_begin_toolbar(const char *name);
LGDEF int lg_toolbar_button(const char *label);
LGDEF void lg_toolbar_separator(void);
LGDEF void lg_end_toolbar(void);
/* Only lay out the rows between first and end (end is exclusive). row_height includes any
   gap between rows. Call lg_virtual_list_row before drawing each row, and end after begin. */
LGDEF int lg_virtual_list_begin(const char *name, int count, float row_height, float w, float h, int *first, int *end);
LGDEF void lg_virtual_list_row(int row);
LGDEF void lg_virtual_list_end(void);
typedef const char *(*lg_list_text)(int row, void *user);
/* A scrolling list with a single selected row. text is called only for visible rows. */
LGDEF int lg_list_view(const char *name, int count, int *selected, lg_list_text text, void *user, float w, float h);
/* Sliders: 1 when the value changed. A click on the number (or Enter) lets the user type
   one instead; what was typed is kept between lo and hi. */
LGDEF int lg_slider(const char *label, float *value, float lo, float hi);
LGDEF int lg_slider_int(const char *label, int *value, int lo, int hi);
LGDEF int lg_input_text(const char *label, char *buffer, int capacity);   /* LG_INPUT_* bits */
/* LG_EDIT_* flags for the next text field only: lg_set_next_edit_flags(LG_EDIT_KEEP_FOCUS). */
LGDEF void lg_set_next_edit_flags(int flags);
/* A right click on a text field opens its menu: Undo, Cut, Copy, Paste, Delete, Select all.
   Its words, in that order, for another language (Loguia keeps the pointers; NULL: English). */
LGDEF void lg_set_edit_menu_words(const char *const words[6]);
/* The same, showing hint in a quiet colour while the field is empty: "Search", "Your name". */
LGDEF int lg_input_text_hint(const char *label, const char *hint, char *buffer, int capacity);
/* A field for a password: the text shows as dots, it cannot be copied or cut, and no undo copy
   of it is kept. hint may be 0. Showing the same label with lg_input_text_hint reveals the text. */
LGDEF int lg_input_password(const char *label, const char *hint, char *buffer, int capacity);
/* An editor for text with many lines, with line numbers and undo. w, h as for a panel.
   The label is only its name. flags: LG_EDIT_* (0 for none). Returns LG_INPUT_CHANGED or 0. */
LGDEF int lg_input_text_multiline(const char *label, char *buffer, int capacity, float w, float h, int flags);
/* A drop-down list: 1 when another item was picked. */
LGDEF int lg_combo(const char *label, int *current, const char *const *items, int count);
/* A drop-down with your own contents: when it returns 1, fill it and call lg_end_popup(). */
LGDEF int lg_begin_combo(const char *label, const char *preview);
/* A row of tabs: 1 when another tab was picked. Show what belongs to labels[*current] below it. */
LGDEF int lg_tabs(const char *name, const char *const *labels, int count, int *current);
LGDEF int lg_selectable(const char *label, int selected);            /* 1 when clicked */
LGDEF void lg_progress(float fraction, const char *text);            /* text may be NULL */
LGDEF int lg_header(const char *label, int default_open);            /* 1 while open */
LGDEF void lg_image(void *texture, float w, float h);

/* Returns 1 when the node is open: then show its children and call lg_tree_end().
   A leaf always returns 0. */
LGDEF int lg_tree_begin(const char *label, int flags);
LGDEF void lg_tree_end(void);

/* About the widget that was just made. */
LGDEF int lg_item_hovered(void);
LGDEF int lg_item_clicked(void);     /* the mouse button went down on it this frame */
LGDEF int lg_item_active(void);      /* it is being held or dragged */
LGDEF int lg_item_focused(void);     /* it has the keyboard: a text field being typed into */
LGDEF void lg_item_rect(float *x, float *y, float *w, float *h);     /* where it is on screen */

/* ---------------------------------------------------------------- making your own widgets */

LGDEF void lg_reserve(float w, float h, float *x, float *y);         /* take space in the layout */
LGDEF int lg_interact(const char *name, float x, float y, float w, float h);   /* 1 when clicked */
LGDEF void lg_draw_rect(float x, float y, float w, float h, unsigned int rgba);
LGDEF void lg_draw_rounded(float x, float y, float w, float h, float radius, unsigned int rgba);
LGDEF void lg_draw_outline(float x, float y, float w, float h, float thickness, unsigned int rgba);
/* The edge of a box with round corners, thickness pixels wide along the inside of it. */
LGDEF void lg_draw_rounded_outline(float x, float y, float w, float h, float radius, float thickness, unsigned int rgba);
LGDEF void lg_push_clip(float x, float y, float w, float h);   /* drawing stays inside, and inside the clip around it */
LGDEF void lg_pop_clip(void);
LGDEF void lg_draw_line(float x0, float y0, float x1, float y1, float thickness, unsigned int rgba);
LGDEF void lg_draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int rgba);
/* Part of a circle's edge, from angle `from` to angle `to` in degrees: 0 points right and the
   angle grows clockwise on screen (90 points down), so 0 to 360 is the whole ring. */
LGDEF void lg_draw_arc(float cx, float cy, float radius, float from, float to, float thickness, unsigned int rgba);
LGDEF void lg_draw_circle(float cx, float cy, float radius, unsigned int rgba);     /* filled */
/* A line through count points (x, y, x, y, ...), not closed. Lines, arcs, circles and
   triangles all have soft edges, so slanted and round shapes do not look like stairs. */
LGDEF void lg_draw_polyline(const float *points, int count, float thickness, unsigned int rgba);
/* A box whose colour goes from top to bottom, square or with round corners. */
LGDEF void lg_draw_gradient(float x, float y, float w, float h, unsigned int top, unsigned int bottom);
LGDEF void lg_draw_rounded_gradient(float x, float y, float w, float h, float radius, unsigned int top, unsigned int bottom);
/* The soft shadow of a box: rgba under the box, fading out over size pixels around it. Draw it
   before the box. Popups and tooltips get one by themselves: see lg_style.shadow. */
LGDEF void lg_draw_shadow(float x, float y, float w, float h, float radius, float size, unsigned int rgba);
LGDEF void lg_draw_text(float x, float y, const char *text, unsigned int rgba);
LGDEF void lg_draw_image(void *texture, float x, float y, float w, float h, unsigned int rgba);
LGDEF void lg_mouse(float *x, float *y);
LGDEF float lg_mouse_wheel(void);              /* wheel notches this frame, up positive; 0 once a scroll box used them */
LGDEF int lg_mouse_pressed(int button);        /* the button went down this frame */
LGDEF int lg_mouse_released(int button);       /* the button came up this frame: the end of a click or a drag */
LGDEF int lg_mouse_down(int button);           /* the button is held now */
/* Popups, menus, drop-down lists and tooltips float above everything else. This gives the
   rectangle around all of them drawn this frame (call it after the frame is described), or
   returns 0 when there were none. Useful when part of your screen is covered by something
   Loguia cannot draw over, such as another program's window: show this part above it. */
LGDEF int lg_overlay_rect(float *x, float *y, float *w, float *h);
/* -------- src/header/access.h */
/* ---------------------------------------------------------------- accessibility */
/* Screen readers, and other help for people who cannot see the screen or use a mouse. While
   lg_access_enable(1) is on (the window module turns it on when a screen reader may listen),
   every frame also describes itself as a tree of nodes: what each part is (a button, a check
   box, a slider, ...), what it is called, its value, its state and where it is. A bridge reads
   the tree after lg_end_frame and tells the system. The native window module uses AT-SPI
   on Linux and BSD, NSAccessibility on macOS, and UI Automation on Windows. What a screen
   reader asks for (press this, put the keyboard there, set this value) comes back through
   lg_access_do and happens in the next frame, as if the user had done it.
   Every widget describes itself. Widgets of your own made with lg_interact are buttons until
   you say otherwise with lg_access_item; parts that are only drawn are added with lg_access_add. */
enum {
    LG_ROLE_NONE, LG_ROLE_WINDOW, LG_ROLE_DIALOG, LG_ROLE_PANEL, LG_ROLE_GROUP, LG_ROLE_TOOLBAR, LG_ROLE_STATUS,
    LG_ROLE_LABEL, LG_ROLE_HEADING, LG_ROLE_LINK, LG_ROLE_IMAGE, LG_ROLE_SEPARATOR,
    LG_ROLE_BUTTON, LG_ROLE_TOGGLE_BUTTON, LG_ROLE_CHECKBOX, LG_ROLE_RADIO, LG_ROLE_SLIDER, LG_ROLE_PROGRESS,
    LG_ROLE_TEXT_FIELD, LG_ROLE_PASSWORD_FIELD, LG_ROLE_TEXT_EDITOR, LG_ROLE_COMBO_BOX,
    LG_ROLE_LIST, LG_ROLE_LIST_ITEM, LG_ROLE_MENU_BAR, LG_ROLE_MENU, LG_ROLE_MENU_ITEM, LG_ROLE_CHECK_MENU_ITEM,
    LG_ROLE_POPUP, LG_ROLE_TOOLTIP, LG_ROLE_TAB_LIST, LG_ROLE_TAB, LG_ROLE_TABLE, LG_ROLE_CELL, LG_ROLE_COLUMN_HEADER,
    LG_ROLE_TREE, LG_ROLE_TREE_ITEM, LG_ROLE_EXPANDER, LG_ROLE_DOCUMENT, LG_ROLE_SPIN_BUTTON, LG_ROLE_SPLITTER,
    LG_ROLE_COUNT
};
enum {      /* lg_access_node.state */
    LG_ACCESS_FOCUSABLE  = 1 << 0,  LG_ACCESS_FOCUSED   = 1 << 1,  LG_ACCESS_CHECKABLE = 1 << 2,
    LG_ACCESS_CHECKED    = 1 << 3,  LG_ACCESS_SELECTABLE = 1 << 4, LG_ACCESS_SELECTED  = 1 << 5,
    LG_ACCESS_EXPANDABLE = 1 << 6,  LG_ACCESS_EXPANDED  = 1 << 7,  LG_ACCESS_EDITABLE  = 1 << 8,
    LG_ACCESS_MULTILINE  = 1 << 9,  LG_ACCESS_READ_ONLY = 1 << 10, LG_ACCESS_HIDDEN    = 1 << 11,     /* not shown at all: a tab behind another */
    LG_ACCESS_OFFSCREEN  = 1 << 12, /* scrolled out of sight */      LG_ACCESS_HAS_POPUP = 1 << 13,
    LG_ACCESS_ACTIVE     = 1 << 14, /* the window in front */        LG_ACCESS_DISABLED  = 1 << 15,
    LG_ACCESS_PRESSED    = 1 << 16, LG_ACCESS_MODAL     = 1 << 17,  LG_ACCESS_REQUIRED  = 1 << 18,
    LG_ACCESS_INVALID    = 1 << 19, /* what was typed is not right */ LG_ACCESS_BUSY = 1 << 20
};
enum {      /* lg_access_node.changes: what is different from the frame before */
    LG_ACCESS_NEW = 1, LG_ACCESS_NAME_CHANGED = 2, LG_ACCESS_TEXT_CHANGED = 4, LG_ACCESS_VALUE_CHANGED = 8,
    LG_ACCESS_STATE_CHANGED = 16, LG_ACCESS_CARET_MOVED = 32, LG_ACCESS_CHILDREN_CHANGED = 64,
    LG_ACCESS_DESCRIPTION_CHANGED = 128, LG_ACCESS_MOVED = 256
};
enum {      /* what lg_access_do asks for */
    LG_ACCESS_PRESS = 1,        /* as a click, or Enter: a button presses, a check box flips, a menu opens */
    LG_ACCESS_FOCUS,            /* the keyboard goes there (a text field starts typing) */
    LG_ACCESS_SET_VALUE,        /* a slider takes `value` */
    LG_ACCESS_SET_TEXT,         /* a text field takes `text` */
    LG_ACCESS_SET_CARET,        /* the caret of the text field being typed into goes to character `value` */
    LG_ACCESS_SHOW,             /* scrolled into view */
    LG_ACCESS_SET_EXPANDED      /* open when value is nonzero, close when it is zero */
};
typedef struct lg_access_node {
    unsigned int id;            /* the same from frame to frame while the part is there */
    int parent;                 /* the node it is inside, as an index into the list; -1 at the top */
    int role, state, changes;   /* LG_ROLE_*, LG_ACCESS_* state bits, LG_ACCESS_*_CHANGED bits */
    int depth;                  /* 0 for windows */
    float x, y, w, h;           /* where it is, in the interface's own units (as lg_begin_frame's size) */
    const char *name;           /* a button's words, a field's label or hint, a window's title ("" when none) */
    const char *description;    /* more about it: its tooltip */
    const char *text;           /* a text field's text (dots for a password), a combo box's choice, a slider's number */
    const char *shortcut;       /* a menu item's keys, such as "Ctrl+O" */
    float value, min, max, step;    /* sliders and progress bars */
    int caret, selection;       /* text with the keyboard in it: the caret and the other end of the selection, in characters */
    int level;                  /* tree items: 1 at the top */
    int row, column;            /* table cells, from 0 */
} lg_access_node;
LGDEF void lg_access_enable(int on);
LGDEF int lg_access_enabled(void);
/* After lg_end_frame: this frame's nodes, every parent before its children. */
LGDEF const lg_access_node *lg_access_nodes(int *count);
/* After lg_end_frame: the ids of nodes that were there the frame before and are gone now, and
   the ids of the nodes they were inside (0 at the top). Either pointer may be NULL. */
LGDEF int lg_access_removed(const unsigned int **ids, const unsigned int **parents);
/* After lg_end_frame: the node with that id as it was the frame before, or NULL (what text was typed, say). */
LGDEF const lg_access_node *lg_access_before(unsigned int id);
LGDEF int lg_access_find(unsigned int id);      /* the index of the node with that id, or -1 */
LGDEF int lg_access_focus(void);                /* the node the keyboard is on, or -1 */
/* What a screen reader asked for (LG_ACCESS_PRESS, ...): it happens in the next frame, so draw
   one. value is for LG_ACCESS_SET_VALUE, LG_ACCESS_SET_CARET and LG_ACCESS_SET_EXPANDED.
   text is for LG_ACCESS_SET_TEXT. */
LGDEF void lg_access_do(unsigned int id, int action, float value, const char *text);
/* Select text in the next frame, from character start to character end. Equal endpoints move the caret. */
LGDEF void lg_access_select_text(unsigned int id, int start, int end);
LGDEF int lg_access_waiting(void);              /* lg_access_do asked for something that a frame has not done yet */
/* Something a screen reader should say now, without moving the keyboard: "Saved", "3 results".
   urgent: interrupt what it is saying. lg_access_announcement gives it after lg_end_frame. */
LGDEF void lg_announce(const char *text, int urgent);
LGDEF const char *lg_access_announcement(int *urgent);
/* Describing widgets of your own, right after making one: */
LGDEF void lg_access_item(int role, const char *name, int state);         /* what it is (state: LG_ACCESS_* bits) */
LGDEF void lg_access_value(float value, float lo, float hi, const char *text);
LGDEF void lg_access_description(const char *text);
/* A part that is only drawn (no lg_interact): a picture, a status line. Returns its node's index. */
LGDEF int lg_access_add(int role, const char *name, float x, float y, float w, float h, int state);
/* Everything described between these is inside a group: a toolbar, a list of your own. */
LGDEF void lg_access_begin_group(int role, const char *name, float x, float y, float w, float h);
LGDEF void lg_access_end_group(void);
/* Less movement: no easing, fading or unrolling, everything is at once where it goes (for
   people whom motion makes ill). Animations of your own can ask lg_reduced_motion(). */
LGDEF void lg_set_reduced_motion(int on);
LGDEF int lg_reduced_motion(void);
/* -------- src/header/drag.h */
/* ---------------------------------------------------------------- drag and drop */

/* Drag and drop, inside the program and between programs. What is dragged is offered as one
   or more types: MIME names like "text/plain" and "text/uri-list" (files, one file:// address
   per line, as file managers drag them), or a name of your own ("application/x-my-row") for
   things only your program understands. With LOGUIA_WINDOW, drags go to and come from other
   programs too, in each system's own way: XDND on X11, the data device on Wayland, OLE on
   Windows, the dragging pasteboard on macOS.
       lg_selectable(name, 0);
       if (lg_begin_drag(0)) {                                 the row is being dragged
           lg_drag_offer("application/x-my-row", &index, sizeof index);
           lg_drag_offer("text/plain", name, -1);              -1: a text, up to its 0
           lg_drag_label(name);                                drawn next to the pointer
           lg_end_drag();
       }
       lg_selectable(other, 0);
       if (lg_begin_drop()) {                                  something is dragged over it
           const lg_payload *p = lg_accept_drop("application/x-my-row", 0);
           if (p && p->dropped) move_row(*(const int *)p->data);
           lg_end_drop();
       } */
enum {
    LG_DROP_COPY = 1, LG_DROP_MOVE = 2,     /* what a drop did (lg_drag_ended) or does (lg_accept_drop's flags) */
    LG_DRAG_MOVE = 2,                       /* lg_begin_drag: the thing may be moved away, not only copied */
    LG_DRAG_AT_ONCE = 4,                    /* lg_begin_drag: starts as soon as the mouse is held, not after it moved a little */
    LG_DROP_NO_OUTLINE = 8                  /* lg_accept_drop: no outline around the target */
};
typedef struct lg_payload {
    const char *type;
    const void *data;   /* NULL while a drag from another program is still in the air: its data comes when it is let go */
    int size;           /* bytes in data (a text's ends with a 0 not counted here) */
    int dropped;        /* 1 in the frame it was let go here: now is the time to take it */
    int outside;        /* it came from another program */
    int action;         /* LG_DROP_COPY or LG_DROP_MOVE */
} lg_payload;
LGDEF int lg_begin_drag(int flags);                         /* after a widget: 1 while it is dragged; then lg_end_drag */
LGDEF void lg_drag_offer(const char *type, const void *data, int size);   /* the best type first; size -1: a text */
LGDEF void lg_drag_label(const char *text);                 /* a label that follows the pointer (lg_draw_* work too) */
LGDEF void lg_end_drag(void);
LGDEF int lg_drag_ended(void);                              /* after the source widget, once: LG_DROP_COPY or LG_DROP_MOVE when it was dropped and taken */
LGDEF int lg_dragging(const char *type);                    /* something offering this type (0: anything) is being dragged */
LGDEF int lg_begin_drop(void);                              /* after a widget: 1 while a drag is over it; then lg_end_drop */
LGDEF int lg_begin_drop_rect(float x, float y, float w, float h);     /* the same for any part of the window */
LGDEF const lg_payload *lg_accept_drop(const char *type, int flags);  /* when the drag offers it: what it is; NULL otherwise */
LGDEF void lg_end_drop(void);
/* For window code of your own (LOGUIA_WINDOW does this itself). A drag from another program:
   lg_input_drag_enter with the types it offers, the pointer with lg_input_mouse_pos; after each
   frame lg_drop_wanted says which type the target under the pointer takes (tell the other
   program: it may be let go or not); once let go, fetch that type's data and pass it to
   lg_input_drop, and the target takes it in the next frame. A drag from here that leaves the
   window: lg_drag_types and lg_drag_data say what it offers; call lg_drag_outside when it
   goes to other programs, and lg_drag_outside_done with what became of it. */
LGDEF void lg_input_drag_enter(const char *const *types, int count);
LGDEF void lg_input_drag_leave(void);
LGDEF const char *lg_drop_wanted(int *action);
LGDEF void lg_input_drop(const char *type, const void *data, int size);
LGDEF int lg_drag_types(const char **types, int max);       /* 0 when nothing is dragged from here */
LGDEF const void *lg_drag_data(const char *type, int *size);
LGDEF int lg_drag_allows_move(void);
LGDEF void lg_drag_outside(void);
LGDEF void lg_drag_returned(void);                          /* it came back over the window: Loguia's own targets take it again */
LGDEF void lg_drag_outside_done(int action);                /* 0: nobody took it */
/* -------- src/header/output.h */
/* ---------------------------------------------------------------- output */

typedef struct lg_vertex { float x, y, u, v; unsigned char r, g, b, a; } lg_vertex;

/* Draw index_count indices starting at first_index, only inside the clip rectangle.
   texture is NULL for the font picture, otherwise what you gave to lg_image. */
typedef struct lg_cmd {
    float clip_x, clip_y, clip_w, clip_h;
    void *texture;
    unsigned int first_index, index_count;
} lg_cmd;

typedef struct lg_draw_list {
    const lg_vertex *vertices;  int vertex_count;
    const unsigned int *indices; int index_count;     /* triangles */
    const lg_cmd *cmds;         int cmd_count;        /* in drawing order */
} lg_draw_list;

LGDEF const lg_draw_list *lg_get_draw_list(void);     /* valid after lg_end_frame */
/* -------- src/header/modules.h */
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
LGDEF int lg_window_begin_frame(void);                         /* 0 once the window was closed */
LGDEF void lg_window_end_frame(unsigned int background_rgba);
LGDEF void lg_window_close(void);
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
/* -------- src/header/retained.h */
/* Retained mode: keep widgets in a tree and draw it with the immediate-mode core. */
typedef struct lg_retained lg_retained;
typedef struct lg_node lg_node;

typedef enum lg_node_kind {
    LG_NODE_WINDOW = 1, LG_NODE_PANEL, LG_NODE_TREE,
    LG_NODE_LABEL, LG_NODE_WRAPPED_LABEL, LG_NODE_BUTTON, LG_NODE_CHECKBOX,
    LG_NODE_SLIDER, LG_NODE_INPUT, LG_NODE_EDITOR, LG_NODE_SELECTABLE,
    LG_NODE_PROGRESS, LG_NODE_SEPARATOR, LG_NODE_CUSTOM,
    LG_NODE_ROW,        /* its children side by side, sharing the width; a child with its own w keeps it */
    LG_NODE_COLUMN      /* its children one under another, as one block */
} lg_node_kind;

typedef struct lg_node_desc {
    lg_node_kind kind;
    const char *label;           /* copied when the node is added */
    int flags;                  /* LG_WINDOW_* for windows and panels, LG_TREE_* for trees,
                                  LG_EDIT_* for text fields and editors */
    float x, y, w, h;            /* initial window rectangle; for other nodes a size, 0 = their own */
    float min, max;              /* slider range */
    int capacity;               /* text capacity in bytes, including the terminator; 0 = 4096 */
    int same_line;              /* put this node to the right of the previous widget */
    void (*draw)(void *user);   /* LG_NODE_CUSTOM: issue immediate-mode calls inside the window */
    void *user;
} lg_node_desc;

enum { LG_NODE_ACTIVATED = 1, LG_NODE_CHANGED = 2, LG_NODE_SUBMITTED = 4 };

LGDEF lg_retained *lg_retained_create(void);
LGDEF void lg_retained_destroy(lg_retained *tree);                /* frees the entire tree */
/* Append a node. Parent is NULL for a root, or a window, panel, tree, row or column node. A tree can
   contain windows at the root, or widgets to draw inside an immediate-mode window. */
LGDEF lg_node *lg_node_add(lg_retained *tree, lg_node *parent, const lg_node_desc *desc);
LGDEF int lg_node_remove(lg_node *node);                          /* frees the node and its children */
/* Move within one tree. Pass NULL for before to append to the new parent's children. */
LGDEF int lg_node_move(lg_node *node, lg_node *parent, lg_node *before);
LGDEF int lg_node_set_visible(lg_node *node, int visible);        /* hides or shows the whole branch */
LGDEF int lg_node_set_label(lg_node *node, const char *label);     /* keeps the same widget ID */
LGDEF int lg_node_set_class(lg_node *node, const char *classes);  /* names for .class selectors, spaces between */
/* The text of an input field or editor, owned by the node. Copy it to keep it after changes. */
LGDEF const char *lg_node_text(const lg_node *node);
LGDEF int lg_node_set_text(lg_node *node, const char *text);       /* 0 if it will not fit */
/* Value of a checkbox, tree or selectable (0 or 1), slider, or progress bar (0 to 1). */
LGDEF float lg_node_value(const lg_node *node);
LGDEF int lg_node_set_value(lg_node *node, float value);
LGDEF int lg_node_events(const lg_node *node);                   /* LG_NODE_* event bits from the last draw */
/* Call once between lg_begin_frame and lg_end_frame. For widget roots, call inside a
   window or panel. Draws what fits the core's box and nesting limits and returns 0
   if it could not draw the full tree. Change the tree outside this call. */
LGDEF int lg_retained_draw(lg_retained *tree);

/* .ui files (JSON, see UI-FORMAT.md) build a tree. NULL on a mistake, with its line in error. */
LGDEF lg_retained *lg_ui_load(const char *json, char *error, int error_size);
LGDEF lg_node *lg_ui_find(const lg_retained *tree, const char *id);     /* the node with that "id", or NULL */
/* Give a tree a style sheet (.css text, see UI-FORMAT.md), replacing the one before; NULL takes
   it off. 0 on a mistake: the line is in error and the old sheet stays. */
LGDEF int lg_ui_style(lg_retained *tree, const char *css, char *error, int error_size);
#ifndef LOGUIA_NO_STDIO
LGDEF lg_retained *lg_ui_load_file(const char *path, char *error, int error_size);
/* Call now and then to pick up edits: 1 *tree was replaced (look your nodes up again), 0 the file
   is unchanged, -1 it could not be read or has a mistake (*tree stays as it was). */
LGDEF int lg_ui_reload_file(lg_retained **tree, const char *path, char *error, int error_size);
/* lg_ui_style from a file. Call it again whenever you like: 1 applied, 0 unchanged, -1 failed. */
LGDEF int lg_ui_style_file(lg_retained *tree, const char *path, char *error, int error_size);
#endif

/* The same .css on immediate-mode widgets. Load a sheet, set it, and the widget calls that follow
   are styled by it: windows, panels, trees, text, buttons, checkboxes, sliders, inputs,
   selectables, progress bars and separators. `#name` matches the label, or what follows ## in it. */
typedef struct lg_stylesheet lg_stylesheet;
LGDEF lg_stylesheet *lg_stylesheet_load(const char *css, char *error, int error_size);  /* NULL on a mistake */
LGDEF void lg_stylesheet_free(lg_stylesheet *sheet);   /* take it off other contexts first */
LGDEF void lg_set_stylesheet(lg_stylesheet *sheet);    /* of this context, between frames or widgets; NULL: none */
LGDEF void lg_set_next_class(const char *classes);     /* for the next widget: "primary wide" */

#ifdef __cplusplus
}
#endif
#endif /* LOGUIA_H */

/* -------- src/header/gpu.h */
/* Native drawing API types are only needed when the corresponding module is enabled. */
#if defined(LOGUIA_VULKAN) && !defined(LOGUIA_VULKAN_DECLARED)
#define LOGUIA_VULKAN_DECLARED
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_vk lg_vk;
typedef struct lg_vk_texture lg_vk_texture;
typedef struct lg_vk_info {
    VkPhysicalDevice physical_device;
    VkDevice device;
    VkRenderPass render_pass;          /* compatible render pass, or VK_NULL_HANDLE for Vulkan 1.3 dynamic rendering */
    uint32_t subpass;
    VkFormat color_format, depth_format, stencil_format;  /* dynamic rendering only */
    VkSampleCountFlagBits samples;     /* zero means VK_SAMPLE_COUNT_1_BIT */
    unsigned int frames_in_flight;    /* at least one, each slot stays in use until its fence signals */
    unsigned int max_textures;        /* zero reserves room for 64 user images */
} lg_vk_info;
LGDEF lg_vk *lg_vk_create(const lg_vk_info *info);
/* After lg_end_frame, upload outside the pass. Draw inside that pass using the same frame slot
   and draw list. Reuse a slot only after its GPU work completes. */
LGDEF VkResult lg_vk_prepare(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer);
LGDEF void lg_vk_render(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer, int framebuffer_w, int framebuffer_h);
/* Call after dropping a prepared command buffer without submitting it. */
LGDEF void lg_vk_discard(lg_vk *renderer, unsigned int slot);
/* Use the returned handle as lg_image's texture. Keep the view and sampler alive and in
   the supplied layout while commands use them. A null sampler uses Loguia's linear sampler. */
LGDEF lg_vk_texture *lg_vk_texture_create(lg_vk *renderer, VkImageView view, VkSampler sampler, VkImageLayout layout);
LGDEF void lg_vk_texture_destroy(lg_vk *renderer, lg_vk_texture *texture);
LGDEF void lg_vk_destroy(lg_vk *renderer);    /* after all its GPU work completes */

#ifdef __cplusplus
}
#endif
#endif

#if defined(LOGUIA_D3D11) && !defined(LOGUIA_D3D11_DECLARED)
#define LOGUIA_D3D11_DECLARED
#include <d3d11.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_d3d11 lg_d3d11;
/* Bind the render target on context before drawing. lg_image takes an ID3D11ShaderResourceView*.
   Rebind your pipeline state before drawing more with the same context. */
LGDEF lg_d3d11 *lg_d3d11_create(ID3D11Device *device);
LGDEF int lg_d3d11_render(lg_d3d11 *renderer, ID3D11DeviceContext *context, int framebuffer_w, int framebuffer_h);
LGDEF void lg_d3d11_destroy(lg_d3d11 *renderer);

#ifdef __cplusplus
}
#endif
#endif

#if defined(LOGUIA_D3D12) && !defined(LOGUIA_D3D12_DECLARED)
#define LOGUIA_D3D12_DECLARED
#include <d3d12.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_d3d12 lg_d3d12;
typedef struct lg_d3d12_texture lg_d3d12_texture;
typedef struct lg_d3d12_info {
    ID3D12Device *device;
    DXGI_FORMAT color_format, depth_format;    /* DXGI_FORMAT_UNKNOWN for an absent depth attachment */
    DXGI_SAMPLE_DESC samples;                 /* a zero count means one sample */
    unsigned int frames_in_flight;            /* reuse a slot after its fence signals */
    unsigned int max_textures;                /* zero reserves room for 64 user images */
} lg_d3d12_info;
LGDEF lg_d3d12 *lg_d3d12_create(const lg_d3d12_info *info);
/* After lg_end_frame, upload on a direct command list before beginning any render pass.
   Bind the render target and call render with the same list, slot and draw list.
   Rebind your descriptor heaps and pipeline state before drawing more with that list. */
LGDEF int lg_d3d12_prepare(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands);
LGDEF void lg_d3d12_render(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands,
                           int framebuffer_w, int framebuffer_h);
LGDEF void lg_d3d12_discard(lg_d3d12 *renderer, unsigned int slot);   /* after dropping the recording without submitting */
/* Pass the returned handle to lg_image. Keep the 2D texture in PIXEL_SHADER_RESOURCE or GENERIC_READ
   when drawing. NULL selects the default view. The handle keeps a reference to the resource. */
LGDEF lg_d3d12_texture *lg_d3d12_texture_create(lg_d3d12 *renderer, ID3D12Resource *image,
                                               const D3D12_SHADER_RESOURCE_VIEW_DESC *view);
LGDEF void lg_d3d12_texture_destroy(lg_d3d12 *renderer, lg_d3d12_texture *texture);
LGDEF void lg_d3d12_destroy(lg_d3d12 *renderer);   /* destroy the textures and renderer after the GPU finishes with them */

#ifdef __cplusplus
}
#endif
#endif

/* ======================================================================================
   IMPLEMENTATION
   ====================================================================================== */
#if defined(LOGUIA_IMPLEMENTATION) && !defined(LOGUIA_IMPLEMENTATION_DONE)
#define LOGUIA_IMPLEMENTATION_DONE

/* -------- src/core/config.h */
#include <string.h>
#ifndef LOGUIA_NO_STDIO
#include <stdio.h>
#include <stdarg.h>
#endif
#ifndef LOGUIA_MALLOC
#include <stdlib.h>
#define LOGUIA_MALLOC(n) malloc(n)
#define LOGUIA_REALLOC(p, n) realloc(p, n)
#define LOGUIA_FREE(p) free(p)
#endif
#ifndef LOGUIA_ASSERT
#include <assert.h>
#define LOGUIA_ASSERT(x) assert(x)
#endif
#ifndef LOGUIA_MAX_BOXES
#define LOGUIA_MAX_BOXES 64
#endif
#ifndef LOGUIA_STATE_SLOTS
#define LOGUIA_STATE_SLOTS 1024
#endif
#ifndef LOGUIA_ID_STACK
#define LOGUIA_ID_STACK 32
#endif
#ifndef LOGUIA_CLIP_STACK
#define LOGUIA_CLIP_STACK 32
#endif
#ifndef LOGUIA_MAX_POPUPS
#define LOGUIA_MAX_POPUPS 4
#endif
#ifndef LOGUIA_MAX_COLUMNS
#define LOGUIA_MAX_COLUMNS 16
#endif
#ifndef LOGUIA_MAX_LAYOUTS
#define LOGUIA_MAX_LAYOUTS 8
#endif
#ifndef LOGUIA_MAX_DOCKS
#define LOGUIA_MAX_DOCKS 32
#endif
#ifndef LOGUIA_DRAG_TYPES
#define LOGUIA_DRAG_TYPES 8         /* types one drag can offer */
#endif
#ifndef LOGUIA_UNDO_LEVELS
#define LOGUIA_UNDO_LEVELS 64
#endif
#if defined(LOGUIA_WINDOW) && !defined(LOGUIA_SOFTWARE)
#define LOGUIA_SOFTWARE
#endif
/* -------- src/core/font_data.h */
#ifndef LOGUIA_NO_DEFAULT_FONT
/* LG_FONT_BEGIN: made by tools/bake_font.c, do not edit by hand.
   Font: JetBrains Mono (SIL Open Font License 1.1), 15 px. */
#define LG__ATLAS_W 256
#define LG__ATLAS_H 152
#define LG__FONT_LINE 20
#define LG__FONT_GLYPHS 332
static const lg_glyph lg__glyphs[LG__FONT_GLYPHS] = {
{32,0,0,0,0,0,15,9},{33,189,81,3,12,3,4,9},{34,111,144,5,5,2,4,9},{35,34,108,9,11,0,4,9},{36,3,0,7,17,1,1,9},{37,211,51,9,13,0,3,9},
{38,221,51,10,13,0,3,9},{39,117,144,3,5,3,4,9},{40,8,18,6,15,2,2,9},{41,15,18,6,15,1,2,9},{42,110,133,9,9,0,5,9},{43,0,144,9,8,0,6,9},
{44,49,144,3,6,3,12,9},{45,200,144,5,2,2,9,9},{46,148,144,3,4,3,12,9},{47,22,18,7,15,1,2,9},{48,232,51,7,13,1,3,9},{49,44,108,8,11,1,4,9},
{50,193,81,7,12,1,3,9},{51,201,81,7,12,1,4,9},{52,53,108,7,11,1,4,9},{53,209,81,7,12,1,4,9},{54,217,81,9,12,0,4,9},{55,61,108,8,11,1,4,9},
{56,240,51,9,13,0,3,9},{57,227,81,9,12,0,3,9},{58,240,121,3,10,3,6,9},{59,237,81,3,12,3,6,9},{60,120,133,7,9,1,6,9},{61,53,144,7,6,1,7,9},
{62,128,133,7,9,1,6,9},{63,241,81,7,12,1,4,9},{64,30,18,9,15,0,3,9},{65,70,108,9,11,0,4,9},{66,80,108,7,11,1,4,9},{67,0,67,7,13,1,3,9},
{68,88,108,7,11,1,4,9},{69,96,108,7,11,1,4,9},{70,104,108,7,11,1,4,9},{71,8,67,7,13,1,3,9},{72,112,108,7,11,1,4,9},{73,120,108,7,11,1,4,9},
{74,0,95,8,12,0,4,9},{75,128,108,8,11,1,4,9},{76,137,108,8,11,1,4,9},{77,146,108,7,11,1,4,9},{78,154,108,7,11,1,4,9},{79,16,67,7,13,1,3,9},
{80,162,108,8,11,1,4,9},{81,40,18,7,15,1,3,9},{82,171,108,8,11,1,4,9},{83,24,67,7,13,1,3,9},{84,180,108,9,11,0,4,9},{85,9,95,7,12,1,4,9},
{86,190,108,9,11,0,4,9},{87,200,108,9,11,0,4,9},{88,210,108,9,11,0,4,9},{89,220,108,9,11,0,4,9},{90,230,108,7,11,1,4,9},{91,48,18,4,15,3,2,9},
{92,53,18,7,15,1,2,9},{93,61,18,4,15,2,2,9},{94,61,144,7,6,1,4,9},{95,206,144,9,2,0,15,9},{96,182,144,4,3,2,3,9},{97,244,121,7,10,1,6,9},
{98,17,95,7,12,1,4,9},{99,0,133,7,10,1,6,9},{100,25,95,7,12,1,4,9},{101,8,133,7,10,1,6,9},{102,238,108,8,11,0,4,9},{103,33,95,7,12,1,6,9},
{104,247,108,7,11,1,4,9},{105,41,95,8,12,1,3,9},{106,66,18,6,15,1,3,9},{107,0,121,8,11,1,4,9},{108,9,121,9,11,0,4,9},{109,136,133,9,9,0,6,9},
{110,146,133,7,9,1,6,9},{111,16,133,7,10,1,6,9},{112,50,95,7,12,1,6,9},{113,58,95,7,12,1,6,9},{114,154,133,7,9,1,6,9},{115,24,133,7,10,1,6,9},
{116,19,121,8,11,0,4,9},{117,32,133,7,10,1,6,9},{118,162,133,9,9,0,6,9},{119,172,133,9,9,0,6,9},{120,182,133,9,9,0,6,9},{121,66,95,9,12,0,6,9},
{122,192,133,7,9,1,6,9},{123,73,18,7,15,1,2,9},{124,81,18,3,15,3,2,9},{125,85,18,7,15,1,2,9},{126,152,144,7,4,1,8,9},{160,0,0,0,0,0,15,9},
{161,76,95,3,12,3,6,9},{162,136,51,7,14,1,4,9},{163,80,95,8,12,1,3,9},{164,200,133,9,9,0,5,9},{165,28,121,9,11,0,4,9},{166,93,18,3,15,3,2,9},
{167,97,18,7,15,1,3,9},{168,187,144,7,3,1,3,9},{169,38,121,9,11,0,3,9},{170,69,144,5,6,2,3,9},{171,10,144,9,8,0,7,9},{172,160,144,7,4,1,9,9},
{173,216,144,5,2,2,9,9},{174,48,121,9,11,0,3,9},{175,222,144,5,2,2,3,9},{176,75,144,5,6,2,3,9},{177,210,133,9,9,0,6,9},{178,20,144,5,8,2,2,9},
{179,26,144,5,8,2,2,9},{180,195,144,4,3,3,3,9},{181,89,95,7,12,1,6,9},{182,144,51,8,14,0,4,9},{183,168,144,3,4,3,8,9},{184,121,144,4,5,3,14,9},
{185,32,144,6,8,2,2,9},{186,81,144,5,6,2,3,9},{187,39,144,9,8,0,7,9},{188,58,121,9,11,0,4,9},{189,68,121,9,11,0,4,9},{190,78,121,9,11,0,4,9},
{191,97,95,7,12,1,6,9},{192,105,18,9,15,0,0,9},{193,115,18,9,15,0,0,9},{194,125,18,9,15,0,0,9},{195,135,18,9,15,0,0,9},{196,145,18,9,15,0,0,9},
{197,155,18,9,15,0,0,9},{198,88,121,9,11,0,4,9},{199,19,0,7,16,1,3,9},{200,165,18,7,15,1,0,9},{201,173,18,7,15,1,0,9},{202,181,18,7,15,1,0,9},
{203,189,18,7,15,1,0,9},{204,197,18,7,15,1,0,9},{205,205,18,7,15,1,0,9},{206,213,18,7,15,1,0,9},{207,221,18,7,15,1,0,9},{208,98,121,8,11,0,4,9},
{209,229,18,7,15,1,0,9},{210,27,0,7,16,1,0,9},{211,35,0,7,16,1,0,9},{212,43,0,7,16,1,0,9},{213,51,0,7,16,1,0,9},{214,59,0,7,16,1,0,9},
{215,87,144,7,6,1,7,9},{216,32,67,9,13,0,3,9},{217,67,0,7,16,1,0,9},{218,75,0,7,16,1,0,9},{219,83,0,7,16,1,0,9},{220,91,0,7,16,1,0,9},
{221,237,18,9,15,0,0,9},{222,107,121,8,11,1,4,9},{223,105,95,8,12,1,3,9},{224,42,67,7,13,1,3,9},{225,50,67,7,13,1,3,9},{226,58,67,7,13,1,3,9},
{227,66,67,7,13,1,3,9},{228,74,67,7,13,1,3,9},{229,153,51,7,14,1,2,9},{230,40,133,9,10,0,6,9},{231,82,67,7,13,1,6,9},{232,90,67,7,13,1,3,9},
{233,98,67,7,13,1,3,9},{234,106,67,7,13,1,3,9},{235,114,67,7,13,1,3,9},{236,114,95,8,12,1,3,9},{237,123,95,8,12,1,3,9},{238,132,95,8,12,1,3,9},
{239,141,95,8,12,1,3,9},{240,122,67,7,13,1,3,9},{241,150,95,7,12,1,3,9},{242,130,67,7,13,1,3,9},{243,138,67,7,13,1,3,9},{244,146,67,7,13,1,3,9},
{245,154,67,7,13,1,3,9},{246,162,67,7,13,1,3,9},{247,50,133,7,10,1,5,9},{248,58,133,9,10,0,6,9},{249,170,67,7,13,1,3,9},{250,178,67,7,13,1,3,9},
{251,186,67,7,13,1,3,9},{252,194,67,7,13,1,3,9},{253,0,35,9,15,0,3,9},{254,161,51,7,14,1,4,9},{255,10,35,9,15,0,3,9},{256,169,51,9,14,0,1,9},
{257,202,67,7,13,1,3,9},{258,20,35,9,15,0,0,9},{259,210,67,7,13,1,3,9},{260,30,35,9,15,0,4,9},{261,218,67,8,13,1,6,9},{262,99,0,7,16,1,0,9},
{263,227,67,7,13,1,3,9},{264,107,0,7,16,1,0,9},{265,235,67,7,13,1,3,9},{266,115,0,7,16,1,0,9},{267,243,67,7,13,1,3,9},{268,123,0,7,16,1,0,9},
{269,0,81,7,13,1,3,9},{270,40,35,7,15,1,0,9},{271,158,95,10,12,0,4,9},{272,116,121,8,11,0,4,9},{273,169,95,8,12,1,4,9},{274,179,51,7,14,1,1,9},
{275,8,81,7,13,1,3,9},{276,48,35,7,15,1,0,9},{277,16,81,7,13,1,3,9},{278,56,35,7,15,1,0,9},{279,24,81,7,13,1,3,9},{280,64,35,7,15,1,4,9},
{281,32,81,7,13,1,6,9},{282,72,35,7,15,1,0,9},{283,40,81,7,13,1,3,9},{284,131,0,7,16,1,0,9},{285,80,35,7,15,1,3,9},{286,139,0,7,16,1,0,9},
{287,88,35,7,15,1,3,9},{288,147,0,7,16,1,0,9},{289,96,35,7,15,1,3,9},{290,155,0,7,16,1,3,9},{291,11,0,7,17,1,1,9},{292,104,35,7,15,1,0,9},
{293,112,35,9,15,-1,0,9},{294,125,121,9,11,0,4,9},{295,135,121,8,11,0,4,9},{296,122,35,7,15,1,0,9},{297,178,95,8,12,1,3,9},{298,187,51,7,14,1,1,9},
{299,187,95,8,12,1,3,9},{300,130,35,7,15,1,0,9},{301,196,95,8,12,1,3,9},{302,138,35,7,15,1,4,9},{303,163,0,8,16,1,3,9},{304,146,35,7,15,1,0,9},
{305,220,133,8,9,1,6,9},{308,172,0,10,16,0,0,9},{309,154,35,8,15,1,3,9},{310,163,35,8,15,1,4,9},{311,172,35,8,15,1,4,9},{312,229,133,8,9,1,6,9},
{313,181,35,8,15,1,0,9},{314,190,35,9,15,0,0,9},{315,200,35,8,15,1,4,9},{316,209,35,9,15,0,4,9},{317,144,121,8,11,1,4,9},{318,153,121,9,11,0,4,9},
{319,163,121,8,11,1,4,9},{320,172,121,10,11,0,4,9},{321,183,121,9,11,0,4,9},{322,193,121,9,11,0,4,9},{323,219,35,7,15,1,0,9},{324,205,95,7,12,1,3,9},
{325,227,35,7,15,1,4,9},{326,48,81,7,13,1,6,9},{327,235,35,7,15,1,0,9},{328,213,95,7,12,1,3,9},{329,221,95,9,12,-1,3,9},{330,195,51,7,14,1,4,9},
{331,231,95,7,12,1,6,9},{332,243,35,7,15,1,1,9},{333,56,81,7,13,1,3,9},{334,183,0,7,16,1,0,9},{335,64,81,7,13,1,3,9},{336,191,0,7,16,1,0,9},
{337,72,81,7,13,1,3,9},{338,80,81,9,13,0,3,9},{339,68,133,9,10,0,6,9},{340,0,51,8,15,1,0,9},{341,239,95,7,12,1,3,9},{342,9,51,8,15,1,4,9},
{343,90,81,8,13,0,6,9},{344,18,51,8,15,1,0,9},{345,247,95,7,12,1,3,9},{346,199,0,7,16,1,0,9},{347,99,81,7,13,1,3,9},{348,207,0,7,16,1,0,9},
{349,107,81,7,13,1,3,9},{350,215,0,7,16,1,3,9},{351,115,81,7,13,1,6,9},{352,223,0,7,16,1,0,9},{353,123,81,7,13,1,3,9},{354,27,51,9,15,0,4,9},
{355,37,51,8,15,0,4,9},{356,46,51,9,15,0,0,9},{357,131,81,8,13,0,2,9},{358,203,121,9,11,0,4,9},{359,213,121,8,11,0,4,9},{360,231,0,7,16,1,0,9},
{361,140,81,7,13,1,3,9},{362,56,51,7,15,1,1,9},{363,148,81,7,13,1,3,9},{364,239,0,7,16,1,0,9},{365,156,81,7,13,1,3,9},{366,247,0,7,16,1,0,9},
{367,203,51,7,14,1,2,9},{368,0,18,7,16,1,0,9},{369,164,81,7,13,1,3,9},{370,64,51,7,15,1,4,9},{371,172,81,7,13,1,6,9},{372,72,51,9,15,0,0,9},
{373,0,108,9,12,0,3,9},{374,82,51,9,15,0,0,9},{375,92,51,9,15,0,3,9},{376,102,51,9,15,0,0,9},{377,112,51,7,15,1,0,9},{378,10,108,7,12,1,3,9},
{379,120,51,7,15,1,0,9},{380,18,108,7,12,1,3,9},{381,128,51,7,15,1,0,9},{382,26,108,7,12,1,3,9},{383,222,121,6,11,2,4,9},{8211,228,144,7,2,1,9,9},
{8212,236,144,9,2,0,9,9},{8216,126,144,3,5,3,4,9},{8217,130,144,3,5,3,4,9},{8220,134,144,7,5,1,4,9},{8221,95,144,7,6,1,3,9},{8222,103,144,7,6,1,12,9},
{8226,142,144,5,5,2,7,9},{8230,172,144,9,4,0,12,9},{8364,180,81,8,13,0,3,9},{8592,78,133,9,10,0,5,9},{8594,88,133,9,10,0,5,9},{9654,229,121,10,11,0,4,9},
{9660,98,133,11,10,-1,5,9},{10003,238,133,9,9,0,5,9},
};
static const char *const lg__font_rle[] = {
"p%'&$1t#,1&%1,%'6'&,#'$'$'$,1&%1,%'6'%'$'&!1,%'6'&!'&6,!'6'$'6'%1'!'1&'t%'K6t6,%1'!'1%'6!,1&1,%'6'&!'&6,!,6%,#'$1'!'1%K`",
"K%p%e&#;j%;Zo`A$,jA&#;j,$'`e`'$PeZ;`#'jU!Uj'#,jA&#;j,$'`e`'#'jU!Uj'%6j1$'Zf'%;oF%Aj;eK$'`e`'$PK'KP%AoA%;ZoZA%1oU&%Pej1$P",
"K'KP%ZP,j;%;j,$'`e`'$Aeoe;$Fe;jF$PeZ;`$PK'KP$,Z!Z,&%e&#eP$'oP1Fo6$6`,&'`6%UP!PU$P';Z6$P;!;P%6`,&'`6%UP!PU$P;!;P%'`;%PU'K",
"U'$,U6&AeK%UP!PU$,P`P,%1U1$,oK1Fo1%1'&$FZ'A`,#,P`P,$AZ'UF%'`6%UP!PU#6oF1Ko6$FeF%P';Z6$,P`P,$'eAe'&#;`oeA%Fo6$Aj$ZPwv&%Fe",
"$`K!,8,ut%'&#'%K`$ZA%'u#,A,&#,oFeAj6$6;%PZ%'#;ZoZ;$;ZoZ;$;ZoZ;$;ZoZ;$;ZoZ;#PU$UP!PU$UP!PU$UP!PU$UP#;Zo`A$;Zo`A$;Zo`A$;Zo",
"`A$;ZoZA$;ZoZA$;ZoZA#V%'!AqKteA%;ZoZ;$;ZoZ;$Aeoe;$Aeoe;#Fe&#Aeoe;#PU$UP!PU$UP!PU$UP&F`!e!PK$16!1,!PZ&!'oK1Ko'!'oK1Ko'!'o",
"K1Ko'!'oK1Ko'!'oK1Ko'!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!'oP1Fo6!'oP1Fo6!'oP1Fo6!'oP1Fo6!,oK1Fo1!,oK1Fo1!,oK1Fo1!V&%`KtjA$'oK1Ko'!'",
"oK1Ko'!6oF1Ko6!6oF1Ko6!,j`A,$6oF1Ko6!UZ$ZU!UZ$ZU!UZ$ZU&Aj'e&Zoe`ZP!PZ&!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!UZ$ZU!UZ$ZU!UZ$ZU!U",
"Z$ZU!Aj$ZP!Aj$ZP!Aj$ZP!Aj$ZP!Fe$`K!Fe$`K!Fe$`K!V!P[K%`KtjA$Fe$eF!Fe$eF!K`$ZA!K`$ZA#'UjoK#K`$ZA!UZ$ZU!UZ$ZU!UZ$ZU&'j`j'$6",
"o,!6oP!PZ&!V$V!V$V!V$V!V$V!V$V!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!PZ%'!PZ%'!PZ%'!PZ%'!V%'!V%'!V%'!V!AKa%`KtjA$V$V!V$V!Fe&!FetAjF!Fe",
"&!UZ$ZU!UZ$ZU!UZ$ZU&!,Zoj;#PZ$`P!PZ&!V$V!V$V!V$V!V$V!V$V!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!PZ&!PZ&!PZ&!PZ&!V&!V&!V&!V$P`%`KtjA$V$V",
"!V$V!,j`A,$,j`A,&$KZ!,j`A,$UZ$ZU!UZ$ZU!UZ$ZU&$ePoA!V$ZP!Fe$V!V$V!V$V!V$V!V$V!V$V!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!PZ&!PZ&!PZ&!PZ&",
"!V!P[K!V!P[K!V!P[K!Fe$ZP%`KtjA$V$V!V$V#'UjoK$'UjoK#ZP$PZ#'UjoK#UZ$ZU!UZ$ZU!UZ$ZU&$e!UZ!PZ$`P!,oK,Ao6!V$V!V$V!V$V!V$V!V$V",
"!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!PZ&!PZ&!PZ&!PZ&!V!AKa!V!AKa!V!AKa!,oF,Ao1!3eU2'&#jA$V$V!V$V&AjF&AjF!AoA,Aj;&AjF!UZ$ZU!UZ$ZU!UZ$",
"ZU&UF!e!K`!;o,!1oP#;eoeF#V$V!V$V!V$V!V$V!V$V!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!PZ&!PZ&!PZ&!PZ&!V$P`!V$P`!V$P`#A`o`F#Zso;!',%jA$V$V",
"!V$V&!KZ&!KZ#Fjo`F&#KZ!UZ$ZU!UZ$ZU!UZ$ZU&Aj;e;jA!'`oaZP$FZ,$Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Fe$eF!Ae$V!A",
"e$V!Ae$V!Ae$V!Fe$ZP!Fe$ZP!Fe$ZP%'&!AZ&'o6#,o1$Fe$eF!Fe$eF!ZP$PZ!ZP$PZ$KU,$ZP$PZ!Fe$eF!Fe$eF!Fe$eF&'FeoeF'$1;'ZP$'Ao'#,oF",
",Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!,oF,Fo,!'oK,Ao6!'oK,Ao6!'oK,Ao6!'oK,Ao6!,oF,Ao1!,oF,Ao1!,oF",
",Ao1%FA&jA&![61U`%,oF,Fo,!,oF,Fo,!;oA,Aj;!;oA,Aj;$'Fj'#;oA,Aj;!,oF,Fo,!,oF,Fo,!,oF,Fo,&$e'&$jA$UeU%A`o`A$A`o`A$A`o`A$A`o",
"`A$A`o`A$A`o`A$A`o`A$A`o`A$A`o`A$;ZoeF$;ZoeF$;ZoeF$;ZoeF$A`o`F$A`o`F$A`o`F%Aj1&Fje&,PkP1&A`o`A$A`o`A$F`o`F$F`o`F%ZeU%F`o",
"`F$A`o`A$A`o`A$A`o`A&%e&;L`j'$'&$'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&!K;&$'&$'&%'&#'&#'&#'&!'&$'&#'&#'&#'t!'&",
"AZUF,xxxt&#'6!,1&6,!,6t6;&'t$AG;!;6&!;GA%'K6&';6!'F'!6A,&'F'%'&!,1t!1,&!'6'&#,#'&'$'&!K`K&,6&%2&6'%(#'$,1&%1,%'6'%'$'%,#",
"'&#1,t%ZP,j;$,eo1!1oe,&$eK$Feo`F'$;ZoZ;#jeZK!Ke&!KZej%6oU%6jeA!1o1!AeoA%1o1#KeojP%,jA&%;j,&'`e`'&PeZ;`%'jU!Uj'%,Z!Z,%'eK",
"&#1j6%Zf,$e`!Ko,#,jA&#;j,$'`e`'#'jU!Uj'#PeZ;`&!;j,t$AZ'UF$,jZ,$,Zj,&!6o,#AeF'6ZU#1oF1Ko1!jA$,o6&#Aj&1'%V$1o1$U`%1o1!6o;,",
"6jF%6`,&#'`6&!UP!PU&P';Z6&P;!;P&'eAe'&1`1&!ZA%KZ'FZ'#G!6U'$6`,&'`6%UP!PU$P;!;P$P';Z6&'`6u#Pe'&'eP&!UZ$ZA$,j'!K`$`K!jA%ZU",
"&#Aj!19,%`K$1o1$K`%1o1!K`$(vt%,A,wt&PU$UP#oF&#Fo&'oA#'o,#1'e;!`K$K`!jA%Ao'&!Aj!ZrK%ZP$1o1$V%1o1!6oK6'&!FjK&#FjK&#FjK&#Fj",
"K&#FjK&#FjK%FnZ!FnZ!FnZ!FnZ!AnA!AnA!AnA!AnA!Pj;#Q!6j1$,j6tUZ$ZU!,o6&#6o,%Aj'#;e#`e`eA!`K$K`!jA%'jA&!Aj&`K%V$1o1$`K%1o1#F",
"okK'%`e`&#`e`&#`e`&#`e`&#`e`&#`e`%Ke91!Ke91!Ke91!Ke91!,6AoA6,!,6AoA6,!,6AoA6,!,6AoA6,!UoU#V#`U$P`t!UZ$ZU!1o,&#,o1%`P$;e!",
"1j#jA!`K$K`!jA&P`&!Aj&`K$1eA$1o1$PZ,$'6'!;j,!6jA$'oAo'&'oAo'&'oAo'&'oAo'&'oAo'&'oAo'$Ke&!Ke&!Ke&!Ke&$1o1&1o1&1o1&1o1$UZj",
"'!V#6o,!,o6t!UZ$ZU!1o,&#,o1$1o6$;e!A`#`A!`K$K`!jA&6o1&Aj&`K!eoj;%1o1$'Zpe&PZ$UZ$6j'j;&6j'j;&6j'j;&6j'j;&6j'j;&6j'j;$Ke&!",
"Ke&!Ke&!Ke&$1o1&1o1&1o1&1o1$UP`A!V$`P!K`t#UZ$ZU!1o,&#,o1$Ke%;e!A`#`A!`K$K`!jA&!eK&Aj&`K!2Aj;$1o1$Ke;2#'#Fj1!'eF$KZ!ZP&KZ",
"!ZP&KZ!ZP&KZ!ZP&KZ!ZP&KZ!ZP$Ke>'!Ke>'!Ke>'!Ke>'$1o1&1o1&1o1&1o1$VFZ!V$;o1j;t#UZ$ZU!,o1&#1o,$jF%;e!,o(j,!PZ$ZU!jA&!Fj&Aj&",
"`K%ZP$1o1$`K%1o1#UoejP%`F!F`&`F!F`&`F!F`&`F!F`&`F!F`&`F!F`$Koh6!Koh6!Koh6!Koh6$1o1&1o1&1o1&1o1$V,o,V%gt$UZ$ZU#oA&#Ao$;o,",
"%6j#KkK#1oF,Fo;!jA&!,o;%Aj&`K%ZP$1o1$ZP%1o1$,;UoA#'o6'6o'$'o6'6o'$'o6'6o'$'o6'6o'$'o6'6o'$'o6'6o'#Ke&!Ke&!Ke&!Ke&$1o1&1o",
"1&1o1&1o1$V!ZFV%AoAt$UZ$ZU#Z`&#`Z$UZ&'o6#(%A`pK#jA&#ZU%Aj&eF%`K$1o1$P`%1o1&!UZ#;s;$;s;$;s;$;s;$;s;$;s;#Ke&!Ke&!Ke&!Ke&$1",
"o1&1o1&1o1&1o1$V!A`PU%1o1t$Fe$eF#1oK&Ko1#'o;&!`Ut,jK#jA&#;o'$Aj%1o,%ZP$1o1$P`%1o1!P`'!'`K#PZ)ZP$PZ)ZP$PZ)ZP$PZ)ZP$PZ)ZP$",
"PZ)ZP#Ke&!Ke&!Ke&!Ke&$1o1&1o1&1o1&1o1$V!'oZU%1o1t$,oF,Fo,$6je,!,ej6$Fj'&!,ejPA1&#Ao1!jZKA&'jF!AKZj!;KUjZ&AjU;!1o1!;UjK%1",
"o1!,eoeo`,#eK$Fe$eK$Fe$eK$Fe$eK$Fe$eK$Fe$eK$Fe#Ke5!Ke5!Ke5!Ke5!'1AoA1'!'1AoA1'!'1AoA1'!'1AoA1'!V#UoU%1o1t%A`o`A&,F1!1F,%",
"G&$'APZA&$PF!PVF&!G!FVP!FZP6&#1KA!,U,!AP;&,U,$,;,$,o6$6o,!,o6$6o,!,o6$6o,!,o6$6o,!,o6$6o,!,o6$6o,!Ks`!Ks`!Ks`!Ks`!AsA!As",
"A!AsA!AsA!V#;oU%1o1t&!'xxxut#'Z6&F6!6F&1'!'1&!FjK&6,!,6$1'#6&'%FnZ#1,!'6'$F`;%P1!6K%1P,&'6'&B&$,#'$1'!'1#AnA%'&#6`K$PU$F",
"e'!KZ&%2&%2%'j6&!KlP&%1,#Pj;#Q#6,!,6$U]Ut!ZU&'oU!Uo'%PK'KP&!`e`&Fe;jF$FU'AZ%6oK$Ke91#;j;`P$FjAj;$AeKe6%FoA%'`e`'$Ke`U&!P",
"eZ;`$PK'KP#,6AoA6,$AoA&6jFeP#PZ#'jK#K`&$6j1&$6j1%'o6&!,7`U&$;j,#UoU#V#Fe;jF$;C;t';'&!,'!',&,P`P,&'oAo'&FeF%'K`P1%,U6$Ke&",
"$;eP$';,!,;%';'&!1&UP!PU#1P,'P6&P';Z6$,P`P,%1o1&1U1&61!';'!PZ#Fj'#K`$'6'!'ZA&$'ZA&'o6&%ZU&#'`6$UZj'!V$FeFt&!'6'$'6'!'6'$",
"'6't$6j'j;u&#Ket&!16!1,$16!1,$16!1,ut&#1o1t!19,$PZ!'jF$K`$`Zu!'o6&%ZUt$UP`A!Vt;ZoZ;&$eK$Ke$eK$Ke&FjK&!KZ!ZP$PkeU1#FnZ!Fn",
"Z!Ke>'!FnZ#Zoe`ZP#Zoe`ZP#Zoe`ZP!PZ$ZP$PU&!AnA!AnA$1o1$AnA!ZrK$P`6Pj'$K`#Fj,#'j6&!KlP&'o6&%ZU&Pj;#Q!VFZ!V!Pj;#Q!'oK1Ko'&#",
"Fj$eK$Fj$eK&`e`&!`F!F`$P`6;Zj,!Ke91!Ke91!Koh6!Ke91!6o,!6oP!6o,!6oP!6o,!6oP!PZ$ZP$PZ&!,6AoA6,!,6AoA6,$1o1$,6AoA6,&`K$Pojo",
"U%K`!1oA$'o6&!,7`U&'o6&%ZU&UoU#V!V,o,V!UoU#V!Fe$eF&#,o;!1o,$,o;!1o,%'oAo'%'o6'6o'#PZ#'jF!Ke&!Ke&!Ke&!Ke&!PZ$`P!PZ$`P!PZ$",
"`P!PZ$ZP$PZ!61&1o1&1o1&1o1&1o1&#`K$PZ!Ao,$Koej`%'o6&%ZU&'o6&%ZU&UZj'!V!V!ZFV!UZj'!V!V$V&$ZU!P`&ZU!P`&6j'j;%;s;#PZ$V!Ke&!",
"Ke&!Ke&!Ke&!V$ZP!V$ZP!V$ZP!PZ$ZP$PZ`eo`%1o1&1o1&1o1&1o1&#`K$PZ#eP$Ke;Pj,$'o6&%ZU&'o6&%ZU&UP`A!V!V!A`PU!UP`A!V!V$V&$;o,jA",
"&;o,jA&KZ!ZP%PZ)ZP#PZ$V!Ke>'!Ke>'!Ke&!Ke>'!PZ$`P!PZ$`P!PZ$`P!P`8`P$Pj1!1o;$1o1&1o1&1o1&1o1&#`K$PZ#Ao,#K`#`Z$'o6&%ZU&'o6&",
"%V&VFZ!V!V!'oZU!VFZ!V!V$V&%eUo'&!eUo'&`F!F`%eK$Fe#PZ$V!Koh6!Koh6!Ke5!Koh6!;o,!1oP!;o,!1oP!;o,!1oP!PoloP$P`$`P$1o1&1o1$'1",
"AoA1'$1o1&#`K$PZ$eU#K`#1oA#'o6&%ZU&'oF4'%Aj;2'!V,o,V!V#UoU!V,o,V!V$V&%KoU&#KoU&'o6'6o'#,o6$1o,!PZ$V!Ke&!Ke&!Ks`!Ke&!'`oa",
"ZP!'`oaZP!'`oaZP!PZ$ZP$PZ$ZU$1o1&1o1$AsA$1o1&#`K$PZ$Ao,!K`$Kj,!'o6&%ZU&'so6%'Pjp6!V!ZFV!V#;oU!V!ZFV!V$V&%1o6&#1o6&;s;&$U",
"K#PZ$V!Ke&!KetKP#Ke&$1;'ZP$1;'ZP$1;'ZP!PZ$ZP$PZ$ZU$1o1&1o1&UK&!1o1&#eFu!'o6&%ZUu%V!A`PU&%V!A`PU!Fe$eF&%Fe&$Fe&!PZ)ZP&#,o",
",#PZ$jF!Ke&!Ke&%'o6#Ket!jA&!jA&!jA!PZ$ZP$PZ$ZU$1o1&1o1%,o,&!1o1&!1o,&!KA&#KA%'o6&%V&$1P,&#;K%V!'oZU%KA$V!'oZU!,oF,Fo,&%e",
"K&$eK&!eK$Fe&$UjU!P`1;Uj,!Ke5!Ke5&PjZ!Ke5#;L`j'#;L`j'#;L`j'!PZ$ZP$PZ$ZU!'1AoA1'!'1AoA1'$UjU$'1AoA1'!;KUjZ&!Aj,&!Aj,%'oF4",
"'%Aj;2'%`U&#,oA%V#UoU$Aj,$V#UoU#A`o`A&%,Z,&#,Z,&,o6$6o,&%'!PpjZ1#Ks`!Ks`&#'!Ks`#AZUF,$AZUF,$AZUF,#PZ$ZP$PZ$ZU!AsA!AsA&'$",
"AsA!FZP6&#K6&#K6&'so6%'Pjp6$1P'&#AF&V#;oU$K6%V#;oU%'xwu&%1,$Pl`F%6,!,6$,nk,%K6&!6,!,6%U]U#PU$UP%'6'&#'6'&#A`A&!'$'&#1,&'",
"&6,!,6&;&'Fej!PK$,F1$UP&$U]U%K^'#U]U#Pj;#Q$1F1t&#'t&$'t%;j,$P`7KjF$Fe;jF$'7AoA7'%jA&!Fe;jF%;C;#UZ$ZU$'`e`'&'`e`'&AjAjA%'",
"jU!Uj'&;j,%AoA%Fe;jF&j&Kq!Q$e;`,#V&$;C;%;D$;C;#UoZ#V#'`;e'#,ZjK$PF$AeoZ'&;ZoZ;%AeoeAt!'`6%PZ$Pe%FeF&#1o1%'7jP71%FeFt#UZ$",
"ZU$UP!PU&UP!PU&;,!,;&P;!;P&'`6&1U1&FeF&,j1%jq!Q#'`!U1#V!6,u&%UZo,!V#,Z!Z,#Q,e1!;`$'jA1`U%1oF,Fo1#;oF1Fo;t&#PZ$Fjt%1o1%6s",
"o`t!PU$UP!UZ$ZUu!'6'$'6'ut&!PjpZ'#r!Q$A`K$VfoZ&FjK%FnZ!AnA!UPZK!V$F`F$`;!ZA'e,$6o'!;U%KZ$ZK#P`$`P&$Pl`F$PZ#,eU#Pl`F&!1o1",
"&#jA%,nk,!UZ$ZU!UZ$ZU!PK!6j;!KP!6j1$,j6#eK$Ke#6j1$,j6!PnK!PnK!PnK!6o1j,eF#Zq!Q$,;'$Uj1!1o6%`e`%Ke91!,6AoA6,!V6j!V!,1$1,!",
"Q,e1UF&eF&#`K$K`#Fe$eF&$P`7KjF#Pjfo`,#P`7KjF&1o1&#jA%'7AoA7'!UZ$ZU!UZ$ZU!KU!AjF!UK#`U$P`$Fj$eK$`U$P`#18;jF!18;jF!18;jF!P",
"Z!j!6;#6ep!Q#ZoeoZ#UZ$`K$'oAo'$Ke&$1o1$V!e;V!UZ$ZU!,ZeK;Z&!Ao1&!`K!6!K`#'`ZAZ`'&$PZ$Pe#P`;Ko,$PZ$Pe&1o1&#jA&#1o1%UZ$ZU!U",
"Z$ZU!A`!KZK!ZA#6o,!,o6$,o;!1o,$6o,!,o6&!Ke'&Ke'&Ke'!V!j&#;o!Q!;`'!,o6!V$ZP$6j'j;$Ke&$1o1$V!F`PU!UZ$ZU%,e,&Uj`e'!6F#`K;o6",
"K`$AojoA&%PZ$Fj#PZ#eK$PZ$Fj&1o1&#jA&#1o1%UZ$ZU!UZ$ZU!6j!UFU!e6$`P!K`&ZU!P`&`P!K`&!,o;&,o;&,o;#V!j&#1o!Q&!ZP!V$ZP$KZ!ZP$K",
"e>'$1o1$V!'oZU!UZ$ZU%ZAFeU,!;j'![,jA#`K!6!K`#Kj6!6jK&$PZ#,eU#PZ#Fj'#PZ#,eU&1o1&#jA&#1o1%UZ$ZU!Fe$eK!1o!`6`!o,$;o1j;&;o,j",
"A&;o1j;&!UZ&!UZ&!UZ$K`!j!G%1o!Q!'UjqP!U`$eF$`F!F`$Koh6$1o1$V#UoU!UZ$ZU$AZ1j1PK!PZ#'ejP$`K$K`#eK$Ke&$Pjfo`,#PZ#'jF#Pjfo`,",
"&1o1&#[62%1o1%UZ$ZU!,oF,Fo;!'o,j!j'o'%g&#eUo'&!g&!6o1&6o1&6o1$,oFj;j;%1o!Q!U`1(ZP!UeA,Ao,#'o6'6o'#Ke&$1o1$V#1oU!UZ$ZU#,e",
"'AZ!;`!K`$Zo;$PZ$ZU#eP$Pe&$P`;Ko,$PZ$Kj#P`;Ko,&!1o1&#1`pZ%1o1%UZ$ZU#A`pK$j6e!e6j&AoA&#KoU&#AoA&!eP&!eP&!eP&;`ojK&1o!Q!jF",
"$eP!VPoeF$;s;#Ke&$1o1$V$`U!Fe$eF#Z;!1e'KP!1oA1ZeFj,#1oA,AoA#KjA,AjK&$PZ#eKt#PZ#eK&#eA&$Q'&1o1%Fe$eF%Q%`KZ!ZF`&1o1&#1o6&#",
"1o1&Fj'&Fj'&Fj'&#j&#1o!Q!P`1,FjP!V!'&PZ)ZP#Ke&$1o1&$j;!,oF,Fo'!FU$Pj`1#FeoZ,!U`$A`ojF%KjojK&%PZ#Fj'&KA%PZ#Fj'&!,ZU&#'Ke&",
"1o1%,oF,Fo,$'j6%UZP!PZU&1o1&#Fe&$1o1%'jA&'jA&'jA&$j&#1o!Q!,ZojKZP!V&#eK$Fe#Ke5!'1AoA1'$1Kej'#A`o`At&'t'&$'t!PZ#'jF%Aj,%P",
"Z#'jF&1`e;&#`eK&1o1&A`o`A&PjZ$PjF!KjK&1o1&#eK&$1o1%Pe64!Pe64!Pe64%'&#,Z!FA$'&A;&!,o6$6o,!Ks`!AsA$6UA'&'v&%PZ$Kj%K6&PZ$Kj",
"&!'&%'&#1o1&#'&%'$Fo;!AoA&1o1&!,Z,&$1o1%ZsZ!ZsZ!ZsZxxw%'t!1,#6Z,&#'Z;%;`F%1P;!P$F;!6K%';,%;Z'&#'Z6%A`A%F6!6Ft!;Z'&#'Z6%A",
"`A%6P6'K$F6!6F$;Z'&#'Z6%A`A%F6!6F$,4$K;!1P%,;'&#'UA%;`F&'K1&%;Zo`A$;ZoZA$;ZoZ;$Aeoe;%;Zo`Kj,$P`'&!UZ%;jAeF$ZFZ`Z$jZ!Po'#",
"PjeoZ'$UZ&#ZU%AjAjA#'oU!Uo'#1j<Z%UZ&#ZU%AjAjA$`AaU#'oU!Uo'$UZ&#ZU%AjAjA#'oU!Uo'#`m$6eKeA$ZoeoZ&!PZ%;jAeK%;oP&$'oP1Fo6!,o",
"K1Fo1!'oK1Ko'!6oF1Ko6#,oK1PoK&;,&';'%;1!,;'#,#1%,'!',#1o6!'jA$';'&';'%;,!,;$,'!',$'Zoe;%';'&';'%;,!,;$,#1%,'!',%';'&';'%",
";,!,;$,'!',t#';'$;`'!,o6%';'%61!,;'%1&%Aj$ZP!Fe$`K!Fe$eF!K`$ZA#Fe#;oP%,;'&,;'&,;'&,;'&,;'$P`$6;$';1&';1&';1&';1$1jZ`Z&'6",
"'&'6'&'6'&'6'&'6'$,1$1,!,1$1,!,1$1,!,1$1,$,;'&,;'&$ZP%';,&';,&';,&$PZ%'!V%'!V$V!Fe&#V#ejU$ZoeoZ$ZoeoZ$ZoeoZ$ZoeoZ$ZoeoZ#",
"V&#Pj`oU$Pj`oU$Pj`oU$Pj`oU#,1!,jA$PlP$PlP$PlP$PlP$PlP#UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU#ZoeoZ$ZoeoZ#'UjqP$PjeoZ'#PjeoZ'#PjeoZ'&!PZ",
"&!V&!V$V!,j`A,%V!F`V#;`'!,o6!;`'!,o6!;`'!,o6!;`'!,o6!;`'!,o6!V&!1j,!,jA!1j,!,jA!1j,!,jA!1j,!,jA#';Gj'!1o1!1o1!1o1!1o1!1o",
"1!1o1!1o1!1o1!1o1!1o1!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!;`'!,o6!;`'!,o6!U`1(ZP#1o6!'jA!1o6!'jA!1o6!'jA&!PZ&!V!P[K!V$V#'UjoK$V'j1V&",
"#ZP&!ZP&!ZP&!ZP&!ZP!Ke$G!PU$V!PU$V!PU$V!PU$V!,kUeoF!PZ$ZP!PZ$ZP!PZ$ZP!PZ$ZP!PZ$ZP!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU&!ZP&!ZP!jF$eP#",
"P`$6;!P`$6;!P`$6;&!PZ&!V!AKa!V$V&AjF#VPU!V#'UjqP!'UjqP!'UjqP!'UjqP!'UjqP!1oF,;j;!ZjbjZ!ZjbjZ!ZjbjZ!ZjbjZ!Ue'!'eZ!ZP$PZ!Z",
"P$PZ!ZP$PZ!ZP$PZ!ZP$PZ!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!'UjqP!'UjqP!P`1,FjP#V&!V&!Vt!PZ&!V$P`!V$V&!KZ#U`j,!V#U`1(ZP!U`1(ZP!U`1(ZP",
"!U`1(ZP!U`1(ZP#;eoeK#ZU4,!ZU4,!ZU4,!ZU4,!eK$Ke!ZP$PZ!ZP$PZ!ZP$PZ!ZP$PZ!ZP$PZ!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!U`1(ZP!U`1(ZP!,ZojK",
"ZP#V&!V&!Vt!Ae$V!Fe$ZP!Fe$eF!ZP$PZ#PoK#eF#jF$eP!jF$eP!jF$eP!jF$eP!jF$eP$FZ,$KZ$(!KZ$(!KZ$(!KZ$(!`U$UZ!F`$`F!F`$`F!F`$`F!",
"F`$`F!F`$`F!Fe$eF!Fe$eF!Fe$eF!Fe$eF!jF$eP!jF$eP$'!,e1#Fe$G!Fe$G!Fe$G&!'oK,Ao6!,oF,Ao1!,oF,Fo,!;oA,Aj;#AoK,Fo,#P`1,FjP!P`",
"1,FjP!P`1,FjP!P`1,FjP!P`1,FjP$'Aj'#,oA'6j;!,oA'6j;!,oA'6j;!,oA'6j;!FoF,FoA!,oF1Fo,!,oF1Fo,!,oF1Fo,!,oF1Fo,!,oF1Fo,!,oF,F",
"o'!,oF,Fo'!,oF,Fo'!,oF,Fo'!P`1,FjP!P`1,FjP&F`$,oF,;j;!,oF,;j;!,oF,;j;&#;ZoeF$A`o`F$A`o`A$F`o`F$eUeo`A$,ZojKZP!,ZojKZP!,Z",
"ojKZP!,ZojKZP!,ZojKZP$UeU%A`oeK$A`oeK$A`oeK$A`oeK$KjojF$AZoZ;$AZoZ;$AZoZ;$AZoZ;$AZoZ;$A`o`A$A`o`A$A`o`A$A`o`A#,ZojKZP!,Z",
"ojKZP&,`e;#AZoeK$AZoeK$AZoeKt'&#'&#'&#'%1K#'&#'&#'&#'&#'&#'&#'&$'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&#'&!'&#'t!'&'&#'&#",
"'xwu&!KP!FU'#,3,$P6!6P%,P,&';'%PK!KP#,1!61%,3,$P6!6P%;U'PFt#'6!16&!'Z6%A`A&1;,%PK!KPt#6P6'K$,3,$P6!6P%;U'PF!,1$1,t6j6&%P",
"n;!Fn;&ZU&$'&';'!'k`Kt!'`ej,$ele$;eKe;%FoF%Pj`jP$'g'#PZ`eo`$ele$;eKe;$1j1F`'#AejKlP#;oKeje1%ZU%AjAjA#'ej`j`'#'g'&#6j$`Aa",
"U$ele$;eKe;$1j1F`'!UZ$ZU$;Zo`A#6o6#AZoZ;#18Pj1!K`9'%;o1&!FeoeF$UoU#<KjUt!';,t$';'&!1%1o,!,o1$';'$Pj1!1o;t!';'%2!;,#'oK1`",
"o71#;oF!'`P$';'%;,!,;#Ae#'Z;$';'&!K6;`$,#1t$';'%2!;,#UZ$ZU#'oP1Fo6!6o6!1oF1Ko,%;j6#K`&%eP&!AjK1KoF#;`;&Ao't';,&';1&';1&'",
";1$PZ$ZP$';1$P`$`P$'6'&'6'&'6'$;o'!Fo&;o,#Fe$1;,&1;,$Fj1&#1;,&!jA6F#,1$1,!,1$1,!,1$1,!,1$1,!UZ$ZU#Aj$ZP!1o1!PZ$`K$6j;$K`",
"&$Aj'&!`U$U`t1o1&%PjeoZ'#Pj`oU$Pj`oU$Pj`oU#UjbjU#Pj`oU#PZ$ZU#PlP$PlP$PlP#Aj#;o&;o$,6!'ej`j`'!'ej`j`'!,`ojZ;#'ej`j`'!'7jP",
"71!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!'UZ-'!'!1o1!,'$ZU$`jK,#Koe`K,$'jZUK1%oA$Ao&%'Pj&%1o6!'jA!1j,!,jA!1j,!,jA!1j,!,jA!UZ4,!1",
"j,!,jA!PZ$ZU!1o1!1o1!1o1!1o1!1o1!1o1!Aj#;o7'#;o&!Ae#'Z;!Ae#'Z;$1;Uo;!Ae#'Z;!6so`!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!Pkf6$1o1&",
",jA$6AZj'!1C`o'#FoZAZo6$`U$Ze&$Zjo;&%P`$6;!PU$V!PU$V!PU$V!F`$(!PU$V!PZ$ZU!PZ$ZP!PZ$ZP!PZ$ZP!Aj#;ok6#;o&!Fj1&Fj1&2$`P!Fj1",
"&$jA%UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!Fe$eK#PZ&!,o,&`Z&!'jA&!jF#`Z$Z`$;oU;UoF$1'$jP'tV&!ZjbjZ!ZjbjZ!ZjbjZ!,oA'6jA!ZjbjZ!PZ$ZU!ZP$",
"PZ!ZP$PZ!ZP$PZ!Aj#;o&;o&!,`ojZ;#,`ojZ;#Aj6'6jA!,`ojZ;&jA%UZ$ZU!UZ$ZU!UZ$ZU!UZ$ZU!,oF,Fo6!FejV1$'`'%Uj,&#ZU&!UZ#oA$Ao%;UZ",
"`j'#1o;$Z;t!V&!ZU4,!ZU4,!ZU4,#A`pP#ZU4,!PZ$ZU!ZP$PZ!ZP$PZ!ZP$PZ!Aj#;o&;o&$1;Uo;$1;Uo;!'PjojP%1;Uo;%jA%UZ$ZU!UZ$ZU!UZ$ZU!",
"UZ$ZU#A`pK#1Z`<,&%Pj1$ZP$eF!V$`K#`P$P`&!,jF$Ao,t&!Fe$G!KZ$(!KZ$(!KZ$(%PK$KZ$(&%F`$`F!F`$`F!F`$`F!;o'!Aot$2$`P!2$`P$A`1$2",
"$`P%jA%Fe$eF!Fe$eF!Fe$eF!Fe$eF%ZK%Ae$V!6U6#Kj1%Aj;,Ko'!;oA,Fo,#FjF,FjF&!Ue%Pj$,UAt!,oF,;j;!,oA'6j;!,oA'6j;!,oA'6j;$'o,$,",
"oA'6j;%KA$,oF1Fo,!,oF1Fo,!,oF1Fo,!'oK1`o2,#,P1&Aj6'6jA!Aj6'6jA$';o,#Aj6'6jA%jA%,oF,Fo'!,oF,Fo'!,oF,Fo'!,oF,Fo'$,o,%'oK,A",
"o6!FoF!FoF4!'KeoZ;$F`o`A%KjojK&!1o;%ZU$1oUt#AZoeK$A`oeK$A`oeK$A`oeK&UjU$A`oeK%Aj,%AZoZ;$AZoZ;$AZoZ;$FkPqP#[&!'UjojP#'Ujo",
"jP%PeZ$'UjojP&UZ62#A`o`A$A`o`A$A`o`A$A`o`A&UjU%;ZoeF$'#Zsj%'&#'&$'&$a&;1%'t&'&#'&#'&#'&%'&'&!K6&#'&#'&#'&!(&!1P,&%,&#,&!",
"'&$,&#1ZpZ%'&#'&#'&#'&%'&!'xxt$eA!PU$UP!PUt!UP$16!1,$'K6%,1!61&16!1,!'6'$'6'!'6't,1$1,%,6&!'&!,Z6&%UF&1`K&;A!1K'$1P;!P&#",
"KZ1j&#ZK$,PA!K'$,4%B!'Z&!'Z;$Q!FU'#'`F&!,1!61&#PK$AU';Z,&$jA!UZ$ZU!PZt!ZP#Zoe`ZP$1oU%PZ`eoZ'!'Zoe`ZP#eK$Ke#KoK#F`o`A$PZ$",
"ZP%`o6$;eoeF&Fj,&#Ke'%1jF`P%`j!Fo6$ZFZ`Z&#K`;e%1VjeU#QU`e%Um,$,eP`K&!UZ%'`f,$Pe'&!PZ`eo`&Fe'%Pej6&%jA!UZ$ZU!PZ!61&16!ZP!",
"6o,!6oP%1'%Pj6!,o;!;o,!6jP#Fj$eK#,F,!1oF1Fo1#PZ$ZP%1A'#1oK1Fo;&61&#;,&61!';'$',#1%,#1&';'K`6K%,Ge`F#,'!1't&6,&!';'&';,%;",
",&#Po1!1o6%;,&!;1tjA!UZ$ZU!PZ`eoZ'!'Zoe`ZP!PZ$`P!,8,%P`$ZP!PZ$`P#,o;!1o,&!P`$UA#PZ$ZP&%Ke$`P#,8,%,8,%,8,%,8,%,1!61%;lP`&",
"!6;'ZP#,8,%,8,%,8,%,1!61$,1!61&,1!61$Pe$`P!'6!16$'6!16tjA!UZ$ZU!Pj6!,o;!;o,!6jP!V$ZP!AqK%PZ$V!V$ZP$ZU!P`$,o,!P`&#PZ$ZP%F",
"j$PZ$eA#AqK%AqK%AqK%AqK%PZ`eo`$ZU!'e`%'eoaZP#AqK%AqK%AqK%PZ`eo`#PZ`eo`%PZ`eo`#PZ$ZP!;oKeje1!;oKeje1&$jA!UZ$ZU!P`$ZP!PZ$`",
"P!PZ$`P%`K%PZ$V!V$ZP$;o,jA$,o,!1o;&!PZ$ZP$6Zj$PZ'A['&`K&#`K&#`K&#`K%Pj1!1o;#o;#P`%;o,!1oP&`K&#`K&#`K%Pj1!1o;!Pj1!1o;$Pj1",
"!1o;!PZ$ZP!;oF!'`P!;oF!'`P&$jA!UZ$ZU!PZ$V!V$ZP!;o,!1oP%`K%Pe$`K!K`$eP%eUo'$1o1!UkaA$Pe$jP#KoZF$PZ,eoK&!`K&#`K&#`K&#`K%P`",
"$`P!'o6#K`%PZ$`P&`K&#`K&#`K%P`$`P!P`$`P$P`$`P!PZ$ZP!;o,#Fe!;o,#Fe#',%jA!UZ$ZU!PZ$V!V$ZP!'`oaZP%`K%PeF,Ao1!1o;,FeP%KoU%1o",
"1!APoFA1$PjF,FjP!'oF&PZ#1eP&`K&#`K&#`K&#`K%PZ$ZU!'o6#K`%UZ$ZP&`K&#`K&#`K%PZ$ZU!PZ$ZU$PZ$ZU!PZ$ZP!;o$,6!;o$,6#'o6#,o1!Fe$",
"eF!Pe$`K!K`$eP$1;'ZP%`K%PZKkK$KkKZP%1o6%1o1#;o'&PZ`o[P!1o1&PZ$Fe&`K&#`K&#`K&#`K%PZ$ZU#jA#U`%Ke$jP&`K&#`K&#`K%PZ$ZU!PZ$ZU",
"$PZ$ZU!PZ$ZP!;o&!;o&$[61U`#,oF,Fo,!PjF,Ao1!1oA,FjP&!jA%`K%PZ!'&#'!ZP%Fe&6o6!'eU&!PZ!'%'oF&PZ$Pe&`K&#`K&#`K&#`K%PZ$ZU#U`1",
"6e`%1oA,FjP&`K&#`K&#`K%PZ$ZU!PZ$ZU$PZ$ZU&'j;!;o&!;o&$,PkP1$A`o`A#PZKojK$KjoKZP#;L`j'!3eU2'!PZt!ZP%eK&6o6!Ze64#PZ&#Ko`Q#P",
"Z'6KoK#3eU2'!3eU2'!3eU2'!3eU2'!PZ$ZU#1ZoZP`&KkKZP#3eU2'!3eU2'!3eU2'!PZ$ZU!PZ$ZU$PZ$ZU$1Pej#;o&!;ot!'&#'&#'&#'&AZUF,#Zso;",
"!FKt!KF$,Z,&1Z1!eso#AK&$;KUZ'!PZ,o`F$Zso;!Zso;!Zso;!Zso;!PZ$ZU%'t'&Zso;!Zso;!Zso;!PZ$ZU!PZ$ZU$PZ$ZU$6U;'#;o&!;oxwu&!A`A&",
"#'Z6%,P,%PK!KP&`1!;U$'UjU&#6j6#Znj1%FjK%PlP6#PkeU1#FnZ!Kn`!PZ$ZP!AnA!PU$Fe'!'j6&!ej1!1je!Pj;#Q!PlZA'#Pl`F$,nk,!,j6$6j,!P",
"K!6j;!KP!'eK$Fe'!6j1$,j6!PnK%'Pl!PU&%AjAjA&!ZU&FoF%'g'&o'!KF#1eaU&#eU$`U8Ko,%`e`%P`6;Po,!P`6;Zj,!Ke91!P`:!PZ$ZP!,6AoA6,!",
"PZ#'jK#'o6&!j`K!KZj!UoU#V!P`7FjK#P`7KjF#'7AoA7'#eF$Fe#KU!AjF!UK#Fo,!'jA$`U$P`#18;jF%KoA7!PZ&%;,!,;&';'&!1&!';'&1e#Z6#UP!",
"V&!Fj,$`P$[%'oAo'$PZ$`K!PZ#'jF!Ke&!PZ&!PZ$ZP$1o1$PZ#Fj'#'o6&!jK`!`Fj!UZj'!V!PZ$Aj#PZ$Pe&1o1&PZ$ZP#A`!KZK!ZA$eP!Ke%6o,!,o",
"6&!Ke'%`P%PZ!61%-!'6'!-!,:,!,:,!,:,#ZejaoeA!,#V&,jF%'$,o;%6j'j;$PZ$eF!PZ$V!Ke&!PZ&!PZ$ZP$1o1$PZ!'jF$'o6&!j;j1e;j!UP`A!V!",
"PZ$6o,!PZ$Fj&1o1&;o$j;#6j!UFU!e6$;o6o6&`P!K`&!,o;$-`P.!PZ`eo`$AZ!;o;!UA!KsF!KsF!KsF#,UP16j1'%V&Z`#6,&Ke&KZ!ZP$P`6;U`'!PZ",
"$V!Ke>'!P`+!P`8`P$1o1$P`6Pj'$'o6&!j;P`KAj!VFZ!V!PZ$U`#PZ#,eU&1o1&,o6!1o'#1o!`6`!o,%`jZ&!;o1j;&!UZ$1soj!Pj1!1o;#6e!F`F!e6",
"&Fj1&Fj1&Fj1$Z;!6Z&!V%;o1#o;&jK&`F!F`$PoekA#PZ$V!Koh6!PsF!PoloP$1o1$PojoU%'o6&!jA;o1Aj!V,o,V!Pj[k;#Pjfo`,&1o1&!eK!Fe$'o,",
"j!j'o'%AoA&#g&!6o1%-`P-'!P`$`P#'o'UKU!o'%6o;&6o;&6o;#',j6,KP,&V%eP$o;%;o,%'o6'6o'#PZ#6jF!PZ$V!Ke&!P`/'!PZ$ZP$1o1$PZ!Ao,$",
"'o6&!jA!,!Aj!V!ZFV!PeKF6%P`;Ko,&!1o1&!PZ!ZP%j6e!e6j&`f&#AoA&!eP&#`P%PZ$ZU$j1e1e,e%,jF&,jF&,jF$Aeofje`&V%j`Ro;%[&;s;#PZ$K",
"e!PZ$V!Ke&!P`&!PZ$ZP$1o1$PZ#eP$'o6&!jA$Aj!V!A`PU!PZ&#PZ#eK&!1o1&!;o'j;%`KZ!ZF`%Aj,jF&!1o1&Fj'&#`P%PZ$ZU$Z;e!j;Z$'eU&'eU&",
"'eU&6Z#e1&!V%To;$,o;&PZ)ZP#PZ$PZ!PZ$jF!Ke&!P`&!PZ$ZP$1o1$PZ#Ao,#'o6&!jA$Aj!V!'oZU!PZ&#PZ#Fj'&1o1&!'oAo'%UZP!PZU$'jF!Fj'&",
"1o1%'jA&$`P%PZ$ZU$PUZ!`PK$Z`'&Z`'&Z`'&FP!'o'$,2[2&#o;$Kj&!eK$Fe#P`16Kj;!P`1;Uj,!Ke5!P`&!PZ$ZP!'1AoA1'!PZ$eU#'oF4'!jA$Aj!",
"V#UoU!PZ&#PZ#'jF&1o1&#b&PjF!KjK$Ke#'jK&1o1%Pe64%`P%PZ$ZU$AjK!PeA#Fo;3,!Fo;3,!Fo;3,#UA!1e%Uso'&!o;$jK&,o6$6o,!PqZA#PpjZ1#",
"Ks`!P`&!PZ$ZP!AsA!PZ$Ao,!'so6!jA$Aj!V#;oU!PZ&#PZ$Kj&1o1&#KoK&Fo;!AoA#,oA$Ao,%1o1%ZsZ%`P%PZ$ZU$6oA!Fo1#UsU!UsU!UsUxxwvut&",
"%KZ&#KlP&$K6%6j1$,j6&'&%'&!Uj,$UK#Uj,$UK!1[j$UK$FnK#PkeU1#PU&$PkeU1$PZ$ZP$PU&!'j6!Q$KlP!PK#'j6&!`l;&#'j6&!KlP&,nk,%K6&A`",
"kPt#';'$,;'&#K`&#,7`U&$jA&`U$P`%K]K&K]K$1A`,#;e'!1A`,#;e'#'U6#;e'$UZPe7,#P`6;Zj,!UZ&$P`6;Zj,#PZ$ZP#UejV1$'o6!ZF$,7`U!ZF#",
"'o6&!8o;&#'o6&!,7`U&'7AoA7'%jA%,oF7,!`6&%PoP#ZoeoZ&!K`$'6'%ZU&'7jP71#6o,!,o6$UA$AU$UA$AU%`,!,j6%`,!,j6$'UZ!,j6%eG`&PZ#'j",
"F!UjVP;%PZ#'jF!espe!F`eG,$'o6!P6&!ZU!P6#'o6&%o;&#'o6!,&#ZU!'&!1o1%'7jP71!Fe&p`6&#;Z;!;`'!,o6&K`$`Z&ZU&6so`$`P!K`$'Z!U`Z'",
"Z'!'Z,jZU!Z'$`,!ZK&`,!ZK$7!`,ZK%'o6F`&PZ$V!UeLUoP$PZ$V!,U`.`U,#PZ'A6$'o6&%ZU&'o6&%o;&#'o;F`&#ZU;j'&1o1%6so`!K`&rZ6t%ZP&K",
"`#Fj,&ZU&$jA&!;o1j;$6K1Z!F1K6!6K,Z!U1K6!AZeb%AZeb%,[KA`&6o'Fe7'!,U`,'!V!UZ$Fo'!,U`,'!V#P`8`P$PZ`Zje'!'o6&%ZU&'o6#2&o;#,6",
"$'ojZ,&#Zj`1&!1o1&#jA%K`&soZ6&#'UjqP&K`!1oA&!ZU&$jA&2jej2#;K6U$K;!;K,jPU!K;%,j1&#,j1&#,j1&Fe!Fok,!`q;!V!UZ$6o,!`q;!V#Pol",
"oP$Po,!'o;!'o6&%ZU&'o6!,p'%o;#eo6#FoK&$;jZ&!1KPoPK1&jA%K`&sqP&!U`1(ZP&Koej`&#ZU&$jA%'lol'!;K6Z!6,K;!;K,`AU!K;%`F!Z1&`FKZ",
"U&`F!Z1$UZ1K`&PZ$V!UZ#'UZ$PZ$V#PZ$ZP$P`$ZP!'o6&%ZU&'o6!'e`&o;#Ue,!P`o6&#Ae`U&!1PUoUP1$KZo`['!K`&sojF'&!jF$eP&Ke;Pj,&!ZU&",
"$jA&#1o1%,U!ePe'U,!,U,Z!e'U,$KZ!L,%KZ'P!P;$KZ!L,$eojo`&PZ$V!Uoejo`6$PZ$V#PZ$ZP$PZ$ZU!'o6&%ZU&'o6&%o;&!1'o6&#1'ZU&$1o1&;A",
"jUB'!K`&rjF'%FoF!P`1,FjP&K`#`Z&!V&$jA%'lol'#`1!6'1`$`61!,6`$1j,1`!`'#1j,#,e1#1j,1`!`'!'o;!F`&PZ$jF!U`7,&PZ$jF#PZ$ZP$PZ$Z",
"U!'o6&%V&'o6&%oA&#'o6&%V&$1o1&#jA%K`&pjF'&!KoK!,ZojKZP&K`#1oA&Aj;2'%UZ62#2;o;2$,ZPFPZ,$,ZPFPZ,#'eA!AeZj'!'eA#AZ1#'eA!AeZ",
"j'!6o,!Fe2,#P`1;Uj,!UZ&$P`1;Uj,#PZ$ZP$PZ$ZU!'oF4'%Aj;2'!'oF4'%UZ62%'oF4'%Aj;2'%1o1&#UZ62!K`&jF'&%'%'&%K`$Kj,%'Pjp6%1ZpZ%",
"1o1&#,6,&#,6,%PU&`'!PU#6j[A!PU&`'!Fj#FqK#PpjZ1#UZ&$PpjZ1$PZ$ZP$PZ$ZU!'so6%'Pjp6!'so6%1Upj%'so6%'Pjp6%1o1&#1ZpZ!K`&'xwv%'",
";,&';1&'6'&1;,$,1$1,$61!,6&!'&#';,1`,$61!16&!',&%,'&`if`&';'&%;K!K;&#6';',6$,1!61$'6!16$'6'$'6'!-!'6'!-#6,$,6#,:,#6&1&'K",
"'%,8,%,1$'6'&$,t!PjeoZ'#Pj`oU$PlP#'ej`j`'!UZ$ZU#`ejFjf%KoK&UoepK$ekUke%,jK&%Kj,%FspF&,o,&#;`jA!Fj`;%,oUe[eU#PZ`eo`#;oKej",
"e1#jK$Fj#AZ!;o;!UA#Kj'!'jP#KsF!,oP;K;Ko,%,o,%AqK%Fe$Z`&$1j1&%1o6!'jA!1j,!,jA!1o1!1o1!Ae#'Z;!UZ$ZU!,`'1o;!j;$FoF%1o1!Po;#",
";j!;o;!j;#'`Zt!Z`'$'ese'$'!,o,!'$;`jF'$'Kj`;#,o6,o,6o'!Pj1!1o;!;oF!'`P#P`$`P#6e!F`F!e6$eU!Pe'&!Fj1#;oZF`oA&,o,&#`K%Fe#Ao",
"1&$`ZtP`$6;!PU$V!PZ$ZP!Fj1&UZ$ZU%'o,!`FtPU!6jZP#F`!,o,!`F#Ue't!'eU%AsA$6jU6o6Uj6!UeF'&#'KjU!,o,'o',o'!P`$`P!;o,#Fe#6o,!,",
"o6#'o'UKU!o'$1oKo1&!6o;$;`$e;$QUoUQ&`K%Fe!,jF&$Fj,tV&!ZjbjZ!ZP$PZ!,`ojZ;#UZ$ZU#;ZeofoF!6O6#UP'eAPU#F`!,ofoF!AoUOA!AOUoA%",
"eqe&;UjojU;#UeA&%;`U!,o,'o',o'!PZ$ZU!;o$,6$jF!Fj%j1e1e,e&KoK&!,jF%FP$UK$QUoUQ&`K%Foeje%'U'!1o;t!V&!ZU4,!ZP$PZ$1;Uo;!UZ$Z",
"U!,o;1o6-'!6T6#UPV!PU#F`!,o;7,!FoYUF!FYUoF%AqA&#ZeU&AfA&AfA#,o,'o',o'!PZ$ZU!;o&$P`!`P%Z;e!j;Z&`j`&'eU&6e'!'j;&,o,&#`K%Fj",
"AKo1$,f,`Ut#Fe$G!KZ$(!F`$`F!2$`P!Fe$eF!F`!'o,!'t!Kje'!`F#F`!,o,&U`'t!'`U&!eoe&#Kj,jK&!Af;!;fA%,o,'o',o'!PZ$ZU!;o&$6o1o6%",
"PUZ!`PK%Kj,jK%Z`'&FoeUjoK&,o,&#`K%Fe#Z`%,ek't#,oF,;j;!,oA'6j;!,oF1Fo,!Aj6'6jA!,oF,Fo'!6j,AoF,j6$FoF%;oP,Ao,#1o1FoF1e1#'e",
"Ut!Ue'&!AoA&!,o;!;o,&#AP!PA&!,o,'o',o'!PZ$ZU!;o&%eZe&AjK!PeA$1o;!;o1#Fo;3,!,jA,A1Aj,#(1o1(#3eU2'!Fe#,jF%,e;t%AZoeK$A`oeK",
"$AZoZ;#'UjojP$A`o`A$Poe1eoU%KoK%`Zeo`A%UojAjoP%1jA&%Aj1&$Z&$1$1t&%,o,'o',o'!PZ$ZU!;o&%KoK&6oA!Fo1#'eU$Ue'!UsU#'&'$jsj#Zs",
"o;!Fe$Ao1%'t&#'&#'&#'&#,&#'&!'$'&!'%,F#'&#'$'&!,1&%1,xxwu!'F'&!'ZF!;`,#1F6#6H;#,F1$,`;!FZ'%1,!6@6$;j;&'t&,K$P,#'&#1'!'1#",
"`P!P`!6j6!,1$'jF!'eF#Ke!;j1$1%1#,UZ1!6Z!FnF#6$A'!F!'A#1`1$F6!6F$1`1!FMF!'TQ'!FMF!,3,!FOF!ONt%,o,&!Z`'1jA#;eKeA!;LeP!Ae`F",
"%Aj1'`Z$,oF!PiP$`U`%UKU'!,Z`Z,#QK#'`U'['#U`!Aj,#Pe!'jF!`U!U`!1o1!KU,#Fj'#P`!'jF![$`o`#KoK!Z`Kj,Ke!,9eK!PoP!'oA6o6Ao'#Ke'",
"!'oU!Uo'!'eK#PWP!'OL'!PWP!ele!KYK!YXt%,o,&Kj,'eK$F6!;Z$PK#;'PF&Pe',jK#;o1t6j'e6$1;U6!KF!FK!,P!P,#'`jZ'$;o(oA#;o'![!`P!P`",
"!1o1!'Fj'!ZU$`U!;o,'oA#1q1!FoF!j;!PpA&!`K!FoF!'o;1o1;o'$;,#,'!',#,;vuLPoPL#6o1![&#UF#,jZ1$PF&!`Z!6o6!Kjt!UF!FZ#1`;P6!PA!",
"AP!1K!K1$ZoU%Kj!1o1#Pe#jK!ZP!P`!1o1!ZeU#ZU#1o;!;o,'oA$eoe$'#,'#,'&#1,&!'#'#'vut&#VZoZV#'eK!Aj,%'ZP&FU$PF&1jA!Pe'!UZ#K_K!",
",j'!'j1!,ZAU6!1`U`,#ZAZ$[,`U#'jK!Ue#'jF!Ao,!A;!;A!'K'!'%1P'!;P$P;!AK%1wut%,o,&1oA!Pe'#,`F$U6!;Z$PF%'eP!Ao1#;6#;J;!L$L#',",
"($,%'6$,U'!'Z,!,K,!K6#,A'!6;wvut,o,&!Ao1!`Z#Uj[P!6eZe;!KZfZ,#Z`!1oAxvt$'P'&#;6!,A,!181#'6'#19'!,A,!6;xvt!",
0 };
/* LG_FONT_END */
#endif

#if !defined(LOGUIA_NO_DEFAULT_FONT) && !defined(LOGUIA_NO_FONT_2X)
/* LG_FONT2X_BEGIN: made by tools/bake_font.c, do not edit by hand.
   Font: JetBrains Mono (SIL Open Font License 1.1), 30 px. */
#define LG__ATLAS2_W 512
#define LG__ATLAS2_H 259
#define LG__FONT2_LINE 40
#define LG__FONT2_GLYPHS 332
static const lg_glyph lg__glyphs2[LG__FONT2_GLYPHS] = {
{32,0,0,0,0,0,31,18},{33,374,151,6,23,6,9,18},{34,128,244,10,10,4,9,18},{35,226,176,16,22,1,9,18},{36,18,0,14,32,2,4,18},{37,287,125,18,24,0,8,18},
{38,306,125,19,24,0,8,18},{39,139,244,4,10,7,9,18},{40,79,0,10,30,5,5,18},{41,90,0,10,30,3,5,18},{42,467,223,16,16,1,12,18},{43,0,244,16,15,1,14,18},
{44,144,244,6,10,6,26,18},{45,343,244,10,4,4,19,18},{46,298,244,6,6,6,26,18},{47,248,34,14,29,2,6,18},{48,326,125,14,24,2,8,18},{49,243,176,15,22,2,9,18},
{50,381,151,14,23,2,8,18},{51,396,151,14,23,2,9,18},{52,259,176,13,22,2,9,18},{53,411,151,14,23,2,9,18},{54,426,151,16,23,1,9,18},{55,273,176,15,22,2,9,18},
{56,341,125,16,24,1,8,18},{57,443,151,16,23,1,8,18},{58,75,223,6,18,6,14,18},{59,289,176,6,22,6,14,18},{60,275,223,14,17,2,13,18},{61,151,244,14,10,2,16,18},
{62,290,223,14,17,2,13,18},{63,460,151,12,23,3,9,18},{64,263,34,16,29,1,8,18},{65,296,176,16,22,1,9,18},{66,313,176,14,22,2,9,18},{67,358,125,14,24,2,8,18},
{68,328,176,14,22,2,9,18},{69,343,176,13,22,3,9,18},{70,357,176,14,22,2,9,18},{71,373,125,14,24,2,8,18},{72,372,176,14,22,2,9,18},{73,387,176,12,22,3,9,18},
{74,473,151,14,23,1,9,18},{75,400,176,15,22,2,9,18},{76,416,176,14,22,3,9,18},{77,431,176,14,22,2,9,18},{78,446,176,14,22,2,9,18},{79,388,125,14,24,2,8,18},
{80,461,176,15,22,2,9,18},{81,280,34,14,29,2,8,18},{82,477,176,15,22,2,9,18},{83,403,125,14,24,2,8,18},{84,493,176,16,22,1,9,18},{85,488,151,14,23,2,9,18},
{86,0,200,16,22,1,9,18},{87,17,200,18,22,0,9,18},{88,36,200,16,22,1,9,18},{89,53,200,16,22,1,9,18},{90,70,200,14,22,2,9,18},{91,295,34,8,29,6,6,18},
{92,304,34,14,29,2,6,18},{93,319,34,8,29,4,6,18},{94,87,244,14,12,2,9,18},{95,399,244,16,3,1,31,18},{96,312,244,8,5,4,7,18},{97,82,223,14,18,2,14,18},
{98,0,176,14,23,2,9,18},{99,97,223,14,18,2,14,18},{100,15,176,14,23,2,9,18},{101,112,223,14,18,2,14,18},{102,85,200,15,22,1,9,18},{103,30,176,14,23,2,14,18},
{104,101,200,14,22,2,9,18},{105,418,125,15,24,2,7,18},{106,101,0,12,30,2,7,18},{107,116,200,15,22,2,9,18},{108,132,200,17,22,0,9,18},{109,305,223,16,17,1,14,18},
{110,322,223,14,17,2,14,18},{111,127,223,14,18,2,14,18},{112,45,176,14,23,2,14,18},{113,60,176,14,23,2,14,18},{114,337,223,13,17,3,14,18},{115,142,223,14,18,2,14,18},
{116,150,200,15,22,1,9,18},{117,157,223,14,18,2,14,18},{118,351,223,16,17,1,14,18},{119,368,223,18,17,0,14,18},{120,387,223,16,17,1,14,18},{121,75,176,16,23,1,14,18},
{122,404,223,14,17,2,14,18},{123,328,34,14,29,2,6,18},{124,343,34,4,29,7,6,18},{125,348,34,14,29,2,6,18},{126,253,244,14,7,2,17,18},{160,0,0,0,0,0,31,18},
{161,92,176,6,23,6,14,18},{162,197,95,14,26,2,10,18},{163,99,176,15,23,2,8,18},{164,419,223,16,17,1,11,18},{165,166,200,16,22,1,9,18},{166,363,34,4,29,7,6,18},
{167,62,95,14,28,2,8,18},{168,321,244,12,5,3,7,18},{169,495,200,16,20,1,8,18},{170,166,244,8,10,5,8,18},{171,17,244,17,15,0,15,18},{172,268,244,12,7,3,19,18},
{173,354,244,10,4,4,19,18},{174,0,223,16,20,1,8,18},{175,416,244,10,3,4,8,18},{176,175,244,10,10,4,8,18},{177,172,223,16,18,1,13,18},{178,35,244,10,15,4,5,18},
{179,64,244,10,14,4,6,18},{180,334,244,8,5,6,7,18},{181,115,176,14,23,2,14,18},{182,77,95,15,28,1,9,18},{183,305,244,6,6,6,18,18},{184,236,244,7,8,6,30,18},
{185,75,244,11,14,4,6,18},{186,186,244,8,10,5,8,18},{187,46,244,17,15,1,15,18},{188,183,200,18,22,0,9,18},{189,202,200,18,22,0,9,18},{190,221,200,18,22,0,9,18},
{191,130,176,12,23,3,14,18},{192,368,34,16,29,1,2,18},{193,385,34,16,29,1,2,18},{194,402,34,16,29,1,2,18},{195,419,34,16,29,1,2,18},{196,436,34,16,29,1,2,18},
{197,114,0,16,30,1,1,18},{198,240,200,18,22,0,9,18},{199,131,0,14,30,2,8,18},{200,453,34,13,29,3,2,18},{201,467,34,13,29,3,2,18},{202,481,34,13,29,3,2,18},
{203,495,34,13,29,3,2,18},{204,0,65,12,29,3,2,18},{205,13,65,12,29,3,2,18},{206,26,65,12,29,3,2,18},{207,39,65,12,29,3,2,18},{208,259,200,16,22,0,9,18},
{209,52,65,14,29,2,2,18},{210,146,0,14,30,2,2,18},{211,161,0,14,30,2,2,18},{212,176,0,14,30,2,2,18},{213,191,0,14,30,2,2,18},{214,206,0,14,30,2,2,18},
{215,102,244,12,12,3,15,18},{216,212,95,16,25,1,8,18},{217,221,0,14,30,2,2,18},{218,236,0,14,30,2,2,18},{219,251,0,14,30,2,2,18},{220,266,0,14,30,2,2,18},
{221,67,65,16,29,1,2,18},{222,276,200,15,22,2,9,18},{223,143,176,15,23,2,8,18},{224,229,95,14,25,2,7,18},{225,244,95,14,25,2,7,18},{226,259,95,14,25,2,7,18},
{227,274,95,14,25,2,7,18},{228,289,95,14,25,2,7,18},{229,167,95,14,27,2,5,18},{230,189,223,17,18,0,14,18},{231,434,125,14,24,2,14,18},{232,304,95,14,25,2,7,18},
{233,319,95,14,25,2,7,18},{234,334,95,14,25,2,7,18},{235,349,95,14,25,2,7,18},{236,449,125,15,24,2,7,18},{237,465,125,15,24,2,7,18},{238,481,125,15,24,2,7,18},
{239,0,151,15,24,2,7,18},{240,16,151,14,24,2,8,18},{241,31,151,14,24,2,7,18},{242,364,95,14,25,2,7,18},{243,379,95,14,25,2,7,18},{244,394,95,14,25,2,7,18},
{245,409,95,14,25,2,7,18},{246,424,95,14,25,2,7,18},{247,207,223,12,18,3,12,18},{248,37,223,16,19,1,13,18},{249,439,95,14,25,2,7,18},{250,454,95,14,25,2,7,18},
{251,469,95,14,25,2,7,18},{252,484,95,14,25,2,7,18},{253,281,0,16,30,1,7,18},{254,93,95,14,28,2,9,18},{255,298,0,16,30,1,7,18},{256,108,95,16,28,1,3,18},
{257,46,151,14,24,2,8,18},{258,84,65,16,29,1,2,18},{259,0,125,14,25,2,7,18},{260,101,65,17,29,1,9,18},{261,61,151,15,24,2,14,18},{262,315,0,14,30,2,2,18},
{263,15,125,14,25,2,7,18},{264,330,0,14,30,2,2,18},{265,30,125,14,25,2,7,18},{266,345,0,14,30,2,2,18},{267,45,125,14,25,2,7,18},{268,360,0,14,30,2,2,18},
{269,60,125,14,25,2,7,18},{270,119,65,14,29,2,2,18},{271,159,176,18,23,1,9,18},{272,292,200,16,22,0,9,18},{273,178,176,16,23,2,9,18},{274,125,95,13,28,3,3,18},
{275,77,151,14,24,2,8,18},{276,134,65,13,29,3,2,18},{277,75,125,14,25,2,7,18},{278,148,65,13,29,3,2,18},{279,90,125,14,25,2,7,18},{280,162,65,13,29,3,9,18},
{281,92,151,14,24,2,14,18},{282,176,65,13,29,3,2,18},{283,105,125,14,25,2,7,18},{284,375,0,14,30,2,2,18},{285,390,0,14,30,2,7,18},{286,405,0,14,30,2,2,18},
{287,420,0,14,30,2,7,18},{288,435,0,14,30,2,2,18},{289,450,0,14,30,2,7,18},{290,33,0,14,31,2,8,18},{291,3,0,14,33,2,4,18},{292,190,65,14,29,2,2,18},
{293,205,65,18,29,-2,2,18},{294,309,200,18,22,0,9,18},{295,328,200,16,22,0,9,18},{296,224,65,12,29,3,2,18},{297,107,151,15,24,2,7,18},{298,139,95,12,28,3,3,18},
{299,195,176,15,23,2,8,18},{300,237,65,12,29,3,2,18},{301,123,151,15,24,2,7,18},{302,250,65,12,29,3,9,18},{303,48,0,15,31,2,7,18},{304,263,65,12,29,3,2,18},
{305,436,223,15,17,2,14,18},{308,465,0,18,30,1,2,18},{309,484,0,15,30,2,7,18},{310,0,34,15,30,2,9,18},{311,16,34,15,30,2,9,18},{312,452,223,14,17,3,14,18},
{313,276,65,14,29,3,2,18},{314,291,65,17,29,0,2,18},{315,32,34,14,30,3,9,18},{316,47,34,17,30,0,9,18},{317,345,200,14,22,3,9,18},{318,360,200,17,22,0,9,18},
{319,378,200,14,22,3,9,18},{320,393,200,19,22,0,9,18},{321,413,200,17,22,0,9,18},{322,431,200,17,22,0,9,18},{323,309,65,14,29,2,2,18},{324,139,151,14,24,2,7,18},
{325,65,34,14,30,2,9,18},{326,120,125,14,25,2,14,18},{327,324,65,14,29,2,2,18},{328,154,151,14,24,2,7,18},{329,169,151,17,24,-1,7,18},{330,152,95,14,28,2,9,18},
{331,211,176,14,23,2,14,18},{332,339,65,14,29,2,3,18},{333,187,151,14,24,2,8,18},{334,80,34,14,30,2,2,18},{335,135,125,14,25,2,7,18},{336,95,34,14,30,2,2,18},
{337,150,125,14,25,2,7,18},{338,202,151,17,24,1,8,18},{339,220,223,16,18,1,14,18},{340,354,65,15,29,2,2,18},{341,220,151,13,24,3,7,18},{342,110,34,15,30,2,9,18},
{343,165,125,15,25,1,14,18},{344,370,65,15,29,2,2,18},{345,234,151,13,24,3,7,18},{346,126,34,14,30,2,2,18},{347,181,125,14,25,2,7,18},{348,141,34,14,30,2,2,18},
{349,196,125,14,25,2,7,18},{350,156,34,14,30,2,8,18},{351,248,151,14,24,2,14,18},{352,171,34,14,30,2,2,18},{353,211,125,14,25,2,7,18},{354,386,65,16,29,1,9,18},
{355,403,65,15,29,1,9,18},{356,419,65,16,29,1,2,18},{357,226,125,15,25,1,6,18},{358,449,200,16,22,1,9,18},{359,466,200,15,22,1,9,18},{360,186,34,14,30,2,2,18},
{361,242,125,14,25,2,7,18},{362,436,65,14,29,2,3,18},{363,263,151,14,24,2,8,18},{364,201,34,14,30,2,2,18},{365,257,125,14,25,2,7,18},{366,64,0,14,31,2,1,18},
{367,182,95,14,27,2,5,18},{368,216,34,14,30,2,2,18},{369,272,125,14,25,2,7,18},{370,451,65,14,29,2,9,18},{371,278,151,14,24,2,14,18},{372,466,65,18,29,0,2,18},
{373,293,151,18,24,0,7,18},{374,485,65,16,29,1,2,18},{375,231,34,16,30,1,7,18},{376,0,95,16,29,1,2,18},{377,17,95,14,29,2,2,18},{378,312,151,14,24,2,7,18},
{379,32,95,14,29,2,2,18},{380,327,151,14,24,2,7,18},{381,47,95,14,29,2,2,18},{382,342,151,14,24,2,7,18},{383,482,200,12,22,4,9,18},{8211,365,244,14,4,2,19,18},
{8212,380,244,18,4,0,19,18},{8216,195,244,6,10,6,9,18},{8217,202,244,6,10,6,9,18},{8220,209,244,12,10,3,9,18},{8221,115,244,12,11,3,8,18},{8222,222,244,13,10,3,26,18},
{8226,244,244,8,8,5,16,18},{8230,281,244,16,7,1,25,18},{8364,357,151,16,24,0,8,18},{8592,237,223,18,18,0,12,18},{8594,256,223,18,18,0,12,18},{9654,17,223,19,20,0,10,18},
{9660,54,223,20,19,-1,11,18},{10003,484,223,16,16,1,12,18},
};
static const char *const lg__font2_rle[] = {
"p&%B,t(t$-t$'1t$6V6t&'!'t&$'1&%6V6t$',&%,LAt&#AKF'&$6L6t2%1,&!6'%'6&!,LAt&#AKF'&$6L6&%6'%'6t$AL'&$1'%'1t$6L,&$1L;t#,1&$'",
"FKF%;L,&#6L6t!;L1&$AK1%1KA&FK1%6K;&%-t$-t&$FKFt#'LFt&#p&$Ap'tZo'&%1Zjpj`;&%1joj,tZokoZt!'A`K!K`A't%6joj'&!ZokoZ&%,Zjq`A&",
"#Pp;t&;pK&$6qj6&#'`pe1!1o`&`oj,#1p`&!Pp;t&;pK&$6qj6&#`oj,#1p`t!;pK&$`oj,#1joZt!1pZ&$1jqAtFpZ&$;pZ'!FpP&#6qj6&%Aqj6&#PoZ%",
"ZoP&UoU%eoK&$PpPt!UpKt&!ZqZt'`qUu&'eoZt!Zo'&$KsqU&$PqF&%,oU#Uo,&%FjpK!KpjFt$PqA&,oU#Uo,&#AsqZ'&!`oj1t$,joZ&$6paoj6&!FoeP",
"ojA`oK%,qF#Fq,&!`oj1t$,joZ&$6paoj6&,qF#Fq,&%,joZ&$,qF#Fq,&%'eoe'&#1joeUpA&%eq1&$;pZKpP&#6paoj6&#ApU`oj6&!6pF(Fp6&;ojF'1P",
"p1&#'r'&%,qjt&ZpPpZ&$'`ojKpUu%FpAt!Zo'&#6q`FAZqF&#;q1&%Fo6#6oF&$Pqj;!;jqPt#Aq1&Fo6#6oF&!1qeK;ZqP&!'eoe't#`oe'&#6jo`(Zoj6",
"&Zo6!;jpj,&jp6#6pe&#'eoe't#`oe'&#6jo`(Zoj6&jp6#6pe&%'`oe'&%jp6#6petUoj1&#1joe,!UpA&$Ppet;rP&#6jo`(Zoj6&ApU!'`oj6&!KsoK&#",
"KsoA&%ZpZt!epUt%Zp;!;pZ&!'`oj6!;pUu#'jp't!`o,&#ep6%,pj'&#1F1t6oK#Ko6&!'ZpjF'$'FjpUt#6F1&!6oK#Ko6&!ZpF%'jp1&!1UZAt!;[1&#'",
"UZP'#'PZU'%;A'#,B'&!'A1%1A'&$1UZAt!;[1&#'UZP'#'PZU'%'A1%1A'&%;V1t,A1%1A,&%1[;&#'PZU,$KZU1&$;A't!;[K&#'UZP'#'PZU'$,VK$'PU",
"P'&!1PaP1&%1P[K,t'<'t!'A;'t$A[;$6[A&FV1$;V;u!PpU&%6Ujq`F%'pe&!Zp6u!eo[oe&#Fpe'&#'epAu!eo[oe&#joj'&PpAxxvt%1q;&$KsqZ'#6pK",
"&!ApFu!,FfF,&!'jp6&%6pj'u,FfF,&!,pU&!6pK&#-t$-t$-t$-t$-wu&#',t$',t$',t$',t$-u&$-u&$-vut&!AW'&#6qP`oKjpP#;p;&#-'#AOL'u#Fp",
"Kt!KpF#1OOt&%6pF&#-'%1ZjpjZ1&#1ZjpjZ1&#1ZjpjZ1&#1ZjpjZ1&#1ZjpjZ1%6f;&!;f6!6f;&!;f6!6f;&!;f6!6f;&!;f6!,L;&$6L,!,L;&$6L,%,",
"Zjq`A&#,Zjq`A&#,Zjq`A&#,Zjq`A&#1Zjpj`;&#,KVA,!1L,%1Zjpj`;&#,KVA,!1L,%1Zjpj`;&#,KVA,!1L,t#ZeZ&1OOut&!ep1!Zo(ep,!;p;t#esp'",
"&!6f;&!;f6#eojt#'pe#Fss'&#`g&#6pFt$KsqK&KsqK&KsqK&KsqK&KsqK$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!'joe&$`oj'!'joe&$`oj'$As",
"qZ'%AsqZ'%AsqZ'%AsqZ'%KsqU&Aso;Fp1$KsqU&Aso;Fp1$KsqU&Aso;Fp1t#eoe&Fss'ut%'pZ#Zo'!Kp;!;p;t#`mq'&!6pA&!Ap6!'p`t$`p'!Ankq'&",
"!,r1&!6pFt#6q`B`q6$6q`B`q6$6q`B`q6$6q`B`q6$6q`B`q6#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6#Pp6&!1pP$Pp6&!1pP$1qeK;ZqP$1qeK;Z",
"qP$1qeK;ZqP$1qeK;ZqP$6q`FAZqF$6r[ojKp1#6q`FAZqF$6r[ojKp1#6q`FAZqF$6r[ojKp1t#eoe&Ankq'u#,KVA,!1L,!1pK#Zo'!,V;!;p;t&#Pp'&!",
"6pA&!Ap6!1pPt$Pp1&%Up'&!AokoF&!6pFt#ep6%6pe$ep6%6pe$ep6%6pe$ep6%6pe$ep6%6pe#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6#1pU&!Kp6",
"$1pU&!Kp6$ZpF%'jp1#ZpF%'jp1#ZpF%'jp1#ZpF%'jp1#ep6%,pj'#`pK'#,Ujp1#ep6%,pj'#`pK'#,Ujp1#ep6%,pj'#`pK'#,Ujp1t#eoet$Up'u!Aso",
";Fp1#jo`#Zo'&!;p;#6JF6&#Pp'&!6pA&!Ap6!;pAt$Fp;&%Up'&!Uo[oZ&!6pFt!'pe&!ep'!'pe&!ep'!'pe&!ep'!'pe&!ep'!'pe&!ep'!6pA&!Ap6!6",
"pA&!Ap6!6pA&!Ap6!6pA&!Ap6$`p'&eoe&`p'&eoe%joj'&PpA#joj'&PpA#joj'&PpA#joj'&PpA!'pe&!Zp6!'pj&,q1!'pe&!Zp6!'pj&,q1!'pe&!Zp6",
"!'pj&,q1t#eoet$Up'u6r[ojKp1#Up,!Zo'&!;p;#PsoK&#Pp'&!6pA&!Ap6!Ap6t$6pA&%Up'&!joLoj&!6pFt!1pK&!Kp1!1pK&!Kp1!1pK&!Kp1!1pK&!",
"Kp1!1pK&!Kp1!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6$ApF%6pK&ApF%6pK$,pU&!6pK!,pU&!6pK!,pU&!6pK!,pU&!6pK!6pK&!ApF!6pP&!`p1!6",
"pK&!ApF!6pP&!`p1!6pK&!ApF!6pP&!`p1t#eoet$Up'u`pK'#,Ujp1#;pjAZo'&!;p;#PsoK&#Pp'&!6pA&!Ap6!Fp6t$6pF&%Up'&1p<p1&6pFt!;p;&!;",
"p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6$'jo`%Pp,&'jo`%Pp,$6pF&#-'!6pF&#-'!6pF&#-'!6pF",
"&#-'!;p;&#-'!;p;&!Kp1!;p;&#-'!;p;&!Kp1!;p;&#-'!;p;&!Kp1t#eoet$Up't&%'pj&,q1#'`s1&!;p;&!,pK&#Pp'&!6pA&!Ap6!Fp6t$6pF&%Up'&",
"Fp(pF&6pFt!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6%Pp1$joZ&#Pp1$joZ%6pFt!6pFt!6",
"pFt!6pFt!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1t#eoet$Up't&%6pP&!`p1%FjrZ,%;p;&!,pK&#Pp'&!6pA&!Ap6!Fp6t$6pF&%Up'&Zo`#",
"`oZ&6pFt!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6%1pP#;pA&#1pP#;pA%6pFt!6pFt!6pF",
"t!6pFt!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1t#eoet$Up't&%;p;&!Kp1&,Zrj;$;p;&!,pK&#Pp'&!6pA&!Ap6!Fp6t$6pF&%Up'&joP#Pp",
"'%6pFt!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&`oj'!Uoj'&$`oj'!Uoj'%6pFt!6pFt!6",
"pFt!6pFt!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1!;p;t!;p;&!Fp1t#eoet$Up't&%;p;&!Fp1&#Zo`qK#6pK&!;pF&#Pp'&!6pA&!Ap6!Fp6t$6pF&%Up'%6p;",
"#;p6%1pP&!1pP!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&Ap;'pP&%Ap;'pP&6pFt!6pFt!",
"6pFt!6pFt!;p;#6JF6!6pK&!Zp1!;p;#6JF6!6pK&!Zp1!;p;#6JF6!6pK&!Zp1t#eoet$Up't&%;p;&!Fp1&#Zo'Fpj#,pe&!Up6&#Pp'&!6pA&!Ap6!Ap;",
"t$;p;&%Up'%Kp'#'pK%'pj&!KpA!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&'joZ;p6&%'j",
"oZ;p6&6pFt!6pFt!6pFt!6pFt!;p;#PsoK!,pe&'q1!;p;#PsoK!,pe&'q1!;p;#PsoK!,pe&'q1t#eoet$Up't&%;p;&!Fp1&#Zo'!Fp6#jp1%'jp,&#Pp'",
"&!6pA&!Ap6!1pKt$Kp1&%Up'%`oe%eo`&`p;&ep1!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap",
"6&!PpZoet!PpZoe&!6pFt!6pFt!6pFt!6pFt!;p;#PsoK#epA$'Kq1!;p;#PsoK#epA$'Kq1!;p;#PsoK#epA$'Kq1t#eoet$Up't&%6pK&!Zp1&#Zo'!,pP",
"#;qU;6PjpK&$Pp'&!6pA&!Ap6!'pZt$Zp'&%Up'$'pP%Pp'%6qZA6PjpU#;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6!6pA&!Ap6",
"!6pA&!Ap6!6pA&!Ap6&!1rKt!1rK&!6pFt!6pFt!6pFt!6pFt!;p;&!,pK#;qjKPkKp1!;p;&!,pK#;qjKPkKp1!;p;&!,pK#;qjKPkKp1t#eoet$Up't&%,",
"pe&'q1!KV$Zo'#jo`$Psq`$1J`pKI6!6pA&!Ap6#joet$jojtUp'$6pA*Ap6&Fsqe'#;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6",
"!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#`q,t#`q,&!6pFt!6pFt!6pFt!6pFt!;p;&!,pK$KsoAFp1!;p;&!,pK$KsoAFp1!;p;&!,pK$KsoAFp1t#eoet$Up'u",
"epA$'Kq1!Pp6#Zo'!6pP%;erjA%FssqU!6pA&!Ap6#Up6t!6pUtUp'$KssK&!;ZrjF%;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!;p;&!;p;!6pA&!Ap6",
"!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#ApZt$ApZ&#6pFt!6pFt!6pFt!6pFt!;p;&!,pK%1P[F1!Fp1!;p;&!,pK%1P[F1!Fp1!;p;&!,pK%1P[F1!Fp1!17&$",
"eoet$Up'u;qjKPkKp1!ApZ'!Zo'!UpA&!'16'&!FssqU!6pA&!Ap6#1pe'&%'ep,t`oj%`ss`&$Zo6'&!6pK&!Kp6!6pK&!Kp6!6pK&!Kp6!6pK&!Kp6!6pK",
"&!Kp6!1pK&!Kp1!1pK&!Kp1!1pK&!Kp1!1pK&!Kp1&#ApAt$ApA&#,pP&!1pP!,pP&!1pP!,pP&!1pP!,pP&!1pP!6pK&!;pFt!Fp1!6pK&!;pFt!Fp1!6pK",
"&!;pFt!Fp1!Kp;&#joZt$`oju#KsoAFp1#`pjF`oAep`u#;oe,&#1pK&!Kp1$UpU&%UpUt1p`$'pU51Up'&!'p`K'&'pe&!ep'!'pe&!ep'!'pe&!ep'!'pe",
"&!ep'!'pe&!ep'!'pe&!ep'!'pe&!ep'!'pe&!ep'!'pe&!ep'&#`oj't$`oj'&$pj&!KpA#pj&!KpA#pj&!KpA#pj&!KpA!,pe&!Up6t!Up,!,pe&!Up6t!",
"Up,!,pe&!Up6t!Up,!;pU&!1pKt#1p`u$1P[F1!Fp1#1esqe,&$'.&%;oj,&$'pe&!ep'$,jpP'&'Ppj,tKpP$;pA&!;p;&#1Aeoe'&ep1%1pe$ep1%1pe$e",
"p1%1pe$ep1%1pe$ep1%1pe$ep1%1pe$ep1%1pe$ep1%1pe$ep1%1pe&#1pPt$1pP&%`p;&ep1#`p;&ep1#`p;&ep1#`p;&ep1#jp1%'jp,t'pj$jp1%'jp,t",
"'pj$jp1%'jp,t'pj#,pj'&Zp;t#KpPutFp1$'KereP'&%Zp;&%ZoUtep1%1pe&1epjK'!'Kjpe1&),F`pj,$Pp,&!'pP&%;p;&;qU<Uq;$;qU<Uq;$;qU<Uq",
";$;qU<Uq;$;qU<Uq;$;pjA16Uq;$;pjA16Uq;$;pjA16Uq;$;pjA16Uq;&#Kp6t$Kp6&%6qZA6PjpU$6qZA6PjpU$6qZA6PjpU$6qZA6PjpU$;qU;6PjpK&*",
",A`pP$;qU;6PjpK&*,A`pP$;qU;6PjpK&*,A`pP$KqU;6PjpU&#),F`pj,utUp,&!,`o1t!ApPteoet;pjA16Uq;&!,eqK!Kq`,&6sq;%eoe&$eoe&!AKPjo",
"j'&!PsqP&PsqP&PsqP&PsqP&PsqP&UsqU&UsqU&UsqU&UsqU&$joet%joet!Ksqe'%Ksqe'%Ksqe'%Ksqe'%Psq`&1sqe'%Psq`&1sqe'%Psq`&1sqe'%Zsq",
"`,&!6sq;ut'pj&$Zo't,joe'tApj[&$UsqU&$'A`oK!Ko`A'&!6soZ1%,pP&$Pp,&ZpjU6&$;ere;&#;ere;&#;ere;&#;ere;&#;ere;&#AereA&#AereA&",
"#AereA&#AereA&$;pFt$;pFt#6`rjF&#6`rjF&#6`rjF&#6`rjF&#;erjA&!1spU,&!;erjA&!1spU,&!;erjA&!1spU,&!AerjF&$6soZ1u&*,A`pP&$Zo'",
"tZp1t#FZq&%AereAt#16!61&%,D1'&!ApA&$;pA&)t$'2't!'2't!'2't!'2't!'2't!'2't!'2't!'2't!'2't6B't$6B't%'16't!'16't!'16't!'16't",
"!'16'&$'E6't'16'&$'E6't'16'&$'E6't'16't,D1'u&!1sqe'&$Zo't2,t&)t!'2'xxwv%1spU,&%,1xxxt!'E6'xxxxxxvt!1fA&#Pf6!'fKt#'fKt!'i",
"g6&$6gA&6f6$AK1%1KA&$6L,!'FK;!1ifUF1t$AKF'&$6L6t#,'&$'FKA%AKF'&!2%1,&AK1%1KA&$6L,!'FK;&#6L6t&#6fK&$','t$-&#ZieF!Kf6t!Fie",
"Z&%,KZf,!;f;!,fUF,&%;f;%,LAt&%AKF't6L6t#2%1,&$6'%'6&#FKF't&1L1&#,FKA&$1,&6'&!6pF&!1p`#'pPt#,pPt!,sq;&$6q`&;p6$PoZ%ZoP&#,",
"joU#Uoj,!1ssPt!;pK&$6qj6&$6UepeP1&!ApP#PpF&'`pe1!1o`&PoZ%ZoP&#,joU#Uoj,&!;r;t&!Pp1&1UeqeU,&#6`jpj`6%esoK!1pPt!Ksoe&$Ajr,",
"!;p;!,rj6&$;p;&Pp;t&#;pKt6qj6&%'`pe1!1o`&#`oj,#1p`&!;pUt%,jo`'&!,eqK&!KpA$eoj,&6pF&!Up6#'pPt#,pPt!'OZp;&$6r,%;p6$6pF(Fp6",
"&!'`o`'!Fp1#1pZMPeqP&%,joZ&$6paoj6&!;spj6&!ApPUpF&!FoePojA`oK&6pF(Fp6&!'`o`'!Fp1&!;p[p;t%'joe&KrjqjA&PsqP$eojN6#eoj't6Nj",
"oe&#1qePK'!;p;!'KPeq6&#;p;&!`oj1t&,joZt6paoj6&$FoePojA`oK&!,qF#Fq,&!FpAt$Zoj,&!'eojUpK&ep`#1qF&6pF&1pZ$'pPt#,pPt&#Ap;&$6",
"pjoK%;p6%KsoK&#Uoj,!6pA$1pF&6ep;&$`oe'&#6jo`(Zoj6%;qZ;A`q6&!ArF&#Zo6!;jpj,&!KsoK&#Uoj,!6pA&!;pZ(Zp;t$ApF%UpZ6'!'6`p6$Fq`",
"B`qA#eoe&#FpAt&eoe&#PpK&;p;&KpF&#;p;&!'eoe't%`oe'&%6jo`(Zoj6&#Zo6!;jpj,&#jp6#6pe&$Up6t!Kp6&!'eoj1!KpK%PpK$jp1&6pF&Zp6$'p",
"Pt#,pPt&#Ap;&$6pUoe%;p6&1PaP1&#1[1#PZF%1pF&!ApP&#;[1&#'UZP'#'PZU'$Zp1%ApU&#A[A&$;A'#,B'&$1PaP1&#1[1#PZF&!'PUP'$KUP't#Zp,",
"$6pF&#Zoe'!'jp1%1pj'!eoe&#,pZt&eoe&#Up,&;p;&,pU&#;p;&#1UZAt$;[1&%'UZP'#'PZU'&!;A'#,B'&$'A1%1A'&$'UZPt,UZA&#KZU1$A[6%;6%'",
"A1&!6pF%1pZ%'pP&#AL,!,pPt&#Ap;&$6p;p1$;p6ut!1pF&!'p`ut#'p`&!eojw&#,pZ%eo`&$1pA!;pZ&!Zp;!eoe&$Zp,t%eoe&#Zp&!;p;&!pU&#;p;w",
"vu&6pF%Zp1%'pP&!6p`#,pPt&#Ap;&$6p1`oP$;p6&#-t$-&#1pF&#ep&$,'t$,'&#1pF&!;Q'&#,'vut&#Kp;$1p6&%eoK!FpA&!ApF!eoe&$;pKt%eoe&#",
"Pp'&;p;&,pK&#;p;wvu&6pF$6pU&'pP&'joj,#,pPt&#Ap;&$6p6Foj$;p6%1ZjpjZ1&#1ZjpjZ1%1pF&!,pZ&6UepeP1&#6UepeP1%'pPt%6UepeP1%6f;&",
"!;f6!6f;&!;f6!6f;&!;f6!,L;&$6L,&%eoj%;ptUoU!Pp,&!,pP!eoe&%joet%eoe&#Kp1&;p;&;pA&#;p;&#`gt$`gt$`gt$`gt$`g&#iifK!iifK!iifK",
"!iifK%6pF$`p1&'pP&UpF$,pPt&#Ap;&$6p6,p6#;p6$KsqK&KsqK$1pF&!FpA%;spj6&;spj6%Zoj't#;spj6$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!'joe&$",
"`oj'&$6pP%Koe&1AF6!Po`!Pp'&!,pP!eoe&%Pp6t$eoe&#Fp6&;p;&Fp1&#;p;&!,r1t!,r1t!,r1t!,r1t!,r1&!sspP!sspP!sspP!sspP%6pZGKpU&!'",
"pP%;pZ%,pPt&#Ap;&$6p;!ZoU#;p6#6q`B`q6$6q`B`q6#1pF%,Fjp,$;qZ;A`q6$;qZ;A`q6$ApjAt;qZ;A`q6#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6#Pp6&!",
"1pP&%Up1%Po`%FrZPo`!Pp'&!,pP!eoe&%1pUt$eoe&#;p;&;p;&Pp'&#;p;&!AokoFt!AokoFt!AokoFt!AokoFt!AokoF&!peON;!peON;!peON;!peON;",
"%6sq1&!'pP$'joj,%,pPt&#Ap;&$6p;!Aoj'!;p6#ep6%6pe$ep6%6pe#1pe]`rK%Zp1%ApU$Zp1%ApU$'ZqjUA,&!Zp1%ApU#6pA&!Ap6!6pA&!Ap6!6pA&",
"!Ap6#1pU&!Kp6&$'jo`&UoZ$1pjLko`!Pp'&!,pP!eoet`oj't#eoe&#Ap6&;p;&Pp'&#;p;&!Uo[oZt!Uo[oZt!Uo[oZt!Uo[oZt!Uo[oZ&!pUt!pUt!pUt",
"!pUt%6pjfjpF&!'pP$UpA&,pPt&#Ap;&$6p;!'pA!;p6!'pe&!ep'!'pe&!ep'!1sre6%'p`&!eoj#'p`&!eoj&AjsU,$'p`&!eoj#6pA&!Ap6!6pA&!Ap6!",
"6pA&!Ap6$`p'&eoe&%ApF&UoZ$Pp,#,p`!Pp'&!,pP!eoetFpAt#eoe&#Poj&!;p;&Ap6&#1L1&!joLojt!joLojt!joLojt!joLojt!joLoj&!pUt!pUt!p",
"Ut!pUt%6pF#,pj'&'peVZpZ&!,pPt&#Ap;&$6p;#UoZ!;p6!1pK&!Kp1!1pK&!Kp1!1peWjp,&1pF&!;Q'!1pF&!;Q'&'K`re,#1pF&!;Q'!6pA&!Ap6!6pA",
"&!Ap6!6pA&!Ap6$ApF%6pK&%`p'&UoZ$Zo`%`o`!Pp'&!,pP!eoet'p`t#eoe&'6eoU&!;p;&,pZ1't%1p<p1&%1p<p1&%1p<p1&%1p<p1&%1p<p1&pUt!pU",
"t!pUt!pUt%6pF$PpK&'sq;&!,pPt&#Ap;&$6p;#;p'6p6!;p;&!;p;!;p;&!;p;!1pF$KpA&'pPt!'pPt&$,FjpZ#'pPt!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6",
"$'jo`%Pp,&$,pU&!UoZ$`oP%Po`!Pp'&!,pP!eoet!Up,t!eoe!ZseK'&!;p;&!,PsoZtFp(pF&%Fp(pF&%Fp(pF&%Fp(pF&%Fp(pF&pUt!pUt!pUt!pUt%6",
"pF$,pj'%'peWpe'&,pPt&#Ap;&$6p;$joF6p6!;p;&!;p;!;p;&!;p;!1pF$,pe&!Zoj't!Zoj't&%,`p'#Zoj't6pA&!Ap6!6pA&!Ap6!6pA&!Ap6%Pp1$j",
"oZ&%Kp;&!UoZ$`oP%Po`!Pp'&!,pP!eoet!;pKt!eoe!ZreP6&#;p;&#FjsZtZo`#`oZ&%Zo`#`oZ&%Zo`#`oZ&%Zo`#`oZ&%Zo`#`oZ&pUt!pUt!pUt!pUt",
"%6pF%PpK%'pP$PpK&,pPt&#Ap;&$6p;$Po`6p6!;p;&!;p;!;p;&!;p;!1pF%Pp;&ApjAtApjAt&%6pA#ApjA&%6pA&!Ap6!6pA&!Ap6!6pA&!Ap6%1pP#;p",
"A&%joj&#UoZ$`oP%Po`!Pp'&!,pP!eoet#jojt!eoe!;CFZpF&!;p;&'`ojPFC;tjoP#Pp'&$joP#Pp'&$joP#Pp'&$joP#Pp'&$joP#Pp'%pUt!pUt!pUt!",
"pUt%6pF%'joj'$'pP$'jp1%,pPt&#Ap;&$6p;$6p;p6!;p;&!;p;!;p;&!;p;!1pF%,p`&'ZqjUA,&!'ZqjUA,t&!joU#'ZqjUA,&6pA&!Ap6!6pA&!Ap6!6",
"pA&!Ap6&`oj'!Uoj'&$6pK&#UoZ$`oP%PoZ!Pp,&!,pP!eoet#Kp6teoe&#Uoe&!;p;&;p;&#*%6p;#;p6&#6p;#;p6&#6p;#;p6&#6p;#;p6&#6p;#;p6%p",
"eYW;#peYW;#peYW;#peYW;&6pF&KpK$'pP%;p`%,pPt&#;pA&$6p;%eoPp6!;p;&!;p;!;p;&!;p;!1pF&Up6&!AjsU,&!AjsU,$Zoj&#'joZ%AjsU,$6pA&",
"!Ap6!6pA&!Ap6!6pA&!Ap6&Ap;'pP&%Up1&#UoZ$Uoe%eoP!Fp;&!;pF!eoet#1pUteoe&#Fp,&;p;&Kp,&#;p;%Kp'#'pK&#Kp'#'pK&#Kp'#'pK&#Kp'#'",
"pK&#Kp'#'pK%ssoK#ssoK#ssoK#ssoK&6pF&'joj'#'pP&UpF$,pPt&#1pZ&$6p;%Kojp6!;p;&!;p;!;p;&!;p;!1pF&6pZ&#'K`re,&!'K`re,#Pp,&!Ap",
"P&'K`re,#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&'joZ;p6&$'p`&$UoZ$Ap;#;pA!;pU&!Zp1!eoet$`p'&%eoe&#;p;&;p;&Up'&#;p;%`oe%eo`&#`oe%eo`&",
"#`oe%eo`&#`oe%eo`&#`oe%eo`%pj_]A#pj_]A#pj_]A#pj_]A&6pF&!KpK#'pP&'jp1#,p`JI1&$ep`J1!6p;%1r6!;p;&!;p;!;p;&!;p;!1pF&!`p1&%,",
"FjpZ&%,FjpZ#;pZ&!`p;&$,FjpZ#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&!PpZoe&%ApA&$UoZ%`pfp`#,q,%,pj#eoet$ApA&%eoe&#Ap6&;p;&Kp1&#;p;$'p",
"P%Pp'&'pP%Pp'&'pP%Pp'&'pP%Pp'&'pP%Pp'$pUt!pUt!pUt!pUt%6pF&!'joj'!'pP&!;p`#,sspK&$6sqK!6p;&`q6!;p;&!;p;!;p;&!;p;!1pF&!;pU",
"t!,`p't,`p'#`pjU;6PjpZt!,`p'!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&!1rK&%`p'&$Foe%'UrU'$KqU7UqK#eoet$'p`&%eoe&#Fp1&;p;&Ap;&#;p;$6pA",
"*Ap6&6pA*Ap6&6pA*Ap6&6pA*Ap6&6pA*Ap6$pUt!pUt!pUt!pUt%6pF&#KpK!'pP&#ZpF!,sspK&%,UesK!6p;&Fq6!;p;&!;p;!;p;&!;p;!1pF&#ep,t!",
"6pAt!6pA#,`sqe,t#6pA!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#`q,&$1pU&%6p&!'7'&!ZsqF$eoet%Up1&$eoe&#Pp,&;p;&1pF&#;p;$KssK&KssK&KssK&",
"KssK&KssK$pUt!pUt!pUt!pUwt%;p;&!;p;!;p;&!;p;u&$joUt#joU$'KerjFt&joU!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#ApZ&%Kp6&%'p6t&!AesK%eoe",
"t%6pK&$eoe&#Up&!;p;&'pP&#;p;$`ss`&`ss`&`ss`&`ss`&`ss`$pUt!pUt!pUt!pUwt%6pK&!Kp6!6pK&!Kp6t&#Zoj&#'joZ!Zoj&#'joZ&!f6'&!Zoj",
"&#'joZ!1pK&!Kp1!1pK&!Kp1!1pK&!Kp1&#ApA&%joet!`o`t&$'1Fp`%eoet&eoj&$eoe&#Zp'&;p;&'pZ&#;p;#'pU51Up'$'pU51Up'$'pU51Up'$'pU5",
"1Up'$'pU51Up'#pUt!pUt!pUt!pUu'-'t#'-'t#'.t%.'t!'-'&'pe&!ep'!'pe&!ep'&#'-'&!Pp,&!ApP!Pp,&!ApP&1pZF&!Pp,&!ApP!'pe&!ep'!'pe",
"&!ep'!'pe&!ep'&#`oj'&$;pKt!ApKuUpA$eoet&Kp;&#eoe&#Pp;&;p;&;pK&#;p;#;pA&!;p;$;pA&!;p;$;pA&!;p;$;pA&!;p;$;pA&!;p;#pUt!pUt!",
"pUt!pUuep6t#ep6t#UpAt$6p`t#ep6&!ep1%1pe$ep1%1pe&$ep6&!;pZ&!`p;!;pZ&!`p;&'1Ajo`&;pZ&!`p;#ep1%1pe$ep1%1pe$ep1%1pe&#1pP&%Up",
",t#Fp`6't&#,joj'#eoe/'t,pU#'/eoe&#ApeF1,#;p;#,1FepA&#;p;#Pp,&!'pP$Pp,&!'pP$Pp,&!'pP$Pp,&!'pP$Pp,&!'pP#pUt!pUt!pUt!pUt&%K",
"pKt#KpKt#;pZt$'eoj,t!KpK&#;qU<Uq;$;qU<Uq;&#KpK&$ZpjU;6PjpZ$ZpjU;6PjpZ&%Fp1&ZpjU;6PjpZ$;pjA16Uq;$;pjA16Uq;$;pjA16Uq;&#Kp6",
"&$'p`t%Krh't$FpP#esoKt!`p'!Ksoe&$Zs,!;p;!,sU'&#;p;#eoe&$eoe$eoe&$eoe$eoe&$eoe$eoe&$eoe$eoe&$eoe#p`JI6!p`JI6!p`JI6!p`JI6&",
"$1p`t#1p`t#'joe't$PpAt!1p`&%PsqP&PsqP&#1p`&%,esqe,$,esqe,&!FKUjo`&!,esqe,%UsqU&UsqU&UsqU&$joe&%FpAt&;Pes't%ep6!esoKt!ApF",
"!Ksoe&$'Fjq,!;p;!,qeK&%;p;!,pP&$Pp,!,pP&$Pp,!,pP&$Pp,!,pP&$Pp,!,pP&$Pp,!sspP!sspP!sspP!sspP&$`oj,t#`oj,t#Up6t$6pUt#`oj,t",
";ere;&#;ere;&$`oj,t!FjrjF&#FjrjF&$epeP,&$FjrjF&#AereA&#AereA&#AereA&$;pF&%17't&$,;Ct&1B6!:7,t!'71!,:7t!,7'!,7,!'7't!,7,!",
"ApA&$;pA!ApA&$;pA!ApA&$;pA!ApA&$;pA!ApA&$;pA!sspP!sspP!sspP!sspP&#'2,t#'2,t$2,t%,2't!'2,t$'2't!'2'&%'2,t%'16't!'16't)t$'",
"16't!'2't!'2't!'2't6B'xxxxwvu&!,LAt&AKF'&!6L6&#6'%'6&#2%1,t#AKF'&#AK1%1KAt`g&%'FKA%AKF'$1K;%'L&$'1&#iifK#AKF'$6L6&#6L6tP",
"kZ't$2%1,$AK1%1KA#ZiiZ&!-&%6L1t&!6L1t%AKF'%'FKA%AKF'%;JH;t!AKF'&'FKA%AKF'$;iih;&!.t'FKA%AKF'&;JH;$6f;&!;f6&$6L6t%6L6t&%P",
"p;t$;pK&!6qj6&`oj,#1p`%'`pe1!1o`t!;pK&$PoZ%ZoP&%,r1&%ApP#PpF%;oj'$Aoj&#;pe'&sspP#1jo`'!;pZ&#6qj6&$PrZ't'`pe1!1o`$PoZ%ZoP",
"#esse&PpP&#,jo`t&!,joZt%;pK&!ApP#PpF&`sq`t;pK&#ApP#PpF%;ssr;&!eoet!ApP#PpF&!`sq`$6pA&!Ap6&#6qj6t#6qj6t&%`oj1t!,joZ&!6pao",
"j6$,qF#Fq,$FoePojA`oKt,joZ&%6pF(Fp6&%AokoFtApPUpF&'joU1';eoP&#Zq;&peON;$1joeFpZ&#6paoj6&!PpK;pZ'&%FoePojA`oK$6pF(Fp6#FMZ",
"pZMF%'r'&!`oj,t&'`oe't$,joZ&$ApPUpF&!UdbU&%,joZ&%ApPUpF&1OZpZO1&!eoet#ApPUpF&#UdbU$6pA&!Ap6&!6paoj6t6paoj6t&$'eoe't`oe'&",
"6jo`(Zoj6$jp6#6pe%Zo6!;jpj,t`oe'tKsoKtUo[oZt!ArF&#6js`'&#Fq'&pUt%1jqZ&#6jo`(Zoj6%PpF#6joZ'&$Zo6!;jpj,%KsoK&#ApA&%ZpZ&!Pp",
"6t&!Pp1t%`oe'&%ArFu&!`oe'tArFt#;p;t#eoet$ArFu!6pA&!Ap6&6jo`(Zoj6&$6jo`(Zoj6t&$1UZA&%;[1&'UZP'#'PZU'#'A1%1A'%;A'#,B't;[1t",
"#1PaP1t!joLojt#A[A&%,KZ`UAt6A,&!pUt&1UZP&#'UZP'#'PZU'#'71%,7,&$;A'#,B'&!1PaP1&$ApA&%'<'&,UZAt&!1[;t%;[1t!A[Au&!;[1t#A[At",
"$;p;t#eoet%A[Au#6pA&!Ap6%'UZP'#'PZU'&!'UZP'#'PZU'wut&$1p<p1v&%pUw&%ApAw&#-v&;p;&#6NjojOK6ut$6pA&!Ap6wvut#Fp(pFv&%pUw&%Ap",
"Aw%1ZjpjZ1v#;p;&#PssqPt&$6f;&!;f6!6pA&!Ap6v&#ZiiZ!ZiiZ!ZiiZ!ZiiZ!6gA&6f6!Uf,&$'fU&#`gt!Zo`#`oZ&!1ieUF1&iifK!iifK!pUt!iif",
"K!1fF&!Ff1&1fAt!ZiiZ!ZiiZ&ApA&ZiiZ!'fKt!'ig6&$6gA&6f6!6gA&6f6$KsqK$1ifUF1&1ifUF1t!;p;&#KmqnjP!;iih;!6pA&!Ap6!6pA&!Ap6!;f",
",$AfK%f;!Uf,&$'fUt!esse!esse!esse!esse!6q`&;p6!6pP&$Kp6&!,r1tjoP#Pp'&6srU%sspP!sspP!pUt!sspP!1pF&!Fp1&6pFt!esse!esse&ApA",
"&esse!,pPt!,sq;&$6q`&;p6!6q`&;p6#6q`B`q6#1ssP%1ssPt;p;t#eoe&$;ssr;!6pA&!Ap6!6pA&!Ap6!1p6$KpZ$,p1!6pP&$Kp6t!FMZpZMF!FMZpZ",
"MF!FMZpZMF!FMZpZMF!6r,%;p6#`p'&!'jo`&#AokoF&%6p;#;p6&6pZMUjpZ'#peON;!peON;!peYW;#peON;!1pF&!Fp1&6pFt!FMZpZMF!FMZpZMF&ApA",
"&FMZpZMF!,pPt!'OZp;&$6r,%;p6!6r,%;p6#ep6%6pe#1pZMPeqP$1pZMPeqP&%;p;t#eoe&$1OZpZO1!6pA&!Ap6!6pA&!Ap6!,p;$Uoj`$1p,#`p'&!'j",
"o`t&!ApA&%ApA&%ApA&%ApA&6pjoK%;p6#;pK&!Fp;&#Uo[oZ&%Kp'#'pK&6pF%'UpK#pUt!pUt!ssoK#pUt!1pF&!Fp1&6pFt&ApA&%ApA&%ApA&%ApA&,p",
"Pt&#Ap;&$6pjoK%;p6!6pjoK%;p6!'pe&!ep'!1pF&6ep;#1pF&6ep;&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#pF$`j`j$;p$;pK&!Fp;t&!ApA&%ApA",
"&%ApA&%ApA&6pUoe%;p6$`oj'&eo`&$joLoj&%`oe%eo`&6pF&'eo`#pUt!pUt!pj_]A#pUt!1pF&!Fp1&6pFt&ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6pU",
"oe%;p6!6pUoe%;p6!1pK&!Kp1!1pF&!ApP#1pF&!ApP&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#eoK$jeZo'#Foe%`oj'&eo`t&#ApA&%ApA&%ApA&%Ap",
"A&6p;p1$;p6$;pF%Ap;&#1p<p1&#'pP%Pp'%6pF&!Kp'!pUt!pUt!pUt!pUt!1pF&!Fp1&6pF!,AVK1&$ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p;p1$;p6",
"!6p;p1$;p6!;p;&!;p;!1pF&!'p`#1pF&!'p`&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#ZoU#'oZUo1#KoZ%;pF%Ap;t&#ApA&%ApA&%ApA&%ApA&6p1`",
"oP$;p6%eoj'$eoe&$Fp(pF&#6pA*Ap6%6pF&!Ap;!pUt!pUt!pUt!pUt!1pF&!Fp1&6pF;soF&#ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p1`oP$;p6!6p1`",
"oP$;p6!;p;&!;p;!1pF&#ep#1pF&#ep&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#UoZ#1oPKo;#UoP&eoj'$eoet&$ApA&%ApA&%ApA&%ApA&6p6Foj$;p",
"6%ApA#;pA&$Zo`#`oZ&#KssK%6pF&!;p;!pUt!pUt!pUt!pUt!1pF&!Fp1&6pFeoZUr6&!ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p6Foj$;p6!6p6Foj$;p",
"6!;p;&!;p;!1pF&!,pZ#1pF&!,pZ&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#Koe#;oFAoF#`oF&ApA#;pAt&$ApA&%ApA&%ApA&%ApA&6p6,p6#;p6&eo",
"e#`oe&%joP#Pp'&!`ss`%6pF&!;p;!pUt!pUt!pUt!pUt!1pF&!Fp1&6peP,#'Kpe&!ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p6,p6#;p6!6p6,p6#;p6!;",
"p;&!;p;!1pF&!FpA#1pF&!FpA&$;p;t#eoet%;p;&#6pA&!Ap6!6pA&!Ap6#Ap#Fo;6oK#eoA&!eoe#`oet&%ApA&%ApA&%ApA&%ApA&6p;!ZoU#;p6&Ap;6",
"pA&$6p;#;p6&'pU51Up'$6pF&!;p;!peYW;#peYW;#pUt!peYW;#1pZOKZp1&6q,%'q'&ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p;!ZoU#;p6!6p;!ZoU#;",
"p6!;p;&!;p;!1pF%,Fjp,#1pF%,Fjp,&$;p;t#eoet%;p;&#6pA&!Ap6!1pK&!Kp1#6p'!Po1,oU#p6&!Ap;6pAt&%ApA&%ApA&%ApA&%ApA&6p;!Aoj'!;p",
"6&'jo`Zoj'&$Kp'#'pK&;pA&!;p;$6pF&!;p;!ssoK#ssoK#pUt!ssoK#1ssp1&6p`&!Up6&ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p;!Aoj'!;p6!6p;!A",
"oj'!;p6!;p;&!;p;!1pe]`rK$1pe]`rK&%;p;t#`oet%;p;&#6pA&!Ap6!'pe&!ep$,p1!Zo(o`!,p,&!'jo`Zoj't&%ApA&%ApA&%ApA&%ApA&6p;!'pA!;",
"p6&!FrF&%`oe%eo`&Pp,&!'pP$6pF&!;p;!pj_]A#pj_]A#pUt!pj_]A#1pnlp1&6pK&!Ap6&ApA&%ApA&%ApA&%ApA&,pPt&#Ap;&$6p;!'pA!;p6!6p;!'",
"pA!;p6!;p;&!;p;!1sre6%1sre6t;p;t#Pp,t$;p;&#6pA&!Ap6#ep1%1p`$'p6!ej#k!1p&$FrFuApA&%ApA&%ApA&%ApA&6p;#UoZ!;p6&!'jpj'&$'pP%",
"Pp'%eoe&$eoe$6pF&!;p;!pUt!pUt!p`JI6!pUt!1pF&!Fp1&6pF&!Ap6&ApA&%ApA&AHUpUHA&ApA&,pPt&#Ap;&$6p;#UoZ!;p6!6p;#UoZ!;p6!;p;&!;",
"p;!1peWjp,&1peWjp,t!;p;t#6peKI1&#;p;&#6pA&!Ap6#;qU<UqA%joA'o`#`o';oe&$'jpj'uApA&%ApA&%ApA&%ApA&6p;#;p'6p6&#KpK&%6pA*Ap6$",
",pP&$Pp,#6pF&!;p;!pUt!pUt!sspP!pUt!1pF&!Fp1&6pF&!Ap6&ApA&%ApA&esse&ApA&,pPt&#Ap;&$6p;#;p'6p6!6p;#;p'6p6!;p;&!;p;!1pF$KpA",
"&1pF$KpAt!;p;t$ZspF&#;p;&#6pA&!Ap6$PsqK&`oK,oU#Uo1FoZ&%KpKu!ApA&%ApA&%ApA&%ApA&6p;$joF6p6&#;p;&%KssK$ApA&$;pA#6pF&!;p;!p",
"Ut!pUt!sspP!pUt!1pF&!Fp1&6pF&!Ap6&ApA&%ApA&esse&ApA&,pPt&#Ap;&$6p;$joF6p6!6p;$joF6p6!;p;&!;p;!1pF$,pe&1pF$,pet!;p;t%;jsF",
"&#;p;&#6pA&!Ap6%;esP&!UoP6oP#Ko6KoU&%;p;u!ApA&%ApA&%ApA&%ApA&6p;$Po`6p6&#;p;&%`ss`t%'ZoK$6pF&!Ap;!pUt!pUt&%PoU$pUt!1pF&!",
"Fp1&6pF&!Ap6&ApA&%ApA&$'ZoKtApA&,pPt&#Ap;&$6p;$Po`6p6!6p;$Po`6p6!6pK&!Kp6!1pF%Pp;%1pF%Pp;t!Po1t%'oUt#;p;&#1pK&!Kp1&!'6jo",
"K&#KoZAoF#FoAUoK&%;p;u!ApA&%ApA&%ApA&%ApA&6p;$6p;p6&#;p;&$'pU51Up't$ZoP%6pF&!Kp'!pUt!pUt&$Ko`%pUt!1pF&!Fp1&6pF&!Ap6&ApA&",
"%ApA&$ZoPt!ApA&,pPt&#Ap;&$6p;$6p;p6!6p;$6p;p6!'pe&!ep'!1pF%,p`%1pF%,p`t!jo`K't#AojZ;t;p;&#'pe&!ep'&#PoZ&$Fo`Ko;#;oKZoA&%",
";p;u!ApA&%ApA&%ApA&%ApA&6p;%eoPp6&#;p;&$;pA&!;p;t#1p1%6pF&!`oe#pUt!pUt&#'joA%pUt!1pF&!Fp1&6pF&!Ap6&ApA&%ApA&#1p1t!ApA&,p",
"Pt&#;pA&$6p;%eoPp6!6p;%eoPp6#ep1%1pe#1pF&Up6$1pF&Up6t1;`oj,t!'6FpP&%;p;&$ep1%1pe&#'p;&$;ojUo1#1oUeo6&%;p;u!ApA&%ApA&%ApA",
"&%ApA&6p;%Kojp6&#;p;&$Pp,&!'pPt#;pA%6pF&PpP#pUt!pUt&#,pP%pUt!1pF&!Fp1&6pF&!Ap6&ApA&%ApA&#;pAt!ApA&,pPt&#1pZ&$6p;%Kojp6!6",
"p;%Kojp6#;qU<Uq;#1pF&6pZ$1pF&6pZt#,pFt%Uoj&%;p;&$;pjA16Uq;&#,pP&$1p`o'#'oZjo,&%;p;t&#AHUpUHA!AHUpUHA!AHUpUHA!AHUpUHA!6p;",
"%1r6&#;p;&$eoe&$eoet$ep`ZA!6pUCPep`'#p`JI6!p`JI6&$UpeZK!p`JI6!1pF&!Fp1&6pF&!Ap6!AHUpUHA!AHUpUHA%ep`ZA%AHUpUHA!,p`JI1&$ep",
"`J1!6p;%1r6!6p;%1r6$PsqP$1pF&!`p1#1pF&!`p1&$;KPep,t!LZpP&%;p;&%UsqU&%UpeZK&'pk%kp'&%;p;t&#esse!esse!esse!esse!6p;&`q6&#;",
"p;&#,pP&$Pp,t#1PepK!6srZ'$sspP!sspP&$,K`pZ!sspP!1pF&!Fp1&6pF&!Ap6!esse!esse%1PepK%esse!,sspK&$6sqK!6p;&`q6!6p;&`q6%;ere;",
"%1pF&!;pU#1pF&!;pU&$KpjU;t!'q`K'&%;p;tAereAt,KepZ&!jp`%epjt;p;t&#esse!esse!esse!esse!6p;&Fq6&#;p;&#ApA&$;pAt&)!6sjZK;'%s",
"spP!sspPt!)!sspP!1pF&!Fp1&6pF&!Ap6!esse!esse&#)%esse!,sspK&%,UesK!6p;&Fq6!6p;&Fq6&!'2'&!1pF&#ep,!1pF&#ep,&#)t&)t#;p;t#'2",
"'t&)&!epU%Zp`t;p;xxxvt$6'%'6t$AKF'&%-&$'FKA%AKF'&#'2,&%,KZg'!1f,!;f6t%;JH;&1JI'$;JH;#6gF&6f6ut&#PUt%-%;KA$'LFt&#;L,&$1L;",
"t16'$7&!1'&1&!,LAt&#AL'&$6L6&%1'%'1&!,LAt&#AL'&$6L6t7'#'61&!1'%'1&!,LAt&#AL'&$6L6&%1'%'1u`oj,#1p`t!;pK&%PpP&$ApP#PpF&'Pj",
"sU1&Ajs'!6p,!Ap;t%`sq`&Ksr'$`sq`#6qe&;p6&'FejP1&%,KfK,t!`ot!6`jq`6,pA%ApKt&1pU&$1jqA&$`pj;!'oj&Pp6#'joe&!PpAt&;pK&$;r;&#",
"`oj,#1joZ&!PpAt&;pK&$;r;&#,epe1!1o`&`oj,#1joZ&!PpAt&;pK&$;r;&#`oj,#1joZt&$,qF#Fq,&%,joZ&%'r'&$ApPUpF&,jsr6$1sp'!6p,!Ap;t",
"%UdbU&Adc'$UdbU#6r6%;p6&ZoZPk'&$eoVoet!`otKsqjo`&!Pp;t$'eo`'&#1joeUpA&!;ojKjoKZoU&qU#;q6&!Zp1t$,joZ&$;p[p;&,qF#Fq,&!Zp1t",
"$,joZ&$;p[p;&!FoePojF`oF%,qF#Fq,&!Zp1t$,joZ&$;p[p;&,qF#Fq,t&$jp6#6pet`oe'tZpZtArF&!`p`F2AUpj'#Zsp'!6p,!Ap;vt&6pjoU%;p6%,",
"oU#AoA&#6oF#Ko6t`o&%;q`A;Kjq6&#Zoj,t#Zoj,&#1joe'!PpA&PoA!1epj6&`pA#,q'&!'eoe't!'`oe'&#;pZ(Zp;&jp6#6pe&#'eoe't!'`oe'&#;pZ",
"(Zp;&Zo6!6jpj,&jp6#6pe&#'eoe't!'`oe'&#;pZ(Zp;&jp6#6pet&%'A1%1A'&%;[1t!'<'t!A[A&!'pe&!Zp;#jsp'!6p,!Ap;vt&6pKp,$;p6%;oF#,o",
"U&#Fo6#;oF&$6KjoUA,&!ep6%6pj&$'VFt!1V6&#'PUP'$FV1%1;,#';A'&!'A6%1F,&$1VAt!;V1&#'PUP'$KUP'%,A1%1A,&$1VAt!;V1&#'PUP'$KUP'%",
"6;'#,A;&#,A1%1A,&$1VAt!;V1&#'PUP'$KUP'%,A1%1A,vut&$6pK&!'-'!'sq'!6p,!Ap;!,AVF,v&$6p6joF$;p6%'j`'!Po6&#,oU(Uo,&!,`sojF%'p",
"e&Aq'xxu&#'pUt!'sq'!6p,!Ap6Fsj;&%`g&#iifK!ZiiZ!6p1Poe$;p6&Kpjoe&%ZokoZ&!'jqjoeqF$6pK%'jq6xwv&Uf,&$'fU!6iif,!6iif,!6iif,#",
"Zoj;t'sq'!6p,!ApAjo[r,&#,r1&!sspP!esse!6p61p;#;p6&!1KP6t!1Q1&#PpZ,`o!Ajoj,#;p;%Kr;&'AP[PF'&#'AP[PF'&#'AP[PF'&#'AP[PF'&#'",
"AP[PF'&$;KZUF1&%;KZUF1&%;KZUF1&%;KZUF1&%;FVF;&%;FVF;&%;FVF;&%;FVF;&%;FVF;&,L1&!1L,!,L1&!1L,!,L1&!1L,!,L1&!1L,t%6pP&$Kp6!",
"6ssp,!6ssp,!6ssp,#;jp`PA1&#esp'!6p,!ApeP,#'KpU&#AokoF&!peON;!FMZpZMF!6p6!`oZ#;p6ut!'pj#`o#KpA#;p;$,joZp;%;jsojA&;jsojA&;",
"jsojA&;jsojA&;jsojA&1`so`'&1`so`'&1`so`'&1`so`'&1`so`1&1`so`1&1`so`1&1`so`1&1`so`1$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&",
"`p'&!'jo`#1ONep,!1ONep,!1ONep,$,UsjP'%Usp'!6p,!Apj&!`oj&#Uo[oZ&!pUt&ApA&6p;!Ap,!;p6%'AP[PF'%,L1&!1L,!1pP#`o#1kK#;p;$Uoe;",
"p;$;qeVjq6$;qeVjq6$;qeVjq6$;qeVjq6$;qeVjq6$,jpjQjpe,$,jpjQjpe,$,jpjQjpe,$,jpjQjpe,$,jqfqj,$,jqfqj,$,jqfqj,$,jqfqj,$,jqfq",
"j,#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&;pK&!Fp;t!,pZt!,pZt!,pZ%6Zpere,$,jso'!6p,!ApU&!Pp,&!joLoj&!pUt&ApA&6p;!'joK!;p6$",
";jsojA$6pA&!Ap6!;pA#`o&$;p;#1p6;p;$ep6%Ap`$ep6%Ap`$ep6%Ap`$ep6%Ap`$ep6%Ap`$UpA'#'ApZ$UpA'#'ApZ$UpA'#'ApZ$UpA'#'ApZ$UpP1#",
"1PpU$UpP1#1PpU$UpP1#1PpU$UpP1#1PpU$UpP1#1PpU#6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&!`oj'&eo`t#Zp,t!Zp,t!Zp,$KpA'#1ZpU%6es",
"'!6p,!Ap;&!Fp1&1p<p1&pUt&ApA&6p;#Koj!6p6#;qeVjq6#6pA&!Ap6!;p;#`o&$;p;#`oZ!;p;#'VK&!jp'!'VK&!jp'!'VK&!jp'!'VK&!jp'!'VK&!j",
"p'!,p`&!eoj#,p`&!eoj#,p`&!eoj#,p`&!eoj#,pj&!jp,!,pj&!jp,!,pj&!jp,!,pj&!jp,!,pj&!jp,!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t",
"&!;pF%Ap;t!;pKt!;pKt!;pK%eo`&!Uoj'&;K`p'!6p,!Ap;&!Fp6&Fp(pF&pUt&ApA&6p;#,p;6p6#ep6%Ap`#6pA&!Ap6!;p;#`o&$;p;!;p1!;p;t#Kp1",
"t!Kp1t!Kp1t!Kp1t!Kp1!6pF&!Kp6!6pF&!Kp6!6pF&!Kp6!6pF&!Kp6!6pP&!Pp6!6pP&!Pp6!6pP&!Pp6!6pP&!Pp6!6pP&!Pp6!6pA&!Ap6!6pA&!Ap6!",
"6pA&!Ap6!6pA&!Ap6t&#eoj'$eoet#eoj't!eoj't!eoj'$1pF&!6pA&#;p'!6p,!Ap;&!Fp6&Zo`#`oZ&pUt&ApA&6p;$ZoZ1p6!'VK&!jp'!6pA&!Ap6!;",
"p;#`o&$;p;!eoP#;p;t#Fp6t!Fp6t!Fp6t!Fp6t!Fp6!Ap1&!1pF!Ap1&!1pF!Ap1&!1pF!Ap1&!1pF!Ap6&!6pA!Ap6&!6pA!Ap6&!6pA!Ap6&!6pA!Ap6&",
"!6pA!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&#ApA#;pAt!FpAt!FpAt!FpA%6pF&!6pF&#;p'!6p,!Ap;&!Fp6&joP#Pp'%pUt&ApA&6p;$;p;p6t!",
"Kp1!6pA&!Ap6!;p;#`o&$;p;Foj'#;p;%1KZnq6$1KZnq6$1KZnq6$1KZnq6$1KZnq6!FpZYUZpF!FpZYUZpF!FpZYUZpF!FpZYUZpF!Fp1&!1pF!Fp1&!1p",
"F!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&$eoe#`oet!,jo`t!,jo`t!,jo`&'p`&!Pp'&#;p'!6p,!Ap;&!Fp6%",
"6p;#;p6%peYW;&!ApA&6p;%eoUp6t!Fp6!6pA&!Ap6!6pF#`o#'B6#;pAjoF$;p;$6jss6#6jss6#6jss6#6jss6#6jss6!FsspF!FsspF!FsspF!FsspF!F",
"p1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&$Ap;6pAt!Up1t!Up1t!Up1&!ZpU,$1joU&$;p'!",
"6p,!ApF&!Kp1%Kp'#'pK%ssoK&!ApA&6p;%Fojp6$1KZnq6!6pA&!Ap6!,p`#`o#;pK#;peoe%;p;#6pjP6/Kp6!6pjP6/Kp6!6pjP6/Kp6!6pjP6/Kp6!6p",
"jP6/Kp6!FpKJI1!FpKJI1!FpKJI1!FpKJI1!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6t&$'",
"jo`Zoj't6pPt!6pPt!6pP&#'eqeU`o`;&%;p'!6p,!Ap`&!Up'%`oe%eo`%pj_]A&!ApA&6p;%'r6#6jss6!6pA&!Ap6#ep1!`o#Zp6#6r;%Kp6#KpA&!Fp6",
"!KpA&!Fp6!KpA&!Fp6!KpA&!Fp6!KpA&!Fp6!Fp,t!Fp,t!Fp,t!Fp,t!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!Fp1&!1pF!6pA&!Ap6!6pA&!Ap6!",
"6pA&!Ap6!6pA&!Ap6t&%FrFt!`oj't!`oj't!`oj'&$,PsoeA&%;p'!6p,!Aq,%,joe%'pP%Pp'$pUt&ApA&6p;&Uq6!6pjP6/Kp6!6pA&!Ap6#;qPeoAep`",
"$'q`&ep,#`oj'&!Kp6!`oj'&!Kp6!`oj'&!Kp6!`oj'&!Kp6!`oj'&!Kp6!;p;t!;p;t!;p;t!;p;t!;pA&!Ap;!;pA&!Ap;!;pA&!Ap;!;pA&!Ap;!;pA&!",
"Ap;!1pP&!Pp1!1pP&!Pp1!1pP&!Pp1!1pP&!Pp1t&%'jpj'tFpAt!FpAt!FpAt!'AKZjqK&$;p'!6p,!ApPjP16PjpA%6pA*Ap6$pUt&ApA&6p;&6q6!KpA&",
"!Fp6!6pA&!Ap6$Psqe,%`p;%1pj$joj&#jp6!joj&#jp6!joj&#jp6!joj&#jp6!joj&#jp6!1pZ&!'2'!1pZ&!'2'!1pZ&!'2'!1pZ&!'2'!1p`&!`p1!1p",
"`&!`p1!1p`&!`p1!1p`&!`p1!1p`&!`p1!'pe&!jp'!'pe&!jp'!'pe&!jp'!'pe&!jp'uKpKt'jo`t!'jo`t!'jo`t&!'Kjp1&#;p'!6p,!Ap;Zso`&KssK",
"$pUt&ApA&6p;&!`p6!`oj'&!Kp6!1pP&!Pp1%;`rjP'&epjA1;UqA$Zp;&Aq6!Zp;&Aq6!Zp;&Aq6!Zp;&Aq6!Zp;&Aq6!'jp'%'`p,!'jp'%'`p,!'jp'%'",
"`p,!'jp'%'`p,!'jp,%,pj#'jp,%,pj#'jp,%,pj#'jp,%,pj#'jp,%,pj$ep6%6pe$ep6%6pe$ep6%6pe$ep6%6peu!;p;tPp6t!Pp6t!Pp6t&$KpA&#;p'",
"!6p,!Ap;,PjqK&!`ss`$pUt&ApA&6p;&!Kp6!joj&#jp6!'pe&!jp'&!'eo,&#AssU%ApeK1'AUjUp6!ApeK1'AUjUp6!ApeK1'AUjUp6!ApeK1'AUjUp6!A",
"peK1'AUjUp6#ApjP1,AZpZ$ApjP1,AZpZ$ApjP1,AZpZ$ApjP1,AZpZ$;qU<Uq;$;qU<Uq;$;qU<Uq;$;qU<Uq;$;qU<Uq;$;qU7Uq6$;qU7Uq6$;qU7Uq6$",
";qU7Uq6u!;p;&%1pUt!1pUt!1pUt&%,pP&#;p'!6p,!Ap;$2&#'pU51Up'#pUt&ApAt&Zp,!Zp;&Aq6#ep6%6pe&$`o&#'joKAere;&!ZspKAp6#ZspKAp6#",
"ZspKAp6#ZspKAp6#ZspKAp6$Usqe'%Usqe'%Usqe'%Usqe'%PsqP&PsqP&PsqP&PsqP&PsqP&PsqP&PsqP&PsqP&PsqPu#;p;&%`oj,t!`oj,t!`oj,&%PpA",
"&!FpK&#;p'!6p,!Ap;t#;pA&!;p;#pUt&ApAt%,pj#ApeK1'AUjUp6#;qU7Uq6&$`o&#Koj'#'2'&%Fjq`K'Ap6$Fjq`K'Ap6$Fjq`K'Ap6$Fjq`K'Ap6$Fj",
"q`K'Ap6%;erjF'&!;erjF'&!;erjF'&!;erjF'&!6`r`6&#6`r`6&#6`r`6&#6`r`6&#6`r`6&#;ere6&#;ere6&#;ere6&#;ere6u$;p;&$ApFt!ApFt!Ap",
"FtApj6$'6ep6&#;p'!6p,!Ap;t#Pp,&!'pP#pUt&ApAt(1KepK$ZspKAp6$PsqP&%`o&#2,t&$,6't#,6't#,6't#,6't#,6't$'16,t!'16,t!'16,t!'16",
",t#-t$-t$-t$-t$-t#'2't!'2't!'2't!'2'u&;p;&#'joet!'joet!'joet#`qjajqU&$;p'!6p,!Ap;t#eoe&$eoe#p`JI6!AHUpUHA&!`s`&Fjq`K'Ap6",
"%;ere6t,1xwvut$;p;&#ApUJI1!ApUJI1!ApUJI1#,UsqP'&$;p'!6p,!Ap;t!,pP&$Pp,!sspP!esse&!`qjF&$,6't$'2'xx&#;p;&#FsspF!FsspF!Fss",
"pF%,AKQKA,t,B#,B'!)t#ApA&$;pA!sspP!esse&!;A;1'xxut&!;p;&#FsspF!FsspF!FsspFxxxxxx&;K;%,KFt!6L1&$,LAt#'1&%FL'$;L1%AK6%6KA&",
"%-&$'LF%FL'#,L1!,AVK1&!AK6%6KA&$6L,!'L;$;L#1FZUF't!AL'&$6L6&#'LF%FL'u#7'#'61&AK6%6KA&$6L,!'L;u&#',t&#-t%(t%',t$-t$-t$,'t",
"$'1t#;KUZPF'&#AL,t&#1L;&%'LFu%Foe%PoZt,joZ&$,jqKtAp`&$1jo`'!FpP&PoZ%ZoP&$PpP&$ApP#UpA$6pF;soF&PoZ%ZoP&#,joP#Zoe'$Up'Zse1",
"&%;pK&$;r;&#ApP#UpAt$Fp&,epe1!1o`&PoZ%ZoP&#,joP#Zoe'$6UjZ;'&!'`e6&!;epjU6t!6`jpj`6&$6UepeU6&$,Zjq`A&#1Zjpj`;&#1ZjpjZ1&#6",
"UepeP1&%1joj,&$,ZsojF&!1jo`t&!'eoe'&$'`qZu$,joP1'FjoA&%'`oe'&#,joePpK&%`q6&$1joeKpP&!6pF-Kp6&#'r'&$ApVpA%6pFeoZUr6%6pF-K",
"p6&!'eoZ#Koj1%Up;ojU`qe'&#,joZ&$;p[p;&#ApVpAt%Poe&FoePojF`oF&6pF-Kp6&!'eoZ#Koj1$Ps`&!PoP&!Ksp;&%PsqP&!AsqA&!AsqZ'%KsqU&K",
"sqK&;spj6&$PqF&#'jqeZjqA&!;pPt&Up1&$'`pKpZu$;jsPtPp1&#,eoe,!KpK&$Kpj'&%1jqP&$FsoF&%`p`tArA&6peP,#'Kpe&FsoF&#Uoe'!;p;&Up`",
"A'#,ZpF&!'`oe'&#;pZ(Zp;&#ArAt.#UoZ&Zo6!6jpj,&!FsoF&#Uoe'!;p;$'joF';jo1%6oe'&6peF1Pjp1&#FqZ<ZqA%FqZBZqF%1qeK;ZqP$6q`FAZqF",
"$6q`B`q6$;qZ;A`q6&#;q1&#UpU1#';q,&!FpAt$ApA&$'`oj6!;pZu$,K[P6t,V;&$KV,$AV1&$6A,t!1VKt1P[P1t'<'t!;VA&!6q,%'q'&1P[P1&#1V1#",
"PUA&!UpU&;pU&!;V1&#'PUP'$KUP'&#;VAt!eoe#ZoP&6;'#,A;&%1P[P1&#1V1#PUA%;oe$PoP$'eo6&!Kp;$;pK&!'joj,%,pj'$ep1%1pe%ZpF%'jp1#e",
"p6%,pj'#ep6%6pe$Zp1%ApU&$1F1&$q'&PpA&#KUP't!'PUF&%AV6$6V;wvt&$6p`&!Up6ut$UpA&'jo`vt!eoe#`oFv&$KoU$Ao`$UoP&#Up'%jo`&!;pU&",
"!Up;#,p`&!`p,$joj'&PpA!'pe&!Zp6!'pe&!ep'!'p`&!eojt&$1pU&!1kKxu%6pK&!Ap6ut$Up'&!`oevt!eoe#;A,v&$KoU$Ao`#;oe'&#Kp6%;KF&!Fp",
"6&!6pF#;pA&!Ap;#,pU&!6pK!6pK&!ApF!1pK&!Kp1!1pF&!;Q't&#;pAvut&#'AP[PF'&$;KUZPF'&$;KUZPF'&$;KUZPF'&$;KUZPF'&$;KZUF1&%;KZUF",
"1&%;KZUF1&6pF&!Ap6&;FVF;&%;FVF;&#Up'&!FKF%1FP[PF,&#1FP[PF,&#1FP[PF,&%eoe&$,L1&!1L,!,L1&!1L,!,L1&!1L,!;oe$PoP!'jo1&$1pUt$",
"Pp&$pP#,pP&!Pp,#6pF&#-'!;p;&#-'!;p;&!;p;!'pPt#AOL'&!;p;t#AOL'&#AOL'&#AOL'u$;jsojA&,ZsojF&,ZsojF&,ZsojF&,ZsojF&1`so`'&1`s",
"o`'&1`so`'$6pF&!Ap6$1`so`1&1`so`1&Up't#PsqK&PsqK&PsqK$6NjojOK6!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6!'joF,Ajo1!UoKtPp6t#Pp&$pP$`oj&",
"!jo`$6pFt!;p;t!;p;&!;p;#Zoj't!esp'&!;p;t#esp'&#esp'&#esp'u#;qeVjq6$'jqeZjqA$'jqeZjqA$'jqeZjqA$'jqeZjqA$,jpjQjpe,$,jpjQjp",
"e,$,jpjQjpe,#6pF&!Ap6#,jqfqj,$,jqfqj,%Up't!Kq`L`qF$Kq`L`qF$Kq`L`qF#PssqP!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6#Ps`!Ao`t!'eoj,t!Pp&$",
"pP$ApU1#1UpA$6pFt!;p;t!;p;&!;p;#ApjAt`mq'&!;p;t#`mq'&#`mq'&#`mq'u#ep6%Ap`$UpU1#';q,#UpU1#';q,#UpU1#';q,#UpU1#';q,#UpA'#'",
"ApZ$UpA'#'ApZ$UpA'#'ApZ#6pF&!Ap6#UpP1#1PpU$UpP1#1PpU%Up't!joj,%1pj$joj,%1pj$joj,%1pj#KmqnjP!6pA&!Ap6!6pA&!Ap6!6pA&!Ap6$6",
"PjU;!,jo1t'6Up`t!Pp#,L,#pP%6epfpe6%6pFt!;p;t!;p;&!;p;#'ZqjUA,t!Pp'&!;p;t&#Pp't#Pp't#Pp'u!'VK&!jp'#q'&PpA#q'&PpA#q'&PpA#q",
"'&PpA!,p`&!eoj#,p`&!eoj#,p`&!eoj#6pF&!Ap6!,pj&!jp,!,pj&!jp,$Up't,pP&!AL'!,pP&!AL'!,pP&!AL'&!eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!",
"Ap6&%ZoFt6jsPtPp#PpP#pP&6jrj6&6pFt!;p;#6JF6!;p;&!;p;%AjsU,&%Pp'&!6pK&!'B6&#Pp't#Pp't#Pp'ut!Kp1!1pU&!1kK!1pU&!1kK!1pU&!1k",
"K!1pU&!1kK!6pF&!Kp6!6pF&!Kp6!6pF&!Kp6!6pF&!Ap6!6pP&!Pp6!6pP&!Pp6$Up't'pPt!'pPt!'pPt&!eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&$Ao",
"`t1qePZp;$'eje'!Pp#PpP#pP$,`qkq`'$6pFt!;p;#PsoK!;p;&!;p;&'K`re,&$Pp'&!,pe&!ApF&#Pp't#Pp't#Pp'ut!Fp6!;pAt!;pAt!;pAt!;pAt!",
"Ap1&!1pF!Ap1&!1pF!Ap1&!1pF!6pF&!Ap6!Ap6&!6pA!Ap6&!6pA$Up't!ZojA'tZojA'tZojA't%eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#,k,!1P`F,",
"%`p;#'eoj1#Zp6#Pp#,L'#pP$epU6#6Upe$6pFt!;p;#PsoK!;p;&!;p;&$,FjpZ&$Pp'&#ep6&ep6&#Pp't#Pp't#Pp'u$1KZnq6!;p;t!;p;t!;p;t!;p;",
"t!FpZYUZpF!FpZYUZpF!FpZYUZpF!6pF&!Ap6!Fp1&!1pF!Fp1&!1pF$Up't!Frj`UF1&Frj`UF1&Frj`UF1&%eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&#`",
"oF!`sF#'pe%,joe'KpA$Pp&$pP#6pP&!Pp1#6pFt!;p;&!,pK!;p;&!;p;t,`p'&#Pp'&#;qZ;1KepZ&$Pp't#Pp't#Pp'u#6jss6!;p;t!;p;t!;p;t!;p;",
"t!FsspF!FsspF!FsspF!6pF&!Ap6!Fp1&!1pF!Fp1&!1pF$Up't#AespU'%AespU'%AespU'&#eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&!FoZ!FojF6Poe#",
"1pK&;p`pP%Pp&$pP#Pp1&!1pK#6pFt!;p;&!,pK!;p;&!;p;t!6pA&#Pp'&$Ksqe,&$Pp't#Pp't#Pp'u!6pjP6/Kp6!;p;t!;p;t!;p;t!;p;t!FpKJI1!F",
"pKJI1!FpKJI1!6pF&!Ap6!Fp1&!1pF!Fp1&!1pF$Up't%;FU`jqU&!;FU`jqU&!;FU`jqU&#eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&1oj,!UoU$eo6!6pA",
"&!KqZ&Pp&$pP#eo`&$`oe#6pFt!;p;&!,pK!;p;&!;p;t#joU&#Pp'&%;`rjK'&%Pp't#Pp't#Pp'u!KpA&!Fp6!;p;t!;p;t!;p;t!;p;t!Fp,t!Fp,t!Fp",
",u&!Fp1&!1pF!Fp1&!1pFu&!;ep,t;ep,t;ep,&!eoe&$6pA&!Ap6!6pA&!Ap6!6pA&!Ap6&`oA#`oF$UoK!1pA&!,q;&Fp6&!6pF#eoj&$joe#,pP&!1pP!",
"6pK&!;pF!6pK&!Kp6!Zoj&#'joZ&#Pp't!Zj6,t#Pp't#Pp't#Pp'u!`oj'&!Kp6!6pK&!'B6!6pK&!'B6!6pK&!'B6!6pK&!'B6!;p;t!;p;t!;p;u&!;pA",
"&!Ap;!;pA&!Ap;u&#Fp;t!Fp;t!Fp;&!eoe&$1pP&!Pp1!1pP&!Pp1!1pP&!Pp1%KoZ$`oA$UoK!'pZ&!`qj'%;pP&!Pp1#Pp;&!;pP$pj&!KpA!,pe&!Up6",
"!'pe&!ep'!Pp,&!ApP&#Pp't,p`F't!Pp't#Pp't#Pp'u!joj&#jp6!,pe&!ApF!,pe&!ApF!,pe&!ApF!,pe&!ApF!1pZ&!'2'!1pZ&!'2'!1pZ&!'2'&#'",
"-'&1p`&!`p1!1p`&!`p1%.t1L1&!6pA!1L1&!6pA!1L1&!6pA&!eoe&$'pe&!jp'!'pe&!jp'!'pe&!jp'$1oj'$UoK$`oA#jp,%UpFpZ%,pj'%'joj$;p`'",
"%'`p;$`p;&ep1#jp1%'jp,#ep1%1pe#;pZ&!`p;&#Pp't!1Aeoet!Pp't#Pp't#Pp'u!Zp;&Aq6#ep6&ep6#ep6&ep6#ep6&ep6#ep6&ep6!'jp'%'`p,!'j",
"p'%'`p,!'jp'%'`p,&#ep6&'jp,%,pj#'jp,%,pj%KpPt6pZ&!Up6!6pZ&!Up6!6pZ&!Up6&!eoe&%ep6%6pe$ep6%6pe$ep6%6pe$'eo;%6oe1!Aoj'#Fpj",
"P6A`pF!ApK%KpjP2PjpK$'`pjU<Ujp`'$6qZA6PjpU$;qU;6PjpK$;qU<Uq;$ZpjU;6PjpZ&$Pp't$;p6tPp't#Pp't#Pp'u!ApeK1'AUjUp6#;qZ;1KepZ$",
";qZ;1KepZ$;qZ;1KepZ$;qZ;1KepZ$ApjP1,AZpZ$ApjP1,AZpZ$ApjP1,AZpZ&#KpK&#;qU<Uq;$;qU<Uq;$1p`t!'jpP;-;Ppj'!'jpP;-;Ppj'!'jpP;-",
";Ppj'&!Zp,&$;qU7Uq6$;qU7Uq6$;qU7Uq6$KoU&!esP%`spA$Up;%ZsqK&'ZsqZ'&Ksqe'%Psq`&PsqP%,esqe,#1J`pKI6&AKPjoe'%1J`pKI6!1J`pKI6",
"!1J`pKI6t&#ZspKAp6$Psqe,%Psqe,%Psqe,%Psqe,%Usqe'%Usqe'%Usqe'&!1p`&%PsqP&PsqP%`oj1t#;ss6$;ss6$;ss6&#FpeKI1$PsqP&PsqP&PsqP",
"$6oj'&!,FeoZA'&Kjq`6%'eoj,%AeqjZA&$FZjpjZF&$6`rjF&#;erjA&#;ere;&#FjrjF%FssqU&ZpeP1&FssqU!FssqU!FssqUt&$Fjq`K'Ap6%6`rjK'&",
"!6`rjK'&!6`rjK'&!6`rjK'&!;erjF'&!;erjF'&!;erjF'&#`oj,t6`r`6&#6`r`6%FpAt%6ZsoZ1&6ZsoZ1&6ZsoZ1&%`spF%;ere6&#;ere6&#;ere6t&",
"#'t,1't&#'2t%2t$'16't!'16't!'2't!'16'&!FssqU&)&$FssqU!FssqU!FssqUu,6't$'16,t!'16,t!'16,t!'16,t!'16,t!'16,t!'16,&%'2,t%-t",
"$-&#3t&$,2,t!,2,t!,2,t#'K`jrF&!'2't!'2't!'2'xxxxwu&!',&1'u$16'$7&1@>&!'AP[PF'&#6@=6&#;K[K;&%';,$16'&,KF&L,t!;L,%'M'$AL1&",
"FV;t$6@=6&#,'t&%'LA%;L6$,LA&1FP[PF,&!6@=6$,L1&!1L,&$6L6t&!AL'&%-&$'LF%FL't',&$KfK&$-&#6iieU$iieP&%1fUt$(&$'hZF6't&ZeZ!6f",
";&!;f6t#;pK$Uoj6&!Uf;#'AZ&!`pj;!'oj&Usqj&;jsojA&!`sq`&1`so`1&!KqK#Zo1&,p1$6p't1pU&!6joZ'!KpK&6p`t%`sq`&FjpZ'Pif1&$Zoj,%'",
"Zoj6!1joe,%PsqK&`sq`$6pA&!Ap6&#;r;t%;pK&%PpP&$ApP#UpA&$,Zjq`A&KpK&6`jpj`6%6ssoZ$ssoU&%`p1t;Pep`P;&,sp`'t%eoe!6pA&!Ap6t#Z",
"pj#'qP&!,joj1Fjo`&;ojKjoKZoU&Pih%;qeVjq6&ZigZ%'jpjUKZpj'%'joPeoUKoj&#`oZ6';`oZt'eo`'&#6jo`PpK&'eoj,t%ZigZ%PsZUsp6&#Kp;&!",
"'ZpFjoe,%Kq`L`qF%ZigZ$6pA&!Ap6&!;p[p;t#,joZ&%'r'&$ApVpA&$AsqZ'$KpK%UsqP$1OM`pU$p`OMA&$;pPtFsqF%'Xjqe,t$eoe!6pA&!Ap6t#FpZ",
"$`p;&#;sjF&PoA!1epj6t&%ep6%Ap`t&%UpF'$;pU%;oU!'ZqK&#,es`'tZoj,&%6jqK&!KpAu&$1qZ;PoepO,&!6pK&$'Zqe,&joj,%1pjt&#6pA&!Ap6&;",
"pZ(Zp;t'`oe't`p`tArA&$1qeK;ZqP$KpK$FqZB`qAt1joe'$pKt&#eoj'&%FpjF7FjpK&%;Zp`t$eoe!6pA&!Ap6t$;A'$'A6&#1UqjA'&!1;,#';A't&%'",
"VK&!jp't&#'pe&!ep'$,;1$6A,&%'FUZUAt!1V6t!6VF&!'VKu&%KpK$;pjt#PUKt'PV,&,pP&!AL't&!6pA&!Ap6%'PUP'$KUP'&%;V1t!'<'t!;VA&%ZpF",
"%'jp1#FpF#,pj,%6pj'&$1joe,%pKt&!FpF&%6p`'%,ep6&%'jp't#eoe!6pA&!Ap6u&#1Zsj,v&Kp1t&#1pP&!Pp1wt&!Up1$'jojut&'pPu&!6pA&!Ap6v",
"u&$joj'&PpA#FpF#ApP&!`p6&#,joj,&pKt&'joetFp1&!1pKtPp6t#eoe!6pA&!Ap6u&#FpZ61p`u$'AP[PF't%Fp6&!;KZUF1&;p;&!;p;w&;FVF;&`oj&",
"Zojut&!ZojA'&%,L1&!1L,!6pA&!Ap6vu&#,pU&!6pK#FpF#Pp6&!FpA&!,eoj1&!pKt&Pp;tZoe&$eoZt6pFt#eoe!6pA&!Ap6t!AOL'&#FU1$FpF%,L1!,",
"AVK1&!;jsojA&1KZnq6%1`so`'$;pZTPZp;#AOL'&#AOL'&!,L1!,AVK1%,L1!,AVK1&#,L1!,AVK1&!1`so`1$`oe&Uoj&#;L#1FZUF'$;L#1FZUF'%Frj`",
"UF1%6pA&!Ap6!6pA&!Ap6#FK,$1L1$'KF$OOKF$OOKF$OOKF%6pF&#-'#ApA#17&#;pF&'eoj1&#pPt%,pZt!joU&$UptKp;t#eoe!6pA&!Ap6t!esp't%Zp",
",$6pF;soF%;qeVjq6$6jss6$,jpjQjpe,#;ssp;#esp'&#esp'&!6pF;soF$6pF;soF&!6pF;soF%,jqfqj,#`oe&Uoj&#Up'Zse1#Up'Zse1%AespU'#6pA",
"&!Ap6!6pA&!Ap6#joA$KpK$6oe#'ssp#'ssp#'ssp#,6ApP9,&#ApAt#Pp1&UpeK6&!pe]UF;&$Up6;F6'&#joZ&$Zojtjp't#eoe!6pA&!Ap6t!`mq't%,j",
"oU$6pFeoZUr6$ep6%Ap`#6pjP6/Kp6$UpA'#'ApZ#;pPED,#`mq'&#`mq'&!6pFeoZUr6#6pFeoZUr6&6pFeoZUr6$UpP1#1PpU#`oe&Uoj&#Up;ojU`qe'!",
"Up;ojU`qe'&;FU`jqU#6pA&!Ap6!6pA&!Ap6#ZoK$ZpZ$FoZ#'nmq#'nmq#'nmq#AsrU&#ApAt#eoj&!UsZ,%sr`1&1pejrZ1&Zoe&$jo`&$1Pp`t$eoe!6p",
"A&!Ap6t&!Pp'&%;Peo`FAp1#6peP,#'Kpe#'VK&!jp'!KpA&!Fp6#,p`&!eoj#;p6t&#Pp't#Pp'&!6peP,#'Kpe#6peP,#'Kpe&6peP,#'Kpe#,pj&!jp,!",
"`oe&UpN6#Up`A'#,ZpF!Up`A'#,ZpFt;ep,!6pA&!Ap6!6pA&!Ap6#PoZ$h$PoKt!KpZt!KpZt!KpZ#;U`peXF&#;p;t!FpP&!AQeqj'$_Zjr,%UqeVepj,%",
"FpA&!ApP&FPeqe,t$eoe!6pA&!Ap6t&!Pp'&$PsoZjoU#6q,%'q't!Kp1!`oj'&!Kp6#6pF&!Kp6!6pFt&#Pp't#Pp'&!6q,%'q'!6q,%'q'%6q,%'q'!6pP",
"&!Pp6!`oe&UsoK#UpU&;pU!UpU&;pUt!Fp;!6pA&!Ap6!1pK&!Kp1#Aoe#'o[o'#ZoAt;pe't;pe't;pe'%6pFt#;p;t6pe't6ZpPt;ZpZ$,pjA%Fpe,$,jo",
"j;%;jp1&`re1t%eoe!6pA&!Ap6t&!Pp'&#Pq`A6Fjq,!6p`&!Up6t!Fp6!joj&#jp6#Ap1&!1pF!,pZ&!'2'&#Pp't#Pp'&!6p`&!Up6!6p`&!Up6%6p`&!U",
"p6!Ap6&!6pA!`oe&UpmF#UpA&'jo`!UpA&'jo`!1L1&!6pA!6pA&!Ap6!'pe&!ep$6p#6oQo6#eo1&%1joj,t1joj,t1joj,&6pFt#;p;&%'eoj1t#,qt!'j",
"p,#KpF&!FpA%6q`Q`qZ&!`ojK1t&!eoe!6pA&!Ap6t&!Pp'&!1pe1%,jp;!6pK&!Ap6$1KZnq6!Zp;&Aq6#FpZYUZpF#ep'&eoj'&#Pp't#Pp'&!6pK&!Ap6",
"!6pK&!Ap6%6pK&!Ap6!Fp1&!1pF!`oe&Uoj&#Up'&!`oe!Up'&!`oe!6pZ&!Up6!6pA&!Ap6#ep1%1p`$'p,!AoAFoA!'p'&$'ep6t'ep6t'ep6%,;FpP>1&",
"#6p6&$'`pAt%`p,t!Up6#Zoj&$joU&;erkp6&!`oet&$eoe!6pA&!Ap6t&!Pp'&!FpK&!KpK!6pF&!Ap6#6jss6!ApeK1'AUjUp6#FsspF#;peK,';UpP&$P",
"p't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!Fp1&!1pF!`oe&Uoj&#Up'&!FKF!Up'&!FKF!'jpP;-;Ppj'!6pA&!Ap6#;pjU7UjpA%jo6!Po7oP!1oe&%Zp",
"At!ZpAt!ZpA&AsrU&#6p6&#'ZpPt&Fp6t!;pA#joZ&$Zoj&#,AKA;pZ&#`oet&$eoe!6pA&!Ap6t&!Pp'&!Up1&!1pZ!6pF&!Ap6!6pjP6/Kp6#ZspKAp6#F",
"pKJI1$PsqZ'&$Pp't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!Fp1&!1pF!`oe&Uoj&#Up'tUp't!Ass6#6pA&!Ap6$PsqF&ZoA!`o',o`!;oZ&$PpPt!PpP",
"t!PpP&!6UZp`XA&#,L,&#ZpUt&!Ap6t!6pF#pU&$Upt!`p1&#FKF&#17&$eoe!6pA&!Ap6t&!Pp'&!eoe&$eoe!6pF&!Ap6!KpA&!Fp6$Fjq`K'Ap6#Fp,t%",
";esKtPp't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!Fp1&!1pF!`oe&Uoj&#Up'tUp't#1ZsoZ1$6pA&!Ap6%;esK&!PoP!k#k!FoK&#ApZt!ApZt!ApZ&%6",
"pFu#UpU&#`oj'&!Pp1!Up,&!Fp;#`o`&$`oZtApPt&$Kp;&#joZ!1pK&!Kp1t&!Pp'&!Up,&!,pP!6pF&!Ap6!`oj'&!Kp6&,6'$KoZ'#;p;t&!'6joFt!Pp",
"'t#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!;pA&!Ap;!`oj&Zoj&#Up'tUp't&Uo;,&!1pP&!Pp1&!'6joF&#FoZ,oZ#`o,Uo;&!1pe't1pe't1pe'&%,pP&",
"!1pPt!PpZ&$Up;&!jp'!FpK&!`p1#Kp1&!1pK&%'joj,t&$;pU&!1pK!'pe&!ep't&!Pp'&!FpK&!KpA!6pF&!Ap6!joj&#jp6tFoe'$1pZ&!'2'&#ZoPt#P",
"p't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!1p`&!`p1!Up,%joj&#Up'tUp't&jo`K'&'pe&!jp'&#ZoP&$6oe;oK#Po;`o1&,joj,t,joj,t,joj,t!pj&",
"!KpA#'B'%KpZ'&$FpZ&;p`#6pe&1pj$6pZ'%'`p6&%KpK&%1F6&#,pj'&Zp;#ep1%1pet&#Pp'&!1pe'%'ep,!6pF&!Ap6!Zp;&Aq6tjoF%'jp'%'`p,&!1p",
"1t#Pp't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6!'jp,%,pj#KpF$6pj&#Up'tUp't&1;Zoj,&ep6%6pe&#6p1&$,pFoA#FoFjo&'`p6t'`p6t'`p6t#`p;&",
"ep1#epj$Fp`'tepeK1AZq6$ZpjP6;ZqA%PpeA2AepP&%,pj'&$AqF&#KqU;6PjpU$;pjA16Uq;t&#Pp'&#PqU61AepK#6pF&!Ap6!ApeK1'AUjUp6&%'pU&A",
"pjP1,AZpZ&#;pAt#Pp't#Pp'&!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6#;qU<Uq;#1pjP1FkpJ,!Up'tUp't&#,pF&;qU7Uq6&#Ap;&%joZo1#;oUoe&UpAt!UpA",
"t!UpAt$6qZA6PjpU#,r,!;qKJHA#1jsqK%,esqU&!PsqPtZpA&%UqU&$Zsq`,%UsqUt#1J`pKI6$PsqK$6pF&!Ap6#ZspKAp6tPpeZP$Usqe'&$ep`ZA$1J`",
"pKI6!1J`pKI6!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6$PsqP%Us`Usp6!Up'tUp't%;KPep,&!PsqP&%ep`Z;&!`ojo'#,ojoU%6peJI,!6peJI,!6peJI,&Ksqe",
"'$UpU#Assp`$'Pjr`1&!'Kjre;&$FZjpjUAt6p`t6joj6&%AerjF&#AereAt$FssqU%FZjpjUA%6pF&!Ap6$Fjq`K'Ap6t'K`p`%;erjF'&%1PepK$FssqU!",
"FssqU!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6%6`r`6&!Pqe,Usp6!Up'tUp't%KpjU;&$;ere6t1PepK&!Ppe%jpK%6ssp6!6ssp6!6ssp6&!6`rjF&!($Assp`&",
"!,61t#'61't$2t$ep6t#,t$'16't!'2't&FssqU&#2&#6pF&!Ap6&,6'u)&!'16,t&)$FssqU!FssqU!6pF&!Ap6!6pF&!Ap6%6pF&!Ap6&#-t'1,t#Up'tU",
"p't%)t$'2't&)&!FpU%`p;%6ssp6!6ssp6!6ssp6&$'16'xxxxt&!1fAu!Af1%,KVA,!1L,!,L1!';UZK1&#1KV;'!1L,!,L;&$6L,#1Q1&$-&$,L6&!6L,&",
"!'AUA'&%',t&#'fK!Af't!Ff,&,@>'$'L6!,AVK1&%KeF%PeA&!,Zg;t$1fZ$Fiig;#;ZU6&$`g&#1ie`UK,%1ieUF1&iifK!,iifU!1fF&!Ff1!ZiiZ!1fA",
"&#Pf6!'fKt!Zg6%6gZ!6gA&6f6!1if`PA&1ifUF1&;iih;$6pFu!Fp6$Aso;Fp1!6pF;soF&Fso;Fp6!'joe&$`oj'!'jpj'%;`r`;&1pF&!Fp1&!FqF&!1P",
"`peU;t%,pP!Kojt#Kp1&;sr6$1pK;soF&$Zo;%eo6&;jr;t$`p6$KssqA!1r,&!,r1&!1srjF$6srU%sspP!,sspZ!1pF&!Fp1!esse!6pF&!1p`#,pPt!eo",
"joK%Poeoe!6q`&;p6!6sse6$1ssP%;ssr;$6pFu!Fp6#6r[ojKp1!6pFeoZUr6$6qjUZoeFp6#Pp6&!1pP#,r,$ZsqZ%1pF&!Fp1&!PqP&1jspKt$,pP!Po`",
"&#1>UpF<$;ih1$1pKeoZUjq6&#jo,$'p'%Kq`p;t#ApU%KpPOL`p;!FrF&!AokoF&!1pZMZr;#6pZMUjpZ'#peON;!,p`ONA!1pF&!Fp1!FMZpZMF!6pF&!U",
"p6#,pPt!eoUoe%eoPoe!6r,%;p6!6pZN`qj,#1pZMPeqP$1OZpZO1$6pFu!Fp6#`pK'#,Ujp1!6peU,#'Ape$epA'#,Uep6#1pU&!Kp6$FfF$PpjU;AZqK$1",
"pF&!Fp1&!1ZjZ,%1jp`F;ZqKt#,pP!UoU&#Ksst&#1peU,#'Kp`&!,oj%1oe$'`pj6;p;t!'joj'%Kp,&#eoj'!,r,&!Uo[oZ&!1pA%'Fpj#6pF%'UpK#pUt",
"!,pFt!1pF&!Fp1&ApA&6pF&1pZ$,pPt!eoKjo,#1o`Koe!6pjoK%;p6!6pF&1UpZ#1pF&6ep;&$;p;&%6pFu!Fp6!'pj&,q1!6q,&Up,!,pP&,q6$`p'&eoe",
"t'q,%6q'#1pF&!Fp1t&UpA%6pet#,pP!ZoK&#Fhjpjft&#1q,%'q'&;o`%AoU$6p`,!;p;t!UpA&Kp,&!6pP$1Q1&#joLoj&!1pA&!ep,!6pF&'eo`#pUt!,",
"pFt!1pF&!Fp1&ApA&6pF&Zp6$,pPt!eoQoF#KoFPoe!6pUoe%;p6!6pF&!'q,!1pF&!ApP&$;p;&%6pF!';UZK1&#1KZU;'!Fp6!6pP&!`p1!6p`&!Ap6!6p",
"A&!`p6$ApF%6pKt6pZ&!`p6#1pF&!Fp1t&eoj'&`p,&1KZP6!,pP!AK1t#Kp1t&%1p`&!Up1&FoP%PoK$6oK$;p;t6p`&!Kp,&!Up1t$1p<p1&1pA&!Fp;!6",
"pF&!Kp'!pUt!,pFt!1pF&!Fp1&ApA&6pF%1pZ%,pPt!eoU;oZ#`o1Poe!6p;p1$;p6!6pF&#Up;!1pF&!'p`&$;p;&%6pF;soF&Fso;Fp6!;p;&!Kp1!6pK&",
"!;pA!Ap;&!Kp6$'jo`%Pp,&($ApA&!6L1#1pF&!Fp1&#)%,pU&!Fp;%AsZ'pPt&!Kp1%AOL'&!1pK&!Fp6#KQeo`SeoZQ!16%;p;tep1&!'-&!'p`t%Fp(pF",
"&1pA&!Fp,!6pF&!Ap;!pUt!,pFt!1pF&!Fp1&ApA&6pF%Zp1%,pPt!eoU'p',oe!Uoe!6p1`oP$;p6!6pF&#ApF!1pF&#ep&$;p;&%6pFeoZUr6$6rUZoeFp",
"6!;p;&!Fp1!6pF&!;pA!Ap;&!Fp6%Pp1$joZ&6p6#6pKt#1pF&!Fp1&#eo`%6pF&!Pp'$,rUeo;pP&%;ZjeK6!Kp1%esp'&!1pK&!Fp6#jssqj&#;p;&%KpK",
"t&!FpAt%Zo`#`oZ&1pA&!eo`#6pF&!;p;!pUt!,pFt!1pF&!Fp1&ApA&6pF$6pU&,pPt!eoZ!Zo;AoK!Zoe!6p6Foj$;p6!6pF&#Up;!1pF&!,pZ&$;p;&%6",
"peU,#'Ape$epA'#,Uep6!;p;&!Fp1!6pF&!;pA!Ap;&!Fp6%1pP#;pA&6p6#'jo`t#1pF&!Fp1&#eo`%6pF&'joU%UpU,#;`pP&$PsoAFp1%`mq'&!1pK&!F",
"p6#<ApA=Foj=&#;p;&$,pe't&!eoj't%joP#Pp'%1pA%,KpA#6pF&!;p;!pUt!,pFt!1pF&!Fp1&ApA&6pF$`p1&,pPt!eoZ!AoPZo6!Zoe!6p6,p6#;p6!6",
"pF&!'jp,!1pF&!FpA&$;p;&%6q,&Up,!,pU&,q6!;p;&!Fp1!6pF&!;pA!Ap;&!Fp6&`oj'!Uoj'&6p6$Pp;t!1pF&!Fp1&!'jo`%6pF%1Uoj6%ep,%UpP&#",
";qeLjeKp1&%Pp'&!1pK&!Fp6%1oe%;o`t;p;&$Zp;%QA&%6pPt%6p;#;p6%1pZRZpe6$6pF&!;p;!peYW;#,pP54#1pZOKZp1&ApA&6pZGKpU&!,pPt!eoZ!",
",ojoj#Zoe!6p;!ZoU#;p6!6pF&'Pp`#1pF%,Fjp,&$;p;&%6p`&!Ap6!6pA&!`p6!6pK&!Zp1!6pF&!;pA!Ap;&!Fp6&Ap;'pP&!;p;$,joe't1pF&!Fp1%A",
"Zq`%6pF!1U`pZ,&pe&;pP&#epA$'Kjp1&%Pp'&!1pK&!Fp6%AoZ%FoPt;p;&#ApZ&pU&%Up1t%Kp'#'pK%1sqe,%6pF&!;p;!ssoK#,ssp#1ssp1&ApA&6sq",
"1&!,pPt!eoZ#`pP#Zoe!6p;!Aoj'!;p6!6pUCFUr1#1pe]`rK&%;p;&%6pK&!;pA!Ap;&!Kp6!,pe&'q1!6pP&!;p;!;p;&!Pp6&'joZ;p6&!;p;#AKepZO&",
"1pU&!Up1$Ps`%6pF!6rK,%,pP&,pP&!'pj&,q1&%Pp'&!1pK&!Fp6%PoK%UoAt;p;&!'joj,&pU&$,p`t&`oe%eo`%1pebeqP$6pF&!;p;!pj_]A#,ssp#1p",
"nlp1&ApA&6pjfjpF&!,pPt!eoZ#Fp;#`oe!6p;!'pA!;p6!6ssj;$1sre6t;p;&%6pF&!;pA!Ap;&!Fp6#epA$'Kq1!6pj&!Kp1!1pF&!jp6&!PpZoe&#;p;",
"#Zss'%1pj&'jp1#FqU;(%6pF!1Z`qj6$,pP&,pP&!1pU&!`p1&%Pp'&!1pK&!Fp6%`o;%eo1t;p;&!PpF&!pU&$FpF&!'C%'pP%Pp'$1pA%6UpP#6pF&!;p;",
"!pUt!,pU:9#1pF&!Fp1&ApA&6pF#,pj'&,pPt!eo`#'2$`oe!6p;#UoZ!;p6!6speZK'%1peWjp,t!;p;&%6pF&!;pA!Ap;&!Fp6#;qjKPkKp1!6q6%'ep'!",
"'pe'%6q6&!1rK&#ApA#Ufjpi'%1q6%;q1#jp,&$6pF%,Kjoj'#,pP&,pP&!6pA&!Kp1&%Pp'&!1pK&!Fp6!8joA9p71&$;p;&!joe&#pU&$eoj'&!;pe%6pA",
"*Ap6$1pA&!Up;!6pF&!;p;!pUt!,pKt!1pF&!Fp1&ApA&6pF$PpK&,pPt!eo`&$`oe!6p;#;p'6p6!6pFt#1pF$KpAt!;p;&%6pF&!;pA!Ap;&!Fp6$KsoAF",
"p1!6pPjU61KepP$PpeK16UjPp6&#`q,&#ApA&Kp1&%1pZoP16UoUp1!1pZ&%6pF&!Fp;#,pP&,pP&!6pA&!Kp1&%Pp'&!1pK&!Fp6!jssqe&$;p;&!joe:7p",
"U&#6pU&#KpP%KssK$1pA&!6pP!6pF&!;p;!pUt!,pKt!1pF&!Fp1&ApA&6pF$,pj'%,pPt!eo`&$`oe!6p;$joF6p6!6pFt#1pF$,pet!;p;&%6pF&!;pA!A",
"p;&!Fp6%1P[F1!Fp1!6pAPsoe'$'esoPAp6&#ApZ&$ApA&Kp,&%1pFjreFp1!Fp;&%6pF&!,pU#,pP&,pP&!6pA&!Kp1&%Pp'&!1pK&!Fp6!UZ`oj^eoe[P&",
"$;p;&!jssoU&#Up6&#ZpA%`ss`$1pA&#eo`!6pF&!Ap;!pUt!,pKt!1pF&!Fp1&ApA&6pF%PpK%,pPt!eo`&$`oe!6p;$Po`6p6!6pFt#1pF%Pp;t;p;&%6p",
"P&!;p;!;p;&!Pp6t!Fp1!6pF'KeqU'&'UqeK'Fp6&#ApA&$FpF&eojt1pFAqj;Ap1!ApA&%6pF&#`oj#'pU&1pP&!6pK&!Up1&%Pp'&!1pK&!Fp1$FoP%PoK",
"t!;p;&!jssoU&!,pe&$ep,$'pU51Up'#1pA&!'p`!6pF&!Kp'!pUt!,pKt!1pF&!Fp1&ApA&6pF%'joj'$,pPt!eo`&$`oe!6p;$6p;p6!6pFt#1pF%,p`t;",
"p;&%6pj&!Kp1!1pK&!jp6t!Up,!6pF$,1t!1,$Fp6&#`oj'&$FpF%ApUt1pF!'61'&!1p`&%6pF&!'joj$joj'%KpP&!,pe&'jp1&%Pp't&!`p'$UoA%`o;t",
"!;p;&!55pU&!FpF&#'pj%;pA&!;p;#1pA&!FpP!6pF&!`oe#pUt!,pKt!1pF&!Fp1&ApA&6pF&KpK$,pPt!eo`&$`oe!6p;%eoPp6!6pFt#1pF&Up6&%;p;&",
"%6q6%'ep'!'pe'%6q6t'pj#6pFu!Fp6&!1pP&%FpF$1pj,t1pFt#jp1&$6pF&!FpU$`p6%`pP&#jp1%;q1&%Pp't&1pe%eo6%jo,t!;p;t&!pU&!ep'&#6pU",
"%Pp,&!'pP#1pA&1epA!6pF&PpP#pUt!,pKt!1pF&!Fp1&ApA&6pF&'joj'#,pPt!eo`&$`oe!6p;%Kojp6!6pFt#1pF&6pZ&%;p;&%6pPjU61KepP$PpeK16",
"UjPp6%*,A`pP#6pFu!Fp6&!Kp6&%KpK#6joj6t!1pFt#Kq`F1.#6pF&;epA$ApjP1;`UpP&#FpjP16UjUp1&%Pp't!(1KjpF$'p'$,oj&!,JUpUI't!pU&6p",
"U&$FpF%eoe&$eoe#1pUCKeqZ#6pUCPep`'#p`JI6!,pKt!1pF&!Fp1!AHUpUHA!6pF&!KpK#,p`JI1!eo`&$`oe!6p;%1r6!6pFt#1pF&!`p1&$;p;&%6pFP",
"soe'$'esoPFp6$1sqe'#6pFu!Fp6&!joetKpK#ZpPEE#1pFt$Ksq'!6pF!,FPjqZ'%`sj1pP&#'esoLp1$1J`pKI6&!`sZ%1oe%;o`&!6ssq1t!pU&Up6&$P",
"p6$,pP&$Pp,!1ss`,#6srZ'$sspP!,pKt!1pF&!Fp1!esse!6pF&!'joj'!,sspK!eo`&$`oe!6p;&`q6!6pFt#1pF&!;pU&$;p;&%6pF'PeqU'&'UqeP'Fp",
"6$1spU,$6pFu!Fp6&;pFtPpP#Zssq'!1pFt%A`so'!6pF!6sU&!'UqZ;,pP&$'UqeP'Kp1$FssqU&!`qjF&AoU%KoP&!6ssq1t!pU%,pe&%Pa%ApA&$;pA!1",
"speUA%6sjZK;'%sspP!,pKt!1pF&!Fp1!esse!6pF&#KpK!,sspK!eo`&$`oe!6p;&Fq6!6pFt#1pF&#ep,&#;p;t&!,1t!1,t'E6'&'B1u!1B'&6B't6B6#",
"Zssq'!'B1t&#1D'!6pF!6ojZK;&%'1't&#1,tFssqU&!;A;1xxxxx%;f;&$;f;!;f,$AfK%f;!1f`&$Uf1!Uf,&$'fU!6iif,&$6U`h`!1fAt!'fKt#'ig6t",
"$.&$Uf,&$'fU$'Uf1&#'fF$'Uf1&#'fF#Fie&!'fF&!Ziie'$1ieUF1&6f;t%1ieUF1&#1fF&!Ff1&1fAt!'fK$1f6%'ig6#6f1#'fKt!PifPt%'fKt!'ig6",
"&$;iih;&!.t!6U`i6&$(&$,pP&$Pp,!1p6$KpZ$,p1#UpA&!6pU#6pP&$Kp6!6ssp,&#Fspe!6pFt!'pPt#,sq;t$eoe&$6pP&$Kp6#,`o`o6&#Uoe'#,`o`",
"o6&#Uoe'#;RUoj&!Uoe'&'ssp,$6srU%6pAt%6srU&!1pF&!Fp1&6pFt!,pP$;p,%,sq;#;p'#,pPt!ZspUt%,pPt!,sq;&$;ssr;&!eoetUsq6%'AUepeUA",
"'&eoe&$eoe#,p;$Uoj`$1p,#,pe&!`p,$`p'&!'jo`#1ONep,&!,qZO!6pFt!'pPt#'OZp;t$eoe&%`p'&!'jo`$Ao;Ko6&!;p1$Ao;Ko6&!;p1&!,a,&;p1",
"&!1pZKpeO'$6pZMUjpZ'#6pAt%6pZMUjpZ'%1pF&!Fp1$<KpU>1&!,pP$Ap&'OZp;#Foj$,pPt!AOpUt%,pPt!'OZp;&$1OZpZO1&!eoe&%AqZO,$'`oeUBU",
"eo`'%Pp,&!,pP$pF$`j`j$;p%PpA%;pK%;pK&!Fp;t!,pZ&#ApF&#6pFt!'pPt&$Ap;t$eoe&%;pK&!Fp;$;6!Ko6&,joF%;6!Ko6&,joF&!,j`'&,joF&#A",
"p1!joU&%6pF%'UpK#6pAt%6pF%'UpK%1pF&!Fp1$ssK&!,pP$Foet!Ap;#Ko`$,pPt&#pUt%,pPt&#Ap;t%;p;t#eoe&%`p1&%'`o;&!;o`'$Ap;&!;p;$eo",
"K$jeZo'#Foe%'joj'$`oj'&`oj'&eo`t#Zp,&#Kp,&#6pFt!'pPt&$Ap;t$eoet`oj'&eo`&#Ko6&Zo`&$Ko6&Zo`&#6pZ6%Zo`&$Pp#joU&%6pF&'eo`#6p",
"UD6'&$6pF&'eo`#ZsssoU!fjpjhF&!,pP$PoZt!Ap;#PoU$,pPt&#pUt%,pPt&#Ap;t%;p;t#eoe&%p`tZo;%'$;oZ$,pP&!Pp,$ZoU#'oZUo1#KoZ&FpF#A",
"pF&!;pF%Ap;t!;pK&$Kp,&#6pF!,AVK1%'pP&#AL,&#Ap;&$6NjojOK6$;pF%Ap;&#Ko6%Foj,&$Ko6%Foj,&#'1Fje$Foj,&$`o`#joU&%6pF&!Kp'!6sre",
"K&!6pF&!Kp'!ZsssoU$6pFt!,pP$;K;t!Ap;#;K6$,pPt&#pUt%,pP$'At#Ap;$A'&%;p;&#6NjojOK6!'pU&%'oP#1PjoU6#Po'$eoe&!eoe%UoZ#1oPKo;",
"#UoP&'eoj'!eoe&$eoj'$eoet#eoj'&$Kp,&#6pF;soF$'pP&!6p`&$Ap;&$PssqP%eoj'$eoe&$Ko6$,pA&%Ko6$,joA&!,'$Ko6!,joA&$'pP#joU&%6pF",
"&!Ap;!6ssoU&6pF&!Ap;!16ApP:6PpA61$6pFt!,pPt&#Ap;&$,pPt&#pUt%,pP#;jUt#Ap;!,Zo'&%;p;&#PssqP!'pU&%6oA#eoZUp,!Ao6$Pp,%'pP%Ko",
"e#;oFAoF#`oF&!ApFAp;&$ApA#;pAt!FpA%'9Up;:1!6pFeoZUr6#'pP&'joj,&$Ap;&$KmqnjP%ApA#;pA&$Ko6$`oZtKo6$`oZ&#f$Uo,!`oZ&%1pA#joU",
"&%6pF&!;p;!6pA%1KepP%6pF&!;p;$1pF&!Fp1&6pF!6PfZ;%,pPt&#Ap;&$,pPt&#pUt%,pP'UpPt#Ap;Ajoj'&%;p;&#KmqnjP!'pU&%Ko,!6oU#AoK!,o",
"K$;pA%;p;%Ap#Fo;6oK#eoA&#`ojeoZteoe#`oet!,jo`&;ssqe!6peP,#'Kpe#'pP&UpF&%Ap;t$eoet#eoe#`oe&'WeoZVPoj,&!'WeoZVZoj,&#FoeP`o",
"U!Koj,&%Ap6#joU&%6pF&!;p;!6pA&!,pj%6pF&!;p;$1pF&!Fp1&6pGsoU$,pPt&#Ap;&$,pPt&#pUt%,p`eojAt$ApepU't;p;t#eoe&$'pU&%Uo#PoA#'",
";6#oU$'pP%Kp'%6p'!Po1,oU#p6&#6r1tAp;6pAt!Up1&;ssqe!6q,%'q'!'pP%;pZtAp;t$eoet#Ap;6pA&'ifjp;&#'ifjp;&%;UjZA'1p;tPp'#joeS1#",
"1;FpP<1$;p;!6pA&#Zp1!1;FpP<1$;p;$1pZOKZp1&6pKjeKF`qA#,pPt&#Ap;&$,pP&6UP1&$pU&'FZA&,rZ,t%Aqj;t#;p;t#eoe&$'pU&%Uo#Po;&#oU%",
"`oe%`o`&,p1!Zo(o`!,p,&$ZpUt!'jo`Zoj't6pP&!'4Up;51!6p`&!Up6!'pP$'joj,tAp;t$eoet#'jo`Zoj't#'eoUt&'eoUt&'eoUt!`oe$jso;#ZspU",
"$;p;!6pA&#ApF!ZspU$;p;$1ssp1&6pjF%;pj#,pPt&#Ap;&$,pP%'qj&$pU&PqA%;pjFt&'ZpZ,&%*ApA*&$eoe&$'pU&%Uo#Po;&#oU%Kp,#'pK&'p6!ej",
"#k!1p&%`pe't!FrFt!`oj't!Kp,&#6pK&!Ap6!'pP$UpAt!Ap;t$eoe&$'>ZrZ>'&$Poe't&Poe't&Poe't!pU$jojh;#UkqkU$;p;!6pA&#Pp;!UkqkU$;p",
";$1pnlp1&6q'&jp,!,pPt&#Ap;&$,pP%Ar;&#pU&jqZ#'PqPt&;jq;tZssU&$eoe&$'pU&%Uo#Po;&#oU%;pA#6p6&!joA'o`#`o';oe&$ArFt!'jpj'tFpA",
"t#Kp,&#6pF&!Ap6!'peVZpZt#Ap;t$eoe&$1ssr1&#6p6#6ZKt6p6!;U`F,&%6p6#6ZK&!1pF$joU&%6pF&!;p;!6pA&!'jp,$6pF&!;p;$1pF&!Fp1&6pZ&",
"!Pp6!,pPt&#Ap;&$,pP%1r'&#pU&ZqK!1erPt%Upjp;tZssU%1CjojE,#'pU&%Po#FoF#1`K#oP%'pP#Kp'&!`oK,oU#Uo1FoZ&#'joZ`oj't!KpKt'jo`t$",
"Kp,&#6pF&!Ap6!'sq;t#Ap;t$eoe&$1njpnj1&!'eoP#'ej,&%'eoP!UoeZp,&#'eoP#'ej,&!ApK=joU&%6pF&!;p;!6pA%';ZpZ%6pF&!;p;$1pF&!Fp1&",
"6pF&!Ap6!,pPt&#Ap;&$,pP&FfA&$pU&1ZjU,!Ao`6pPt%ojBp;t/FpF/%Fsso6#'pU&%Ao6!'oe6,Zo;!6oA&`oe#`o`&#UoP6oP#Ko6KoU&#Kp6;pPt!;p",
";tPp6t$Kp,&#6pF&!Ap6!'peWpe't!Ap;t$eoet%;p;t#Uoe'#UoAtUoe',oU#6oK&#Uoe'#UoA&#PsqU&%6pF&!;p;!6pecjqj,%6pF&!;p;$1pF&!Fp1&6",
"pF&!Ap6!,pPt&#Ap;&$,pPt&#pUt!AF!,pPt%Z,!Ap;t%;p;&$Abqd1#'pU&%,oK#Pr`#Ko,&Kp,'pK&#KoZAoF#FoAUoK&!,pZ#`p1t;p;&%1pUt%Kp,&#6",
"pF&!Ap6!'pP$PpKt!Ap;t$eoet%;p;t!;p1#AoU!,6'&!;p1!1K1$je&!;p1#AoU!,6'%`pmpU&%6pF&!Ap;!6ssZ,&6pF&!Ap;$1pF&!Fp1&6pF&!Ap6!,p",
"Pt&#Ap;&$,pPt&#pUt%,pPt&#Ap;t%;p;t#eoe&$'pUte`'#'AK1#'`e&!6p;6p6&#Fo`Ko;#;oKZoA&!Up1#6pZt;p;&%`oj,t%Kp,&#6pF&!Ap6!'pP$'j",
"p1tAp;t$eoe&$1ijpji1%,joK#1je'!Po1&,joK&#6oK&,joK#1je'!Po1%pZ%joU&%6pF&!Kp'!6pZSKA1&#6pF&!Kp'$1pF&!Fp1&6pF&!Ap6!,pPt&#Ap",
";&$,pPt&#pUt%,pPt&#Ap;t%;p;t#eoe&$'pUtAoZ'&!'ZoA&!'pKFoj&$;ojUo1#1oUeo6&6pU%Zp6&%;p;&$ApFt&Kp,&#6pF&!Ap6!'pP%;p`t;pAt$eo",
"e&$1ssr1%Zo`$Zo6#Po1&Zo`&#;je,&Zo`$Zo6#Po1$1pK%joU&%6pF&!`oe#6pAt%6pF&!`oe%1pF&!Fp1&6pF&!Ap6!,pPt&#;pA&$,pPt&#jo`t%,pPt&",
"#;pAt%;p;t#eoe&$'pUt!Ao`;,#,;`oA&$ZoZUoZ&$1p`o'#'oZjo,&`p,%1p`&%;p;&#'joet&!Kp,&#6pF&!Ap6!'pP&UpF&%1pZt$Zp,&#'EPpPE'$Aoj",
",$eoReo1%Aoj,&,UoZ'&Aoj,$eoReo1$Ap;%joU&%6pF&PpP#6pAt%6pF&PpP%1pF&!Fp1&6pF&!Ap6!,pPt&#1pZ&$,pPt&#`p,t$,pPt&#1pZt%;p;t#Zp",
",&#'pUt#;jpkpj;&%KojeoF&$'pk%kp'%ApK&!UpA&$;p;&#ApUJI1&!Kp,&#6pF&!Ap6!'pP&'jp1&%ep`J1&!FpeKI1&#;p;&$,joA%Zno1$,joA%'Koe;",
"&!,joA%Zno1$Pp,%jo`J'$6pUCPep`'#6pAt%6pUCPep`'%1pF&!Fp1&6pF&!Ap6!,p`JI1&$ep`J1!,p`JI1&#FpjPIA&#,p`JI1&$ep`J1&#;p;t#FpeKI",
"1!'pUt%,;Q;,t!6r1&%jp`%epj%'joj'&!,pj'&#;p;&#FsspF&!Kp,&#6pF&!Ap6!'pP&!;p`&%6sqK&#`spF&#;p;&$`oZtPo1$`oZ&KoeAFM'#`oZtPo1",
"$`oj&jsp,$6srZ'$6pAt%6srZ'&1pF&!Fp1&6pF&!Ap6!,sspK&$6sqK!,sspK&$`spe&#,sspK&$6sqK&#;p;t$`spF!'pUut#jpjtepU%Zp`%KpF&$KpK&",
"#;p;&#FsspF&!Kp,&#6pF&!Ap6!'pP&#ZpF&%,UesK&#'K`jrF&#;p;&#Koj,tPo1#Koj,&Ksp,!Koj,tPo1$pZ&jsp,$6sjZK;'%6pAt%6sjZK;'&!1pF&!",
"Fp1&6pF&!Ap6!,sspK&%,UesK!,sspK&%F`jre&#,sspK&%,UesK&#;p;t$'K`jrF!'pUxxxvu&(v'VF!'dddb'#6V6&'AP[PF'&$;KUZPF'&$;KZUF1&%;F",
"VF;&$1FP[PF,%,L1&!1L,&$-t!'AZF1#,FZP;&$-&$;UZP6#6PZU;&%'8t&#8't&%A;!;At$,L'6Q6!'AUA'$,L1!,AVK1%;L#1FZUF'$,L;&$6L,#FK,$1L",
"1$'KF$FL,&!'LF$OOKFuAOL'&!FKA&#;L6&#,Q,u61t&!'AUepeUA'%e;u$AKZUA,!Uoj,#UsssoU#,r,$;jsojA&,ZsojF&1`so`'&1`so`1&PsqK$6pA&!",
"Ap6&#;p;&%Ajr6,jrP&!ZpZ&!UsBsU&$ZpAt&#ApZt&#AeoF!FoeAt!1p;r1Kqj1#6pF;soF$Up'Zse1#'pe&$`p'#joA$KpK$6oe$FpU&!UpF#'ssp$AUtF",
"6$esp'&!jo`&!,joj'&#6p6t&%'eoFt%'`oeUBUeo`'$p`;t&%1`soepA$,ssso,#ArA#;qeVjq6$'jqeZjqA$,jpjQjpe,$,jqfqj,$Kq`L`qF#6pA&!Ap6",
"&#;p;&%eojPZoeUoePjp;%6r6%;pjUeofoeUjp;&!KpPt&%PpKt%AeqA!AqeA&%1p`KFjofFKjoP#6pFeoZUr6#Up;ojU`qe'#Up1&!,pU$ZoK$ZpZ$FoZ%Z",
"p;%6p`$'nmq#;pZ$-$Foj6#`mq'&!jo`&!`p;&$6p6t&%PpAt$'`o;&!;o`'#r`;t&!,jq`ZrU&PssrP$'r'#ep6%Ap`$UpU1#';q,#UpA'#'ApZ$UpP1#1P",
"pU$joj,%1pj#6pA&!Ap6&#;p;&$1p1#KpZ#'pZ%6r6%Zp,#ZpZ#,pZ&;p`u!`p;t!AeqZ1$;`qeA&#1pP#ApA#Poe#6peP,#'Kpe#Up`A'#,ZpF#;pK&!Fp;",
"$PoZ$h$PoK%,joj'#'eoj,t#KpZ#,epZPepeLpj6&#Pp'&!jo`&FpP&%6p6t&$6pZt%Zo;&$;oZ#so`6t%UpK,#'epP&,ssr,%,G,#'VK&!jp'#q'&PpA!,p",
"`&!eoj#,pj&!jp,!,pP&!AL'!6pA&!Ap6&#;p;&$6PK$6pF$Zoe&UpU&eoZ$FpF$Zoe%,joj,u!,joj,&$AeqU1&#;`qeA&1p;#,p,#;p1!6q,%'q'!UpU&;",
"pU#'p`&!`p'$Aoe#'o[o'#ZoA&ApP#PpFt#;pe'$,erkrj6&$Pp'&!jo`%,joe'$'1%6p6%1't!'joj,t$'oP!;qeK1#Po'!sq`6t!'pe%Fqe&!PsspPu!Kp",
"1!1pU&!1kK!6pF&!Kp6!6pP&!Pp6!'pPt!6pA&!Ap6&#;p;t%,p6$Poj&!(&!joP$6p6$Poj$'ep6u$6pe'&AeqU1t!6`qeA$1p;#,p,#;p1!6p`&!Up6!Up",
"A&'jo`$Up,%'pU%6p#6oQo6#eo1&!Zp61pZt#1joj,&6p`1!'A`pA&%Pp'&!jo`%`p6%AoeF,!1p,!,FeoAt!UpAt%6oA!;oZKUk#Ao6!ssZ6&%1pK$1p`p,",
"&,ssp,u!Fp6!;pAt!Ap1&!1pF!Ap6&!6pA#ZojA'&%6pA&!Ap6#:FpF:&%,p6$Pojt%joP$6p6$Poj$UpFu&FpU$1eqU1t&6`qe1!1p;#,p,#;p1!6pK&!Ap",
"6!Up'&!`oe$;pF%Ap;%'p,!AoAFoA!'p'&!,joaoj,t!'ep6&!Fo`'%'joK&%Pp'&!jo`$FpP&ZrU1p1UrZt;pZt&Ko,!;oK#Fo;!,oK!sspZ6&#;p1#'eo`",
"1p;&!PssPt%1KZnq6!;p;t!FpZYUZpF!Fp1&!1pF#Frj`UF1%6pA&!Ap6!'ssr'%6KU[p`]eoj!++(!joP$6p`Weoj#FpP,++(!++(,PpF#FojP,t&%6ZpF!",
"1p;#,p,#;p1!6pF&!Ap6!Up'&!FKF$'jo`%Zoj'&jo6!Po7oP!1oe&$;rAt#ZpA&#ZoA&!Po`&%Pp'&!jojWpe'&,FesseF,#<&'joj,t&Uo#;oK#;oK#oU!",
"ssrZ1&;p1#Poj,1p;&!,ss,t$6jss6!;p;t!FsspF!Fp1&!1pF$AespU'#6pA&!Ap6!'ssr'$Kssqj!ssp!joP$6sqj!6sssoA!Assso6!FojK't&%'AeoF!",
"1p;#,p,#;p1!6pF&!Ap6!Up't$Up,#'pU&!ZoA!`o',o`!;oZ&%`pet#PpP&#'p,&!1p'&$Pp'&!jspF&%1KZjpjZK1%6p;%UpAt&!Uo#;oP1;`o6#oU!sss",
"oZ1$;p1!6pA!1p;&#PsqPt$6pjP6/Kp6!;p;t!FpKJI1!Fp1&!1pF&;FU`jqU#6pA&!Ap6#0ApA0$;peA;ApK@;!ssp!joP$6pUOF!;sssoA!Assso;!;rP,",
"t&'Fjq;!1p;#,p,#;p1!6pF&!Ap6!Up't$;pF#Ap;&!PoP!k#k!FoK&$;r;tApZ&%jo6&!;p'&$Pp'&!jojbpj't,epe,&!Kq;#;pUt&#Uo#;sF$oU!ssspP",
"'#;p1'joZ#1p;&#,jsoj,t$KpA&!Fp6!;p;t!Fp,t!Fp1&!1pFt;ep,!6pA&!Ap6&#;p;&$`oj$,p6&#00-!joP$6p6&$PpF@@<,!,@@<FpP$,PrP,t!'Fjq",
"P,#1p;#,p,#;p1!6pF&!Ap6!Up't%jo`#Zoj&#FoZ,oZ#`o,Uo;&#'joe`oj,&$1pe'&%UoK&!Zoe&%Pp'&!jo`$FpU&%'eo[o`'&!KqA,joj't&#Uo#;oU;",
"`o'$oU!sssP,%;p1Zoj'#1p;&$KsoKt%`oj'&!Kp6!6pK&!'B6!;p;t!;pA&!Ap;t!Fp;!1pP&!Pp1&#;p;&$joU$,p6ujoP$6p6&%`oj6u&6jo`&!,PrP,&",
"#'FjqP,%1p;#,p,#;p1!6pF&!Ap6!Up't%Up,'pU&#6oe;oK#Po;`o1&#Zp7pZ&#,joj,t;oj6%6pF&%Pp'&!jo`%`p;&$Up2pU&#Kqep;t&$Po#;oK!AoF$",
"oP!ssqU,&!6pUp6$Ap6&$'jrj't%joj&#jp6!,pe&!ApF!1pZ&!'2'!1p`&!`p1!1L1&!6pA!'pe&!jp'&#;p;&$pK$,p;$'-t%joU$;p;&%,joj,u$,joj,",
"&$,PrP,$'KjqP,&!1p;#,p,#;p1!6pF&!Ap6!Up't%;pA;p6&#,pFoA#FoFjo&#ApP#PpA&'`p6t!KpjP;A`qK&%Pp'&!jo`%1pj'&!ApP#PpA&#KrUt&%Ao",
"6!;oK#k#6oA!ssoU,&%rP%Zp,&%KrK&%UkU#Zp;&Aq6#ep6&ep6!'jp'%'`p,!'jp,%,pj#6pZ&!Up6#ep6%6pe&$;p;&$eo`$ApP$`oZ&PkP&`oj$PpP$UZ",
"K%6p`'u!'`p6t!,Pr;!;jqP,&$1p;#,p,#;p1!6pF&!Ap6!Up't&joUPoj&%joZo1#;oUoe&!,joj'#'joj,%UpAt!FsspK&$Pp'&!jo`&KpU&,joj'#'joj",
",&#Fpj't&%,oK!;oK#KoA!Ko,!srU1t!Zpe'$,pjt'jpj'&$6r6!ApeK1'AUjUp6#;qZ;1KepZ$ApjP1,AZpZ$;qU<Uq;#'jpP;-;Ppj'#;qU7Uq6&$;p;&$",
"PpK'6eok;'Ap;%6r6%PpK,AjpjA,Kp6&FpUu!UpFt%,PpF!FpP,t1p;#,p,#;p1!6pF&!Ap6!Up't&PojeoP&%`ojo'#,ojoU&!Zp;%;p`$6peJI,!Aq61F[",
"F16qF!1J`pKI6!jo`&!`p;%Fp6%6pF&$Fo;u!e`',K6#,K;'`e#spU1t$UpjP7UjpAt!KpK&%;r;#ZspKAp6$Psqe,%Usqe'%PsqP%;ss6%PsqP%+ApA+$,j",
"sK;sj&;r;%,js[s`&#UpFt&%FpUt&#,PA!AP,t#1p;#,p,#;p1!6pF&!Ap6!Up't&6r6&%Ppe%jpK&FpU&!UpF#6ssp6!'`o6&$6oe,!FssqU!jo`&!1pe'%",
";K&!K;t6u#AoZ'&!'ZoA#sZ1t%6ssUt#'k't`p`%Fjq`K'Ap6%6`rjK'&!;erjF'&!6`r`6&!6ZsoZ1&!;ere6&jsspe%1epjP#Kjpe6&!`p`&!1eqZ',`pj",
"P,&#'ep6t&#6pe'ut&!1p;#,p,#;p1!6pF&!Ap6!Up't&!jpjtFpU%`p;%1pj'&!'jp1!6ssp6#'6t6,#FssqU!jo`&#KpPv&$Ao`;,#,;`oA$qZ1t&'eoZ;",
"Peqe;t%Lt#-&#,6't$'16,t!'16,t#-t#,2,t!'2'&#jsspe&!,1&!1,&%2&%,6'%'6t!,LAt&#AL,xw&#;jpkpj;%oZ1t&#Pje,$,1't&!(xxwvt#,;Q;,&",
"!6xxxxxxvt#;k;t$;Q;$6QAt#AQ6$;Q;&#,ig;$'KgtAfF&#A'&!,F$)$*#Pf;#;fP!FfF$C'!;YYV;%(&$-t&!Zf1#;fK%`f'#AfK#=%6<'$A`,&#<&!'FK",
";&;KF!iift&%'A;'$'G'$FL'&!1'%'1&!'LF#++!++!++*!+++)!'::9'!6@=6wt#;p;t#6pe'#,joe'$6UkZ;$,eoj,#'ep6&!1sqA#;eqjtepe&!Fo`'%,",
"eoF#Zp6#1jo`#Up;#;pU!FpF#1pj#FsspF#6`p`F%FjpjF%,KfK,$6pZ%Up6#ApP$ep,#FpF$6pU$f&!AjpjA$UrZ'$Uoe!ssp#Zj;#,f,#;jZ$epe$jpj$6",
"pU&`oj,#1joZ&Up6#`sq`!`sq`!PsspP!sssq!1ssr1!`sq`wt#;p;t!,joj,#'eoj1$;soK$1p`'#,joj,&!+Foe,!ApU6oj&%;oj`oA&6jo`'#,eoj1#'j",
"oe$ApF!Up6#6pU!FpF#ApZ#;YYV;#eZ-Ko,#PpVpP$a<a$Up;%;pK#ep,#;pU%joj%Up1!1pZF$'jrj'!1p`ZpZ$Uoe!ON`p!,pZ#FpF#Zp,!;r6!;r;$FpF",
"$,qF#Fq,$ApA$`sq`!`sq`!PsspP!sssq!1ssr1!ZigZwt#;p;t'`p6$Up;$'pK(Fp1$ApU$;p`&%'UoZ'#Ae6!1oj&%`oKAo`&!6jo`',eoj1%Zp,#,pZ!P",
"p6#6pP!FpF#PpKt&#'1'$jK!1p,#,p1!1o6#6o1!,pe&1pU!6pZ$Zp6%Up1$ApF!'1Ajo`#AsoA!Poe#FpP!'joKtKp!1p`#KpK#`p1!6r1!1r1%Up6$jp6#",
"6pe$1pP%6@=6!6@=6!1@@<1!@@@=wv;p;tPpF$FpK%;oe%`oF%PpF$FpP&#'`oK%,$1oj&$6p,'jo6&!6jo`eoj1&Up1#'p`!Pp6#1pP!ApA#Zp;t&$';RjP",
"!AoU%UoA!Fo'#'oF!ApF&ApK!Pp;#'pe&Up,$FpA%Fp1!AsoA!eoU$Upkp1tKp!1p`#FpF#`p1#ZpU$PkP&!PUP$,A1%1A,$KUP'xt%+ApA+%ApP$6pU&,6,",
"%PoK&Zp6$UpA&!1pU1&#1oj&$ZoU#KoZ&#6qj1&!ep'#6pP!Kp1#1pP!ApA#jp't&#,o`RjP!FoP%PoA!Fo'#'oF!Pp6&Zp1!Zp'#1pP&joj%Zp1!FKUjo`#",
"'jrj'!joU%PqjKt!Kp#eoF#1p1#Foe%-&(xv$'ssr'#6pZ$,jo`'t!'jo1&'eoj,#'`p6&1ZjpU&!1oj&#1p1#,p1&!,ep`'&1pZ$Pp;!Kp1#1pK!;pA!,pe",
"t&$Kj$'jP!6oj%jo6!Ao'#'oA!Pp6%,pe#Zp'#1pU%;pP$,pe#epeP,$KrK#<1&1A;t$6G#'1%-%1'xvt&!'ssr'#ep,$Zp1t!'`oU&#;pZ$1pe&$6jo1&1o",
"j&#PoZ%UoU&,eoko`'%Up;#,pe#Kp1#,pK!;p;!6pP$1OOL1!Kj'#FjP#`o`B`o`#'oF#Fj'!ApF%PpA#Kp;#'pe%`p1$KpF#)&#'G'xwu$@KpK@$ApU$6pZ",
"t,eoZ'&!'`p6$ZpA&%PoP&1oj&!,p;%6p,$,eoj16jo`'#,pe$KpF#Fp,#,pK!;p;!FpA$FsspF!'kZeF`P#,`rZ,$Po[oK$`oj1#'pj$'joe'#FpK#6pZ$'",
"joj'xwv%;p;&%PpK$FpP&$6joU'&#UpF$KpP$PZ;%Ao`&1oj&!Koe&!`oK#,eoj1#6jo`'!PpA#'joj'#'-%-'#-#Ka,$AnnkA$6A,!61%6B6&!,G,%'7,#'",
"7,%,7,$8#Ka6$;aFxwv&;p;tZp;$UpA&!;pK&$FpU$;p`%Po`%`oP&1oj&'joA&!Aoj'!Poj1%6pF!)%)xxvut$;p;t'eoj1#'`p6%FpA&$6p`'#1joe'%1p",
"ZBZp1!1CKpC,!;a'&!'a;#P1&!6Kxxw&;p;t!1pe'#,joj,#6pUE6#,joj,#'ep1&!;jrjA#KsrAxxwut#;p;t#ApZ$6p`'!;sqZ#`p6$ZpA&$'FQF,$6ON1",
"xxwut#'-'t$KaA$AaF!1OMA!AaF$AaKxxwvt&",
0 };
/* LG_FONT2X_END */
#endif
/* -------- src/core/context.h */
typedef lg_rect lg__rect;
typedef struct { int start, end, rtl; float left, right; } lg__text_span;

typedef struct {
    float x0, x1;                   /* left and right edge of the contents */
    float cy;                       /* top of the next line */
    float line_x, line_y, line_h;   /* right end, top and height of the line being filled */
    float indent, max_x, max_y;
    int same_line, has_item;
} lg__layout;

typedef struct lg__box {            /* a window or a panel */
    unsigned int id;
    lg__rect rect, inner;
    float scroll, content_w, content_h, pad;
    float row_height;
    int row_count;
    int z, flags, last_frame, is_window, is_popup, has_bar;
    int placed;                     /* it has been given its first position */
    int back;                       /* stays behind floating windows: 1 fills the screen, 2 docked or the main menu bar */
    int dock, order, hidden;        /* the place it is docked in (number + 1), its turn among the tabs, behind another tab */
    int bar;                        /* the frame in which it last asked for a menu bar */
    float fw, fh, tab_w, bar_y, bar_h;      /* its size while floating, the width of its tab, where its menu bar is */
    lg__layout lay;
    struct lg__box *parent;
} lg__box;

/* The screen is cut into places for docked windows: a tree, where a place is either split
   into two (side by side, or one above the other) or holds windows as tabs. One place is
   the hole: the middle that is left to the program. */
enum { LG__D_FREE, LG__D_HOLE, LG__D_LEAF, LG__D_COLS, LG__D_ROWS };
typedef struct {
    int kind, parent, a, b, live, centre;   /* a, b: the halves of a split. live: something in it is shown. centre: a leaf that was the hole */
    float share;                    /* how much of a split goes to a */
    unsigned int tab, want;         /* the window in front, and the one that was asked to come to the front */
    lg__rect rect;
    lg__rect fr;                    /* a group that floats (a tree of its own: parent -1, not place 0): where it is */
    int z;                          /* ...and how far up, counted like the windows' z */
} lg__dock;

typedef struct { char *text; int caret, sel, trailing, sel_trailing; } lg__snap;   /* a text as it was, for undo */
typedef struct { unsigned int id; int action, frame, start, end; float value; char *text; } lg__ax_request;

typedef struct {                    /* what a popup interrupts */
    lg__box *box, *win;
    int layer, nids, nclips, item_hovered, item_pressed, item_key, ax_last;
    unsigned int item_id;
    lg__rect item_rect;
} lg__saved;

typedef struct {
    int on, cols, col, row, flags, bg;
    float x0, x1, indent, top, row_y, bottom;
    float colx[LOGUIA_MAX_COLUMNS + 1];
    unsigned int id;
    int cellbg[LOGUIA_MAX_COLUMNS];     /* backgrounds that .css gave the cells of this row */
    int ncellbg;
} lg__table;

typedef struct {
    lg__box *box;
    lg__layout parent;
    lg_rect cells[LOGUIA_MAX_COLUMNS];
    int count, index, active;
} lg__layout_frame;

typedef struct {
    lg_style style;
    lg_font font;
    unsigned char *own_pixels, *own_pixels2;
    float pixel_scale;
    float move_x, move_y, fade;         /* set by a styled node around its drawing: see css.c */
    struct lg_stylesheet *sheet;        /* see lg_set_stylesheet */
    char next_class[96];
    float w, h, dt;
    double time;
    int frame, frame_open;

    float mx, my, pmx, pmy, wheel;
    int again;                          /* this frame left something for the next one to show */
    float grab_x, grab_y;       /* where the held thing was grabbed, so a drag never drifts from the mouse */
    float press_x, press_y;     /* where the mouse was when the button went down */
    int mdown[3], mpressed[3], mreleased[3];
    unsigned char key_down[LG_KEY_COUNT], key_pressed[LG_KEY_COUNT];
    unsigned char key_ctrl[LG_KEY_COUNT], key_shift[LG_KEY_COUNT];     /* Ctrl / Shift was held at the moment the key went down */
    unsigned int chars[32];
    int nchars;
    const char *(*clip_get)(void *);
    void (*clip_set)(void *, const char *);
    void *clip_user;

    unsigned int ids[LOGUIA_ID_STACK];
    int nids;
    unsigned int active, focus;
    int focus_keep, focus_seen;
    unsigned int item_id;
    lg__rect item_rect;
    int item_hovered, item_pressed, item_key;

    /* keyboard navigation: nav_id is the marked widget, nav_req asks for the next (+1) or previous (-1) one */
    unsigned int nav_id, nav_first, nav_last, nav_arrived;
    int nav_off, nav_show, nav_req, nav_take, nav_wrap, nav_scroll, nav_auto;

    unsigned int popups[LOGUIA_MAX_POPUPS], popup_nav[LOGUIA_MAX_POPUPS], popup_closed;
    float popup_x[LOGUIA_MAX_POPUPS], popup_y[LOGUIA_MAX_POPUPS], popup_min_w[LOGUIA_MAX_POPUPS];
    int popup_seen[LOGUIA_MAX_POPUPS], npopups, pdepth;
    double popup_shown[LOGUIA_MAX_POPUPS];     /* when it was first drawn: it unrolls from then */
    lg_painter painter;                         /* draws parts itself, see lg_set_painter */
    void *painter_user;
    lg__saved saved[LOGUIA_MAX_POPUPS];
    lg__table table;
    lg__layout_frame layouts[LOGUIA_MAX_LAYOUTS];
    int nlayouts;
    struct {                        /* drag and drop */
        int on;                     /* 1: a drag from here, 2: one from another program over us */
        int out;                    /* the drag from here went to other programs: their window code carries it */
        unsigned int source;        /* the widget dragged */
        int source_seen, flags, ntypes, offering;
        char *types[LOGUIA_DRAG_TYPES];
        char *data[LOGUIA_DRAG_TYPES];      /* a drag from here: everything offered; from outside: the type taken, once let go */
        int size[LOGUIA_DRAG_TYPES];
        int want, want_action;      /* this frame: the type the target under the pointer takes (-1: none) */
        int wanted, wanted_action;  /* the same, last frame: what lg_drop_wanted answers */
        int deliver, deliver_action; /* a drop from outside, with its operation if the window code chose it */
        int deliver_frame;          /* the frame it came in (or during): a whole frame after that one takes it */
        int taken, taken_action;    /* a target took it this frame */
        unsigned int ended;         /* the source a drop just ended for, and what became of it */
        int ended_action, ended_frame;
        unsigned int cancelled;     /* Escape: this source does not start again until the mouse is let go */
        int in, layer;              /* between lg_begin_drop and lg_end_drop; the layer lg_begin_drag left */
        lg__rect rect, want_rect;   /* the current target, and the clipped area of its accepted offer */
        lg_payload payload;
    } drag;
    unsigned int click_id;
    double click_time;

    lg__box boxes[LOGUIA_MAX_BOXES];
    lg__box *box, *win, *hover_win, *scroll_box;
    int top_z, layer;
    float next_w, next_h;
    int next_edit_flags;            /* lg_set_next_edit_flags */
    unsigned int edit_menu;         /* the text field whose right-click menu is open */
    int edit_cmd;                   /* what was picked in it: done next frame, as its Ctrl+key would be */
    const char *const *edit_words;  /* lg_set_edit_menu_words */
    lg__box *edit_menu_box;         /* the window of that field */
    int edit_menu_flags;            /* 1: the field is read-only, 2: it holds a password */
    float next_x, next_y;           /* where lg_set_cursor puts the next widget */
    int has_next_pos;
    const char *edit_hint;          /* lg_input_text_hint's hint, while its field is being made */
    unsigned int mask_cp;           /* while not 0, text is measured and drawn as this character */
    lg__rect overlay;               /* around the popups and tooltips of this frame */
    int has_overlay;

    lg__rect clips[LOGUIA_CLIP_STACK];
    int nclips;

    lg_vertex *v;       int nv, capv;
    unsigned int *idx;  int ni, capi;
    lg_cmd *cmds;       int *cmd_layer; int ncmd, capcmd;
    lg_draw_list list;

    unsigned int st_key[LOGUIA_STATE_SLOTS];
    int st_val[LOGUIA_STATE_SLOTS];

    int caret, sel, edit_multi;     /* the text field being edited */
    float edit_scroll;
    int edit_trailing, edit_sel_trailing;  /* which side of a bidirectional boundary the caret uses */
    lg__snap undo[LOGUIA_UNDO_LEVELS], redo[LOGUIA_UNDO_LEVELS];
    int nundo, nredo, undo_kind;
    unsigned int undo_id;
    double undo_time;

    char compose[256];              /* what an input method is composing, and where its caret is */
    int compose_caret, ime_frame;
    lg__rect ime;                   /* the caret of the field being typed into */

    unsigned int num_id, num_wait;  /* the slider whose number is being typed; the one whose number was pressed */
    int num_frame;
    char num[32];

    lg__dock docks[LOGUIA_MAX_DOCKS];
    int dock_order;
    unsigned int drop_id;           /* a window the mouse docked (drop_side 1..5, into drop_node) or pulled out (-1) */
    unsigned int drop_other;        /* drop_node -1: it was dropped onto this floating window */
    int drop_node, drop_side;

    unsigned int menu_pid;          /* the open menu of a menu bar */
    int in_bar, main_bar, bar_frame;
    int row_lit;                    /* the last row was drawn selected: its text takes LG_COL_SELECTED_TEXT */
    float bar_h;                    /* the height of the main menu bar */
    lg__layout bar_lay;

    /* accessibility: this frame's nodes, and the last frame's to see what changed */
    int ax_on, ax_focus, ax_last, reduced_motion;
    lg_access_node *ax, *ax_old;
    int nax, capax, nax_old, capax_old;
    int *ax_soff, capsoff;          /* where each node's name, description, text and shortcut are in ax_txt, while the frame is made */
    char *ax_txt, *ax_txt_old;
    int ntxt, captxt, captxt_old;
    struct { int node, anon; } ax_stack[64];     /* the open containers; anon numbers the parts without an id */
    int nax_stack, ax_top_anon, ax_bar_mark, ax_cell_mark, ax_table_mark, ax_tabs_mark;
    int ax_popup_owner, ax_popup_mark[LOGUIA_MAX_POPUPS];
    int *ax_map, *ax_map_old;       /* id -> index + 1, open addressing */
    int capmap, capmap_old;
    unsigned int *ax_gone, *ax_gone_in;
    int ngone, capgone, capgone_in;
    lg__ax_request ax_do[8];
    int nax_do;
    char ax_say[512];
    int ax_said, ax_urgent;
} lg__ctx;

struct lg_context {
    lg__ctx state;
    struct lg_context *next;
#ifdef LOGUIA_GL
    unsigned int gl_font, gl_version;
    const unsigned char *gl_pixels;
#endif
#ifdef LOGUIA_GLFW
    struct GLFWwindow *glfw_window;
    double glfw_time;
    float glfw_mouse;
#endif
};
static lg_context lg__default_context;
static lg_context *lg__current = &lg__default_context;
#ifdef LOGUIA_WINDOW
static lg_context *lg__native_context;
#endif
#define lg__c (lg__current->state)
/* what a .css rule can name besides the node kinds: immediate-mode widgets */
enum { LG__CSS_RADIO = 64, LG__CSS_TOGGLE, LG__CSS_SPIN, LG__CSS_TOOLBAR, LG__CSS_LIST, LG__CSS_SPLITTER, LG__CSS_IMAGE,
       LG__CSS_HEADER, LG__CSS_MENUBAR, LG__CSS_MENU, LG__CSS_MENUITEM, LG__CSS_COMBO, LG__CSS_TABS, LG__CSS_TABLE,
       LG__CSS_POPUP, LG__CSS_TOOLTIP, LG__CSS_TAB, LG__CSS_TR, LG__CSS_TD, LG__CSS_TH, LG__CSS_END };
/* .css on immediate-mode widgets (see css.c). All do nothing without lg_set_stylesheet. */
static int lg__face_now(int *left);
static int lg__box_hovered(void);          /* the mouse is in the window or panel being filled */
static void lg__im_begin(int kind, unsigned int id, const char *label, float *w, float *h);
static void lg__im_end(int checked);           /* a widget is done */
static void lg__im_mark(const void *key);      /* it holds others, until ... */
static void lg__im_close(const void *key);     /* ... this */
static void lg__im_frame(void);
static void lg__im_hover(const void *key, lg__rect r);
static void lg__ax_begin_frame(void);      /* accessibility: see lg_access_enable */
static void lg__ax_end_frame(void);
static void lg__ax_free(void);
static void lg__drag_clear(void);              /* drag and drop: see lg_begin_drag */
static void lg__drag_end_frame(void);
/* -------- src/core/helpers.c */
/* ---------------------------------------------------------------- small helpers */

static float lg__min(float a, float b) { return a < b ? a : b; }
static float lg__max(float a, float b) { return a > b ? a : b; }
static float lg__clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float lg__floor(float v) { int i = (int)v; return (float)(v < (float)i ? i - 1 : i); }
static float lg__sqrt(float v) {
    float r = v > 1 ? v : 1;
    int i;
    if (v <= 0) return 0;
    for (i = 0; i < 24; i++) r = 0.5f * (r + v / r);
    return r;
}
/* Sine and cosine without <math.h>. The angle is first folded into -pi/2..pi/2, where a short
   series is accurate to about 0.00001: plenty for drawing. */
#define LG__PI 3.14159265f
static float lg__sin(float a) {
    float x2;
    a -= 2 * LG__PI * lg__floor((a + LG__PI) / (2 * LG__PI));     /* now -pi..pi */
    if (a > LG__PI / 2) a = LG__PI - a;                            /* sin(pi - a) = sin(a) */
    else if (a < -LG__PI / 2) a = -LG__PI - a;
    x2 = a * a;
    return a * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72))));
}
static float lg__cos(float a) { return lg__sin(a + LG__PI / 2); }
static lg__rect lg__r(float x, float y, float w, float h) { lg__rect r; r.x = x; r.y = y; r.w = w; r.h = h; return r; }
static int lg__in(lg__rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static unsigned int lg__col(int which) { return lg__c.style.colors[which]; }

static unsigned int lg__hash(const void *data, int len, unsigned int seed) {
    const unsigned char *p = (const unsigned char *)data;
    unsigned int h = seed;
    int i;
    for (i = 0; i < len; i++) h = (h ^ p[i]) * 16777619u;
    return h ? h : 1;
}
static unsigned int lg__seed(void) { return lg__c.nids ? lg__c.ids[lg__c.nids - 1] : 2166136261u; }
static unsigned int lg__id(const char *label) { return lg__hash(label, (int)strlen(label), lg__seed()); }
static void lg__push(unsigned int id) {
    LOGUIA_ASSERT(lg__c.nids < LOGUIA_ID_STACK);
    lg__c.ids[lg__c.nids++] = id;
}
/* where the shown part of a label stops ("Name##hidden") */
static const char *lg__label_end(const char *s) {
    const char *e = strstr(s, "##");
    return e ? e : s + strlen(s);
}

/* remembered yes/no values (open tree nodes), found by id */
static int *lg__state(unsigned int id, int initial) {
    unsigned int i = id & (LOGUIA_STATE_SLOTS - 1), n;
    for (n = 0; n < LOGUIA_STATE_SLOTS; n++, i = (i + 1) & (LOGUIA_STATE_SLOTS - 1)) {
        if (lg__c.st_key[i] == id) return &lg__c.st_val[i];
        if (lg__c.st_key[i] == 0) { lg__c.st_key[i] = id; lg__c.st_val[i] = initial; return &lg__c.st_val[i]; }
    }
    memset(lg__c.st_key, 0, sizeof lg__c.st_key);       /* full: forget everything and start again */
    return lg__state(id, initial);
}
/* is the popup `id` the one open at the depth being built now? */
static int lg__popup_is_open(unsigned int id) {
    return lg__c.npopups > lg__c.pdepth && lg__c.popups[lg__c.pdepth] == id;
}
/* -------- src/core/style.c */
/* ---------------------------------------------------------------- style */

static void lg__metrics(void) {
    lg_style *s = &lg__c.style;
    s->padding_x = 8; s->padding_y = 4; s->spacing_x = 8; s->spacing_y = 6;
    s->window_padding = 10; s->indent = 18; s->scrollbar_size = 10; s->border = 1; s->rounding = 4; s->shadow = 10;
    memset(&s->material, 0, sizeof s->material);        /* the plain look */
    if (s->font_scale <= 0) s->font_scale = 1;
}
LGDEF void lg_style_dark(void) {
    unsigned int *c = lg__c.style.colors;
    lg__metrics();
    c[LG_COL_TEXT] = 0xE6E9EFFF;          c[LG_COL_TEXT_DIM] = 0x8B93A5FF;
    c[LG_COL_WINDOW] = 0x1B1E26FF;        c[LG_COL_TITLE] = 0x252A35FF;
    c[LG_COL_TITLE_ACTIVE] = 0x2F3A52FF;  c[LG_COL_BORDER] = 0x3A4152FF;
    c[LG_COL_PANEL] = 0x15171DFF;         c[LG_COL_BUTTON] = 0x34405AFF;
    c[LG_COL_BUTTON_HOVER] = 0x43547AFF;  c[LG_COL_BUTTON_ACTIVE] = 0x5068A0FF;
    c[LG_COL_FRAME] = 0x11131AFF;         c[LG_COL_FRAME_HOVER] = 0x1C202CFF;
    c[LG_COL_ACCENT] = 0x5B9DFFFF;        c[LG_COL_SELECTED] = 0x2F4A7AFF;
    c[LG_COL_HOVER] = 0xFFFFFF14;         c[LG_COL_SEPARATOR] = 0x3A4152FF;
    c[LG_COL_SCROLLBAR] = 0x00000040;     c[LG_COL_SCROLL_THUMB] = 0x4A5266FF;
    c[LG_COL_SCROLL_THUMB_HOVER] = 0x6A7590FF; c[LG_COL_TEXT_SELECT] = 0x5B9DFF66;
    c[LG_COL_SHADOW] = 0x00000080;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = c[LG_COL_TEXT];
}
LGDEF void lg_style_light(void) {
    unsigned int *c = lg__c.style.colors;
    lg__metrics();
    c[LG_COL_TEXT] = 0x1F2430FF;          c[LG_COL_TEXT_DIM] = 0x6B7385FF;
    c[LG_COL_WINDOW] = 0xF4F5F8FF;        c[LG_COL_TITLE] = 0xDDE1EAFF;
    c[LG_COL_TITLE_ACTIVE] = 0xC3D4F5FF;  c[LG_COL_BORDER] = 0xB4BBCBFF;
    c[LG_COL_PANEL] = 0xFFFFFFFF;         c[LG_COL_BUTTON] = 0xD5DCEBFF;
    c[LG_COL_BUTTON_HOVER] = 0xC0CCE6FF;  c[LG_COL_BUTTON_ACTIVE] = 0xA5B8E0FF;
    c[LG_COL_FRAME] = 0xFFFFFFFF;         c[LG_COL_FRAME_HOVER] = 0xEDF1F9FF;
    c[LG_COL_ACCENT] = 0x2F6FE0FF;        c[LG_COL_SELECTED] = 0xBFD4FAFF;
    c[LG_COL_HOVER] = 0x00000012;         c[LG_COL_SEPARATOR] = 0xB4BBCBFF;
    c[LG_COL_SCROLLBAR] = 0x00000018;     c[LG_COL_SCROLL_THUMB] = 0xA9B1C4FF;
    c[LG_COL_SCROLL_THUMB_HOVER] = 0x8792ABFF; c[LG_COL_TEXT_SELECT] = 0x2F6FE055;
    c[LG_COL_SHADOW] = 0x1F263840;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = c[LG_COL_TEXT];
}
/* how light a colour looks, 0 to 1 (the eye's weights for red, green and blue, without the curve) */
static float lg__light(unsigned int c) { return (0.2126f * (float)(c >> 24) + 0.7152f * (float)(c >> 16 & 255) + 0.0722f * (float)(c >> 8 & 255)) / 255; }
/* text on a background of colour c: the style's text colour or its window colour, whichever stands out more */
static unsigned int lg__on(unsigned int c) {
    unsigned int t = lg__col(LG_COL_TEXT), w = lg__col(LG_COL_WINDOW);
    float b = lg__light(c), dt = lg__light(t) - b, dw = lg__light(w) - b;
    return (dt < 0 ? -dt : dt) >= (dw < 0 ? -dw : dw) ? t : w;
}
LGDEF void lg_style_high_contrast(int dark) {
    unsigned int *c = lg__c.style.colors, fg = dark ? 0xFFFFFFFF : 0x000000FF, bg = dark ? 0x000000FF : 0xFFFFFFFF;
    lg__metrics();
    lg__c.style.border = 2;
    lg__c.style.shadow = 0;
    lg__c.style.material.edge = fg;         /* every button has an edge, so it never looks like plain text */
    c[LG_COL_TEXT] = fg;                  c[LG_COL_TEXT_DIM] = dark ? 0xD8D8D8FF : 0x2A2A2AFF;
    c[LG_COL_WINDOW] = bg;                c[LG_COL_TITLE] = bg;
    c[LG_COL_TITLE_ACTIVE] = dark ? 0x26262EFF : 0xDCDCE6FF; c[LG_COL_BORDER] = fg;
    c[LG_COL_PANEL] = bg;                 c[LG_COL_BUTTON] = bg;
    c[LG_COL_BUTTON_HOVER] = dark ? 0x3A3A3AFF : 0xD6D6D6FF; c[LG_COL_BUTTON_ACTIVE] = dark ? 0x4C4C4CFF : 0xB0B0B0FF;
    c[LG_COL_FRAME] = bg;                 c[LG_COL_FRAME_HOVER] = dark ? 0x262626FF : 0xEBEBEBFF;
    c[LG_COL_ACCENT] = dark ? 0xFFD400FF : 0x0033CCFF;
    c[LG_COL_SELECTED] = dark ? 0x0B4F9CFF : 0xB9D2FFFF;
    c[LG_COL_HOVER] = dark ? 0xFFFFFF33 : 0x00000022;     c[LG_COL_SEPARATOR] = fg;
    c[LG_COL_SCROLLBAR] = dark ? 0x262626FF : 0xE6E6E6FF; c[LG_COL_SCROLL_THUMB] = dark ? 0xC8C8C8FF : 0x3C3C3CFF;
    c[LG_COL_SCROLL_THUMB_HOVER] = fg;   c[LG_COL_TEXT_SELECT] = dark ? 0xFFD40070 : 0x0033CC50;
    c[LG_COL_SHADOW] = 0;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = fg;
}
LGDEF lg_style *lg_get_style(void) { return &lg__c.style; }
LGDEF void lg_set_painter(lg_painter painter, void *user) { lg__c.painter = painter; lg__c.painter_user = user; }
LGDEF void lg_set_color(int which, unsigned int rgba) {
    if (which >= 0 && which < LG_COL_COUNT) lg__c.style.colors[which] = rgba;
}
LGDEF unsigned int lg_rgba(int r, int g, int b, int a) {
    return ((unsigned int)(r & 255) << 24) | ((unsigned int)(g & 255) << 16) | ((unsigned int)(b & 255) << 8) | (unsigned int)(a & 255);
}
LGDEF unsigned int lg_mix(unsigned int a, unsigned int b, float amount) {
    unsigned int out = 0;
    int shift;
    if (amount < 0) amount = 0;
    if (amount > 1) amount = 1;
    for (shift = 0; shift < 32; shift += 8) {      /* each of the four bytes on its own */
        float x = (float)((a >> shift) & 255), y = (float)((b >> shift) & 255);
        out |= (unsigned int)(x + (y - x) * amount + 0.5f) << shift;
    }
    return out;
}
/* -------- src/core/font.c */
/* ---------------------------------------------------------------- font */

#ifndef LOGUIA_NO_DEFAULT_FONT
static unsigned char *lg__unpack_font(const char *const *rle, int total) {
    /* printable ASCII without  "  \  ?   (the same list is in tools/bake_font.c) */
    static const char alphabet[] =
        "!#$%&'()*+,-./0123456789:;<=>@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz";
    static const int zero_run[] = { 10, 20, 40, 80, 160 };
    unsigned char code[128];
    int p = 0, i;
    const char *s;
    unsigned char *px = (unsigned char *)LOGUIA_MALLOC((size_t)total);
    if (!px) return NULL;
    memset(px, 0, (size_t)total);
    memset(code, 0, sizeof code);
    for (i = 0; alphabet[i]; i++) code[(int)alphabet[i]] = (unsigned char)i;
    for (i = 0; rle[i]; i++)
        for (s = rle[i]; *s; s++) {
            int k = code[*s & 127];
            if (k >= 80) p += zero_run[k - 80];
            else {
                int run = k % 5 + 1;
                if (p + run <= total) memset(px + p, (k / 5) * 17, (size_t)run);
                p += run;
            }
        }
    return px;
}
/* the built-in font: the normal one, or the double-size one for HiDPI screens */
static void lg__default_font(int big) {
    lg__ctx *c = &lg__c;
    c->font.source = 0;
#ifdef LG__FONT2_GLYPHS
    if (big) {
        if (!c->own_pixels2) c->own_pixels2 = lg__unpack_font(lg__font2_rle, LG__ATLAS2_W * LG__ATLAS2_H);
        c->font.pixels = c->own_pixels2;
        c->font.width = LG__ATLAS2_W; c->font.height = LG__ATLAS2_H;
        c->font.glyphs = lg__glyphs2; c->font.glyph_count = LG__FONT2_GLYPHS;
        c->font.line_height = LG__FONT2_LINE; c->font.scale = 2;
        return;
    }
#endif
    (void)big;
    if (!c->own_pixels) c->own_pixels = lg__unpack_font(lg__font_rle, LG__ATLAS_W * LG__ATLAS_H);
    c->font.pixels = c->own_pixels;
    c->font.width = LG__ATLAS_W; c->font.height = LG__ATLAS_H;
    c->font.glyphs = lg__glyphs; c->font.glyph_count = LG__FONT_GLYPHS;
    c->font.line_height = LG__FONT_LINE; c->font.scale = 1;
}
#endif
/* -------- src/core/truetype.c */
/* ---------------------------------------------------------------- fonts from TrueType and OpenType files */

#ifdef LOGUIA_SHAPING
#include <hb.h>
#endif

/* a piece of the file, and a place in it; reading past its end gives zeros */
typedef struct { const unsigned char *p; int n, at; } lg__rd;

static lg__rd lg__rd_make(const unsigned char *p, int n) { lg__rd r; r.p = p; r.n = n < 0 ? 0 : n; r.at = 0; return r; }
static int lg__rd8(lg__rd *r) { int v = r->at >= 0 && r->at < r->n ? r->p[r->at] : 0; r->at++; return v; }
static unsigned int lg__rdn(lg__rd *r, int bytes) { unsigned int v = 0; while (bytes-- > 0) v = v << 8 | (unsigned int)lg__rd8(r); return v; }
static lg__rd lg__rd_part(const lg__rd *r, int at, int n) {
    if (at < 0 || n < 0 || at > r->n || n > r->n - at) return lg__rd_make(r->p, 0);
    return lg__rd_make(r->p + at, n);
}

typedef struct lg__tt {
    lg_font font;                   /* what lg_set_font copies */
    const unsigned char *data;
    int size;
    void *own_data;                 /* the file, when lg_font_load_file read it */
    unsigned int glyf, loca, hmtx, cmap;
    int cmap_format, loca_long, glyphs_total, hmetrics, units, ascent, descent, gap;
    int cff;                        /* 0: TrueType outlines, 1: CFF, 2: CFF2 */
    lg__rd cfftab, gsubrs, charstrings, subrs, fdarray, fdselect, vstore;
    float pixels, scale, k, top;    /* the size; the screen scale it is drawn for; font units to picture pixels; the baseline */
    struct lg__tt *next;            /* where missing characters come from */
    struct lg__tt *faces[7];        /* see lg_font_family */
    char face_names[7][32];
    int builtin;                    /* made from the built-in picture: it has no outlines of its own */
    lg_glyph *glyphs;
    int count, cap, pen_x, pen_y, row_h, full;
    unsigned char *pixels_own;
    float *acc;                     /* the rasteriser's work area */
    int acc_cap;
#ifdef LOGUIA_SHAPING
    hb_font_t *shaper;
#endif
} lg__tt;

static unsigned int lg__t16(const lg__tt *f, unsigned int at) { return f->size >= 2 && at <= (unsigned int)f->size - 2 ? (unsigned int)(f->data[at] << 8 | f->data[at + 1]) : 0; }
static unsigned int lg__t32(const lg__tt *f, unsigned int at) { return f->size >= 4 && at <= (unsigned int)f->size - 4 ? lg__t16(f, at) << 16 | lg__t16(f, at + 2) : 0; }
static int lg__ts16(const lg__tt *f, unsigned int at) { return (int)(short)lg__t16(f, at); }
static unsigned int lg__tt_table(const lg__tt *f, unsigned int font, const char *tag, unsigned int *len) {
    unsigned int count, i;
    if (font > (unsigned int)f->size - 12) return 0;    /* so that the sums below cannot wrap round */
    count = lg__t16(f, font + 4);
    for (i = 0; i < count; i++) {
        unsigned int rec = font + 12 + 16 * i, at, n;
        if (rec + 16 > (unsigned int)f->size) break;
        if (memcmp(f->data + rec, tag, 4) != 0) continue;
        at = lg__t32(f, rec + 8); n = lg__t32(f, rec + 12);
        if (at > (unsigned int)f->size || n > (unsigned int)f->size - at) return 0;
        if (len) *len = n;
        return at;
    }
    return 0;
}

/* which of the font's glyphs draws the character cp; 0 for none */
static int lg__tt_gid(const lg__tt *f, unsigned int cp) {
    unsigned int t = f->cmap, i;
    if (f->cmap_format == 12) {
        unsigned int lo = 0, hi = lg__t32(f, t + 12);
        while (lo < hi) {
            unsigned int mid = (lo + hi) / 2, g = t + 16 + 12 * mid;
            if (cp < lg__t32(f, g)) hi = mid;
            else if (cp > lg__t32(f, g + 4)) lo = mid + 1;
            else return (int)(lg__t32(f, g + 8) + cp - lg__t32(f, g));
        }
        return 0;
    }
    if (f->cmap_format == 4 && cp <= 0xFFFF) {
        unsigned int segs = lg__t16(f, t + 6) / 2, ends = t + 14, starts = ends + 2 * segs + 2, deltas = starts + 2 * segs, ranges = deltas + 2 * segs;
        for (i = 0; i < segs; i++) {
            unsigned int start, delta, ro, g;
            if (cp > lg__t16(f, ends + 2 * i)) continue;
            start = lg__t16(f, starts + 2 * i);
            if (cp < start) return 0;
            delta = lg__t16(f, deltas + 2 * i); ro = lg__t16(f, ranges + 2 * i);
            if (!ro) return (int)((cp + delta) & 0xFFFF);
            g = lg__t16(f, ranges + 2 * i + ro + 2 * (cp - start));
            return g ? (int)((g + delta) & 0xFFFF) : 0;
        }
    }
    return 0;
}

/* An outline becomes straight edges in picture pixels (y going down); curves are cut into short pieces. */
typedef struct { float *seg; int n, cap, open; float k, cx, cy, sx, sy; } lg__path;

static void lg__path_seg(lg__path *p, float x0, float y0, float x1, float y1) {
    if (p->n == p->cap) {
        p->cap = p->cap * 2 + 64;
        p->seg = (float *)LOGUIA_REALLOC(p->seg, (size_t)p->cap * 4 * sizeof(float));
    }
    p->seg[4 * p->n] = x0; p->seg[4 * p->n + 1] = y0; p->seg[4 * p->n + 2] = x1; p->seg[4 * p->n + 3] = y1;
    p->n++;
}
static void lg__path_close(lg__path *p) {
    if (p->open && (p->cx != p->sx || p->cy != p->sy)) lg__path_seg(p, p->cx, p->cy, p->sx, p->sy);
    p->open = 0;
}
/* these take font units */
static void lg__path_move(lg__path *p, float x, float y) { lg__path_close(p); p->cx = p->sx = x * p->k; p->cy = p->sy = -y * p->k; p->open = 1; }
static void lg__path_line(lg__path *p, float x, float y) {
    float X = x * p->k, Y = -y * p->k;
    lg__path_seg(p, p->cx, p->cy, X, Y);
    p->cx = X; p->cy = Y;
}
static int lg__path_steps(float d) { int n = (int)lg__sqrt(d * 2) + 1; return n < 1 ? 1 : n > 24 ? 24 : n; }
static float lg__absf(float v) { return v < 0 ? -v : v; }
static void lg__path_quad(lg__path *p, float qx, float qy, float x, float y) {
    float x0 = p->cx, y0 = p->cy, x1 = qx * p->k, y1 = -qy * p->k, x2 = x * p->k, y2 = -y * p->k;
    int n = lg__path_steps(lg__absf(x1 - x0) + lg__absf(y1 - y0) + lg__absf(x2 - x1) + lg__absf(y2 - y1)), i;
    for (i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        float X = u * u * x0 + 2 * u * t * x1 + t * t * x2, Y = u * u * y0 + 2 * u * t * y1 + t * t * y2;
        lg__path_seg(p, p->cx, p->cy, X, Y);
        p->cx = X; p->cy = Y;
    }
}
static void lg__path_cubic(lg__path *p, float ax, float ay, float bx, float by, float x, float y) {
    float x0 = p->cx, y0 = p->cy, x1 = ax * p->k, y1 = -ay * p->k, x2 = bx * p->k, y2 = -by * p->k, x3 = x * p->k, y3 = -y * p->k;
    int n = lg__path_steps(lg__absf(x1 - x0) + lg__absf(y1 - y0) + lg__absf(x2 - x1) + lg__absf(y2 - y1) + lg__absf(x3 - x2) + lg__absf(y3 - y2)), i;
    for (i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        float X = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
        float Y = u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3;
        lg__path_seg(p, p->cx, p->cy, X, Y);
        p->cx = X; p->cy = Y;
    }
}

/* --- TrueType outlines (the glyf table): straight lines and quadratic curves */
static void lg__glyf_outline(const lg__tt *f, int gid, lg__path *p, const float *m, int depth) {
    unsigned int a, b, g;
    int contours;
    if (gid < 0 || gid >= f->glyphs_total || depth > 8) return;
    if (f->loca_long) { a = lg__t32(f, f->loca + 4 * (unsigned int)gid); b = lg__t32(f, f->loca + 4 * (unsigned int)gid + 4); }
    else { a = 2 * lg__t16(f, f->loca + 2 * (unsigned int)gid); b = 2 * lg__t16(f, f->loca + 2 * (unsigned int)gid + 2); }
    if (a >= b) return;                 /* an empty glyph: a space */
    g = f->glyf + a;
    contours = lg__ts16(f, g);
    if (contours >= 0) {
        unsigned int ends = g + 10, at;
        int points = contours ? (int)lg__t16(f, ends + 2 * (unsigned int)(contours - 1)) + 1 : 0, i, c, s0 = 0;
        unsigned char *fl;
        float *xy;
        int v = 0;
        if (points <= 0 || points > 0xFFFF) return;
        fl = (unsigned char *)LOGUIA_MALLOC((size_t)points);
        xy = (float *)LOGUIA_MALLOC((size_t)points * 2 * sizeof(float));
        at = ends + 2 * (unsigned int)contours;
        at += 2 + lg__t16(f, at);       /* past the instructions */
        for (i = 0; i < points;) {      /* flags, some of them repeated */
            int flag = at < (unsigned int)f->size ? f->data[at++] : 0, rep = 0;
            if (flag & 8) rep = at < (unsigned int)f->size ? f->data[at++] : 0;
            for (; rep >= 0 && i < points; rep--) fl[i++] = (unsigned char)flag;
        }
        for (i = 0; i < points; i++) {  /* x, then y: each a change from the point before */
            int flag = fl[i];
            if (flag & 2) { int d = at < (unsigned int)f->size ? f->data[at] : 0; at++; v += flag & 16 ? d : -d; }
            else if (!(flag & 16)) { v += lg__ts16(f, at); at += 2; }
            xy[2 * i] = (float)v;
        }
        for (i = 0, v = 0; i < points; i++) {
            int flag = fl[i];
            if (flag & 4) { int d = at < (unsigned int)f->size ? f->data[at] : 0; at++; v += flag & 32 ? d : -d; }
            else if (!(flag & 32)) { v += lg__ts16(f, at); at += 2; }
            xy[2 * i + 1] = (float)v;
        }
        for (i = 0; i < points; i++) {  /* through the transform of a composite glyph */
            float x = xy[2 * i], y = xy[2 * i + 1];
            xy[2 * i] = m[0] * x + m[2] * y + m[4];
            xy[2 * i + 1] = m[1] * x + m[3] * y + m[5];
        }
        for (c = 0; c < contours; c++) {
            int e = (int)lg__t16(f, ends + 2 * (unsigned int)c), n = e - s0 + 1, first = -1, j, pend = 0;
            float px = 0, py = 0, sx, sy;
            if (n <= 0 || e >= points) break;
            for (j = 0; j < n; j++) if (fl[s0 + j] & 1) { first = j; break; }
            /* start on a point that is on the curve; when there is none, half-way between the last and the first */
            if (first >= 0) { sx = xy[2 * (s0 + first)]; sy = xy[2 * (s0 + first) + 1]; }
            else { sx = (xy[2 * s0] + xy[2 * e]) / 2; sy = (xy[2 * s0 + 1] + xy[2 * e + 1]) / 2; }
            lg__path_move(p, sx, sy);
            for (j = first >= 0 ? 1 : 0; j <= (first >= 0 ? n : n - 1); j++) {
                int i2 = s0 + (first >= 0 ? (first + j) % n : j);
                float x = xy[2 * i2], y = xy[2 * i2 + 1];
                if (fl[i2] & 1) {
                    if (pend) lg__path_quad(p, px, py, x, y); else lg__path_line(p, x, y);
                    pend = 0;
                } else {
                    if (pend) lg__path_quad(p, px, py, (px + x) / 2, (py + y) / 2);     /* two off points: one on point is between them */
                    px = x; py = y; pend = 1;
                }
            }
            if (pend) lg__path_quad(p, px, py, sx, sy);
            lg__path_close(p);
            s0 = e + 1;
        }
        LOGUIA_FREE(fl); LOGUIA_FREE(xy);
    } else {                            /* made of other glyphs, each moved, maybe turned or scaled */
        unsigned int at = g + 10, flags;
        do {
            float t[4] = { 1, 0, 0, 1 }, dx, dy, mm[6];
            int child;
            flags = lg__t16(f, at); child = (int)lg__t16(f, at + 2); at += 4;
            if (flags & 1) { dx = (float)lg__ts16(f, at); dy = (float)lg__ts16(f, at + 2); at += 4; }
            else { dx = (float)(signed char)(at < (unsigned int)f->size ? f->data[at] : 0); dy = (float)(signed char)(at + 1 < (unsigned int)f->size ? f->data[at + 1] : 0); at += 2; }
            if (!(flags & 2)) dx = dy = 0;      /* matched points: rare, left where they are */
            if (flags & 8) { t[0] = t[3] = (float)lg__ts16(f, at) / 16384; at += 2; }
            else if (flags & 0x40) { t[0] = (float)lg__ts16(f, at) / 16384; t[3] = (float)lg__ts16(f, at + 2) / 16384; at += 4; }
            else if (flags & 0x80) { t[0] = (float)lg__ts16(f, at) / 16384; t[1] = (float)lg__ts16(f, at + 2) / 16384; t[2] = (float)lg__ts16(f, at + 4) / 16384; t[3] = (float)lg__ts16(f, at + 6) / 16384; at += 8; }
            mm[0] = m[0] * t[0] + m[2] * t[1]; mm[1] = m[1] * t[0] + m[3] * t[1];
            mm[2] = m[0] * t[2] + m[2] * t[3]; mm[3] = m[1] * t[2] + m[3] * t[3];
            mm[4] = m[0] * dx + m[2] * dy + m[4]; mm[5] = m[1] * dx + m[3] * dy + m[5];
            lg__glyf_outline(f, child, p, mm, depth + 1);
        } while ((flags & 0x20) && at < (unsigned int)f->size);
    }
}

/* --- CFF and CFF2 outlines (OpenType .otf): little programs that draw lines and cubic curves */
static lg__rd lg__cff_index(lg__rd *r, int ver) {      /* an INDEX at r's place; r moves past it */
    int start = r->at, count = (int)lg__rdn(r, ver == 2 ? 4 : 2), size, last;
    if (count <= 0) return lg__rd_part(r, start, r->at - start);
    size = lg__rd8(r);
    if (size < 1 || size > 4 || count > r->n / size) { r->at = r->n; return lg__rd_make(r->p, 0); }
    r->at += size * count;
    last = (int)lg__rdn(r, size);
    r->at += last - 1;
    return lg__rd_part(r, start, r->at - start);
}
static int lg__cff_count(lg__rd idx, int ver) { idx.at = 0; return (int)lg__rdn(&idx, ver == 2 ? 4 : 2); }
static lg__rd lg__cff_get(lg__rd idx, int ver, int i) {
    int cs = ver == 2 ? 4 : 2, count, size, a, b;
    idx.at = 0;
    count = (int)lg__rdn(&idx, cs); size = lg__rd8(&idx);
    if (i < 0 || i >= count || size < 1 || size > 4 || count >= idx.n / size) return lg__rd_make(idx.p, 0);
    idx.at = cs + 1 + i * size;
    a = (int)lg__rdn(&idx, size); b = (int)lg__rdn(&idx, size);
    return lg__rd_part(&idx, cs + (count + 1) * size + a, b - a);
}
static lg__rd lg__cff_index_at(lg__rd table, int at, int ver) {
    lg__rd r = table;
    if (at <= 0 || at >= table.n) return lg__rd_make(table.p, 0);
    r.at = at;
    return lg__cff_index(&r, ver);
}
/* the numbers in front of the key in a DICT; returns how many there were */
static int lg__dict(lg__rd d, int key, int max, int *out) {
    d.at = 0;
    while (d.at < d.n) {
        int n = 0, op;
        while (d.at < d.n && d.p[d.at] >= 28 && d.p[d.at] != 31 && d.p[d.at] != 255) {
            int b0 = lg__rd8(&d), v = 0;
            if (b0 == 30) {             /* a real number: skipped, Loguia needs none */
                while (d.at < d.n) { int b = lg__rd8(&d); if ((b & 15) == 15 || (b >> 4) == 15) break; }
            } else if (b0 == 28) v = (int)(short)lg__rdn(&d, 2);
            else if (b0 == 29) v = (int)lg__rdn(&d, 4);
            else if (b0 < 247) v = b0 - 139;
            else if (b0 < 251) v = (b0 - 247) * 256 + lg__rd8(&d) + 108;
            else v = -(b0 - 251) * 256 - lg__rd8(&d) - 108;
            if (n < max) out[n] = v;
            n++;
        }
        if (d.at >= d.n) break;
        op = lg__rd8(&d);
        if (op == 12) op = 0x100 | lg__rd8(&d);
        if (op == key) return n;
    }
    return 0;
}
static int lg__cff_bias(int count) { return count < 1240 ? 107 : count < 33900 ? 1131 : 32768; }
/* how many numbers each blended value carries in a CFF2 font, for the variation data number vs */
static int lg__cff_regions(const lg__tt *f, int vs) {
    lg__rd v = f->vstore;
    int count, at;
    v.at = 2 + 6;                       /* the length, the format and the region list come first */
    count = (int)lg__rdn(&v, 2);
    if (vs < 0 || vs >= count) return 0;
    v.at = 2 + 8 + 4 * vs;
    at = (int)lg__rdn(&v, 4);
    v.at = 2 + at + 4;
    return (int)lg__rdn(&v, 2);
}
/* a CID-keyed or CFF2 font keeps its subroutines per group of glyphs: the group of glyph gid */
static int lg__cff_fd(const lg__tt *f, int gid) {
    lg__rd r = f->fdselect;
    int format, n, i;
    if (!r.n) return 0;
    format = lg__rd8(&r);
    if (format == 0) { r.at = 1 + gid; return lg__rd8(&r); }
    if (format == 3 || format == 4) {
        int w = format == 3 ? 2 : 4, first, fd, next;
        n = (int)lg__rdn(&r, w);
        first = (int)lg__rdn(&r, w);
        for (i = 0; i < n; i++) {
            fd = (int)lg__rdn(&r, format == 3 ? 1 : 2);
            next = (int)lg__rdn(&r, w);
            if (gid >= first && gid < next) return fd;
            first = next;
        }
    }
    return 0;
}
static void lg__cff_curve(lg__path *p, float *x, float *y, float d1, float d2, float d3, float d4, float d5, float d6) {
    float ax = *x + d1, ay = *y + d2, bx = ax + d3, by = ay + d4;
    *x = bx + d5; *y = by + d6;
    lg__path_cubic(p, ax, ay, bx, by, *x, *y);
}
static void lg__cff_line(lg__path *p, float *x, float *y, float dx, float dy) { *x += dx; *y += dy; lg__path_line(p, *x, *y); }

static int lg__cff_outline(const lg__tt *f, int gid, lg__path *p) {
    lg__rd b = lg__cff_get(f->charstrings, f->cff, gid), subrs = f->subrs, stack[10];
    float s[513], x = 0, y = 0;
    int sp = 0, depth = 0, header = 1, maskbits = 0, vs = 0, i, clear;
    if (f->fdarray.n) {                 /* the subroutines of this glyph's group */
        lg__rd fd = lg__cff_get(f->fdarray, f->cff, lg__cff_fd(f, gid));
        int pv[2] = { 0, 0 }, so = 0, vv = 0;
        if (lg__dict(fd, 18, 2, pv) >= 2) {
            lg__rd priv = lg__rd_part(&f->cfftab, pv[1], pv[0]);
            if (lg__dict(priv, 19, 1, &so) >= 1) subrs = lg__cff_index_at(f->cfftab, pv[1] + so, f->cff);
            else subrs = lg__rd_make(priv.p, 0);
            if (lg__dict(priv, 22, 1, &vv) >= 1) vs = vv;
        }
    }
    if (!b.n) return 0;
    for (;;) {
        int b0;
        if (b.at >= b.n) {              /* the end of a subroutine (CFF2 has no return) or of the glyph */
            if (depth > 0) { b = stack[--depth]; continue; }
            break;
        }
        b0 = lg__rd8(&b);
        i = 0; clear = 1;
        switch (b0) {
        case 19: case 20:               /* hintmask, cntrmask: hints, skipped */
            if (header) maskbits += sp / 2;
            header = 0;
            b.at += (maskbits + 7) / 8;
            break;
        case 1: case 3: case 18: case 23: maskbits += sp / 2; break;       /* stems: only counted */
        case 21: if (sp < 2) return 0; header = 0; lg__path_close(p); x += s[sp - 2]; y += s[sp - 1]; lg__path_move(p, x, y); break;
        case 4: if (sp < 1) return 0; header = 0; lg__path_close(p); y += s[sp - 1]; lg__path_move(p, x, y); break;
        case 22: if (sp < 1) return 0; header = 0; lg__path_close(p); x += s[sp - 1]; lg__path_move(p, x, y); break;
        case 5: for (; i + 1 < sp; i += 2) lg__cff_line(p, &x, &y, s[i], s[i + 1]); break;
        case 6: case 7: {               /* hlineto, vlineto: the lines take turns */
            int h = b0 == 6;
            for (; i < sp; i++, h = !h) lg__cff_line(p, &x, &y, h ? s[i] : 0, h ? 0 : s[i]);
            break;
        }
        case 30: case 31: {             /* vhcurveto, hvcurveto */
            int h = b0 == 31;
            for (; i + 3 < sp; i += 4, h = !h) {
                float last = sp - i == 5 ? s[i + 4] : 0;
                if (h) lg__cff_curve(p, &x, &y, s[i], 0, s[i + 1], s[i + 2], last, s[i + 3]);
                else lg__cff_curve(p, &x, &y, 0, s[i], s[i + 1], s[i + 2], s[i + 3], last);
            }
            break;
        }
        case 8: for (; i + 5 < sp; i += 6) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]); break;
        case 24:                        /* rcurveline */
            for (; i + 5 < sp - 2; i += 6) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]);
            if (i + 1 < sp) lg__cff_line(p, &x, &y, s[i], s[i + 1]);
            break;
        case 25:                        /* rlinecurve */
            for (; i + 1 < sp - 6; i += 2) lg__cff_line(p, &x, &y, s[i], s[i + 1]);
            if (i + 5 < sp) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]);
            break;
        case 26: case 27: {             /* vvcurveto, hhcurveto */
            float first = 0;
            if (sp & 1) first = s[i++];
            for (; i + 3 < sp; i += 4, first = 0) {
                if (b0 == 27) lg__cff_curve(p, &x, &y, s[i], first, s[i + 1], s[i + 2], s[i + 3], 0);
                else lg__cff_curve(p, &x, &y, first, s[i], s[i + 1], s[i + 2], 0, s[i + 3]);
            }
            break;
        }
        case 10: case 29: {             /* callsubr, callgsubr */
            lg__rd list = b0 == 10 ? subrs : f->gsubrs;
            int v;
            if (sp < 1 || depth >= 10) return 0;
            v = (int)s[--sp] + lg__cff_bias(lg__cff_count(list, f->cff));
            stack[depth++] = b;
            b = lg__cff_get(list, f->cff, v);
            if (!b.n) return 0;
            clear = 0;
            break;
        }
        case 11: if (depth <= 0) return 0; b = stack[--depth]; clear = 0; break;    /* return */
        case 14: lg__path_close(p); return 1;                                       /* endchar */
        case 15: if (sp >= 1) vs = (int)s[sp - 1]; break;                          /* vsindex (CFF2) */
        case 16: {                      /* blend (CFF2): the default values stay, the changes for other weights go */
            int n, k = lg__cff_regions(f, vs), base;
            if (sp < 1) return 0;
            n = (int)s[sp - 1];
            base = sp - 1 - n * (k + 1);
            if (n < 0 || base < 0) return 0;
            sp = base + n;
            clear = 0;
            break;
        }
        case 12: {                      /* the flex curves */
            int b1 = lg__rd8(&b);
            float dx, dy, d6;
            if (b1 == 35 && sp >= 13) {
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], s[5]);
                lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], s[10], s[11]);
            } else if (b1 == 34 && sp >= 7) {
                lg__cff_curve(p, &x, &y, s[0], 0, s[1], s[2], s[3], 0);
                lg__cff_curve(p, &x, &y, s[4], 0, s[5], -s[2], s[6], 0);
            } else if (b1 == 36 && sp >= 9) {
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], 0);
                lg__cff_curve(p, &x, &y, s[5], 0, s[6], s[7], s[8], -(s[1] + s[3] + s[7]));
            } else if (b1 == 37 && sp >= 11) {
                dx = s[0] + s[2] + s[4] + s[6] + s[8]; dy = s[1] + s[3] + s[5] + s[7] + s[9]; d6 = s[10];
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], s[5]);
                if (lg__absf(dx) > lg__absf(dy)) lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], d6, -dy);
                else lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], -dx, d6);
            } else return 0;
            break;
        }
        default: {                      /* a number */
            float v;
            if (b0 == 28) v = (float)(short)lg__rdn(&b, 2);
            else if (b0 == 255) v = (float)(int)lg__rdn(&b, 4) / 65536.0f;
            else if (b0 >= 32 && b0 <= 246) v = (float)(b0 - 139);
            else if (b0 >= 247 && b0 <= 250) v = (float)((b0 - 247) * 256 + lg__rd8(&b) + 108);
            else if (b0 >= 251 && b0 <= 254) v = (float)(-(b0 - 251) * 256 - lg__rd8(&b) - 108);
            else return 0;
            if (sp >= 513) return 0;
            s[sp++] = v;
            clear = 0;
        }
        }
        if (clear) sp = 0;
    }
    lg__path_close(p);
    return 1;
}

/* --- the rasteriser: how much of every pixel the edges cover, added up along each row */
static void lg__raster_line(float *a, int stride, int h, float x0, float y0, float x1, float y1) {
    float dir = 1, dxdy, x, lim = (float)(stride - 2);
    int y, yend;
    if (y0 == y1) return;
    if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1; }
    dxdy = (x1 - x0) / (y1 - y0);
    x = x0;
    if (y0 < 0) { x -= y0 * dxdy; y0 = 0; }
    yend = (int)-lg__floor(-y1);
    if (yend > h) yend = h;
    for (y = (int)lg__floor(y0); y < yend; y++) {
        float *row = a + y * stride;
        float dy = lg__min((float)(y + 1), y1) - lg__max((float)y, y0), xn = x + dxdy * dy, d = dy * dir;
        float xa = lg__clamp(lg__min(x, xn), 0, lim), xb = lg__clamp(lg__max(x, xn), 0, lim), xaf = lg__floor(xa), xbc = -lg__floor(-xb);
        int xai = (int)xaf, xbi = (int)xbc;
        if (xbi <= xai + 1) {
            float mid = 0.5f * (xa + xb) - xaf;
            row[xai] += d - d * mid;
            row[xai + 1] += d * mid;
        } else {
            float sl = 1 / (xb - xa), f0 = xa - xaf, a0 = 0.5f * sl * (1 - f0) * (1 - f0), f1 = xb - xbc + 1, am = 0.5f * sl * f1 * f1;
            row[xai] += d * a0;
            if (xbi == xai + 2) row[xai + 1] += d * (1 - a0 - am);
            else {
                float a1 = sl * (1.5f - f0);
                int xi;
                row[xai + 1] += d * (a1 - a0);
                for (xi = xai + 2; xi < xbi - 1; xi++) row[xi] += d * sl;
                row[xbi - 1] += d * (1 - (a1 + (float)(xbi - xai - 3) * sl) - am);
            }
            row[xbi] += d * am;
        }
        x = xn;
    }
}

static void lg__tt_sync(lg__tt *f) {
    f->font.pixels = f->pixels_own; f->font.glyphs = f->glyphs; f->font.glyph_count = f->count;
    f->font.version++;
    if (lg__c.font.source == f) lg__c.font = f->font;
}
#ifndef LOGUIA_NO_DEFAULT_FONT
/* the built-in characters, with room below them for those of faces and fallbacks */
static void lg__tt_builtin(lg__tt *f, int big) {
    const char *const *rle = lg__font_rle;
    const lg_glyph *glyphs = lg__glyphs;
    int w = LG__ATLAS_W, h = LG__ATLAS_H, n = LG__FONT_GLYPHS, i;
    float line = LG__FONT_LINE, scale = 1;
    unsigned char *pixels;
    lg_glyph *own;
#ifdef LG__FONT2_GLYPHS
    if (big) { rle = lg__font2_rle; glyphs = lg__glyphs2; w = LG__ATLAS2_W; h = LG__ATLAS2_H; n = LG__FONT2_GLYPHS; line = LG__FONT2_LINE; scale = 2; }
#endif
    (void)big;
    pixels = lg__unpack_font(rle, w * h);
    own = (lg_glyph *)LOGUIA_MALLOC((size_t)n * sizeof *own);
    if (!pixels || !own) { LOGUIA_FREE(pixels); LOGUIA_FREE(own); return; }
    memcpy(own, glyphs, (size_t)n * sizeof *own);
    LOGUIA_FREE(f->pixels_own); LOGUIA_FREE(f->glyphs);
    f->pixels_own = pixels; f->glyphs = own; f->count = f->cap = n; f->full = 0;
    f->font.width = w; f->font.height = h;
    f->font.line_height = line; f->font.scale = scale;
    f->top = 0;
    for (i = 0; i < n; i++) if (own[i].cp == 'H') f->top = (float)(own[i].yo + own[i].h);     /* the baseline */
    f->pen_x = 0; f->pen_y = h; f->row_h = 0;
    lg__tt_sync(f);
}
#endif
/* starts the picture again: for another screen scale, or when it is full */
static void lg__tt_reset(lg__tt *f, float scale) {
    float lh;
    if (scale <= 0) scale = 1;
    f->scale = scale;
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (f->builtin) { lg__tt_builtin(f, scale >= 1.25f); return; }
#endif
    f->k = f->pixels * scale / (float)f->units;
    lh = (float)(f->ascent - f->descent + f->gap) * f->k;
    f->font.line_height = lg__floor(lh + 0.5f);
    f->top = lg__floor((float)f->ascent * f->k + (float)f->gap * f->k / 2 + 0.5f);
    f->font.scale = scale;
    if (!f->pixels_own) {
        f->font.width = f->pixels * scale > 40 ? 1024 : 512;
        f->font.height = 256;
        f->pixels_own = (unsigned char *)LOGUIA_MALLOC((size_t)f->font.width * (size_t)f->font.height);
    }
    memset(f->pixels_own, 0, (size_t)f->font.width * (size_t)f->font.height);
    f->pixels_own[0] = f->pixels_own[1] = f->pixels_own[f->font.width] = f->pixels_own[f->font.width + 1] = 255;    /* the solid corner */
    f->count = 0; f->full = 0;
    f->pen_x = 4; f->pen_y = 0; f->row_h = 4;
    lg__tt_sync(f);
}
/* a taller picture. What this frame has drawn already points into the picture by fractions of
   its height: those are corrected, so nothing moves. */
static int lg__tt_grow(lg__tt *f) {
    lg__ctx *c = &lg__c;
    int old = f->font.height, i;
    unsigned int k;
    if (old >= 4096) return 0;
    f->pixels_own = (unsigned char *)LOGUIA_REALLOC(f->pixels_own, (size_t)f->font.width * (size_t)old * 2);
    memset(f->pixels_own + (size_t)f->font.width * (size_t)old, 0, (size_t)f->font.width * (size_t)old);
    f->font.height = old * 2;
    if (c->font.source == f)
        for (i = 0; i < c->ncmd; i++) {
            unsigned int lo = 0xFFFFFFFFu, hi = 0;
            if (c->cmds[i].texture) continue;
            for (k = 0; k < c->cmds[i].index_count; k++) {
                unsigned int v = c->idx[c->cmds[i].first_index + k];
                if (v < lo) lo = v;
                if (v > hi) hi = v;
            }
            for (k = lo; k <= hi && lo <= hi; k++) c->v[k].v *= 0.5f;
        }
    return 1;
}
/* A character drawn at another size than the font's (style.font_scale) is kept as its own glyph:
   its key is the character with the size above it, in eighths (LG__ZOOM_SHIFT). */
#define LG__ZOOM_SHIFT 21
#define LG__GLYPH_ID (1u << 30)
/* the face, 0 to 7, in the key bits left over: 28, 29 and 31 */
#define LG__FACE_BITS(face) ((((unsigned int)(face) & 3u) << 28) | (((unsigned int)(face) >> 2) << 31))
static const lg_glyph *lg__tt_add(lg__tt *f, unsigned int key) {
    lg__path p;
    lg_glyph g;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    const lg__tt *src = f;
    unsigned int cp = key & ((1u << LG__ZOOM_SHIFT) - 1), eighths = (key >> LG__ZOOM_SHIFT) & 127u;
    float zoom = eighths ? (float)eighths / 8 : 1;
    int gid = 0, i, w = 0, h = 0, lo = 0, hi = f->count, guard = 0;
    if (key & LG__GLYPH_ID) {
        if (f->builtin) return 0;
        if (cp >= (unsigned int)f->glyphs_total) return 0;
        gid = (int)cp;
    } else {
        int face = (int)(((key >> 28) & 3u) | ((key >> 31) << 2));
        if (face && f->faces[face - 1] && (gid = lg__tt_gid(f->faces[face - 1], cp)) != 0) src = f->faces[face - 1];
        else for (; src && guard < 16; src = src->next, guard++) if (!src->builtin && (gid = lg__tt_gid(src, cp)) != 0) break;
        if (!gid || !src) return 0;
    }
    if (f->full) return 0;
    memset(&p, 0, sizeof p);
    memset(&g, 0, sizeof g);
    p.k = f->pixels * f->font.scale * zoom / (float)src->units;
    if (src->cff) lg__cff_outline(src, gid, &p);
    else { static const float id[6] = { 1, 0, 0, 1, 0, 0 }; lg__glyf_outline(src, gid, &p, id, 0); }
    for (i = 0; i < p.n; i++) {
        x0 = lg__min(x0, lg__min(p.seg[4 * i], p.seg[4 * i + 2])); x1 = lg__max(x1, lg__max(p.seg[4 * i], p.seg[4 * i + 2]));
        y0 = lg__min(y0, lg__min(p.seg[4 * i + 1], p.seg[4 * i + 3])); y1 = lg__max(y1, lg__max(p.seg[4 * i + 1], p.seg[4 * i + 3]));
    }
    g.cp = key;
    g.adv = (unsigned short)lg__floor((float)lg__t16(src, src->hmtx + 4 * (unsigned int)(gid < src->hmetrics ? gid : src->hmetrics - 1)) * p.k + 0.5f);
    if (p.n) {
        x0 = lg__floor(x0); y0 = lg__floor(y0);
        w = (int)-lg__floor(-x1) - (int)x0; h = (int)-lg__floor(-y1) - (int)y0;
        if (w + 2 > f->font.width || h > 1000) w = h = 0;
    }
    if (w > 0 && h > 0) {
        int stride = w + 2, y, x;
        float *a;
        if (f->pen_x + w + 2 > f->font.width) { f->pen_x = 0; f->pen_y += f->row_h; f->row_h = 0; }    /* a new shelf */
        while (f->pen_y + h + 2 > f->font.height)
            if (!lg__tt_grow(f)) { f->full = 1; LOGUIA_FREE(p.seg); return 0; }      /* starts again next frame */
        if (stride * h > f->acc_cap) { f->acc_cap = stride * h; f->acc = (float *)LOGUIA_REALLOC(f->acc, (size_t)f->acc_cap * sizeof(float)); }
        a = f->acc;
        memset(a, 0, (size_t)(stride * h) * sizeof(float));
        for (i = 0; i < p.n; i++)
            lg__raster_line(a, stride, h, p.seg[4 * i] - x0, p.seg[4 * i + 1] - y0, p.seg[4 * i + 2] - x0, p.seg[4 * i + 3] - y0);
        for (y = 0; y < h; y++) {
            float sum = 0;
            unsigned char *out = f->pixels_own + (size_t)(f->pen_y + 1 + y) * (size_t)f->font.width + (size_t)(f->pen_x + 1);
            for (x = 0; x < w; x++) {
                float v;
                sum += a[y * stride + x];
                v = lg__absf(sum);
                out[x] = (unsigned char)(v >= 1 ? 255 : v * 255 + 0.5f);
            }
        }
        g.x = (unsigned short)(f->pen_x + 1); g.y = (unsigned short)(f->pen_y + 1);
        g.w = (unsigned short)w; g.h = (unsigned short)h;
        g.xo = (short)x0; g.yo = (short)(y0 + lg__floor(f->top * zoom + 0.5f));
        f->pen_x += w + 2;
        if (h + 2 > f->row_h) f->row_h = h + 2;
    }
    LOGUIA_FREE(p.seg);
    while (lo < hi) { int mid = (lo + hi) / 2; if (f->glyphs[mid].cp < key) lo = mid + 1; else hi = mid; }
    if (f->count == f->cap) { f->cap = f->cap * 2 + 128; f->glyphs = (lg_glyph *)LOGUIA_REALLOC(f->glyphs, (size_t)f->cap * sizeof *f->glyphs); }
    memmove(f->glyphs + lo + 1, f->glyphs + lo, (size_t)(f->count - lo) * sizeof *f->glyphs);
    f->glyphs[lo] = g;
    f->count++;
    lg__tt_sync(f);
    return &f->glyphs[lo];
}

LGDEF lg_font *lg_font_load(const void *data, int size, float pixels) {
    const unsigned char *d = (const unsigned char *)data;
    unsigned int font = 0, head, hhea, maxp, cmap, n, i, len, best = 0, cff, len2;
    int best_rank = 0;
    lg__tt *f;
    if (!d || size < 12 || !(pixels > 0)) return 0;
    f = (lg__tt *)LOGUIA_MALLOC(sizeof *f);
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->data = d; f->size = size;
    if (memcmp(d, "ttcf", 4) == 0) font = lg__t32(f, 12);       /* a collection: its first font */
    head = lg__tt_table(f, font, "head", 0); hhea = lg__tt_table(f, font, "hhea", 0);
    maxp = lg__tt_table(f, font, "maxp", 0); cmap = lg__tt_table(f, font, "cmap", 0);
    f->hmtx = lg__tt_table(f, font, "hmtx", 0);
    f->units = (int)lg__t16(f, head + 18); f->loca_long = lg__ts16(f, head + 50) != 0;
    f->glyphs_total = (int)lg__t16(f, maxp + 4); f->hmetrics = (int)lg__t16(f, hhea + 34);
    f->ascent = lg__ts16(f, hhea + 4); f->descent = lg__ts16(f, hhea + 6); f->gap = lg__ts16(f, hhea + 8);
    n = lg__t16(f, cmap + 2);
    for (i = 0; i < n; i++) {           /* the best map from characters to glyphs: all of Unicode first */
        unsigned int pl = lg__t16(f, cmap + 4 + 8 * i), enc = lg__t16(f, cmap + 6 + 8 * i), at = cmap + lg__t32(f, cmap + 8 + 8 * i);
        int format = (int)lg__t16(f, at), rank = 0;
        if (format == 12 && (pl == 0 || (pl == 3 && enc == 10))) rank = 2;
        else if (format == 4 && (pl == 0 || (pl == 3 && (enc == 1 || enc == 0)))) rank = 1;
        if (rank > best_rank) { best_rank = rank; best = at; f->cmap_format = format; }
    }
    f->cmap = best;
    f->glyf = lg__tt_table(f, font, "glyf", 0); f->loca = lg__tt_table(f, font, "loca", 0);
    if ((cff = lg__tt_table(f, font, "CFF ", &len)) != 0) {
        lg__rd r = lg__rd_make(d + cff, (int)len), top;
        int v[2] = { 0, 0 };
        f->cff = 1;
        f->cfftab = r;
        r.at = r.n > 2 ? r.p[2] : 0;
        lg__cff_index(&r, 1);                                   /* the names */
        top = lg__cff_get(lg__cff_index(&r, 1), 1, 0);          /* the top DICT */
        lg__cff_index(&r, 1);                                   /* the strings */
        f->gsubrs = lg__cff_index(&r, 1);
        if (lg__dict(top, 17, 1, v)) f->charstrings = lg__cff_index_at(f->cfftab, v[0], 1);
        if (lg__dict(top, 0x124, 1, v)) f->fdarray = lg__cff_index_at(f->cfftab, v[0], 1);
        if (lg__dict(top, 0x125, 1, v)) f->fdselect = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
        if (lg__dict(top, 18, 2, v) >= 2) {
            lg__rd priv = lg__rd_part(&f->cfftab, v[1], v[0]);
            int so = 0;
            if (lg__dict(priv, 19, 1, &so)) f->subrs = lg__cff_index_at(f->cfftab, v[1] + so, 1);
        }
    } else if ((cff = lg__tt_table(f, font, "CFF2", &len2)) != 0) {
        lg__rd r = lg__rd_make(d + cff, (int)len2), top;
        int v[2] = { 0, 0 }, hdr = r.n > 4 ? r.p[2] : 0, tl = r.n > 4 ? r.p[3] << 8 | r.p[4] : 0;
        f->cff = 2;
        f->cfftab = r;
        top = lg__rd_part(&r, hdr, tl);
        r.at = hdr + tl;
        f->gsubrs = lg__cff_index(&r, 2);
        if (lg__dict(top, 17, 1, v)) f->charstrings = lg__cff_index_at(f->cfftab, v[0], 2);
        if (lg__dict(top, 0x124, 1, v)) f->fdarray = lg__cff_index_at(f->cfftab, v[0], 2);
        if (lg__dict(top, 0x125, 1, v)) f->fdselect = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
        if (lg__dict(top, 24, 1, v)) f->vstore = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
    }
    if (!head || !hhea || !f->hmtx || !f->cmap || f->units <= 0 || f->hmetrics <= 0 ||
        (f->cff ? !f->charstrings.n : (!f->glyf || !f->loca))) { LOGUIA_FREE(f); return 0; }
    f->pixels = lg__clamp(pixels, 4, 256);
    f->font.source = f;
    lg__tt_reset(f, lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1);
    return &f->font;
}
#ifndef LOGUIA_NO_STDIO
LGDEF lg_font *lg_font_load_file(const char *path, float pixels) {
    FILE *fp = fopen(path, "rb");
    long n;
    unsigned char *d;
    lg_font *font = 0;
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END); n = ftell(fp); fseek(fp, 0, SEEK_SET);
    d = n > 0 && n < 0x7FFFFFFF ? (unsigned char *)LOGUIA_MALLOC((size_t)n) : 0;
    if (d && fread(d, 1, (size_t)n, fp) == (size_t)n) font = lg_font_load(d, (int)n, pixels);
    fclose(fp);
    if (font) ((lg__tt *)font->source)->own_data = d;
    else LOGUIA_FREE(d);
    return font;
}
#endif
LGDEF void lg_font_fallback(lg_font *font, lg_font *other) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    if (!f || (other && other->source == f)) return;
    f->next = other ? (lg__tt *)other->source : 0;
    lg__tt_reset(f, f->scale);          /* characters drawn before may come out differently now */
}
LGDEF int lg_font_family(lg_font *font, const char *name, lg_font *face) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    int i, at = -1;
    if (!f || !name || !*name || strlen(name) >= sizeof f->face_names[0] || (face && (!face->source || face->source == f))) return 0;
    for (i = 0; i < 7; i++) if (!strcmp(f->face_names[i], name)) at = i;
    for (i = 0; i < 7 && at < 0; i++) if (!f->face_names[i][0]) at = i;
    if (at < 0) return 0;
    f->faces[at] = face ? (lg__tt *)face->source : 0;
    strcpy(f->face_names[at], face ? name : "");
    lg__tt_reset(f, f->scale);
    return 1;
}
/* the number lg_style.font_face takes for a name, 0 when the current font has no such face */
static int lg__font_face(const char *name) {
    lg__tt *f = (lg__tt *)lg__c.font.source;
    int i;
    for (i = 0; f && i < 7; i++) if (f->faces[i] && !strcmp(f->face_names[i], name)) return i + 1;
    return 0;
}
/* the size of the current font's letters, what `font-size: 15px` is compared with */
static float lg__font_em(void) { return lg__c.font.source ? ((lg__tt *)lg__c.font.source)->pixels : 15; }
LGDEF lg_font *lg_font_builtin(void) {
#ifndef LOGUIA_NO_DEFAULT_FONT
    lg__tt *f = (lg__tt *)LOGUIA_MALLOC(sizeof *f);
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->builtin = 1; f->units = 1; f->pixels = 15;
    f->font.source = f;
    lg__tt_reset(f, lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1);
    if (f->pixels_own) return &f->font;
    LOGUIA_FREE(f);
#endif
    return 0;
}
LGDEF void lg_font_free(lg_font *font) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    lg_context *ctx, *previous = lg__current;
    if (!f) return;
    for (ctx = &lg__default_context; ctx; ctx = ctx->next) {
        if (ctx->state.font.source != f) continue;
        lg__current = ctx;
#ifndef LOGUIA_NO_DEFAULT_FONT
        lg__default_font(lg__c.pixel_scale >= 1.25f);
#else
        memset(&lg__c.font, 0, sizeof lg__c.font);
#endif
    }
    lg__current = previous;
#ifdef LOGUIA_SHAPING
    if (f->shaper) hb_font_destroy(f->shaper);
#endif
    LOGUIA_FREE(f->pixels_own); LOGUIA_FREE(f->glyphs); LOGUIA_FREE(f->acc); LOGUIA_FREE(f->own_data);
    LOGUIA_FREE(f);
}

LGDEF void lg_set_font(const lg_font *font) {
    lg__c.font = *font;
    if (font->source && ((lg__tt *)font->source)->scale != (lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1))
        lg__tt_reset((lg__tt *)font->source, lg__c.pixel_scale);
}
LGDEF const lg_font *lg_get_font(void) { return &lg__c.font; }
LGDEF void lg_set_pixel_scale(float scale) {
    lg__ctx *c = &lg__c;
    c->pixel_scale = scale > 0 ? scale : 1;
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (c->font.pixels && (c->font.pixels == c->own_pixels || c->font.pixels == c->own_pixels2))
        lg__default_font(c->pixel_scale >= 1.25f);
#endif
    if (c->font.source && ((lg__tt *)c->font.source)->scale != c->pixel_scale) lg__tt_reset((lg__tt *)c->font.source, c->pixel_scale);
}
/* The size a loaded font draws its characters at, over its own: style.font_scale in eighths
   (1 to 31 times). The built-in font is a fixed picture, so 1 for it. */
/* The face to draw with now, 0 for the font itself. left: the LG_FONT_* that no face gives, so
   they have to be made from the letters. */
static int lg__face_now(int *left) {
    const lg__tt *f = (const lg__tt *)lg__c.font.source;
    int base = lg__c.style.font_face, style = lg__c.style.font_style & 3, i, k;
    if (!f || base < 1 || base > 7 || !f->faces[base - 1]) base = 0;
    if (left) *left = style;
    if (!f || !style) return base;
    for (k = style; k > 0; k--) {       /* both together, then italic, then bold */
        static const char *const words[4] = {"", "bold", "italic", "bold italic"};
        char name[64];
        size_t n = base ? strlen(f->face_names[base - 1]) : 0;
        if ((k & style) != k) continue;
        if (n) { memcpy(name, f->face_names[base - 1], n); name[n++] = ' '; }
        strcpy(name + n, words[k]);
        for (i = 0; i < 7; i++)
            if (f->faces[i] && !strcmp(f->face_names[i], name)) {
                if (left) *left = style & ~k;
                return i + 1;
            }
    }
    return base;
}
static unsigned int lg__zoom_eighths(void) {
    float z = lg__c.style.font_scale;
    if (!lg__c.font.source || (z > 0.99f && z < 1.01f)) return 0;
    if (((lg__tt *)lg__c.font.source)->builtin) {       /* its own characters can only be stretched */
        if (!lg__face_now(0)) return 0;
    }
    z = lg__floor(z * 8 + 0.5f);
    return z < 1 ? 1 : z > 127 ? 127 : (unsigned int)z;
}
/* font picture pixels to interface units */
static float lg__fs(void) {
    unsigned int z = lg__zoom_eighths();
    return lg__c.style.font_scale / (lg__c.font.scale > 0 ? lg__c.font.scale : 1) / (z ? (float)z / 8 : 1);
}

static const lg_glyph *lg__find_glyph(unsigned int cp) {
    int lo = 0, hi = lg__c.font.glyph_count - 1;
    if (!(cp & LG__GLYPH_ID)) cp |= LG__FACE_BITS(lg__face_now(0));
    cp |= lg__zoom_eighths() << LG__ZOOM_SHIFT;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        unsigned int m = lg__c.font.glyphs[mid].cp;
        if (m == cp) return &lg__c.font.glyphs[mid];
        if (m < cp) lo = mid + 1; else hi = mid - 1;
    }
    return lg__c.font.source ? lg__tt_add((lg__tt *)lg__c.font.source, cp) : 0;     /* a loaded font draws it now */
}
static const lg_glyph *lg__glyph(unsigned int cp) {
    const lg_glyph *g = lg__find_glyph(cp == '\t' ? ' ' : cp);
    return g ? g : lg__find_glyph('?');
}
/* how far a character moves the pen, in font pixels; a tab counts as four spaces */
static float lg__adv(const lg_glyph *g, unsigned int cp) { return g ? (float)g->adv * (cp == '\t' ? 4 : 1) : 0; }

/* reads one UTF-8 character, returns where the next one starts */
static const char *lg__utf8(const char *s, const char *end, unsigned int *cp) {
    unsigned int c = (unsigned char)*s++;
    int more = c < 0x80 ? 0 : c < 0xC0 ? -1 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : c < 0xF8 ? 3 : -1;
    if (more < 0) { *cp = 0xFFFD; return s; }
    if (more) c &= 0x3Fu >> more;
    while (more-- > 0) {
        if (s >= end || ((unsigned char)*s & 0xC0) != 0x80) { *cp = 0xFFFD; return s; }
        c = (c << 6) | ((unsigned char)*s++ & 0x3F);
    }
    *cp = c;
    return s;
}

/* writes one character as UTF-8, returns how many bytes */
static int lg__utf8_put(unsigned int cp, char *u) {
    int n = 0;
    if (cp < 0x80) u[n++] = (char)cp;
    else if (cp < 0x800) { u[n++] = (char)(0xC0 | (cp >> 6)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { u[n++] = (char)(0xE0 | (cp >> 12)); u[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    else { u[n++] = (char)(0xF0 | (cp >> 18)); u[n++] = (char)(0x80 | ((cp >> 12) & 0x3F)); u[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    return n;
}

static float lg__text_w(const char *s, const char *end) {
    float w = 0;
    unsigned int cp;
    while (s < end) {
        const lg_glyph *g;
        s = lg__utf8(s, end, &cp);
        if (lg__c.mask_cp) cp = lg__c.mask_cp;
        g = lg__glyph(cp);
        w += lg__adv(g, cp);
    }
    return w * lg__fs();
}
static float lg__line_h(void) {         /* the font's line height is at its own size */
    return lg__floor(lg__c.font.line_height * lg__c.style.font_scale / (lg__c.font.scale > 0 ? lg__c.font.scale : 1) + 0.5f);
}
LGDEF float lg_text_width(const char *text) { return lg__text_w(text, text + strlen(text)); }
LGDEF float lg_line_height(void) { return lg__line_h(); }
/* -------- src/core/draw.c */
/* ---------------------------------------------------------------- drawing */

static lg__rect lg__clip(void) {
    return lg__c.nclips ? lg__c.clips[lg__c.nclips - 1] : lg__r(0, 0, lg__c.w, lg__c.h);
}
/* the clip as drawing code sees it, before a node's movement is added */
static lg__rect lg__seen(void) {
    lg__rect c = lg__clip();
    return lg__r(c.x - lg__c.move_x, c.y - lg__c.move_y, c.w, c.h);
}
static void lg__push_clip(lg__rect r) {
    lg__rect c = lg__clip();
    r.x += lg__c.move_x; r.y += lg__c.move_y;
    float x0 = lg__max(r.x, c.x), y0 = lg__max(r.y, c.y);
    float x1 = lg__min(r.x + r.w, c.x + c.w), y1 = lg__min(r.y + r.h, c.y + c.h);
    LOGUIA_ASSERT(lg__c.nclips < LOGUIA_CLIP_STACK);
    lg__c.clips[lg__c.nclips++] = lg__r(x0, y0, lg__max(0, x1 - x0), lg__max(0, y1 - y0));
}
static void lg__pop_clip(void) { if (lg__c.nclips) lg__c.nclips--; }
LGDEF void lg_push_clip(float x, float y, float w, float h) { lg__push_clip(lg__r(x, y, w, h)); }
LGDEF void lg_pop_clip(void) { lg__pop_clip(); }
/* a clip rectangle that ignores the ones around it: popups and tooltips are not inside anything */
static void lg__push_clip_raw(lg__rect r) {
    LOGUIA_ASSERT(lg__c.nclips < LOGUIA_CLIP_STACK);
    lg__c.clips[lg__c.nclips++] = r;
}

/* makes room for nv vertices and ni indices in a command that matches the current state */
static lg_vertex *lg__prim(int nv, int ni, void *tex, unsigned int **idx, unsigned int *base) {
    lg__ctx *c = &lg__c;
    lg__rect cl = lg__clip();
    lg_cmd *cmd = c->ncmd ? &c->cmds[c->ncmd - 1] : 0;
    if (c->nv + nv > c->capv) {
        c->capv = (c->nv + nv) * 2 + 1024;
        c->v = (lg_vertex *)LOGUIA_REALLOC(c->v, (size_t)c->capv * sizeof *c->v);
    }
    if (c->ni + ni > c->capi) {
        c->capi = (c->ni + ni) * 2 + 2048;
        c->idx = (unsigned int *)LOGUIA_REALLOC(c->idx, (size_t)c->capi * sizeof *c->idx);
    }
    if (!cmd || cmd->texture != tex || c->cmd_layer[c->ncmd - 1] != c->layer || cmd->clip_x != cl.x ||
        cmd->clip_y != cl.y || cmd->clip_w != cl.w || cmd->clip_h != cl.h) {
        if (c->ncmd == c->capcmd) {
            c->capcmd = c->capcmd * 2 + 64;
            c->cmds = (lg_cmd *)LOGUIA_REALLOC(c->cmds, (size_t)c->capcmd * sizeof *c->cmds);
            c->cmd_layer = (int *)LOGUIA_REALLOC(c->cmd_layer, (size_t)c->capcmd * sizeof *c->cmd_layer);
        }
        cmd = &c->cmds[c->ncmd];
        cmd->clip_x = cl.x; cmd->clip_y = cl.y; cmd->clip_w = cl.w; cmd->clip_h = cl.h;
        cmd->texture = tex; cmd->first_index = (unsigned int)c->ni; cmd->index_count = 0;
        c->cmd_layer[c->ncmd++] = c->layer;
    }
    cmd->index_count += (unsigned int)ni;
    *idx = c->idx + c->ni;
    *base = (unsigned int)c->nv;
    c->ni += ni;
    c->nv += nv;
    return c->v + c->nv - nv;
}
/* Scales, then turns, everything drawn since there were first_vertex vertices and first_cmd
   commands, around the middle of it. Clips made inside `outer` follow, as upright boxes. */
static void lg__transform(int first_vertex, int first_cmd, lg__rect outer, float sx, float sy, float degrees) {
    lg__ctx *c = &lg__c;
    float x0, y0, x1, y1, mx, my, sn, cs;
    int i, k;
    if (first_vertex >= c->nv) return;
    x0 = x1 = c->v[first_vertex].x; y0 = y1 = c->v[first_vertex].y;
    for (i = first_vertex; i < c->nv; i++) {
        x0 = lg__min(x0, c->v[i].x); x1 = lg__max(x1, c->v[i].x);
        y0 = lg__min(y0, c->v[i].y); y1 = lg__max(y1, c->v[i].y);
    }
    mx = (x0 + x1) / 2; my = (y0 + y1) / 2;
    degrees -= 360 * lg__floor(degrees / 360);
    sn = lg__sin(degrees * LG__PI / 180); cs = lg__cos(degrees * LG__PI / 180);
    for (i = first_vertex; i < c->nv; i++) {
        float x = (c->v[i].x - mx) * sx, y = (c->v[i].y - my) * sy;
        c->v[i].x = mx + x * cs - y * sn; c->v[i].y = my + x * sn + y * cs;
    }
    for (i = first_cmd; i < c->ncmd; i++) {
        lg_cmd *m = &c->cmds[i];
        float ax = 0, ay = 0, bx = 0, by = 0;
        if (m->clip_x == outer.x && m->clip_y == outer.y && m->clip_w == outer.w && m->clip_h == outer.h) continue;
        if (m->clip_x < outer.x || m->clip_y < outer.y || m->clip_x + m->clip_w > outer.x + outer.w ||
            m->clip_y + m->clip_h > outer.y + outer.h) continue;       /* a popup: not inside anything */
        for (k = 0; k < 4; k++) {
            float x = (m->clip_x + (k & 1 ? m->clip_w : 0) - mx) * sx, y = (m->clip_y + (k & 2 ? m->clip_h : 0) - my) * sy;
            float px = mx + x * cs - y * sn, py = my + x * sn + y * cs;
            if (!k || px < ax) ax = px;
            if (!k || px > bx) bx = px;
            if (!k || py < ay) ay = py;
            if (!k || py > by) by = py;
        }
        ax = lg__max(ax, outer.x); ay = lg__max(ay, outer.y);
        m->clip_w = lg__max(0, lg__min(bx, outer.x + outer.w) - ax);
        m->clip_h = lg__max(0, lg__min(by, outer.y + outer.h) - ay);
        m->clip_x = ax; m->clip_y = ay;
    }
}
static void lg__vert(lg_vertex *v, float x, float y, float u, float w, unsigned int col) {
    v->x = x + lg__c.move_x; v->y = y + lg__c.move_y; v->u = u; v->v = w;
    v->r = (unsigned char)(col >> 24); v->g = (unsigned char)(col >> 16);
    v->b = (unsigned char)(col >> 8);  v->a = (unsigned char)col;
    if (lg__c.fade > 0) v->a = (unsigned char)((float)v->a * (1 - lg__c.fade) + 0.5f);
}
static void lg__quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned int col, void *tex) {
    lg__rect cl = lg__seen();
    lg_vertex *v;
    unsigned int *i, b;
    if (w <= 0 || h <= 0 || !(col & 255)) return;
    if (x >= cl.x + cl.w || y >= cl.y + cl.h || x + w <= cl.x || y + h <= cl.y) return;    /* not visible */
    v = lg__prim(4, 6, tex, &i, &b);
    lg__vert(v, x, y, u0, v0, col);         lg__vert(v + 1, x + w, y, u1, v0, col);
    lg__vert(v + 2, x + w, y + h, u1, v1, col); lg__vert(v + 3, x, y + h, u0, v1, col);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
/* the solid white corner of the font picture */
static float lg__wu(void) { return 1.0f / (float)lg__c.font.width; }
static float lg__wv(void) { return 1.0f / (float)lg__c.font.height; }

static void lg__fill(lg__rect r, unsigned int col) {
    lg__quad(r.x, r.y, r.w, r.h, lg__wu(), lg__wv(), lg__wu(), lg__wv(), col, 0);
}
static void lg__outline(lg__rect r, float t, unsigned int col) {
    if (t <= 0) return;
    lg__fill(lg__r(r.x, r.y, r.w, t), col);
    lg__fill(lg__r(r.x, r.y + r.h - t, r.w, t), col);
    lg__fill(lg__r(r.x, r.y + t, t, r.h - 2 * t), col);
    lg__fill(lg__r(r.x + r.w - t, r.y + t, t, r.h - 2 * t), col);
}
static void lg__tri(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int col) {
    unsigned int *i, b;
    lg_vertex *v;
    if (!(col & 255)) return;
    v = lg__prim(3, 3, 0, &i, &b);
    lg__vert(v, x0, y0, lg__wu(), lg__wv(), col);
    lg__vert(v + 1, x1, y1, lg__wu(), lg__wv(), col);
    lg__vert(v + 2, x2, y2, lg__wu(), lg__wv(), col);
    i[0] = b; i[1] = b + 1; i[2] = b + 2;
}
/* Shapes with smooth edges. A path is a closed list of points (x, y, x, y, ...) going clockwise.
   Every edge gets a thin see-through rim, so curves do not look like stairs. */
#define LG__PATH_MAX 260     /* points: a rounded box has up to 28, a circle up to 256 */

/* the outline of a rectangle with round corners; corners: 1 top-left, 2 top-right, 4 bottom-right, 8 bottom-left */
static int lg__round_path(lg__rect r, float rad, int corners, float *p) {
    static const float cs[7] = { 1, 0.9659258f, 0.8660254f, 0.7071068f, 0.5f, 0.2588190f, 0 };    /* cos 0..90 degrees */
    float big = rad * lg__c.pixel_scale;
    int n = 0, k, i, step = big < 3 ? 3 : big < 7 ? 2 : 1;
    for (k = 0; k < 4; k++) {
        float cr = (corners >> k & 1) ? rad : 0;
        float cx = (k == 0 || k == 3) ? r.x + cr : r.x + r.w - cr, cy = k < 2 ? r.y + cr : r.y + r.h - cr;
        for (i = 0; i <= 6; i += step) {
            float co = cs[i] * cr, si = cs[6 - i] * cr, x, y;
            if (k == 0) { x = cx - co; y = cy - si; } else if (k == 1) { x = cx + si; y = cy - co; }
            else if (k == 2) { x = cx + co; y = cy + si; } else { x = cx - si; y = cy + co; }
            if (!n || p[2 * n - 2] != x || p[2 * n - 1] != y) { p[2 * n] = x; p[2 * n + 1] = y; n++; }
            if (cr <= 0) break;
        }
    }
    if (n > 1 && p[0] == p[2 * n - 2] && p[1] == p[2 * n - 1]) n--;
    return n;
}
/* for every point: the direction out of the shape, sized so that moving the point by it shifts both its edges by 1 */
static void lg__path_out(const float *p, int n, float *o) {
    float e[2 * LG__PATH_MAX];
    int i;
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float dx = p[2 * j] - p[2 * i], dy = p[2 * j + 1] - p[2 * i + 1], len = lg__sqrt(dx * dx + dy * dy);
        e[2 * i] = len > 0 ? dy / len : 0; e[2 * i + 1] = len > 0 ? -dx / len : 0;
    }
    for (i = 0; i < n; i++) {
        int a = (i + n - 1) % n;
        float mx = (e[2 * a] + e[2 * i]) * 0.5f, my = (e[2 * a + 1] + e[2 * i + 1]) * 0.5f, d2 = mx * mx + my * my;
        if (d2 > 0.000001f) { float inv = 1 / d2; if (inv > 16) inv = 16; mx *= inv; my *= inv; }
        o[2 * i] = mx; o[2 * i + 1] = my;
    }
}
/* a filled convex path; its rim goes from `in` inside the edge (solid) to `out` outside it (clear).
   cols: a colour for every point, or NULL for col everywhere */
static void lg__poly_fill_ex(const float *p, int n, const unsigned int *cols, unsigned int col, float in, float out) {
    float o[2 * LG__PATH_MAX], wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base;
    lg_vertex *v;
    int i;
    if (n < 3 || n > LG__PATH_MAX || (!cols && !(col & 255))) return;
    lg__path_out(p, n, o);
    v = lg__prim(2 * n, (n - 2) * 3 + n * 6, 0, &idx, &base);
    for (i = 0; i < n; i++) {
        unsigned int ci = cols ? cols[i] : col;
        lg__vert(v + 2 * i, p[2 * i] - o[2 * i] * in, p[2 * i + 1] - o[2 * i + 1] * in, wu, wv, ci);
        lg__vert(v + 2 * i + 1, p[2 * i] + o[2 * i] * out, p[2 * i + 1] + o[2 * i + 1] * out, wu, wv, ci & 0xFFFFFF00u);
    }
    for (i = 2; i < n; i++) { *idx++ = base; *idx++ = base + 2 * (unsigned int)(i - 1); *idx++ = base + 2 * (unsigned int)i; }
    for (i = 0; i < n; i++) {
        unsigned int a = base + 2 * (unsigned int)i, b = base + 2 * (unsigned int)((i + 1) % n);
        *idx++ = a; *idx++ = a + 1; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = b;
    }
}
static void lg__poly_fill(const float *p, int n, unsigned int col) {
    float aa = 0.5f / lg__c.pixel_scale;
    lg__poly_fill_ex(p, n, 0, col, aa, aa);
}
/* turns a path clockwise on screen (as the fills want it); 0 when it encloses nothing */
static int lg__clockwise(float *p, int n) {
    float area = 0, t;
    int i;
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
    }
    if (area < 0)
        for (i = 0; i < n / 2; i++) {
            int j = n - 1 - i;
            t = p[2 * i]; p[2 * i] = p[2 * j]; p[2 * j] = t;
            t = p[2 * i + 1]; p[2 * i + 1] = p[2 * j + 1]; p[2 * j + 1] = t;
        }
    return area != 0;
}
/* a line through n points, not closed, with soft long edges. Thinner than a pixel, it fades
   instead of getting thinner */
static void lg__strip(const float *p, int n, float t, unsigned int col) {
    float aa = 0.5f / lg__c.pixel_scale, h = t * 0.5f, off[4], wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base, clear;
    lg_vertex *v;
    int i, k;
    if (n < 2 || t <= 0 || !(col & 255)) return;
    if (h < aa) {
        float al = (float)(col & 255) * h / aa;
        col = (col & 0xFFFFFF00u) | (unsigned int)(al < 1 ? 1 : al);
        h = aa;
    }
    clear = col & 0xFFFFFF00u;
    off[0] = h + aa; off[1] = h - aa; off[2] = -(h - aa); off[3] = -(h + aa);
    v = lg__prim(4 * n, (n - 1) * 18, 0, &idx, &base);
    for (i = 0; i < n; i++) {
        /* the side direction here: the average of the two pieces' sides, long enough that both edges move by 1 */
        float nx = 0, ny = 0, d2;
        int s;
        for (s = -1; s <= 0; s++) {
            int a = i + s, b = i + s + 1;
            float dx, dy, len;
            if (a < 0 || b >= n) continue;
            dx = p[2 * b] - p[2 * a]; dy = p[2 * b + 1] - p[2 * a + 1]; len = lg__sqrt(dx * dx + dy * dy);
            if (len > 0) { nx += -dy / len; ny += dx / len; }
        }
        if (i > 0 && i < n - 1) { nx *= 0.5f; ny *= 0.5f; }
        d2 = nx * nx + ny * ny;
        if (d2 > 0.000001f) { float inv = 1 / d2; if (inv > 4) inv = 4; nx *= inv; ny *= inv; }
        for (k = 0; k < 4; k++)
            lg__vert(v + 4 * i + k, p[2 * i] + nx * off[k], p[2 * i + 1] + ny * off[k], wu, wv, k == 0 || k == 3 ? clear : col);
    }
    for (i = 0; i + 1 < n; i++) {
        unsigned int a = base + 4 * (unsigned int)i, b = a + 4;
        for (k = 0; k < 3; k++, a++, b++) { *idx++ = a; *idx++ = b; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = a + 1; }
    }
}
/* a line of thickness t along the inside of the path */
static void lg__poly_line(const float *p, int n, float t, unsigned int col) {
    float o[2 * LG__PATH_MAX], off[4], aa = 0.5f / lg__c.pixel_scale, wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base;
    lg_vertex *v;
    int i, k;
    if (n < 3 || t <= 0 || !(col & 255)) return;
    lg__path_out(p, n, o);
    off[0] = aa; off[1] = -aa; off[2] = -lg__max(t - aa, aa); off[3] = off[2] - 2 * aa;
    v = lg__prim(4 * n, n * 18, 0, &idx, &base);
    for (i = 0; i < n; i++)
        for (k = 0; k < 4; k++)
            lg__vert(v + 4 * i + k, p[2 * i] + o[2 * i] * off[k], p[2 * i + 1] + o[2 * i + 1] * off[k], wu, wv,
                     k == 0 || k == 3 ? col & 0xFFFFFF00u : col);
    for (i = 0; i < n; i++) {
        unsigned int a = base + 4 * (unsigned int)i, b = base + 4 * (unsigned int)((i + 1) % n);
        for (k = 0; k < 3; k++, a++, b++) { *idx++ = a; *idx++ = b; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = a + 1; }
    }
}
static int lg__offscreen(lg__rect r) {
    lg__rect cl = lg__seen();
    return r.w <= 0 || r.h <= 0 || r.x >= cl.x + cl.w || r.y >= cl.y + cl.h || r.x + r.w <= cl.x || r.y + r.h <= cl.y;
}
/* a filled box and an outlined box with round corners (see lg__round_path for corners) */
static void lg__fill_round(lg__rect r, unsigned int col, float rad, int corners) {
    float p[2 * LG__PATH_MAX];
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (rad < 0.5f || !corners) { lg__fill(r, col); return; }
    if (!lg__offscreen(r)) lg__poly_fill(p, lg__round_path(r, rad, corners, p), col);
}
static void lg__outline_round(lg__rect r, float t, unsigned int col, float rad, int corners) {
    float p[2 * LG__PATH_MAX];
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (rad < 0.5f || !corners) { lg__outline(r, t, col); return; }
    if (!lg__offscreen(r)) lg__poly_line(p, lg__round_path(r, rad, corners, p), t, col);
}
/* the usual case: all four corners, as round as the style says */
static void lg__fillr(lg__rect r, unsigned int col) { lg__fill_round(r, col, lg__c.style.rounding, 15); }
static void lg__outliner(lg__rect r, float t, unsigned int col) { lg__outline_round(r, t, col, lg__c.style.rounding, 15); }

static void lg__glyph_quad(const lg_glyph *g, float x, float y, unsigned int col) {
    float sc = lg__fs(), fw = (float)lg__c.font.width, fh = (float)lg__c.font.height;
    int made = 0, pass;
    if (!g->w) return;
    if (lg__c.style.font_style) lg__face_now(&made);
    for (pass = 0; pass < (made & LG_FONT_BOLD ? 2 : 1); pass++) {          /* bold: drawn twice, a little apart */
        float dx = pass ? lg__max(1 / lg__c.pixel_scale, lg__line_h() / 24) : 0;
        int before = lg__c.nv;
        lg__quad(x + dx + g->xo * sc, y + g->yo * sc, g->w * sc, g->h * sc,
                 g->x / fw, g->y / fh, (g->x + g->w) / fw, (g->y + g->h) / fh, col, 0);
        if ((made & LG_FONT_ITALIC) && lg__c.nv == before + 4) {             /* leaning around the baseline */
            float base = y + lg__line_h() * 0.78f + lg__c.move_y;
            int i;
            for (i = before; i < lg__c.nv; i++) lg__c.v[i].x += (base - lg__c.v[i].y) * 0.2f;
        }
    }
}
static void lg__text(float x, float y, const char *s, const char *end, unsigned int col) {
    lg__rect cl = lg__seen();
    unsigned int cp;
    float sc = lg__fs(), ps = lg__c.pixel_scale;
    x = lg__floor(x * ps) / ps; y = lg__floor(y * ps) / ps;         /* on whole screen pixels, so it stays sharp */
    if (y >= cl.y + cl.h || y + lg__line_h() <= cl.y) return;
    while (s < end && x < cl.x + cl.w) {
        const lg_glyph *g;
        s = lg__utf8(s, end, &cp);
        if (lg__c.mask_cp) cp = lg__c.mask_cp;
        g = lg__glyph(cp);
        if (!g) continue;
        if (cp != '\t' && x + g->adv * sc > cl.x) lg__glyph_quad(g, x, y, col);
        x += lg__adv(g, cp) * sc;
    }
}
/* an arrow or a check mark inside the square (x, y, size): from the font when it has one */
static void lg__icon(unsigned int cp, float x, float y, float size, unsigned int col) {
    const lg_glyph *g = lg__find_glyph(cp);
    float sc = lg__fs(), m = lg__floor(size * 0.3f);
    if (g) {
        lg__glyph_quad(g, lg__floor(x + (size - g->w * sc) / 2 - g->xo * sc),
                       lg__floor(y + (size - g->h * sc) / 2 - g->yo * sc), col);
    } else if (cp == 0x25B6) {
        lg__tri(x + m, y + m, x + size - m, y + size / 2, x + m, y + size - m, col);
    } else if (cp == 0x25BC) {
        lg__tri(x + m, y + m, x + size - m, y + m, x + size / 2, y + size - m, col);
    } else if (cp == 0x25B2) {
        lg__tri(x + m, y + size - m, x + size / 2, y + m, x + size - m, y + size - m, col);
    } else {
        lg__fill(lg__r(x + m, y + m, size - 2 * m, size - 2 * m), col);
    }
}

LGDEF void lg_draw_rect(float x, float y, float w, float h, unsigned int rgba) { lg__fill(lg__r(x, y, w, h), rgba); }
LGDEF void lg_draw_rounded(float x, float y, float w, float h, float radius, unsigned int rgba) { lg__fill_round(lg__r(x, y, w, h), rgba, radius, 15); }
LGDEF void lg_draw_outline(float x, float y, float w, float h, float t, unsigned int rgba) { lg__outline(lg__r(x, y, w, h), t, rgba); }
LGDEF void lg_draw_rounded_outline(float x, float y, float w, float h, float radius, float t, unsigned int rgba) {
    lg__outline_round(lg__r(x, y, w, h), t, rgba, radius, 15);
}
LGDEF void lg_draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int rgba) {
    float p[6];
    p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1; p[4] = x2; p[5] = y2;
    if (lg__clockwise(p, 3)) lg__poly_fill(p, 3, rgba);
}
LGDEF void lg_draw_line(float x0, float y0, float x1, float y1, float t, unsigned int rgba) {
    float p[4];
    if (x0 == x1 && y0 == y1) return;
    p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1;
    lg__strip(p, 2, t, rgba);
}
LGDEF void lg_draw_polyline(const float *points, int count, float t, unsigned int rgba) {
    if (points) lg__strip(points, count, t, rgba);
}
LGDEF void lg_draw_gradient(float x, float y, float w, float h, unsigned int top, unsigned int bottom) {
    lg_vertex *v;
    unsigned int *i, b;
    if (lg__offscreen(lg__r(x, y, w, h)) || (!(top & 255) && !(bottom & 255))) return;
    v = lg__prim(4, 6, 0, &i, &b);
    lg__vert(v, x, y, lg__wu(), lg__wv(), top);              lg__vert(v + 1, x + w, y, lg__wu(), lg__wv(), top);
    lg__vert(v + 2, x + w, y + h, lg__wu(), lg__wv(), bottom); lg__vert(v + 3, x, y + h, lg__wu(), lg__wv(), bottom);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
LGDEF void lg_draw_rounded_gradient(float x, float y, float w, float h, float rad, unsigned int top, unsigned int bottom) {
    float p[2 * LG__PATH_MAX], aa = 0.5f / lg__c.pixel_scale;
    unsigned int cols[LG__PATH_MAX];
    lg__rect r = lg__r(x, y, w, h);
    int i, n;
    rad = lg__min(rad, lg__min(w, h) / 2);
    if (rad < 0.5f) { lg_draw_gradient(x, y, w, h, top, bottom); return; }
    if (lg__offscreen(r)) return;
    n = lg__round_path(r, rad, 15, p);
    for (i = 0; i < n; i++) cols[i] = lg_mix(top, bottom, h > 0 ? lg__clamp((p[2 * i + 1] - y) / h, 0, 1) : 0);
    lg__poly_fill_ex(p, n, cols, 0, aa, aa);
}
LGDEF void lg_draw_shadow(float x, float y, float w, float h, float rad, float size, unsigned int rgba) {
    float p[2 * LG__PATH_MAX];
    lg__rect r = lg__r(x, y, w, h);
    if (size <= 0 || lg__offscreen(lg__r(x - size, y - size, w + 2 * size, h + 2 * size))) return;
    rad = lg__min(rad, lg__min(w, h) / 2);
    lg__poly_fill_ex(p, lg__round_path(r, rad, 15, p), 0, rgba, 0, size);
}
/* ---- the material: how raised parts and fields are drawn (see lg_material) */

static float lg__anim_key(unsigned int key, float target, float seconds);
/* how hot a widget is, 0 to 1: it follows the mouse at once, or fades with the material's motion */
static float lg__hot(unsigned int id, int hot) {
    float m = lg__c.style.material.motion;
    if (m <= 0 || lg__c.reduced_motion) return hot ? 1.0f : 0.0f;
    return lg__anim_key(lg__hash("#hot", 4, id), hot ? 1.0f : 0.0f, m);
}
/* the corner radius of a part h tall: the style's, or half its height for a pill */
static float lg__part_round(float h) {
    return lg__c.style.material.pill ? lg__floor(h / 2) : lg__c.style.rounding;
}
/* the four edges of a box, each a line t thick: a, the top and left; b, the bottom and right */
static void lg__bevel_lines(lg__rect r, float t, unsigned int a, unsigned int b) {
    if (a & 255) { lg__fill(lg__r(r.x, r.y, r.w, t), a); lg__fill(lg__r(r.x, r.y + t, t, r.h - t), a); }
    if (b & 255) { lg__fill(lg__r(r.x, r.y + r.h - t, r.w, t), b); lg__fill(lg__r(r.x + r.w - t, r.y, t, r.h - t), b); }
}
/* a box that fades from one colour on the left to another on the right */
static void lg__fade_across(lg__rect r, unsigned int left, unsigned int right) {
    lg_vertex *v;
    unsigned int *i, b;
    if (lg__offscreen(r)) return;
    v = lg__prim(4, 6, 0, &i, &b);
    lg__vert(v, r.x, r.y, lg__wu(), lg__wv(), left);                lg__vert(v + 1, r.x + r.w, r.y, lg__wu(), lg__wv(), right);
    lg__vert(v + 2, r.x + r.w, r.y + r.h, lg__wu(), lg__wv(), right); lg__vert(v + 3, r.x, r.y + r.h, lg__wu(), lg__wv(), left);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
/* offers a part to the painter: 1 when it drew it */
static int lg__paint(lg_part part, lg__rect r, float hover, int held, int focused, int checked, float open, float value) {
    lg_part_state st;
    if (!lg__c.painter) return 0;
    st.part = part; st.x = r.x; st.y = r.y; st.w = r.w; st.h = r.h;
    st.hover = hover; st.held = held; st.focused = focused; st.checked = checked; st.open = open; st.value = value;
    return lg__c.painter(lg__c.painter_user, &st);
}
/* a raised part: a button's face, a popup, a tooltip. held: pressed in. lift: its shadow's reach */
static void lg__raised_lift(lg__rect r, unsigned int fill, float rad, int held, float lift) {
    lg_material *m = &lg__c.style.material;
    float bd = lg__max(lg__c.style.border, 1), in;
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (lift > 0 && !held)
        lg_draw_shadow(r.x, r.y + lift * 0.35f, r.w, r.h, rad, lift, lg__col(LG_COL_SHADOW));
    if (m->bevel) {                 /* hard edges: light from the top left, pressed the other way round */
        unsigned int light = m->bevel > 1 ? m->light : 0;
        lg__fill(r, fill);
        lg__bevel_lines(r, 1, held ? m->outline : m->highlight, held ? m->highlight : m->outline);
        lg__bevel_lines(lg__r(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 1, held ? m->lowlight : light, held ? light : m->lowlight);
        return;
    }
    if (m->outline & 255) lg__outline_round(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, m->outline, rad + 1, 15);
    lg__fill_round(r, fill, rad, 15);
    if ((m->sheen_top & 255) || (m->sheen_bottom & 255))
        lg_draw_rounded_gradient(r.x, r.y, r.w, r.h, rad, held ? m->sheen_bottom : m->sheen_top, held ? m->sheen_top : m->sheen_bottom);
    in = lg__floor(rad * 0.6f) + bd;
    if ((m->highlight & 255) && !held && r.w > 2 * in) lg__fill(lg__r(r.x + in, r.y + bd, r.w - 2 * in, 1), m->highlight);
    if ((m->lowlight & 255) && !held && r.w > 2 * in) lg__fill(lg__r(r.x + in, r.y + r.h - bd - 1, r.w - 2 * in, 1), m->lowlight);
    if (m->edge & 255) lg__outline_round(r, lg__c.style.border > 0 ? lg__c.style.border : 1, m->edge, rad, 15);
}
static void lg__raised(lg__rect r, unsigned int fill, float rad, int held) {
    lg__raised_lift(r, fill, rad, held, lg__c.style.material.lift);
}
/* a sunken part: a text field, a check box, a slider's groove. The caller draws its edge line. */
static void lg__sunken(lg__rect r, unsigned int fill, float rad) {
    lg_material *m = &lg__c.style.material;
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (m->bevel) {                 /* hard edges, shaded the other way round from a button */
        lg__fill(r, fill);
        lg__bevel_lines(r, 1, m->lowlight, m->highlight);
        lg__bevel_lines(lg__r(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 1, m->outline, m->bevel > 1 ? m->light : 0);
        return;
    }
    if (m->ledge & 255) lg__fill_round(lg__r(r.x, r.y + 1, r.w, r.h), m->ledge, rad, 15);
    if (m->outline & 255) lg__outline_round(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, m->outline, rad + 1, 15);
    lg__fill_round(r, fill, rad, 15);
    if (m->inset & 255) lg_draw_rounded_gradient(r.x, r.y, r.w, lg__min(r.h, 10), lg__min(rad, 5), m->inset, m->inset & 0xFFFFFF00u);
}
/* the edge line of a field, unless hard bevelled edges have drawn it already */
static void lg__field_edge(lg__rect r, float rad, unsigned int col) {
    if (!lg__c.style.material.bevel) lg__outline_round(r, lg__c.style.border, col, rad, 15);
    else if (col == lg__col(LG_COL_ACCENT)) lg__outline(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, col);
}

/* how many straight pieces make a round edge look round: about one every 3 pixels */
static int lg__arc_steps(float radius, float turn) {
    int n = (int)(radius * (turn < 0 ? -turn : turn) / 3) + 1;
    return n < 6 ? 6 : n > 256 ? 256 : n;
}
LGDEF void lg_draw_arc(float cx, float cy, float r, float from, float to, float t, unsigned int rgba) {
    float p[2 * (LG__PATH_MAX + 1)], a0 = from * LG__PI / 180, turn = (to - from) * LG__PI / 180;
    int i, n = lg__arc_steps(r, turn), whole = turn >= 2 * LG__PI - 0.0001f || turn <= -2 * LG__PI + 0.0001f;
    if (r <= 0 || t <= 0) return;
    if (n > LG__PATH_MAX) n = LG__PATH_MAX;
    for (i = 0; i <= n; i++) {        /* the middle of the stroke, one point per step */
        float a = a0 + turn * (float)i / (float)n;
        p[2 * i] = cx + lg__cos(a) * r; p[2 * i + 1] = cy + lg__sin(a) * r;
    }
    if (whole) {                      /* a whole ring: the soft outline of a closed path, so it has no seam */
        float ro = r + t * 0.5f, q[2 * LG__PATH_MAX];
        for (i = 0; i < n; i++) { float a = a0 + turn * (float)i / (float)n; q[2 * i] = cx + lg__cos(a) * ro; q[2 * i + 1] = cy + lg__sin(a) * ro; }
        if (lg__clockwise(q, n)) lg__poly_line(q, n, t, rgba);
        return;
    }
    lg__strip(p, n + 1, t, rgba);
}
LGDEF void lg_draw_circle(float cx, float cy, float r, unsigned int rgba) {
    float p[2 * LG__PATH_MAX];
    int i, n = lg__arc_steps(r, 2 * LG__PI);
    if (r <= 0) return;
    if (n > LG__PATH_MAX) n = LG__PATH_MAX;
    for (i = 0; i < n; i++) {        /* clockwise on screen: the angle grows downwards */
        float a = 2 * LG__PI * (float)i / (float)n;
        p[2 * i] = cx + lg__cos(a) * r; p[2 * i + 1] = cy + lg__sin(a) * r;
    }
    lg__poly_fill(p, n, rgba);
}
LGDEF void lg_draw_text(float x, float y, const char *text, unsigned int rgba) { lg__text(x, y, text, text + strlen(text), rgba); }
LGDEF void lg_draw_image(void *texture, float x, float y, float w, float h, unsigned int rgba) {
    lg__quad(x, y, w, h, 0, 0, 1, 1, rgba, texture);
}
LGDEF void lg_mouse(float *x, float *y) { if (x) *x = lg__c.mx; if (y) *y = lg__c.my; }
LGDEF float lg_mouse_wheel(void) { return lg__c.wheel; }
LGDEF int lg_wants_frame(void) { return lg__c.again; }
LGDEF double lg_time(void) { return lg__c.time; }
LGDEF void lg_request_frame(void) { lg__c.again = 1; }

LGDEF float lg_anim(const char *id, float target, float seconds) {
    return lg__anim_key(lg__hash("#anim", 5, lg__id(id)), target, seconds);
}
static float lg__anim_key(unsigned int key, float target, float seconds) {
    int bits, *slot;
    float value;
    memcpy(&bits, &target, sizeof bits);
    slot = lg__state(key, bits);                    /* the first time: already there */
    memcpy(&value, slot, sizeof value);
    if (value != target) {
        /* an exponential approach, 99% of the way after `seconds`: k = 1 - e^-x, with e^x from
           its first terms (close enough for a frame's step, and no maths library needed) */
        float x = seconds > 0 ? 4.6f * lg__c.dt / seconds : 0;
        float k = seconds > 0 && !lg__c.reduced_motion ? 1.0f - 1.0f / (1 + x + x * x / 2 + x * x * x / 6) : 1.0f;
        value += (target - value) * k;
        if (k >= 1 || lg__absf(target - value) < 0.005f) value = target;
        else lg__c.again = 1;
        memcpy(slot, &value, sizeof value);
    }
    return value;
}
/* a damped spring from 0 to 1: past the target by about 9%, then back */
static float lg__spring(float t) {
    float e = 1 + 6 * t / 64;
    int i;
    if (t >= 1) return 1;
    for (i = 0; i < 6; i++) e *= e;         /* close to e^(6t), without <math.h> */
    return 1 - (lg__cos(8 * t) + 0.75f * lg__sin(8 * t)) / e;
}
LGDEF float lg_ease(float progress, int curve) {
    float t = lg__clamp(progress, 0, 1), a = 1 - t;
    switch (curve) {
    case LG_EASE_IN: return t * t * t;
    case LG_EASE_OUT: return 1 - a * a * a;
    case LG_EASE_IN_OUT: return t * t * (3 - 2 * t);
    case LG_EASE_SPRING: return lg__spring(t);
    default: return t;
    }
}
LGDEF float lg_animate(lg_animation *a, float target, float seconds, int curve) {
    double now = lg_time();
    float progress, value;
    if (!a) return target;
    if (!a->initialized || !(seconds > 0) || lg_reduced_motion() || now < a->when) {
        a->initialized = 1;
        a->when = now;
        a->start = a->target = target;
        a->duration = 0;
        return target;
    }
    progress = a->duration > 0 ? (float)((now - a->when) / a->duration) : 1;
    value = progress >= 1 ? a->target : a->start + (a->target - a->start) * lg_ease(progress, a->curve);
    if (target != a->target) {
        a->when = now;
        a->start = value;
        a->target = target;
        a->duration = seconds;
        a->curve = curve;
    }
    /* a spring passes its target on the way: it is done when its time is up, not when it gets there */
    if (value != a->target || (a->duration > 0 && now - a->when < a->duration)) lg_request_frame();
    return value;
}
LGDEF int lg_mouse_pressed(int button) { return button >= 0 && button < 3 && lg__c.mpressed[button]; }
LGDEF int lg_mouse_released(int button) { return button >= 0 && button < 3 && lg__c.mreleased[button]; }
LGDEF int lg_mouse_down(int button) { return button >= 0 && button < 3 && lg__c.mdown[button]; }
/* -------- src/core/dock.c */
/* ---------------------------------------------------------------- docking */

#define LG__SPLIT 4         /* the gap between two docked windows; it can be dragged */
#define LG__GRIP 10         /* the strip along the top of a floating group; it moves the group */

/* a window that is on screen (it was shown this frame or the one before) */
static int lg__box_live(const lg__box *b) { return b->id && b->is_window && !b->is_popup && b->last_frame >= lg__c.frame - 1; }
/* the top of the tree that place n is in: 0 for the screen, something else for a floating group */
static int lg__dock_root(int n) {
    int guard = 0;
    while (lg__c.docks[n].parent >= 0 && guard++ < LOGUIA_MAX_DOCKS) n = lg__c.docks[n].parent;
    return n;
}
/* How far up things are: the one with the biggest number is drawn last and gets the mouse.
   A window that fills the screen 0, docked windows 1, floating windows and groups by their z;
   a tab that is behind another sits one above its own group, so its title can be clicked. */
static int lg__dock_level(int n) { n = lg__dock_root(n); return n ? (lg__c.docks[n].z + 3) * 2 : 1; }
static int lg__level(const lg__box *b) {
    if (b->is_popup) return b->z;
    if (b->back == 1) return 0;
    if (b->back) return (b->dock ? lg__dock_level(b->dock - 1) : 1) + b->hidden;
    return (b->z + 3) * 2;
}
/* the mouse has moved more than d since the button went down */
static int lg__far(float d) {
    float dx = lg__c.mx - lg__c.press_x, dy = lg__c.my - lg__c.press_y;
    return dx * dx + dy * dy > d * d;
}

static void lg__dock_place(int n, lg__rect r) {
    lg__dock *d = &lg__c.docks[n];
    d->rect = r;
    if (d->kind >= LG__D_COLS) {
        lg__dock *a = &lg__c.docks[d->a], *b = &lg__c.docks[d->b];
        int cols = d->kind == LG__D_COLS;
        float size = (cols ? r.w : r.h) - LG__SPLIT, lim = lg__min(60, size / 2), first = lg__floor(lg__clamp(size * d->share, lim, size - lim));
        if (!a->live || !b->live || size <= 0) {        /* only one half is in use: it gets everything */
            lg__dock_place(d->a, a->live ? r : lg__r(r.x, r.y, 0, 0));
            lg__dock_place(d->b, b->live && !a->live ? r : lg__r(r.x, r.y, 0, 0));
        } else if (cols) {
            lg__dock_place(d->a, lg__r(r.x, r.y, first, r.h));
            lg__dock_place(d->b, lg__r(r.x + first + LG__SPLIT, r.y, size - first, r.h));
        } else {
            lg__dock_place(d->a, lg__r(r.x, r.y, r.w, first));
            lg__dock_place(d->b, lg__r(r.x, r.y + first + LG__SPLIT, r.w, size - first));
        }
    }
}
/* place n has lost its last window: the other half of the split takes its parent's place */
static void lg__dock_close(int n) {
    lg__ctx *c = &lg__c;
    int pi = c->docks[n].parent, si = c->docks[pi].a == n ? c->docks[pi].b : c->docks[pi].a, i;
    lg__dock *p = &c->docks[pi], *s = &c->docks[si];
    int up = p->parent, z = p->z;
    lg__rect r = p->rect, fr = p->fr;
    *p = *s;
    p->parent = up; p->rect = r; p->fr = fr; p->z = z;
    if (p->kind >= LG__D_COLS) c->docks[p->a].parent = c->docks[p->b].parent = pi;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].dock == si + 1) c->boxes[i].dock = pi + 1;
    memset(s, 0, sizeof *s);
    memset(&c->docks[n], 0, sizeof c->docks[n]);
}
/* tidies the tree and gives every place its rectangle */
static void lg__undock(lg__box *b);
static void lg__dock_layout(void) {
    lg__ctx *c = &lg__c;
    float top = c->bar_frame >= c->frame - 1 ? c->bar_h : 0;
    int n, i, p;
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) {
        lg__dock *d = &c->docks[n];
        lg__box *only = 0;
        int count = 0;
        if (d->kind != LG__D_LEAF) continue;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].id && c->boxes[i].is_window && c->boxes[i].dock == n + 1) { only = &c->boxes[i]; count++; }
        if (n && d->parent < 0 && count < 2) {      /* a floating group of one window is just that window again */
            if (only) { lg__undock(only); only->rect = d->fr; only->z = ++c->top_z; }
            memset(d, 0, sizeof *d);
        } else if (count) continue;
        else if (d->centre || d->parent < 0) { d->kind = LG__D_HOLE; d->centre = 0; d->tab = d->want = 0; }
        else { lg__dock_close(n); n = -1; }         /* the tree changed: look again from the start */
    }
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) c->docks[n].live = c->docks[n].kind == LG__D_HOLE;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].dock && lg__box_live(&c->boxes[i])) c->docks[c->boxes[i].dock - 1].live = 1;
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) {
        lg__dock *d = &c->docks[n];
        lg__box *first = 0;
        int found = 0;
        if (!d->live || d->kind >= LG__D_COLS) continue;
        for (p = d->parent; p >= 0; p = c->docks[p].parent) c->docks[p].live = 1;
        if (d->kind != LG__D_LEAF) continue;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) {     /* the tab in front has to be a window that is there */
            lg__box *b = &c->boxes[i];
            if (b->dock != n + 1 || !lg__box_live(b)) continue;
            if (b->id == d->tab) found = 1;
            if (!first || b->order < first->order) first = b;
        }
        if (!found && first) d->tab = first->id;
    }
    lg__dock_place(0, lg__r(0, top, c->w, lg__max(0, c->h - top)));
    for (n = 1; n < LOGUIA_MAX_DOCKS; n++) {        /* the groups that float */
        lg__dock *d = &c->docks[n];
        if (d->kind == LG__D_FREE || d->parent >= 0) continue;
        d->fr.w = lg__max(d->fr.w, 160); d->fr.h = lg__max(d->fr.h, 120);
        d->fr.x = lg__floor(lg__clamp(d->fr.x, 40 - d->fr.w, lg__max(0, c->w - 40)));
        d->fr.y = lg__floor(lg__clamp(d->fr.y, top, lg__max(top, c->h - 20)));
        lg__dock_place(n, lg__r(d->fr.x, d->fr.y + LG__GRIP, d->fr.w, d->fr.h - LG__GRIP));
    }
}
/* the part of r that a window docked at that side gets */
static lg__rect lg__dock_part(lg__rect r, int side, float share) {
    if (side == LG_DOCK_LEFT) return lg__r(r.x, r.y, r.w * share, r.h);
    if (side == LG_DOCK_RIGHT) return lg__r(r.x + r.w * (1 - share), r.y, r.w * share, r.h);
    if (side == LG_DOCK_TOP) return lg__r(r.x, r.y, r.w, r.h * share);
    if (side == LG_DOCK_BOTTOM) return lg__r(r.x, r.y + r.h * (1 - share), r.w, r.h * share);
    return r;
}
/* a window takes half of another window's place, or a quarter of anything bigger */
static float lg__dock_share(int n) { return lg__c.docks[n].kind == LG__D_LEAF ? 0.5f : 0.25f; }
static int lg__dock_new(void) {
    int n;
    for (n = 1; n < LOGUIA_MAX_DOCKS; n++) if (lg__c.docks[n].kind == LG__D_FREE) return n;
    return 0;
}
static void lg__undock(lg__box *b) {
    b->dock = 0; b->hidden = 0;
    b->rect.w = b->fw > 0 ? b->fw : 320; b->rect.h = b->fh > 0 ? b->fh : 240;
}
/* docks the floating window b: at a side of place n (which is split for it), or into n as a tab */
static void lg__dock_put(lg__box *b, int n, int side, float share) {
    lg__ctx *c = &lg__c;
    lg__dock *d = &c->docks[n];
    int xi, yi, i, first = side == LG_DOCK_LEFT || side == LG_DOCK_TOP;
    if (d->kind == LG__D_FREE || b->dock) return;
    if (side == LG_DOCK_TAB) {
        if (d->kind == LG__D_HOLE) { d->kind = LG__D_LEAF; d->centre = 1; }
        if (d->kind != LG__D_LEAF) return;
        d->tab = b->id; d->want = 0;
    } else {
        if (share <= 0) share = lg__dock_share(n);
        xi = lg__dock_new();
        if (!xi) return;
        c->docks[xi] = *d;                      /* what was here moves into one half... */
        c->docks[xi].parent = n;
        yi = lg__dock_new();
        if (!yi) { c->docks[xi].kind = LG__D_FREE; return; }
        if (d->kind >= LG__D_COLS) c->docks[d->a].parent = c->docks[d->b].parent = xi;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].dock == n + 1) c->boxes[i].dock = xi + 1;
        memset(&c->docks[yi], 0, sizeof c->docks[yi]);          /* ...and the window gets the other */
        c->docks[yi].kind = LG__D_LEAF; c->docks[yi].parent = n; c->docks[yi].tab = b->id;
        d->kind = side <= LG_DOCK_RIGHT ? LG__D_COLS : LG__D_ROWS;
        d->a = first ? yi : xi; d->b = first ? xi : yi;
        share = lg__clamp(share, 0.05f, 0.95f);
        d->share = first ? share : 1 - share;
        d->tab = d->want = 0; d->centre = 0;
        n = yi;
    }
    if (b->placed) { b->fw = b->rect.w; b->fh = b->rect.h; }
    b->dock = n + 1;
    b->order = ++c->dock_order;
}
/* two floating windows become a group: a new tree that floats where o was, with o in it. 0 if there is no room for one */
static int lg__dock_group(lg__box *o) {
    lg__ctx *c = &lg__c;
    int n = o->dock ? 0 : lg__dock_new();
    if (!n) return 0;
    memset(&c->docks[n], 0, sizeof c->docks[n]);
    c->docks[n].kind = LG__D_LEAF; c->docks[n].parent = -1;
    c->docks[n].fr = o->rect; c->docks[n].z = ++c->top_z;
    lg__dock_put(o, n, LG_DOCK_TAB, 0);
    return n;
}
/* at the start of a frame: what the mouse did to docked windows in the frame before */
static void lg__dock_frame(void) {
    lg__ctx *c = &lg__c;
    int n, i;
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) if (c->docks[n].want) { c->docks[n].tab = c->docks[n].want; c->docks[n].want = 0; }
    if (c->drop_side) {
        lg__box *b = 0;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].id == c->drop_id && c->boxes[i].is_window) b = &c->boxes[i];
        if (b && c->drop_side < 0 && b->dock) {         /* pulled out: it floats, still held by the mouse */
            lg__undock(b);
            c->grab_x = lg__min(c->grab_x, b->rect.w - 30);
            b->rect.x = c->mx - c->grab_x; b->rect.y = c->my - c->grab_y;
            b->z = ++c->top_z;
        } else if (b && c->drop_side > 0 && c->drop_node >= 0) lg__dock_put(b, c->drop_node, c->drop_side, 0);
        else if (b && c->drop_side > 0 && !b->dock) {      /* onto a floating window */
            lg__box *o = 0;
            for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].id == c->drop_other && c->boxes[i].is_window && &c->boxes[i] != b) o = &c->boxes[i];
            n = o ? lg__dock_group(o) : 0;
            if (n) lg__dock_put(b, n, c->drop_side, 0);
        }
        c->drop_side = 0;
    }
    lg__dock_layout();
}
/* the mouse is on r, and no window further up than level is in the way */
static int lg__dock_over(lg__rect r, int level) {
    lg__ctx *c = &lg__c;
    return !c->active && lg__in(r, c->mx, c->my) && (!c->hover_win || lg__level(c->hover_win) <= level);
}
/* the gaps between docked windows: dragging one moves the border. And the floating groups: their strip and corner */
static void lg__dock_splits(void) {
    lg__ctx *c = &lg__c;
    int n, pass;
    for (n = 1; n < LOGUIA_MAX_DOCKS; n++) {
        lg__dock *d = &c->docks[n];
        unsigned int id = lg__hash(&n, (int)sizeof n, 0x6B0A7ED1u), id2 = lg__hash(&n, (int)sizeof n, 0x6B0A7ED2u);
        int level = lg__dock_level(n), over, over2;
        if (d->kind == LG__D_FREE || d->parent >= 0 || !d->live) continue;
        over = lg__dock_over(lg__r(d->fr.x, d->fr.y, d->fr.w, LG__GRIP), level + 1);
        over2 = !over && lg__dock_over(lg__r(d->fr.x + d->fr.w - 14, d->fr.y + d->fr.h - 14, 14, 14), level + 1);
        if (over && c->mpressed[0]) { c->active = id; c->grab_x = c->mx - d->fr.x; c->grab_y = c->my - d->fr.y; d->z = ++c->top_z; }
        if (over2 && c->mpressed[0]) { c->active = id2; c->grab_x = d->fr.x + d->fr.w - c->mx; c->grab_y = d->fr.y + d->fr.h - c->my; d->z = ++c->top_z; }
        if (c->active == id) { d->fr.x = c->mx - c->grab_x; d->fr.y = c->my - c->grab_y; lg__dock_layout(); }
        if (c->active == id2) { d->fr.w = lg__floor(c->mx + c->grab_x - d->fr.x); d->fr.h = lg__floor(c->my + c->grab_y - d->fr.y); lg__dock_layout(); }
        c->layer = lg__dock_level(n);
        lg__fill(lg__r(d->fr.x, d->fr.y, d->fr.w, LG__GRIP), lg__col(c->active == id || over ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON));
        c->layer++;                                 /* the corner lies over the group's windows */
        lg__tri(d->fr.x + d->fr.w - 2, d->fr.y + d->fr.h - 12, d->fr.x + d->fr.w - 2, d->fr.y + d->fr.h - 2, d->fr.x + d->fr.w - 12, d->fr.y + d->fr.h - 2,
                lg__col(c->active == id2 || over2 ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) {
        lg__dock *d = &c->docks[n];
        unsigned int id = lg__hash(&n, (int)sizeof n, 0x5EED5EEDu);
        int cols = d->kind == LG__D_COLS, over = 0;
        lg__rect a, gap;
        if (d->kind < LG__D_COLS || !c->docks[d->a].live || !c->docks[d->b].live) continue;
        gap = lg__r(0, 0, 0, 0);
        for (pass = 0; pass < 2; pass++) {
            a = c->docks[d->a].rect;
            gap = cols ? lg__r(a.x + a.w, a.y, LG__SPLIT, a.h) : lg__r(a.x, a.y + a.h, a.w, LG__SPLIT);
            if (pass) break;
            over = lg__dock_over(lg__r(gap.x - 2, gap.y - 2, gap.w + 4, gap.h + 4), lg__dock_level(n) + 1);
            if (over && c->mpressed[0]) { c->active = id; c->grab_x = cols ? c->mx - gap.x : c->my - gap.y; }
            if (c->active != id) break;
            else {
                float size = (cols ? d->rect.w : d->rect.h) - LG__SPLIT;
                if (size > 0) d->share = lg__clamp(((cols ? c->mx - d->rect.x : c->my - d->rect.y) - c->grab_x) / size, 0.02f, 0.98f);
                lg__dock_layout();
            }
        }
        c->layer = lg__dock_level(n);
        lg__fill(gap, lg__col(c->active == id || over ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    c->layer = 0;
}
/* while the window b is dragged: the squares it can be dropped on, and where it would land */
static void lg__dock_targets(lg__box *b) {
    static const float ox[6] = { 0, -1, 1, 0, 0, 0 }, oy[6] = { 0, 0, 0, -1, 1, 0 };
    lg__ctx *c = &lg__c;
    lg__rect r, sq, land = lg__r(0, 0, 0, 0);
    lg__box *top = 0, *other = 0;
    float q = 34, cx, cy;
    int n, i, side, pass, under = -1, layer = c->layer, pick = 0, pick_n = 0;
    /* what is under the mouse, apart from b itself: a docked window, a floating one that may be docked onto, or the free middle */
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
        lg__box *o = &c->boxes[i];
        if (o == b || o->back == 1 || !lg__box_live(o) || !lg__in(o->rect, c->mx, c->my)) continue;
        if (!top || lg__level(o) > lg__level(top)) top = o;
    }
    if (top && top->dock) under = top->dock - 1;
    else if (top && !top->back && (top->flags & LG_WINDOW_DOCK)) other = top;
    for (n = 1; n < LOGUIA_MAX_DOCKS && !top; n++) if (c->docks[n].kind == LG__D_HOLE && lg__in(c->docks[n].rect, c->mx, c->my)) under = n;
    c->layer = 0x7FFFFFE0;
    lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
    for (pass = 0; pass < 2; pass++) {              /* the squares for the whole screen, then for what is under the mouse */
        int kind = pass && other ? LG__D_LEAF : c->docks[pass && under >= 0 ? under : 0].kind;
        if (pass && under < 0 && !other) break;
        n = pass ? under : 0;
        r = pass && other ? other->rect : c->docks[n].rect;
        for (side = LG_DOCK_LEFT; side <= LG_DOCK_TAB; side++) {
            int hot;
            if (side == LG_DOCK_TAB && kind >= LG__D_COLS) continue;
            cx = r.x + r.w / 2 + ox[side] * (pass ? q + 4 : r.w / 2 - q / 2 - 8);
            cy = r.y + r.h / 2 + oy[side] * (pass ? q + 4 : r.h / 2 - q / 2 - 8);
            sq = lg__r(lg__floor(cx - q / 2), lg__floor(cy - q / 2), q, q);
            hot = lg__in(sq, c->mx, c->my);
            if (hot) { pick = side; pick_n = pass && other ? -1 : n; land = lg__dock_part(r, side, kind == LG__D_LEAF ? 0.5f : 0.25f); }
            lg__fillr(sq, lg__col(hot ? LG_COL_BUTTON_ACTIVE : LG_COL_BUTTON));
            lg__outliner(sq, lg__max(c->style.border, 1), lg__col(LG_COL_BORDER));
            lg__fill(lg__dock_part(lg__r(sq.x + 7, sq.y + 7, q - 14, q - 14), side, 0.45f), lg__col(LG_COL_ACCENT));     /* a small picture of the result */
        }
    }
    if (pick) {
        lg__fill(land, (lg__col(LG_COL_ACCENT) & 0xFFFFFF00u) | 0x50);
        if (c->mreleased[0] && !c->drop_side) { c->drop_id = b->id; c->drop_node = pick_n; c->drop_other = other ? other->id : 0; c->drop_side = pick; }
    }
    lg__pop_clip();
    c->layer = layer;
}
/* -------- src/core/frame.c */
/* ---------------------------------------------------------------- setup, input, frames */

#include <stdint.h>
static uint64_t lg__frame_serial;       /* keeps counting if lg_init starts over */

LGDEF void lg_init(void) {
    lg_shutdown();
    lg__c.pixel_scale = 1;
    lg__c.docks[0].kind = LG__D_HOLE;
    lg__c.docks[0].parent = -1;
    lg_style_dark();
#ifndef LOGUIA_NO_DEFAULT_FONT
    lg__default_font(0);
#endif
}
LGDEF void lg_shutdown(void) {
    while (lg__c.nundo > 0) LOGUIA_FREE(lg__c.undo[--lg__c.nundo].text);
    while (lg__c.nredo > 0) LOGUIA_FREE(lg__c.redo[--lg__c.nredo].text);
    LOGUIA_FREE(lg__c.own_pixels); LOGUIA_FREE(lg__c.own_pixels2); LOGUIA_FREE(lg__c.v); LOGUIA_FREE(lg__c.idx);
    LOGUIA_FREE(lg__c.cmds); LOGUIA_FREE(lg__c.cmd_layer);
    lg__ax_free();
    lg__drag_clear();
    memset(&lg__c, 0, sizeof lg__c);
#ifdef LOGUIA_GLFW
    lg__current->glfw_window = NULL;
#endif
}

LGDEF lg_context *lg_context_get(void) { return lg__current; }
LGDEF lg_context *lg_context_set(lg_context *ctx) {
    lg_context *previous = lg__current;
    lg__current = ctx ? ctx : &lg__default_context;
    return previous;
}
LGDEF lg_context *lg_context_create(void) {
    lg_context *ctx = (lg_context *)LOGUIA_MALLOC(sizeof *ctx), *previous;
    if (!ctx) return NULL;
    memset(ctx, 0, sizeof *ctx);
    previous = lg_context_set(ctx);
    lg_init();
    lg_context_set(previous);
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (!ctx->state.font.pixels) { LOGUIA_FREE(ctx); return NULL; }
#endif
    ctx->next = lg__default_context.next;
    lg__default_context.next = ctx;
    return ctx;
}
LGDEF int lg_context_destroy(lg_context *ctx) {
    lg_context **link, *previous;
    if (!ctx || ctx == &lg__default_context || ctx->state.frame_open) return 0;
#ifdef LOGUIA_WINDOW
    if (ctx == lg__native_context) return 0;
#endif
#ifdef LOGUIA_GL
    if (ctx->gl_font) return 0;
#endif
    for (link = &lg__default_context.next; *link && *link != ctx; link = &(*link)->next) ;
    if (!*link) return 0;
    *link = ctx->next;
    previous = lg_context_set(ctx);
    lg_shutdown();
    lg_context_set(previous == ctx ? NULL : previous);
    LOGUIA_FREE(ctx);
    return 1;
}

LGDEF void lg_input_mouse_pos(float x, float y) { lg__c.mx = x; lg__c.my = y; }
LGDEF void lg_input_mouse_button(int button, int down) {
    if (button < 0 || button > 2) return;
    if (down && !lg__c.mdown[button]) lg__c.mpressed[button] = 1;
    if (!down && lg__c.mdown[button]) lg__c.mreleased[button] = 1;
    lg__c.mdown[button] = down != 0;
}
LGDEF void lg_input_scroll(float dx, float dy) { (void)dx; lg__c.wheel += dy; }
LGDEF void lg_input_key(int key, int down) {
    if (key <= 0 || key >= LG_KEY_COUNT) return;
    lg__c.key_down[key] = down != 0;
    if (down && lg__c.key_pressed[key] < 255) lg__c.key_pressed[key]++;
    /* remembered per key press: a quick Ctrl+A can begin and end between two frames */
    if (down && lg__c.key_down[LG_KEY_CTRL]) lg__c.key_ctrl[key] = 1;
    if (down && lg__c.key_down[LG_KEY_SHIFT]) lg__c.key_shift[key] = 1;
}
LGDEF void lg_input_char(unsigned int cp) {
    if (cp < 32 || cp == 127 || (cp >= 0xD800 && cp < 0xE000) || cp > 0x10FFFF) return;   /* not a character to type */
    if (lg__c.nchars < 32) lg__c.chars[lg__c.nchars++] = cp;
}
LGDEF void lg_input_compose(const char *text, int caret) {
    lg__ctx *c = &lg__c;
    int n = text ? (int)strlen(text) : 0;
    if (n > (int)sizeof c->compose - 1) n = (int)sizeof c->compose - 1;
    while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) n--;        /* whole characters only */
    if (n) memcpy(c->compose, text, (size_t)n);
    c->compose[n] = 0;
    c->compose_caret = caret < 0 || caret > n ? n : caret;
}
LGDEF int lg_ime_rect(float *x, float *y, float *w, float *h) {
    lg__ctx *c = &lg__c;
    int on = c->focus && c->ime_frame >= c->frame - 1 && c->ime_frame > 0;
    if (x) *x = on ? c->ime.x : 0;
    if (y) *y = on ? c->ime.y : 0;
    if (w) *w = on ? c->ime.w : 0;
    if (h) *h = on ? c->ime.h : 0;
    return on;
}
LGDEF void lg_set_clipboard(const char *(*get)(void *), void (*set)(void *, const char *), void *user) {
    lg__c.clip_get = get; lg__c.clip_set = set; lg__c.clip_user = user;
}
LGDEF int lg_wants_mouse(void) { return lg__c.hover_win != 0 || lg__c.active != 0; }
LGDEF int lg_wants_keyboard(void) { return lg__c.focus != 0 || lg__c.nav_show || lg__c.npopups > 0; }
LGDEF int lg_key_down(int key) { return key >= 0 && key < LG_KEY_COUNT && lg__c.key_down[key]; }
LGDEF void lg_set_keyboard_nav(int on) { lg__c.nav_off = !on; if (!on) lg__c.nav_show = 0; }

static void lg__close_popups(int keep) {
    if (keep < lg__c.npopups) { lg__c.npopups = keep; lg__c.nav_id = lg__c.popup_nav[keep]; }
}

LGDEF void lg_begin_frame(float width, float height, float dt) {
    lg__ctx *c = &lg__c;
    int i;
    LOGUIA_ASSERT(c->font.pixels && "lg_init() or lg_set_font() first");
    c->frame_open = 1;
    lg__frame_serial++;
    c->w = width; c->h = height; c->dt = dt; c->time += dt;
    c->frame++;
    c->again = 0;
    lg__ax_begin_frame();
    c->nv = c->ni = c->ncmd = c->nclips = c->nids = 0;
    c->move_x = c->move_y = c->fade = 0;
    lg__im_frame();
    if (c->font.source && ((lg__tt *)c->font.source)->full) lg__tt_reset((lg__tt *)c->font.source, c->pixel_scale);
    c->box = c->win = c->scroll_box = 0;
    c->layer = 0;
    c->next_w = c->next_h = 0;
    c->has_next_pos = c->has_overlay = 0;
    c->focus_seen = c->focus_keep = 0;
    c->in_bar = c->main_bar = 0;
    lg__dock_frame();
    /* the window under the mouse is the top one that was shown last frame (while dragging too: it is where things are dropped) */
    if (!c->active || c->drag.on) {
        c->hover_win = 0;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
            lg__box *b = &c->boxes[i];
            if (b->id && b->is_window && b->last_frame == c->frame - 1 && lg__in(b->rect, c->mx, c->my) &&
                (!c->hover_win || lg__level(b) > lg__level(c->hover_win))) c->hover_win = b;
        }
        if (!c->active && c->hover_win && c->mpressed[0] && !c->hover_win->is_popup && c->hover_win->z != c->top_z) {
            c->hover_win->z = ++c->top_z;
            if (c->hover_win->dock && lg__dock_root(c->hover_win->dock - 1)) c->docks[lg__dock_root(c->hover_win->dock - 1)].z = c->top_z;     /* its whole group comes up */
        }
    }
    /* popups: forget the ones nobody showed, close on Escape or on a click somewhere else */
    while (c->npopups && c->popup_seen[c->npopups - 1] < c->frame - 1) lg__close_popups(c->npopups - 1);
    if (c->npopups && c->key_pressed[LG_KEY_ESCAPE]) lg__close_popups(c->npopups - 1);
    else if (c->npopups && (c->mpressed[0] || c->mpressed[1] || c->mpressed[2])) {
        int keep = 0;
        for (i = 0; i < c->npopups; i++) if (c->hover_win && c->hover_win->id == c->popups[i]) keep = i + 1;
        if (keep < c->npopups) { c->popup_closed = c->popups[keep]; lg__close_popups(keep); }
    } else if (c->key_pressed[LG_KEY_ESCAPE] && !c->focus) c->nav_show = 0;
    if (c->edit_cmd) {          /* picked in a text field's menu: the field gets the keyboard back and the key */
        c->focus = c->edit_menu;
        c->key_pressed[c->edit_cmd]++;
        if (c->edit_cmd != LG_KEY_DELETE) c->key_ctrl[c->edit_cmd] = 1;
        c->edit_cmd = 0;
    }
    c->pdepth = 0;
    c->table.on = 0;
    c->nlayouts = 0;
    lg__dock_splits();
    /* keyboard navigation: which way to go this frame */
    c->nav_first = c->nav_last = 0;
    c->nav_req = c->nav_take = c->nav_wrap = 0;
    if (!c->focus) c->edit_multi = 0;
    if (!c->nav_off && !c->edit_multi) {
        if (c->key_pressed[LG_KEY_TAB]) c->nav_req = c->key_shift[LG_KEY_TAB] ? -1 : 1;
        else if (!c->focus && c->key_pressed[LG_KEY_DOWN]) c->nav_req = 1;
        else if (!c->focus && c->key_pressed[LG_KEY_UP]) c->nav_req = -1;
        if (c->nav_auto && c->nav_show) c->nav_req = 1;     /* a popup opened: step into it */
    }
    c->nav_auto = 0;
    if (c->nav_req) { c->nav_show = 1; c->nav_arrived = 0; }
}

LGDEF void lg_end_frame(void) {
    lg__ctx *c = &lg__c;
    int i, j;
    LOGUIA_ASSERT(!c->box && "lg_begin without lg_end");
    LOGUIA_ASSERT(!c->nlayouts && "lg_layout_begin without lg_layout_end");
    c->frame_open = 0;
    /* windows draw in their stacking order; inside one window the order stays as it was made */
    for (i = 1; i < c->ncmd; i++) {
        lg_cmd cmd = c->cmds[i];
        int layer = c->cmd_layer[i];
        for (j = i; j > 0 && c->cmd_layer[j - 1] > layer; j--) {
            c->cmds[j] = c->cmds[j - 1];
            c->cmd_layer[j] = c->cmd_layer[j - 1];
        }
        c->cmds[j] = cmd;
        c->cmd_layer[j] = layer;
    }
    c->list.vertices = c->v;  c->list.vertex_count = c->nv;
    c->list.indices = c->idx; c->list.index_count = c->ni;
    c->list.cmds = c->cmds;   c->list.cmd_count = c->ncmd;

    if (c->scroll_box && c->wheel != 0) c->scroll_box->scroll -= c->wheel * lg__line_h() * 3;
    /* a step that found no next widget starts again from the other end */
    if (c->nav_req > 0) c->nav_id = c->nav_first;
    else if (c->nav_req < 0 || c->nav_wrap) c->nav_id = c->nav_last;
    if (c->nav_req || c->nav_wrap) { c->nav_arrived = c->nav_id; c->nav_scroll = 1; }
    c->popup_closed = 0;
    lg__drag_end_frame();
    if (!c->mdown[0]) c->active = 0;
    if ((c->mpressed[0] && !c->focus_keep) || !c->focus_seen) c->focus = 0;
    c->wheel = 0;
    c->pmx = c->mx; c->pmy = c->my;
    c->nchars = 0;
    memset(c->mpressed, 0, sizeof c->mpressed);
    memset(c->mreleased, 0, sizeof c->mreleased);
    memset(c->key_pressed, 0, sizeof c->key_pressed);
    memset(c->key_ctrl, 0, sizeof c->key_ctrl);
    memset(c->key_shift, 0, sizeof c->key_shift);
    lg__ax_end_frame();
}
LGDEF const lg_draw_list *lg_get_draw_list(void) { return &lg__c.list; }
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
static void lg__uia_record_node(int index, int layer, lg__rect clip);
static void lg__uia_record_text(unsigned int id, const char *text, int start, int end, int next,
                               float x, float y, float height, lg__rect clip, const lg__text_span *spans, int count);
#endif
/* -------- src/core/access.c */
/* ---------------------------------------------------------------- accessibility */

static int lg__ax_grow(void **p, int *cap, int need, int size) {
    int n = *cap ? *cap : 64;
    void *q;
    if (need <= *cap) return 1;
    while (n < need) n *= 2;
    q = LOGUIA_REALLOC(*p, (size_t)n * (size_t)size);
    if (!q) return 0;
    *p = q; *cap = n;
    return 1;
}
/* text kept for this frame's nodes; 0 is "" */
static int lg__ax_str(const char *s, const char *e) {
    lg__ctx *c = &lg__c;
    int n = s ? (int)(e ? e - s : (long)strlen(s)) : 0, at;
    if (n <= 0) return 0;
    if (!lg__ax_grow((void **)&c->ax_txt, &c->captxt, c->ntxt + n + 1, 1)) return 0;
    at = c->ntxt;
    memcpy(c->ax_txt + at, s, (size_t)n);
    c->ax_txt[at + n] = 0;
    c->ntxt += n + 1;
    return at;
}
/* a text with every character shown as a dot, as a password field shows it */
static int lg__ax_dots(const char *s) {
    char dots[3 * 256];
    int n = 0;
    while (*s && n < (int)sizeof dots - 3) {
        unsigned int cp;
        s = lg__utf8(s, s + 4, &cp);
        dots[n++] = (char)0xE2; dots[n++] = (char)0x80; dots[n++] = (char)0xA2;
    }
    return lg__ax_str(dots, dots + n);
}
static int lg__ax_chars(const char *s, int bytes) {      /* how many characters the first `bytes` are */
    int n = 0, i;
    for (i = 0; i < bytes && s[i]; i++) n += ((unsigned char)s[i] & 0xC0) != 0x80;
    return n;
}
static int lg__ax_bytes(const char *s, int chars) {      /* where character number `chars` starts */
    int i = 0;
    while (s[i] && chars > 0) { i++; while (((unsigned char)s[i] & 0xC0) == 0x80) i++; chars--; }
    return i;
}
static int lg__ax_parent(void) { return lg__c.nax_stack ? lg__c.ax_stack[lg__c.nax_stack - 1].node : -1; }
static int lg__ax_parent_role(void) { int p = lg__ax_parent(); return p >= 0 ? lg__c.ax[p].role : LG_ROLE_NONE; }
/* a node for the part just made: id 0 gives one that stays the same while the parts around it do */
static int lg__ax_add(int role, unsigned int id, lg__rect r, const char *name, const char *name_end, int state) {
    lg__ctx *c = &lg__c;
    lg_access_node *n;
    lg__rect cl;
    int i, parent;
    if (!c->ax_on) return -1;
    if (!lg__ax_grow((void **)&c->ax, &c->capax, c->nax + 1, (int)sizeof *c->ax) ||
        !lg__ax_grow((void **)&c->ax_soff, &c->capsoff, (c->nax + 1) * 4, (int)sizeof(int))) return -1;
    parent = lg__ax_parent();
    if (!id) {
        int k = c->nax_stack ? c->ax_stack[c->nax_stack - 1].anon++ : c->ax_top_anon++;
        id = lg__hash(&k, (int)sizeof k, (parent >= 0 ? c->ax[parent].id : 0x51EDu) ^ 0xA11Cu);
    }
    i = c->nax++;
    n = &c->ax[i];
    memset(n, 0, sizeof *n);
    n->id = id; n->parent = parent; n->role = role; n->depth = c->nax_stack;
    n->x = r.x; n->y = r.y; n->w = r.w; n->h = r.h;
    n->row = n->column = -1;
    if (c->win && c->win->hidden) state |= LG_ACCESS_HIDDEN;
    else if (c->nclips) {
        cl = lg__clip();
        if (r.x >= cl.x + cl.w || r.y >= cl.y + cl.h || r.x + r.w <= cl.x || r.y + r.h <= cl.y) state |= LG_ACCESS_OFFSCREEN;
    }
    if ((state & LG_ACCESS_FOCUSABLE) && (c->focus ? c->focus == id : c->nav_id == id) && !(state & LG_ACCESS_HIDDEN)) {
        state |= LG_ACCESS_FOCUSED;
        c->ax_focus = i;
    }
    n->state = state;
    c->ax_soff[i * 4] = lg__ax_str(name, name_end);
    c->ax_soff[i * 4 + 1] = c->ax_soff[i * 4 + 2] = c->ax_soff[i * 4 + 3] = 0;
    c->ax_last = i;
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
    lg__uia_record_node(i, c->layer, c->nclips ? lg__clip() : lg__r(0, 0, c->w, c->h));
#endif
    return i;
}
static void lg__ax_push(int node) {
    lg__ctx *c = &lg__c;
    if (c->nax_stack >= (int)(sizeof c->ax_stack / sizeof c->ax_stack[0])) { c->nax_stack++; return; }
    c->ax_stack[c->nax_stack].node = node;
    c->ax_stack[c->nax_stack].anon = 0;
    c->nax_stack++;
}
static void lg__ax_pop_to(int depth) { if (lg__c.nax_stack > depth) lg__c.nax_stack = depth < 0 ? 0 : depth; }
static void lg__ax_set_text(int i, int which, const char *s, const char *e) { if (i >= 0) lg__c.ax_soff[i * 4 + which] = lg__ax_str(s, e); }
enum { LG__AX_SELECT_TEXT = LG_ACCESS_SET_EXPANDED + 1, LG__AX_SCROLL_TEXT };

static int lg__ax_take_request(unsigned int id, int action, lg__ax_request *out) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++) {
        if (c->ax_do[k].id != id || c->ax_do[k].action != action) continue;
        *out = c->ax_do[k];
        c->ax_do[k] = c->ax_do[--c->nax_do];
        c->again = 1;
        return 1;
    }
    return 0;
}

/* a request from lg_access_do for this widget, taken: 1 when there was one */
static int lg__ax_take(unsigned int id, int action, float *value, char **text) {
    lg__ax_request request;
    if (!lg__ax_take_request(id, action, &request)) return 0;
    if (value) *value = request.value;
    if (text) *text = request.text;
    else LOGUIA_FREE(request.text);
    return 1;
}

static void lg__ax_index(const lg_access_node *n, int count, int **map, int *cap) {
    int size = 16, i;
    while (size < count * 2) size *= 2;
    if (*cap < size) {
        int *m = (int *)LOGUIA_REALLOC(*map, (size_t)size * sizeof(int));
        if (!m) { *cap = 0; return; }
        *map = m; *cap = size;
    }
    memset(*map, 0, (size_t)*cap * sizeof(int));
    for (i = 0; i < count; i++) {
        unsigned int h = n[i].id & (unsigned int)(*cap - 1);
        while ((*map)[h]) { if (n[(*map)[h] - 1].id == n[i].id) break; h = (h + 1) & (unsigned int)(*cap - 1); }
        if (!(*map)[h]) (*map)[h] = i + 1;            /* the first of two with one id wins */
    }
}
static int lg__ax_lookup(const lg_access_node *n, const int *map, int cap, unsigned int id) {
    unsigned int h;
    if (!cap) return -1;
    for (h = id & (unsigned int)(cap - 1); map[h]; h = (h + 1) & (unsigned int)(cap - 1))
        if (n[map[h] - 1].id == id) return map[h] - 1;
    return -1;
}
static int lg__ax_same(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : "") == 0; }
/* at the end of a frame: the texts in place, what changed since the frame before, and this frame kept for the next */
static void lg__ax_finish(void) {
    lg__ctx *c = &lg__c;
    int i;
    for (i = 0; i < c->nax; i++) {
        lg_access_node *n = &c->ax[i];
        const char *t = c->ax_txt ? c->ax_txt : "";
        n->name = c->ax_txt ? t + c->ax_soff[i * 4] : "";
        n->description = c->ax_txt ? t + c->ax_soff[i * 4 + 1] : "";
        n->text = c->ax_txt ? t + c->ax_soff[i * 4 + 2] : "";
        n->shortcut = c->ax_txt ? t + c->ax_soff[i * 4 + 3] : "";
    }
    lg__ax_index(c->ax, c->nax, &c->ax_map, &c->capmap);
    lg__ax_index(c->ax_old, c->nax_old, &c->ax_map_old, &c->capmap_old);
    for (i = 0; i < c->nax; i++) {
        lg_access_node *n = &c->ax[i];
        int o = lg__ax_lookup(c->ax_old, c->ax_map_old, c->capmap_old, n->id);
        if (o < 0) {
            n->changes = LG_ACCESS_NEW;
            if (n->parent >= 0) c->ax[n->parent].changes |= LG_ACCESS_CHILDREN_CHANGED;
            continue;
        } else {
            const lg_access_node *p = &c->ax_old[o];
            if (!lg__ax_same(n->name, p->name)) n->changes |= LG_ACCESS_NAME_CHANGED;
            if (!lg__ax_same(n->description, p->description)) n->changes |= LG_ACCESS_DESCRIPTION_CHANGED;
            if (!lg__ax_same(n->text, p->text)) n->changes |= LG_ACCESS_TEXT_CHANGED;
            if (n->value != p->value || n->min != p->min || n->max != p->max) n->changes |= LG_ACCESS_VALUE_CHANGED;
            if (n->state != p->state) n->changes |= LG_ACCESS_STATE_CHANGED;
            if (n->caret != p->caret || n->selection != p->selection) n->changes |= LG_ACCESS_CARET_MOVED;
            if (n->x != p->x || n->y != p->y || n->w != p->w || n->h != p->h) n->changes |= LG_ACCESS_MOVED;
            if ((n->parent >= 0 ? c->ax[n->parent].id : 0) != (p->parent >= 0 ? c->ax_old[p->parent].id : 0) && n->parent >= 0)
                c->ax[n->parent].changes |= LG_ACCESS_CHILDREN_CHANGED;
        }
    }
    c->ngone = 0;
    for (i = 0; i < c->nax_old; i++) {
        int now;
        if (lg__ax_lookup(c->ax, c->ax_map, c->capmap, c->ax_old[i].id) >= 0) continue;
        if (!lg__ax_grow((void **)&c->ax_gone, &c->capgone, c->ngone + 1, (int)sizeof(unsigned int)) ||
            !lg__ax_grow((void **)&c->ax_gone_in, &c->capgone_in, c->ngone + 1, (int)sizeof(unsigned int))) break;
        c->ax_gone_in[c->ngone] = c->ax_old[i].parent >= 0 ? c->ax_old[c->ax_old[i].parent].id : 0;
        c->ax_gone[c->ngone++] = c->ax_old[i].id;
        now = c->ax_old[i].parent >= 0 ? lg__ax_lookup(c->ax, c->ax_map, c->capmap, c->ax_old[c->ax_old[i].parent].id) : -1;
        if (now >= 0) c->ax[now].changes |= LG_ACCESS_CHILDREN_CHANGED;
    }
}
/* the frame after: this frame's nodes become the old ones (lg_begin_frame) */
static void lg__ax_keep(void) {
    lg__ctx *c = &lg__c;
    int i;
    if (!lg__ax_grow((void **)&c->ax_old, &c->capax_old, c->nax, (int)sizeof *c->ax) ||
        !lg__ax_grow((void **)&c->ax_txt_old, &c->captxt_old, c->ntxt + 1, 1)) { c->nax_old = 0; return; }
    if (c->nax) memcpy(c->ax_old, c->ax, (size_t)c->nax * sizeof *c->ax);
    if (c->ntxt) memcpy(c->ax_txt_old, c->ax_txt, (size_t)c->ntxt);
    c->nax_old = c->nax;
    for (i = 0; i < c->nax; i++) {      /* the texts now point into the old copy */
        lg_access_node *n = &c->ax_old[i];
        n->name = c->ax_txt_old + c->ax_soff[i * 4];
        n->description = c->ax_txt_old + c->ax_soff[i * 4 + 1];
        n->text = c->ax_txt_old + c->ax_soff[i * 4 + 2];
        n->shortcut = c->ax_txt_old + c->ax_soff[i * 4 + 3];
    }
}
static void lg__ax_begin_frame(void) {
    lg__ctx *c = &lg__c;
    if (c->ax_on && c->ax_txt) lg__ax_keep();
    c->nax = 0; c->nax_stack = 0; c->ax_top_anon = 0;
    c->ntxt = 0;
    if (c->ax_on && lg__ax_grow((void **)&c->ax_txt, &c->captxt, 1, 1)) { c->ax_txt[0] = 0; c->ntxt = 1; }
    c->ax_focus = c->ax_last = -1;
    c->ax_popup_owner = -1;
    c->ax_said = 0;
}
static void lg__ax_end_frame(void) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++)             /* asked before this frame and nothing took it: its widget is gone */
        if (c->ax_do[k].frame < c->frame) { LOGUIA_FREE(c->ax_do[k].text); c->ax_do[k--] = c->ax_do[--c->nax_do]; }
    if (c->ax_on) lg__ax_finish();
}
static void lg__ax_free(void) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++) LOGUIA_FREE(c->ax_do[k].text);
    LOGUIA_FREE(c->ax); LOGUIA_FREE(c->ax_old); LOGUIA_FREE(c->ax_soff); LOGUIA_FREE(c->ax_txt); LOGUIA_FREE(c->ax_txt_old);
    LOGUIA_FREE(c->ax_map); LOGUIA_FREE(c->ax_map_old); LOGUIA_FREE(c->ax_gone); LOGUIA_FREE(c->ax_gone_in);
}

LGDEF void lg_access_enable(int on) {
    lg__ctx *c = &lg__c;
    if (!on == !c->ax_on) return;
    c->ax_on = on != 0;
    c->nax = c->nax_old = c->ngone = 0;
    c->again = 1;
}
LGDEF int lg_access_enabled(void) { return lg__c.ax_on; }
LGDEF const lg_access_node *lg_access_nodes(int *count) { if (count) *count = lg__c.nax; return lg__c.ax; }
LGDEF int lg_access_removed(const unsigned int **ids, const unsigned int **parents) {
    if (ids) *ids = lg__c.ax_gone;
    if (parents) *parents = lg__c.ax_gone_in;
    return lg__c.ngone;
}
LGDEF const lg_access_node *lg_access_before(unsigned int id) {
    int i = lg__ax_lookup(lg__c.ax_old, lg__c.ax_map_old, lg__c.capmap_old, id);
    return i >= 0 ? &lg__c.ax_old[i] : 0;
}
LGDEF int lg_access_find(unsigned int id) { return lg__ax_lookup(lg__c.ax, lg__c.ax_map, lg__c.capmap, id); }
LGDEF int lg_access_focus(void) { return lg__c.ax_focus; }
static lg__ax_request *lg__ax_queue(unsigned int id, int action) {
    lg__ctx *c = &lg__c;
    lg__ax_request *request;
    int k;
    for (k = 0; k < c->nax_do; k++)           /* the newest request for a widget replaces an older one of the same kind */
        if (c->ax_do[k].id == id && c->ax_do[k].action == action) { LOGUIA_FREE(c->ax_do[k].text); c->ax_do[k] = c->ax_do[--c->nax_do]; break; }
    if (c->nax_do >= (int)(sizeof c->ax_do / sizeof c->ax_do[0])) return NULL;
    request = &c->ax_do[c->nax_do++];
    memset(request, 0, sizeof *request);
    request->id = id; request->action = action; request->frame = c->frame;
    c->again = 1;
    return request;
}
LGDEF void lg_access_do(unsigned int id, int action, float value, const char *text) {
    lg__ax_request *request = lg__ax_queue(id, action);
    if (!request) return;
    request->value = value;
    if (text) {
        size_t n = strlen(text);
        request->text = (char *)LOGUIA_MALLOC(n + 1);
        if (request->text) memcpy(request->text, text, n + 1);
    }
}
LGDEF void lg_access_select_text(unsigned int id, int start, int end) {
    lg__ax_request *request = lg__ax_queue(id, LG__AX_SELECT_TEXT);
    if (!request) return;
    request->start = start;
    request->end = end;
}
LGDEF int lg_access_waiting(void) { return lg__c.nax_do > 0; }
LGDEF void lg_announce(const char *text, int urgent) {
    lg__ctx *c = &lg__c;
    size_t n = strlen(text);
    if (n >= sizeof c->ax_say) n = sizeof c->ax_say - 1;
    while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) n--;      /* never half a character */
    memcpy(c->ax_say, text, n);
    c->ax_say[n] = 0;
    c->ax_said = 1;
    c->ax_urgent = urgent != 0;
}
LGDEF const char *lg_access_announcement(int *urgent) {
    if (urgent) *urgent = lg__c.ax_urgent;
    return lg__c.ax_said ? lg__c.ax_say : 0;
}
LGDEF void lg_access_item(int role, const char *name, int state) {
    lg__ctx *c = &lg__c;
    lg_access_node *n;
    if (c->ax_last < 0 || !c->ax_on) return;
    n = &c->ax[c->ax_last];
    n->role = role;
    if (name) lg__ax_set_text(c->ax_last, 0, name, lg__label_end(name));
    n->state = state | (n->state & (LG_ACCESS_FOCUSED | LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN | LG_ACCESS_FOCUSABLE));
}
LGDEF void lg_access_value(float value, float lo, float hi, const char *text) {
    lg__ctx *c = &lg__c;
    if (c->ax_last < 0 || !c->ax_on) return;
    c->ax[c->ax_last].value = value; c->ax[c->ax_last].min = lo; c->ax[c->ax_last].max = hi;
    if (text) lg__ax_set_text(c->ax_last, 2, text, 0);
}
LGDEF void lg_access_description(const char *text) { if (lg__c.ax_on && text) lg__ax_set_text(lg__c.ax_last, 1, text, 0); }
LGDEF int lg_access_add(int role, const char *name, float x, float y, float w, float h, int state) {
    return lg__ax_add(role, 0, lg__r(x, y, w, h), name, name ? lg__label_end(name) : 0, state);
}
LGDEF void lg_access_begin_group(int role, const char *name, float x, float y, float w, float h) {
    lg__ax_push(lg__ax_add(role, name && *name ? lg__id(name) : 0, lg__r(x, y, w, h), name, name ? lg__label_end(name) : 0, 0));
}
LGDEF void lg_access_end_group(void) { lg__ax_pop_to(lg__c.nax_stack - 1); }
LGDEF void lg_set_reduced_motion(int on) { lg__c.reduced_motion = on != 0; }
LGDEF int lg_reduced_motion(void) { return lg__c.reduced_motion; }
/* -------- src/core/interact.c */
/* ---------------------------------------------------------------- interaction */

static int lg__hover(lg__rect r) {
    return lg__c.win && lg__c.win == lg__c.hover_win && lg__in(lg__clip(), lg__c.mx, lg__c.my) && lg__in(r, lg__c.mx, lg__c.my);
}
/* the heart of every clickable thing: returns 1 when the mouse was pressed and let go on it */
static int lg__behavior(unsigned int id, lg__rect r, int *hovered, int *held) {
    lg__ctx *c = &lg__c;
    int hov = lg__hover(r) && (!c->active || c->active == id), clicked = 0;
    c->item_id = id;
    c->item_pressed = c->item_key = 0;
    if (hov && c->mpressed[0] && !c->active) { c->active = id; c->item_pressed = 1; c->press_x = c->mx; c->press_y = c->my; }
    if (c->active == id && c->mreleased[0]) clicked = hov && !(c->drag.on == 1 && c->drag.source == id);   /* dragged, not clicked */
    c->item_hovered = hov;
    if (hovered) *hovered = hov;
    if (held) *held = c->active == id && (c->mdown[0] || c->item_pressed);
    return clicked;
}
/* lg__behavior for real widgets: they also take part in keyboard navigation, and Enter or
   Space on the marked one counts as a click (item_key says it was the keyboard) */
static int lg__box_hovered(void) {
    lg__ctx *c = &lg__c;
    return c->box && c->win == c->hover_win && lg__in(c->box->rect, c->mx, c->my);
}
static int lg__widget(unsigned int id, lg__rect r, int *hovered, int *held) {
    lg__ctx *c = &lg__c;
    int clicked = lg__behavior(id, r, hovered, held);
    if (c->nax_do) {            /* a screen reader asked: pressing is the keyboard's Enter, focusing its Tab */
        if (lg__ax_take(id, LG_ACCESS_PRESS, 0, 0)) { clicked = c->item_key = 1; c->nav_id = id; }
        if (lg__ax_take(id, LG_ACCESS_FOCUS, 0, 0)) { c->nav_id = c->nav_arrived = id; c->nav_show = c->nav_scroll = 1; }
        if (lg__ax_take(id, LG_ACCESS_SHOW, 0, 0)) {
            lg__box *b = c->box;
            if (b) {
                float top = b->inner.y + b->pad, bottom = b->inner.y + b->inner.h - b->pad;
                if (r.y < top) b->scroll -= top - r.y;
                else if (r.y + r.h > bottom) b->scroll += r.y + r.h - bottom;
            }
        }
    }
    if (c->nav_off || (c->win && c->win->hidden)) return clicked;
    /* while a popup is open the keyboard stays inside the innermost one */
    if (c->npopups && !(c->win && c->win->is_popup && c->win->id == c->popups[c->npopups - 1])) return clicked;
    if (c->item_pressed) { c->nav_id = id; c->nav_show = 0; }
    if (!c->nav_first) c->nav_first = id;
    if (c->nav_take) { c->nav_id = c->nav_arrived = id; c->nav_take = c->nav_req = 0; c->nav_scroll = 1; }
    else if (c->nav_req > 0 && c->nav_id == id) c->nav_take = 1;
    else if (c->nav_req < 0 && c->nav_id == id) {
        if (c->nav_last) { c->nav_id = c->nav_arrived = c->nav_last; c->nav_scroll = 1; } else c->nav_wrap = 1;
        c->nav_req = 0;
    }
    c->nav_last = id;
    if (c->nav_id == id && c->nav_show) {
        if (c->nav_scroll && c->box) {          /* bring it into view */
            lg__box *b = c->box;
            float top = b->inner.y + b->pad, bottom = b->inner.y + b->inner.h - b->pad;
            if (r.y < top) b->scroll -= top - r.y;
            else if (r.y + r.h > bottom) b->scroll += r.y + r.h - bottom;
            c->nav_scroll = 0;
        }
        if (!c->focus && (c->key_pressed[LG_KEY_ENTER] || c->key_pressed[LG_KEY_SPACE])) c->item_key = clicked = 1;
    }
    return clicked;
}
/* the mark around the widget the keyboard is on */
static void lg__ring(lg__rect r) {
    if (lg__c.nav_show && lg__c.item_id && lg__c.nav_id == lg__c.item_id)
        lg__outliner(r, lg__max(lg__c.style.border, 1) + 1, lg__col(LG_COL_ACCENT));
}
LGDEF int lg_item_hovered(void) { return lg__c.item_hovered; }
LGDEF int lg_item_clicked(void) { return lg__c.item_pressed; }
LGDEF int lg_item_active(void) { return lg__c.item_id && lg__c.active == lg__c.item_id; }
LGDEF int lg_item_focused(void) { return lg__c.item_id && lg__c.focus == lg__c.item_id; }
LGDEF void lg_item_rect(float *x, float *y, float *w, float *h) {
    if (x) *x = lg__c.item_rect.x;
    if (y) *y = lg__c.item_rect.y;
    if (w) *w = lg__c.item_rect.w;
    if (h) *h = lg__c.item_rect.h;
}
/* -------- src/core/layout.c */
/* ---------------------------------------------------------------- layout */

static float lg__next_x(void) {
    lg__layout *l = &lg__c.box->lay;
    return l->same_line ? l->line_x + lg__c.style.spacing_x : l->x0 + l->indent;
}
/* 0 = all that is left, above 0 = that many pixels, below 0 = all that is left minus that */
static float lg__size(float want, float avail) {
    return lg__max(0, lg__floor(want > 0 ? want : avail + want));
}
LGDEF float lg_available_width(void) {
    LOGUIA_ASSERT(lg__c.box && "widgets go between lg_begin and lg_end");
    return lg__max(0, lg__c.box->lay.x1 - (lg__c.has_next_pos ? lg__c.next_x : lg__next_x()));
}
/* the width a widget gets: what lg_set_next_width asked for, or its own default */
static float lg__width(float normal) {
    float w = lg__c.next_w != 0 ? lg__size(lg__c.next_w, lg_available_width()) : normal > 0 ? normal : lg_available_width();
    lg__c.next_w = 0;
    return w;
}
static lg__rect lg__place(float w, float h) {
    lg__layout *l;
    float x, y;
    LOGUIA_ASSERT(lg__c.box && "widgets go between lg_begin and lg_end");
    l = &lg__c.box->lay;
    if (lg__c.next_h > 0) { h = lg__c.next_h; lg__c.next_h = 0; }
    w = lg__floor(w); h = lg__floor(h);
    if (lg__c.has_next_pos) {       /* lg_set_cursor: this row starts where it was asked to */
        x = lg__floor(lg__c.next_x);
        y = l->line_y = lg__floor(lg__c.next_y);
        l->line_h = h;
        lg__c.has_next_pos = 0;
    } else if (x = lg__next_x(), l->same_line) {
        y = l->line_y;
        if (h < l->line_h) y += lg__floor((l->line_h - h) / 2);     /* centre short things on the line */
        else l->line_h = h;
    } else {
        y = l->line_y = l->cy;
        l->line_h = h;
    }
    l->line_x = x + w;
    l->cy = l->line_y + l->line_h + lg__c.style.spacing_y;
    l->max_x = lg__max(l->max_x, x + w);
    l->max_y = lg__max(l->max_y, l->line_y + l->line_h);
    l->same_line = 0;
    l->has_item = 1;
    lg__c.item_id = 0; lg__c.item_pressed = lg__c.item_key = 0;
    lg__c.item_rect = lg__r(x, y, w, h);
    lg__c.item_hovered = lg__hover(lg__c.item_rect);
    return lg__c.item_rect;
}
LGDEF void lg_same_line(void) { if (lg__c.box && lg__c.box->lay.has_item) lg__c.box->lay.same_line = 1; }
LGDEF void lg_set_next_width(float w) { lg__c.next_w = w; }
LGDEF void lg_set_keyboard_focus_here(void) { lg__c.nav_take = 1; lg__c.nav_req = 0; }
LGDEF void lg_set_next_height(float h) { lg__c.next_h = h; }
LGDEF void lg_set_next_edit_flags(int flags) { lg__c.next_edit_flags = flags; }
LGDEF void lg_set_edit_menu_words(const char *const words[6]) { lg__c.edit_words = words; }
LGDEF void lg_set_cursor(float x, float y) { lg__c.next_x = x; lg__c.next_y = y; lg__c.has_next_pos = 1; }
LGDEF void lg_spacing(float height) { if (lg__c.box) lg__c.box->lay.cy += height; }
LGDEF void lg_indent(float w) { if (lg__c.box) lg__c.box->lay.indent += w > 0 ? w : lg__c.style.indent; }
LGDEF void lg_unindent(float w) { if (lg__c.box) lg__c.box->lay.indent -= w > 0 ? w : lg__c.style.indent; }
static void lg__separator(unsigned int id) {
    lg__layout *l = &lg__c.box->lay;
    lg__rect r;
    l->same_line = 0;
    r = lg__place(l->x1 - l->x0 - l->indent, 1);
    lg__ax_add(LG_ROLE_SEPARATOR, id, r, 0, 0, 0);
    lg__fill(r, lg__col(LG_COL_SEPARATOR));
    if (lg__c.style.material.bevel > 1) lg__fill(lg__r(r.x, r.y + 1, r.w, 1), lg__c.style.material.highlight);   /* cut in */
}
LGDEF void lg_separator(void) {
    lg__im_begin(LG_NODE_SEPARATOR, 0, 0, 0, 0);
    lg__separator(0);
    lg__im_end(0);
}
LGDEF void lg_reserve(float w, float h, float *x, float *y) {
    lg__rect r = lg__place(lg__width(w), h);
    if (x) *x = r.x;
    if (y) *y = r.y;
}
LGDEF int lg_interact(const char *name, float x, float y, float w, float h) {
    unsigned int id = lg__id(name);
    int clicked = lg__widget(id, lg__r(x, y, w, h), 0, 0);
    lg__ax_add(LG_ROLE_BUTTON, id, lg__r(x, y, w, h), name, lg__label_end(name), LG_ACCESS_FOCUSABLE);
    return clicked;
}
LGDEF void lg_push_id(int n) { lg__push(lg__hash(&n, (int)sizeof n, lg__seed())); }
LGDEF void lg_push_id_str(const char *s) { lg__push(lg__id(s)); }
LGDEF void lg_pop_id(void) { if (lg__c.nids) lg__c.nids--; }

LGDEF int lg_layout_split(lg_rect area, int axis, int count, const float *tracks, float gap, lg_rect *cells) {
    float length = axis == LG_VERTICAL ? area.h : area.w, edge = 0;
    double fixed = 0, weight = 0, free_space;
    int i;
    if (!cells || count < 1 || (axis != LG_HORIZONTAL && axis != LG_VERTICAL) ||
        !(area.w >= 0 && area.h >= 0 && area.w <= 1e9f && area.h <= 1e9f && gap >= 0)) return 0;
    for (i = 0; i < count; i++) {
        float track = tracks ? tracks[i] : 0;
        if (!(track >= -1e9f && track <= 1e9f)) return 0;
        if (track > 0) fixed += track;
        else weight += track < 0 ? -track : 1;
    }
    gap = count > 1 ? lg__min(gap, length / (float)(count - 1)) : 0;
    free_space = lg__max(0, length - gap * (float)(count - 1));
    for (i = 0; i < count; i++) {
        float track = tracks ? tracks[i] : 0;
        float size = track > 0 ? (float)(track * (fixed > free_space ? free_space / fixed : 1)) :
            (float)((track < 0 ? -track : 1) * (free_space > fixed ? (free_space - fixed) / weight : 0));
        lg_rect cell = area;
        size = lg__clamp(size, 0, lg__max(0, length - edge));
        if (axis == LG_VERTICAL) { cell.y += edge; cell.h = size; }
        else { cell.x += edge; cell.w = size; }
        cells[i] = cell;
        edge += size + gap;
    }
    return 1;
}

LGDEF int lg_layout_begin(const char *id, int axis, float w, float h, int count, const float *tracks, float gap) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    lg__rect clip, area;
    lg__layout *lay;
    float y;
    if (!c->box || !id || count < 1 || count > LOGUIA_MAX_COLUMNS || c->nlayouts >= LOGUIA_MAX_LAYOUTS ||
        c->nids > LOGUIA_ID_STACK - 2 || c->nclips > LOGUIA_CLIP_STACK - 2 ||
        !(w >= -1e6f && w <= 1e6f && h >= -1e6f && h <= 1e6f)) return 0;
    f = &c->layouts[c->nlayouts];
    lay = &c->box->lay;
    clip = lg__clip();
    y = c->has_next_pos ? c->next_y : lay->same_line ? lay->line_y : lay->cy;
    w = lg__size(w, lg_available_width());
    h = lg__size(h, lg__max(0, clip.y + clip.h - y));
    if (!lg_layout_split(lg__r(0, 0, w, h), axis, count, tracks, gap, f->cells)) return 0;
    area = lg__place(w, h);
    if (area.h != h) lg_layout_split(lg__r(0, 0, area.w, area.h), axis, count, tracks, gap, f->cells);
    f->box = c->box;
    f->parent = *lay;
    f->count = count;
    f->index = f->active = 0;
    for (count = 0; count < f->count; count++) { f->cells[count].x += area.x; f->cells[count].y += area.y; }
    c->nlayouts++;
    lg_push_id_str(id);
    return 1;
}

static void lg__layout_leave_cell(lg__layout_frame *f) {
    if (!f->active) return;
    lg__pop_clip();
    lg_pop_id();
    f->box->lay = f->parent;
    lg__c.next_w = lg__c.next_h = 0;
    lg__c.has_next_pos = 0;
    f->active = 0;
}
LGDEF int lg_layout_next(void) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    lg__rect r;
    lg__layout *lay;
    if (!c->nlayouts) return 0;
    f = &c->layouts[c->nlayouts - 1];
    LOGUIA_ASSERT(c->box == f->box);
    lg__layout_leave_cell(f);
    if (f->index >= f->count) return 0;
    r = f->cells[f->index];
    lg_push_id(f->index++);
    lg__push_clip(r);
    lay = &f->box->lay;
    memset(lay, 0, sizeof *lay);
    lay->x0 = lay->max_x = r.x; lay->x1 = r.x + r.w;
    lay->cy = lay->max_y = r.y;
    f->active = 1;
    return 1;
}
LGDEF void lg_layout_end(void) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    LOGUIA_ASSERT(c->nlayouts);
    f = &c->layouts[--c->nlayouts];
    LOGUIA_ASSERT(c->box == f->box);
    lg__layout_leave_cell(f);
    lg_pop_id();
}
/* -------- src/core/windows.c */
/* ---------------------------------------------------------------- windows and panels */

static lg__box *lg__box_slot(unsigned int id) {
    lg__box *spare = 0, *oldest = 0, *b;
    int i;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
        b = &lg__c.boxes[i];
        if (b->id == id) return b;
        if (!b->id) { if (!spare) spare = b; }
        else if (!oldest || b->last_frame < oldest->last_frame) oldest = b;
    }
    b = spare ? spare : oldest;     /* all in use: take over the one unseen for the longest */
    return b && (!b->id || b->last_frame != lg__c.frame) ? b : NULL;
}

static lg__box *lg__get_box(unsigned int id, int *is_new) {
    lg__box *b = lg__box_slot(id);
    LOGUIA_ASSERT(b && "too many windows and panels: raise LOGUIA_MAX_BOXES");
    *is_new = b->id != id;
    if (!*is_new) return b;
    memset(b, 0, sizeof *b);
    b->id = id;
    return b;
}

/* b->pad (the space around the contents) has to be set before this */
static void lg__box_begin(lg__box *b, lg__rect inner, int flags) {
    lg__ctx *c = &lg__c;
    float pad = b->pad, view = lg__max(0, inner.h - 2 * pad);
    b->flags = flags;
    b->inner = inner;
    b->last_frame = c->frame;
    b->has_bar = !(flags & LG_WINDOW_NO_SCROLL) && b->content_h > view + 0.5f;
    b->scroll = b->has_bar ? lg__clamp(lg__floor(b->scroll), 0, b->content_h - view) : 0;
    c->box = b;
    lg__push(b->id);
    lg__push_clip(inner);
    memset(&b->lay, 0, sizeof b->lay);
    b->lay.x0 = b->lay.max_x = inner.x + pad;
    b->lay.x1 = inner.x + inner.w - pad - (b->has_bar ? c->style.scrollbar_size : 0);
    b->lay.cy = b->lay.max_y = inner.y + pad - b->scroll;
    if (b->has_bar && c->win == c->hover_win && lg__in(lg__clip(), c->mx, c->my)) c->scroll_box = b;
}

static void lg__box_end(lg__box *b) {
    lg__ctx *c = &lg__c;
    float pad = b->pad, view = lg__max(0, b->inner.h - 2 * pad);
    int needs_bar;
    b->content_w = b->lay.max_x - b->lay.x0;
    b->content_h = b->lay.max_y - (b->inner.y + pad - b->scroll);
    needs_bar = !(b->flags & LG_WINDOW_NO_SCROLL) && b->content_h > view + 0.5f;
    if (b->has_bar != needs_bar) lg_request_frame();            /* the next layout uses the new width */
    if (!needs_bar) {
        b->scroll = 0;
        if (c->scroll_box == b) c->scroll_box = 0;
    } else if (b->has_bar) {
        float size = c->style.scrollbar_size, range = b->content_h - view;
        lg__rect track = lg__r(b->inner.x + b->inner.w - size, b->inner.y, size, b->inner.h), thumb;
        float th = lg__max(20, lg__floor(track.h * view / b->content_h)), travel = track.h - th;
        int hov, held;
        if (b->scroll > range) { b->scroll = range; lg_request_frame(); }
        lg__behavior(lg__id("#scroll"), track, &hov, &held);
        if (held && travel > 0) {
            if (c->item_pressed) {       /* a click on the track jumps there */
                thumb = lg__r(track.x, track.y + travel * b->scroll / range, size, th);
                if (!lg__in(thumb, c->mx, c->my)) b->scroll = (c->my - track.y - th / 2) / travel * range;
                b->scroll = lg__clamp(b->scroll, 0, range);
                c->grab_y = c->my - (track.y + travel * b->scroll / range);
            } else b->scroll = (c->my - c->grab_y - track.y) / travel * range;
            b->scroll = lg__clamp(b->scroll, 0, range);
        }
        thumb = lg__r(track.x + 2, track.y + (range > 0 ? lg__floor(travel * b->scroll / range) : 0), size - 4, th);
        lg__fill(track, lg__col(LG_COL_SCROLLBAR));
        if (c->style.material.bevel) {          /* a raised block the whole width of the track */
            thumb.x = track.x; thumb.w = size;
            lg__raised_lift(thumb, lg__col(hov || held ? LG_COL_SCROLL_THUMB_HOVER : LG_COL_SCROLL_THUMB), 0, 0, 0);
        } else lg__fillr(thumb, lg__col(hov || held ? LG_COL_SCROLL_THUMB_HOVER : LG_COL_SCROLL_THUMB));
    }
    lg__pop_clip();
    lg_pop_id();
}

enum {
    LG__WINDOW_BAR = 0x10000,       /* the main menu bar */
    LG__WINDOW_USER_FLAGS = LG_WINDOW_NO_TITLE | LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE |
                           LG_WINDOW_NO_SCROLL | LG_WINDOW_NO_BACKGROUND | LG_WINDOW_FILL | LG_WINDOW_DOCK
};

static int lg__begin_window(unsigned int id, const char *title, float x, float y, float w, float h, int flags) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *title_end = lg__label_end(title);
    int is_new, hov = 0, held = 0, i, tabs = 0, front = 1;
    float th, bd = s->border, rad = s->rounding, top = c->bar_frame >= c->frame - 1 ? c->bar_h : 0, before = 0, total = 0;
    unsigned int tid;
    lg__dock *d = 0;
    lg__rect tr, wr;
    lg__box *b;
    LOGUIA_ASSERT(!c->box && "windows cannot be inside windows: use lg_begin_panel");
    c->nids = c->nclips = 0;
    b = lg__get_box(id ? id : lg__id(title), &is_new);
    if (is_new) b->z = ++c->top_z;
    if (!b->placed) { b->placed = 1; b->rect = lg__r(x, y, w, h); b->fw = w; b->fh = h; }
    b->is_window = 1;
    b->is_popup = 0;
    b->parent = 0;
    b->pad = s->window_padding;
    b->tab_w = lg__text_w(title, title_end) + 2 * s->padding_x;
    if (b->dock && c->docks[b->dock - 1].kind != LG__D_LEAF) b->dock = 0;
    if (flags & LG__WINDOW_BAR) { b->rect = lg__r(0, 0, c->w, h); b->bar = c->frame; bd = rad = 0; }
    else if (b->dock) {         /* its place comes from the dock; its title is a tab when it shares that place */
        d = &c->docks[b->dock - 1];
        total = b->tab_w;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
            lg__box *o = &c->boxes[i];
            if (o == b || o->dock != b->dock || !lg__box_live(o)) continue;
            tabs++; total += o->tab_w;
            if (o->order < b->order) before += o->tab_w;
        }
        if (!d->tab) d->tab = b->id;
        front = d->tab == b->id;
        flags = (flags | LG_WINDOW_NO_RESIZE) & ~LG_WINDOW_FILL;
        if (tabs) flags &= ~LG_WINDOW_NO_TITLE;
        rad = 0;
    } else if (flags & LG_WINDOW_FILL) { b->rect = lg__r(0, top, c->w, c->h - top); flags |= LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE; bd = rad = 0; }
    b->back = d || (flags & LG__WINDOW_BAR) ? 2 : (flags & LG_WINDOW_FILL) ? 1 : 0;
    b->hidden = !front;
    th = (flags & LG_WINDOW_NO_TITLE) ? 0 : lg__line_h() + 2 * s->padding_y;
    c->win = b;
    c->layer = lg__level(b);
    lg__push(b->id);
    tid = lg__id("#title");

    if (d) {
        float k = total > d->rect.w ? d->rect.w / total : 1;       /* too many tabs: they all get narrower */
        tr = tabs ? lg__r(d->rect.x + lg__floor(before * k), d->rect.y, lg__floor(b->tab_w * k), th) : lg__r(d->rect.x, d->rect.y, d->rect.w, th);
        b->rect = front ? d->rect : tr;
        if (th > 0) {
            lg__behavior(tid, tr, &hov, &held);
            if (c->item_pressed) { c->grab_x = c->mx - tr.x; c->grab_y = c->my - tr.y; d->want = b->id; }
            else if (held && (flags & LG_WINDOW_DOCK) && !c->drop_side && lg__far(8)) { c->drop_id = b->id; c->drop_side = -1; }
        }
    } else {
        if (!(flags & LG_WINDOW_NO_RESIZE)) {
            lg__behavior(lg__id("#resize"), lg__r(b->rect.x + b->rect.w - 14, b->rect.y + b->rect.h - 14, 14, 14), &hov, &held);
            if (c->item_pressed) { c->grab_x = b->rect.x + b->rect.w - c->mx; c->grab_y = b->rect.y + b->rect.h - c->my; }
            else if (held) { b->rect.w = lg__floor(c->mx + c->grab_x - b->rect.x); b->rect.h = lg__floor(c->my + c->grab_y - b->rect.y); }
            b->rect.w = lg__max(b->rect.w, 120);
            b->rect.h = lg__max(b->rect.h, th + 60);
        }
        if (th > 0) {
            lg__behavior(tid, lg__r(b->rect.x, b->rect.y, b->rect.w, th), &hov, &held);
            if (c->item_pressed) { c->grab_x = c->mx - b->rect.x; c->grab_y = c->my - b->rect.y; }
            else if (held && !(flags & LG_WINDOW_NO_MOVE)) { b->rect.x = c->mx - c->grab_x; b->rect.y = c->my - c->grab_y; }
        }
        if (!(flags & (LG_WINDOW_FILL | LG__WINDOW_BAR))) {      /* never let a window get lost outside the screen */
            b->rect.x = lg__floor(lg__clamp(b->rect.x, 40 - b->rect.w, lg__max(0, c->w - 40)));
            b->rect.y = lg__floor(lg__clamp(b->rect.y, top, lg__max(top, c->h - lg__max(th, 20))));
        }
        tr = lg__r(b->rect.x, b->rect.y, b->rect.w, th);
        if ((flags & LG_WINDOW_DOCK) && th > 0 && !(flags & LG_WINDOW_NO_MOVE) && c->active == tid && lg__far(8)) lg__dock_targets(b);
    }
    lg_pop_id();
    wr = d ? d->rect : b->rect;

    if (front) {
        if (!(flags & LG_WINDOW_NO_BACKGROUND)) lg__fill_round(wr, lg__col(LG_COL_WINDOW), rad, 15);
        if (th > 0 && tabs) {
            lg__fill(lg__r(wr.x, wr.y, wr.w, th), lg__col(LG_COL_TITLE));
            lg__fill(tr, lg__col(b->z == c->top_z ? LG_COL_TITLE_ACTIVE : LG_COL_BUTTON));
            lg__fill(lg__r(tr.x, tr.y + th - 2, tr.w, 2), lg__col(LG_COL_ACCENT));
        } else if (th > 0) {
            int active = b->z == c->top_z;
            unsigned int col = lg__col(active ? LG_COL_TITLE_ACTIVE : LG_COL_TITLE), fade = s->material.title_fade;
            if (s->material.bevel > 1 && !b->back)      /* inside the window's two-line frame */
                tr = lg__r(tr.x + bd + 1, tr.y + bd + 1, tr.w - 2 * bd - 2, th - bd - 1);
            if (active && (fade & 255)) lg__fade_across(tr, col, fade);
            else if (s->material.bevel > 1) lg__fill(tr, col);
            else lg__fill_round(tr, col, rad, 3);
        }
    } else if (hov) lg__fill(tr, lg__col(LG_COL_HOVER));
    if (th > 0) {
        int own = tabs && b->z != c->top_z;             /* a tab behind: it sits on a button's colour */
        lg__push_clip(tr);
        lg__text(tr.x + s->padding_x + (tabs ? 0 : bd), tr.y + lg__floor((tr.h - lg__line_h()) / 2), title, title_end,
                 lg__col(!front ? LG_COL_TEXT_DIM : own ? LG_COL_TEXT : LG_COL_TITLE_TEXT));
        lg__pop_clip();
    }
    if (!front) lg__push_clip_raw(lg__r(0, 0, 0, 0));       /* behind another tab: its contents are laid out, but nothing shows */
    b->bar_y = wr.y + th;
    b->bar_h = b->bar > 0 && b->bar >= c->frame - 1 ? lg__line_h() + 2 * s->padding_y : 0;
    c->nax_stack = 0;
    lg__ax_push(lg__ax_add(flags & LG__WINDOW_BAR ? LG_ROLE_MENU_BAR : LG_ROLE_WINDOW, b->id, wr, title, title_end,
                           b->z == c->top_z || d ? LG_ACCESS_ACTIVE : 0));
    lg__box_begin(b, lg__r(wr.x + bd, wr.y + th + b->bar_h, wr.w - 2 * bd, lg__max(0, wr.h - th - b->bar_h - bd)), flags);
    return front;
}
LGDEF int lg_begin(const char *title, float x, float y, float w, float h, int flags) {
    int shown;
    if (!lg__c.sheet) return lg__begin_window(0, title, x, y, w, h, flags);
    lg__im_begin(LG_NODE_WINDOW, lg__hash(title, (int)strlen(title), 2166136261u), title, 0, 0);
    shown = lg__begin_window(0, title, x, y, w, h, flags);
    lg__im_mark(lg__c.box);
    return shown;
}

static int lg__begin_popup(unsigned int id);
/* A text field's right-click menu (see lg__edit); shown while its window ends. */
static void lg__edit_menu(void) {
    lg__ctx *c = &lg__c;
    static const char *const english[6] = {"Undo", "Cut", "Copy", "Paste", "Delete", "Select all"};
    static const char *const keys[6] = {"Ctrl+Z", "Ctrl+X", "Ctrl+C", "Ctrl+V", "Del", "Ctrl+A"};
    static const int cmds[6] = {LG_KEY_Z, LG_KEY_X, LG_KEY_C, LG_KEY_V, LG_KEY_DELETE, LG_KEY_A};
    const char *const *words = c->edit_words ? c->edit_words : english;
    int fixed = c->edit_menu_flags & 1, secret = c->edit_menu_flags & 2, i;
    c->edit_menu_box = 0;
    if (lg__begin_popup(lg__hash("#editmenu", 9, 0))) {
        for (i = 0; i < 6; i++) {
            char row[96];
            size_t n = strlen(words[i]);
            if ((fixed && i != 2 && i != 5) || (secret && (i == 1 || i == 2))) continue;   /* nothing to change; a password is not copied */
            if ((i == 1 && !fixed) || i == 5) lg_separator();           /* Undo | Cut Copy Paste Delete | Select all */
            if (n > sizeof row - 10) n = sizeof row - 10;
            memcpy(row, words[i], n);
            memcpy(row + n, "##lgedit", 8);                             /* each row its own id, whatever its words */
            row[n + 8] = (char)('0' + i); row[n + 9] = 0;
            if (lg_menu_item(row, keys[i], 0)) c->edit_cmd = cmds[i];
        }
        lg_end_popup();
    } else if (!c->edit_cmd) c->edit_menu = 0;
}
LGDEF void lg_end(void) {
    lg__ctx *c = &lg__c;
    lg__box *b = c->box;
    float rad;
    LOGUIA_ASSERT(b && b->is_window && !b->is_popup && "lg_end without lg_begin (or a panel or popup was left open)");
    LOGUIA_ASSERT(!c->table.on && "lg_begin_table without lg_end_table");
    LOGUIA_ASSERT(!c->in_bar && "lg_begin_menu_bar without lg_end_menu_bar");
    if (c->edit_menu && c->edit_menu_box == b) lg__edit_menu();
    rad = b->back ? 0 : c->style.rounding;
    lg__box_end(b);
    if (!b->hidden && !(b->flags & LG_WINDOW_NO_RESIZE)) {
        float in = 2 + rad * 0.3f, x = b->rect.x + b->rect.w - in, y = b->rect.y + b->rect.h - in;
        lg__tri(x, y - 10, x, y, x - 10, y, lg__col(LG_COL_BORDER));
    }
    if (b->hidden || (b->flags & LG_WINDOW_NO_BACKGROUND)) ;
    else if (c->style.material.bevel > 1 && !b->back) {     /* a raised frame, two lines deep */
        lg_material *m = &c->style.material;
        lg__bevel_lines(b->rect, 1, m->light, m->outline);
        lg__bevel_lines(lg__r(b->rect.x + 1, b->rect.y + 1, b->rect.w - 2, b->rect.h - 2), 1, m->highlight, m->lowlight);
    } else lg__outline_round(b->rect, c->style.border, lg__col(LG_COL_BORDER), rad, 15);
    c->box = c->win = 0;
    c->layer = 0;
    c->nids = c->nclips = 0;
    c->nax_stack = 0;
    lg__im_close(b);
}

LGDEF void lg_dock_window(const char *title, const char *next_to, int side, float share) {
    lg__ctx *c = &lg__c;
    unsigned int id = lg__hash(title, (int)strlen(title), 2166136261u);
    unsigned int other = next_to ? lg__hash(next_to, (int)strlen(next_to), 2166136261u) : 0;
    int is_new, i, n = 0;
    lg__box *b = lg__get_box(id, &is_new);
    if (is_new) { b->is_window = 1; b->z = ++c->top_z; b->last_frame = c->frame; }      /* lg_begin has not seen it yet */
    if (b->dock) { lg__undock(b); lg__dock_layout(); }
    if (side >= LG_DOCK_LEFT && side <= LG_DOCK_TAB) {
        for (i = 0; other && i < LOGUIA_MAX_BOXES; i++) {
            lg__box *o = &c->boxes[i];
            if (o->id != other || !o->is_window || o == b) continue;
            if (o->dock) n = o->dock - 1;
            else if (o->placed && (n = lg__dock_group(o)) == 0) return;       /* next to a floating window: the two become a group */
        }
        lg__dock_put(b, n, side, share);
    }
    lg__dock_layout();
}
LGDEF void lg_dock_space(float *x, float *y, float *w, float *h) {
    lg__rect r = lg__r(0, 0, 0, 0);
    int n;
    for (n = 0; n < LOGUIA_MAX_DOCKS; n++) if (lg__c.docks[n].kind == LG__D_HOLE) r = lg__c.docks[n].rect;
    if (x) *x = r.x;
    if (y) *y = r.y;
    if (w) *w = r.w;
    if (h) *h = r.h;
}

/* fill, line: colour numbers, or -1 for none */
static lg__box *lg__panel(unsigned int id, float w, float h, int flags, float pad, int fill, int line) {
    lg__ctx *c = &lg__c;
    lg__box *parent = c->box, *b;
    lg__rect r;
    int is_new;
    float left_h, bd = line >= 0 ? c->style.border : 0;
    LOGUIA_ASSERT(parent && "panels go inside a window");
    left_h = parent->inner.y + parent->inner.h - parent->pad - (parent->lay.same_line ? parent->lay.line_y : parent->lay.cy);
    w = lg__size(w, lg_available_width());
    h = h > 0 ? lg__floor(h) : lg__max(lg__size(h, left_h), 4 * lg__line_h());     /* never squeezed to nothing */
    r = lg__place(w, h);
    b = lg__get_box(id, &is_new);
    LOGUIA_ASSERT((is_new || b->last_frame != c->frame) && "two panels with the same name");
    b->is_window = b->is_popup = 0;
    b->parent = parent;
    b->rect = r;
    b->pad = pad;
    if (fill >= 0) lg__fillr(r, lg__col(fill));
    if (line >= 0) lg__outliner(r, bd, lg__col(line));
    lg__box_begin(b, lg__r(r.x + bd, r.y + bd, r.w - 2 * bd, r.h - 2 * bd), flags);
    return b;
}
static void lg__begin_panel(unsigned int id, const char *label, float w, float h, int flags) {
    int bg = !(flags & LG_WINDOW_NO_BACKGROUND);
    lg__box *b = lg__panel(id, w, h, flags, lg__c.style.window_padding, bg ? LG_COL_PANEL : -1, bg ? LG_COL_BORDER : -1);
    lg__ax_push(lg__ax_add(LG_ROLE_PANEL, b->id, b->rect, label, label ? lg__label_end(label) : 0, 0));
}
LGDEF void lg_begin_panel(const char *name, float w, float h, int flags) {
    unsigned int id = lg__id(name);
    lg__im_begin(LG_NODE_PANEL, id, name, &w, &h);
    lg__begin_panel(id, 0, w, h, flags);
    lg__im_mark(lg__c.box);
}
static void lg__end_panel(void) {
    lg__box *b = lg__c.box;
    LOGUIA_ASSERT(b && !b->is_window && "lg_end_panel without lg_begin_panel");
    lg__box_end(b);
    lg__c.box = b->parent;
}
LGDEF void lg_end_panel(void) {
    const void *box = lg__c.box;
    lg__ax_pop_to(lg__c.nax_stack - 1);
    lg__end_panel();
    lg__im_close(box);
}
/* -------- src/core/popups.c */
/* ---------------------------------------------------------------- popups */

static void lg__open_popup(unsigned int id, float x, float y, float min_w) {
    lg__ctx *c = &lg__c;
    int d = c->pdepth;
    if (d >= LOGUIA_MAX_POPUPS) return;
    lg__close_popups(d);
    c->popups[d] = id; c->popup_x[d] = x; c->popup_y[d] = y; c->popup_min_w[d] = min_w;
    c->popup_shown[d] = -1;
    c->popup_seen[d] = c->frame;
    c->popup_nav[d] = c->nav_id;        /* the keyboard comes back here when the popup closes */
    c->npopups = d + 1;
    c->nav_id = 0; c->nav_auto = 1;
}
/* grows the frame's overlay rectangle to take in r */
static void lg__add_overlay(lg__rect r) {
    lg__ctx *c = &lg__c;
    float x0, y0, x1, y1;
    /* only what is on the screen (a shadow may reach past its edge) */
    x0 = lg__floor(lg__max(r.x, 0)); y0 = lg__floor(lg__max(r.y, 0));
    x1 = lg__floor(lg__min(r.x + r.w, c->w) + 0.999f); y1 = lg__floor(lg__min(r.y + r.h, c->h) + 0.999f);
    r = lg__r(x0, y0, x1 - x0, y1 - y0);
    if (r.w <= 0 || r.h <= 0) return;
    if (!c->has_overlay) { c->overlay = r; c->has_overlay = 1; return; }
    x0 = lg__min(c->overlay.x, r.x); y0 = lg__min(c->overlay.y, r.y);
    x1 = lg__max(c->overlay.x + c->overlay.w, r.x + r.w); y1 = lg__max(c->overlay.y + c->overlay.h, r.y + r.h);
    c->overlay = lg__r(x0, y0, x1 - x0, y1 - y0);
}
LGDEF int lg_overlay_rect(float *x, float *y, float *w, float *h) {
    lg__rect r = lg__c.overlay;
    if (!lg__c.has_overlay) return 0;
    if (x) *x = r.x;
    if (y) *y = r.y;
    if (w) *w = r.w;
    if (h) *h = r.h;
    return 1;
}
static int lg__begin_popup(unsigned int id) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    int d = c->pdepth, is_new, fresh;
    float pad = s->padding_y + 2, bd = s->border, w, h, max_h, unroll;
    lg__saved *sv;
    lg__box *b;
    int owner = c->ax_popup_owner;
    c->ax_popup_owner = -1;
    if (!lg__popup_is_open(id)) return 0;
    if (!lg__box_slot(id)) return 0;
    c->popup_seen[d] = c->frame;
    /* as tall as the room below where it opens (a menu under a toolbar), and at least 60% of the screen */
    max_h = lg__floor(lg__max(c->h * 0.6f, c->h - c->popup_y[d] - 8));
    b = lg__get_box(id, &is_new);
    fresh = is_new || b->last_frame < c->frame - 1;     /* its size is known only after one frame: stay hidden for that one */
    if (fresh) { b->scroll = 0; c->again = 1; }
    w = b->content_w + 2 * pad + 2 * bd;
    h = b->content_h + 2 * pad + 2 * bd;
    if (h > max_h) { h = max_h; w += s->scrollbar_size; }
    w = lg__max(w, c->popup_min_w[d]);
    b->rect = lg__r(lg__floor(lg__clamp(c->popup_x[d], 0, lg__max(0, c->w - w))),
                    lg__floor(c->popup_y[d] + h > c->h ? lg__max(0, c->h - h) : c->popup_y[d]), lg__floor(w), lg__floor(h));
    if (!fresh) lg__add_overlay(s->shadow > 0 ? lg__r(b->rect.x - s->shadow, b->rect.y - s->shadow * 0.75f,
                                                      b->rect.w + 2 * s->shadow, b->rect.h + 2 * s->shadow) : b->rect);
    b->is_window = b->is_popup = 1;
    b->parent = 0;
    b->pad = pad;
    b->z = 0x40000000 + d;
    sv = &c->saved[d];
    sv->box = c->box; sv->win = c->win; sv->layer = c->layer; sv->nids = c->nids; sv->nclips = c->nclips;
    sv->item_id = c->item_id; sv->item_rect = c->item_rect;     /* lg_item_* go on describing the widget before the popup */
    sv->item_hovered = c->item_hovered; sv->item_pressed = c->item_pressed; sv->item_key = c->item_key;
    c->win = b;
    c->layer = b->z;
    /* With the material's motion it unrolls downward from its top edge as it opens. */
    unroll = 1;
    if (!fresh && s->material.motion > 0 && !c->reduced_motion) {
        if (c->popup_shown[d] < 0) c->popup_shown[d] = c->time;
        unroll = (float)((c->time - c->popup_shown[d]) / s->material.motion);
        if (unroll < 1) c->again = 1;
        unroll = 1 - lg__clamp(unroll, 0, 1);
        unroll = 1 - unroll * unroll * unroll;      /* fast at first, settling softly */
    }
    lg__push_clip_raw(fresh ? lg__r(0, 0, 0, 0)
                            : unroll < 1 ? lg__r(0, 0, c->w, lg__floor(b->rect.y + 2 + (b->rect.h + s->shadow) * unroll))
                                         : lg__r(0, 0, c->w, c->h));
    if (fresh) ;
    else if (!lg__paint(LG_PART_POPUP, b->rect, 0, 0, 0, 0, unroll, 0)) {
        if (s->shadow > 0) lg_draw_shadow(b->rect.x, b->rect.y + s->shadow * 0.25f, b->rect.w, b->rect.h, s->rounding, s->shadow, lg__col(LG_COL_SHADOW));
        lg__raised_lift(b->rect, lg__col(LG_COL_WINDOW), s->rounding, 0, 0);
    }
    lg__box_begin(b, lg__r(b->rect.x + bd, b->rect.y + bd, b->rect.w - 2 * bd, b->rect.h - 2 * bd), 0);
    c->ax_popup_mark[d] = c->nax_stack;         /* what it holds is inside the menu or list that opened it, or inside a popup node */
    lg__ax_push(owner >= 0 ? owner : lg__ax_add(LG_ROLE_POPUP, id, b->rect, 0, 0, 0));
    sv->ax_last = c->ax_last;
    c->pdepth++;
    return 1;
}
LGDEF void lg_open_popup(const char *name) { lg__open_popup(lg__id(name), lg__c.mx, lg__c.my, 0); }
LGDEF void lg_open_popup_at(const char *name, float x, float y) { lg__open_popup(lg__id(name), x, y, 0); }
/* a popup with its `popup` rules on, until lg_end_popup */
static int lg__styled_popup(unsigned int id, const char *name) {
    int open;
    if (!lg__c.sheet || !lg__popup_is_open(id)) return lg__begin_popup(id);
    lg__im_begin(LG__CSS_POPUP, id, name, 0, 0);
    open = lg__begin_popup(id);
    if (open) lg__im_mark(lg__c.box);
    else lg__im_end(0);
    return open;
}
LGDEF int lg_begin_popup(const char *name) { return lg__styled_popup(lg__id(name), name); }
LGDEF void lg_end_popup(void) {
    lg__ctx *c = &lg__c;
    lg__box *b = c->box;
    lg__saved *sv;
    LOGUIA_ASSERT(b && b->is_popup && c->pdepth > 0 && "lg_end_popup without a popup that returned 1");
    lg__box_end(b);
    lg__outliner(b->rect, c->style.border, lg__col(LG_COL_BORDER));
    sv = &c->saved[--c->pdepth];
    lg__ax_pop_to(c->ax_popup_mark[c->pdepth]);
    c->ax_last = sv->ax_last;
    c->box = sv->box; c->win = sv->win; c->layer = sv->layer; c->nids = sv->nids; c->nclips = sv->nclips;
    c->item_id = sv->item_id; c->item_rect = sv->item_rect;
    c->item_hovered = sv->item_hovered; c->item_pressed = sv->item_pressed; c->item_key = sv->item_key;
    lg__im_close(b);
}
LGDEF void lg_close_popup(void) { if (lg__c.pdepth > 0) lg__close_popups(lg__c.pdepth - 1); }
LGDEF void lg_close_popups(void) { lg__close_popups(0); }

static void lg__tooltip(const char *text) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *p, *e;
    float w = 0, h = 0, lh = lg__line_h(), x, y;
    int layer = c->layer;
    /* for screen readers: the description, or the name when the widget shows no words (an icon) */
    if (c->ax_on && c->ax_last >= 0) lg__ax_set_text(c->ax_last, c->ax_soff[c->ax_last * 4] ? 1 : 0, text, 0);
    if (!c->item_hovered || c->active) return;
    if (c->npopups && c->pdepth == 0) return;   /* behind an open popup: the popup is what matters now */
    for (p = text;; p = e + 1) {
        e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        w = lg__max(w, lg__text_w(p, e));
        h += lh;
        if (!*e) break;
    }
    w += 2 * s->padding_x; h += 2 * s->padding_y;
    x = lg__floor(lg__clamp(c->mx + 14, 0, lg__max(0, c->w - w)));
    y = lg__floor(c->my + 20 + h > c->h ? c->my - h - 6 : c->my + 20);
    c->layer = 0x7FFFFFF0;
    lg__add_overlay(lg__r(x, y, w, h));
    lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
    if (s->shadow > 0) {
        float sh = s->shadow * 0.6f;
        lg__add_overlay(lg__r(x - sh, y - sh * 0.75f, w + 2 * sh, h + 2 * sh));
        if (!c->painter) lg_draw_shadow(x, y + sh * 0.25f, w, h, s->rounding, sh, lg__col(LG_COL_SHADOW));
    }
    if (!lg__paint(LG_PART_TOOLTIP, lg__r(x, y, w, h), 0, 0, 0, 0, 1, 0)) {
        if (c->painter && s->shadow > 0) lg_draw_shadow(x, y + s->shadow * 0.15f, w, h, s->rounding, s->shadow * 0.6f, lg__col(LG_COL_SHADOW));
        lg__raised_lift(lg__r(x, y, w, h), lg__col(LG_COL_WINDOW), s->rounding, 0, 0);
        if (!s->material.bevel) lg__outliner(lg__r(x, y, w, h), s->border, lg__col(LG_COL_BORDER));
    }
    for (p = text, y += s->padding_y;; p = e + 1, y += lh) {
        e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        lg__text(x + s->padding_x, y, p, e, lg__col(LG_COL_TEXT));
        if (!*e) break;
    }
    lg__pop_clip();
    c->layer = layer;
}
LGDEF void lg_tooltip(const char *text) {
    if (!lg__c.sheet || !lg__c.item_hovered) { lg__tooltip(text); return; }    /* nothing will show */
    lg__im_begin(LG__CSS_TOOLTIP, 0, 0, 0, 0);
    lg__tooltip(text);
    lg__im_end(0);
}
/* -------- src/core/tables.c */
/* ---------------------------------------------------------------- tables */

static void lg__table_row_end(void) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    t->bottom = lg__max(t->row_y + lg__line_h() + 2 * c->style.padding_y, c->box->lay.max_y + c->style.padding_y);
    if (t->bg >= 0) c->v[t->bg + 2].y = c->v[t->bg + 3].y = t->bottom;      /* the row's background: now its height is known */
    t->bg = -1;
    while (t->ncellbg > 0) { int k = t->cellbg[--t->ncellbg]; c->v[k + 2].y = c->v[k + 3].y = t->bottom; }
    if (t->row == 0 && (t->flags & LG_TABLE_HEADER) && (t->flags & LG_TABLE_SORT)) {       /* headings that sort */
        unsigned int key = lg__hash("#sort", 5, t->id);
        int *sort = lg__state(key, 0), i, hov;
        float size = lg__line_h();
        for (i = 0; i < t->cols; i++) {
            lg__rect cell = lg__r(t->colx[i] + 4, t->row_y, t->colx[i + 1] - t->colx[i] - 8, t->bottom - t->row_y);
            if (lg__behavior(lg__hash(&i, (int)sizeof i, key), cell, &hov, 0)) *sort = (*sort >> 1) == i + 1 ? *sort ^ 1 : (i + 1) << 1;
            if (hov) lg__fill(cell, lg__col(LG_COL_BUTTON_HOVER));
            if ((*sort >> 1) == i + 1)
                lg__icon(*sort & 1 ? 0x25BC : 0x25B2, t->colx[i + 1] - size - 4, t->row_y + (t->bottom - t->row_y - size) / 2, size, lg__col(LG_COL_TEXT_DIM));
        }
    }
}
/* how far the user has dragged the line in front of column i */
static int *lg__table_shift(int i) { return lg__state(lg__hash(&i, (int)sizeof i, lg__hash("#col", 4, lg__c.table.id)), 0); }
LGDEF void lg_begin_table(const char *name, int columns, const float *widths, int flags) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    lg__layout *l;
    float total, fixed = 0, share;
    int i, shared = 0;
    LOGUIA_ASSERT(c->box && !t->on && "tables go inside a window, and not inside each other");
    LOGUIA_ASSERT(columns >= 1 && columns <= LOGUIA_MAX_COLUMNS && "raise LOGUIA_MAX_COLUMNS");
    lg__im_begin(LG__CSS_TABLE, lg__id(name), name, 0, 0);
    lg__im_mark(t);
    l = &c->box->lay;
    l->same_line = 0;
    t->colx[0] = l->x0 + l->indent;
    total = lg__max(0, l->x1 - t->colx[0]);
    for (i = 0; i < columns; i++) { if (widths && widths[i] > 0) fixed += widths[i]; else shared++; }
    share = shared ? lg__max(0, total - fixed) / (float)shared : 0;
    for (i = 0; i < columns; i++) t->colx[i + 1] = t->colx[i] + (widths && widths[i] > 0 ? widths[i] : share);
    for (i = 0; i <= columns; i++) t->colx[i] = lg__floor(t->colx[i]);
    t->id = lg__id(name);
    for (i = 1; i < columns && (flags & LG_TABLE_RESIZE); i++)
        t->colx[i] = lg__max(t->colx[i - 1] + 24, lg__min(t->colx[i] + (float)*lg__table_shift(i), t->colx[columns] - 24 * (float)(columns - i)));
    t->on = 1; t->cols = columns; t->col = t->row = t->bg = -1; t->ncellbg = 0; t->flags = flags;
    t->x0 = l->x0; t->x1 = l->x1; t->indent = l->indent;
    t->top = t->row_y = t->bottom = l->cy;
    lg_push_id_str(name);
    c->ax_table_mark = c->nax_stack;
    lg__ax_push(lg__ax_add(LG_ROLE_TABLE, t->id, lg__r(t->colx[0], t->top, t->colx[columns] - t->colx[0], 0), name, lg__label_end(name), 0));
    c->ax_cell_mark = c->nax_stack;
}
/* a box from x0 to x1 whose bottom is set when the row ends; returns where its vertices are */
static int lg__table_back(float x0, float x1, float y, unsigned int col) {
    unsigned int *ix, base;
    lg_vertex *v = lg__prim(4, 6, 0, &ix, &base);
    lg__vert(v, x0, y, lg__wu(), lg__wv(), col);     lg__vert(v + 1, x1, y, lg__wu(), lg__wv(), col);
    lg__vert(v + 2, x1, y, lg__wu(), lg__wv(), col); lg__vert(v + 3, x0, y, lg__wu(), lg__wv(), col);
    ix[0] = base; ix[1] = base + 1; ix[2] = base + 2; ix[3] = base; ix[4] = base + 2; ix[5] = base + 3;
    return (int)base;
}
/* ends the open cell, and the row too when `row` is set */
static void lg__table_leave(int row) {
    lg__table *t = &lg__c.table;
    if (t->col >= 0) {
        lg__pop_clip(); lg_pop_id();
        lg__im_hover(&t->col, lg__r(t->colx[t->col], t->row_y, t->colx[t->col + 1] - t->colx[t->col], lg__max(t->bottom, lg__c.box->lay.max_y) - t->row_y));
        lg__im_close(&t->col);
    }
    if (row && t->row >= 0) {
        lg__table_row_end();
        lg__im_hover(&t->row, lg__r(t->colx[0], t->row_y, t->colx[t->cols] - t->colx[0], t->bottom - t->row_y));
        lg__im_close(&t->row);
    }
}
LGDEF void lg_table_next(void) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__table *t = &c->table;
    lg__layout *l = &c->box->lay;
    lg__rect cl;
    int wraps;
    LOGUIA_ASSERT(t->on && "lg_table_next outside a table");
    lg__ax_pop_to(c->ax_cell_mark);
    wraps = t->col + 1 == t->cols || t->row < 0;
    lg__table_leave(wraps);
    t->col++;
    if (wraps) {                                    /* a new row */
        int bg = (t->flags & LG_TABLE_HEADER) && t->row < 0 ? (c->style.material.bevel > 1 ? LG_COL_BUTTON : LG_COL_TITLE) : (t->flags & LG_TABLE_STRIPES) && !(t->row & 1) ? LG_COL_HOVER : -1;
        unsigned int col;
        t->col = 0; t->row++; t->row_y = t->bottom;
        col = bg >= 0 ? lg__col(bg) : 0;
        lg__im_begin(LG__CSS_TR, lg__hash(&t->row, (int)sizeof t->row, t->id), 0, 0, 0);
        lg__im_mark(&t->row);
        if (c->sheet && (c->style.colors[LG_COL_FRAME] & 255)) col = c->style.colors[LG_COL_FRAME];
        if (col & 255) t->bg = lg__table_back(t->colx[0], t->colx[t->cols], t->row_y, col);
        if ((t->flags & LG_TABLE_BORDERS) && t->row > 0)
            lg__fill(lg__r(t->colx[0], t->row_y, t->colx[t->cols] - t->colx[0], s->border), lg__col(LG_COL_BORDER));
    }
    if (c->sheet) {
        int k = t->row * t->cols + t->col;
        lg__im_begin(t->row == 0 && (t->flags & LG_TABLE_HEADER) ? LG__CSS_TH : LG__CSS_TD, lg__hash(&k, (int)sizeof k, t->id ^ 0x7Du), 0, 0, 0);
        lg__im_mark(&t->col);
        if ((c->style.colors[LG_COL_FRAME] & 255) && t->ncellbg < LOGUIA_MAX_COLUMNS)
            t->cellbg[t->ncellbg++] = lg__table_back(t->colx[t->col], t->colx[t->col + 1], t->row_y, c->style.colors[LG_COL_FRAME]);
    }
    l->x0 = t->colx[t->col] + s->padding_x; l->x1 = t->colx[t->col + 1] - s->padding_x; l->indent = 0;
    l->cy = t->row_y + s->padding_y;
    l->same_line = l->has_item = 0;
    cl = lg__seen();
    lg__push_clip(lg__r(t->colx[t->col], cl.y, t->colx[t->col + 1] - t->colx[t->col], cl.h));
    lg_push_id(t->row * t->cols + t->col);          /* the same label may be used in every cell */
    if (c->ax_on) {
        int k = t->row * t->cols + t->col;
        int head = t->row == 0 && (t->flags & LG_TABLE_HEADER);
        lg__ax_push(lg__ax_add(head ? LG_ROLE_COLUMN_HEADER : LG_ROLE_CELL, lg__hash(&k, (int)sizeof k, t->id ^ 0xCE11u),
                               lg__r(t->colx[t->col], t->row_y, t->colx[t->col + 1] - t->colx[t->col], lg__line_h() + 2 * s->padding_y), 0, 0, 0));
        if (c->ax_last >= 0) { c->ax[c->ax_last].row = t->row; c->ax[c->ax_last].column = t->col; }
    }
}
LGDEF void lg_end_table(void) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    lg__layout *l = &c->box->lay;
    int i;
    LOGUIA_ASSERT(t->on && "lg_end_table without lg_begin_table");
    lg__ax_pop_to(c->ax_table_mark);
    lg__table_leave(1);
    for (i = 1; i < t->cols && (t->flags & LG_TABLE_RESIZE); i++) {         /* the lines between columns can be dragged */
        int hov, held, *shift = lg__table_shift(i);
        lg__behavior(lg__hash(&i, (int)sizeof i, lg__hash("#line", 5, t->id)), lg__r(t->colx[i] - 3, t->top, 7, t->bottom - t->top), &hov, &held);
        if (c->item_pressed) c->grab_x = c->mx - (float)*shift;
        else if (held) *shift = (int)(c->mx - c->grab_x);
        if (hov || held) lg__fill(lg__r(t->colx[i] - 1, t->top, 3, t->bottom - t->top), lg__col(LG_COL_ACCENT));
    }
    lg_pop_id();
    if (t->flags & LG_TABLE_BORDERS) {
        lg__outline(lg__r(t->colx[0], t->top, t->colx[t->cols] - t->colx[0], t->bottom - t->top), c->style.border, lg__col(LG_COL_BORDER));
        for (i = 1; i < t->cols; i++) lg__fill(lg__r(t->colx[i], t->top, c->style.border, t->bottom - t->top), lg__col(LG_COL_BORDER));
    }
    l->x0 = t->x0; l->x1 = t->x1; l->indent = t->indent;
    l->line_y = t->top; l->line_h = t->bottom - t->top; l->line_x = t->colx[t->cols];
    l->cy = t->bottom + c->style.spacing_y;
    l->max_x = lg__max(l->max_x, t->colx[t->cols]);
    l->max_y = lg__max(l->max_y, t->bottom);
    l->same_line = 0; l->has_item = 1;
    t->on = 0;
    lg__im_close(t);
}
LGDEF int lg_table_sort(int *column, int *descending) {
    int v;
    LOGUIA_ASSERT(lg__c.table.on && "lg_table_sort outside a table");
    v = *lg__state(lg__hash("#sort", 5, lg__c.table.id), 0);
    if (column) *column = (v >> 1) - 1;
    if (descending) *descending = v & 1;
    return v != 0;
}
/* -------- src/core/text.c */
/* ---------------------------------------------------------------- text */

static void lg__text_colored(unsigned int id, unsigned int rgba, const char *text) {
    const char *s = text;
    lg__rect all = lg__r(0, 0, 0, 0);
    int first = 1;
    for (;;) {                                  /* one layout line per line of text */
        const char *e = strchr(s, '\n');
        lg__rect r;
        if (!e) e = s + strlen(s);
        r = lg__place(lg__text_w(s, e), lg__line_h());
        lg__text(r.x, r.y, s, e, rgba);
        if (first) all = r;
        else { all.w = lg__max(all.w, r.x + r.w - all.x); all.h = r.y + r.h - all.y; }
        first = 0;
        if (!*e) break;
        s = e + 1;
    }
    lg__ax_add(LG_ROLE_LABEL, id, all, text, 0, 0);
}
LGDEF void lg_text_colored(unsigned int rgba, const char *text) { lg__text_colored(0, rgba, text); }
LGDEF void lg_text(const char *text) {
    lg__im_begin(LG_NODE_LABEL, 0, text, 0, 0);
    lg_text_colored(lg__col(LG_COL_TEXT), text);
    lg__im_end(0);
}

#ifndef LOGUIA_NO_STDIO
LGDEF void lg_textf(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    lg_text(buf);
}
#endif

/* where a line that may be at most max_w wide has to stop; *next is where the following one starts */
static const char *lg__wrap(const char *s, float max_w, const char **next) {
    const char *p = s, *space = 0;
    float w = 0, sc = lg__fs();
    while (*p && *p != '\n') {
        unsigned int cp;
        const char *q = lg__utf8(p, p + 4, &cp);
        float gw = lg__adv(lg__glyph(cp), cp) * sc;
        if (w + gw > max_w && p > s) {
            if (space) { *next = space + 1; return space; }     /* break at the last space */
            *next = p;                                          /* one very long word: cut it */
            return p;
        }
        if (cp == ' ') space = p;
        w += gw;
        p = q;
    }
    *next = *p ? p + 1 : p;
    return p;
}
static void lg__text_wrapped(unsigned int id, const char *text) {
    float max_w = lg__max(lg_available_width(), 20), lh = lg__line_h(), y;
    const char *s = text, *next, *e;
    int lines = 0;
    lg__rect r;
    do { lg__wrap(s, max_w, &next); lines++; s = next; } while (*s);
    r = lg__place(max_w, lh * lines);
    lg__ax_add(LG_ROLE_LABEL, id, r, text, 0, 0);
    for (s = text, y = r.y; lines-- > 0; s = next, y += lh) {
        e = lg__wrap(s, max_w, &next);
        lg__text(r.x, y, s, e, lg__col(LG_COL_TEXT));
    }
}
LGDEF void lg_text_wrapped(const char *text) {
    lg__im_begin(LG_NODE_WRAPPED_LABEL, 0, text, 0, 0);
    lg__text_wrapped(0, text);
    lg__im_end(0);
}
/* -------- src/core/widgets.c */
/* ---------------------------------------------------------------- widgets */

/* text after a field or a slider: "the label" */
static void lg__label_after(lg__rect r, const char *label) {
    const char *e = lg__label_end(label);
    if (e > label) lg__text(r.x + r.w + lg__c.style.spacing_x, r.y + lg__floor((r.h - lg__line_h()) / 2), label, e, lg__col(LG_COL_TEXT));
}
/* fields leave room on the right for their label, when they have one */
static float lg__field_width(const char *label) {
    const char *e = lg__label_end(label);
    float avail = lg_available_width();
    if (lg__c.next_w != 0 || e == label) return lg__width(0);
    return lg__max(40, lg__min(avail * 0.65f, avail - lg__text_w(label, e) - lg__c.style.spacing_x));
}

static int lg__button(unsigned int id, const char *label) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    float tw = lg__text_w(label, e);
    lg__rect r = lg__place(lg__width(tw + 2 * s->padding_x), lg__line_h() + 2 * s->padding_y);
    int hov, held, clicked = lg__widget(id, r, &hov, &held), down = held && hov;
    float hot = lg__hot(id, hov || held), sink = down ? s->material.press : 0;
    lg__ax_add(LG_ROLE_BUTTON, id, r, label, e, LG_ACCESS_FOCUSABLE | (down ? LG_ACCESS_PRESSED : 0));
    if (!lg__paint(LG_PART_BUTTON, r, hot, down, lg__c.nav_show && lg__c.nav_id == id, 0, 0, 0))
        lg__raised(r, down ? lg__col(LG_COL_BUTTON_ACTIVE) : lg_mix(lg__col(LG_COL_BUTTON), lg__col(LG_COL_BUTTON_HOVER), hot),
                   lg__part_round(r.h), down);
    lg__push_clip(r);
    lg__text(r.x + lg__max(s->padding_x, (r.w - tw) / 2), r.y + lg__floor((r.h - lg__line_h()) / 2) + sink, label, e, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__ring(r);
    return clicked;
}
LGDEF int lg_button(const char *label) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_BUTTON, id, label, 0, 0);
    result = lg__button(id, label);
    lg__im_end(0);
    return result;
}

static int lg__checkbox(unsigned int id, const char *label, int *value) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    float size = lg__line_h(), rad = lg__min(s->rounding, 3);
    lg__rect r = lg__place(size + (e > label ? s->spacing_x + lg__text_w(label, e) : 0), size), box = lg__r(r.x, r.y, size, size);
    int hov, clicked = lg__widget(id, r, &hov, 0);
    float hot = lg__hot(id, hov);
    if (clicked) *value = !*value;
    lg__ax_add(LG_ROLE_CHECKBOX, id, r, label, e, LG_ACCESS_FOCUSABLE | LG_ACCESS_CHECKABLE | (*value ? LG_ACCESS_CHECKED : 0));
    if (!lg__paint(LG_PART_CHECKBOX, box, hot, 0, lg__c.nav_show && lg__c.nav_id == id, *value, 0, (float)*value)) {
        lg__sunken(box, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), hot), rad);
        lg__field_edge(box, rad, lg_mix(lg__col(LG_COL_BORDER), lg__col(LG_COL_ACCENT), hot));
        if (*value) lg__icon(0x2713, box.x, box.y, size, lg__col(LG_COL_ACCENT));
    }
    lg__text(r.x + size + s->spacing_x, r.y, label, e, lg__col(LG_COL_TEXT));
    lg__ring(box);
    return clicked;
}
LGDEF int lg_checkbox(const char *label, int *value) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_CHECKBOX, id, label, 0, 0);
    result = lg__checkbox(id, label, value);
    lg__im_end(*value != 0);
    return result;
}

static int lg__edit(unsigned int id, const char *label, char *buf, int cap, int flags, float pw, float ph, const lg__rect *at);

/* numbers to text and back, without <stdio.h> */
static int lg__itoa(unsigned int v, char *out) {
    char tmp[12];
    int n = 0, len = 0;
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v > 0);
    while (n > 0) out[len++] = tmp[--n];
    out[len] = 0;
    return len;
}
static int lg__itoa_signed(int v, char *out) {
    int n = v < 0;
    if (n) out[0] = '-';
    return n + lg__itoa(v < 0 ? 0u - (unsigned int)v : (unsigned int)v, out + n);
}
static int lg__ftoa(float v, int decimals, char *out) {
    unsigned int scale = 1, whole, i;
    double a = v < 0 ? -(double)v : (double)v;
    int n = 0, d;
    for (d = 0; d < decimals; d++) scale *= 10;
    a = a * scale + 0.5;
    if (!(a < 4e9)) a = 4e9;
    whole = (unsigned int)a;
    if (v < 0 && whole) out[n++] = '-';
    n += lg__itoa(whole / scale, out + n);
    if (decimals) {
        out[n++] = '.';
        for (i = scale / 10; i > 0; i /= 10) out[n++] = (char)('0' + whole / i % 10);
    }
    out[n] = 0;
    return n;
}
static float lg__atof(const char *s) {
    float v = 0, f = 0.1f;
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    for (; *s >= '0' && *s <= '9'; s++) v = v * 10 + (float)(*s - '0');
    if (*s == '.' || *s == ',') for (s++; *s >= '0' && *s <= '9'; s++, f *= 0.1f) v += (float)(*s - '0') * f;
    return neg ? -v : v;
}

static int lg__slider(unsigned int id, const char *label, float *value, float lo, float hi, int whole) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__rect r = lg__place(lg__field_width(label), lg__line_h() + 2 * s->padding_y), knob;
    float grab = 8, in = 2, span = r.w - 2 * in - grab, t, old = *value, tw;
    int hov, held, clicked, n;
    char buf[32];

    if (c->nax_do && lg__ax_take(id, LG_ACCESS_SET_VALUE, &t, 0)) {     /* a screen reader set it */
        if (whole) t = lg__floor(t + 0.5f);
        *value = lo < hi ? lg__clamp(t, lo, hi) : lg__clamp(t, hi, lo);
    }
    if (c->num_id == id) {          /* the number is being typed: the slider is a text field for now */
        int fresh = c->num_frame == c->frame - 1, shown = 0, cancel = !c->num[0];
        if (fresh && c->focus == id) {
            lg__edit(id, label, c->num, (int)sizeof c->num, 0, 0, 0, &r);
            lg__label_after(r, label);
            c->num_frame = c->frame;
            if (c->focus == id) return 0;
            cancel = c->key_pressed[LG_KEY_ESCAPE] || !c->num[0];
            shown = 1;
        }
        c->num_id = 0;              /* Enter, Tab or a click somewhere else: the number is taken. Escape: it is not */
        if (fresh && !cancel) {
            float v = lg__atof(c->num);
            if (whole) v = lg__floor(v + 0.5f);
            *value = lo < hi ? lg__clamp(v, lo, hi) : lg__clamp(v, hi, lo);
        }
        if (shown) return *value != old;
    }

    clicked = lg__widget(id, r, &hov, &held);
    n = lg__ftoa(*value, whole ? 0 : 2, buf);
    tw = lg__text_w(buf, buf + n);
    /* a press on the number waits: a click types a number, a drag slides as usual */
    if (c->item_pressed) c->num_wait = lg__in(lg__r(r.x + (r.w - tw) / 2 - 4, r.y, tw + 8, r.h), c->mx, c->my) ? id : 0;
    if (c->num_wait == id && held && lg__far(3)) c->num_wait = 0;
    if (c->item_key || (clicked && c->num_wait == id)) {
        memcpy(c->num, buf, (size_t)n + 1);
        c->num_id = id; c->num_frame = c->frame; c->num_wait = 0;
        c->focus = id; c->focus_seen = c->focus_keep = 1;
        c->edit_multi = 0; c->edit_scroll = 0; c->sel = 0; c->caret = n;      /* everything selected: typing replaces it */
    } else if (held && c->num_wait != id && span > 0) {
        t = lg__clamp((c->mx - r.x - in - grab / 2) / span, 0, 1);
        *value = lo + t * (hi - lo);
        if (whole) *value = lg__floor(*value + 0.5f);
    }
    if (c->nav_show && c->nav_id == id) {       /* the arrow keys move it by a hundredth, or by one */
        float step = whole ? (hi > lo ? 1.0f : -1.0f) : (hi - lo) / 100;
        *value += step * (float)(c->key_pressed[LG_KEY_RIGHT] - c->key_pressed[LG_KEY_LEFT]);
        *value = lo < hi ? lg__clamp(*value, lo, hi) : lg__clamp(*value, hi, lo);
    }
    t = hi != lo ? lg__clamp((*value - lo) / (hi - lo), 0, 1) : 0;
    /* the handle stays inside the frame, so its corners never stick out of the frame's round ones */
    knob = lg__r(r.x + in + lg__floor(t * lg__max(span, 0)), r.y + in, grab, r.h - 2 * in);
    if (!lg__paint(LG_PART_SLIDER, r, lg__hot(id, hov || held), held, c->nav_show && c->nav_id == id, 0, 0, t)) {
        lg__sunken(r, lg__col(hov || held ? LG_COL_FRAME_HOVER : LG_COL_FRAME), s->rounding);
        if (s->material.bevel < 2)
            lg__fill_round(lg__r(r.x, r.y, knob.x + grab / 2 - r.x, r.h), (lg__col(LG_COL_ACCENT) & 0xFFFFFF00u) | 0x50, s->rounding, 9);   /* the filled part, see-through */
        lg__field_edge(r, s->rounding, lg__col(held ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    if (lg__paint(LG_PART_SLIDER_KNOB, knob, lg__hot(id, hov || held), held, c->nav_show && c->nav_id == id, 0, 0, t)) ;
    else if (s->material.bevel > 1)             /* a grey block, raised like a button */
        lg__raised_lift(lg__r(knob.x - 2, r.y, knob.w + 4, r.h), lg__col(held ? LG_COL_BUTTON_ACTIVE : hov ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON), 0, 0, 0);
    else if (s->material.bevel || (s->material.sheen_top & 255) || (s->material.highlight & 255))
        lg__raised_lift(knob, lg__col(LG_COL_ACCENT), lg__max(0, s->rounding - in), held, 0);
    else
        lg__fill_round(knob, lg__col(LG_COL_ACCENT), lg__max(0, s->rounding - in), 15);
    n = lg__ftoa(*value, whole ? 0 : 2, buf);
    if (lg__ax_add(LG_ROLE_SLIDER, id, r, label, lg__label_end(label), LG_ACCESS_FOCUSABLE) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->value = *value; a->min = lo < hi ? lo : hi; a->max = lo < hi ? hi : lo;
        a->step = whole ? 1 : (a->max - a->min) / 100;
        lg__ax_set_text(c->ax_last, 2, buf, buf + n);
    }
    lg__push_clip(r);
    lg__text(r.x + (r.w - lg__text_w(buf, buf + n)) / 2, r.y + s->padding_y, buf, buf + n, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__label_after(r, label);
    lg__ring(r);
    return *value != old;
}
LGDEF int lg_slider(const char *label, float *value, float lo, float hi) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_SLIDER, id, label, 0, 0);
    result = lg__slider(id, label, value, lo, hi, 0);
    lg__im_end(0);
    return result;
}
LGDEF int lg_slider_int(const char *label, int *value, int lo, int hi) {
    float v = (float)*value;
    unsigned int id = lg__id(label);
    int changed;
    lg__im_begin(LG_NODE_SLIDER, id, label, 0, 0);
    changed = lg__slider(id, label, &v, (float)lo, (float)hi, 1);
    lg__im_end(0);
    *value = (int)v;
    return changed;
}

static void lg__progress(unsigned int id, float fraction, const char *text) {
    lg_style *s = &lg__c.style;
    lg__rect r = lg__place(lg__width(0), lg__line_h() + 2 * s->padding_y);
    if (lg__ax_add(LG_ROLE_PROGRESS, id, r, 0, 0, 0) >= 0) {
        lg__c.ax[lg__c.ax_last].value = lg__clamp(fraction, 0, 1); lg__c.ax[lg__c.ax_last].max = 1;
        if (text) lg__ax_set_text(lg__c.ax_last, 2, text, 0);
    }
    if (!lg__paint(LG_PART_PROGRESS, r, 0, 0, 0, 0, 0, lg__clamp(fraction, 0, 1))) {
        lg__sunken(r, lg__col(LG_COL_FRAME), lg__part_round(r.h));
        lg__field_edge(r, lg__part_round(r.h), lg__col(LG_COL_BORDER));
    }
    if (fraction > 0) {
        lg__rect done = lg__r(r.x, r.y, lg__max(lg__floor(r.w * lg__clamp(fraction, 0, 1)), lg__min(r.w, 2 * lg__part_round(r.h))), r.h);
        if (!lg__paint(LG_PART_PROGRESS_FILL, done, 0, 0, 0, 0, 0, lg__clamp(fraction, 0, 1)))
            lg__raised_lift(done, lg__col(LG_COL_ACCENT), lg__part_round(r.h), 0, 0);
    }
    if (text) {
        float tx = r.x + (r.w - lg_text_width(text)) / 2, filled = r.w * lg__clamp(fraction, 0, 1);
        lg__push_clip(lg__r(r.x + filled, r.y, r.w - filled, r.h));
        lg__text(tx, r.y + s->padding_y, text, text + strlen(text), lg__col(LG_COL_TEXT));
        lg__pop_clip();
        lg__push_clip(lg__r(r.x, r.y, filled, r.h));     /* over the fill: whichever of the two text colours stands out more on it */
        lg__text(tx, r.y + s->padding_y, text, text + strlen(text), lg__on(lg__col(LG_COL_ACCENT)));
        lg__pop_clip();
    }
}
LGDEF void lg_progress(float fraction, const char *text) {
    lg__im_begin(LG_NODE_PROGRESS, 0, text, 0, 0);
    lg__progress(0, fraction, text);
    lg__im_end(0);
}

LGDEF void lg_image(void *texture, float w, float h) {
    lg__rect r;
    lg__im_begin(LG__CSS_IMAGE, 0, 0, 0, 0);
    r = lg__place(w, h);
    lg__ax_add(LG_ROLE_IMAGE, 0, r, 0, 0, 0);
    lg__quad(r.x, r.y, r.w, r.h, 0, 0, 1, 1, 0xFFFFFFFF, texture);
    lg__im_end(0);
}

/* a full-width row: used by selectables, tree nodes and headers. natural: the width it really
   needs, which is what a popup sizes itself by */
static lg__rect lg__row(unsigned int id, float natural, int selected, int base_col, int *hov, int *clicked) {
    lg__layout *l = &lg__c.box->lay;
    lg__rect r;
    float max_x = l->max_x;
    l->same_line = 0;
    r = lg__place(l->x1 - l->x0 - l->indent, lg__line_h() + lg__c.style.padding_y);
    l->max_x = lg__max(max_x, r.x + natural);
    *clicked = lg__widget(id, r, hov, 0);
    if (selected < 0) selected = lg__c.style.material.menu_lit && *hov;      /* a menu row, lit like a selected one if the look says so */
    if (base_col >= 0) lg__fillr(r, lg__col(base_col));
    if (selected) lg__fillr(r, lg__col(LG_COL_SELECTED));
    else if (*hov) lg__fillr(r, lg__col(LG_COL_HOVER));
    lg__c.row_lit = selected != 0;
    return r;
}
/* the colour of text on the last row */
static unsigned int lg__row_text(void) { return lg__col(lg__c.row_lit ? LG_COL_SELECTED_TEXT : LG_COL_TEXT); }

static int lg__ax_expand_popup(unsigned int id, unsigned int popup, int open, float x, float y, float width) {
    float requested;
    if (!lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) return 0;
    if (requested && !open) lg__open_popup(popup, x, y, width);
    if (!requested && open) lg__close_popups(lg__c.pdepth);
    return 1;
}

static int lg__selectable(unsigned int id, const char *label, int selected) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    int hov, clicked;
    int in_menu = lg__ax_parent_role() == LG_ROLE_MENU || lg__ax_parent_role() == LG_ROLE_POPUP;
    lg__rect r = lg__row(id, lg__text_w(label, e) + 2 * s->padding_x, selected ? 1 : in_menu ? -1 : 0, -1, &hov, &clicked);
    lg__ax_add(in_menu ? LG_ROLE_MENU_ITEM : LG_ROLE_LIST_ITEM, lg__c.item_id, r, label, e,
               LG_ACCESS_FOCUSABLE | (in_menu ? 0 : LG_ACCESS_SELECTABLE) | (selected ? LG_ACCESS_SELECTED : 0));
    lg__push_clip(r);
    lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
    lg__pop_clip();
    lg__ring(r);
    if (clicked && lg__c.win && lg__c.win->is_popup) lg_close_popup();       /* picking from a menu closes it */
    return clicked;
}
LGDEF int lg_selectable(const char *label, int selected) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_SELECTABLE, id, label, 0, 0);
    result = lg__selectable(id, label, selected);
    lg__im_end(selected);
    return result;
}

LGDEF int lg_begin_menu_bar(void) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__box *b;
    lg__rect strip;
    float h = lg__line_h() + 2 * s->padding_y;
    LOGUIA_ASSERT(!c->in_bar && "lg_begin_menu_bar inside a menu bar");
    c->main_bar = !c->box;
    lg__im_begin(LG__CSS_MENUBAR, 0, 0, 0, 0);
    if (c->main_bar) {          /* the main menu bar is a window that is nothing but its bar */
        lg__begin_window(0, "##mainmenu", 0, 0, 0, h, LG_WINDOW_NO_TITLE | LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE | LG_WINDOW_NO_SCROLL | LG_WINDOW_NO_BACKGROUND | LG__WINDOW_BAR);
        c->bar_frame = c->frame; c->bar_h = h;
    }
    b = c->box;
    LOGUIA_ASSERT(b->is_window && !b->is_popup && "a menu bar goes right after lg_begin, not into a panel or a popup");
    b->bar = c->frame;          /* the window keeps room for the bar from the next frame on */
    if (b->bar_h <= 0 || b->hidden) { lg__im_end(0); return 0; }
    strip = lg__r(b->inner.x, b->bar_y, b->inner.w, b->bar_h);
    c->bar_lay = b->lay;
    lg__push_clip_raw(strip);
    if (c->style.material.bevel > 1) lg__fill(strip, lg__col(LG_COL_WINDOW));      /* the bar is part of the window's face */
    else {
        lg__fill(strip, lg__col(LG_COL_TITLE));
        lg__fill(lg__r(strip.x, strip.y + strip.h - 1, strip.w, 1), lg__col(LG_COL_BORDER));
    }
    memset(&b->lay, 0, sizeof b->lay);
    b->lay.x0 = b->lay.max_x = strip.x; b->lay.x1 = strip.x + strip.w;
    b->lay.cy = b->lay.max_y = strip.y;
    c->in_bar = 1;
    c->ax_bar_mark = c->nax_stack;
    if (!c->main_bar) lg__ax_push(lg__ax_add(LG_ROLE_MENU_BAR, lg__hash("#menubar", 8, b->id), strip, 0, 0, 0));
    lg__im_mark(&c->bar_lay);
    return 1;
}
LGDEF void lg_end_menu_bar(void) {
    lg__ctx *c = &lg__c;
    LOGUIA_ASSERT(c->in_bar && c->box && !c->box->is_popup && "lg_end_menu_bar without lg_begin_menu_bar (or a menu was left open)");
    c->box->lay = c->bar_lay;
    lg__pop_clip();
    lg__ax_pop_to(c->ax_bar_mark);
    c->in_bar = 0;
    if (c->main_bar) lg_end();
    c->main_bar = 0;
    lg__im_close(&c->bar_lay);
}
LGDEF int lg_begin_menu(const char *label) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *e = lg__label_end(label);
    unsigned int id = lg__id(label), pid = lg__hash("#popup", 6, id);
    float tw;
    int hov, clicked, open = lg__popup_is_open(pid);
    lg__rect r;
    lg__im_begin(LG__CSS_MENU, id, label, 0, 0);
    tw = lg__text_w(label, e);
    LOGUIA_ASSERT(c->box && "menus go into a menu bar or a popup");
    if (c->in_bar && !c->box->is_popup) {           /* in the bar: a word that opens the menu under it */
        lg__layout *l = &c->box->lay;
        float gap = s->spacing_x;
        s->spacing_x = 0;
        if (l->has_item) l->same_line = 1;
        r = lg__place(tw + 2 * s->padding_x, c->box->bar_h - 1);
        s->spacing_x = gap;
        lg__widget(id, r, &hov, 0);
        if (open) lg__fill(r, lg__col(LG_COL_SELECTED));
        else if (hov) lg__fill(r, lg__col(LG_COL_HOVER));
        lg__text(r.x + s->padding_x, r.y + s->padding_y, label, e, lg__col(open ? LG_COL_SELECTED_TEXT : LG_COL_TEXT));
        lg__ring(r);
        /* a press opens it (a press on an open one has just closed it); with a menu open, moving over the next word is enough */
        if (lg__ax_expand_popup(id, pid, open, r.x, r.y + r.h + 1, 0)) {
            if (lg__popup_is_open(pid)) c->menu_pid = pid;
        } else if (((c->item_pressed || c->item_key) && !open && c->popup_closed != pid) ||
                   (hov && !open && lg__popup_is_open(c->menu_pid))) {
            lg__open_popup(pid, r.x, r.y + r.h + 1, 0);
            c->menu_pid = pid;
        }
    } else {                                        /* in a menu: a row with an arrow, the menu opens beside it */
        r = lg__row(id, tw + 2 * s->padding_x + lg__line_h(), open ? 1 : -1, -1, &hov, &clicked);
        lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
        lg__icon(0x25B6, r.x + r.w - r.h, r.y, r.h, c->row_lit ? lg__row_text() : lg__col(LG_COL_TEXT_DIM));
        lg__ring(r);
        if (!lg__ax_expand_popup(id, pid, open, r.x + r.w + 2, r.y - s->padding_y - 2, 0) &&
            (hov || clicked) && !open) lg__open_popup(pid, r.x + r.w + 2, r.y - s->padding_y - 2, 0);
    }
    open = lg__popup_is_open(pid);
    c->ax_popup_owner = lg__ax_add(LG_ROLE_MENU, id, r, label, e,
                                   LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | LG_ACCESS_HAS_POPUP | (open ? LG_ACCESS_EXPANDED : 0));
    lg__im_end(open);
    return lg__styled_popup(pid, label);
}
LGDEF void lg_end_menu(void) { lg_end_popup(); }
static int lg__menu_item(const char *label, const char *shortcut, int checked) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *e = lg__label_end(label);
    float sw = shortcut ? lg_text_width(shortcut) : 0, mark = lg__line_h(), x;
    int hov, clicked;
    lg__rect r = lg__row(lg__id(label), lg__text_w(label, e) + 2 * s->padding_x + (sw > 0 ? sw + 2 * s->padding_x : 0) + (checked ? mark : 0), -1, -1, &hov, &clicked);
    x = r.x + r.w - s->padding_x;
    if (lg__ax_add(checked ? LG_ROLE_CHECK_MENU_ITEM : LG_ROLE_MENU_ITEM, c->item_id, r, label, e,
                   LG_ACCESS_FOCUSABLE | (checked ? LG_ACCESS_CHECKABLE | LG_ACCESS_CHECKED : 0)) >= 0 && shortcut)
        lg__ax_set_text(c->ax_last, 3, shortcut, 0);
    lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
    if (checked) { x -= mark; lg__icon(0x2713, x, r.y + (r.h - mark) / 2, mark, c->row_lit ? lg__row_text() : lg__col(LG_COL_ACCENT)); }
    if (shortcut) lg__text(x - sw, r.y + lg__floor(s->padding_y / 2), shortcut, shortcut + strlen(shortcut), c->row_lit ? lg__row_text() : lg__col(LG_COL_TEXT_DIM));
    lg__ring(r);
    if (hov && c->npopups > c->pdepth) lg__close_popups(c->pdepth);     /* a menu that was open beside another row closes */
    if (clicked) lg__close_popups(0);                                   /* picking closes the whole menu */
    return clicked;
}
LGDEF int lg_menu_item(const char *label, const char *shortcut, int checked) {
    int result;
    lg__im_begin(LG__CSS_MENUITEM, lg__id(label), label, 0, 0);
    result = lg__menu_item(label, shortcut, checked);
    lg__im_end(checked);
    return result;
}

static int lg__tree_begin(unsigned int id, const char *label, int flags, int *open) {
    lg__ctx *c = &lg__c;
    const char *e = lg__label_end(label);
    int leaf = flags & LG_TREE_LEAF, hov, clicked;
    float size = lg__line_h() + c->style.padding_y;
    float requested;
    lg__rect r = lg__row(id, size + 2 + lg__text_w(label, e) + c->style.padding_x, flags & LG_TREE_SELECTED, -1, &hov, &clicked);
    if (clicked && !leaf && (c->item_key || !(flags & LG_TREE_OPEN_ON_ARROW) || c->mx < r.x + size)) *open = !*open;
    if (!leaf && c->nav_show && c->nav_id == id) {      /* Right opens, Left closes */
        if (c->key_pressed[LG_KEY_RIGHT]) *open = 1;
        if (c->key_pressed[LG_KEY_LEFT]) *open = 0;
    }
    if (!leaf && lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) *open = requested != 0;
    if (lg__ax_add(LG_ROLE_TREE_ITEM, id, r, label, e, LG_ACCESS_FOCUSABLE |
                   ((flags & LG_TREE_SELECTED) ? LG_ACCESS_SELECTABLE | LG_ACCESS_SELECTED : 0) |
                   (leaf ? 0 : LG_ACCESS_EXPANDABLE | (*open ? LG_ACCESS_EXPANDED : 0))) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->level = a->parent >= 0 && c->ax[a->parent].role == LG_ROLE_TREE_ITEM ? c->ax[a->parent].level + 1 : 1;
    }
    if (leaf) lg__fill(lg__r(r.x + lg__floor(size / 2) - 2, r.y + lg__floor(size / 2) - 2, 4, 4), lg__col(LG_COL_TEXT_DIM));
    else lg__icon(*open ? 0x25BC : 0x25B6, r.x, r.y, size, lg__col(LG_COL_TEXT_DIM));
    lg__push_clip(r);
    lg__text(r.x + size + 2, r.y + lg__floor(c->style.padding_y / 2), label, e, lg__row_text());
    lg__pop_clip();
    lg__ring(r);
    if (leaf || !*open) return 0;
    lg_indent(0);
    lg__push(id);
    lg__ax_push(c->ax_last);            /* its children are inside it */
    return 1;
}
LGDEF int lg_tree_begin(const char *label, int flags) {
    unsigned int id = lg__id(label);
    int *open = lg__state(id, (flags & LG_TREE_DEFAULT_OPEN) != 0), result;
    lg__im_begin(LG_NODE_TREE, id, label, 0, 0);
    result = lg__tree_begin(id, label, flags, open);
    if (result) lg__im_mark((const void *)(size_t)lg__c.nids);
    else lg__im_end(0);
    return result;
}
LGDEF void lg_tree_end(void) { lg__im_close((const void *)(size_t)lg__c.nids); lg_unindent(0); lg_pop_id(); lg__ax_pop_to(lg__c.nax_stack - 1); }

static int lg__header(const char *label, int default_open) {
    const char *e = lg__label_end(label);
    unsigned int id = lg__id(label);
    int hov, clicked, *open = lg__state(id, default_open);
    float size = lg__line_h() + lg__c.style.padding_y;
    float requested;
    lg__rect r = lg__row(id, size + 2 + lg__text_w(label, e) + lg__c.style.padding_x, 0, LG_COL_BUTTON, &hov, &clicked);
    if (clicked) *open = !*open;
    if (lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) *open = requested != 0;
    lg__ax_add(LG_ROLE_EXPANDER, id, r, label, e, LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | (*open ? LG_ACCESS_EXPANDED : 0));
    lg__icon(*open ? 0x25BC : 0x25B6, r.x, r.y, r.h, lg__col(LG_COL_TEXT));
    lg__push_clip(r);
    lg__text(r.x + r.h + 2, r.y + lg__floor(lg__c.style.padding_y / 2), label, e, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__ring(r);
    return *open;
}
LGDEF int lg_header(const char *label, int default_open) {
    int open;
    lg__im_begin(LG__CSS_HEADER, lg__id(label), label, 0, 0);
    open = lg__header(label, default_open);
    lg__im_end(open);
    return open;
}

LGDEF int lg_begin_combo(const char *label, const char *preview) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    unsigned int id = lg__id(label), pid = lg__hash("#popup", 6, id);
    lg__rect r;
    int hov, open = lg__popup_is_open(pid), pressed;
    lg__im_begin(LG__CSS_COMBO, id, label, 0, 0);
    r = lg__place(lg__field_width(label), lg__line_h() + 2 * s->padding_y);
    lg__widget(id, r, &hov, 0);
    pressed = c->item_pressed || c->item_key;
    if (!lg__paint(LG_PART_COMBO, r, lg__hot(id, hov || open), 0, c->nav_show && c->nav_id == id, 0, open ? 1.0f : 0.0f, 0)) {
        lg__sunken(r, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), lg__hot(id, hov || open)), lg__part_round(r.h));
        lg__field_edge(r, lg__part_round(r.h), lg__col(open ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    lg__push_clip(lg__r(r.x, r.y, r.w - r.h, r.h));
    lg__text(r.x + s->padding_x, r.y + s->padding_y, preview, preview + strlen(preview), lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__icon(0x25BC, r.x + r.w - r.h, r.y, r.h, lg__col(LG_COL_TEXT_DIM));
    lg__label_after(r, label);
    lg__ring(r);
    /* a press on the field of an open list has just closed it (a click outside the popup): leave it closed */
    if (!lg__ax_expand_popup(id, pid, open, r.x, r.y + r.h + 2, r.w) &&
        pressed && !open && c->popup_closed != pid) lg__open_popup(pid, r.x, r.y + r.h + 2, r.w);
    open = lg__popup_is_open(pid);
    c->ax_popup_owner = lg__ax_add(LG_ROLE_COMBO_BOX, id, r, label, lg__label_end(label),
                                   LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | LG_ACCESS_HAS_POPUP | (open ? LG_ACCESS_EXPANDED : 0));
    lg__ax_set_text(c->ax_popup_owner, 2, preview, 0);
    lg__im_end(0);
    return lg__styled_popup(pid, label);
}
LGDEF int lg_combo(const char *label, int *current, const char *const *items, int count) {
    int i, changed = 0;
    if (!lg_begin_combo(label, *current >= 0 && *current < count ? items[*current] : "")) return 0;
    for (i = 0; i < count; i++) {
        lg_push_id(i);
        if (lg_selectable(items[i], i == *current) && i != *current) { *current = i; changed = 1; }
        lg_pop_id();
    }
    lg_end_popup();
    return changed;
}

static int lg__tabs(const char *name, const char *const *labels, int count, int *current) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__layout *l = &c->box->lay;
    float gap = s->spacing_x, h = lg__line_h() + 2 * s->padding_y;
    int i, changed = 0, hov;
    lg_push_id_str(name);
    l->same_line = 0;
    s->spacing_x = 2;
    c->ax_tabs_mark = c->nax_stack;
    lg__ax_push(lg__ax_add(LG_ROLE_TAB_LIST, lg__seed(), lg__r(l->x0 + l->indent, l->cy, l->x1 - l->x0 - l->indent, h), 0, 0, 0));
    for (i = 0; i < count; i++) {
        const char *e = lg__label_end(labels[i]);
        float tw, w;
        int on = i == *current;
        lg__rect r;
        lg__im_begin(LG__CSS_TAB, lg__id(labels[i]), labels[i], 0, 0);
        tw = lg__text_w(labels[i], e); w = tw + 2 * s->padding_x;
        if (i && l->line_x + s->spacing_x + w <= l->x1) l->same_line = 1;       /* a full row continues below */
        r = lg__place(w, h);
        lg_push_id(i);
        if (lg__widget(lg__id(labels[i]), r, &hov, 0) && !on) { *current = i; changed = on = 1; }
        lg_pop_id();
        lg__ax_add(LG_ROLE_TAB, c->item_id, r, labels[i], e, LG_ACCESS_FOCUSABLE | LG_ACCESS_SELECTABLE | (on ? LG_ACCESS_SELECTED : 0));
        lg__fill_round(r, lg__col(on ? LG_COL_BUTTON : hov ? LG_COL_BUTTON_HOVER : LG_COL_FRAME), s->rounding, 3);
        if (on) lg__fill(lg__r(r.x, r.y + r.h - 2, r.w, 2), lg__col(LG_COL_ACCENT));
        lg__text(r.x + s->padding_x, r.y + s->padding_y, labels[i], e, lg__col(on ? LG_COL_TEXT : LG_COL_TEXT_DIM));
        lg__ring(r);
        lg__im_end(on);
    }
    s->spacing_x = gap;
    lg__ax_pop_to(c->ax_tabs_mark);
    l->cy -= s->spacing_y;          /* the line sits right under the tabs */
    lg__separator(0);
    lg_pop_id();
    return changed;
}
LGDEF int lg_tabs(const char *name, const char *const *labels, int count, int *current) {
    int result;
    lg__im_begin(LG__CSS_TABS, lg__id(name), name, 0, 0);
    lg__im_mark(&lg__c.ax_tabs_mark);
    result = lg__tabs(name, labels, count, current);
    lg__im_close(&lg__c.ax_tabs_mark);
    return result;
}
/* -------- src/core/drag.c */
/* ---------------------------------------------------------------- drag and drop */

/* Everything a drag carries lives here, copied, until the drag ends: the widget that offered
   it may be gone by the time another program asks for it. */
static void lg__drag_clear(void) {
    lg__ctx *c = &lg__c;
    int i;
    for (i = 0; i < c->drag.ntypes; i++) { LOGUIA_FREE(c->drag.types[i]); LOGUIA_FREE(c->drag.data[i]); }
    c->drag.ntypes = c->drag.on = c->drag.out = c->drag.deliver = c->drag.offering = 0;
    c->drag.source = 0;
    c->drag.deliver_action = 0;
    c->drag.want = c->drag.wanted = -1;
}
static char *lg__drag_copy(const void *data, int size) {      /* with a 0 after it, so a text can be read as one */
    char *p = (char *)LOGUIA_MALLOC((size_t)size + 1);
    if (!p) return 0;
    if (size) memcpy(p, data, (size_t)size);
    p[size] = 0;
    return p;
}
static int lg__drag_find(const char *type) {
    int i;
    for (i = 0; i < lg__c.drag.ntypes; i++) if (!strcmp(lg__c.drag.types[i], type)) return i;
    return -1;
}
static int lg__drag_add_type(const char *type) {
    lg__ctx *c = &lg__c;
    int i = lg__drag_find(type);
    if (i >= 0 || c->drag.ntypes >= LOGUIA_DRAG_TYPES) return i;
    i = c->drag.ntypes;
    c->drag.types[i] = lg__drag_copy(type, (int)strlen(type));
    if (!c->drag.types[i]) return -1;
    c->drag.data[i] = 0;
    c->drag.size[i] = 0;
    c->drag.ntypes++;
    return i;
}

LGDEF int lg_begin_drag(int flags) {
    lg__ctx *c = &lg__c;
    unsigned int id = c->item_id;
    float dx = c->mx - c->press_x, dy = c->my - c->press_y;
    if (!id) return 0;
    if (c->drag.on == 1 && c->drag.source == id) {
        if (c->drag.out) return 0;                  /* other programs have it now */
    } else {
        if (c->drag.on || c->active != id || !c->mdown[0] || c->drag.cancelled == id) return 0;
        if (!(flags & LG_DRAG_AT_ONCE) && dx * dx + dy * dy < 16) return 0;     /* a click that wobbles is still a click */
        lg__drag_clear();
        c->drag.on = 1;
        c->drag.source = id;
        c->drag.flags = flags;
        c->focus = 0;
    }
    c->drag.source_seen = c->frame;
    c->drag.offering = 1;
    c->drag.layer = c->layer;
    c->layer = 0x7FFFFFF4;                          /* the preview: over everything */
    lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
    return 1;
}
LGDEF void lg_drag_offer(const char *type, const void *data, int size) {
    lg__ctx *c = &lg__c;
    int i;
    if (!c->drag.offering || !type) return;
    if (size < 0) size = data ? (int)strlen((const char *)data) : 0;
    i = lg__drag_find(type);
    if (i >= 0 && c->drag.data[i]) return;          /* offered in the first frame: it stays as it was then */
    if (i < 0) i = lg__drag_add_type(type);
    if (i < 0) return;
    c->drag.data[i] = lg__drag_copy(data, size);
    c->drag.size[i] = c->drag.data[i] ? size : 0;
}
LGDEF void lg_drag_label(const char *text) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    float w, h, x, y;
    if (!c->drag.offering || !text) return;
    w = lg__text_w(text, lg__label_end(text)) + 2 * s->padding_x;
    h = lg__line_h() + 2 * s->padding_y;
    x = lg__floor(lg__clamp(c->mx + 12, 0, lg__max(0, c->w - w)));
    y = lg__floor(lg__clamp(c->my + 12, 0, lg__max(0, c->h - h)));
    if (s->shadow > 0) lg_draw_shadow(x, y + s->shadow * 0.15f, w, h, s->rounding, s->shadow * 0.6f, lg__col(LG_COL_SHADOW));
    lg__raised_lift(lg__r(x, y, w, h), lg__col(LG_COL_BUTTON), s->rounding, 0, 0);
    lg__outliner(lg__r(x, y, w, h), lg__max(s->border, 1), lg__col(LG_COL_ACCENT));
    lg__text(x + s->padding_x, y + s->padding_y, text, lg__label_end(text), lg__col(LG_COL_TEXT));
}
LGDEF void lg_end_drag(void) {
    lg__ctx *c = &lg__c;
    if (!c->drag.offering) return;
    c->drag.offering = 0;
    lg__pop_clip();
    c->layer = c->drag.layer;
}
LGDEF int lg_drag_ended(void) {
    lg__ctx *c = &lg__c;
    int a;
    if (!c->item_id || c->drag.ended != c->item_id) return 0;
    a = c->drag.ended_action;
    c->drag.ended = 0;
    return a;
}
LGDEF int lg_dragging(const char *type) {
    lg__ctx *c = &lg__c;
    if (!c->drag.on || c->drag.out) return 0;
    return !type || lg__drag_find(type) >= 0;
}

LGDEF int lg_begin_drop_rect(float x, float y, float w, float h) {
    lg__ctx *c = &lg__c;
    lg__rect r = lg__r(x, y, w, h);
    if (!c->drag.on || c->drag.out || c->drag.in) return 0;
    if (c->win && c->win != c->hover_win) return 0;
    if (!lg__in(lg__clip(), c->mx, c->my) || !lg__in(r, c->mx, c->my)) return 0;
    c->drag.in = 1;
    c->drag.rect = r;
    return 1;
}
LGDEF int lg_begin_drop(void) {
    lg__rect r = lg__c.item_rect;
    if (!lg__c.item_id || (lg__c.drag.on == 1 && lg__c.drag.source == lg__c.item_id)) return 0;    /* not onto itself */
    return lg_begin_drop_rect(r.x, r.y, r.w, r.h);
}
LGDEF const lg_payload *lg_accept_drop(const char *type, int flags) {
    lg__ctx *c = &lg__c;
    lg_payload *p = &c->drag.payload;
    int i, action;
    if (!c->drag.in || !type || c->drag.taken) return 0;
    i = lg__drag_find(type);
    if (i < 0) return 0;
    action = (flags & LG_DROP_MOVE) && (c->drag.on == 2 || (c->drag.flags & LG_DRAG_MOVE)) ? LG_DROP_MOVE : LG_DROP_COPY;
    if (c->drag.deliver && c->drag.deliver_action) action = c->drag.deliver_action;
    if (c->drag.want < 0) {
        lg__rect r = c->drag.rect, clip = lg__clip();
        float x = lg__max(r.x, clip.x), y = lg__max(r.y, clip.y);
        c->drag.want = i;
        c->drag.want_action = action;
        c->drag.want_rect = lg__r(x, y, lg__min(r.x + r.w, clip.x + clip.w) - x, lg__min(r.y + r.h, clip.y + clip.h) - y);
    }
    memset(p, 0, sizeof *p);
    p->type = c->drag.types[i];
    p->outside = c->drag.on == 2;
    p->action = action;
    if (c->drag.on == 1) {
        p->data = c->drag.data[i];
        p->size = c->drag.size[i];
        p->dropped = c->mreleased[0] || !c->mdown[0];
    } else if (c->drag.deliver && c->drag.data[i]) {
        p->data = c->drag.data[i];
        p->size = c->drag.size[i];
        p->dropped = 1;
    }
    if (p->dropped) {
        c->drag.taken = 1;
        c->drag.taken_action = action;
        c->drag.deliver_frame = -1;     /* taken: this frame's end lets go of it */
    }
    else if (!(flags & LG_DROP_NO_OUTLINE)) {
        int layer = c->layer;
        c->layer = 0x7FFFFFF0;
        lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
        lg__outline_round(c->drag.rect, lg__max(c->style.border, 1) + 1, lg__col(LG_COL_ACCENT), c->style.rounding, 15);
        lg__pop_clip();
        c->layer = layer;
    }
    if (c->drag.on == 1 || !c->drag.deliver) c->again = 1;    /* keep drawing while it moves */
    return p;
}
LGDEF void lg_end_drop(void) { lg__c.drag.in = 0; }

/* at the end of each frame: where the drag stands */
static void lg__drag_end_frame(void) {
    lg__ctx *c = &lg__c;
    c->drag.wanted = c->drag.want;
    c->drag.wanted_action = c->drag.want_action;
    c->drag.want = -1;
    if (c->drag.ended && c->frame > c->drag.ended_frame + 1) c->drag.ended = 0;    /* nobody asked */
    if (!c->mdown[0]) c->drag.cancelled = 0;
    if (c->drag.on == 1 && !c->drag.out) {
        int gone = c->drag.source_seen < c->frame;          /* the source was not drawn: nothing to drag */
        if (c->key_pressed[LG_KEY_ESCAPE]) { c->drag.cancelled = c->drag.source; gone = 1; c->drag.taken = 0; }
        if (gone || c->mreleased[0] || !c->mdown[0]) {
            if (c->drag.taken) { c->drag.ended = c->drag.source; c->drag.ended_action = c->drag.taken_action; c->drag.ended_frame = c->frame; }
            lg__drag_clear();
        }
    } else if (c->drag.on == 2 && c->drag.deliver && c->drag.deliver_frame < c->frame) {
        lg__drag_clear();               /* delivered (or nobody wanted it after all) */
    }
    c->drag.taken = 0;
    c->drag.in = 0;
}

/* ---- for window code: drags from other programs */
LGDEF void lg_input_drag_enter(const char *const *types, int count) {
    lg__ctx *c = &lg__c;
    int i;
    if (c->drag.on == 1) return;        /* our own drag came back in: it still is ours */
    lg__drag_clear();
    c->drag.on = 2;
    for (i = 0; i < count; i++) if (types[i]) lg__drag_add_type(types[i]);
    c->again = 1;
}
LGDEF void lg_input_drag_leave(void) {
    /* some systems say "left" right after the drop: what was dropped still gets delivered */
    if (lg__c.drag.on == 2 && !lg__c.drag.deliver) lg__drag_clear();
    lg__c.again = 1;
}
LGDEF const char *lg_drop_wanted(int *action) {
    lg__ctx *c = &lg__c;
    if (action) *action = c->drag.wanted >= 0 ? c->drag.wanted_action : 0;
    return c->drag.on && c->drag.wanted >= 0 && c->drag.wanted < c->drag.ntypes ? c->drag.types[c->drag.wanted] : 0;
}
static int lg__input_drop(const char *type, const void *data, int size, int action) {
    lg__ctx *c = &lg__c;
    int i;
    if (c->drag.on != 2) return 0;
    i = type ? lg__drag_add_type(type) : -1;
    if (i >= 0 && data && size >= 0) {
        LOGUIA_FREE(c->drag.data[i]);
        c->drag.data[i] = lg__drag_copy(data, size);
        c->drag.size[i] = c->drag.data[i] ? size : 0;
    }
    c->drag.deliver = 1;
    c->drag.deliver_action = action;
    c->drag.deliver_frame = c->frame;   /* it may come in the middle of a frame: the next whole one delivers it */
    c->again = 1;
    return i >= 0 && c->drag.data[i] != NULL;
}
LGDEF void lg_input_drop(const char *type, const void *data, int size) { lg__input_drop(type, data, size, 0); }
/* ---- for window code: a drag from here, out to other programs */
LGDEF int lg_drag_types(const char **types, int max) {
    lg__ctx *c = &lg__c;
    int i, n = 0;
    if (c->drag.on != 1) return 0;
    for (i = 0; i < c->drag.ntypes; i++) if (c->drag.data[i]) { if (n < max && types) types[n] = c->drag.types[i]; n++; }
    return n;
}
LGDEF const void *lg_drag_data(const char *type, int *size) {
    lg__ctx *c = &lg__c;
    int i = c->drag.on == 1 && type ? lg__drag_find(type) : -1;
    if (size) *size = i >= 0 ? c->drag.size[i] : 0;
    return i >= 0 ? c->drag.data[i] : 0;
}
LGDEF int lg_drag_allows_move(void) { return lg__c.drag.on == 1 && (lg__c.drag.flags & LG_DRAG_MOVE) != 0; }
LGDEF void lg_drag_outside(void) { if (lg__c.drag.on == 1) { lg__c.drag.out = 1; lg__c.again = 1; } }
LGDEF void lg_drag_returned(void) { if (lg__c.drag.on == 1) { lg__c.drag.out = 0; lg__c.again = 1; } }
LGDEF void lg_drag_outside_done(int action) {
    lg__ctx *c = &lg__c;
    if (c->drag.on != 1) return;
    c->active = 0;                      /* the button was let go somewhere else: the dragged widget is not clicked */
    if (action) { c->drag.ended = c->drag.source; c->drag.ended_action = action; c->drag.ended_frame = c->frame + 1; }
    lg__drag_clear();
    c->again = 1;
}
#ifdef LOGUIA_SHAPING
/* -------- src/modules/shaping.c */
/* FriBidi puts runs into visual order. HarfBuzz turns each run into positioned glyphs
   from the font file, and Loguia draws those glyphs into its usual atlas. */
#include <hb-ot.h>
#include <fribidi.h>
#include <limits.h>

static hb_font_t *lg__shape_font(lg__tt *font) {
    if (!font->data) return NULL;
    if (!font->shaper) {
        hb_blob_t *blob = hb_blob_create((const char *)font->data, (unsigned int)font->size, HB_MEMORY_MODE_READONLY, NULL, NULL);
        hb_face_t *face = hb_face_create(blob, 0);
        font->shaper = hb_font_create(face);
        hb_ot_font_set_funcs(font->shaper);
        hb_font_set_scale(font->shaper, font->units, font->units);
        hb_face_destroy(face);
        hb_blob_destroy(blob);
    }
    return font->shaper;
}

typedef struct {
    lg__text_span *clusters;
    int count, capacity;
    float width;
} lg__shape_row;

static int lg__shape_mark(FriBidiChar cp) {
    hb_unicode_general_category_t c = hb_unicode_general_category(hb_unicode_funcs_get_default(), cp);
    return c == HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK || c == HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK ||
           c == HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK || cp == 0x200D;
}

static void lg__shape_span(lg__shape_row *row, const FriBidiChar *chars, const int *offsets,
                           int a, int b, int rtl, float x, float right) {
    int i, pieces = 1, start = a, k;
    float width = right - x;
    if (!row) return;
    for (i = a + 1; i < b; i++) pieces += !lg__shape_mark(chars[i]) && chars[i - 1] != 0x200D;
    if (!lg__ax_grow((void **)&row->clusters, &row->capacity, row->count + pieces, (int)sizeof *row->clusters)) return;
    k = 0;
    for (i = a + 1; i <= b; i++) {
        lg__text_span *part;
        int visual;
        if (i < b && (lg__shape_mark(chars[i]) || chars[i - 1] == 0x200D)) continue;
        visual = rtl ? pieces - 1 - k : k;
        part = &row->clusters[row->count + visual];
        part->start = offsets[start]; part->end = offsets[i]; part->rtl = rtl;
        part->left = x + width * (float)visual / (float)pieces;
        part->right = x + width * (float)(visual + 1) / (float)pieces;
        start = i;
        k++;
    }
    row->count += pieces;
}

/* Reorder a display row using the embedding levels of its whole paragraph. */
static float lg__shape_part(const char *text, const char *end, const char *paragraph, const char *paragraph_end,
                            int direction, float x, float y, unsigned int rgba, int draw, lg__shape_row *row) {
    size_t bytes = (size_t)(paragraph_end - paragraph);
    FriBidiChar *chars = NULL;
    FriBidiCharType *types = NULL;
    FriBidiBracketType *brackets = NULL;
    FriBidiLevel *levels = NULL;
    FriBidiStrIndex *map = NULL;
    int *offsets = NULL;
    hb_script_t *scripts = NULL, script;
    hb_buffer_t *buffer = NULL;
    lg__tt *font = lg__c.font.source && !((lg__tt *)lg__c.font.source)->builtin ? (lg__tt *)lg__c.font.source : NULL;
    FriBidiParType base = direction == LG_TEXT_RTL ? FRIBIDI_PAR_RTL : direction == LG_TEXT_LTR ? FRIBIDI_PAR_LTR : FRIBIDI_PAR_ON;
    const char *p;
    int n = 0, first = 0, last = 0, i, shaped = 0;
    float width = 0, k = font ? font->pixels * lg__c.style.font_scale / (float)font->units : 0;
    if (row) row->count = 0;
    if (text == end) return 0;
    if (bytes > INT_MAX / 4) goto done;
    chars = (FriBidiChar *)LOGUIA_MALLOC(bytes * sizeof *chars);
    types = (FriBidiCharType *)LOGUIA_MALLOC(bytes * sizeof *types);
    brackets = (FriBidiBracketType *)LOGUIA_MALLOC(bytes * sizeof *brackets);
    levels = (FriBidiLevel *)LOGUIA_MALLOC(bytes * sizeof *levels);
    map = (FriBidiStrIndex *)LOGUIA_MALLOC(bytes * sizeof *map);
    offsets = (int *)LOGUIA_MALLOC((bytes + 1) * sizeof *offsets);
    scripts = (hb_script_t *)LOGUIA_MALLOC(bytes * sizeof *scripts);
    if (!chars || !types || !brackets || !levels || !map || !offsets || !scripts) goto done;
    for (p = paragraph; p < paragraph_end; n++) {
        unsigned int cp;
        if (p < text) first++;
        if (p < end) last++;
        offsets[n] = (int)(p - text);
        p = lg__utf8(p, paragraph_end, &cp);
        chars[n] = (FriBidiChar)cp;
        map[n] = n;
    }
    offsets[n] = (int)(paragraph_end - text);
    fribidi_get_bidi_types(chars, n, types);
    fribidi_get_bracket_types(chars, n, types, brackets);
    if (!fribidi_get_par_embedding_levels_ex(types, brackets, n, &base, levels) ||
        !fribidi_reorder_line(0, types, last - first, first, base, levels, NULL, map)) goto done;

    script = HB_SCRIPT_UNKNOWN;
    for (i = first; i < last; i++) {
        hb_script_t s = hb_unicode_script(hb_unicode_funcs_get_default(), chars[i]);
        if (i == first || levels[i] != levels[i - 1]) script = HB_SCRIPT_UNKNOWN;
        if (s != HB_SCRIPT_COMMON && s != HB_SCRIPT_INHERITED && s != HB_SCRIPT_UNKNOWN) script = s;
        scripts[i] = script;
    }
    script = HB_SCRIPT_UNKNOWN;
    for (i = last - 1; i >= first; i--) {
        if (i == last - 1 || levels[i] != levels[i + 1]) script = HB_SCRIPT_UNKNOWN;
        if (scripts[i] == HB_SCRIPT_UNKNOWN) scripts[i] = script;
        else script = scripts[i];
    }
    if (font) buffer = hb_buffer_create();
    if (buffer && !hb_buffer_allocation_successful(buffer)) goto done;
    for (i = first; i < last;) {
        int j = i + 1, start = map[i], rtl = levels[start] & 1, delta = rtl ? -1 : 1;
        unsigned int count, g;
        hb_glyph_info_t *info;
        hb_glyph_position_t *pos;
        if (!buffer || chars[start] == '\t') {
            FriBidiChar cp = chars[start];
            const lg_glyph *glyph;
            float left = width;
            if (rtl) fribidi_get_mirror_char(cp, &cp);
            glyph = lg__glyph(cp);
            if (draw && glyph && cp != '\t') lg__glyph_quad(glyph, x + width, y, rgba);
            width += lg__adv(glyph, cp) * lg__fs();
            lg__shape_span(row, chars, offsets, start, start + 1, rtl, left, width);
            i++;
            continue;
        }
        while (j < last && map[j] == map[j - 1] + delta && levels[map[j]] == levels[start] &&
               scripts[map[j]] == scripts[start] && chars[map[j]] != '\t') j++;
        if (rtl) start = map[j - 1];
        hb_buffer_clear_contents(buffer);
        hb_buffer_add_codepoints(buffer, chars + first, last - first, (unsigned int)(start - first), j - i);
        hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
        hb_buffer_set_script(buffer, scripts[start]);
        hb_buffer_set_language(buffer, hb_language_get_default());
        hb_buffer_set_flags(buffer, HB_BUFFER_FLAG_REMOVE_DEFAULT_IGNORABLES);
        hb_shape(lg__shape_font(font), buffer, NULL, 0);
        info = hb_buffer_get_glyph_infos(buffer, &count);
        pos = hb_buffer_get_glyph_positions(buffer, NULL);
        {
            int logical_end = start + j - i;
            for (g = 0; g < count;) {
                unsigned int q = g + 1;
                int a = (int)info[g].cluster + first;
                float left = width;
                while (q < count && info[q].cluster == info[g].cluster) q++;
                for (; g < q; g++) {
                    if (info[g].codepoint) {
                        if (draw) {
                            const lg_glyph *glyph = lg__find_glyph(LG__GLYPH_ID | info[g].codepoint);
                            if (glyph) lg__glyph_quad(glyph, x + width + (float)pos[g].x_offset * k,
                                                     y - (float)pos[g].y_offset * k, rgba);
                        }
                        width += (float)pos[g].x_advance * k;
                    } else {
                        FriBidiChar cp = chars[a];
                        const lg_glyph *glyph;
                        if (rtl) fribidi_get_mirror_char(cp, &cp);
                        glyph = lg__glyph(cp);
                        if (draw && glyph) lg__glyph_quad(glyph, x + width, y, rgba);
                        width += lg__adv(glyph, cp) * lg__fs();
                    }
                }
                if (rtl) {
                    lg__shape_span(row, chars, offsets, a, logical_end, 1, left, width);
                    logical_end = a;
                } else {
                    int b = q < count ? (int)info[q].cluster + first : logical_end;
                    lg__shape_span(row, chars, offsets, a, b, 0, left, width);
                }
            }
        }
        i = j;
    }
    shaped = 1;
done:
    if (buffer) hb_buffer_destroy(buffer);
    LOGUIA_FREE(chars); LOGUIA_FREE(types); LOGUIA_FREE(brackets);
    LOGUIA_FREE(levels); LOGUIA_FREE(map); LOGUIA_FREE(offsets); LOGUIA_FREE(scripts);
    if (shaped) {
        if (row) row->width = width;
        return width;
    }
    if (row) row->count = 0;
    if (draw) lg__text(x, y, text, end, rgba);
    return lg__text_w(text, end);
}
static float lg__shape_line(const char *text, const char *end, int direction, float x, float y, unsigned int rgba, int draw) {
    return lg__shape_part(text, end, text, end, direction, x, y, rgba, draw, NULL);
}
LGDEF float lg_shaped_text_width(const char *text, int direction) {
    return text ? lg__shape_line(text, text + strcspn(text, "\n"), direction, 0, 0, 0, 0) : 0;
}
LGDEF void lg_draw_shaped_text(float x, float y, const char *text, int direction, unsigned int rgba) {
    if (text) lg__shape_line(text, text + strcspn(text, "\n"), direction, x, y, rgba, 1);
}
LGDEF void lg_shaped_label(const char *text, int direction) {
    const char *end;
    lg__rect r;
    if (!text) return;
    end = text + strcspn(text, "\n");
    r = lg__place(lg__shape_line(text, end, direction, 0, 0, 0, 0), lg__line_h());
    lg__shape_line(text, end, direction, r.x, r.y, lg__col(LG_COL_TEXT), 1);
    lg__ax_add(LG_ROLE_LABEL, 0, r, text, end, 0);
}
#endif
/* -------- src/core/edit.c */
/* ---------------------------------------------------------------- text fields */

static int lg__prev_char(const char *s, int i) { do i--; while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80); return i < 0 ? 0 : i; }
static int lg__next_char(const char *s, int i, int len) { if (i < len) i++; while (i < len && ((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; }
static int lg__line_start(const char *s, int i) { while (i > 0 && s[i - 1] != '\n') i--; return i; }
static int lg__line_end(const char *s, int i, int len) { while (i < len && s[i] != '\n') i++; return i; }

/* the caret position nearest to x pixels from the start of the text */
static int lg__caret_at(const char *s, int len, float x) {
    int i = 0;
    float w = 0;
    while (i < len) {
        int n = lg__next_char(s, i, len);
        float cw = lg__text_w(s + i, s + n);
        if (x < w + cw / 2) break;
        w += cw;
        i = n;
    }
    return i;
}

/* Text is shown as rows. A row is a line, or a piece of a line when long lines are folded.
   lg__row: where the row starting at a ends; *next is where the following row starts.
   wrap: above 0 folds lines at that width, 0 never folds, below 0 means one-line text. */
static int lg__trow(const char *s, int a, int len, float wrap, int *next) {
    int e;
    if (wrap < 0) { *next = len; return len; }
    if (wrap > 0) {
        const char *n;
        e = (int)(lg__wrap(s + a, wrap, &n) - s);
        *next = (int)(n - s);
        return e;
    }
    e = lg__line_end(s, a, len);
    *next = e < len ? e + 1 : len;
    return e;
}
/* row number `row` (or the last one, when there are fewer): where it starts and ends */
static void lg__row_at(const char *s, int len, float wrap, int row, int *a, int *e) {
    int next;
    for (*a = 0;; *a = next) {
        *e = lg__trow(s, *a, len, wrap, &next);
        if (row-- <= 0 || *e >= len) return;
    }
}
/* the number of the row the caret is on, and where that row starts and ends */
static int lg__row_of(const char *s, int len, float wrap, int caret, int *a, int *e) {
    int next, row = 0;
    for (*a = 0;; *a = next, row++) {
        *e = lg__trow(s, *a, len, wrap, &next);
        if (caret < next || *e >= len) return row;
    }
}
#ifdef LOGUIA_SHAPING
/* -------- src/core/edit_bidi.c */
/* A caret is still a byte offset in the original UTF-8. At a direction change the
   preceding and following characters can put that offset at two different x positions. */
static int lg__edit_shape(const char *text, int len, float wrap, int start, int end, lg__shape_row *row,
                          float x, float y, int draw) {
    int a, b, i;
    if (lg__c.mask_cp || start == end) return 0;
    a = wrap < 0 ? 0 : lg__line_start(text, start);
    b = wrap < 0 ? len : lg__line_end(text, end, len);
    for (i = a; i < b && (unsigned char)text[i] < 128; i++) {}
    if (i == b) return 0;                       /* the usual plain ASCII editor */
    lg__shape_part(text + start, text + end, text + a, text + b, LG_TEXT_AUTO, x, y,
                   draw ? lg__col(LG_COL_TEXT) : 0, draw, row);
    return row->count > 0;
}

static float lg__edit_visual_x(const lg__shape_row *row, int at, int trailing) {
    float alternate = 0;
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (at == part->start) {
            alternate = part->rtl ? part->right : part->left;
            if (!trailing) return alternate;
        } else if (at == part->end) {
            alternate = part->rtl ? part->left : part->right;
            if (trailing) return alternate;
        } else if (at > part->start && at < part->end) {
            return part->rtl == trailing ? part->left : part->right;
        }
    }
    return alternate;
}

static int lg__edit_visual_edge(const lg__text_span *part, int right, int *trailing) {
    *trailing = right != part->rtl;
    return *trailing ? part->end : part->start;
}

static int lg__edit_visual_hit(const lg__shape_row *row, float x, int *trailing) {
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (part->right <= part->left) continue;
        if (x < (part->left + part->right) / 2) return lg__edit_visual_edge(part, 0, trailing);
        if (x <= part->right) return lg__edit_visual_edge(part, 1, trailing);
    }
    return lg__edit_visual_edge(&row->clusters[row->count - 1], 1, trailing);
}

static const lg__text_span *lg__edit_visual_step(const lg__shape_row *row, float x, int direction) {
    int i = direction > 0 ? 0 : row->count - 1;
    for (; i >= 0 && i < row->count; i += direction) {
        const lg__text_span *part = &row->clusters[i];
        if (direction > 0 ? part->right > x + 0.0001f : part->left < x - 0.0001f)
            return part;
    }
    return NULL;
}

static void lg__edit_visual_selection(const lg__shape_row *row, int start, int end, int length, int next,
                                      float x, float y, float height, float end_width) {
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (part->start < end && part->end > start && part->right > part->left)
            lg__fill(lg__r(x + part->left, y, part->right - part->left, height), lg__col(LG_COL_TEXT_SELECT));
    }
    if (end > length && start <= length && next > length) {
        float edge = lg__edit_visual_x(row, length, 1);
        for (i = 0; i < row->count; i++) if (row->clusters[i].end == length) {
            if (row->clusters[i].rtl) edge -= end_width;
            break;
        }
        lg__fill(lg__r(x + edge, y, end_width, height), lg__col(LG_COL_TEXT_SELECT));
    }
}
#endif

static int lg__cursor_row(const char *s, int len, float wrap, int caret, int trailing, int *a, int *e) {
    int row = lg__row_of(s, len, wrap, caret, a, e);
#ifdef LOGUIA_SHAPING
    if (row && trailing && caret == *a) {
        int start, end;
        lg__row_at(s, len, wrap, row - 1, &start, &end);
        if (end == caret) { *a = start; *e = end; return row - 1; }
    }
#else
    (void)trailing;
#endif
    return row;
}

static float lg__edit_x(const char *s, int len, float wrap, int a, int e, int at, int trailing) {
#ifdef LOGUIA_SHAPING
    lg__shape_row row = {0, 0, 0, 0};
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        float x = lg__edit_visual_x(&row, at - a, trailing);
        LOGUIA_FREE(row.clusters);
        return x;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)len; (void)wrap; (void)trailing;
#endif
    return lg__text_w(s + a, s + (at < e ? at : e));
}

static int lg__edit_hit(const char *s, int len, float wrap, int a, int e, float x, int *trailing) {
    int at;
#ifdef LOGUIA_SHAPING
    lg__shape_row row = {0, 0, 0, 0};
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        at = lg__edit_visual_hit(&row, x, trailing);
        LOGUIA_FREE(row.clusters);
        return a + at;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)len; (void)wrap;
#endif
    at = lg__caret_at(s + a, e - a, x);
    *trailing = at > 0;
    return a + at;
}

static int lg__caret_xy(const char *s, int len, float wrap, float x, float y, int *trailing) {
    int a, e;
    lg__row_at(s, len, wrap, wrap < 0 ? 0 : (int)lg__floor(y / lg__line_h()), &a, &e);
    return lg__edit_hit(s, len, wrap, a, e, x, trailing);
}

static void lg__edit_anchor(void) {
    lg__c.sel = lg__c.caret;
    lg__c.edit_sel_trailing = lg__c.edit_trailing;
}

static void lg__edit_horizontal(const char *s, int len, float wrap, int direction, int select) {
    lg__ctx *c = &lg__c;
#ifdef LOGUIA_SHAPING
    int a, e, row_index;
    lg__shape_row row = {0, 0, 0, 0};
    row_index = lg__cursor_row(s, len, wrap, c->caret, c->edit_trailing, &a, &e);
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        float x = lg__edit_visual_x(&row, c->caret - a, c->edit_trailing);
        if (!select && c->sel != c->caret) {
            int sa, se;
            int sel_row = lg__cursor_row(s, len, wrap, c->sel, c->edit_sel_trailing, &sa, &se);
            float sx = sel_row == row_index ? lg__edit_visual_x(&row, c->sel - a, c->edit_sel_trailing) : 0;
            if (direction > 0 ? sel_row > row_index || (sel_row == row_index && sx > x) :
                                sel_row < row_index || (sel_row == row_index && sx < x)) {
                c->caret = c->sel;
                c->edit_trailing = c->edit_sel_trailing;
            }
        } else {
            const lg__text_span *part = lg__edit_visual_step(&row, x, direction);
            if (part) {
                if (select && c->sel == c->caret)
                    c->sel = a + lg__edit_visual_edge(part, direction < 0, &c->edit_sel_trailing);
                c->caret = a + lg__edit_visual_edge(part, direction > 0, &c->edit_trailing);
            } else if (wrap >= 0 && (direction < 0 ? row_index > 0 : e < len)) {
                lg__row_at(s, len, wrap, row_index + direction, &a, &e);
                c->caret = lg__edit_hit(s, len, wrap, a, e, direction < 0 ? 1e30f : -1e30f, &c->edit_trailing);
            }
        }
        LOGUIA_FREE(row.clusters);
        if (!select) lg__edit_anchor();
        return;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)wrap;
#endif
    if (!select && c->sel != c->caret) {
        if (direction < 0 ? c->sel < c->caret : c->sel > c->caret) c->caret = c->sel;
    } else c->caret = direction < 0 ? lg__prev_char(s, c->caret) : lg__next_char(s, c->caret, len);
    c->edit_trailing = direction >= 0;
    if (!select) lg__edit_anchor();
}

static float lg__edit_row_width(const char *s, int len, float wrap, int a, int e) {
#ifdef LOGUIA_SHAPING
    int start = wrap < 0 ? 0 : lg__line_start(s, a), end = wrap < 0 ? len : lg__line_end(s, e, len), i;
    if (!lg__c.mask_cp) {
        for (i = start; i < end; i++)
            if ((unsigned char)s[i] >= 128)
                return lg__shape_part(s + a, s + e, s + start, s + end, LG_TEXT_AUTO, 0, 0, 0, 0, NULL);
    }
#else
    (void)len; (void)wrap;
#endif
    return lg__text_w(s + a, s + e);
}

static int lg__delete_selection(char *buf, int len) {
    lg__ctx *c = &lg__c;
    int a = c->caret < c->sel ? c->caret : c->sel, b = c->caret < c->sel ? c->sel : c->caret;
    if (a == b) return 0;
    memmove(buf + a, buf + b, (size_t)(len - b + 1));
    c->caret = c->sel = a;
    c->edit_trailing = c->edit_sel_trailing = 0;
    return 1;
}
static int lg__insert(char *buf, int cap, const char *text, int n) {
    lg__ctx *c = &lg__c;
    int len = (int)strlen(buf);
    while (n > 0 && len + n + 1 > cap) n = lg__prev_char(text, n);     /* keep only what fits, whole characters */
    if (n <= 0) return 0;
    memmove(buf + c->caret + n, buf + c->caret, (size_t)(len - c->caret + 1));
    memcpy(buf + c->caret, text, (size_t)n);
    c->caret = c->sel = c->caret + n;
    c->edit_trailing = c->edit_sel_trailing = 1;
    return 1;
}
/* replaces the selection */
static int lg__type(char *buf, int cap, const char *text, int n) {
    int changed = lg__delete_selection(buf, (int)strlen(buf));
    return lg__insert(buf, cap, text, n) | changed;
}
/* Undo: before a change the whole text is put aside, and Ctrl+Z brings it back. Only the field
   that is being edited has a history. */
static void lg__snap_clear(lg__snap *s, int *n) { while (*n > 0) LOGUIA_FREE(s[--*n].text); }
static int lg__snap_push(lg__snap *s, int *n, const char *buf) {     /* 0: out of memory, nothing kept */
    size_t len = strlen(buf);
    char *text = (char *)LOGUIA_MALLOC(len + 1);
    if (!text) return 0;
    if (*n == LOGUIA_UNDO_LEVELS) {         /* full: the oldest one goes */
        LOGUIA_FREE(s[0].text);
        memmove(s, s + 1, (LOGUIA_UNDO_LEVELS - 1) * sizeof *s);
        --*n;
    }
    s[*n].text = text;
    memcpy(text, buf, len + 1);
    s[*n].caret = lg__c.caret; s[*n].sel = lg__c.sel;
    s[*n].trailing = lg__c.edit_trailing; s[*n].sel_trailing = lg__c.edit_sel_trailing;
    ++*n;
    return 1;
}
static void lg__snap_pop(lg__snap *s, int *n, char *buf, int cap) {
    lg__snap *t = &s[--*n];
    int len = (int)strlen(t->text);
    if (len >= cap) len = cap - 1;
    memcpy(buf, t->text, (size_t)len);
    buf[len] = 0;
    lg__c.caret = t->caret < len ? t->caret : len;
    lg__c.sel = t->sel < len ? t->sel : len;
    lg__c.edit_trailing = t->trailing; lg__c.edit_sel_trailing = t->sel_trailing;
    LOGUIA_FREE(t->text);
}

#define LG__EDIT_MULTI 0x100

/* Typing, moving, deleting, the clipboard and undo for the focused field. Returns LG_INPUT_*. */
static int lg__edit_keys(unsigned int id, char *buf, int cap, int flags, float wrap, int page, int by_key) {
    lg__ctx *c = &lg__c;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    int len = (int)strlen(buf), result = 0, i, a, e, kind = 0, pushed = 0;
    const unsigned char *ctrl = c->key_ctrl, *sh = c->key_shift;

    c->focus_seen = 1;
    if (c->caret > len) c->caret = len;
    if (c->sel > len) c->sel = len;
    if (c->undo_id != id) {             /* another field: its history starts empty */
        lg__snap_clear(c->undo, &c->nundo); lg__snap_clear(c->redo, &c->nredo);
        c->undo_id = id; c->undo_kind = 0;
    }
    /* what is about to change the text? typing joins into one step, anything else is a step of its own */
    if (!fixed) {
        if (c->nchars) kind = 1;
        if (c->key_pressed[LG_KEY_BACKSPACE] || c->key_pressed[LG_KEY_DELETE] || ctrl[LG_KEY_X] || ctrl[LG_KEY_V] ||
            (multi && !by_key && (c->key_pressed[LG_KEY_ENTER] || c->key_pressed[LG_KEY_TAB]))) kind = 2;
        if (secret) kind = 0;           /* no copies of a password in the history */
        if (kind && !(kind == 1 && c->undo_kind == 1 && c->nundo && c->time - c->undo_time < 1.0)) pushed = lg__snap_push(c->undo, &c->nundo, buf);
    }
    for (i = 0; i < c->nchars && !fixed; i++) {
        char u[4];
        result |= lg__type(buf, cap, u, lg__utf8_put(c->chars[i], u));
    }
    if (multi && !by_key && !fixed) {
        for (i = c->key_pressed[LG_KEY_ENTER]; i > 0; i--) result |= lg__type(buf, cap, "\n", 1);
        for (i = c->key_pressed[LG_KEY_TAB]; i > 0; i--) result |= lg__type(buf, cap, "    ", 4);
    }
    len = (int)strlen(buf);
    for (i = c->key_pressed[LG_KEY_LEFT]; i > 0; i--)
        lg__edit_horizontal(buf, len, wrap, -1, sh[LG_KEY_LEFT]);
    for (i = c->key_pressed[LG_KEY_RIGHT]; i > 0; i--)
        lg__edit_horizontal(buf, len, wrap, 1, sh[LG_KEY_RIGHT]);
    if (multi) {        /* up and down keep the caret at the same distance from the left */
        int direction;
        for (direction = -1; direction <= 1; direction += 2) {
            int arrow = direction < 0 ? LG_KEY_UP : LG_KEY_DOWN;
            int page_key = direction < 0 ? LG_KEY_PAGE_UP : LG_KEY_PAGE_DOWN;
            for (i = c->key_pressed[arrow] + page * c->key_pressed[page_key]; i > 0; i--) {
                int row = lg__cursor_row(buf, len, wrap, c->caret, c->edit_trailing, &a, &e);
                float x = lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
                if (direction < 0 ? row == 0 : e >= len) {
                    c->caret = direction < 0 ? 0 : len;
                    c->edit_trailing = direction > 0;
                } else {
                    lg__row_at(buf, len, wrap, row + direction, &a, &e);
                    c->caret = lg__edit_hit(buf, len, wrap, a, e, x, &c->edit_trailing);
                }
                if (!sh[arrow] && !sh[page_key]) lg__edit_anchor();
            }
        }
    }
    if (c->key_pressed[LG_KEY_HOME] || c->key_pressed[LG_KEY_END]) {
        int end = c->key_pressed[LG_KEY_END] != 0, key = end ? LG_KEY_END : LG_KEY_HOME;
        lg__cursor_row(buf, len, wrap, c->caret, c->edit_trailing, &a, &e);
        if (ctrl[key]) { c->caret = end ? len : 0; c->edit_trailing = end; }
        else c->caret = lg__edit_hit(buf, len, wrap, a, e, end ? 1e30f : -1e30f, &c->edit_trailing);
        if (!sh[key]) lg__edit_anchor();
    }
    for (i = c->key_pressed[LG_KEY_BACKSPACE]; i > 0 && !fixed; i--) {
        if (c->sel == c->caret) c->sel = lg__prev_char(buf, c->caret);
        result |= lg__delete_selection(buf, (int)strlen(buf));
    }
    for (i = c->key_pressed[LG_KEY_DELETE]; i > 0 && !fixed; i--) {
        if (c->sel == c->caret) c->sel = lg__next_char(buf, c->caret, (int)strlen(buf));
        result |= lg__delete_selection(buf, (int)strlen(buf));
    }
    len = (int)strlen(buf);
    if (ctrl[LG_KEY_A]) { c->sel = 0; c->caret = len; c->edit_sel_trailing = 0; c->edit_trailing = 1; }
    if ((ctrl[LG_KEY_C] || ctrl[LG_KEY_X]) && c->clip_set && c->sel != c->caret && !secret) {
        char keep;
        a = c->caret < c->sel ? c->caret : c->sel; e = c->caret < c->sel ? c->sel : c->caret;
        keep = buf[e];
        buf[e] = 0;
        c->clip_set(c->clip_user, buf + a);
        buf[e] = keep;
        if (ctrl[LG_KEY_X] && !fixed) result |= lg__delete_selection(buf, len);
    }
    if (ctrl[LG_KEY_V] && c->clip_get && !fixed) {
        const char *t = c->clip_get(c->clip_user);
        if (t && *t) {
            result |= lg__delete_selection(buf, (int)strlen(buf));
            for (;;) {          /* line ends from Windows lose their '\r'; a one-line field takes the first line only */
                int n = 0;
                while (t[n] && t[n] != '\r' && (multi || t[n] != '\n')) n++;
                result |= lg__insert(buf, cap, t, n);
                if (!multi || t[n] != '\r') break;
                t += n + 1;
            }
        }
    }
    if (kind && result) { c->undo_kind = kind; c->undo_time = c->time; lg__snap_clear(c->redo, &c->nredo); }
    else if (pushed) LOGUIA_FREE(c->undo[--c->nundo].text);         /* nothing changed after all */
    /* Ctrl+Z takes a step back, Ctrl+Y or Ctrl+Shift+Z forward again */
    if (!fixed && ctrl[LG_KEY_Z] && !sh[LG_KEY_Z] && c->nundo) {
        lg__snap_push(c->redo, &c->nredo, buf);
        lg__snap_pop(c->undo, &c->nundo, buf, cap);
        c->undo_kind = 0; result |= LG_INPUT_CHANGED;
    } else if (!fixed && (ctrl[LG_KEY_Y] || (ctrl[LG_KEY_Z] && sh[LG_KEY_Z])) && c->nredo) {
        lg__snap_push(c->undo, &c->nundo, buf);
        lg__snap_pop(c->redo, &c->nredo, buf, cap);
        c->undo_kind = 0; result |= LG_INPUT_CHANGED;
    }
    len = (int)strlen(buf);
    if (!multi && !by_key && c->key_pressed[LG_KEY_ENTER] && !c->compose[0]) { result |= LG_INPUT_ENTER; if (!(flags & LG_EDIT_KEEP_FOCUS)) c->focus = 0; }
    if (c->key_pressed[LG_KEY_ESCAPE]) c->focus = 0;
    return result;
}

/* line numbers: one for every line, not for the folded pieces of a line */
static void lg__edit_gutter(const lg__box *b, const char *buf, int len, float wrap, lg__rect in, float gutter, lg__rect cl, int focused) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    float lh = lg__line_h(), y = in.y, gx = b->lay.x0 + gutter - s->padding_x;
    int a, e, next, line = 0;
    for (a = 0;; a = next, y += lh) {
        e = lg__trow(buf, a, len, wrap, &next);
        if (a == 0 || buf[a - 1] == '\n') {
            line++;
            if (y + lh > cl.y && y < cl.y + cl.h) {
                char num[12];
                int n = lg__itoa((unsigned int)line, num), here = focused && c->caret >= a && c->caret <= lg__line_end(buf, a, len);
                lg__text(gx - s->padding_x - lg__text_w(num, num + n), y, num, num + n, lg__col(here ? LG_COL_TEXT : LG_COL_TEXT_DIM));
            }
        }
        if (e >= len) break;
    }
    lg__fill(lg__r(gx, b->inner.y, 1, b->inner.h), lg__col(LG_COL_SEPARATOR));
}

/* the word an input method is composing, at the caret */
static void lg__edit_composing(void) {
    lg__ctx *c = &lg__c;
    const char *t = c->compose, *te = t + strlen(t);
    int layer = c->layer;
    float lh = lg__line_h(), tw = lg__text_w(t, te);
    lg__rect box = lg__r(c->ime.x - 2, c->ime.y - 1, tw + 4, lh + 2);
    c->layer = 0x7FFFFFE8;
    lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
    lg__fill(box, lg__col(LG_COL_FRAME_HOVER));
    lg__text(c->ime.x, c->ime.y, t, te, lg__col(LG_COL_TEXT));
    lg__fill(lg__r(c->ime.x, c->ime.y + lh - 1, tw, 1), lg__col(LG_COL_ACCENT));     /* underlined, as composing text is */
    if (((int)(c->time * 2) & 1) == 0) lg__fill(lg__r(c->ime.x + lg__text_w(t, t + c->compose_caret), c->ime.y, 1, lh), lg__col(LG_COL_TEXT));
    lg__pop_clip();
    c->layer = layer;
}

/* the field, as screen readers see it */
static void lg__edit_describe(unsigned int id, const char *label, const char *buf, int flags, lg__rect r) {
    lg__ctx *c = &lg__c;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    const char *le = lg__label_end(label);
    int role = multi ? LG_ROLE_TEXT_EDITOR : secret ? LG_ROLE_PASSWORD_FIELD : LG_ROLE_TEXT_FIELD;
    int i;
    if (lg__ax_add(role, id, r, le > label ? label : c->edit_hint, le > label ? le : 0,
                   LG_ACCESS_FOCUSABLE | (fixed ? LG_ACCESS_READ_ONLY : LG_ACCESS_EDITABLE) | (multi ? LG_ACCESS_MULTILINE : 0)) < 0) return;
    i = c->ax_last;
    if (secret) c->ax_soff[i * 4 + 2] = lg__ax_dots(buf);       /* how long it is, never what it is */
    else lg__ax_set_text(i, 2, buf, 0);
    if (le > label && c->edit_hint) lg__ax_set_text(i, 1, c->edit_hint, 0);
    if (c->focus == id) { c->ax[i].caret = lg__ax_chars(buf, c->caret); c->ax[i].selection = lg__ax_chars(buf, c->sel); }
}

/* One-line fields and many-line editors are the same thing; the editor sits in a scrolling panel.
   at: a one-line field exactly there, taking no room in the layout (a slider being typed into). */
static int lg__edit(unsigned int id, const char *label, char *buf, int cap, int flags, float pw, float ph, const lg__rect *at) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__box *b = 0;
    lg__rect r, in, cl;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    int len = (int)strlen(buf), hov, held, result = 0, focused, i, a, e, next, sa, sb, rows = 1, caret0, by_key, page = 1;
    int lines = 1, caret_row;
    int selection_requested = 0;
    lg__ax_request request;
    int shift = c->key_down[LG_KEY_SHIFT];
    float lh = lg__line_h(), scroll, max_w = 0, view = 0, y, wrap = -1, gutter = 0;

    if (multi) {
        b = lg__panel(lg__hash("#edit", 5, id), pw, ph, 0, s->padding_x, c->focus == id ? LG_COL_FRAME_HOVER : LG_COL_FRAME,
                      c->focus == id ? LG_COL_ACCENT : LG_COL_BORDER);
        if (!(flags & LG_EDIT_NO_LINE_NUMBERS)) {       /* room for the line numbers: at least two digits */
            int digits = 2, n;
            for (i = 0; i < len; i++) lines += buf[i] == '\n';
            for (n = lines; n >= 100; n /= 10) digits++;
            gutter = (float)digits * lg__text_w("0", &"0"[1]) + 2 * s->padding_x;
        }
        r = lg__r(b->inner.x, b->inner.y, b->lay.x1 + b->pad - b->inner.x, b->inner.h);     /* all but the scrollbar */
        in = lg__r(b->lay.x0 + gutter, b->lay.cy, lg__max(1, b->lay.x1 - b->lay.x0 - gutter), lh);
        view = b->inner.h - 2 * b->pad;
        page = (int)(view / lh) > 1 ? (int)(view / lh) - 1 : 1;
        wrap = (flags & LG_EDIT_WRAP) ? in.w : 0;
    } else {
        r = at ? *at : lg__place(lg__field_width(label), lh + 2 * s->padding_y);
        in = lg__r(r.x + s->padding_x, r.y + lg__floor((r.h - lh) / 2), r.w - 2 * s->padding_x, lh);
    }

    lg__widget(id, r, &hov, &held);
    by_key = c->item_key;
    if (c->nax_do) {            /* a screen reader set the text, or moved the caret */
        char *t = 0;
        float at;
        if (lg__ax_take(id, LG_ACCESS_SET_TEXT, 0, &t)) {
            if (t && !fixed) {
                int n = (int)strlen(t);
                if (n > cap - 1) n = cap - 1;
                while (n > 0 && ((unsigned char)t[n] & 0xC0) == 0x80) n--;      /* never half a character */
                memcpy(buf, t, (size_t)n);
                buf[n] = 0;
                len = n;
                result |= LG_INPUT_CHANGED;
                if (c->focus == id) c->caret = c->sel = len;
            }
            LOGUIA_FREE(t);
        }
        if (lg__ax_take(id, LG_ACCESS_SET_CARET, &at, 0) && c->focus == id) {
            c->caret = c->sel = lg__ax_bytes(buf, (int)at);
            c->edit_trailing = c->edit_sel_trailing = 0;
        }
    }
    if (hov && c->mpressed[1] && !c->active) {     /* a right click: the field's menu, at the mouse */
        if (c->focus != id) { c->focus = id; c->edit_multi = multi; c->edit_scroll = 0; c->sel = c->caret = len; }
        c->edit_menu = id;
        lg__open_popup(lg__hash("#editmenu", 9, 0), c->mx, c->my, 0);
    }
    if (secret) c->mask_cp = lg__find_glyph(0x2022) ? 0x2022 : '*';      /* a bullet, when the font has one */
    if (c->nav_arrived == id || by_key) {       /* the keyboard came here: start typing */
        c->nav_arrived = 0;
        c->focus = id; c->edit_multi = multi; c->edit_scroll = 0;
        c->sel = 0; c->caret = multi ? 0 : len;
        c->edit_sel_trailing = 0; c->edit_trailing = !multi;
    }
    if (c->item_pressed) {
        int twice = c->click_id == id && c->time - c->click_time < 0.35;
        if (c->focus != id) { c->focus = id; c->edit_scroll = 0; }
        c->edit_multi = multi;
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y, &c->edit_trailing);
        if (!shift) lg__edit_anchor();
        if (twice) { c->sel = lg__line_start(buf, c->caret); c->caret = lg__line_end(buf, c->caret, len); c->edit_sel_trailing = 0; c->edit_trailing = 1; }   /* a double click takes the line */
        c->click_id = twice ? 0 : id;
        c->click_time = c->time;
        c->focus_keep = 1;
    } else if (held && c->focus == id && (c->mx != c->pmx || c->my != c->pmy)) {
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y, &c->edit_trailing);     /* dragging selects */
    }
    if (c->focus == id && c->nav_show && c->nav_id != id) c->focus = 0;     /* Tab went on to another widget */
    if (lg__ax_take_request(id, LG__AX_SELECT_TEXT, &request)) {
        c->focus = c->nav_id = id;
        if (c->nav_arrived == id) c->nav_arrived = 0;
        c->edit_multi = multi;
        c->sel = lg__ax_bytes(buf, request.start);
        c->caret = lg__ax_bytes(buf, request.end);
        c->edit_sel_trailing = 0; c->edit_trailing = request.end > request.start;
        selection_requested = 1;
        LOGUIA_FREE(request.text);
    }
    focused = c->focus == id;
    caret0 = c->caret;

    if (focused) {
        result |= lg__edit_keys(id, buf, cap, flags, wrap, page, by_key);
        len = (int)strlen(buf);
    }

    /* how big the text is */
    for (a = 0;; a = next) {
        e = lg__trow(buf, a, len, wrap, &next);
        if (wrap <= 0) max_w = lg__max(max_w, lg__edit_row_width(buf, len, wrap, a, e));
        if (e >= len) break;
        rows++;
    }
    if (multi) lg__place(in.w + gutter, lh * (float)rows);
    caret_row = lg__cursor_row(buf, len, wrap, c->caret < len ? c->caret : len, c->edit_trailing, &a, &e);
    if (focused) {      /* keep the caret in view */
        float cx = lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
        if (cx - c->edit_scroll > in.w - 2) c->edit_scroll = cx - in.w + 2;
        if (cx - c->edit_scroll < 0) c->edit_scroll = cx;
        c->edit_scroll = wrap > 0 ? 0 : lg__max(0, lg__min(c->edit_scroll, lg__max(0, max_w - in.w + 2)));
        if (multi && (c->caret != caret0 || result || selection_requested)) {
            float cy = lh * (float)caret_row;
            if (cy < b->scroll) b->scroll = cy;
            else if (cy + lh > b->scroll + view) b->scroll = cy + lh - view;
        }
    }
    if (lg__ax_take_request(id, LG__AX_SCROLL_TEXT, &request)) {
        if (b) {
            int at = lg__ax_bytes(buf, request.value != 0 ? request.start : request.end);
            int target;
            float top;
            if (!request.value && request.end > request.start) at = lg__prev_char(buf, at);
            target = lg__row_of(buf, len, wrap, at, &a, &e);
            top = lh * (float)target;
            b->scroll = request.value != 0 ? top : top + lh - view;
            b->scroll = lg__clamp(b->scroll, 0, lg__max(0, lh * (float)rows - view));
        }
        LOGUIA_FREE(request.text);
    }
    scroll = focused ? lg__floor(c->edit_scroll) : 0;

    if (!multi) {
        float hot = lg__hot(id, hov || focused), rad = lg__part_round(r.h);
        if (!lg__paint(LG_PART_FIELD, r, hot, 0, focused, 0, 0, 0)) {
            lg__sunken(r, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), hot), rad);
            lg__field_edge(r, rad, focused ? lg__col(LG_COL_ACCENT) : lg_mix(lg__col(LG_COL_BORDER), lg__col(LG_COL_ACCENT), hot * 0.4f));
        }
    }
    cl = lg__clip();
    if (gutter > 0) lg__edit_gutter(b, buf, len, wrap, in, gutter, cl, focused);
    lg__push_clip(lg__r(in.x, r.y, in.w, r.h));
    cl = lg__clip();
    if (!multi && !len && c->edit_hint && !(focused && c->compose[0])) {
        unsigned int mask = c->mask_cp;
        c->mask_cp = 0;             /* the hint itself is no secret */
        lg__text(in.x, in.y, c->edit_hint, c->edit_hint + strlen(c->edit_hint), lg__col(LG_COL_TEXT_DIM));
        c->mask_cp = mask;
    }
    sa = c->caret < c->sel ? c->caret : c->sel; sb = c->caret < c->sel ? c->sel : c->caret;
    for (a = 0, y = in.y, i = 0;; a = next, y += lh, i++) {
        float x = in.x - scroll;
        int visible = y + lh > cl.y && y < cl.y + cl.h, shaped = 0;
#ifdef LOGUIA_SHAPING
        lg__shape_row row = {0, 0, 0, 0};
#endif
        e = lg__trow(buf, a, len, wrap, &next);
#ifdef LOGUIA_SHAPING
        shaped = visible && lg__edit_shape(buf, len, wrap, a, e, &row, 0, 0, 0);
#endif
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
        if (!secret) lg__uia_record_text(id, buf, a, e, next, x, y, lh, cl,
#ifdef LOGUIA_SHAPING
                                         shaped ? row.clusters : NULL, shaped ? row.count : 0);
#else
                                         NULL, 0);
#endif
#endif
        if (visible) {
#ifdef LOGUIA_SHAPING
            if (shaped) {
                if (focused && sa != sb)
                    lg__edit_visual_selection(&row, sa - a, sb - a, e - a, next - a, x, y, lh, lg__text_w(" ", &" "[1]) / 2);
                x = lg__floor(x * c->pixel_scale) / c->pixel_scale;
                lg__edit_shape(buf, len, wrap, a, e, &row, x, y, 1);
            }
#endif
            if (!shaped) {
                if (focused && sa != sb && sa <= e && sb >= a) {
                    float x0 = lg__text_w(buf + a, buf + (sa > a ? sa : a)), x1 = lg__text_w(buf + a, buf + (sb < e ? sb : e));
                    if (sb > e) x1 += lg__text_w(" ", &" "[1]) / 2;
                    lg__fill(lg__r(x + x0, y, x1 - x0, lh), lg__col(LG_COL_TEXT_SELECT));
                }
                lg__text(x, y, buf + a, buf + e, lg__col(LG_COL_TEXT));
            }
            if (focused && i == caret_row) {
                float cx = x + lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
                c->ime = lg__r(cx, y, 1, lh);           /* where the system puts its list of candidates */
                c->ime_frame = c->frame;
                if (((int)(c->time * 2) & 1) == 0 && !c->compose[0]) lg__fill(lg__r(cx, y, 1, lh), lg__col(LG_COL_TEXT));
            }
        }
#ifdef LOGUIA_SHAPING
        LOGUIA_FREE(row.clusters);
#endif
        if (e >= len) break;
    }
    lg__pop_clip();
    c->mask_cp = 0;
    if (focused && c->compose[0] && c->ime_frame == c->frame) lg__edit_composing();
    if (multi) {
        lg__end_panel();
        c->item_rect = b->rect;
        c->item_hovered = hov;
    } else if (!at) {
        lg__label_after(r, label);
    }
    c->item_id = id;
    lg__edit_describe(id, label, buf, flags, multi ? b->rect : r);
    lg__ring(multi ? b->rect : r);
    if (c->edit_menu == id) {   /* its menu is drawn when its window ends (lg__edit_menu), in the window's own style */
        c->edit_menu_box = c->win;
        c->edit_menu_flags = (fixed ? 1 : 0) | (secret ? 2 : 0);
    }
    return result;
}
/* the flags lg_set_next_edit_flags asked for, once */
static int lg__next_edit_flags(void) { int f = lg__c.next_edit_flags; lg__c.next_edit_flags = 0; return f; }
static int lg__input(const char *label, char *buf, int cap, int flags, float w, float h) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(flags & LG__EDIT_MULTI ? LG_NODE_EDITOR : LG_NODE_INPUT, id, label, &w, &h);
    result = lg__edit(id, label, buf, cap, flags, w, h, 0);
    lg__im_end(0);
    return result;
}
LGDEF int lg_input_text(const char *label, char *buf, int cap) { return lg__input(label, buf, cap, lg__next_edit_flags(), 0, 0); }
LGDEF int lg_input_text_hint(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__input(label, buf, cap, lg__next_edit_flags(), 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_password(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__input(label, buf, cap, LG_EDIT_PASSWORD | lg__next_edit_flags(), 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_text_multiline(const char *label, char *buf, int cap, float w, float h, int flags) {
    return lg__input(label, buf, cap, (flags & 0xFF) | LG__EDIT_MULTI, w, h);
}
/* -------- src/core/controls.c */
/* Radio buttons, switches, spin boxes, toolbars and scrolling lists. */
#include <stdlib.h>

static int lg__choice(const char *label, int value, int radio) {
    lg_style *s = &lg__c.style;
    const char *end = lg__label_end(label);
    float h = lg__line_h(), w = radio ? h : 1.8f * h;
    lg__rect r = lg__place(w + (end > label ? s->spacing_x + lg__text_w(label, end) : 0), h);
    unsigned int id = lg__id(label);
    int hover, clicked = lg__widget(id, r, &hover, NULL);
    float cy = r.y + r.h / 2, t;
    if (clicked) value = radio || !value;
    t = lg__anim_key(lg__hash("#switch", 7, id), (float)value, s->material.motion);
    lg__ax_add(radio ? LG_ROLE_RADIO : LG_ROLE_TOGGLE_BUTTON, id, r, label, end,
               LG_ACCESS_FOCUSABLE | LG_ACCESS_CHECKABLE | (value ? LG_ACCESS_CHECKED : 0));
    if (radio) {
        lg_draw_circle(r.x + h / 2, cy, h / 2, lg__col(LG_COL_BORDER));
        lg_draw_circle(r.x + h / 2, cy, h / 2 - 1, lg__col(hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME));
        if (value) lg_draw_circle(r.x + h / 2, cy, h / 4, lg__col(LG_COL_ACCENT));
    } else {
        lg_draw_rounded(r.x, cy - h / 2, w, h, h / 2,
                        lg_mix(lg__col(hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME), lg__col(LG_COL_ACCENT), t));
        lg_draw_circle(r.x + h / 2 + t * (w - h), cy, h / 2 - 2, lg__col(LG_COL_TEXT));
    }
    if (end > label) lg__text(r.x + w + s->spacing_x, cy - h / 2, label, end, lg__col(LG_COL_TEXT));
    lg__ring(r);
    return clicked;
}
LGDEF int lg_radio(const char *label, int *selection, int choice) {
    int changed = 0;
    lg__im_begin(LG__CSS_RADIO, lg__id(label), label, 0, 0);
    if (lg__choice(label, *selection == choice, 1) && *selection != choice) { *selection = choice; changed = 1; }
    lg__im_end(*selection == choice);
    return changed;
}
LGDEF int lg_toggle(const char *label, int *value) {
    int clicked;
    lg__im_begin(LG__CSS_TOGGLE, lg__id(label), label, 0, 0);
    clicked = lg__choice(label, *value != 0, 0);
    if (clicked) *value = !*value;
    lg__im_end(*value != 0);
    return clicked;
}

static int lg__spin_int(const char *label, int *value, int min, int max, int step) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    unsigned int id = lg__id(label);
    float h = lg__line_h() + 2 * s->padding_y, w = lg__max(lg__field_width(label), h * 3);
    lg__rect r = lg__place(w, h), number = lg__r(r.x + h, r.y, r.w - h * 2, r.h);
    int old = *value, hov, held, direction = 0, n, typing;
    char text[32], *end;
    long parsed;
    double v;
    if (min > max) { int t = min; min = max; max = t; }
    if (step < 1) step = 1;
    if (lg__ax_take(id, LG_ACCESS_SET_VALUE, &w, NULL) && w == w)
        *value = w <= (double)min ? min : w >= (double)max ? max : (int)w;
    typing = c->num_id == id && c->num_frame == c->frame - 1 && c->focus == id;
    if (typing) {
        lg__edit(id, label, c->num, (int)sizeof c->num, 0, 0, 0, &number);
        c->num_frame = c->frame;
        if (c->focus != id) {
            parsed = strtol(c->num, &end, 10);
            if (!c->key_pressed[LG_KEY_ESCAPE] && end != c->num && !*end)
                *value = parsed < min ? min : parsed > max ? max : (int)parsed;
            c->num_id = 0;
        }
    } else if (lg__widget(id, number, &hov, NULL)) {
        /* Print the exact integer, including values that a float cannot represent. */
        n = lg__itoa_signed(*value, c->num);
        c->num_id = c->focus = id; c->num_frame = c->frame;
        c->focus_seen = c->focus_keep = 1; c->caret = n; c->sel = 0; c->edit_multi = 0; c->edit_scroll = 0;
    }
    if (!typing) {
        lg__fillr(number, lg__col(LG_COL_FRAME));
        n = lg__itoa_signed(*value, text);
        lg__push_clip(number);
        lg__text(number.x + (number.w - lg__text_w(text, text + n)) / 2, r.y + s->padding_y, text, text + n, lg__col(LG_COL_TEXT));
        lg__pop_clip();
        lg__ring(number);
    }
    if (!typing && lg__ax_add(LG_ROLE_SPIN_BUTTON, id, r, label, lg__label_end(label), LG_ACCESS_FOCUSABLE) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->value = (float)*value; a->min = (float)min; a->max = (float)max; a->step = (float)step;
    }
    {
        int i;
        for (i = 0; i < 2; i++) {
            const char *mark = i ? "+" : "-";
            lg__rect b = lg__r(i ? r.x + r.w - h : r.x, r.y, h, r.h);
            unsigned int bid = lg__hash(mark, 1, id);
            if (lg__behavior(bid, b, &hov, &held)) direction = i ? 1 : -1;
            lg__raised(b, lg__col(held ? LG_COL_BUTTON_ACTIVE : hov ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON), s->rounding, held);
            lg__text(b.x + (h - lg__text_w(mark, mark + 1)) / 2, r.y + s->padding_y, mark, mark + 1, lg__col(LG_COL_TEXT));
        }
    }
    if (!typing && c->nav_show && c->nav_id == id)
        direction += c->key_pressed[LG_KEY_RIGHT] - c->key_pressed[LG_KEY_LEFT];
    v = (double)*value + (double)direction * step;
    *value = v < min ? min : v > max ? max : (int)v;
    lg__label_after(r, label);
    c->item_id = id; c->item_rect = r;
    if (*value != old) lg_request_frame();
    return *value != old;
}
LGDEF int lg_spin_int(const char *label, int *value, int min, int max, int step) {
    int result;
    lg__im_begin(LG__CSS_SPIN, lg__id(label), label, 0, 0);
    result = lg__spin_int(label, value, min, max, step);
    lg__im_end(0);
    return result;
}

static int lg__splitter(const char *name, lg_rect area, int axis, float *first_size, float first_min, float second_min,
                      lg_rect *first, lg_rect *second) {
    lg__ctx *c = &lg__c;
    float length = axis == LG_VERTICAL ? area.h : area.w, bar, lo, hi, pos, mouse, requested;
    unsigned int id;
    int hover, held;
    lg_rect grip = area, a = area, b = area;
    if (!first_size || !name || !c->box || !(length >= 0) || (axis != LG_HORIZONTAL && axis != LG_VERTICAL)) return 0;
    bar = lg__min(6, length);
    lo = lg__clamp(first_min, 0, length - bar);
    hi = lg__clamp(length - bar - second_min, lo, length - bar);
    pos = lg__clamp(*first_size, lo, hi);
    id = lg__id(name);
    if (axis == LG_VERTICAL) { grip.y += pos; grip.h = bar; mouse = c->my - area.y; }
    else { grip.x += pos; grip.w = bar; mouse = c->mx - area.x; }
    if (axis == LG_VERTICAL && c->nav_show && c->nav_id == id &&
        (c->key_pressed[LG_KEY_DOWN] || c->key_pressed[LG_KEY_UP])) c->nav_req = 0;
    lg__widget(id, grip, &hover, &held);
    if (c->item_pressed) c->grab_x = mouse - pos;
    else if (held) pos = mouse - c->grab_x;
    if (lg__ax_take(id, LG_ACCESS_SET_VALUE, &requested, NULL) && requested == requested) pos = requested;
    if (c->nav_show && c->nav_id == id)
        pos += 8 * (float)(c->key_pressed[axis == LG_VERTICAL ? LG_KEY_DOWN : LG_KEY_RIGHT] -
                          c->key_pressed[axis == LG_VERTICAL ? LG_KEY_UP : LG_KEY_LEFT]);
    pos = lg__clamp(pos, lo, hi);
    if (axis == LG_VERTICAL) { grip.y = area.y + pos; a.h = pos; b.y += pos + bar; b.h -= pos + bar; }
    else { grip.x = area.x + pos; a.w = pos; b.x += pos + bar; b.w -= pos + bar; }
    lg__fillr(grip, lg__col(held || hover ? LG_COL_ACCENT : LG_COL_SEPARATOR));
    lg__ax_add(LG_ROLE_SPLITTER, id, grip, name, lg__label_end(name), LG_ACCESS_FOCUSABLE);
    lg_access_value(pos, lo, hi, NULL);
    if (c->ax_on && c->ax_last >= 0) c->ax[c->ax_last].step = 8;
    lg__ring(grip);
    c->item_rect = grip;
    if (first) *first = a;
    if (second) *second = b;
    if (pos == *first_size) return 0;
    *first_size = pos;
    lg_request_frame();
    return 1;
}
LGDEF int lg_splitter(const char *name, lg_rect area, int axis, float *first_size, float first_min, float second_min,
                      lg_rect *first, lg_rect *second) {
    int result;
    lg__im_begin(LG__CSS_SPLITTER, lg__id(name), name, 0, 0);
    result = lg__splitter(name, area, axis, first_size, first_min, second_min, first, second);
    lg__im_end(0);
    return result;
}

LGDEF void lg_begin_toolbar(const char *name) {
    lg__layout *lay;
    lg__im_begin(LG__CSS_TOOLBAR, lg__id(name), name, 0, 0);
    lay = &lg__c.box->lay;
    lg_access_begin_group(LG_ROLE_TOOLBAR, name, lg__next_x(), lay->cy, lg_available_width(),
                          lg__line_h() + 2 * lg__c.style.padding_y);
    lg_push_id_str(name);
    lg__im_mark((const void *)(size_t)(0x10000 + lg__c.nids));
}
LGDEF int lg_toolbar_button(const char *label) {
    int clicked = lg_button(label);
    lg_same_line();
    return clicked;
}
LGDEF void lg_toolbar_separator(void) {
    lg__rect r;
    lg__im_begin(LG_NODE_SEPARATOR, 0, 0, 0, 0);
    r = lg__place(1, lg__line_h());
    lg__fill(r, lg__col(LG_COL_SEPARATOR));
    lg__im_end(0);
    lg_same_line();
}
LGDEF void lg_end_toolbar(void) {
    lg__im_close((const void *)(size_t)(0x10000 + lg__c.nids));
    lg__c.box->lay.same_line = 0;
    lg_pop_id();
    lg_access_end_group();
}

LGDEF int lg_virtual_list_begin(const char *name, int count, float row_height, float w, float h, int *first, int *end) {
    lg__ctx *c = &lg__c;
    lg__box *b;
    unsigned int id;
    float view, scroll, total, bottom, top;
    lg__rect clip;
    int lo, hi;
    if (!c->box || !name || count < 0 || !(row_height >= 1 && row_height <= 1e6f) ||
        (double)count * row_height > 1e9 || c->nids >= LOGUIA_ID_STACK || c->nclips > LOGUIA_CLIP_STACK - 2 ||
        !(w >= -1e6f && w <= 1e6f && h >= -1e6f && h <= 1e6f)) return 0;
    id = lg__id(name);
    b = lg__box_slot(id);
    if (!b || (b->id == id && b->last_frame == c->frame)) return 0;
    total = row_height * (float)count;
    if (b->id == id) b->content_h = total;
    lg__im_begin(LG__CSS_LIST, id, name, &w, &h);
    lg__begin_panel(id, name, w, h, 0);
    lg__im_mark(c->box);             /* lg_end_panel closes it */
    b = c->box;
    b->row_height = row_height; b->row_count = count;
    view = lg__max(0, b->inner.h - 2 * b->pad);
    scroll = lg__clamp(b->scroll, 0, lg__max(0, total - view));
    b->lay.cy += b->scroll - scroll;
    b->scroll = scroll;
    clip = lg__clip();
    top = b->inner.y + b->pad;
    lo = (int)(lg__min(total, scroll + lg__clamp(clip.y - top, 0, view)) / row_height);
    bottom = lg__min(total, scroll + lg__clamp(clip.y + clip.h - top, 0, view)) / row_height;
    hi = (int)bottom + (bottom > (float)(int)bottom);
    if (clip.w <= 0 || clip.h <= 0 || view <= 0) hi = lo;
    if (lo > count) lo = count;
    if (hi > count) hi = count;
    if (first) *first = lo;
    if (end) *end = hi;
    return 1;
}
LGDEF void lg_virtual_list_row(int row) {
    lg__box *b = lg__c.box;
    LOGUIA_ASSERT(b && b->row_height > 0 && row >= 0 && row < b->row_count);
    lg_set_cursor(b->lay.x0, b->inner.y + b->pad - b->scroll + (float)row * b->row_height);
}
LGDEF void lg_virtual_list_end(void) {
    lg__box *b = lg__c.box;
    LOGUIA_ASSERT(b && b->row_height > 0);
    b->lay.max_y = b->inner.y + b->pad - b->scroll + b->row_height * (float)b->row_count;
    b->row_height = 0;
    lg__c.has_next_pos = 0;
    lg_end_panel();
}

LGDEF int lg_list_view(const char *name, int count, int *selected, lg_list_text text, void *user, float w, float h) {
    lg__ctx *c = &lg__c;
    lg__box *b;
    float rh = lg__line_h() + 2 * lg__c.style.padding_y + lg__c.style.spacing_y;
    float jump = -1;
    int lo, hi, row, old, moved = 0;
    if (!selected || !text || !lg_virtual_list_begin(name, count, rh, w, h, &lo, &hi)) return 0;
    b = c->box;
    if (c->ax_on && c->ax_last >= 0) c->ax[c->ax_last].role = LG_ROLE_LIST;
    old = *selected;
    if (*selected < -1 || *selected >= count) *selected = -1;
    for (row = lo; row < hi; row++) {
        const char *label = text(row, user);
        unsigned int id = lg__hash(&row, (int)sizeof row, lg__seed());
        if (!moved && c->nav_show && c->nav_id == id && !c->focus && !c->npopups) {
            int step = (int)(c->key_pressed[LG_KEY_DOWN] != 0) - (int)(c->key_pressed[LG_KEY_UP] != 0);
            if (step) {
                int next = row + step;
                c->nav_req = c->nav_take = 0;
                moved = 1;
                if (next >= 0 && next < count) {
                    if (next < lo) jump = (float)next * rh;
                    if (next >= hi) jump = (float)(next + 1) * rh - (b->inner.h - 2 * b->pad);
                    c->nav_id = lg__hash(&next, (int)sizeof next, lg__seed());
                    *selected = next;
                    lg_request_frame();
                }
            }
        }
        lg_virtual_list_row(row);
        if (lg__selectable(id, label ? label : "", row == *selected)) *selected = row;
    }
    if (jump >= 0) b->scroll = jump;
    lg_virtual_list_end();
    return *selected != old;
}
/* -------- src/core/dock_text.c */
/* ---------------------------------------------------------------- the docked layout as text */

/* One line per place ("N") and per window ("W"), each a list of whole numbers. */
static void lg__save_num(char *buf, int cap, int *n, int negative, unsigned int v, char end) {
    char t[12];
    int i, len = lg__itoa(v, t);
    if (negative) { if (*n < cap - 1) buf[*n] = '-'; ++*n; }
    for (i = 0; i < len; i++, ++*n) if (*n < cap - 1) buf[*n] = t[i];
    if (*n < cap - 1) buf[*n] = end;
    ++*n;
}
static void lg__save_int(char *buf, int cap, int *n, float v, char end) {
    int i = (int)lg__floor(v + 0.5f);
    lg__save_num(buf, cap, n, i < 0, i < 0 ? (unsigned int)-i : (unsigned int)i, end);
}
LGDEF int lg_dock_save(char *buf, int cap) {
    lg__ctx *c = &lg__c;
    int n = 0, i;
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) {
        lg__dock *d = &c->docks[i];
        if (d->kind == LG__D_FREE) continue;
        if (n < cap - 1) buf[n] = 'N';
        n++;
        lg__save_int(buf, cap, &n, (float)i, ' ');          lg__save_int(buf, cap, &n, (float)d->kind, ' ');
        lg__save_int(buf, cap, &n, (float)d->a, ' ');       lg__save_int(buf, cap, &n, (float)d->b, ' ');
        lg__save_int(buf, cap, &n, d->share * 10000, ' ');  lg__save_int(buf, cap, &n, (float)d->centre, ' ');
        lg__save_num(buf, cap, &n, 0, d->tab, ' ');         lg__save_int(buf, cap, &n, (float)(d->parent < 0 && i), ' ');
        lg__save_int(buf, cap, &n, d->fr.x, ' ');           lg__save_int(buf, cap, &n, d->fr.y, ' ');
        lg__save_int(buf, cap, &n, d->fr.w, ' ');           lg__save_int(buf, cap, &n, d->fr.h, '\n');
    }
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
        lg__box *b = &c->boxes[i];
        if (!b->id || !b->is_window || b->is_popup || !b->placed || (b->flags & LG__WINDOW_BAR)) continue;
        if (n < cap - 1) buf[n] = 'W';
        n++;
        lg__save_num(buf, cap, &n, 0, b->id, ' ');          lg__save_int(buf, cap, &n, (float)b->dock, ' ');
        lg__save_int(buf, cap, &n, (float)b->order, ' ');   lg__save_int(buf, cap, &n, b->fw, ' ');
        lg__save_int(buf, cap, &n, b->fh, ' ');             lg__save_int(buf, cap, &n, b->rect.x, ' ');
        lg__save_int(buf, cap, &n, b->rect.y, ' ');         lg__save_int(buf, cap, &n, b->dock ? b->fw : b->rect.w, ' ');
        lg__save_int(buf, cap, &n, b->dock ? b->fh : b->rect.h, '\n');
    }
    if (cap > 0) buf[n < cap ? n : cap - 1] = 0;
    return n;
}
static void lg__dock_reset(void) {
    lg__ctx *c = &lg__c;
    int i;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].dock) lg__undock(&c->boxes[i]);
    memset(c->docks, 0, sizeof c->docks);
    c->docks[0].kind = LG__D_HOLE; c->docks[0].parent = -1;
    c->drop_side = 0;
}
LGDEF void lg_dock_load(const char *text) {
    lg__ctx *c = &lg__c;
    const char *s = text;
    unsigned char seen[LOGUIA_MAX_DOCKS];
    int i, k, ok = 1, floats[LOGUIA_MAX_DOCKS];
    lg__dock_reset();
    memset(floats, 0, sizeof floats);
    while (*s) {
        double v[12];
        int count = 0, tag = *s++;
        memset(v, 0, sizeof v);
        if (tag == '\n') continue;
        while (*s && *s != '\n') {
            double x = 0;
            int neg = 0;
            if (*s == '-' && s[1] >= '0' && s[1] <= '9') { neg = 1; s++; }
            if (*s < '0' || *s > '9') { s++; continue; }
            for (; *s >= '0' && *s <= '9'; s++) x = x * 10 + (*s - '0');
            if (count < 12) v[count++] = neg ? -x : x;
        }
        if (*s) s++;
        if (tag == 'N' && count >= 12 && v[0] >= 0 && v[0] < LOGUIA_MAX_DOCKS && v[1] >= LG__D_HOLE && v[1] <= LG__D_ROWS) {
            lg__dock *d = &c->docks[(int)v[0]];
            memset(d, 0, sizeof *d);
            d->kind = (int)v[1]; d->parent = -1;
            d->a = v[2] > 0 && v[2] < LOGUIA_MAX_DOCKS ? (int)v[2] : 0; d->b = v[3] > 0 && v[3] < LOGUIA_MAX_DOCKS ? (int)v[3] : 0;
            d->share = d->kind >= LG__D_COLS ? lg__clamp((float)v[4] / 10000, 0.02f, 0.98f) : 0; d->centre = v[5] != 0;
            d->tab = v[6] > 0 && v[6] < 4294967296.0 ? (unsigned int)v[6] : 0;
            floats[(int)v[0]] = v[7] != 0;
            d->fr = lg__r((float)v[8], (float)v[9], (float)v[10], (float)v[11]);
        } else if (tag == 'W' && count >= 9 && v[0] >= 1 && v[0] < 4294967296.0) {
            int is_new;
            lg__box *b = lg__get_box((unsigned int)v[0], &is_new);
            if (is_new) { b->is_window = 1; b->z = ++c->top_z; b->last_frame = c->frame; }
            if (!b->is_window || b->is_popup) continue;
            b->placed = 1;
            b->dock = v[1] >= 1 && v[1] <= LOGUIA_MAX_DOCKS ? (int)v[1] : 0;
            b->order = (int)v[2];
            if (b->order > c->dock_order) c->dock_order = b->order;
            b->fw = (float)v[3]; b->fh = (float)v[4];
            b->rect = lg__r((float)v[5], (float)v[6], (float)v[7], (float)v[8]);
        }
    }
    /* a text that was damaged must not leave a tree with loops or loose ends: every place has to hang, once, under a top */
    if (c->docks[0].kind == LG__D_FREE) ok = 0;
    for (i = 0; i < LOGUIA_MAX_DOCKS && ok; i++) {
        lg__dock *d = &c->docks[i];
        if (d->kind < LG__D_COLS) continue;
        if (!d->a || !d->b || d->a == d->b || c->docks[d->a].kind == LG__D_FREE || c->docks[d->b].kind == LG__D_FREE ||
            c->docks[d->a].parent >= 0 || c->docks[d->b].parent >= 0) { ok = 0; break; }
        c->docks[d->a].parent = c->docks[d->b].parent = i;
    }
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) {
        seen[i] = c->docks[i].kind != LG__D_FREE && c->docks[i].parent < 0;
        if (i && seen[i] && !floats[i]) ok = 0;         /* only groups that float may be a top besides the screen */
        if (seen[i] && i) c->docks[i].z = ++c->top_z;
    }
    for (k = 0; k < LOGUIA_MAX_DOCKS && ok; k++)
        for (i = 0; i < LOGUIA_MAX_DOCKS; i++)
            if (seen[i] && c->docks[i].kind >= LG__D_COLS) seen[c->docks[i].a] = seen[c->docks[i].b] = 1;
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) if (c->docks[i].kind != LG__D_FREE && !seen[i]) ok = 0;
    if (!ok) lg__dock_reset();
    for (i = 0; i < LOGUIA_MAX_BOXES; i++)
        if (c->boxes[i].dock && c->docks[c->boxes[i].dock - 1].kind != LG__D_LEAF) lg__undock(&c->boxes[i]);
    lg__dock_layout();
}

#ifdef LOGUIA_SOFTWARE
/* -------- src/drawing/software.c */
/* ======================================================================================
   LOGUIA_SOFTWARE: draw into a pixel buffer
   ====================================================================================== */
static float lg__edge(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}
/* a pixel exactly on an edge belongs to only one of the two triangles sharing it */
static int lg__owns(float ax, float ay, float bx, float by) { return (ay == by && bx < ax) || by < ay; }
/* how solid the font picture is at (u, v), counted in its pixels; blends the four nearest */
static float lg__soft_font(const lg_font *f, float u, float v) {
    float fx = u - 0.5f, fy = v - 0.5f, top, bottom;
    int x0 = (int)lg__floor(fx), y0 = (int)lg__floor(fy), x1, y1;
    fx -= (float)x0; fy -= (float)y0;
    x1 = x0 + 1; y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= f->width) x1 = f->width - 1;
    if (y1 >= f->height) y1 = f->height - 1;
    if (x0 > x1) x0 = x1;
    if (y0 > y1) y0 = y1;
    top = f->pixels[y0 * f->width + x0] * (1 - fx) + f->pixels[y0 * f->width + x1] * fx;
    bottom = f->pixels[y1 * f->width + x0] * (1 - fx) + f->pixels[y1 * f->width + x1] * fx;
    return (top * (1 - fy) + bottom * fy) / 255.0f;
}
static void lg__soft_blend(unsigned char *p, float r, float g, float b, float al) {
    p[0] = (unsigned char)(p[0] + (r - p[0]) * al + 0.5f);     /* rounded, so a solid colour stays exact */
    p[1] = (unsigned char)(p[1] + (g - p[1]) * al + 0.5f);
    p[2] = (unsigned char)(p[2] + (b - p[2]) * al + 0.5f);
    p[3] = (unsigned char)(p[3] + (255 - p[3]) * al + 0.5f);
}
/* the colour of a picture at (u, v), counted in its pixels; blends the four nearest */
static void lg__soft_image_at(const lg_soft_image *im, float u, float v, float *out) {
    float fx = u - 0.5f, fy = v - 0.5f;
    int x0 = (int)lg__floor(fx), y0 = (int)lg__floor(fy), x1, y1, k;
    const unsigned char *p00, *p10, *p01, *p11;
    fx -= (float)x0; fy -= (float)y0;
    x1 = x0 + 1; y1 = y0 + 1;
    x0 = x0 < 0 ? 0 : x0 >= im->width ? im->width - 1 : x0;  x1 = x1 < 0 ? 0 : x1 >= im->width ? im->width - 1 : x1;
    y0 = y0 < 0 ? 0 : y0 >= im->height ? im->height - 1 : y0; y1 = y1 < 0 ? 0 : y1 >= im->height ? im->height - 1 : y1;
    p00 = im->rgba + ((size_t)y0 * (size_t)im->width + (size_t)x0) * 4; p10 = im->rgba + ((size_t)y0 * (size_t)im->width + (size_t)x1) * 4;
    p01 = im->rgba + ((size_t)y1 * (size_t)im->width + (size_t)x0) * 4; p11 = im->rgba + ((size_t)y1 * (size_t)im->width + (size_t)x1) * 4;
    /* weighted by alpha, so a see-through pixel's colour does not bleed into its neighbours */
    {
        float w00 = (1 - fx) * (1 - fy) * p00[3], w10 = fx * (1 - fy) * p10[3], w01 = (1 - fx) * fy * p01[3], w11 = fx * fy * p11[3];
        float wsum = w00 + w10 + w01 + w11;
        out[3] = wsum / 255.0f;
        for (k = 0; k < 3; k++) out[k] = wsum > 0 ? (p00[k] * w00 + p10[k] * w10 + p01[k] * w01 + p11[k] * w11) / wsum : 0;
    }
}
/* the first pixel whose middle is at or after v */
static int lg__soft_first(float v) { return -(int)lg__floor(0.5f - v); }

LGDEF void lg_soft_render(unsigned char *rgba, int w, int h) {
    const lg_draw_list *d = lg_get_draw_list();
    const lg_font *f = &lg__c.font;
    float sx = lg__c.w > 0 ? (float)w / lg__c.w : 1, sy = lg__c.h > 0 ? (float)h / lg__c.h : 1;
    float fw = (float)f->width, fh = (float)f->height;
    int ci, x, y;
    unsigned int k;
    for (ci = 0; ci < d->cmd_count; ci++) {
        const lg_cmd *cmd = &d->cmds[ci];
        const lg_soft_image *im = (const lg_soft_image *)cmd->texture;
        int cx0 = lg__soft_first(lg__max(0, cmd->clip_x * sx)), cy0 = lg__soft_first(lg__max(0, cmd->clip_y * sy));
        int cx1 = lg__soft_first(lg__min((float)w, (cmd->clip_x + cmd->clip_w) * sx));
        int cy1 = lg__soft_first(lg__min((float)h, (cmd->clip_y + cmd->clip_h) * sy));
        for (k = 0; k + 2 < cmd->index_count; k += 3) {
            const unsigned int *ix = d->indices + cmd->first_index + k;
            const lg_vertex *a = &d->vertices[ix[0]], *b = &d->vertices[ix[1]], *c = &d->vertices[ix[2]];
            float ax = a->x * sx, ay = a->y * sy, bx = b->x * sx, by = b->y * sy, px = c->x * sx, py = c->y * sy, area;
            int x0, y0, x1, y1, flat = im || (a->u == b->u && a->u == c->u && a->v == b->v && a->v == c->v);
            if (im && (!im->rgba || im->width <= 0 || im->height <= 0)) continue;

            /* two triangles that make an upright box of one colour - nearly everything in an
               interface, every letter too - are filled directly, with no edge tests */
            if (k + 5 < cmd->index_count && ix[3] == ix[0] && ix[4] == ix[2]) {
                const lg_vertex *e = &d->vertices[ix[5]];
                if (a->y == b->y && b->x == c->x && c->y == e->y && e->x == a->x && a->x < b->x && a->y < c->y &&
                    memcmp(&a->r, &b->r, 4) == 0 && memcmp(&a->r, &c->r, 4) == 0 && memcmp(&a->r, &e->r, 4) == 0) {
                    float tw = im ? (float)im->width : fw, th = im ? (float)im->height : fh;
                    float al = a->a / 255.0f, du = (c->u - a->u) * tw / (px - ax), dv = (c->v - a->v) * th / (py - ay);
                    x0 = lg__soft_first(ax); x1 = lg__soft_first(px); y0 = lg__soft_first(ay); y1 = lg__soft_first(py);
                    if (x0 < cx0) x0 = cx0;
                    if (y0 < cy0) y0 = cy0;
                    if (x1 > cx1) x1 = cx1;
                    if (y1 > cy1) y1 = cy1;
                    for (y = y0; y < y1; y++) {
                        unsigned char *p = rgba + ((size_t)y * (size_t)w + (size_t)x0) * 4;
                        float v = a->v * th + ((float)y + 0.5f - ay) * dv;
                        for (x = x0; x < x1; x++, p += 4) {
                            float m;
                            if (im) {
                                float t[4];
                                lg__soft_image_at(im, a->u * tw + ((float)x + 0.5f - ax) * du, v, t);
                                m = al * t[3];
                                if (m > 0) lg__soft_blend(p, a->r * t[0] / 255.0f, a->g * t[1] / 255.0f, a->b * t[2] / 255.0f, m > 1 ? 1 : m);
                                continue;
                            }
                            m = flat ? al : al * lg__soft_font(f, a->u * fw + ((float)x + 0.5f - ax) * du, v);
                            if (m >= 1) { p[0] = a->r; p[1] = a->g; p[2] = a->b; p[3] = 255; }
                            else if (m > 0) lg__soft_blend(p, a->r, a->g, a->b, m);
                        }
                    }
                    k += 3;
                    continue;
                }
            }

            area = lg__edge(ax, ay, bx, by, px, py);
            if (area == 0) continue;
            if (area < 0) { const lg_vertex *t = b; float tx = bx, ty = by; b = c; c = t; bx = px; by = py; px = tx; py = ty; area = -area; }
            x0 = (int)lg__max((float)cx0, lg__floor(lg__min(ax, lg__min(bx, px))));
            y0 = (int)lg__max((float)cy0, lg__floor(lg__min(ay, lg__min(by, py))));
            x1 = (int)lg__min((float)cx1, lg__floor(lg__max(ax, lg__max(bx, px))) + 1);
            y1 = (int)lg__min((float)cy1, lg__floor(lg__max(ay, lg__max(by, py))) + 1);
            for (y = y0; y < y1; y++)
                for (x = x0; x < x1; x++) {
                    float qx = (float)x + 0.5f, qy = (float)y + 0.5f;
                    float w0 = lg__edge(bx, by, px, py, qx, qy);
                    float w1 = lg__edge(px, py, ax, ay, qx, qy);
                    float w2 = lg__edge(ax, ay, bx, by, qx, qy);
                    float al;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    if ((w0 == 0 && !lg__owns(bx, by, px, py)) || (w1 == 0 && !lg__owns(px, py, ax, ay)) ||
                        (w2 == 0 && !lg__owns(ax, ay, bx, by))) continue;
                    w0 /= area; w1 /= area; w2 /= area;
                    al = (w0 * a->a + w1 * b->a + w2 * c->a) / 255.0f;
                    if (im) {
                        float t[4];
                        lg__soft_image_at(im, (w0 * a->u + w1 * b->u + w2 * c->u) * (float)im->width,
                                          (w0 * a->v + w1 * b->v + w2 * c->v) * (float)im->height, t);
                        al *= t[3];
                        if (al <= 0) continue;
                        lg__soft_blend(rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, (w0 * a->r + w1 * b->r + w2 * c->r) * t[0] / 255.0f,
                                       (w0 * a->g + w1 * b->g + w2 * c->g) * t[1] / 255.0f, (w0 * a->b + w1 * b->b + w2 * c->b) * t[2] / 255.0f, al > 1 ? 1 : al);
                        continue;
                    }
                    if (!flat) al *= lg__soft_font(f, (w0 * a->u + w1 * b->u + w2 * c->u) * fw, (w0 * a->v + w1 * b->v + w2 * c->v) * fh);
                    if (al <= 0) continue;
                    lg__soft_blend(rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, w0 * a->r + w1 * b->r + w2 * c->r,
                                   w0 * a->g + w1 * b->g + w2 * c->g, w0 * a->b + w1 * b->b + w2 * c->b, al > 1 ? 1 : al);
                }
        }
    }
}
#endif
#ifdef LOGUIA_GL
/* -------- src/drawing/gl.c */
/* ======================================================================================
   LOGUIA_GL: draw with OpenGL 1.1
   ====================================================================================== */
#if defined(LOGUIA_GL_HEADER)
#include LOGUIA_GL_HEADER
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#else
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#endif

LGDEF void lg_gl_init(void) {
    const lg_font *f = lg_get_font();
    /* the host's texture binding and upload settings come back afterwards; a row length
       or skip left set by the host would also garble the font */
    glPushAttrib(GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    if (!lg__current->gl_font) glGenTextures(1, &lg__current->gl_font);
    glBindTexture(GL_TEXTURE_2D, lg__current->gl_font);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, f->width, f->height, 0, GL_ALPHA, GL_UNSIGNED_BYTE, f->pixels);
    lg__current->gl_pixels = f->pixels;
    lg__current->gl_version = f->version;
    glPopClientAttrib();
    glPopAttrib();
}
LGDEF void lg_gl_shutdown(void) {
    if (lg__current->gl_font) glDeleteTextures(1, &lg__current->gl_font);
    lg__current->gl_font = 0;
}
LGDEF void lg_gl_render(int fb_w, int fb_h) {
    const lg_draw_list *d = lg_get_draw_list();
    float sx, sy;
    int i;
    if (lg__c.w <= 0 || lg__c.h <= 0 || fb_w <= 0 || fb_h <= 0 || !d->cmd_count) return;
    if (!lg__current->gl_font || lg__current->gl_pixels != lg__c.font.pixels || lg__current->gl_version != lg__c.font.version) lg_gl_init();     /* another font, or new characters in it */
    sx = (float)fb_w / lg__c.w; sy = (float)fb_h / lg__c.h;      /* screens where a point is several pixels */
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TRANSFORM_BIT | GL_SCISSOR_BIT | GL_VIEWPORT_BIT | GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glViewport(0, 0, fb_w, fb_h);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, lg__c.w, lg__c.h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING);
    glEnable(GL_BLEND); glEnable(GL_SCISSOR_TEST); glEnable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, sizeof(lg_vertex), &d->vertices->x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(lg_vertex), &d->vertices->u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(lg_vertex), &d->vertices->r);
    for (i = 0; i < d->cmd_count; i++) {
        const lg_cmd *c = &d->cmds[i];
        glScissor((GLint)(c->clip_x * sx), (GLint)((float)fb_h - (c->clip_y + c->clip_h) * sy), (GLsizei)(c->clip_w * sx + 0.5f), (GLsizei)(c->clip_h * sy + 0.5f));
        glBindTexture(GL_TEXTURE_2D, c->texture ? (GLuint)(size_t)c->texture : lg__current->gl_font);
        glDrawElements(GL_TRIANGLES, (GLsizei)c->index_count, GL_UNSIGNED_INT, d->indices + c->first_index);
    }
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glPopClientAttrib();
    glPopAttrib();
}
#endif
#ifdef LOGUIA_GL3
/* -------- src/drawing/gl3.c */
/* OpenGL core and OpenGL ES share the same draw path. Names are loaded by the
   host so this module works with any window system and needs no GL headers. */
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define LG__GL3_CALL __stdcall
#else
#define LG__GL3_CALL
#endif
#define LG__GL3_FUNCTIONS(F) \
    F(void, GetIntegerv, (unsigned int, int *)) \
    F(unsigned char, IsEnabled, (unsigned int)) \
    F(void, Enable, (unsigned int)) \
    F(void, Disable, (unsigned int)) \
    F(void, Viewport, (int, int, int, int)) \
    F(void, Scissor, (int, int, int, int)) \
    F(void, BlendFuncSeparate, (unsigned int, unsigned int, unsigned int, unsigned int)) \
    F(void, BlendEquationSeparate, (unsigned int, unsigned int)) \
    F(void, BindBuffer, (unsigned int, unsigned int)) \
    F(void, BufferData, (unsigned int, ptrdiff_t, const void *, unsigned int)) \
    F(void, GenBuffers, (int, unsigned int *)) \
    F(void, DeleteBuffers, (int, const unsigned int *)) \
    F(void, BindVertexArray, (unsigned int)) \
    F(void, GenVertexArrays, (int, unsigned int *)) \
    F(void, DeleteVertexArrays, (int, const unsigned int *)) \
    F(void, EnableVertexAttribArray, (unsigned int)) \
    F(void, VertexAttribPointer, (unsigned int, int, unsigned int, unsigned char, int, const void *)) \
    F(unsigned int, CreateShader, (unsigned int)) \
    F(void, ShaderSource, (unsigned int, int, const char *const *, const int *)) \
    F(void, CompileShader, (unsigned int)) \
    F(void, GetShaderiv, (unsigned int, unsigned int, int *)) \
    F(void, DeleteShader, (unsigned int)) \
    F(unsigned int, CreateProgram, (void)) \
    F(void, AttachShader, (unsigned int, unsigned int)) \
    F(void, LinkProgram, (unsigned int)) \
    F(void, GetProgramiv, (unsigned int, unsigned int, int *)) \
    F(void, DeleteProgram, (unsigned int)) \
    F(void, UseProgram, (unsigned int)) \
    F(int, GetUniformLocation, (unsigned int, const char *)) \
    F(void, Uniform2f, (int, float, float)) \
    F(void, Uniform1i, (int, int)) \
    F(void, ActiveTexture, (unsigned int)) \
    F(void, BindSampler, (unsigned int, unsigned int)) \
    F(void, BindTexture, (unsigned int, unsigned int)) \
    F(void, GenTextures, (int, unsigned int *)) \
    F(void, DeleteTextures, (int, const unsigned int *)) \
    F(void, TexParameteri, (unsigned int, unsigned int, int)) \
    F(void, TexImage2D, (unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void *)) \
    F(void, PixelStorei, (unsigned int, int)) \
    F(void, DrawElements, (unsigned int, int, unsigned int, const void *))

#define LG__GL3_TYPE(ret, name, args) typedef ret (LG__GL3_CALL *lg__gl3_##name) args;
LG__GL3_FUNCTIONS(LG__GL3_TYPE)
#undef LG__GL3_TYPE

struct lg_gl3 {
#define LG__GL3_MEMBER(ret, name, args) lg__gl3_##name name;
    LG__GL3_FUNCTIONS(LG__GL3_MEMBER)
#undef LG__GL3_MEMBER
    unsigned int program, vao, vbo, ebo, atlas, version;
    int transform, sampler, is_atlas, font_w, font_h;
    const unsigned char *pixels;
    lg_context *context;
};

enum {
    LG__GL_ARRAY = 0x8892, LG__GL_ELEMENTS = 0x8893, LG__GL_STREAM = 0x88E0,
    LG__GL_FLOAT = 0x1406, LG__GL_UNSIGNED_BYTE = 0x1401, LG__GL_UNSIGNED_INT = 0x1405,
    LG__GL_TEXTURE = 0x0DE1, LG__GL_TEXTURE0 = 0x84C0, LG__GL_RED = 0x1903, LG__GL_R8 = 0x8229,
    LG__GL_BLEND = 0x0BE2, LG__GL_SCISSOR = 0x0C11, LG__GL_DEPTH = 0x0B71, LG__GL_CULL = 0x0B44,
    LG__GL_STENCIL = 0x0B90, LG__GL_RASTER_DISCARD = 0x8C89,
    LG__GL_SRC_ALPHA = 0x0302, LG__GL_ONE_MINUS_SRC_ALPHA = 0x0303, LG__GL_ADD = 0x8006,
    LG__GL_UNPACK = 0x88EC
};

static unsigned int lg__gl3_shader(lg_gl3 *g, unsigned int type, const char *version, const char *body) {
    const char *sources[2];
    unsigned int shader = g->CreateShader(type);
    int ok = 0;
    if (!shader) return 0;
    sources[0] = version; sources[1] = body;
    g->ShaderSource(shader, 2, sources, NULL);
    g->CompileShader(shader);
    g->GetShaderiv(shader, 0x8B81 /* compile status */, &ok);
    if (!ok) { g->DeleteShader(shader); return 0; }
    return shader;
}

LGDEF void lg_gl3_destroy(lg_gl3 *g) {
    if (!g) return;
    if (g->program) g->DeleteProgram(g->program);
    if (g->vao) g->DeleteVertexArrays(1, &g->vao);
    if (g->vbo) g->DeleteBuffers(1, &g->vbo);
    if (g->ebo) g->DeleteBuffers(1, &g->ebo);
    if (g->atlas) g->DeleteTextures(1, &g->atlas);
    LOGUIA_FREE(g);
}
LGDEF lg_gl3 *lg_gl3_create(lg_gl3_load load, int embedded_gl) {
    static const char vert[] =
        "layout(location=0) in vec2 pos; layout(location=1) in vec2 uv; layout(location=2) in vec4 color;\n"
        "uniform vec2 size; out vec2 texcoord; out vec4 tint;\n"
        "void main() { texcoord=uv; tint=color; gl_Position=vec4(pos/size*vec2(2.,-2.)+vec2(-1.,1.),0.,1.); }\n";
    static const char frag[] =
        "in vec2 texcoord; in vec4 tint; out vec4 pixel; uniform sampler2D image; uniform bool atlas;\n"
        "void main() { vec4 texel=texture(image,texcoord); pixel=tint*(atlas ? vec4(1.,1.,1.,texel.r) : texel); }\n";
    const char *version = embedded_gl ? "#version 300 es\nprecision highp float;\n" : "#version 330 core\n";
    unsigned int v, f;
    int ok = 0;
    lg_gl3 *g;
    if (!load || !(g = (lg_gl3 *)LOGUIA_MALLOC(sizeof *g))) return NULL;
    memset(g, 0, sizeof *g);
#define LG__GL3_LOAD(ret, name, args) \
    g->name = (lg__gl3_##name)load("gl" #name); \
    if (!g->name) { LOGUIA_FREE(g); return NULL; }
    LG__GL3_FUNCTIONS(LG__GL3_LOAD)
#undef LG__GL3_LOAD
    v = lg__gl3_shader(g, 0x8B31, version, vert);
    f = lg__gl3_shader(g, 0x8B30, version, frag);
    if (v && f) {
        g->program = g->CreateProgram();
        if (g->program) {
            g->AttachShader(g->program, v);
            g->AttachShader(g->program, f);
            g->LinkProgram(g->program);
            g->GetProgramiv(g->program, 0x8B82 /* link status */, &ok);
        }
    }
    if (v) g->DeleteShader(v);
    if (f) g->DeleteShader(f);
    if (!ok) { lg_gl3_destroy(g); return NULL; }
    g->transform = g->GetUniformLocation(g->program, "size");
    g->sampler = g->GetUniformLocation(g->program, "image");
    g->is_atlas = g->GetUniformLocation(g->program, "atlas");
    g->GenVertexArrays(1, &g->vao);
    g->GenBuffers(1, &g->vbo);
    g->GenBuffers(1, &g->ebo);
    g->GenTextures(1, &g->atlas);
    if (!g->vao || !g->vbo || !g->ebo || !g->atlas) { lg_gl3_destroy(g); return NULL; }
    return g;
}

static void lg__gl3_atlas(lg_gl3 *g, const lg_font *f) {
    static const unsigned int unpack[] = {0x0CF5, 0x0CF2, 0x0CF3, 0x0CF4};   /* alignment, row length, skipped rows and pixels */
    int i, old[4], pbo;
    if (g->context == lg__current && f->pixels == g->pixels && f->version == g->version &&
        f->width == g->font_w && f->height == g->font_h) return;
    g->GetIntegerv(0x88EF /* unpack buffer binding */, &pbo);
    g->BindBuffer(LG__GL_UNPACK, 0);
    for (i = 0; i < 4; i++) { g->GetIntegerv(unpack[i], &old[i]); g->PixelStorei(unpack[i], i == 0 ? 1 : 0); }
    g->BindTexture(LG__GL_TEXTURE, g->atlas);
    g->TexParameteri(LG__GL_TEXTURE, 0x2801 /* min filter */, 0x2601 /* linear */);
    g->TexParameteri(LG__GL_TEXTURE, 0x2800 /* mag filter */, 0x2601);
    g->TexImage2D(LG__GL_TEXTURE, 0, LG__GL_R8, f->width, f->height, 0, LG__GL_RED, LG__GL_UNSIGNED_BYTE, f->pixels);
    for (i = 0; i < 4; i++) g->PixelStorei(unpack[i], old[i]);
    g->BindBuffer(LG__GL_UNPACK, (unsigned int)pbo);
    g->pixels = f->pixels; g->version = f->version; g->context = lg__current;
    g->font_w = f->width; g->font_h = f->height;
}

LGDEF void lg_gl3_render(lg_gl3 *g, int fw, int fh) {
    static const unsigned int caps[] = {LG__GL_BLEND, LG__GL_SCISSOR, LG__GL_DEPTH, LG__GL_CULL, LG__GL_STENCIL, LG__GL_RASTER_DISCARD};
    static const unsigned int queries[] = {0x8B8D, 0x85B5, 0x8894, 0x84E0, 0x0BA2, 0x0C10,
                                           0x80C9, 0x80C8, 0x80CB, 0x80CA, 0x8009, 0x883D};
    int state[12][4], enabled[6], texture, sampler, i;
    const lg_draw_list *d = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    float sx, sy;
    if (!g || fw < 1 || fh < 1 || fw > 1000000 || fh > 1000000 || !d->cmd_count ||
        !font->pixels || lg__c.w <= 0 || lg__c.h <= 0) return;
    sx = (float)fw / lg__c.w; sy = (float)fh / lg__c.h;
    for (i = 0; i < 12; i++) g->GetIntegerv(queries[i], state[i]);
    for (i = 0; i < 6; i++) {
        enabled[i] = g->IsEnabled(caps[i]);
        if (i < 2) g->Enable(caps[i]); else g->Disable(caps[i]);
    }
    g->ActiveTexture(LG__GL_TEXTURE0);
    g->GetIntegerv(0x8069 /* 2D texture binding */, &texture);
    g->GetIntegerv(0x8919 /* sampler binding */, &sampler);
    g->BindSampler(0, 0);
    lg__gl3_atlas(g, font);
    g->Viewport(0, 0, fw, fh);
    g->BlendEquationSeparate(LG__GL_ADD, LG__GL_ADD);
    g->BlendFuncSeparate(LG__GL_SRC_ALPHA, LG__GL_ONE_MINUS_SRC_ALPHA, 1, LG__GL_ONE_MINUS_SRC_ALPHA);
    g->UseProgram(g->program);
    g->Uniform2f(g->transform, lg__c.w, lg__c.h);
    g->Uniform1i(g->sampler, 0);
    g->BindVertexArray(g->vao);
    g->BindBuffer(LG__GL_ARRAY, g->vbo);
    g->BufferData(LG__GL_ARRAY, (ptrdiff_t)d->vertex_count * (ptrdiff_t)sizeof *d->vertices, d->vertices, LG__GL_STREAM);
    g->BindBuffer(LG__GL_ELEMENTS, g->ebo);
    g->BufferData(LG__GL_ELEMENTS, (ptrdiff_t)d->index_count * (ptrdiff_t)sizeof *d->indices, d->indices, LG__GL_STREAM);
    g->EnableVertexAttribArray(0); g->EnableVertexAttribArray(1); g->EnableVertexAttribArray(2);
    g->VertexAttribPointer(0, 2, LG__GL_FLOAT, 0, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, x));
    g->VertexAttribPointer(1, 2, LG__GL_FLOAT, 0, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, u));
    g->VertexAttribPointer(2, 4, LG__GL_UNSIGNED_BYTE, 1, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, r));
    for (i = 0; i < d->cmd_count; i++) {
        const lg_cmd *c = &d->cmds[i];
        int x = (int)lg__clamp(c->clip_x * sx, 0, (float)fw), y = (int)lg__clamp(c->clip_y * sy, 0, (float)fh);
        int right = (int)lg__clamp((c->clip_x + c->clip_w) * sx + 0.999f, (float)x, (float)fw);
        int bottom = (int)lg__clamp((c->clip_y + c->clip_h) * sy + 0.999f, (float)y, (float)fh);
        if (right == x || bottom == y) continue;
        g->Scissor(x, fh - bottom, right - x, bottom - y);
        g->BindTexture(LG__GL_TEXTURE, c->texture ? (unsigned int)(uintptr_t)c->texture : g->atlas);
        g->Uniform1i(g->is_atlas, c->texture == NULL);
        g->DrawElements(4 /* triangles */, (int)c->index_count, LG__GL_UNSIGNED_INT, (const void *)((uintptr_t)c->first_index * sizeof *d->indices));
    }
    g->BindTexture(LG__GL_TEXTURE, (unsigned int)texture);
    g->BindSampler(0, (unsigned int)sampler);
    g->ActiveTexture((unsigned int)state[3][0]);
    g->BindVertexArray((unsigned int)state[1][0]);
    g->BindBuffer(LG__GL_ARRAY, (unsigned int)state[2][0]);
    g->UseProgram((unsigned int)state[0][0]);
    g->Viewport(state[4][0], state[4][1], state[4][2], state[4][3]);
    g->Scissor(state[5][0], state[5][1], state[5][2], state[5][3]);
    g->BlendFuncSeparate((unsigned int)state[6][0], (unsigned int)state[7][0], (unsigned int)state[8][0], (unsigned int)state[9][0]);
    g->BlendEquationSeparate((unsigned int)state[10][0], (unsigned int)state[11][0]);
    for (i = 0; i < 6; i++) if (enabled[i]) g->Enable(caps[i]); else g->Disable(caps[i]);
}
#undef LG__GL3_FUNCTIONS
#undef LG__GL3_CALL
#endif
#if defined(LOGUIA_VULKAN) || defined(LOGUIA_METAL) || defined(LOGUIA_D3D11) || defined(LOGUIA_D3D12)
/* -------- src/drawing/gpu.c */
/* Clip rectangles are in UI units. All three native GPU APIs use a top-left scissor. */
static int lg__gpu_clip(const lg_cmd *cmd, int width, int height, int rect[4]) {
    float sx = (float)width / lg__c.w, sy = (float)height / lg__c.h;
    if (!(cmd->clip_w > 0) || !(cmd->clip_h > 0) || cmd->clip_x != cmd->clip_x || cmd->clip_y != cmd->clip_y) return 0;
    rect[0] = (int)lg__clamp(cmd->clip_x * sx, 0, (float)width);
    rect[1] = (int)lg__clamp(cmd->clip_y * sy, 0, (float)height);
    rect[2] = (int)lg__clamp((cmd->clip_x + cmd->clip_w) * sx + 0.999f, (float)rect[0], (float)width);
    rect[3] = (int)lg__clamp((cmd->clip_y + cmd->clip_h) * sy + 0.999f, (float)rect[1], (float)height);
    return rect[0] < rect[2] && rect[1] < rect[3];
}
#endif
#ifdef LOGUIA_VULKAN
/* -------- src/drawing/vulkan.c */
/* The host records and submits the pass and waits on its own frame fences. */
#include <stddef.h>
/* -------- src/drawing/shaders/vulkan_spv.h */
/* Generated by tools/vulkan_shaders.py from vulkan.vert and vulkan.frag. */
static const uint32_t lg__vk_vert[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x0000002c, 0x00000000, 0x00020011, 0x00000001, 0x0006000b,
    0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e, 0x00000000, 0x0003000e, 0x00000000, 0x00000001,
    0x000b000f, 0x00000000, 0x00000004, 0x6e69616d, 0x00000000, 0x0000000d, 0x00000012, 0x00000025,
    0x00000026, 0x00000028, 0x0000002a, 0x00030047, 0x0000000b, 0x00000002, 0x00050048, 0x0000000b,
    0x00000000, 0x0000000b, 0x00000000, 0x00050048, 0x0000000b, 0x00000001, 0x0000000b, 0x00000001,
    0x00050048, 0x0000000b, 0x00000002, 0x0000000b, 0x00000003, 0x00050048, 0x0000000b, 0x00000003,
    0x0000000b, 0x00000004, 0x00040047, 0x00000012, 0x0000001e, 0x00000000, 0x00030047, 0x00000014,
    0x00000002, 0x00050048, 0x00000014, 0x00000000, 0x00000023, 0x00000000, 0x00050048, 0x00000014,
    0x00000001, 0x00000023, 0x00000008, 0x00040047, 0x00000025, 0x0000001e, 0x00000000, 0x00040047,
    0x00000026, 0x0000001e, 0x00000001, 0x00040047, 0x00000028, 0x0000001e, 0x00000001, 0x00040047,
    0x0000002a, 0x0000001e, 0x00000002, 0x00020013, 0x00000002, 0x00030021, 0x00000003, 0x00000002,
    0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006, 0x00000004, 0x00040015,
    0x00000008, 0x00000020, 0x00000000, 0x0004002b, 0x00000008, 0x00000009, 0x00000001, 0x0004001c,
    0x0000000a, 0x00000006, 0x00000009, 0x0006001e, 0x0000000b, 0x00000007, 0x00000006, 0x0000000a,
    0x0000000a, 0x00040020, 0x0000000c, 0x00000003, 0x0000000b, 0x0004003b, 0x0000000c, 0x0000000d,
    0x00000003, 0x00040015, 0x0000000e, 0x00000020, 0x00000001, 0x0004002b, 0x0000000e, 0x0000000f,
    0x00000000, 0x00040017, 0x00000010, 0x00000006, 0x00000002, 0x00040020, 0x00000011, 0x00000001,
    0x00000010, 0x0004003b, 0x00000011, 0x00000012, 0x00000001, 0x0004001e, 0x00000014, 0x00000010,
    0x0000000e, 0x00040020, 0x00000015, 0x00000009, 0x00000014, 0x0004003b, 0x00000015, 0x00000016,
    0x00000009, 0x00040020, 0x00000017, 0x00000009, 0x00000010, 0x0004002b, 0x00000006, 0x0000001b,
    0x3f800000, 0x0005002c, 0x00000010, 0x0000001c, 0x0000001b, 0x0000001b, 0x0004002b, 0x00000006,
    0x0000001e, 0x00000000, 0x00040020, 0x00000022, 0x00000003, 0x00000007, 0x00040020, 0x00000024,
    0x00000003, 0x00000010, 0x0004003b, 0x00000024, 0x00000025, 0x00000003, 0x0004003b, 0x00000011,
    0x00000026, 0x00000001, 0x0004003b, 0x00000022, 0x00000028, 0x00000003, 0x00040020, 0x00000029,
    0x00000001, 0x00000007, 0x0004003b, 0x00000029, 0x0000002a, 0x00000001, 0x00050036, 0x00000002,
    0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x0004003d, 0x00000010, 0x00000013,
    0x00000012, 0x00050041, 0x00000017, 0x00000018, 0x00000016, 0x0000000f, 0x0004003d, 0x00000010,
    0x00000019, 0x00000018, 0x00050085, 0x00000010, 0x0000001a, 0x00000013, 0x00000019, 0x00050083,
    0x00000010, 0x0000001d, 0x0000001a, 0x0000001c, 0x00050051, 0x00000006, 0x0000001f, 0x0000001d,
    0x00000000, 0x00050051, 0x00000006, 0x00000020, 0x0000001d, 0x00000001, 0x00070050, 0x00000007,
    0x00000021, 0x0000001f, 0x00000020, 0x0000001e, 0x0000001b, 0x00050041, 0x00000022, 0x00000023,
    0x0000000d, 0x0000000f, 0x0003003e, 0x00000023, 0x00000021, 0x0004003d, 0x00000010, 0x00000027,
    0x00000026, 0x0003003e, 0x00000025, 0x00000027, 0x0004003d, 0x00000007, 0x0000002b, 0x0000002a,
    0x0003003e, 0x00000028, 0x0000002b, 0x000100fd, 0x00010038,
};
static const uint32_t lg__vk_frag[] = {
    0x07230203, 0x00010000, 0x000d000b, 0x00000034, 0x00000000, 0x00020011, 0x00000001, 0x0006000b,
    0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e, 0x00000000, 0x0003000e, 0x00000000, 0x00000001,
    0x0008000f, 0x00000004, 0x00000004, 0x6e69616d, 0x00000000, 0x00000011, 0x00000015, 0x00000017,
    0x00030010, 0x00000004, 0x00000007, 0x00040047, 0x0000000d, 0x00000021, 0x00000000, 0x00040047,
    0x0000000d, 0x00000022, 0x00000000, 0x00040047, 0x00000011, 0x0000001e, 0x00000000, 0x00040047,
    0x00000015, 0x0000001e, 0x00000000, 0x00040047, 0x00000017, 0x0000001e, 0x00000001, 0x00030047,
    0x0000001a, 0x00000002, 0x00050048, 0x0000001a, 0x00000000, 0x00000023, 0x00000000, 0x00050048,
    0x0000001a, 0x00000001, 0x00000023, 0x00000008, 0x00020013, 0x00000002, 0x00030021, 0x00000003,
    0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006, 0x00000004,
    0x00090019, 0x0000000a, 0x00000006, 0x00000001, 0x00000000, 0x00000000, 0x00000000, 0x00000001,
    0x00000000, 0x0003001b, 0x0000000b, 0x0000000a, 0x00040020, 0x0000000c, 0x00000000, 0x0000000b,
    0x0004003b, 0x0000000c, 0x0000000d, 0x00000000, 0x00040017, 0x0000000f, 0x00000006, 0x00000002,
    0x00040020, 0x00000010, 0x00000001, 0x0000000f, 0x0004003b, 0x00000010, 0x00000011, 0x00000001,
    0x00040020, 0x00000014, 0x00000003, 0x00000007, 0x0004003b, 0x00000014, 0x00000015, 0x00000003,
    0x00040020, 0x00000016, 0x00000001, 0x00000007, 0x0004003b, 0x00000016, 0x00000017, 0x00000001,
    0x00040015, 0x00000019, 0x00000020, 0x00000001, 0x0004001e, 0x0000001a, 0x0000000f, 0x00000019,
    0x00040020, 0x0000001b, 0x00000009, 0x0000001a, 0x0004003b, 0x0000001b, 0x0000001c, 0x00000009,
    0x0004002b, 0x00000019, 0x0000001d, 0x00000001, 0x00040020, 0x0000001e, 0x00000009, 0x00000019,
    0x0004002b, 0x00000019, 0x00000021, 0x00000000, 0x00020014, 0x00000022, 0x0004002b, 0x00000006,
    0x00000027, 0x3f800000, 0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003, 0x000200f8,
    0x00000005, 0x0004003d, 0x0000000b, 0x0000000e, 0x0000000d, 0x0004003d, 0x0000000f, 0x00000012,
    0x00000011, 0x00050057, 0x00000007, 0x00000013, 0x0000000e, 0x00000012, 0x0004003d, 0x00000007,
    0x00000018, 0x00000017, 0x00050041, 0x0000001e, 0x0000001f, 0x0000001c, 0x0000001d, 0x0004003d,
    0x00000019, 0x00000020, 0x0000001f, 0x000500ab, 0x00000022, 0x00000023, 0x00000020, 0x00000021,
    0x000300f7, 0x00000026, 0x00000000, 0x000400fa, 0x00000023, 0x00000025, 0x0000002e, 0x000200f8,
    0x00000025, 0x00050051, 0x00000006, 0x0000002c, 0x00000013, 0x00000000, 0x00070050, 0x00000007,
    0x0000002d, 0x00000027, 0x00000027, 0x00000027, 0x0000002c, 0x000200f9, 0x00000026, 0x000200f8,
    0x0000002e, 0x000200f9, 0x00000026, 0x000200f8, 0x00000026, 0x000700f5, 0x00000007, 0x00000033,
    0x0000002d, 0x00000025, 0x00000013, 0x0000002e, 0x00050085, 0x00000007, 0x00000031, 0x00000018,
    0x00000033, 0x0003003e, 0x00000015, 0x00000031, 0x000100fd, 0x00010038,
};

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkDeviceSize capacity;
    void *mapped;
} lg__vk_buffer;

typedef struct {
    lg__vk_buffer vertices, staging;
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkDescriptorSet set;
    VkCommandBuffer command_buffer;
    const lg_context *context, *font_context;
    const unsigned char *font_pixels;
    unsigned int font_version;
    int font_w, font_h, frame;
} lg__vk_frame;

struct lg_vk_texture {
    VkDescriptorSet set;
    lg_vk_texture *next;
};

struct lg_vk {
    VkDevice device;
    VkPhysicalDeviceMemoryProperties memory;
    VkDescriptorSetLayout sets;
    VkDescriptorPool pool;
    VkPipelineLayout layout;
    VkPipeline pipeline;
    VkSampler sampler;
    unsigned int count;
    lg__vk_frame *frames;
    lg_vk_texture *textures;
};

typedef struct { float scale[2]; int atlas; } lg__vk_push;

#define LG__VK_STRUCT(type, name, tag) type name; memset(&name, 0, sizeof name); name.sType = VK_STRUCTURE_TYPE_##tag

static uint32_t lg__vk_memory_type(const lg_vk *g, uint32_t mask, VkMemoryPropertyFlags flags) {
    uint32_t i;
    for (i = 0; i < g->memory.memoryTypeCount; i++)
        if ((mask & (1U << i)) && (g->memory.memoryTypes[i].propertyFlags & flags) == flags) return i;
    return UINT32_MAX;
}

static void lg__vk_free_buffer(lg_vk *g, lg__vk_buffer *b) {
    if (b->mapped) vkUnmapMemory(g->device, b->memory);
    if (b->buffer) vkDestroyBuffer(g->device, b->buffer, NULL);
    if (b->memory) vkFreeMemory(g->device, b->memory, NULL);
    memset(b, 0, sizeof *b);
}

static VkResult lg__vk_resize(lg_vk *g, lg__vk_buffer *b, VkDeviceSize capacity, VkBufferUsageFlags usage) {
    lg__vk_buffer replacement;
    VkMemoryRequirements need;
    VkResult result;
    LG__VK_STRUCT(VkBufferCreateInfo, buffer, BUFFER_CREATE_INFO);
    LG__VK_STRUCT(VkMemoryAllocateInfo, memory, MEMORY_ALLOCATE_INFO);
    if (b->capacity >= capacity) return VK_SUCCESS;
    memset(&replacement, 0, sizeof replacement);
    replacement.capacity = capacity;
    if (capacity <= UINT64_MAX - capacity / 2) replacement.capacity += capacity / 2;
    buffer.size = replacement.capacity;
    buffer.usage = usage;
    buffer.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    result = vkCreateBuffer(g->device, &buffer, NULL, &replacement.buffer);
    if (result != VK_SUCCESS) goto done;
    vkGetBufferMemoryRequirements(g->device, replacement.buffer, &need);
    memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    memory.allocationSize = need.size;
    if (memory.memoryTypeIndex == UINT32_MAX) { result = VK_ERROR_FEATURE_NOT_PRESENT; goto done; }
    result = vkAllocateMemory(g->device, &memory, NULL, &replacement.memory);
    if (result != VK_SUCCESS) goto done;
    result = vkBindBufferMemory(g->device, replacement.buffer, replacement.memory, 0);
    if (result == VK_SUCCESS)
        result = vkMapMemory(g->device, replacement.memory, 0, VK_WHOLE_SIZE, 0, &replacement.mapped);
done:
    if (result == VK_SUCCESS) {
        lg__vk_free_buffer(g, b);
        *b = replacement;
    } else lg__vk_free_buffer(g, &replacement);
    return result;
}

static VkResult lg__vk_new_set(lg_vk *g, VkDescriptorSet *set) {
    LG__VK_STRUCT(VkDescriptorSetAllocateInfo, info, DESCRIPTOR_SET_ALLOCATE_INFO);
    info.descriptorPool = g->pool;
    info.descriptorSetCount = 1;
    info.pSetLayouts = &g->sets;
    return vkAllocateDescriptorSets(g->device, &info, set);
}

static void lg__vk_bind_image(lg_vk *g, VkDescriptorSet set, VkImageView view, VkSampler sampler, VkImageLayout layout) {
    VkDescriptorImageInfo image;
    LG__VK_STRUCT(VkWriteDescriptorSet, write, WRITE_DESCRIPTOR_SET);
    image.sampler = sampler ? sampler : g->sampler;
    image.imageView = view;
    image.imageLayout = layout;
    write.dstSet = set;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(g->device, 1, &write, 0, NULL);
}

static VkShaderModule lg__vk_shader(lg_vk *g, const uint32_t *code, size_t size) {
    VkShaderModule module = VK_NULL_HANDLE;
    LG__VK_STRUCT(VkShaderModuleCreateInfo, info, SHADER_MODULE_CREATE_INFO);
    info.pCode = code;
    info.codeSize = size;
    if (vkCreateShaderModule(g->device, &info, NULL, &module) != VK_SUCCESS) return VK_NULL_HANDLE;
    return module;
}

static VkResult lg__vk_make_pipeline(lg_vk *g, const lg_vk_info *info) {
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkVertexInputBindingDescription binding = {0, sizeof(lg_vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(lg_vertex, x)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(lg_vertex, u)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(lg_vertex, r)}
    };
    VkPipelineShaderStageCreateInfo shaders[2];
    VkPipelineColorBlendAttachmentState color;
    VkResult result = VK_ERROR_INITIALIZATION_FAILED;
    LG__VK_STRUCT(VkGraphicsPipelineCreateInfo, pipeline, GRAPHICS_PIPELINE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineRenderingCreateInfo, rendering, PIPELINE_RENDERING_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineVertexInputStateCreateInfo, vertices, PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineInputAssemblyStateCreateInfo, assembly, PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineViewportStateCreateInfo, viewport, PIPELINE_VIEWPORT_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineRasterizationStateCreateInfo, raster, PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineMultisampleStateCreateInfo, multisample, PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineDepthStencilStateCreateInfo, depth, PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineColorBlendStateCreateInfo, blend, PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineDynamicStateCreateInfo, dynamic, PIPELINE_DYNAMIC_STATE_CREATE_INFO);
    memset(shaders, 0, sizeof shaders);
    shaders[0].sType = shaders[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaders[0].pName = shaders[1].pName = "main";
    shaders[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaders[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaders[0].module = lg__vk_shader(g, lg__vk_vert, sizeof lg__vk_vert);
    shaders[1].module = lg__vk_shader(g, lg__vk_frag, sizeof lg__vk_frag);
    if (shaders[0].module && shaders[1].module) {
        vertices.vertexBindingDescriptionCount = 1;
        vertices.pVertexBindingDescriptions = &binding;
        vertices.vertexAttributeDescriptionCount = 3;
        vertices.pVertexAttributeDescriptions = attributes;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        viewport.viewportCount = viewport.scissorCount = 1;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.lineWidth = 1.0f;
        multisample.rasterizationSamples = info->samples ? info->samples : VK_SAMPLE_COUNT_1_BIT;
        memset(&color, 0, sizeof color);
        color.blendEnable = VK_TRUE;
        color.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        color.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        color.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        color.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        color.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                               VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        blend.attachmentCount = 1;
        blend.pAttachments = &color;
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = states;
        pipeline.stageCount = 2;
        pipeline.pStages = shaders;
        pipeline.pVertexInputState = &vertices;
        pipeline.pInputAssemblyState = &assembly;
        pipeline.pViewportState = &viewport;
        pipeline.pRasterizationState = &raster;
        pipeline.pMultisampleState = &multisample;
        pipeline.pDepthStencilState = &depth;
        pipeline.pColorBlendState = &blend;
        pipeline.pDynamicState = &dynamic;
        pipeline.layout = g->layout;
        pipeline.renderPass = info->render_pass;
        pipeline.subpass = info->subpass;
        if (!info->render_pass) {
            rendering.colorAttachmentCount = 1;
            rendering.pColorAttachmentFormats = &info->color_format;
            rendering.depthAttachmentFormat = info->depth_format;
            rendering.stencilAttachmentFormat = info->stencil_format;
            pipeline.pNext = &rendering;
        }
        result = vkCreateGraphicsPipelines(g->device, VK_NULL_HANDLE, 1, &pipeline, NULL, &g->pipeline);
    }
    if (shaders[0].module) vkDestroyShaderModule(g->device, shaders[0].module, NULL);
    if (shaders[1].module) vkDestroyShaderModule(g->device, shaders[1].module, NULL);
    return result;
}

static void lg__vk_free_atlas(lg_vk *g, lg__vk_frame *frame) {
    if (frame->view) vkDestroyImageView(g->device, frame->view, NULL);
    if (frame->image) vkDestroyImage(g->device, frame->image, NULL);
    if (frame->memory) vkFreeMemory(g->device, frame->memory, NULL);
    frame->view = VK_NULL_HANDLE;
    frame->image = VK_NULL_HANDLE;
    frame->memory = VK_NULL_HANDLE;
    frame->font_context = NULL;
}

LGDEF void lg_vk_destroy(lg_vk *g) {
    unsigned int i;
    if (!g) return;
    if (g->pool) vkDestroyDescriptorPool(g->device, g->pool, NULL);
    for (i = 0; i < g->count; i++) {
        lg__vk_free_buffer(g, &g->frames[i].vertices);
        lg__vk_free_buffer(g, &g->frames[i].staging);
        lg__vk_free_atlas(g, &g->frames[i]);
    }
    while (g->textures) {
        lg_vk_texture *texture = g->textures;
        g->textures = texture->next;
        LOGUIA_FREE(texture);
    }
    if (g->pipeline) vkDestroyPipeline(g->device, g->pipeline, NULL);
    if (g->layout) vkDestroyPipelineLayout(g->device, g->layout, NULL);
    if (g->sets) vkDestroyDescriptorSetLayout(g->device, g->sets, NULL);
    if (g->sampler) vkDestroySampler(g->device, g->sampler, NULL);
    LOGUIA_FREE(g->frames);
    LOGUIA_FREE(g);
}

LGDEF lg_vk *lg_vk_create(const lg_vk_info *info) {
    lg_vk *g;
    unsigned int textures, i;
    VkDescriptorSetLayoutBinding binding;
    VkDescriptorPoolSize size;
    VkPushConstantRange range;
    LG__VK_STRUCT(VkDescriptorSetLayoutCreateInfo, sets, DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
    LG__VK_STRUCT(VkDescriptorPoolCreateInfo, pool, DESCRIPTOR_POOL_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineLayoutCreateInfo, layout, PIPELINE_LAYOUT_CREATE_INFO);
    LG__VK_STRUCT(VkSamplerCreateInfo, sampler, SAMPLER_CREATE_INFO);
    if (!info || !info->device || !info->physical_device || !info->frames_in_flight ||
        (!info->render_pass && info->color_format == VK_FORMAT_UNDEFINED)) return NULL;
    textures = info->max_textures ? info->max_textures : 64;
    if (textures > UINT32_MAX - info->frames_in_flight ||
        sizeof(lg__vk_frame) > SIZE_MAX / info->frames_in_flight) return NULL;
    g = (lg_vk *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = info->device;
    g->frames = (lg__vk_frame *)LOGUIA_MALLOC(sizeof *g->frames * info->frames_in_flight);
    if (!g->frames) goto fail;
    g->count = info->frames_in_flight;
    memset(g->frames, 0, sizeof *g->frames * g->count);
    vkGetPhysicalDeviceMemoryProperties(info->physical_device, &g->memory);
    memset(&binding, 0, sizeof binding);
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    sets.bindingCount = 1;
    sets.pBindings = &binding;
    if (vkCreateDescriptorSetLayout(g->device, &sets, NULL, &g->sets) != VK_SUCCESS) goto fail;
    size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    size.descriptorCount = g->count + textures;
    pool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool.maxSets = size.descriptorCount;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &size;
    if (vkCreateDescriptorPool(g->device, &pool, NULL, &g->pool) != VK_SUCCESS) goto fail;
    for (i = 0; i < g->count; i++)
        if (lg__vk_new_set(g, &g->frames[i].set) != VK_SUCCESS) goto fail;
    range.offset = 0;
    range.size = sizeof(lg__vk_push);
    range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &g->sets;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &range;
    if (vkCreatePipelineLayout(g->device, &layout, NULL, &g->layout) != VK_SUCCESS) goto fail;
    sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
    sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler.maxLod = VK_LOD_CLAMP_NONE;
    if (vkCreateSampler(g->device, &sampler, NULL, &g->sampler) != VK_SUCCESS ||
        lg__vk_make_pipeline(g, info) != VK_SUCCESS) goto fail;
    return g;
fail:
    lg_vk_destroy(g);
    return NULL;
}

static VkResult lg__vk_atlas_image(lg_vk *g, lg__vk_frame *frame, const lg_font *font) {
    VkMemoryRequirements need;
    VkResult result;
    LG__VK_STRUCT(VkImageCreateInfo, image, IMAGE_CREATE_INFO);
    LG__VK_STRUCT(VkMemoryAllocateInfo, memory, MEMORY_ALLOCATE_INFO);
    LG__VK_STRUCT(VkImageViewCreateInfo, view, IMAGE_VIEW_CREATE_INFO);
    lg__vk_free_atlas(g, frame);
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = VK_FORMAT_R8_UNORM;
    image.extent.width = (uint32_t)font->width;
    image.extent.height = (uint32_t)font->height;
    image.extent.depth = 1;
    image.mipLevels = image.arrayLayers = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.tiling = VK_IMAGE_TILING_OPTIMAL;
    image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    result = vkCreateImage(g->device, &image, NULL, &frame->image);
    if (result != VK_SUCCESS) goto fail;
    vkGetImageMemoryRequirements(g->device, frame->image, &need);
    memory.allocationSize = need.size;
    memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (memory.memoryTypeIndex == UINT32_MAX) memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits, 0);
    if (memory.memoryTypeIndex == UINT32_MAX) { result = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    result = vkAllocateMemory(g->device, &memory, NULL, &frame->memory);
    if (result != VK_SUCCESS) goto fail;
    result = vkBindImageMemory(g->device, frame->image, frame->memory, 0);
    if (result != VK_SUCCESS) goto fail;
    view.image = frame->image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = image.format;
    view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view.subresourceRange.levelCount = view.subresourceRange.layerCount = 1;
    result = vkCreateImageView(g->device, &view, NULL, &frame->view);
    if (result != VK_SUCCESS) goto fail;
    lg__vk_bind_image(g, frame->set, frame->view, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    return VK_SUCCESS;
fail:
    lg__vk_free_atlas(g, frame);
    return result;
}

static VkResult lg__vk_upload(lg_vk *g, lg__vk_frame *frame, VkCommandBuffer cb, const lg_font *font) {
    VkBufferImageCopy copy;
    VkResult result;
    size_t bytes = (size_t)font->width * (size_t)font->height;
    LG__VK_STRUCT(VkImageMemoryBarrier, barrier, IMAGE_MEMORY_BARRIER);
    if (frame->font_context == lg__current && frame->font_pixels == font->pixels && frame->font_version == font->version &&
        frame->font_w == font->width && frame->font_h == font->height) return VK_SUCCESS;
    result = lg__vk_resize(g, &frame->staging, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (result != VK_SUCCESS) return result;
    if (!frame->view || frame->font_w != font->width || frame->font_h != font->height) {
        result = lg__vk_atlas_image(g, frame, font);
        if (result != VK_SUCCESS) return result;
    }
    memcpy(frame->staging.mapped, font->pixels, bytes);
    barrier.image = frame->image;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;   /* the slot fence has completed, and we replace all pixels */
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = barrier.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    memset(&copy, 0, sizeof copy);
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent.width = (uint32_t)font->width;
    copy.imageExtent.height = (uint32_t)font->height;
    copy.imageExtent.depth = 1;
    vkCmdCopyBufferToImage(cb, frame->staging.buffer, frame->image, barrier.newLayout, 1, &copy);
    barrier.oldLayout = barrier.newLayout;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    frame->font_context = lg__current;
    frame->font_pixels = font->pixels;
    frame->font_version = font->version;
    frame->font_w = font->width;
    frame->font_h = font->height;
    return VK_SUCCESS;
}

LGDEF VkResult lg_vk_prepare(lg_vk *g, unsigned int slot, VkCommandBuffer cb) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__vk_frame *frame;
    size_t vertices, indices;
    VkResult result;
    if (!g || slot >= g->count || !cb) return VK_ERROR_INITIALIZATION_FAILED;
    frame = &g->frames[slot];
    frame->command_buffer = VK_NULL_HANDLE;
    if (!draw->cmd_count) return VK_SUCCESS;
    if (!font->pixels || font->width < 1 || font->height < 1 ||
        (size_t)font->width > SIZE_MAX / (size_t)font->height ||
        (size_t)draw->vertex_count > SIZE_MAX / sizeof *draw->vertices ||
        (size_t)draw->index_count > SIZE_MAX / sizeof *draw->indices) return VK_ERROR_INITIALIZATION_FAILED;
    vertices = (size_t)draw->vertex_count * sizeof *draw->vertices;
    indices = (size_t)draw->index_count * sizeof *draw->indices;
    if (vertices > SIZE_MAX - indices) return VK_ERROR_OUT_OF_HOST_MEMORY;
    result = lg__vk_resize(g, &frame->vertices, vertices + indices, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    if (result != VK_SUCCESS) return result;
    result = lg__vk_upload(g, frame, cb, font);
    if (result != VK_SUCCESS) return result;
    memcpy(frame->vertices.mapped, draw->vertices, vertices);
    memcpy((unsigned char *)frame->vertices.mapped + vertices, draw->indices, indices);
    frame->command_buffer = cb;
    frame->context = lg__current;
    frame->frame = lg__c.frame;
    return VK_SUCCESS;
}

LGDEF void lg_vk_render(lg_vk *g, unsigned int slot, VkCommandBuffer cb, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    lg__vk_frame *frame;
    VkViewport viewport;
    VkDeviceSize offset = 0;
    lg__vk_push push;
    int i;
    if (!g || slot >= g->count || !cb || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !draw->cmd_count) return;
    frame = &g->frames[slot];
    if (frame->command_buffer != cb || frame->context != lg__current || frame->frame != lg__c.frame) return;
    memset(&viewport, 0, sizeof viewport);
    viewport.width = (float)width;
    viewport.height = (float)height;
    viewport.maxDepth = 1.0f;
    push.scale[0] = 2.0f / lg__c.w;
    push.scale[1] = 2.0f / lg__c.h;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g->pipeline);
    vkCmdSetViewport(cb, 0, 1, &viewport);
    vkCmdBindVertexBuffers(cb, 0, 1, &frame->vertices.buffer, &offset);
    vkCmdBindIndexBuffer(cb, frame->vertices.buffer, (VkDeviceSize)draw->vertex_count * sizeof *draw->vertices, VK_INDEX_TYPE_UINT32);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        const lg_vk_texture *texture = (const lg_vk_texture *)command->texture;
        VkRect2D rect;
        int clip[4];
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        rect.offset.x = clip[0]; rect.offset.y = clip[1];
        rect.extent.width = (uint32_t)(clip[2] - clip[0]); rect.extent.height = (uint32_t)(clip[3] - clip[1]);
        vkCmdSetScissor(cb, 0, 1, &rect);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g->layout, 0, 1,
                                texture ? &texture->set : &frame->set, 0, NULL);
        push.atlas = texture == NULL;
        vkCmdPushConstants(cb, g->layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        vkCmdDrawIndexed(cb, command->index_count, 1, command->first_index, 0, 0);
    }
}

LGDEF void lg_vk_discard(lg_vk *g, unsigned int slot) {
    if (!g || slot >= g->count) return;
    g->frames[slot].command_buffer = VK_NULL_HANDLE;
    g->frames[slot].font_context = NULL;
}

LGDEF lg_vk_texture *lg_vk_texture_create(lg_vk *g, VkImageView view, VkSampler sampler, VkImageLayout layout) {
    lg_vk_texture *texture;
    if (!g || !view || layout == VK_IMAGE_LAYOUT_UNDEFINED) return NULL;
    texture = (lg_vk_texture *)LOGUIA_MALLOC(sizeof *texture);
    if (!texture) return NULL;
    if (lg__vk_new_set(g, &texture->set) != VK_SUCCESS) { LOGUIA_FREE(texture); return NULL; }
    lg__vk_bind_image(g, texture->set, view, sampler, layout);
    texture->next = g->textures;
    g->textures = texture;
    return texture;
}

LGDEF void lg_vk_texture_destroy(lg_vk *g, lg_vk_texture *texture) {
    lg_vk_texture **link;
    if (!g || !texture) return;
    for (link = &g->textures; *link && *link != texture; link = &(*link)->next) {}
    if (*link) {
        *link = texture->next;
        vkFreeDescriptorSets(g->device, g->pool, 1, &texture->set);
        LOGUIA_FREE(texture);
    }
}
#undef LG__VK_STRUCT
#endif
#ifdef LOGUIA_METAL
/* -------- src/drawing/metal.c */
/* Use the Objective-C runtime so the module can be compiled as C or C++. */
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <stddef.h>

#define LG__METAL_FN(result, ...) ((result (*)(id, SEL, __VA_ARGS__))objc_msgSend)
#define LG__METAL_FN0(result) ((result (*)(id, SEL))objc_msgSend)
#define LG__METAL_SEL(name) sel_registerName(name)

typedef struct { unsigned long x, y, z, width, height, depth; } lg__metal_region;   /* MTLRegion */
typedef struct { unsigned long x, y, width, height; } lg__metal_scissor;             /* MTLScissorRect */
typedef struct { double x, y, width, height, near_z, far_z; } lg__metal_viewport;     /* MTLViewport */

struct lg_metal {
    id device, pipeline, depth, atlas;
    const lg_context *context;
    const unsigned char *pixels;
    unsigned int version;
    int font_w, font_h;
};

static id lg__metal_class(const char *name) { return (id)objc_getClass(name); }
static id lg__metal_make(const char *name) {
    return LG__METAL_FN0(id)(lg__metal_class(name), LG__METAL_SEL("new"));
}
static void lg__metal_release(id object) { LG__METAL_FN0(void)(object, LG__METAL_SEL("release")); }
static void lg__metal_set(id object, const char *name, unsigned long value) {
    LG__METAL_FN(void, unsigned long)(object, LG__METAL_SEL(name), value);
}
static id lg__metal_string(const char *text) {
    return LG__METAL_FN(id, const char *)(lg__metal_class("NSString"), LG__METAL_SEL("stringWithUTF8String:"), text);
}

LGDEF void lg_metal_destroy(lg_metal *g) {
    if (!g) return;
    lg__metal_release(g->atlas);
    lg__metal_release(g->depth);
    lg__metal_release(g->pipeline);
    lg__metal_release(g->device);
    LOGUIA_FREE(g);
}

LGDEF lg_metal *lg_metal_create(void *device, lg_metal_target target) {
    static const char source[] =
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct Vertex { packed_float2 xy; packed_float2 uv; uchar4 color; };\n"
        "struct Varying { float4 position [[position]]; float2 uv; float4 tint; };\n"
        "vertex Varying lgVertex(uint index [[vertex_id]], const device Vertex* vertices [[buffer(0)]],\n"
        "                       constant float2& scale [[buffer(1)]]) {\n"
        "    Vertex v = vertices[index];\n"
        "    Varying out; out.position = float4(float2(v.xy) * scale * float2(1,-1) + float2(-1,1),0,1);\n"
        "    out.uv = float2(v.uv); out.tint = float4(v.color) / 255.0; return out;\n"
        "}\n"
        "fragment float4 lgFragment(Varying in [[stage_in]], texture2d<float> image [[texture(0)]],\n"
        "                           constant uint& atlas [[buffer(0)]]) {\n"
        "    constexpr sampler imageSampler(coord::normalized, address::clamp_to_edge, filter::linear);\n"
        "    float4 pixel = image.sample(imageSampler, in.uv);\n"
        "    return in.tint * (atlas ? float4(1,1,1,pixel.r) : pixel);\n"
        "}\n";
    lg_metal *g;
    id pool, descriptor, depth, colors, color, library, vertex, fragment;
    if (!device || !target.color_format) return NULL;
    g = (lg_metal *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = LG__METAL_FN0(id)((id)device, LG__METAL_SEL("retain"));
    pool = lg__metal_make("NSAutoreleasePool");
    library = LG__METAL_FN(id, id, id, id *)(g->device, LG__METAL_SEL("newLibraryWithSource:options:error:"),
                                             lg__metal_string(source), NULL, NULL);
    vertex = LG__METAL_FN(id, id)(library, LG__METAL_SEL("newFunctionWithName:"), lg__metal_string("lgVertex"));
    fragment = LG__METAL_FN(id, id)(library, LG__METAL_SEL("newFunctionWithName:"), lg__metal_string("lgFragment"));
    descriptor = lg__metal_make("MTLRenderPipelineDescriptor");
    depth = lg__metal_make("MTLDepthStencilDescriptor");
    if (descriptor && vertex && fragment && depth) {
        LG__METAL_FN(void, id)(descriptor, LG__METAL_SEL("setVertexFunction:"), vertex);
        LG__METAL_FN(void, id)(descriptor, LG__METAL_SEL("setFragmentFunction:"), fragment);
        lg__metal_set(descriptor, "setRasterSampleCount:", target.samples ? target.samples : 1);
        lg__metal_set(descriptor, "setDepthAttachmentPixelFormat:", target.depth_format);
        lg__metal_set(descriptor, "setStencilAttachmentPixelFormat:", target.stencil_format);
        colors = LG__METAL_FN0(id)(descriptor, LG__METAL_SEL("colorAttachments"));
        color = LG__METAL_FN(id, unsigned long)(colors, LG__METAL_SEL("objectAtIndexedSubscript:"), 0);
        lg__metal_set(color, "setPixelFormat:", target.color_format);
        LG__METAL_FN(void, BOOL)(color, LG__METAL_SEL("setBlendingEnabled:"), YES);
        lg__metal_set(color, "setSourceRGBBlendFactor:", 4);           /* MTLBlendFactorSourceAlpha */
        lg__metal_set(color, "setDestinationRGBBlendFactor:", 5);      /* MTLBlendFactorOneMinusSourceAlpha */
        lg__metal_set(color, "setSourceAlphaBlendFactor:", 1);          /* MTLBlendFactorOne */
        lg__metal_set(color, "setDestinationAlphaBlendFactor:", 5);
        lg__metal_set(depth, "setDepthCompareFunction:", 7);          /* MTLCompareFunctionAlways */
        g->pipeline = LG__METAL_FN(id, id, id *)(g->device, LG__METAL_SEL("newRenderPipelineStateWithDescriptor:error:"), descriptor, NULL);
        g->depth = LG__METAL_FN(id, id)(g->device, LG__METAL_SEL("newDepthStencilStateWithDescriptor:"), depth);
    }
    lg__metal_release(depth);
    lg__metal_release(descriptor);
    lg__metal_release(vertex);
    lg__metal_release(fragment);
    lg__metal_release(library);
    lg__metal_release(pool);
    if (!g->pipeline || !g->depth) { lg_metal_destroy(g); return NULL; }
    return g;
}

static int lg__metal_atlas(lg_metal *g, const lg_font *font) {
    id descriptor, atlas;
    lg__metal_region region = {0, 0, 0, (unsigned long)font->width, (unsigned long)font->height, 1};
    if (g->context == lg__current && g->pixels == font->pixels && g->version == font->version &&
        g->font_w == font->width && g->font_h == font->height) return 1;
    descriptor = LG__METAL_FN(id, unsigned long, unsigned long, unsigned long, BOOL)(
        lg__metal_class("MTLTextureDescriptor"), LG__METAL_SEL("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"),
        10 /* MTLPixelFormatR8Unorm */, region.width, region.height, NO);
    lg__metal_set(descriptor, "setUsage:", 1);                        /* MTLTextureUsageShaderRead */
    atlas = LG__METAL_FN(id, id)(g->device, LG__METAL_SEL("newTextureWithDescriptor:"), descriptor);
    if (!atlas) return 0;
    LG__METAL_FN(void, lg__metal_region, unsigned long, const void *, unsigned long)(
        atlas, LG__METAL_SEL("replaceRegion:mipmapLevel:withBytes:bytesPerRow:"), region, 0, font->pixels, region.width);
    lg__metal_release(g->atlas);
    g->atlas = atlas;
    g->context = lg__current;
    g->pixels = font->pixels;
    g->version = font->version;
    g->font_w = font->width;
    g->font_h = font->height;
    return 1;
}

LGDEF int lg_metal_render(lg_metal *g, void *render_encoder, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__metal_viewport viewport = {0, 0, (double)width, (double)height, 0, 1};
    id encoder = (id)render_encoder, pool, vertices = NULL, indices = NULL;
    float scale[2];
    int i, ok = 0;
    if (!g || !encoder || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !font->pixels || font->width < 1 || font->height < 1) return 0;
    if (!draw->cmd_count) return 1;
    pool = lg__metal_make("NSAutoreleasePool");
    if (!lg__metal_atlas(g, font)) goto done;
    vertices = LG__METAL_FN(id, const void *, unsigned long, unsigned long)(
        g->device, LG__METAL_SEL("newBufferWithBytes:length:options:"), draw->vertices,
        (unsigned long)draw->vertex_count * sizeof *draw->vertices, 0);
    indices = LG__METAL_FN(id, const void *, unsigned long, unsigned long)(
        g->device, LG__METAL_SEL("newBufferWithBytes:length:options:"), draw->indices,
        (unsigned long)draw->index_count * sizeof *draw->indices, 0);
    if (!vertices || !indices) goto done;
    scale[0] = 2.0f / lg__c.w;
    scale[1] = 2.0f / lg__c.h;
    LG__METAL_FN(void, id)(encoder, LG__METAL_SEL("setRenderPipelineState:"), g->pipeline);
    LG__METAL_FN(void, id)(encoder, LG__METAL_SEL("setDepthStencilState:"), g->depth);
    lg__metal_set(encoder, "setCullMode:", 0);                         /* MTLCullModeNone */
    lg__metal_set(encoder, "setTriangleFillMode:", 0);                 /* MTLTriangleFillModeFill */
    LG__METAL_FN(void, lg__metal_viewport)(encoder, LG__METAL_SEL("setViewport:"), viewport);
    LG__METAL_FN(void, id, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setVertexBuffer:offset:atIndex:"), vertices, 0, 0);
    LG__METAL_FN(void, const void *, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setVertexBytes:length:atIndex:"), scale, sizeof scale, 1);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        unsigned int atlas = command->texture == NULL;
        int clip[4];
        lg__metal_scissor rect;
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        rect.x = (unsigned long)clip[0]; rect.y = (unsigned long)clip[1];
        rect.width = (unsigned long)(clip[2] - clip[0]); rect.height = (unsigned long)(clip[3] - clip[1]);
        LG__METAL_FN(void, lg__metal_scissor)(encoder, LG__METAL_SEL("setScissorRect:"), rect);
        LG__METAL_FN(void, const void *, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setFragmentBytes:length:atIndex:"),
                                                                       &atlas, sizeof atlas, 0);
        LG__METAL_FN(void, id, unsigned long)(encoder, LG__METAL_SEL("setFragmentTexture:atIndex:"),
                                              atlas ? g->atlas : (id)command->texture, 0);
        LG__METAL_FN(void, unsigned long, unsigned long, unsigned long, id, unsigned long)(
            encoder, LG__METAL_SEL("drawIndexedPrimitives:indexCount:indexType:indexBuffer:indexBufferOffset:"),
            3 /* MTLPrimitiveTypeTriangle */, command->index_count, 1 /* MTLIndexTypeUInt32 */, indices,
            (unsigned long)command->first_index * sizeof *draw->indices);
    }
    ok = 1;
done:
    lg__metal_release(vertices);
    lg__metal_release(indices);
    lg__metal_release(pool);
    return ok;
}
#undef LG__METAL_SEL
#undef LG__METAL_FN0
#undef LG__METAL_FN
#endif
#if defined(LOGUIA_D3D11) || defined(LOGUIA_D3D12)
/* -------- src/drawing/d3d.c */
/* Shader source and COM calls shared by Direct3D 11 and 12. */
#include <d3dcompiler.h>
#include <float.h>
#include <limits.h>
#include <stddef.h>

#if defined(__cplusplus) && !defined(CINTERFACE)
#define LG__D3D_CALL(o, method, ...) (o)->method(__VA_ARGS__)
#define LG__D3D_CALL0(o, method) (o)->method()
#else
#define LG__D3D_CALL(o, method, ...) (o)->lpVtbl->method(o, __VA_ARGS__)
#define LG__D3D_CALL0(o, method) (o)->lpVtbl->method(o)
#endif
#define LG__D3D_RELEASE(o) do { if (o) LG__D3D_CALL0(o, Release); } while (0)

#ifdef __cplusplus
#define LG__D3D_IID(iid) (iid)
#else
#define LG__D3D_IID(iid) (&(iid))
#endif

typedef struct {
    HMODULE library;
    ID3DBlob *vertex, *pixel;
} lg__d3d_code;

static void lg__d3d_free_code(lg__d3d_code *code) {
    LG__D3D_RELEASE(code->vertex);
    LG__D3D_RELEASE(code->pixel);
    if (code->library) FreeLibrary(code->library);
}

static int lg__d3d_compile(const char *vs, const char *ps, lg__d3d_code *out) {
    static const char source[] =
        "cbuffer Draw : register(b0) { float2 scale; uint atlas; uint padding; };\n"
        "struct Vertex { float2 xy : POSITION; float2 uv : TEXCOORD; float4 tint : COLOR; };\n"
        "struct Varying { float4 position : SV_Position; float2 uv : TEXCOORD; float4 tint : COLOR; };\n"
        "Varying lgVertex(Vertex v) {\n"
        "    Varying o; o.position = float4(v.xy * scale * float2(1,-1) + float2(-1,1),0,1);\n"
        "    o.uv = v.uv; o.tint = v.tint; return o;\n"
        "}\n"
        "Texture2D image : register(t0); SamplerState imageSampler : register(s0);\n"
        "float4 lgPixel(Varying i) : SV_Target {\n"
        "    float4 pixel = image.Sample(imageSampler, i.uv);\n"
        "    return i.tint * (atlas ? float4(1,1,1,pixel.r) : pixel);\n"
        "}\n";
    typedef HRESULT (WINAPI *lg__compile_fn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *,
                                              LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);
    lg__compile_fn compile;
    memset(out, 0, sizeof *out);
    out->library = LoadLibraryW(L"d3dcompiler_47.dll");
    if (!out->library) return 0;
    compile = (lg__compile_fn)(void (*)(void))GetProcAddress(out->library, "D3DCompile");
    return compile &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgVertex", vs, 0, 0, &out->vertex, NULL)) &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgPixel", ps, 0, 0, &out->pixel, NULL));
}
#ifdef LOGUIA_D3D11
/* -------- src/drawing/d3d11.c */
/* The host supplies the device, context and render target. */
struct lg_d3d11 {
    ID3D11Device *device;
    ID3D11VertexShader *vertex;
    ID3D11PixelShader *pixel;
    ID3D11InputLayout *layout;
    ID3D11Buffer *vertices, *indices, *constants;
    ID3D11ShaderResourceView *atlas;
    ID3D11SamplerState *sampler;
    ID3D11BlendState *blend;
    ID3D11DepthStencilState *depth;
    ID3D11RasterizerState *raster;
    UINT vertex_capacity, index_capacity;
    unsigned int version;
    const unsigned char *pixels;
    const lg_context *context;
    int font_w, font_h;
};

typedef struct { float scale[2]; UINT atlas, padding; } lg__d3d_constants;

LGDEF void lg_d3d11_destroy(lg_d3d11 *g) {
    if (!g) return;
    LG__D3D_RELEASE(g->raster);
    LG__D3D_RELEASE(g->depth);
    LG__D3D_RELEASE(g->blend);
    LG__D3D_RELEASE(g->sampler);
    LG__D3D_RELEASE(g->atlas);
    LG__D3D_RELEASE(g->constants);
    LG__D3D_RELEASE(g->indices);
    LG__D3D_RELEASE(g->vertices);
    LG__D3D_RELEASE(g->layout);
    LG__D3D_RELEASE(g->pixel);
    LG__D3D_RELEASE(g->vertex);
    LG__D3D_RELEASE(g->device);
    LOGUIA_FREE(g);
}

static int lg__d3d_shaders(lg_d3d11 *g) {
    const D3D11_INPUT_ELEMENT_DESC attributes[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, u), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(lg_vertex, r), D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    lg__d3d_code shader;
    int ok = 0;
    if (lg__d3d_compile("vs_4_0", "ps_4_0", &shader)) {
        ID3DBlob *vertex = shader.vertex, *pixel = shader.pixel;
        const void *code = LG__D3D_CALL0(vertex, GetBufferPointer);
        SIZE_T size = LG__D3D_CALL0(vertex, GetBufferSize);
        ok = SUCCEEDED(LG__D3D_CALL(g->device, CreateVertexShader, code, size, NULL, &g->vertex)) &&
             SUCCEEDED(LG__D3D_CALL(g->device, CreatePixelShader, LG__D3D_CALL0(pixel, GetBufferPointer),
                                     LG__D3D_CALL0(pixel, GetBufferSize), NULL, &g->pixel)) &&
             SUCCEEDED(LG__D3D_CALL(g->device, CreateInputLayout, attributes, 3, code, size, &g->layout));
    }
    lg__d3d_free_code(&shader);
    return ok;
}

static int lg__d3d_buffer(lg_d3d11 *g, UINT capacity, UINT bind, ID3D11Buffer **buffer) {
    D3D11_BUFFER_DESC info;
    memset(&info, 0, sizeof info);
    info.ByteWidth = capacity;
    info.Usage = D3D11_USAGE_DYNAMIC;
    info.BindFlags = bind;
    info.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return SUCCEEDED(LG__D3D_CALL(g->device, CreateBuffer, &info, NULL, buffer));
}

LGDEF lg_d3d11 *lg_d3d11_create(ID3D11Device *device) {
    lg_d3d11 *g;
    D3D11_SAMPLER_DESC sampler;
    D3D11_BLEND_DESC blend;
    D3D11_DEPTH_STENCIL_DESC depth;
    D3D11_RASTERIZER_DESC raster;
    if (!device) return NULL;
    g = (lg_d3d11 *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = device;
    LG__D3D_CALL0(device, AddRef);
    memset(&sampler, 0, sizeof sampler);
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampler.MaxAnisotropy = 1;
    sampler.MaxLOD = FLT_MAX;
    memset(&blend, 0, sizeof blend);
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    memset(&depth, 0, sizeof depth);
    depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
    depth.FrontFace.StencilFailOp = depth.FrontFace.StencilDepthFailOp = depth.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
    depth.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
    depth.BackFace = depth.FrontFace;
    memset(&raster, 0, sizeof raster);
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = raster.ScissorEnable = raster.MultisampleEnable = TRUE;
    if (!lg__d3d_shaders(g) ||
        !lg__d3d_buffer(g, sizeof(lg__d3d_constants), D3D11_BIND_CONSTANT_BUFFER, &g->constants) ||
        FAILED(LG__D3D_CALL(device, CreateSamplerState, &sampler, &g->sampler)) ||
        FAILED(LG__D3D_CALL(device, CreateBlendState, &blend, &g->blend)) ||
        FAILED(LG__D3D_CALL(device, CreateDepthStencilState, &depth, &g->depth)) ||
        FAILED(LG__D3D_CALL(device, CreateRasterizerState, &raster, &g->raster))) {
        lg_d3d11_destroy(g);
        return NULL;
    }
    return g;
}

static int lg__d3d_atlas(lg_d3d11 *g, const lg_font *font) {
    D3D11_TEXTURE2D_DESC info;
    D3D11_SUBRESOURCE_DATA data;
    ID3D11Texture2D *image = NULL;
    ID3D11ShaderResourceView *view = NULL;
    HRESULT result;
    if (g->context == lg__current && g->pixels == font->pixels && g->version == font->version &&
        g->font_w == font->width && g->font_h == font->height) return 1;
    memset(&info, 0, sizeof info);
    info.Width = (UINT)font->width;
    info.Height = (UINT)font->height;
    info.MipLevels = info.ArraySize = info.SampleDesc.Count = 1;
    info.Format = DXGI_FORMAT_R8_UNORM;
    info.Usage = D3D11_USAGE_IMMUTABLE;
    info.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    memset(&data, 0, sizeof data);
    data.pSysMem = font->pixels;
    data.SysMemPitch = (UINT)font->width;
    if (FAILED(LG__D3D_CALL(g->device, CreateTexture2D, &info, &data, &image))) return 0;
    result = LG__D3D_CALL(g->device, CreateShaderResourceView, (ID3D11Resource *)image, NULL, &view);
    LG__D3D_RELEASE(image);
    if (FAILED(result)) return 0;
    LG__D3D_RELEASE(g->atlas);
    g->atlas = view;
    g->context = lg__current;
    g->pixels = font->pixels;
    g->version = font->version;
    g->font_w = font->width;
    g->font_h = font->height;
    return 1;
}

static int lg__d3d_resize(lg_d3d11 *g, UINT size, UINT bind, UINT *capacity, ID3D11Buffer **buffer) {
    ID3D11Buffer *replacement = NULL;
    if (size <= *capacity) return 1;
    if (size <= UINT_MAX - size / 2) size += size / 2;
    if (!lg__d3d_buffer(g, size, bind, &replacement)) return 0;
    LG__D3D_RELEASE(*buffer);
    *buffer = replacement;
    *capacity = size;
    return 1;
}

static int lg__d3d_upload(ID3D11DeviceContext *context, ID3D11Buffer *buffer, const void *bytes, size_t size) {
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(LG__D3D_CALL(context, Map, (ID3D11Resource *)buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return 0;
    memcpy(mapped.pData, bytes, size);
    LG__D3D_CALL(context, Unmap, (ID3D11Resource *)buffer, 0);
    return 1;
}

LGDEF int lg_d3d11_render(lg_d3d11 *g, ID3D11DeviceContext *context, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    D3D11_VIEWPORT viewport;
    lg__d3d_constants constants;
    ID3D11ShaderResourceView *unbound = NULL;
    UINT stride = sizeof(lg_vertex), offset = 0, vertices, indices;
    int i, mode = -1;
    if (!g || !context || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !font->pixels || font->width < 1 || font->height < 1) return 0;
    if (!draw->cmd_count) return 1;
    if ((UINT)draw->vertex_count > UINT_MAX / sizeof *draw->vertices ||
        (UINT)draw->index_count > UINT_MAX / sizeof *draw->indices) return 0;
    vertices = (UINT)draw->vertex_count * (UINT)sizeof *draw->vertices;
    indices = (UINT)draw->index_count * (UINT)sizeof *draw->indices;
    if (!lg__d3d_atlas(g, font) ||
        !lg__d3d_resize(g, vertices, D3D11_BIND_VERTEX_BUFFER, &g->vertex_capacity, &g->vertices) ||
        !lg__d3d_resize(g, indices, D3D11_BIND_INDEX_BUFFER, &g->index_capacity, &g->indices) ||
        !lg__d3d_upload(context, g->vertices, draw->vertices, vertices) ||
        !lg__d3d_upload(context, g->indices, draw->indices, indices)) return 0;
    memset(&viewport, 0, sizeof viewport);
    viewport.Width = (float)width;
    viewport.Height = (float)height;
    viewport.MaxDepth = 1;
    constants.scale[0] = 2.0f / lg__c.w;
    constants.scale[1] = 2.0f / lg__c.h;
    constants.padding = 0;
    LG__D3D_CALL(context, RSSetViewports, 1, &viewport);
    LG__D3D_CALL(context, RSSetState, g->raster);
    LG__D3D_CALL(context, OMSetBlendState, g->blend, NULL, UINT_MAX);
    LG__D3D_CALL(context, OMSetDepthStencilState, g->depth, 0);
    LG__D3D_CALL(context, IASetInputLayout, g->layout);
    LG__D3D_CALL(context, IASetVertexBuffers, 0, 1, &g->vertices, &stride, &offset);
    LG__D3D_CALL(context, IASetIndexBuffer, g->indices, DXGI_FORMAT_R32_UINT, 0);
    LG__D3D_CALL(context, IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    LG__D3D_CALL(context, VSSetShader, g->vertex, NULL, 0);
    LG__D3D_CALL(context, PSSetShader, g->pixel, NULL, 0);
    LG__D3D_CALL(context, GSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, HSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, DSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, VSSetConstantBuffers, 0, 1, &g->constants);
    LG__D3D_CALL(context, PSSetConstantBuffers, 0, 1, &g->constants);
    LG__D3D_CALL(context, PSSetSamplers, 0, 1, &g->sampler);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        ID3D11ShaderResourceView *image = command->texture ? (ID3D11ShaderResourceView *)command->texture : g->atlas;
        int atlas = command->texture == NULL, clip[4];
        D3D11_RECT rect;
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        if (mode != atlas) {
            constants.atlas = (UINT)atlas;
            if (!lg__d3d_upload(context, g->constants, &constants, sizeof constants)) break;
            mode = atlas;
        }
        rect.left = clip[0]; rect.top = clip[1]; rect.right = clip[2]; rect.bottom = clip[3];
        LG__D3D_CALL(context, RSSetScissorRects, 1, &rect);
        LG__D3D_CALL(context, PSSetShaderResources, 0, 1, &image);
        LG__D3D_CALL(context, DrawIndexed, command->index_count, command->first_index, 0);
    }
    LG__D3D_CALL(context, PSSetShaderResources, 0, 1, &unbound);
    return i == draw->cmd_count;
}
#endif
#ifdef LOGUIA_D3D12
/* -------- src/drawing/d3d12.c */
/* Each frame slot is owned by the CPU until submission and by the GPU until
   the host's fence completes. Only that slot's upload buffers are rewritten. */
static const GUID lg__d3d12_iid_resource = {0x696442be, 0xa72e, 0x4059, {0xbc,0x79,0x5b,0x5c,0x98,0x04,0x0f,0xad}};
static const GUID lg__d3d12_iid_heap = {0x8efb471d, 0x616c, 0x4f49, {0x90,0xf7,0x12,0x7b,0xb7,0x63,0xfa,0x51}};
static const GUID lg__d3d12_iid_root = {0xc54a6b66, 0x72df, 0x4ee8, {0x8b,0xe5,0xa9,0x46,0xa1,0x42,0x92,0x14}};
static const GUID lg__d3d12_iid_pipeline = {0x765a30f3, 0xf624, 0x4c6f, {0xa8,0x28,0xac,0xe9,0x48,0x62,0x24,0x45}};

typedef struct {
    ID3D12Resource *resource;
    unsigned char *map;
    size_t capacity;
} lg__d3d12_upload;

typedef struct {
    lg__d3d12_upload geometry, staging;
    ID3D12Resource *atlas;
    ID3D12GraphicsCommandList *commands;
    const lg_context *context, *font_context;
    const unsigned char *pixels;
    unsigned int version;
    int font_w, font_h, frame;
} lg__d3d12_frame;

struct lg_d3d12_texture {
    lg_d3d12 *owner;
    ID3D12Resource *resource;
    UINT descriptor;
};

struct lg_d3d12 {
    ID3D12Device *device;
    ID3D12RootSignature *root;
    ID3D12PipelineState *pipeline;
    ID3D12DescriptorHeap *heap;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu;
    UINT stride, slots, capacity;
    lg__d3d12_frame *frames;
    lg_d3d12_texture *textures;
};

/* Win32's C vtables pass large return values by address. The C++ methods wrap that ABI. */
static D3D12_CPU_DESCRIPTOR_HANDLE lg__d3d12_heap_cpu(ID3D12DescriptorHeap *heap) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return heap->GetCPUDescriptorHandleForHeapStart();
#else
    D3D12_CPU_DESCRIPTOR_HANDLE handle;
    heap->lpVtbl->GetCPUDescriptorHandleForHeapStart(heap, &handle);
    return handle;
#endif
}

static D3D12_GPU_DESCRIPTOR_HANDLE lg__d3d12_heap_gpu(ID3D12DescriptorHeap *heap) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return heap->GetGPUDescriptorHandleForHeapStart();
#else
    D3D12_GPU_DESCRIPTOR_HANDLE handle;
    heap->lpVtbl->GetGPUDescriptorHandleForHeapStart(heap, &handle);
    return handle;
#endif
}

static D3D12_RESOURCE_DESC lg__d3d12_resource_info(ID3D12Resource *resource) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return resource->GetDesc();
#else
    D3D12_RESOURCE_DESC info;
    resource->lpVtbl->GetDesc(resource, &info);
    return info;
#endif
}

static D3D12_CPU_DESCRIPTOR_HANDLE lg__d3d12_cpu(const lg_d3d12 *g, UINT slot) {
    D3D12_CPU_DESCRIPTOR_HANDLE handle = g->cpu;
    handle.ptr += (SIZE_T)slot * g->stride;
    return handle;
}

static D3D12_GPU_DESCRIPTOR_HANDLE lg__d3d12_gpu(const lg_d3d12 *g, UINT slot) {
    D3D12_GPU_DESCRIPTOR_HANDLE handle = g->gpu;
    handle.ptr += (UINT64)slot * g->stride;
    return handle;
}

static void lg__d3d12_free_upload(lg__d3d12_upload *buffer) {
    if (buffer->map) LG__D3D_CALL(buffer->resource, Unmap, 0, NULL);
    LG__D3D_RELEASE(buffer->resource);
    memset(buffer, 0, sizeof *buffer);
}

static HRESULT lg__d3d12_resource(ID3D12Device *device, D3D12_HEAP_TYPE type, const D3D12_RESOURCE_DESC *desc,
                                   D3D12_RESOURCE_STATES state, ID3D12Resource **out) {
    D3D12_HEAP_PROPERTIES heap;
    memset(&heap, 0, sizeof heap);
    heap.Type = type;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    return LG__D3D_CALL(device, CreateCommittedResource, &heap, D3D12_HEAP_FLAG_NONE, desc, state, NULL,
                        LG__D3D_IID(lg__d3d12_iid_resource), (void **)out);
}

static void lg__d3d12_buffer_info(D3D12_RESOURCE_DESC *desc, size_t size) {
    memset(desc, 0, sizeof *desc);
    desc->Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc->Width = size;
    desc->Height = desc->DepthOrArraySize = desc->MipLevels = desc->SampleDesc.Count = 1;
    desc->Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
}

static int lg__d3d12_resize(lg_d3d12 *g, lg__d3d12_upload *buffer, size_t size) {
    D3D12_RESOURCE_DESC desc;
    const D3D12_RANGE no_read = {0, 0};
    lg__d3d12_upload replacement;
    void *mapped = NULL;
    if (buffer->capacity >= size) return 1;
    if (size <= SIZE_MAX - size / 2) size += size / 2;
    memset(&replacement, 0, sizeof replacement);
    lg__d3d12_buffer_info(&desc, size);
    if (FAILED(lg__d3d12_resource(g->device, D3D12_HEAP_TYPE_UPLOAD, &desc, D3D12_RESOURCE_STATE_GENERIC_READ,
                                   &replacement.resource))) return 0;
    if (FAILED(LG__D3D_CALL(replacement.resource, Map, 0, &no_read, &mapped))) {
        lg__d3d12_free_upload(&replacement);
        return 0;
    }
    replacement.map = (unsigned char *)mapped;
    replacement.capacity = size;
    lg__d3d12_free_upload(buffer);
    *buffer = replacement;
    return 1;
}

static HRESULT lg__d3d12_root(lg_d3d12 *g) {
    typedef HRESULT (WINAPI *lg__serialize)(const D3D12_ROOT_SIGNATURE_DESC *, D3D_ROOT_SIGNATURE_VERSION,
                                           ID3DBlob **, ID3DBlob **);
    D3D12_ROOT_PARAMETER parameters[2];
    D3D12_DESCRIPTOR_RANGE range;
    D3D12_STATIC_SAMPLER_DESC sampler;
    D3D12_ROOT_SIGNATURE_DESC info;
    ID3DBlob *blob = NULL;
    HRESULT result = E_FAIL;
    lg__serialize serialize;
    HMODULE library = LoadLibraryW(L"d3d12.dll");
    if (!library) return E_FAIL;
    serialize = (lg__serialize)(void (*)(void))GetProcAddress(library, "D3D12SerializeRootSignature");
    memset(parameters, 0, sizeof parameters);
    memset(&range, 0, sizeof range);
    memset(&sampler, 0, sizeof sampler);
    memset(&info, 0, sizeof info);
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[0].Constants.Num32BitValues = 4;   /* position scale, font/image switch and padding */
    parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[1].DescriptorTable.NumDescriptorRanges = 1;
    parameters[1].DescriptorTable.pDescriptorRanges = &range;
    parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.MaxAnisotropy = 1;
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxLOD = FLT_MAX;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    info.NumParameters = 2;
    info.pParameters = parameters;
    info.NumStaticSamplers = 1;
    info.pStaticSamplers = &sampler;
    info.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    if (serialize) result = serialize(&info, D3D_ROOT_SIGNATURE_VERSION_1, &blob, NULL);
    if (SUCCEEDED(result))
        result = LG__D3D_CALL(g->device, CreateRootSignature, 0, LG__D3D_CALL0(blob, GetBufferPointer),
                             LG__D3D_CALL0(blob, GetBufferSize), LG__D3D_IID(lg__d3d12_iid_root), (void **)&g->root);
    LG__D3D_RELEASE(blob);
    FreeLibrary(library);
    return result;
}

static HRESULT lg__d3d12_pipeline(lg_d3d12 *g, const lg_d3d12_info *target) {
    const D3D12_INPUT_ELEMENT_DESC attributes[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, u), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(lg_vertex, r), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC info;
    D3D12_RENDER_TARGET_BLEND_DESC *color = &info.BlendState.RenderTarget[0];
    lg__d3d_code code;
    HRESULT result = E_FAIL;
    if (lg__d3d_compile("vs_5_0", "ps_5_0", &code)) {
        memset(&info, 0, sizeof info);
        info.pRootSignature = g->root;
        info.VS.pShaderBytecode = LG__D3D_CALL0(code.vertex, GetBufferPointer);
        info.VS.BytecodeLength = LG__D3D_CALL0(code.vertex, GetBufferSize);
        info.PS.pShaderBytecode = LG__D3D_CALL0(code.pixel, GetBufferPointer);
        info.PS.BytecodeLength = LG__D3D_CALL0(code.pixel, GetBufferSize);
        info.InputLayout.pInputElementDescs = attributes;
        info.InputLayout.NumElements = 3;
        color->BlendEnable = TRUE;
        color->SrcBlend = D3D12_BLEND_SRC_ALPHA;
        color->DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        color->BlendOp = D3D12_BLEND_OP_ADD;
        color->SrcBlendAlpha = D3D12_BLEND_ONE;
        color->DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        color->BlendOpAlpha = D3D12_BLEND_OP_ADD;
        color->LogicOp = D3D12_LOGIC_OP_NOOP;
        color->RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        info.SampleMask = UINT_MAX;
        info.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        info.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        info.RasterizerState.DepthClipEnable = TRUE;
        info.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        info.DepthStencilState.FrontFace.StencilFailOp = info.DepthStencilState.FrontFace.StencilDepthFailOp =
            info.DepthStencilState.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        info.DepthStencilState.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        info.DepthStencilState.BackFace = info.DepthStencilState.FrontFace;
        info.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        info.NumRenderTargets = 1;
        info.RTVFormats[0] = target->color_format;
        info.DSVFormat = target->depth_format;
        info.SampleDesc = target->samples;
        if (!info.SampleDesc.Count) { info.SampleDesc.Count = 1; info.SampleDesc.Quality = 0; }
        result = LG__D3D_CALL(g->device, CreateGraphicsPipelineState, &info, LG__D3D_IID(lg__d3d12_iid_pipeline),
                              (void **)&g->pipeline);
    }
    lg__d3d_free_code(&code);
    return result;
}

LGDEF void lg_d3d12_destroy(lg_d3d12 *g) {
    UINT i;
    if (!g) return;
    if (g->frames) for (i = 0; i < g->slots; i++) {
        lg__d3d12_free_upload(&g->frames[i].geometry);
        lg__d3d12_free_upload(&g->frames[i].staging);
        LG__D3D_RELEASE(g->frames[i].atlas);
    }
    if (g->textures) for (i = 0; i < g->capacity; i++) LG__D3D_RELEASE(g->textures[i].resource);
    LG__D3D_RELEASE(g->heap);
    LG__D3D_RELEASE(g->pipeline);
    LG__D3D_RELEASE(g->root);
    LG__D3D_RELEASE(g->device);
    LOGUIA_FREE(g->frames);
    LOGUIA_FREE(g->textures);
    LOGUIA_FREE(g);
}

LGDEF lg_d3d12 *lg_d3d12_create(const lg_d3d12_info *info) {
    lg_d3d12 *g;
    UINT textures;
    D3D12_DESCRIPTOR_HEAP_DESC heap;
    if (!info || !info->device || !info->frames_in_flight || info->color_format == DXGI_FORMAT_UNKNOWN) return NULL;
    textures = info->max_textures ? info->max_textures : 64;
    if (textures > UINT_MAX - info->frames_in_flight || sizeof(lg_d3d12_texture) > SIZE_MAX / textures ||
        sizeof(lg__d3d12_frame) > SIZE_MAX / info->frames_in_flight) return NULL;
    g = (lg_d3d12 *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = info->device;
    LG__D3D_CALL0(g->device, AddRef);
    g->slots = info->frames_in_flight;
    g->capacity = textures;
    memset(&heap, 0, sizeof heap);
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap.NumDescriptors = g->slots + g->capacity;
    heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(LG__D3D_CALL(g->device, CreateDescriptorHeap, &heap, LG__D3D_IID(lg__d3d12_iid_heap), (void **)&g->heap)))
        goto fail;
    g->cpu = lg__d3d12_heap_cpu(g->heap);
    g->gpu = lg__d3d12_heap_gpu(g->heap);
    g->stride = LG__D3D_CALL(g->device, GetDescriptorHandleIncrementSize, heap.Type);
    g->frames = (lg__d3d12_frame *)LOGUIA_MALLOC(sizeof *g->frames * g->slots);
    if (!g->frames) goto fail;
    memset(g->frames, 0, sizeof *g->frames * g->slots);
    g->textures = (lg_d3d12_texture *)LOGUIA_MALLOC(sizeof *g->textures * g->capacity);
    if (!g->textures) goto fail;
    memset(g->textures, 0, sizeof *g->textures * g->capacity);
    if (FAILED(lg__d3d12_root(g)) || FAILED(lg__d3d12_pipeline(g, info))) goto fail;
    return g;
fail:
    lg_d3d12_destroy(g);
    return NULL;
}

static void lg__d3d12_transition(ID3D12GraphicsCommandList *commands, ID3D12Resource *resource,
                                D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier;
    memset(&barrier, 0, sizeof barrier);
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    LG__D3D_CALL(commands, ResourceBarrier, 1, &barrier);
}

static int lg__d3d12_atlas(lg_d3d12 *g, UINT slot, ID3D12GraphicsCommandList *commands, const lg_font *font) {
    lg__d3d12_frame *frame = &g->frames[slot];
    ID3D12Resource *atlas = NULL;
    D3D12_RESOURCE_DESC image;
    D3D12_TEXTURE_COPY_LOCATION source, destination;
    UINT row, pitch;
    if (frame->font_context == lg__current && frame->pixels == font->pixels && frame->version == font->version &&
        frame->font_w == font->width && frame->font_h == font->height) return 1;
    pitch = ((UINT)font->width + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~(UINT)(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    if (pitch > SIZE_MAX / (UINT)font->height ||
        !lg__d3d12_resize(g, &frame->staging, (size_t)pitch * (UINT)font->height)) return 0;
    memset(&image, 0, sizeof image);
    image.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    image.Width = (UINT)font->width;
    image.Height = (UINT)font->height;
    image.DepthOrArraySize = image.MipLevels = image.SampleDesc.Count = 1;
    image.Format = DXGI_FORMAT_R8_UNORM;
    if (FAILED(lg__d3d12_resource(g->device, D3D12_HEAP_TYPE_DEFAULT, &image, D3D12_RESOURCE_STATE_COPY_DEST, &atlas))) return 0;
    for (row = 0; row < image.Height; row++)
        memcpy(frame->staging.map + (size_t)row * pitch, font->pixels + (size_t)row * (UINT)font->width, (UINT)font->width);
    memset(&source, 0, sizeof source);
    memset(&destination, 0, sizeof destination);
    source.pResource = frame->staging.resource;
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint.Footprint.Format = image.Format;
    source.PlacedFootprint.Footprint.Width = (UINT)image.Width;
    source.PlacedFootprint.Footprint.Height = image.Height;
    source.PlacedFootprint.Footprint.Depth = 1;
    source.PlacedFootprint.Footprint.RowPitch = pitch;
    destination.pResource = atlas;
    destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    LG__D3D_CALL(commands, CopyTextureRegion, &destination, 0, 0, 0, &source, NULL);
    lg__d3d12_transition(commands, atlas, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    LG__D3D_CALL(g->device, CreateShaderResourceView, atlas, NULL, lg__d3d12_cpu(g, slot));
    LG__D3D_RELEASE(frame->atlas);
    frame->atlas = atlas;
    frame->font_context = lg__current;
    frame->pixels = font->pixels;
    frame->version = font->version;
    frame->font_w = font->width;
    frame->font_h = font->height;
    return 1;
}

LGDEF int lg_d3d12_prepare(lg_d3d12 *g, unsigned int slot, ID3D12GraphicsCommandList *commands) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__d3d12_frame *frame;
    size_t vertices, indices;
    if (!g || slot >= g->slots || !commands || LG__D3D_CALL0(commands, GetType) != D3D12_COMMAND_LIST_TYPE_DIRECT) return 0;
    frame = &g->frames[slot];
    frame->commands = NULL;
    if (!draw->cmd_count) return 1;
    if (!font->pixels || font->width < 1 || font->height < 1 ||
        font->width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION || font->height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        (size_t)draw->vertex_count > UINT_MAX / sizeof *draw->vertices ||
        (size_t)draw->index_count > UINT_MAX / sizeof *draw->indices) return 0;
    vertices = (size_t)draw->vertex_count * sizeof *draw->vertices;
    indices = (size_t)draw->index_count * sizeof *draw->indices;
    if (vertices > SIZE_MAX - indices ||
        !lg__d3d12_resize(g, &frame->geometry, vertices + indices) ||
        !lg__d3d12_atlas(g, slot, commands, font)) return 0;
    memcpy(frame->geometry.map, draw->vertices, vertices);
    memcpy(frame->geometry.map + vertices, draw->indices, indices);
    frame->commands = commands;
    frame->context = lg__current;
    frame->frame = lg__c.frame;
    return 1;
}

LGDEF void lg_d3d12_render(lg_d3d12 *g, unsigned int slot, ID3D12GraphicsCommandList *commands, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    lg__d3d12_frame *frame;
    D3D12_VIEWPORT viewport;
    D3D12_VERTEX_BUFFER_VIEW vertices;
    D3D12_INDEX_BUFFER_VIEW indices;
    float scale[2];
    int i;
    if (!g || slot >= g->slots || !commands || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        !(lg__c.w > 0) || !(lg__c.h > 0) || !draw->cmd_count) return;
    frame = &g->frames[slot];
    if (frame->commands != commands || frame->context != lg__current || frame->frame != lg__c.frame) return;
    memset(&viewport, 0, sizeof viewport);
    viewport.Width = (float)width;
    viewport.Height = (float)height;
    viewport.MaxDepth = 1.0f;
    vertices.BufferLocation = LG__D3D_CALL0(frame->geometry.resource, GetGPUVirtualAddress);
    vertices.SizeInBytes = (UINT)draw->vertex_count * (UINT)sizeof *draw->vertices;
    vertices.StrideInBytes = sizeof *draw->vertices;
    indices.BufferLocation = vertices.BufferLocation + vertices.SizeInBytes;
    indices.SizeInBytes = (UINT)draw->index_count * (UINT)sizeof *draw->indices;
    indices.Format = DXGI_FORMAT_R32_UINT;
    scale[0] = 2.0f / lg__c.w;
    scale[1] = 2.0f / lg__c.h;
    LG__D3D_CALL(commands, SetPipelineState, g->pipeline);
    LG__D3D_CALL(commands, SetGraphicsRootSignature, g->root);
    LG__D3D_CALL(commands, SetDescriptorHeaps, 1, &g->heap);
    LG__D3D_CALL(commands, RSSetViewports, 1, &viewport);
    LG__D3D_CALL(commands, IASetVertexBuffers, 0, 1, &vertices);
    LG__D3D_CALL(commands, IASetIndexBuffer, &indices);
    LG__D3D_CALL(commands, IASetPrimitiveTopology, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    LG__D3D_CALL(commands, SetGraphicsRoot32BitConstants, 0, 2, scale, 0);
    LG__D3D_CALL(commands, SetGraphicsRoot32BitConstant, 0, 0, 3);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        const lg_d3d12_texture *texture = (const lg_d3d12_texture *)command->texture;
        D3D12_RECT rect;
        int clip[4];
        if (!lg__gpu_clip(command, width, height, clip) || (texture && (texture->owner != g || !texture->resource))) continue;
        rect.left = clip[0]; rect.top = clip[1]; rect.right = clip[2]; rect.bottom = clip[3];
        LG__D3D_CALL(commands, RSSetScissorRects, 1, &rect);
        LG__D3D_CALL(commands, SetGraphicsRoot32BitConstant, 0, texture == NULL, 2);
        LG__D3D_CALL(commands, SetGraphicsRootDescriptorTable, 1, lg__d3d12_gpu(g, texture ? texture->descriptor : slot));
        LG__D3D_CALL(commands, DrawIndexedInstanced, command->index_count, 1, command->first_index, 0, 0);
    }
}

LGDEF void lg_d3d12_discard(lg_d3d12 *g, unsigned int slot) {
    if (!g || slot >= g->slots) return;
    g->frames[slot].commands = NULL;
    g->frames[slot].font_context = NULL;
}

LGDEF lg_d3d12_texture *lg_d3d12_texture_create(lg_d3d12 *g, ID3D12Resource *image,
                                               const D3D12_SHADER_RESOURCE_VIEW_DESC *view) {
    D3D12_RESOURCE_DESC resource;
    UINT i;
    if (!g || !image || (view && view->ViewDimension != D3D12_SRV_DIMENSION_TEXTURE2D)) return NULL;
    resource = lg__d3d12_resource_info(image);
    if (resource.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || resource.SampleDesc.Count != 1 ||
        (resource.DepthOrArraySize != 1 && !view) || (resource.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)) return NULL;
    for (i = 0; i < g->capacity; i++) {
        lg_d3d12_texture *texture = &g->textures[i];
        if (texture->resource) continue;
        texture->resource = image;
        texture->owner = g;
        texture->descriptor = g->slots + i;
        LG__D3D_CALL0(image, AddRef);
        LG__D3D_CALL(g->device, CreateShaderResourceView, image, view, lg__d3d12_cpu(g, texture->descriptor));
        return texture;
    }
    return NULL;
}

LGDEF void lg_d3d12_texture_destroy(lg_d3d12 *g, lg_d3d12_texture *texture) {
    if (!g || !texture || texture->owner != g || !texture->resource) return;
    LG__D3D_RELEASE(texture->resource);
    memset(texture, 0, sizeof *texture);
}
#endif
#undef LG__D3D_IID
#undef LG__D3D_RELEASE
#undef LG__D3D_CALL0
#undef LG__D3D_CALL
#endif
#ifdef LOGUIA_GLFW
/* -------- src/modules/glfw.c */
/* ======================================================================================
   LOGUIA_GLFW: input from a GLFW window
   ====================================================================================== */
#ifndef GLFW_VERSION_MAJOR
#include <GLFW/glfw3.h>
#endif

static lg_context *lg__glfw_owner(GLFWwindow *window) {
    lg_context *ctx;
    for (ctx = &lg__default_context; ctx; ctx = ctx->next) if (ctx->glfw_window == window) return ctx;
    return NULL;
}

static void lg__glfw_button(GLFWwindow *w, int button, int action, int mods) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    (void)mods;
    if (!ctx) return;
    previous = lg_context_set(ctx);
    lg_input_mouse_button(button == GLFW_MOUSE_BUTTON_LEFT ? 0 : button == GLFW_MOUSE_BUTTON_RIGHT ? 1 : 2, action != GLFW_RELEASE);
    lg_context_set(previous);
}
static void lg__glfw_cursor(GLFWwindow *w, double x, double y) {
    lg_context *ctx = lg__glfw_owner(w);
    if (ctx) { ctx->state.mx = (float)x * ctx->glfw_mouse; ctx->state.my = (float)y * ctx->glfw_mouse; }
}
static void lg__glfw_scroll(GLFWwindow *w, double dx, double dy) {
    lg_context *ctx = lg__glfw_owner(w);
    (void)dx;
    if (ctx) ctx->state.wheel += (float)dy;
}
static void lg__glfw_char(GLFWwindow *w, unsigned int cp) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    if (!ctx) return;
    previous = lg_context_set(ctx);
    lg_input_char(cp);
    lg_context_set(previous);
}
static void lg__glfw_key(GLFWwindow *w, int key, int scancode, int action, int mods) {
    lg_context *ctx = lg__glfw_owner(w), *previous;
    int k = LG_KEY_NONE;
    (void)scancode; (void)mods;
    if (!ctx) return;
    switch (key) {
    case GLFW_KEY_LEFT: k = LG_KEY_LEFT; break;         case GLFW_KEY_RIGHT: k = LG_KEY_RIGHT; break;
    case GLFW_KEY_UP: k = LG_KEY_UP; break;             case GLFW_KEY_DOWN: k = LG_KEY_DOWN; break;
    case GLFW_KEY_HOME: k = LG_KEY_HOME; break;         case GLFW_KEY_END: k = LG_KEY_END; break;
    case GLFW_KEY_BACKSPACE: k = LG_KEY_BACKSPACE; break; case GLFW_KEY_DELETE: k = LG_KEY_DELETE; break;
    case GLFW_KEY_ENTER: case GLFW_KEY_KP_ENTER: k = LG_KEY_ENTER; break;
    case GLFW_KEY_TAB: k = LG_KEY_TAB; break;           case GLFW_KEY_ESCAPE: k = LG_KEY_ESCAPE; break;
    case GLFW_KEY_LEFT_SHIFT: case GLFW_KEY_RIGHT_SHIFT: k = LG_KEY_SHIFT; break;
    /* on macOS the Command key does what Ctrl does elsewhere */
    case GLFW_KEY_LEFT_CONTROL: case GLFW_KEY_RIGHT_CONTROL: case GLFW_KEY_LEFT_SUPER: case GLFW_KEY_RIGHT_SUPER: k = LG_KEY_CTRL; break;
    case GLFW_KEY_A: k = LG_KEY_A; break;               case GLFW_KEY_C: k = LG_KEY_C; break;
    case GLFW_KEY_V: k = LG_KEY_V; break;               case GLFW_KEY_X: k = LG_KEY_X; break;
    case GLFW_KEY_Z: k = LG_KEY_Z; break;               case GLFW_KEY_Y: k = LG_KEY_Y; break;
    case GLFW_KEY_SPACE: k = LG_KEY_SPACE; break;
    case GLFW_KEY_PAGE_UP: k = LG_KEY_PAGE_UP; break;   case GLFW_KEY_PAGE_DOWN: k = LG_KEY_PAGE_DOWN; break;
    }
    previous = lg_context_set(ctx);
    lg_input_key(k, action != GLFW_RELEASE);
    lg_context_set(previous);
}
static const char *lg__glfw_get_clip(void *user) { return glfwGetClipboardString((GLFWwindow *)user); }
static void lg__glfw_set_clip(void *user, const char *text) { glfwSetClipboardString((GLFWwindow *)user, text); }

LGDEF void lg_glfw_init(struct GLFWwindow *window) {
    lg_context *old;
    if (!window) {
        lg__current->glfw_window = NULL;
        lg_set_clipboard(NULL, NULL, NULL);
        return;
    }
    old = lg__glfw_owner(window);
    if (old && old != lg__current) {
        old->glfw_window = NULL;
        if (old->state.clip_get == lg__glfw_get_clip && old->state.clip_user == window) {
            old->state.clip_get = NULL;
            old->state.clip_set = NULL;
            old->state.clip_user = NULL;
        }
    }
    lg__current->glfw_window = window;
    lg__current->glfw_time = glfwGetTime();
    lg__current->glfw_mouse = 1;
    glfwSetMouseButtonCallback(window, lg__glfw_button);
    glfwSetCursorPosCallback(window, lg__glfw_cursor);
    glfwSetScrollCallback(window, lg__glfw_scroll);
    glfwSetCharCallback(window, lg__glfw_char);
    glfwSetKeyCallback(window, lg__glfw_key);
    lg_set_clipboard(lg__glfw_get_clip, lg__glfw_set_clip, window);
}
LGDEF void lg_glfw_begin_frame(void) {
    GLFWwindow *window = lg__current->glfw_window;
    int w, h, fw, fh;
    float scale = 1, scale_y = 1;
    double now = glfwGetTime();
    if (!window) return;
    glfwGetWindowSize(window, &w, &h);
    glfwGetFramebufferSize(window, &fw, &fh);
    /* The interface is measured in units that the screen's scale turns into pixels. Some systems
       (Wayland, macOS) already count the window and the mouse in such units, others (X11, Windows)
       count in pixels: dividing the pixel size by the scale gives the same result on all of them. */
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 3)
    glfwGetWindowContentScale(window, &scale, &scale_y);
#else
    if (w > 0) scale = (float)fw / (float)w;
#endif
    (void)scale_y;
    if (scale <= 0) scale = 1;
    lg__current->glfw_mouse = w > 0 ? (float)fw / (float)w / scale : 1;
    lg_set_pixel_scale(scale);
    lg_begin_frame((float)fw / scale, (float)fh / scale, (float)(now - lg__current->glfw_time));
    lg__current->glfw_time = now;
}
#endif
#ifdef LOGUIA_ATSPI
/* -------- src/modules/atspi.c */
/* ======================================================================================
   LOGUIA_ATSPI: screen readers on Linux and BSD
   AT-SPI is how programs there tell screen readers (Orca and others) what they show and let
   them work it. It is spoken over D-Bus, a message bus; below is a small D-Bus client of its
   own, over a Unix socket, so nothing more has to be linked. It only joins the accessibility
   bus once the desktop says assistive technology is on (as other toolkits do): until then it
   costs nothing but one quiet socket.
   ====================================================================================== */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- D-Bus messages, written */
/* Every value is aligned to its own size from the start of the message; numbers are written
   little-endian, which the message's first byte ('l') says. */
typedef struct { unsigned char *p; int n, cap, bad, body; } lg__dw;

static void lg__dw_need(lg__dw *w, int k) {
    int cap;
    unsigned char *q;
    if (w->bad || w->n + k <= w->cap) return;
    for (cap = w->cap ? w->cap : 1024; cap < w->n + k; cap *= 2) ;
    q = (unsigned char *)LOGUIA_REALLOC(w->p, (size_t)cap);
    if (!q) { w->bad = 1; return; }
    w->p = q; w->cap = cap;
}
static void lg__dw_raw(lg__dw *w, const void *d, int k) {
    lg__dw_need(w, k);
    if (w->bad) return;
    memcpy(w->p + w->n, d, (size_t)k);
    w->n += k;
}
static void lg__dw_pad(lg__dw *w, int a) { static const unsigned char zero[8] = {0}; if (w->n % a) lg__dw_raw(w, zero, a - w->n % a); }
static void lg__dw_y(lg__dw *w, int v) { unsigned char b = (unsigned char)v; lg__dw_raw(w, &b, 1); }
static void lg__dw_u(lg__dw *w, unsigned int v) {
    unsigned char b[4];
    b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); b[2] = (unsigned char)(v >> 16); b[3] = (unsigned char)(v >> 24);
    lg__dw_pad(w, 4);
    lg__dw_raw(w, b, 4);
}
static void lg__dw_i(lg__dw *w, int v) { lg__dw_u(w, (unsigned int)v); }
static void lg__dw_n(lg__dw *w, int v) { unsigned char b[2]; b[0] = (unsigned char)v; b[1] = (unsigned char)((unsigned int)v >> 8); lg__dw_pad(w, 2); lg__dw_raw(w, b, 2); }
static void lg__dw_d(lg__dw *w, double v) {
    unsigned char b[8], raw[8];
    int i, little = 1;
    memcpy(raw, &v, 8);
    if (*(unsigned char *)&little) memcpy(b, raw, 8); else for (i = 0; i < 8; i++) b[i] = raw[7 - i];
    lg__dw_pad(w, 8);
    lg__dw_raw(w, b, 8);
}
/* the length of the valid UTF-8 character at s (D-Bus refuses anything else), 0 when it is not one */
static int lg__u8_len(const unsigned char *s) {
    unsigned char a = s[0], b = a ? s[1] : 0;
    if (a < 0x80) return 1;
    if (a >= 0xC2 && a <= 0xDF) return (b & 0xC0) == 0x80 ? 2 : 0;
    if (a >= 0xE0 && a <= 0xEF) {
        if ((a == 0xE0 && b < 0xA0) || (a == 0xED && b > 0x9F) || (b & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return 0;
        return 3;
    }
    if (a >= 0xF0 && a <= 0xF4) {
        if ((a == 0xF0 && b < 0x90) || (a == 0xF4 && b > 0x8F) || (b & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80) return 0;
        return 4;
    }
    return 0;
}
/* a string: its length, its bytes (anything that is not UTF-8 becomes '?') and a zero */
static void lg__dw_sn(lg__dw *w, const char *s, int len) {
    const unsigned char *p = (const unsigned char *)(s ? s : ""), *end;
    int at;
    if (len < 0) len = (int)strlen((const char *)p);
    end = p + len;
    lg__dw_u(w, 0);
    at = w->n;
    while (p < end && *p) {
        int k = lg__u8_len(p);
        if (k == 0 || p + k > end) { lg__dw_y(w, '?'); p++; }
        else { lg__dw_raw(w, p, k); p += k; }
    }
    if (!w->bad) { unsigned int n = (unsigned int)(w->n - at); w->p[at - 4] = (unsigned char)n; w->p[at - 3] = (unsigned char)(n >> 8); w->p[at - 2] = (unsigned char)(n >> 16); w->p[at - 1] = (unsigned char)(n >> 24); }
    lg__dw_y(w, 0);
}
static void lg__dw_s(lg__dw *w, const char *s) { lg__dw_sn(w, s, -1); }
static void lg__dw_g(lg__dw *w, const char *sig) { int n = (int)strlen(sig); lg__dw_y(w, n); lg__dw_raw(w, sig, n + 1); }
/* an array: its length is known only at its end */
static int lg__dw_array(lg__dw *w, int align, int *start) { int at; lg__dw_u(w, 0); at = w->n; lg__dw_pad(w, align); *start = w->n; return at; }
static void lg__dw_array_end(lg__dw *w, int at, int start) {
    unsigned int n = (unsigned int)(w->n - start);
    if (w->bad) return;
    w->p[at - 4] = (unsigned char)n; w->p[at - 3] = (unsigned char)(n >> 8); w->p[at - 2] = (unsigned char)(n >> 16); w->p[at - 1] = (unsigned char)(n >> 24);
}
static void lg__dw_field(lg__dw *w, int code, const char *type, const char *s, unsigned int u) {
    lg__dw_pad(w, 8);
    lg__dw_y(w, code);
    lg__dw_g(w, type);
    if (*type == 'u') lg__dw_u(w, u); else if (*type == 'g') lg__dw_g(w, s); else lg__dw_s(w, s);
}
enum { LG__DB_CALL = 1, LG__DB_RETURN, LG__DB_ERROR, LG__DB_SIGNAL };
/* the message's header; the body follows, then lg__dw_done */
static void lg__dw_begin(lg__dw *w, int type, int flags, unsigned int serial, const char *path, const char *iface,
                         const char *member, const char *error, unsigned int reply, const char *dest, const char *sig) {
    int at, start;
    w->n = 0; w->bad = 0;
    lg__dw_y(w, 'l'); lg__dw_y(w, type); lg__dw_y(w, flags); lg__dw_y(w, 1);
    lg__dw_u(w, 0);                                 /* the body's length, filled in at the end */
    lg__dw_u(w, serial);
    at = lg__dw_array(w, 8, &start);
    if (path) lg__dw_field(w, 1, "o", path, 0);
    if (iface) lg__dw_field(w, 2, "s", iface, 0);
    if (member) lg__dw_field(w, 3, "s", member, 0);
    if (error) lg__dw_field(w, 4, "s", error, 0);
    if (reply) lg__dw_field(w, 5, "u", 0, reply);
    if (dest) lg__dw_field(w, 6, "s", dest, 0);
    if (sig && *sig) lg__dw_field(w, 8, "g", sig, 0);
    lg__dw_array_end(w, at, start);
    lg__dw_pad(w, 8);
    w->body = w->n;
}
static void lg__dw_done(lg__dw *w) {
    unsigned int n = (unsigned int)(w->n - w->body);
    if (w->bad) return;
    w->p[4] = (unsigned char)n; w->p[5] = (unsigned char)(n >> 8); w->p[6] = (unsigned char)(n >> 16); w->p[7] = (unsigned char)(n >> 24);
}

/* ---------------------------------------------------------------- D-Bus messages, read */
typedef struct { const unsigned char *p; int n, at, bad, big; } lg__dr;

static void lg__dr_pad(lg__dr *r, int a) { while (r->at % a) r->at++; if (r->at > r->n) r->bad = 1; }
static int lg__dr_y(lg__dr *r) { if (r->at >= r->n) { r->bad = 1; return 0; } return r->p[r->at++]; }
static unsigned int lg__dr_u(lg__dr *r) {
    const unsigned char *b;
    lg__dr_pad(r, 4);
    if (r->bad || r->at + 4 > r->n) { r->bad = 1; return 0; }
    b = r->p + r->at; r->at += 4;
    return r->big ? (unsigned int)b[0] << 24 | (unsigned int)b[1] << 16 | (unsigned int)b[2] << 8 | b[3]
                  : (unsigned int)b[3] << 24 | (unsigned int)b[2] << 16 | (unsigned int)b[1] << 8 | b[0];
}
static int lg__dr_i(lg__dr *r) { return (int)lg__dr_u(r); }
static double lg__dr_d(lg__dr *r) {
    unsigned char b[8];
    double v;
    int i, little = 1, swap;
    lg__dr_pad(r, 8);
    if (r->bad || r->at + 8 > r->n) { r->bad = 1; return 0; }
    swap = r->big == !!*(unsigned char *)&little;
    for (i = 0; i < 8; i++) b[i] = r->p[r->at + (swap ? 7 - i : i)];
    r->at += 8;
    memcpy(&v, b, 8);
    return v;
}
static const char *lg__dr_s(lg__dr *r) {        /* strings arrive with their zero: they are used where they are */
    unsigned int n = lg__dr_u(r);
    const char *s;
    if (r->bad || r->at >= r->n || n > (unsigned int)(r->n - r->at - 1) || r->p[r->at + n]) { r->bad = 1; return ""; }
    s = (const char *)r->p + r->at;
    r->at += (int)n + 1;
    return s;
}
static const char *lg__dr_g(lg__dr *r) {
    int n = lg__dr_y(r);
    const char *s;
    if (r->bad || r->at + n + 1 > r->n || r->p[r->at + n]) { r->bad = 1; return ""; }
    s = (const char *)r->p + r->at;
    r->at += n + 1;
    return s;
}
/* past one whole type of a signature: "a{sv}" -> "" */
static const char *lg__sig_next(const char *s) {
    int depth = 0;
    do {
        if (!*s) return s;
        if (*s == '(' || *s == '{') depth++;
        else if (*s == ')' || *s == '}') depth--;
        else if (*s == 'a') { s++; continue; }
        s++;
    } while (depth > 0);
    return s;
}
static int lg__sig_align(char t) {
    switch (t) { case 'y': case 'g': case 'v': return 1; case 'n': case 'q': return 2;
                 case 'x': case 't': case 'd': case '(': case '{': return 8; default: return 4; }
}
static void lg__dr_skip(lg__dr *r, const char **sig, int depth) {
    char t = **sig;
    if (r->bad || depth > 32) { r->bad = 1; return; }
    (*sig)++;
    switch (t) {
    case 'y': lg__dr_y(r); break;
    case 'b': case 'u': case 'i': case 'h': lg__dr_u(r); break;
    case 'n': case 'q': lg__dr_pad(r, 2); r->at += 2; break;
    case 'x': case 't': case 'd': lg__dr_pad(r, 8); r->at += 8; break;
    case 's': case 'o': lg__dr_s(r); break;
    case 'g': lg__dr_g(r); break;
    case 'v': { const char *vs = lg__dr_g(r); lg__dr_skip(r, &vs, depth + 1); break; }
    case 'a': {
        unsigned int n = lg__dr_u(r);
        lg__dr_pad(r, lg__sig_align(**sig));
        if (n > (unsigned int)(r->n - r->at)) r->bad = 1; else r->at += (int)n;
        *sig = lg__sig_next(*sig);
        break;
    }
    case '(': case '{':
        lg__dr_pad(r, 8);
        while (**sig && **sig != ')' && **sig != '}' && !r->bad) lg__dr_skip(r, sig, depth + 1);
        if (**sig) (*sig)++;
        break;
    default: r->bad = 1;
    }
    if (r->at > r->n) r->bad = 1;
}
typedef struct {
    int type, flags;
    unsigned int serial, reply;
    const char *path, *iface, *member, *error, *sender, *sig;
    lg__dr body;
} lg__dmsg;
/* how long the message at p is, once its first 16 bytes are there: 0 when they are not yet */
static int lg__dmsg_len(const unsigned char *p, int n) {
    unsigned int body, fields;
    int big;
    if (n < 16) return 0;
    big = p[0] == 'B';
    body = big ? (unsigned int)p[4] << 24 | (unsigned int)p[5] << 16 | (unsigned int)p[6] << 8 | p[7] : (unsigned int)p[7] << 24 | (unsigned int)p[6] << 16 | (unsigned int)p[5] << 8 | p[4];
    fields = big ? (unsigned int)p[12] << 24 | (unsigned int)p[13] << 16 | (unsigned int)p[14] << 8 | p[15] : (unsigned int)p[15] << 24 | (unsigned int)p[14] << 16 | (unsigned int)p[13] << 8 | p[12];
    if (body > (1u << 27) || fields > (1u << 26)) return -1;            /* D-Bus's own limit is 128 MiB */
    return (int)(16 + ((fields + 7) & ~7u) + body);
}
static int lg__dmsg_parse(const unsigned char *p, int n, lg__dmsg *m) {
    lg__dr r;
    unsigned int body, fields;
    int end;
    memset(m, 0, sizeof *m);
    if (n < 16 || (p[0] != 'l' && p[0] != 'B')) return 0;
    r.p = p; r.n = n; r.at = 4; r.bad = 0; r.big = p[0] == 'B';
    m->type = p[1]; m->flags = p[2];
    body = lg__dr_u(&r);
    m->serial = lg__dr_u(&r);
    fields = lg__dr_u(&r);
    end = r.at + (int)fields;
    if (end > n) return 0;
    while (r.at < end && !r.bad) {
        int code;
        const char *t;
        lg__dr_pad(&r, 8);
        code = lg__dr_y(&r);
        t = lg__dr_g(&r);
        if (code == 1 && !strcmp(t, "o")) m->path = lg__dr_s(&r);
        else if (code == 2 && !strcmp(t, "s")) m->iface = lg__dr_s(&r);
        else if (code == 3 && !strcmp(t, "s")) m->member = lg__dr_s(&r);
        else if (code == 4 && !strcmp(t, "s")) m->error = lg__dr_s(&r);
        else if (code == 5 && !strcmp(t, "u")) m->reply = lg__dr_u(&r);
        else if (code == 7 && !strcmp(t, "s")) m->sender = lg__dr_s(&r);
        else if (code == 8 && !strcmp(t, "g")) m->sig = lg__dr_g(&r);
        else lg__dr_skip(&r, &t, 0);
    }
    lg__dr_pad(&r, 8);
    if (r.bad || r.at + (int)body > n) return 0;
    m->body = r;
    m->body.n = r.at + (int)body;
    if (!m->sig) m->sig = "";
    return 1;
}

/* ---------------------------------------------------------------- a connection to a bus */
typedef struct {
    int fd;
    unsigned int serial;
    unsigned char *in;
    int nin, capin;
    char name[128];                 /* the name the bus gave us */
} lg__dconn;

static int lg__dc_socket(const char *addr) {
    /* "unix:path=/run/user/1000/bus" or "unix:abstract=/tmp/dbus-x,guid=...", several split by ';' */
    while (addr && *addr) {
        const char *end = strchr(addr, ';');
        int len = end ? (int)(end - addr) : (int)strlen(addr);
        if (len > 5 && !strncmp(addr, "unix:", 5)) {
            struct sockaddr_un sa;
            const char *p = addr + 5, *stop = addr + len;
            int abstract = -1, n = 0, fd;
            memset(&sa, 0, sizeof sa);
            sa.sun_family = AF_UNIX;
            while (p < stop) {
                const char *e = p;
                while (e < stop && *e != ',') e++;
                if (e - p > 5 && !strncmp(p, "path=", 5)) { abstract = 0; p += 5; }
                else if (e - p > 9 && !strncmp(p, "abstract=", 9)) { abstract = 1; p += 9; }
                else { p = e + 1; continue; }
                n = abstract;
                while (p < e && n < (int)sizeof sa.sun_path - 1) {        /* %2f and the like are escaped bytes */
                    int c = *p++;
                    if (c == '%' && e - p >= 2) {
                        int hi = p[0], lo = p[1], v = 0, k;
                        for (k = 0; k < 2; k++) {
                            int ch = k ? lo : hi;
                            v = v * 16 + (ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : 0);
                        }
                        c = v; p += 2;
                    }
                    sa.sun_path[n++] = (char)c;
                }
                p = e + 1;
            }
            if (abstract >= 0) {
                fd = socket(AF_UNIX, SOCK_STREAM, 0);
                if (fd >= 0) {
                    fcntl(fd, F_SETFD, FD_CLOEXEC);
                    if (connect(fd, (struct sockaddr *)&sa, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + (size_t)n + (abstract ? 0 : 1))) == 0) return fd;
                    close(fd);
                }
            }
        }
        addr = end ? end + 1 : 0;
    }
    return -1;
}
static int lg__dc_write(int fd, const void *data, int n) {
    const char *p = (const char *)data;
    while (n > 0) {
        ssize_t k = send(fd, p, (size_t)n, MSG_NOSIGNAL);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0 && errno == EAGAIN) { struct pollfd pf; pf.fd = fd; pf.events = POLLOUT; if (poll(&pf, 1, 1000) <= 0) return 0; continue; }
        if (k <= 0) return 0;
        p += k; n -= (int)k;
    }
    return 1;
}
/* reads what is there; wait_ms: how long to wait for something. -1 when the bus went away */
static int lg__dc_fill(lg__dconn *c, int wait_ms) {
    struct pollfd pf;
    ssize_t k;
    if (c->fd < 0) return -1;
    pf.fd = c->fd; pf.events = POLLIN;
    if (poll(&pf, 1, wait_ms) <= 0) return 0;
    if (c->nin + 65536 > c->capin) {
        int cap = c->capin ? c->capin : 65536;
        unsigned char *q;
        while (cap < c->nin + 65536) cap *= 2;
        q = (unsigned char *)LOGUIA_REALLOC(c->in, (size_t)cap);
        if (!q) return -1;
        c->in = q; c->capin = cap;
    }
    k = recv(c->fd, c->in + c->nin, 65536, MSG_DONTWAIT);
    if (k == 0 || (k < 0 && errno != EAGAIN && errno != EINTR)) return -1;
    if (k > 0) c->nin += (int)k;
    return 1;
}
/* the first whole message waiting, or 0; *len: how many bytes to drop once it is dealt with */
static int lg__dc_next(lg__dconn *c, lg__dmsg *m, int *len) {
    int n = lg__dmsg_len(c->in, c->nin);
    if (n < 0) { c->nin = 0; return 0; }
    if (n == 0 || n > c->nin) return 0;
    *len = n;
    if (!lg__dmsg_parse(c->in, n, m)) { memset(m, 0, sizeof *m); m->type = 0; }
    return 1;
}
static void lg__dc_drop(lg__dconn *c, int len) {
    if (len >= c->nin) c->nin = 0;
    else { memmove(c->in, c->in + len, (size_t)(c->nin - len)); c->nin -= len; }
}
static void lg__dc_close(lg__dconn *c) {
    if (c->fd >= 0) close(c->fd);
    LOGUIA_FREE(c->in);
    memset(c, 0, sizeof *c);
    c->fd = -1;
}
static int lg__dc_send(lg__dconn *c, lg__dw *w) {
    lg__dw_done(w);
    if (w->bad || c->fd < 0) return 0;
    if (!lg__dc_write(c->fd, w->p, w->n)) { lg__dc_close(c); return 0; }
    return 1;
}
/* waits (at most two seconds) for the reply to `serial`: 1 with it in m, to be dropped with *len after */
static int lg__dc_wait(lg__dconn *c, unsigned int serial, lg__dmsg *m, int *len) {
    int rounds;
    for (rounds = 0; rounds < 40; rounds++) {
        while (lg__dc_next(c, m, len)) {
            if ((m->type == LG__DB_RETURN || m->type == LG__DB_ERROR) && m->reply == serial) return m->type == LG__DB_RETURN ? 1 : (lg__dc_drop(c, *len), 0);
            lg__dc_drop(c, *len);
        }
        if (lg__dc_fill(c, 50) < 0) return 0;
    }
    return 0;
}
/* connects and signs in: "AUTH EXTERNAL" says who we are by our user id, which the bus checks */
static int lg__dc_open(lg__dconn *c, const char *address) {
    char line[160], uid[24], hex[48];
    int n = 0, i, len, k;
    unsigned int u = (unsigned int)getuid();
    lg__dw w;
    lg__dmsg m;
    memset(c, 0, sizeof *c);
    c->fd = lg__dc_socket(address);
    if (c->fd < 0) return 0;
    k = 0; do { uid[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 20);
    for (i = 0; i < k; i++) { static const char digits[] = "0123456789abcdef"; char ch = uid[k - 1 - i]; hex[2 * i] = digits[(ch >> 4) & 15]; hex[2 * i + 1] = digits[ch & 15]; }
    hex[2 * k] = 0;
    memcpy(line, "\0AUTH EXTERNAL ", 15); len = 15;
    memcpy(line + len, hex, (size_t)(2 * k)); len += 2 * k;
    line[len++] = '\r'; line[len++] = '\n';
    if (!lg__dc_write(c->fd, line, len)) { lg__dc_close(c); return 0; }
    while (n < (int)sizeof line - 1) {          /* "OK <the bus's id>\r\n", one byte at a time: nothing more may be read yet */
        struct pollfd pf;
        ssize_t got;
        pf.fd = c->fd; pf.events = POLLIN;
        if (poll(&pf, 1, 2000) <= 0) { lg__dc_close(c); return 0; }
        got = recv(c->fd, line + n, 1, 0);
        if (got <= 0) { lg__dc_close(c); return 0; }
        if (line[n++] == '\n') break;
    }
    if (n < 3 || strncmp(line, "OK", 2) || !lg__dc_write(c->fd, "BEGIN\r\n", 7)) { lg__dc_close(c); return 0; }
    memset(&w, 0, sizeof w);
    lg__dw_begin(&w, LG__DB_CALL, 0, ++c->serial, "/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", 0, 0, "org.freedesktop.DBus", "");
    if (!lg__dc_send(c, &w) || !lg__dc_wait(c, c->serial, &m, &len)) { LOGUIA_FREE(w.p); lg__dc_close(c); return 0; }
    if (!strcmp(m.sig, "s")) { const char *name = lg__dr_s(&m.body); size_t l = strlen(name); if (l < sizeof c->name) memcpy(c->name, name, l + 1); }
    lg__dc_drop(c, len);
    LOGUIA_FREE(w.p);
    return c->name[0] != 0;
}

/* ---------------------------------------------------------------- the bridge */
#define LG__AT_PATH "/org/a11y/atspi/accessible/"
#define LG__AT_ROOT LG__AT_PATH "root"
#define LG__AT_WINDOW LG__AT_PATH "window"
enum { LG__AT_NONE = -5, LG__AT_GONE = -3, LG__AT_APP = -2, LG__AT_FRAME = -1 };      /* objects that are not nodes; NONE: no such child */

static struct {
    lg__dconn session, bus;
    int on;                         /* on the accessibility bus */
    unsigned int status_serial, embed_serial;
    char desktop[128], desktop_path[128];
    char app[128], title[256];
    int app_id;
    float x, y, scale;              /* the window on the screen */
    int active, told_active;
    lg__dw w;
    int *first, *next, *index, cap; /* the children of each node: first[i + 1] (the window's at first[0]), then next[] */
    int nodes;
} lg__at;

static void lg__at_children(void) {
    int n, i, *last;
    const lg_access_node *a = lg_access_nodes(&n);
    if (n + 1 > lg__at.cap) {
        int cap = (n + 1) * 2;
        int *f = (int *)LOGUIA_REALLOC(lg__at.first, (size_t)cap * sizeof(int) * 4);
        if (!f) { lg__at.nodes = 0; return; }
        lg__at.first = f; lg__at.next = f + cap; lg__at.index = f + 2 * cap; lg__at.cap = cap;
    }
    last = lg__at.index + lg__at.cap;           /* the last child found so far, per parent */
    for (i = 0; i <= n; i++) { lg__at.first[i] = -1; last[i] = -1; }
    for (i = 0; i < n; i++) {
        int p = a[i].parent + 1, before = last[p];
        lg__at.next[i] = -1;
        lg__at.index[i] = before >= 0 ? lg__at.index[before] + 1 : 0;
        if (before >= 0) lg__at.next[before] = i; else lg__at.first[p] = i;
        last[p] = i;
    }
    lg__at.nodes = n;
}
static const lg_access_node *lg__at_node(int obj) { return obj >= 0 && obj < lg__at.nodes ? &lg_access_nodes(0)[obj] : 0; }
static void lg__at_path(int obj, char *buf) {
    static const char hex[] = "0123456789abcdef";
    const lg_access_node *a = lg__at_node(obj);
    unsigned int id;
    int i;
    if (!a) { strcpy(buf, obj == LG__AT_APP ? LG__AT_ROOT : LG__AT_WINDOW); return; }
    id = a->id;
    memcpy(buf, LG__AT_PATH "n", sizeof LG__AT_PATH);
    for (i = 0; i < 8; i++) buf[sizeof LG__AT_PATH + i] = hex[(id >> (28 - 4 * i)) & 15];
    buf[sizeof LG__AT_PATH + 8] = 0;
}
static void lg__at_id_path(unsigned int id, char *buf) {
    static const char hex[] = "0123456789abcdef";
    int i;
    memcpy(buf, LG__AT_PATH "n", sizeof LG__AT_PATH);
    for (i = 0; i < 8; i++) buf[sizeof LG__AT_PATH + i] = hex[(id >> (28 - 4 * i)) & 15];
    buf[sizeof LG__AT_PATH + 8] = 0;
}
static int lg__at_obj(const char *path) {
    unsigned int id = 0;
    int i;
    if (!path) return LG__AT_GONE;
    if (!strcmp(path, LG__AT_ROOT)) return LG__AT_APP;
    if (!strcmp(path, LG__AT_WINDOW)) return LG__AT_FRAME;
    if (strncmp(path, LG__AT_PATH "n", sizeof LG__AT_PATH) || strlen(path) != sizeof LG__AT_PATH + 8) return LG__AT_GONE;
    for (i = 0; i < 8; i++) {
        char ch = path[sizeof LG__AT_PATH + i];
        id = id * 16 + (unsigned int)(ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0);
    }
    i = lg_access_find(id);
    return i >= 0 && i < lg__at.nodes ? i : LG__AT_GONE;
}
static void lg__at_ref(lg__dw *w, int obj) {          /* (so): who holds the object, and its path */
    char path[96];
    lg__dw_pad(w, 8);
    if (obj == LG__AT_GONE) { lg__dw_s(w, ""); lg__dw_s(w, "/org/a11y/atspi/null"); return; }
    if (obj < LG__AT_APP) { lg__dw_s(w, lg__at.desktop); lg__dw_s(w, lg__at.desktop_path); return; }      /* the desktop, above us */
    lg__at_path(obj, path);
    lg__dw_s(w, lg__at.bus.name);
    lg__dw_s(w, path);
}
#define LG__AT_DESKTOP (-4)
static int lg__at_parent(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return LG__AT_DESKTOP;
    if (obj == LG__AT_FRAME) return LG__AT_APP;
    return a && a->parent >= 0 ? a->parent : LG__AT_FRAME;
}
static int lg__at_first_child(int obj) {
    int f = -1;
    if (obj == LG__AT_APP) return LG__AT_FRAME;
    if (obj == LG__AT_FRAME && lg__at.nodes) f = lg__at.first[0];
    else if (obj >= 0 && obj < lg__at.nodes) f = lg__at.first[obj + 1];
    return f >= 0 ? f : LG__AT_NONE;
}
static int lg__at_next_child(int obj, int child) { return obj == LG__AT_APP || child < 0 || lg__at.next[child] < 0 ? LG__AT_NONE : lg__at.next[child]; }
static int lg__at_count(int obj) { int n = 0, k; for (k = lg__at_first_child(obj); k != LG__AT_NONE; k = lg__at_next_child(obj, k)) n++; return n; }

/* AT-SPI's numbers for what things are */
static unsigned int lg__at_role(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return 75;           /* application */
    if (!a) return 23;                          /* frame */
    switch (a->role) {
    case LG_ROLE_WINDOW: return a->name[0] ? 28 : 39;     /* internal frame; panel for a window without a title */
    case LG_ROLE_DIALOG: return 16;          case LG_ROLE_PANEL: return 49;       case LG_ROLE_GROUP: return 39;
    case LG_ROLE_TOOLBAR: return 63;         case LG_ROLE_STATUS: return 54;      case LG_ROLE_LABEL: return 29;
    case LG_ROLE_HEADING: return 83;         case LG_ROLE_LINK: return 88;        case LG_ROLE_IMAGE: return 27;
    case LG_ROLE_SEPARATOR: return 50;       case LG_ROLE_BUTTON: return 43;      case LG_ROLE_TOGGLE_BUTTON: return 62;
    case LG_ROLE_CHECKBOX: return 7;         case LG_ROLE_RADIO: return 44;       case LG_ROLE_SLIDER: return 51;
    case LG_ROLE_PROGRESS: return 42;        case LG_ROLE_TEXT_FIELD: return 79;  case LG_ROLE_PASSWORD_FIELD: return 40;
    case LG_ROLE_TEXT_EDITOR: return 61;     case LG_ROLE_COMBO_BOX: return 11;   case LG_ROLE_LIST: return 31;
    case LG_ROLE_LIST_ITEM: return 32;       case LG_ROLE_MENU_BAR: return 34;    case LG_ROLE_MENU: return 33;
    case LG_ROLE_MENU_ITEM: return 35;       case LG_ROLE_CHECK_MENU_ITEM: return 8; case LG_ROLE_POPUP: return 41;
    case LG_ROLE_TOOLTIP: return 64;         case LG_ROLE_TAB_LIST: return 38;    case LG_ROLE_TAB: return 37;
    case LG_ROLE_TABLE: return 55;           case LG_ROLE_CELL: return 56;        case LG_ROLE_COLUMN_HEADER: return 57;
    case LG_ROLE_TREE: return 65;            case LG_ROLE_TREE_ITEM: return 91;   case LG_ROLE_EXPANDER: return 62;
    case LG_ROLE_DOCUMENT: return 82;        case LG_ROLE_SPIN_BUTTON: return 52; case LG_ROLE_SPLITTER: return 53;
    default: return 39;
    }
}
static const char *lg__at_role_name(unsigned int role) {
    switch (role) {
    case 7: return "check box";       case 8: return "check menu item";   case 11: return "combo box";     case 16: return "dialog";
    case 23: return "frame";          case 27: return "image";            case 28: return "internal frame"; case 29: return "label";
    case 31: return "list";           case 32: return "list item";        case 33: return "menu";          case 34: return "menu bar";
    case 35: return "menu item";      case 37: return "page tab";         case 38: return "page tab list"; case 39: return "panel";
    case 40: return "password text";  case 41: return "popup menu";       case 42: return "progress bar";  case 43: return "push button";
    case 44: return "radio button";   case 49: return "scroll pane";      case 50: return "separator";     case 51: return "slider";
    case 52: return "spin button";    case 53: return "split pane";
    case 54: return "status bar";     case 55: return "table";            case 56: return "table cell";    case 57: return "table column header";
    case 61: return "text";           case 62: return "toggle button";    case 63: return "tool bar";      case 64: return "tool tip";
    case 65: return "tree";           case 75: return "application";      case 79: return "entry";         case 82: return "document frame";
    case 83: return "heading";        case 88: return "link";             case 91: return "tree item";
    default: return "unknown";
    }
}
static int lg__at_is_text(const lg_access_node *a) {
    return a && (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR ||
                 a->role == LG_ROLE_LABEL || a->role == LG_ROLE_HEADING || a->role == LG_ROLE_LINK || a->role == LG_ROLE_STATUS);
}
static int lg__at_has_value(const lg_access_node *a) {
    return a && (a->role == LG_ROLE_SLIDER || a->role == LG_ROLE_PROGRESS ||
                 a->role == LG_ROLE_SPIN_BUTTON || a->role == LG_ROLE_SPLITTER);
}
static const char *lg__at_text(const lg_access_node *a) {      /* what the Text interface reads */
    if (!a) return "";
    return a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR ? a->text : a->name;
}
static int lg__at_acts(const lg_access_node *a) {
    return a && (a->state & LG_ACCESS_FOCUSABLE) && !(a->state & LG_ACCESS_DISABLED);
}
static const char *lg__at_name(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return lg__at.app;
    if (!a) return lg__at.title;
    if (!a->name[0] && a->role == LG_ROLE_COMBO_BOX) return a->text;
    return a->name;
}
/* the states, as AT-SPI numbers them: two words of bits */
static void lg__at_states(int obj, unsigned int bits[2]) {
    const lg_access_node *a = lg__at_node(obj);
    int s, k;
    static const int map[][2] = {
        { LG_ACCESS_FOCUSABLE, 11 }, { LG_ACCESS_FOCUSED, 12 }, { LG_ACCESS_CHECKABLE, 41 }, { LG_ACCESS_CHECKED, 4 },
        { LG_ACCESS_SELECTABLE, 22 }, { LG_ACCESS_SELECTED, 23 }, { LG_ACCESS_EXPANDABLE, 9 }, { LG_ACCESS_EXPANDED, 10 },
        { LG_ACCESS_EDITABLE, 7 }, { LG_ACCESS_MULTILINE, 17 }, { LG_ACCESS_READ_ONLY, 43 }, { LG_ACCESS_HAS_POPUP, 42 },
        { LG_ACCESS_ACTIVE, 1 }, { LG_ACCESS_PRESSED, 20 }, { LG_ACCESS_MODAL, 16 }, { LG_ACCESS_REQUIRED, 33 },
        { LG_ACCESS_INVALID, 36 }, { LG_ACCESS_BUSY, 3 }
    };
    bits[0] = bits[1] = 0;
#define LG__AT_SET(n) (bits[(n) / 32] |= 1u << ((n) % 32))
    if (obj == LG__AT_APP) return;
    if (!a) {
        LG__AT_SET(8); LG__AT_SET(24); LG__AT_SET(25); LG__AT_SET(30); LG__AT_SET(21);
        if (lg__at.active) LG__AT_SET(1);
        return;
    }
    s = a->state;
    for (k = 0; k < (int)(sizeof map / sizeof map[0]); k++) if (s & map[k][0]) LG__AT_SET(map[k][1]);
    if (!(s & LG_ACCESS_DISABLED)) { LG__AT_SET(8); LG__AT_SET(24); }          /* enabled, sensitive */
    if (!(s & LG_ACCESS_HIDDEN)) { LG__AT_SET(30); if (!(s & LG_ACCESS_OFFSCREEN)) LG__AT_SET(25); }   /* visible, showing */
    if ((s & LG_ACCESS_EXPANDABLE) && !(s & LG_ACCESS_EXPANDED)) LG__AT_SET(5);       /* collapsed */
    if (lg__at_is_text(a) && a->role != LG_ROLE_PASSWORD_FIELD) LG__AT_SET(38);       /* its text can be selected */
    if (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD) LG__AT_SET(26);   /* one line */
    if (a->role == LG_ROLE_SLIDER || a->role == LG_ROLE_PROGRESS || a->role == LG_ROLE_TAB_LIST || a->role == LG_ROLE_MENU_BAR) LG__AT_SET(14);
    if (a->role == LG_ROLE_WINDOW || a->role == LG_ROLE_DIALOG) LG__AT_SET(21);       /* resizable */
#undef LG__AT_SET
}
/* where an object is, in screen pixels (coords 0), in the window's (1), or in its parent's (2) */
static void lg__at_extents(int obj, unsigned int coords, int *x, int *y, int *w, int *h) {
    const lg_access_node *a = lg__at_node(obj);
    float s = lg__at.scale > 0 ? lg__at.scale : 1, fx, fy, fw, fh;
    if (!a) { fx = 0; fy = 0; fw = lg__c.w; fh = lg__c.h; }
    else { fx = a->x; fy = a->y; fw = a->w; fh = a->h; }
    *x = (int)(fx * s); *y = (int)(fy * s); *w = (int)(fw * s + 0.5f); *h = (int)(fh * s + 0.5f);
    if (obj == LG__AT_APP) { *x = *y = 0; *w = *h = 0; return; }
    if (coords == 0) { *x += (int)lg__at.x; *y += (int)lg__at.y; }
    else if (coords == 2 && a && a->parent >= 0) {
        const lg_access_node *p = lg__at_node(a->parent);
        if (p) { *x -= (int)(p->x * s); *y -= (int)(p->y * s); }
    }
}

static void lg__at_reply(const lg__dmsg *m, const char *sig) {
    lg__dw_begin(&lg__at.w, LG__DB_RETURN, 1, ++lg__at.bus.serial, 0, 0, 0, 0, m->serial, m->sender, sig);
}
static void lg__at_send(void) { lg__dc_send(&lg__at.bus, &lg__at.w); }
static void lg__at_fail(const lg__dmsg *m, const char *error, const char *text) {
    lg__dw_begin(&lg__at.w, LG__DB_ERROR, 1, ++lg__at.bus.serial, 0, 0, 0, error, m->serial, m->sender, "s");
    lg__dw_s(&lg__at.w, text);
    lg__at_send();
}
static void lg__at_bool(const lg__dmsg *m, int v) { lg__at_reply(m, "b"); lg__dw_u(&lg__at.w, v != 0); lg__at_send(); }
static void lg__at_int(const lg__dmsg *m, int v) { lg__at_reply(m, "i"); lg__dw_i(&lg__at.w, v); lg__at_send(); }
static void lg__at_str(const lg__dmsg *m, const char *s) { lg__at_reply(m, "s"); lg__dw_s(&lg__at.w, s); lg__at_send(); }

/* a property's value as a variant; 0 when there is no such property */
static int lg__at_prop(int obj, const char *iface, const char *name) {
    lg__dw *w = &lg__at.w;
    const lg_access_node *a = lg__at_node(obj);
    if (!strcmp(iface, "org.a11y.atspi.Accessible")) {
        if (!strcmp(name, "Name")) { lg__dw_g(w, "s"); lg__dw_s(w, lg__at_name(obj)); }
        else if (!strcmp(name, "Description")) { lg__dw_g(w, "s"); lg__dw_s(w, a ? a->description : ""); }
        else if (!strcmp(name, "Parent")) { lg__dw_g(w, "(so)"); lg__at_ref(w, lg__at_parent(obj)); }
        else if (!strcmp(name, "ChildCount")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__at_count(obj)); }
        else if (!strcmp(name, "Locale")) { const char *l = getenv("LANG"); lg__dw_g(w, "s"); lg__dw_s(w, l ? l : ""); }
        else if (!strcmp(name, "AccessibleId")) { char p[96]; lg__at_path(obj, p); lg__dw_g(w, "s"); lg__dw_s(w, p + sizeof LG__AT_PATH - 1); }
        else if (!strcmp(name, "HelpText")) { lg__dw_g(w, "s"); lg__dw_s(w, ""); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Application") && obj == LG__AT_APP) {
        if (!strcmp(name, "ToolkitName")) { lg__dw_g(w, "s"); lg__dw_s(w, "Loguia"); }
        else if (!strcmp(name, "Version") || !strcmp(name, "ToolkitVersion")) { lg__dw_g(w, "s"); lg__dw_s(w, LOGUIA_VERSION); }
        else if (!strcmp(name, "AtspiVersion")) { lg__dw_g(w, "s"); lg__dw_s(w, "2.1"); }
        else if (!strcmp(name, "Id")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__at.app_id); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Value") && a) {
        double v = !strcmp(name, "MinimumValue") ? a->min : !strcmp(name, "MaximumValue") ? a->max :
                   !strcmp(name, "MinimumIncrement") ? a->step : a->value;
        if (!strcmp(name, "Text")) { lg__dw_g(w, "s"); lg__dw_s(w, a->text); return 1; }
        if (strcmp(name, "MinimumValue") && strcmp(name, "MaximumValue") && strcmp(name, "MinimumIncrement") && strcmp(name, "CurrentValue")) return 0;
        lg__dw_g(w, "d"); lg__dw_d(w, v);
    } else if (!strcmp(iface, "org.a11y.atspi.Text") && lg__at_is_text(a)) {
        const char *t = lg__at_text(a);
        if (!strcmp(name, "CharacterCount")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__ax_chars(t, (int)strlen(t))); }
        else if (!strcmp(name, "CaretOffset")) { lg__dw_g(w, "i"); lg__dw_i(w, (a->state & LG_ACCESS_FOCUSED) ? a->caret : 0); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Action") && !strcmp(name, "NActions")) {
        lg__dw_g(w, "i"); lg__dw_i(w, lg__at_acts(a));
    } else return 0;
    return 1;
}
static void lg__at_props(const lg__dmsg *m, int obj, const char *iface) {      /* Properties.GetAll */
    static const char *const accessible[] = { "Name", "Description", "Parent", "ChildCount", "Locale", "AccessibleId", "HelpText", 0 };
    static const char *const application[] = { "ToolkitName", "Version", "ToolkitVersion", "AtspiVersion", "Id", 0 };
    static const char *const value[] = { "MinimumValue", "MaximumValue", "MinimumIncrement", "CurrentValue", "Text", 0 };
    static const char *const text[] = { "CharacterCount", "CaretOffset", 0 };
    static const char *const action[] = { "NActions", 0 };
    const char *const *names = !strcmp(iface, "org.a11y.atspi.Accessible") ? accessible : !strcmp(iface, "org.a11y.atspi.Application") ? application :
                               !strcmp(iface, "org.a11y.atspi.Value") ? value : !strcmp(iface, "org.a11y.atspi.Text") ? text :
                               !strcmp(iface, "org.a11y.atspi.Action") ? action : 0;
    int at, start, k;
    lg__at_reply(m, "a{sv}");
    at = lg__dw_array(&lg__at.w, 8, &start);
    for (k = 0; names && names[k]; k++) {
        int before = lg__at.w.n;
        lg__dw_pad(&lg__at.w, 8);
        lg__dw_s(&lg__at.w, names[k]);
        if (!lg__at_prop(obj, iface, names[k])) lg__at.w.n = before;       /* not for this object: left out */
    }
    lg__dw_array_end(&lg__at.w, at, start);
    lg__at_send();
}

/* ---- text: units of it around an offset, for reading by character, word, sentence or line */
static void lg__at_unit(const char *t, int at, int kind, int *a, int *b) {
    int len = (int)strlen(t), i;
    if (at > len) at = len;
    if (kind == 0) { *a = at; *b = at < len ? lg__next_char(t, at, len) : at; return; }
    if (kind == 3) {                                    /* a line, with its line break */
        *a = lg__line_start(t, at); *b = lg__line_end(t, at, len);
        if (*b < len) (*b)++;
        return;
    }
    if (kind == 1) {                                    /* a word, with the spaces after it */
        i = at;
        while (i > 0 && t[i - 1] != ' ' && t[i - 1] != '\n' && t[i - 1] != '\t') i--;
        *a = i;
        i = at;
        while (i < len && t[i] != ' ' && t[i] != '\n' && t[i] != '\t') i++;
        while (i < len && (t[i] == ' ' || t[i] == '\t')) i++;
        *b = i;
        return;
    }
    i = at;                                             /* a sentence: up to . ! or ? and the spaces after */
    while (i > 0 && !((t[i - 1] == ' ' || t[i - 1] == '\n') && i > 1 && (t[i - 2] == '.' || t[i - 2] == '!' || t[i - 2] == '?'))) i--;
    *a = i;
    i = at;
    while (i < len && t[i] != '.' && t[i] != '!' && t[i] != '?') i++;
    if (i < len) i++;
    while (i < len && (t[i] == ' ' || t[i] == '\n')) i++;
    *b = i;
}
/* GetTextAtOffset and its kind: before (-1), at (0) or after (1) the offset */
static void lg__at_text_at(const lg__dmsg *m, const char *t, int offset, int kind, int which) {
    int at = lg__ax_bytes(t, offset < 0 ? 0 : offset), a, b, len = (int)strlen(t);
    lg__at_unit(t, at, kind, &a, &b);
    if (which < 0 && a > 0) lg__at_unit(t, lg__prev_char(t, a), kind, &a, &b);
    else if (which < 0) b = a;
    if (which > 0) { if (b < len) lg__at_unit(t, b, kind, &a, &b); else a = b; }
    lg__at_reply(m, "sii");
    lg__dw_sn(&lg__at.w, t + a, b - a);
    lg__dw_i(&lg__at.w, lg__ax_chars(t, a));
    lg__dw_i(&lg__at.w, lg__ax_chars(t, b));
    lg__at_send();
}
static void lg__at_edit(const lg_access_node *a, int from, int to, const char *insert) {    /* EditableText: the new text, asked for */
    const char *t = a->text;
    int len = (int)strlen(t), x = lg__ax_bytes(t, from), y = to < 0 ? len : lg__ax_bytes(t, to), n = (int)strlen(insert);
    char *s;
    if (y < x) { int k = x; x = y; y = k; }
    s = (char *)LOGUIA_MALLOC((size_t)(len - (y - x) + n + 1));
    if (!s) return;
    memcpy(s, t, (size_t)x);
    memcpy(s + x, insert, (size_t)n);
    memcpy(s + x + n, t + y, (size_t)(len - y + 1));
    lg_access_do(a->id, LG_ACCESS_SET_TEXT, 0, s);
    LOGUIA_FREE(s);
}

/* a method called on one of our objects: the answer */
static void lg__at_method(const lg__dmsg *m) {
    int obj = lg__at_obj(m->path);
    const lg_access_node *a = lg__at_node(obj);
    const char *iface = m->iface ? m->iface : "", *name = m->member ? m->member : "";
    lg__dr r = m->body;
    lg__dw *w = &lg__at.w;
    if (!strcmp(iface, "org.freedesktop.DBus.Peer") && !strcmp(name, "Ping")) { lg__at_reply(m, ""); lg__at_send(); return; }
    if (!strcmp(iface, "org.freedesktop.DBus.Introspectable")) { lg__at_str(m, "<node/>"); return; }
    if (!strcmp(iface, "org.a11y.atspi.Cache") && !strcmp(name, "GetItems")) {     /* no cache: everything is asked for as it is needed */
        int at, start;
        lg__at_reply(m, "a((so)(so)(so)iiassusau)"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        return;
    }
    if (obj == LG__AT_GONE) { lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownObject", "That part is not shown any more"); return; }

    if (!strcmp(iface, "org.freedesktop.DBus.Properties")) {
        const char *in = lg__dr_s(&r);
        if (!strcmp(name, "Get")) {
            const char *prop = lg__dr_s(&r);
            lg__at_reply(m, "v");
            if (lg__at_prop(obj, in, prop)) { lg__at_send(); return; }
        } else if (!strcmp(name, "GetAll")) { lg__at_props(m, obj, in); return; }
        else if (!strcmp(name, "Set")) {
            const char *prop = lg__dr_s(&r), *vs = lg__dr_g(&r);
            if (!strcmp(in, "org.a11y.atspi.Application") && !strcmp(prop, "Id") && !strcmp(vs, "i")) lg__at.app_id = lg__dr_i(&r);
            else if (!strcmp(in, "org.a11y.atspi.Value") && !strcmp(prop, "CurrentValue") && !strcmp(vs, "d") && a)
                lg_access_do(a->id, LG_ACCESS_SET_VALUE, (float)lg__dr_d(&r), 0);
            lg__at_reply(m, ""); lg__at_send();
            return;
        }
        lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownProperty", "No such property");
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Accessible")) {
        if (!strcmp(name, "GetChildAtIndex")) {
            int i = lg__dr_i(&r), c = lg__at_first_child(obj);
            while (c != LG__AT_NONE && i-- > 0) c = lg__at_next_child(obj, c);
            lg__at_reply(m, "(so)"); lg__at_ref(w, c == LG__AT_NONE ? LG__AT_GONE : c); lg__at_send();
        } else if (!strcmp(name, "GetChildren")) {
            int at, start, c;
            lg__at_reply(m, "a(so)");
            at = lg__dw_array(w, 8, &start);
            for (c = lg__at_first_child(obj); c != LG__AT_NONE; c = lg__at_next_child(obj, c)) lg__at_ref(w, c);
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetIndexInParent")) {
            lg__at_int(m, obj == LG__AT_APP ? -1 : obj == LG__AT_FRAME ? 0 : lg__at.index[obj]);
        } else if (!strcmp(name, "GetRelationSet")) {
            int at, start;
            lg__at_reply(m, "a(ua(so))"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetRole")) {
            lg__at_reply(m, "u"); lg__dw_u(w, lg__at_role(obj)); lg__at_send();
        } else if (!strcmp(name, "GetRoleName") || !strcmp(name, "GetLocalizedRoleName")) {
            lg__at_str(m, lg__at_role_name(lg__at_role(obj)));
        } else if (!strcmp(name, "GetState")) {
            unsigned int bits[2];
            int at, start;
            lg__at_states(obj, bits);
            lg__at_reply(m, "au"); at = lg__dw_array(w, 4, &start); lg__dw_u(w, bits[0]); lg__dw_u(w, bits[1]); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetAttributes")) {
            int at, start;
            lg__at_reply(m, "a{ss}");
            at = lg__dw_array(w, 8, &start);
            lg__dw_pad(w, 8); lg__dw_s(w, "toolkit"); lg__dw_s(w, "Loguia");
            if (a && a->level > 0) { char lv[12]; int n = lg__itoa((unsigned int)a->level, lv); lv[n] = 0; lg__dw_pad(w, 8); lg__dw_s(w, "level"); lg__dw_s(w, lv); }
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetApplication")) {
            lg__at_reply(m, "(so)"); lg__at_ref(w, LG__AT_APP); lg__at_send();
        } else if (!strcmp(name, "GetInterfaces")) {
            int at, start;
            lg__at_reply(m, "as");
            at = lg__dw_array(w, 4, &start);
            lg__dw_s(w, "org.a11y.atspi.Accessible");
            if (obj == LG__AT_APP) lg__dw_s(w, "org.a11y.atspi.Application");
            else lg__dw_s(w, "org.a11y.atspi.Component");
            if (lg__at_acts(a)) lg__dw_s(w, "org.a11y.atspi.Action");
            if (lg__at_has_value(a)) lg__dw_s(w, "org.a11y.atspi.Value");
            if (lg__at_is_text(a)) lg__dw_s(w, "org.a11y.atspi.Text");
            if (a && (a->state & LG_ACCESS_EDITABLE)) lg__dw_s(w, "org.a11y.atspi.EditableText");
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Component")) {
        int x, y, cw, ch;
        if (!strcmp(name, "GetExtents")) {
            lg__at_extents(obj, lg__dr_u(&r), &x, &y, &cw, &ch);
            lg__at_reply(m, "(iiii)"); lg__dw_pad(w, 8); lg__dw_i(w, x); lg__dw_i(w, y); lg__dw_i(w, cw); lg__dw_i(w, ch); lg__at_send();
        } else if (!strcmp(name, "GetPosition") || !strcmp(name, "GetSize")) {
            int size = !strcmp(name, "GetSize");
            lg__at_extents(obj, size ? 1 : lg__dr_u(&r), &x, &y, &cw, &ch);
            lg__at_reply(m, "ii"); lg__dw_i(w, size ? cw : x); lg__dw_i(w, size ? ch : y); lg__at_send();
        } else if (!strcmp(name, "Contains") || !strcmp(name, "GetAccessibleAtPoint")) {
            int px = lg__dr_i(&r), py = lg__dr_i(&r);
            unsigned int coords = lg__dr_u(&r);
            if (!strcmp(name, "Contains")) {
                lg__at_extents(obj, coords, &x, &y, &cw, &ch);
                lg__at_bool(m, px >= x && py >= y && px < x + cw && py < y + ch);
            } else {
                int c, found = LG__AT_GONE;
                for (c = lg__at_first_child(obj); c != LG__AT_NONE; c = lg__at_next_child(obj, c)) {
                    const lg_access_node *k2 = lg__at_node(c);
                    lg__at_extents(c, coords, &x, &y, &cw, &ch);
                    if ((!k2 || !(k2->state & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN))) && px >= x && py >= y && px < x + cw && py < y + ch) found = c;
                }
                lg__at_reply(m, "(so)"); lg__at_ref(w, found); lg__at_send();
            }
        } else if (!strcmp(name, "GetLayer")) {
            lg__at_reply(m, "u"); lg__dw_u(w, obj < 0 ? 7 : a && (a->role == LG_ROLE_POPUP || a->role == LG_ROLE_MENU) ? 5 : 3); lg__at_send();
        } else if (!strcmp(name, "GetMDIZOrder")) {
            lg__at_reply(m, "n"); lg__dw_n(w, 0); lg__at_send();
        } else if (!strcmp(name, "GetAlpha")) {
            lg__at_reply(m, "d"); lg__dw_d(w, 1.0); lg__at_send();
        } else if (!strcmp(name, "GrabFocus")) {
            if (a && (a->state & LG_ACCESS_FOCUSABLE)) lg_access_do(a->id, LG_ACCESS_FOCUS, 0, 0);
            lg__at_bool(m, a && (a->state & LG_ACCESS_FOCUSABLE));
        } else if (!strcmp(name, "ScrollTo") || !strcmp(name, "ScrollToPoint")) {
            if (a) lg_access_do(a->id, LG_ACCESS_SHOW, 0, 0);
            lg__at_bool(m, a != 0);
        } else lg__at_bool(m, 0);       /* SetExtents and the like: the user places windows, not a screen reader */
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Action")) {
        const char *word = a && (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR) ? "activate" : "click";
        if (!strcmp(name, "GetActions")) {
            int at, start;
            lg__at_reply(m, "a(sss)");
            at = lg__dw_array(w, 8, &start);
            if (lg__at_acts(a)) { lg__dw_pad(w, 8); lg__dw_s(w, word); lg__dw_s(w, ""); lg__dw_s(w, a->shortcut); }
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetName") || !strcmp(name, "GetLocalizedName")) lg__at_str(m, lg__at_acts(a) ? word : "");
        else if (!strcmp(name, "GetDescription")) lg__at_str(m, "");
        else if (!strcmp(name, "GetKeyBinding")) lg__at_str(m, a ? a->shortcut : "");
        else if (!strcmp(name, "DoAction")) {
            if (lg__at_acts(a)) lg_access_do(a->id, word[0] == 'a' ? LG_ACCESS_FOCUS : LG_ACCESS_PRESS, 0, 0);
            lg__at_bool(m, lg__at_acts(a));
        } else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Value") && a && !strcmp(name, "SetCurrentValue")) {
        lg_access_do(a->id, LG_ACCESS_SET_VALUE, (float)lg__dr_d(&r), 0);
        lg__at_reply(m, ""); lg__at_send();
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Text") && lg__at_is_text(a)) {
        const char *t = lg__at_text(a);
        int chars = lg__ax_chars(t, (int)strlen(t)), x, y, cw, ch;
        if (!strcmp(name, "GetText")) {
            int from = lg__dr_i(&r), to = lg__dr_i(&r), b0, b1;
            if (to < 0 || to > chars) to = chars;
            if (from < 0) from = 0;
            if (from > to) from = to;
            b0 = lg__ax_bytes(t, from); b1 = lg__ax_bytes(t, to);
            lg__at_reply(m, "s"); lg__dw_sn(w, t + b0, b1 - b0); lg__at_send();
        } else if (!strcmp(name, "GetCharacterAtOffset")) {
            int at = lg__ax_bytes(t, lg__dr_i(&r));
            unsigned int cp = 0;
            if (t[at]) lg__utf8(t + at, t + strlen(t), &cp);
            lg__at_int(m, (int)cp);
        } else if (!strcmp(name, "GetStringAtOffset")) {
            int off = lg__dr_i(&r);
            unsigned int g = lg__dr_u(&r);
            lg__at_text_at(m, t, off, g >= 4 ? 3 : (int)g, 0);         /* a paragraph is a line here */
        } else if (!strcmp(name, "GetTextAtOffset") || !strcmp(name, "GetTextBeforeOffset") || !strcmp(name, "GetTextAfterOffset")) {
            int off = lg__dr_i(&r);
            unsigned int b = lg__dr_u(&r);                             /* char, word start/end, sentence start/end, line start/end */
            lg__at_text_at(m, t, off, b == 0 ? 0 : b <= 2 ? 1 : b <= 4 ? 2 : 3,
                           !strcmp(name, "GetTextBeforeOffset") ? -1 : !strcmp(name, "GetTextAfterOffset") ? 1 : 0);
        } else if (!strcmp(name, "GetNSelections")) {
            lg__at_int(m, (a->state & LG_ACCESS_FOCUSED) && a->caret != a->selection);
        } else if (!strcmp(name, "GetSelection")) {
            int lo = a->caret < a->selection ? a->caret : a->selection, hi = a->caret < a->selection ? a->selection : a->caret;
            lg__at_reply(m, "ii"); lg__dw_i(w, lo); lg__dw_i(w, hi); lg__at_send();
        } else if (!strcmp(name, "SetCaretOffset") || !strcmp(name, "SetSelection") || !strcmp(name, "AddSelection")) {
            int v = lg__dr_i(&r);
            if (!strcmp(name, "SetSelection")) v = lg__dr_i(&r), v = lg__dr_i(&r);       /* selection number, start, end: the caret goes to the end */
            else if (!strcmp(name, "AddSelection")) v = lg__dr_i(&r);
            lg_access_do(a->id, LG_ACCESS_SET_CARET, (float)v, 0);
            lg__at_bool(m, 1);
        } else if (!strcmp(name, "RemoveSelection")) lg__at_bool(m, 1);
        else if (!strcmp(name, "GetAttributes") || !strcmp(name, "GetAttributeRun")) {
            int at, start;
            lg__at_reply(m, "a{ss}ii"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__dw_i(w, 0); lg__dw_i(w, chars); lg__at_send();
        } else if (!strcmp(name, "GetDefaultAttributes") || !strcmp(name, "GetDefaultAttributeSet")) {
            int at, start;
            lg__at_reply(m, "a{ss}"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetAttributeValue")) lg__at_str(m, "");
        else if (!strcmp(name, "GetCharacterExtents") || !strcmp(name, "GetRangeExtents")) {
            unsigned int coords;
            lg__dr_i(&r); if (name[3] == 'R') lg__dr_i(&r);
            coords = lg__dr_u(&r);
            lg__at_extents(obj, coords, &x, &y, &cw, &ch);
            lg__at_reply(m, "iiii"); lg__dw_i(w, x); lg__dw_i(w, y); lg__dw_i(w, cw); lg__dw_i(w, ch); lg__at_send();
        } else if (!strcmp(name, "GetOffsetAtPoint")) lg__at_int(m, 0);
        else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.EditableText") && a && (a->state & LG_ACCESS_EDITABLE)) {
        if (!strcmp(name, "SetTextContents")) { lg_access_do(a->id, LG_ACCESS_SET_TEXT, 0, lg__dr_s(&r)); lg__at_bool(m, 1); }
        else if (!strcmp(name, "InsertText")) { int at = lg__dr_i(&r); const char *s = lg__dr_s(&r); lg__at_edit(a, at, at, s); lg__at_bool(m, 1); }
        else if (!strcmp(name, "DeleteText")) { int from = lg__dr_i(&r), to = lg__dr_i(&r); lg__at_edit(a, from, to, ""); lg__at_bool(m, 1); }
        else lg__at_bool(m, 0);
        return;
    }
    lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
}

/* ---- events: what changed, told to whoever listens */
enum { LG__AT_V_INT, LG__AT_V_STR, LG__AT_V_DOUBLE, LG__AT_V_REF };
static void lg__at_event(const char *path, const char *iface, const char *member, const char *detail, int d1, int d2,
                         int kind, int vi, const char *vs, double vd) {
    lg__dw *w = &lg__at.w;
    int at, start;
    lg__dw_begin(w, LG__DB_SIGNAL, 1, ++lg__at.bus.serial, path, iface, member, 0, 0, 0, "siiva{sv}");
    lg__dw_s(w, detail);
    lg__dw_i(w, d1);
    lg__dw_i(w, d2);
    if (kind == LG__AT_V_STR) { lg__dw_g(w, "s"); lg__dw_s(w, vs); }
    else if (kind == LG__AT_V_DOUBLE) { lg__dw_g(w, "d"); lg__dw_d(w, vd); }
    else if (kind == LG__AT_V_REF) { lg__dw_g(w, "(so)"); lg__at_ref(w, vi); }
    else { lg__dw_g(w, "i"); lg__dw_i(w, vi); }
    at = lg__dw_array(w, 8, &start);
    lg__dw_array_end(w, at, start);
    lg__at_send();
}
static void lg__at_object(int obj, const char *member, const char *detail, int d1, int d2, int kind, int vi, const char *vs, double vd) {
    char path[96];
    lg__at_path(obj, path);
    lg__at_event(path, "org.a11y.atspi.Event.Object", member, detail, d1, d2, kind, vi, vs, vd);
}
static void lg__at_state_events(int i, int before, int now) {
    static const struct { int bit; const char *name; } map[] = {
        { LG_ACCESS_FOCUSED, "focused" }, { LG_ACCESS_CHECKED, "checked" }, { LG_ACCESS_SELECTED, "selected" },
        { LG_ACCESS_EXPANDED, "expanded" }, { LG_ACCESS_PRESSED, "pressed" }, { LG_ACCESS_ACTIVE, "active" },
        { LG_ACCESS_BUSY, "busy" }, { LG_ACCESS_INVALID, "invalid-entry" }, { LG_ACCESS_READ_ONLY, "read-only" },
        { LG_ACCESS_EDITABLE, "editable" }, { LG_ACCESS_REQUIRED, "required" }
    };
    int k, changed = before ^ now;
    for (k = 0; k < (int)(sizeof map / sizeof map[0]); k++)
        if (changed & map[k].bit) lg__at_object(i, "StateChanged", map[k].name, (now & map[k].bit) != 0, 0, LG__AT_V_INT, 0, 0, 0);
    if (changed & LG_ACCESS_DISABLED) {
        lg__at_object(i, "StateChanged", "enabled", !(now & LG_ACCESS_DISABLED), 0, LG__AT_V_INT, 0, 0, 0);
        lg__at_object(i, "StateChanged", "sensitive", !(now & LG_ACCESS_DISABLED), 0, LG__AT_V_INT, 0, 0, 0);
    }
    if (changed & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN))
        lg__at_object(i, "StateChanged", "showing", !(now & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN)), 0, LG__AT_V_INT, 0, 0, 0);
    if ((changed & LG_ACCESS_FOCUSED) && (now & LG_ACCESS_FOCUSED)) {
        char path[96];
        lg__at_path(i, path);
        lg__at_event(path, "org.a11y.atspi.Event.Focus", "Focus", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
    }
}
/* the text that changed: what went and what came, found by what stayed the same at both ends */
static void lg__at_text_events(int i, const char *was, const char *now) {
    int la = (int)strlen(was), lb = (int)strlen(now), head = 0, tail = 0;
    while (head < la && head < lb && was[head] == now[head]) head++;
    while (head > 0 && ((unsigned char)now[head] & 0xC0) == 0x80) head--;        /* whole characters only */
    while (tail < la - head && tail < lb - head && was[la - 1 - tail] == now[lb - 1 - tail]) tail++;
    while (tail > 0 && ((unsigned char)now[lb - tail] & 0xC0) == 0x80) tail--;
    if (la - head - tail > 0) {
        char *gone = (char *)LOGUIA_MALLOC((size_t)(la - head - tail + 1));
        if (gone) {
            memcpy(gone, was + head, (size_t)(la - head - tail)); gone[la - head - tail] = 0;
            lg__at_object(i, "TextChanged", "delete", lg__ax_chars(was, head), lg__ax_chars(gone, la - head - tail), LG__AT_V_STR, 0, gone, 0);
            LOGUIA_FREE(gone);
        }
    }
    if (lb - head - tail > 0) {
        char *came = (char *)LOGUIA_MALLOC((size_t)(lb - head - tail + 1));
        if (came) {
            memcpy(came, now + head, (size_t)(lb - head - tail)); came[lb - head - tail] = 0;
            lg__at_object(i, "TextChanged", "insert", lg__ax_chars(now, head), lg__ax_chars(came, lb - head - tail), LG__AT_V_STR, 0, came, 0);
            LOGUIA_FREE(came);
        }
    }
}

static int lg__at_connect(void);
/* the session bus said whether assistive technology is on */
static int lg__at_status(lg__dmsg *m) {
    lg__dr r = m->body;
    if (m->type == LG__DB_RETURN && m->reply == lg__at.status_serial && !strcmp(m->sig, "v")) {
        const char *vs = lg__dr_g(&r);
        return !strcmp(vs, "b") && lg__dr_u(&r);
    }
    if (m->type == LG__DB_SIGNAL && m->member && !strcmp(m->member, "PropertiesChanged") && !strncmp(m->sig, "sa{sv}", 6)) {
        int at, end, on = 0;
        lg__dr_s(&r);
        at = (int)lg__dr_u(&r);
        lg__dr_pad(&r, 8);
        end = r.at + at;
        while (r.at < end && !r.bad) {
            const char *key, *vs;
            lg__dr_pad(&r, 8);
            key = lg__dr_s(&r);
            vs = lg__dr_g(&r);
            if (!strcmp(vs, "b")) { unsigned int v = lg__dr_u(&r); if ((!strcmp(key, "IsEnabled") || !strcmp(key, "ScreenReaderEnabled")) && v) on = 1; }
            else lg__dr_skip(&r, &vs, 0);
        }
        return on;
    }
    return 0;
}

LGDEF int lg_atspi_open(const char *app_name, const char *window_title) {
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS"), *force = getenv("LOGUIA_ACCESSIBILITY");
    char fallback[256];
    lg__dw *w = &lg__at.w;
    lg__dmsg m;
    int len, on = 0;
    size_t n;
    lg_atspi_close();
    lg__at.session.fd = lg__at.bus.fd = -1;
    n = strlen(app_name ? app_name : ""); if (n >= sizeof lg__at.app) n = sizeof lg__at.app - 1;
    memcpy(lg__at.app, app_name ? app_name : "", n); lg__at.app[n] = 0;
    lg_atspi_title(window_title);
    lg__at.scale = 1;
    lg__at.active = 1;
    if (force && force[0] == '0') return 0;                 /* switched off on purpose */
    if (!address) {
        const char *run = getenv("XDG_RUNTIME_DIR");
        if (!run || strlen(run) > sizeof fallback - 20) return 0;
        memcpy(fallback, "unix:path=", 10);
        strcpy(fallback + 10, run);
        strcat(fallback, "/bus");
        address = fallback;
    }
    if (!lg__dc_open(&lg__at.session, address)) return 0;
    /* is assistive technology on? and tell us when it comes on */
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/freedesktop/DBus", "org.freedesktop.DBus", "AddMatch", 0, 0, "org.freedesktop.DBus", "s");
    lg__dw_s(w, "type='signal',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',path='/org/a11y/bus'");
    lg__dc_send(&lg__at.session, w);
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/a11y/bus", "org.freedesktop.DBus.Properties", "Get", 0, 0, "org.a11y.Bus", "ss");
    lg__dw_s(w, "org.a11y.Status"); lg__dw_s(w, "IsEnabled");
    lg__at.status_serial = lg__at.session.serial;
    if (lg__dc_send(&lg__at.session, w) && lg__dc_wait(&lg__at.session, lg__at.status_serial, &m, &len)) {
        on = lg__at_status(&m);
        lg__dc_drop(&lg__at.session, len);
    }
    if (on || (force && force[0] == '1')) return lg__at_connect();
    return 1;
}
/* onto the accessibility bus: our objects are there from now on */
static int lg__at_connect(void) {
    lg__dw *w = &lg__at.w;
    lg__dmsg m;
    int len, ok = 0;
    const char *direct = getenv("AT_SPI_BUS_ADDRESS");
    if (lg__at.on) return 1;
    if (direct && *direct) ok = lg__dc_open(&lg__at.bus, direct);
    if (!ok) {
        lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/a11y/bus", "org.a11y.Bus", "GetAddress", 0, 0, "org.a11y.Bus", "");
        if (!lg__dc_send(&lg__at.session, w) || !lg__dc_wait(&lg__at.session, lg__at.session.serial, &m, &len)) return 0;
        if (!strcmp(m.sig, "s")) { lg__dr r = m.body; ok = lg__dc_open(&lg__at.bus, lg__dr_s(&r)); }
        lg__dc_drop(&lg__at.session, len);
    }
    if (!ok) return 0;
    strcpy(lg__at.desktop, "org.a11y.atspi.Registry");
    strcpy(lg__at.desktop_path, LG__AT_ROOT);
    /* "here we are": the registry puts our application under the desktop */
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.bus.serial, LG__AT_ROOT, "org.a11y.atspi.Socket", "Embed", 0, 0, "org.a11y.atspi.Registry", "(so)");
    lg__dw_pad(w, 8); lg__dw_s(w, lg__at.bus.name); lg__dw_s(w, LG__AT_ROOT);
    lg__at.embed_serial = lg__at.bus.serial;
    if (!lg__dc_send(&lg__at.bus, w)) return 0;
    lg__at.on = 1;
    lg__at.told_active = -1;
    lg__dc_close(&lg__at.session);         /* nothing more to hear from it */
    lg_access_enable(1);
    return 1;
}
LGDEF void lg_atspi_title(const char *title) {
    size_t n = strlen(title ? title : "");
    if (n >= sizeof lg__at.title) n = sizeof lg__at.title - 1;
    while (n > 0 && ((unsigned char)title[n] & 0xC0) == 0x80) n--;
    memcpy(lg__at.title, title ? title : "", n);
    lg__at.title[n] = 0;
}
LGDEF int lg_atspi_fd(void) { return lg__at.on ? lg__at.bus.fd : lg__at.session.fd > 0 ? lg__at.session.fd : -1; }
LGDEF int lg_atspi_read(void) {
    lg__dmsg m;
    int len, got;
    if (lg__at.session.fd > 0 && !lg__at.on) {          /* waiting for a screen reader to be switched on */
        if (lg__dc_fill(&lg__at.session, 0) < 0) { lg__dc_close(&lg__at.session); return 0; }
        while (lg__dc_next(&lg__at.session, &m, &len)) {
            int on = lg__at_status(&m);
            lg__dc_drop(&lg__at.session, len);
            if (on) { lg__at_connect(); return 1; }
        }
        return 0;
    }
    if (!lg__at.on) return 0;
    for (got = 0; got < 64; got++) {                    /* what is there now; a flood is answered over the next frames */
        int more = lg__dc_fill(&lg__at.bus, 0);
        if (more < 0) { lg__at.on = 0; lg__dc_close(&lg__at.bus); lg_access_enable(0); return 1; }
        if (!lg__dc_next(&lg__at.bus, &m, &len)) break;
        if (m.type == LG__DB_CALL) lg__at_method(&m);
        else if (m.type == LG__DB_RETURN && m.reply == lg__at.embed_serial && !strcmp(m.sig, "(so)")) {
            lg__dr r = m.body;
            const char *who, *path;
            size_t a, b;
            lg__dr_pad(&r, 8);
            who = lg__dr_s(&r); path = lg__dr_s(&r);
            a = strlen(who); b = strlen(path);
            if (!r.bad && a < sizeof lg__at.desktop && b < sizeof lg__at.desktop_path) { memcpy(lg__at.desktop, who, a + 1); memcpy(lg__at.desktop_path, path, b + 1); }
        }
        lg__dc_drop(&lg__at.bus, len);
    }
    return lg_access_waiting();
}
LGDEF void lg_atspi_window(float x, float y, float scale, int active) {
    lg__at.x = x; lg__at.y = y; lg__at.scale = scale > 0 ? scale : 1;
    lg__at.active = active != 0;
}
LGDEF void lg_atspi_frame(void) {
    int n, i, k, urgent;
    const lg_access_node *a;
    const unsigned int *gone, *gone_in;
    const char *say;
    if (!lg__at.on) return;
    lg__at_children();
    a = lg_access_nodes(&n);
    if (lg__at.told_active != lg__at.active) {           /* the window got or lost the keyboard */
        if (lg__at.told_active >= 0 || lg__at.active) {
            lg__at_event(LG__AT_WINDOW, "org.a11y.atspi.Event.Window", lg__at.active ? "Activate" : "Deactivate", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
            lg__at_object(LG__AT_FRAME, "StateChanged", "active", lg__at.active, 0, LG__AT_V_INT, 0, 0, 0);
        }
        lg__at.told_active = lg__at.active;
    }
    for (i = 0; i < n; i++) {
        const lg_access_node *b;
        int ch = a[i].changes;
        if (!ch) continue;
        if (ch & LG_ACCESS_NEW) {
            if (a[i].parent < 0 || !(a[a[i].parent].changes & LG_ACCESS_NEW))     /* the top of what came: its children come with it */
                lg__at_object(a[i].parent >= 0 ? a[i].parent : LG__AT_FRAME, "ChildrenChanged", "add", lg__at.index[i], 0, LG__AT_V_REF, i, 0, 0);
            if (a[i].state & LG_ACCESS_FOCUSED) lg__at_state_events(i, 0, LG_ACCESS_FOCUSED);
            continue;
        }
        b = lg_access_before(a[i].id);
        if (!b) continue;
        if (ch & LG_ACCESS_NAME_CHANGED) lg__at_object(i, "PropertyChange", "accessible-name", 0, 0, LG__AT_V_STR, 0, lg__at_name(i), 0);
        if (ch & LG_ACCESS_DESCRIPTION_CHANGED) lg__at_object(i, "PropertyChange", "accessible-description", 0, 0, LG__AT_V_STR, 0, a[i].description, 0);
        if ((ch & LG_ACCESS_VALUE_CHANGED) && lg__at_has_value(&a[i]))
            lg__at_object(i, "PropertyChange", "accessible-value", 0, 0, LG__AT_V_DOUBLE, 0, 0, a[i].value);
        if (lg__at_is_text(&a[i]) && ((ch & LG_ACCESS_TEXT_CHANGED) || ((ch & LG_ACCESS_NAME_CHANGED) && lg__at_text(&a[i]) == a[i].name)))
            lg__at_text_events(i, lg__at_text(b), lg__at_text(&a[i]));
        if (ch & LG_ACCESS_STATE_CHANGED) lg__at_state_events(i, b->state, a[i].state);
        if ((ch & LG_ACCESS_CARET_MOVED) && (a[i].state & LG_ACCESS_FOCUSED)) {
            lg__at_object(i, "TextCaretMoved", "", a[i].caret, 0, LG__AT_V_INT, 0, 0, 0);
            if (a[i].selection != b->selection || (a[i].caret != a[i].selection) != (b->caret != b->selection))
                lg__at_object(i, "TextSelectionChanged", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
        }
    }
    k = lg_access_removed(&gone, &gone_in);
    for (i = 0; i < k; i++) {
        int parent = gone_in[i] ? lg_access_find(gone_in[i]) : LG__AT_FRAME;
        char path[96], from[96];
        if (gone_in[i] && parent < 0) continue;            /* its parent went too: that one is told */
        lg__at_id_path(gone[i], path);
        lg__at_path(parent, from);
        {   /* ChildrenChanged "remove", with the child that went */
            lg__dw *w = &lg__at.w;
            int at, start;
            lg__dw_begin(w, LG__DB_SIGNAL, 1, ++lg__at.bus.serial, from, "org.a11y.atspi.Event.Object", "ChildrenChanged", 0, 0, 0, "siiva{sv}");
            lg__dw_s(w, "remove"); lg__dw_i(w, -1); lg__dw_i(w, 0);
            lg__dw_g(w, "(so)"); lg__dw_pad(w, 8); lg__dw_s(w, lg__at.bus.name); lg__dw_s(w, path);
            at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start);
            lg__at_send();
        }
        lg__at_event(path, "org.a11y.atspi.Event.Object", "StateChanged", "defunct", 1, 0, LG__AT_V_INT, 0, 0, 0);
    }
    say = lg_access_announcement(&urgent);
    if (say) lg__at_object(LG__AT_FRAME, "Announcement", "", urgent ? 2 : 1, 0, LG__AT_V_STR, 0, say, 0);
}
LGDEF int lg_atspi_listening(void) { return lg__at.on; }
LGDEF void lg_atspi_close(void) {
    if (lg__at.on) lg_access_enable(0);
    if (lg__at.session.in || lg__at.session.fd > 0) lg__dc_close(&lg__at.session);
    if (lg__at.bus.in || lg__at.bus.fd > 0) lg__dc_close(&lg__at.bus);
    LOGUIA_FREE(lg__at.w.p);
    LOGUIA_FREE(lg__at.first);
    memset(&lg__at, 0, sizeof lg__at);
    lg__at.session.fd = lg__at.bus.fd = -1;
}
#endif
/* -------- src/modules/retained.c */
/* Retained mode: nodes own their labels and values. Drawing visits the visible
   branches and runs the same layout, input and painting code as immediate mode. */
#include <float.h>
#include <limits.h>

typedef struct { lg_node *first, *last; } lg__node_list;

/* styling, in css.c */
enum { LG__S_HOVER = 1, LG__S_ACTIVE = 2, LG__S_FOCUS = 4, LG__S_CHECKED = 8 };
typedef struct lg__css lg__css;
struct lg__css_node;
static void lg__css_free(lg__css *css);
/* a widget and what it is inside, for selectors such as `panel button` */
typedef struct lg__css_who {
    int kind, states;
    const char *name, *classes;
    const struct lg__css_who *up, *prev;        /* around it, and before it beside it */
} lg__css_who;
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, const lg__css_who *self, float *width, float *height, float *effect);
/* What lies around a styled widget while it draws: the same for retained and immediate mode. */
typedef struct {
    lg_style prior, own;                /* before the widget's rules, and with them */
    unsigned int inherit;
    float effect[9], move_x, move_y, fade;
    int vertex0, cmd0;
    lg__rect clip0;
} lg__css_scope;
static void lg__css_enter(lg__css_scope *s, const lg__css *css, struct lg__css_node *fx, int kind, const char *name,
                          const char *classes, int states, const lg__css_who *self, float *width, float *height);
static void lg__css_leave(lg__css_scope *s);
static struct lg__css_node *lg__css_node_new(void);
static void lg__css_inherit(const lg_style *from, unsigned int which);

struct lg_retained {
    lg__node_list roots;
    uint64_t last_draw;
    int drawing, dirty;
    char *source;               /* the .ui text it came from */
    lg__css *css;
};

struct lg_node {
    lg_retained *tree;
    lg_node *parent, *prev, *next;
    lg__node_list children;
    lg_node_desc desc;
    char *text, *name;          /* name: its id in the .ui file */
    char *classes;
    struct lg__css_node *fx;
    lg__css_who who;            /* for selectors that ask what is around it */
    float height;               /* a row or column: how tall it was, for its background */
    float tall;                 /* in a row or column: how tall it was there, for align-items */
    int justify, align, wrap;   /* of a row or column, from its rules */
    int states;                 /* hovered, held ... when it was last drawn: what :hover and the rest look at */
    float value;
    unsigned int id;
    uint64_t last_draw;
    int visible, events;
};

static unsigned int lg__node_serial;     /* never reuse a removed widget's ID */

static char *lg__node_copy(const char *text) {
    size_t size = strlen(text) + 1;
    char *copy = (char *)LOGUIA_MALLOC(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

static int lg__node_number(float n) { return n >= -FLT_MAX && n <= FLT_MAX; }
static int lg__node_pixels(float n) { return n >= -1000000 && n <= 1000000; }

static int lg__node_parent_ok(const lg_retained *tree, const lg_node *parent, lg_node_kind kind) {
    if (!parent)
        return !tree->roots.first || (kind == LG_NODE_WINDOW) == (tree->roots.first->desc.kind == LG_NODE_WINDOW);
    if (parent->tree != tree || kind == LG_NODE_WINDOW) return 0;
    return parent->desc.kind == LG_NODE_WINDOW || parent->desc.kind == LG_NODE_PANEL ||
           parent->desc.kind == LG_NODE_ROW || parent->desc.kind == LG_NODE_COLUMN ||
           (parent->desc.kind == LG_NODE_TREE && !(parent->desc.flags & LG_TREE_LEAF));
}

static void lg__node_dirty(lg_retained *tree) {
    tree->dirty = 1;
    lg_request_frame();
}

static void lg__node_link(lg_node *node, lg_node *parent, lg_node *before) {
    lg__node_list *list = parent ? &parent->children : &node->tree->roots;
    node->parent = parent;
    node->prev = before ? before->prev : list->last;
    node->next = before;
    if (node->prev) node->prev->next = node;
    else list->first = node;
    if (before) before->prev = node;
    else list->last = node;
}

static void lg__node_unlink(lg_node *node) {
    lg__node_list *list = node->parent ? &node->parent->children : &node->tree->roots;
    if (node->prev) node->prev->next = node->next;
    else list->first = node->next;
    if (node->next) node->next->prev = node->prev;
    else list->last = node->prev;
    node->parent = node->prev = node->next = NULL;
}

/* Free the children before the parent. Walk the links so even a tree deeper
   than the drawing limit can be freed without using the call stack. */
static void lg__node_free(lg_node *node) {
    while (node) {
        lg_node *next;
        if (node->children.first) {
            next = node->children.first;
            node->children.first = NULL;
        } else {
            next = node->next ? node->next : node->parent;
            LOGUIA_FREE((void *)node->desc.label);
            LOGUIA_FREE(node->text);
            LOGUIA_FREE(node->name);
            LOGUIA_FREE(node->classes);
            LOGUIA_FREE(node->fx);
            LOGUIA_FREE(node);
        }
        node = next;
    }
}

LGDEF lg_retained *lg_retained_create(void) {
    lg_retained *tree = (lg_retained *)LOGUIA_MALLOC(sizeof *tree);
    if (tree) memset(tree, 0, sizeof *tree);
    return tree;
}

LGDEF void lg_retained_destroy(lg_retained *tree) {
    if (!tree || tree->drawing) return;
    if (tree->roots.first) lg_request_frame();
    lg__node_free(tree->roots.first);
    LOGUIA_FREE(tree->source);
    lg__css_free(tree->css);
    LOGUIA_FREE(tree);
}

LGDEF lg_node *lg_node_add(lg_retained *tree, lg_node *parent, const lg_node_desc *desc) {
    lg_node *node;
    if (!tree || tree->drawing || !desc || desc->kind < LG_NODE_WINDOW || desc->kind > LG_NODE_COLUMN ||
        !lg__node_parent_ok(tree, parent, desc->kind) || lg__node_serial == UINT_MAX) return NULL;
    if (desc->kind == LG_NODE_SLIDER &&
        (!lg__node_number(desc->min) || !lg__node_number(desc->max) ||
         (double)desc->max - desc->min > FLT_MAX || (double)desc->min - desc->max > FLT_MAX)) return NULL;
    if ((desc->kind == LG_NODE_WINDOW || desc->kind == LG_NODE_PANEL || desc->kind == LG_NODE_EDITOR) &&
        (!lg__node_pixels(desc->w) || !lg__node_pixels(desc->h))) return NULL;
    if (desc->kind == LG_NODE_WINDOW && (!lg__node_pixels(desc->x) || !lg__node_pixels(desc->y))) return NULL;
    if ((desc->kind == LG_NODE_INPUT || desc->kind == LG_NODE_EDITOR) && desc->capacity < 0) return NULL;
    if (desc->kind == LG_NODE_CUSTOM && !desc->draw) return NULL;
    node = (lg_node *)LOGUIA_MALLOC(sizeof *node);
    if (!node) return NULL;
    memset(node, 0, sizeof *node);
    node->desc = *desc;
    node->desc.label = lg__node_copy(desc->label ? desc->label : "");
    if (!node->desc.label) { lg__node_free(node); return NULL; }
    if (desc->kind == LG_NODE_INPUT || desc->kind == LG_NODE_EDITOR) {
        if (!node->desc.capacity) node->desc.capacity = 4096;
        node->text = (char *)LOGUIA_MALLOC((size_t)node->desc.capacity);
        if (!node->text) { lg__node_free(node); return NULL; }
        node->text[0] = 0;
    }
    if (desc->kind == LG_NODE_SLIDER) node->value = desc->min;
    if (desc->kind == LG_NODE_TREE && (desc->flags & (LG_TREE_LEAF | LG_TREE_DEFAULT_OPEN)) == LG_TREE_DEFAULT_OPEN)
        node->value = 1;
    node->id = ++lg__node_serial * 2654435761u;
    node->visible = 1;
    node->tree = tree;
    lg__node_link(node, parent, NULL);
    lg__node_dirty(tree);
    return node;
}

LGDEF int lg_node_remove(lg_node *node) {
    lg_retained *tree;
    if (!node || node->tree->drawing) return 0;
    tree = node->tree;
    lg__node_unlink(node);
    lg__node_free(node);
    lg__node_dirty(tree);
    return 1;
}

LGDEF int lg_node_move(lg_node *node, lg_node *parent, lg_node *before) {
    const lg_node *ancestor;
    if (!node || node->tree->drawing || !lg__node_parent_ok(node->tree, parent, node->desc.kind)) return 0;
    if (before && (before->tree != node->tree || before->parent != parent)) return 0;
    for (ancestor = parent; ancestor; ancestor = ancestor->parent) if (ancestor == node) return 0;
    if (node == before || (node->parent == parent && node->next == before)) return 1;
    lg__node_unlink(node);
    lg__node_link(node, parent, before);
    lg__node_dirty(node->tree);
    return 1;
}

LGDEF int lg_node_set_visible(lg_node *node, int visible) {
    if (!node || node->tree->drawing) return 0;
    visible = visible != 0;
    if (node->visible != visible) {
        node->visible = visible;
        lg__node_dirty(node->tree);
    }
    return 1;
}

LGDEF int lg_node_set_label(lg_node *node, const char *label) {
    char *copy;
    if (!node || node->tree->drawing) return 0;
    if (!label) label = "";
    if (strcmp(node->desc.label, label) == 0) return 1;
    copy = lg__node_copy(label);
    if (!copy) return 0;
    LOGUIA_FREE((void *)node->desc.label);
    node->desc.label = copy;
    lg__node_dirty(node->tree);
    return 1;
}

LGDEF int lg_node_set_class(lg_node *node, const char *classes) {
    char *copy = 0;
    if (!node || node->tree->drawing) return 0;
    if (classes && *classes && !(copy = lg__node_copy(classes))) return 0;
    LOGUIA_FREE(node->classes);
    node->classes = copy;
    lg__node_dirty(node->tree);
    return 1;
}

LGDEF const char *lg_node_text(const lg_node *node) { return node ? node->text : NULL; }

LGDEF int lg_node_set_text(lg_node *node, const char *text) {
    size_t size;
    if (!node || node->tree->drawing || !node->text) return 0;
    if (!text) text = "";
    size = strlen(text);
    if (size >= (size_t)node->desc.capacity) return 0;
    if (strcmp(node->text, text) == 0) return 1;
    memmove(node->text, text, size + 1);
    if (lg__c.undo_id == node->id) {
        lg__snap_clear(lg__c.undo, &lg__c.nundo);
        lg__snap_clear(lg__c.redo, &lg__c.nredo);
        lg__c.undo_kind = 0;
    }
    if (lg__c.focus == node->id) lg__c.caret = lg__c.sel = (int)size;
    lg__node_dirty(node->tree);
    return 1;
}

LGDEF float lg_node_value(const lg_node *node) { return node ? node->value : 0; }

LGDEF int lg_node_set_value(lg_node *node, float value) {
    if (!node || node->tree->drawing || !lg__node_number(value)) return 0;
    switch (node->desc.kind) {
    case LG_NODE_TREE:
        if (node->desc.flags & LG_TREE_LEAF) return 0;
        value = value != 0;
        break;
    case LG_NODE_CHECKBOX:
    case LG_NODE_SELECTABLE: value = value != 0; break;
    case LG_NODE_SLIDER:
        value = lg__clamp(value, lg__min(node->desc.min, node->desc.max), lg__max(node->desc.min, node->desc.max));
        break;
    case LG_NODE_PROGRESS: value = lg__clamp(value, 0, 1); break;
    default: return 0;
    }
    if (node->value != value) {
        node->value = value;
        lg__node_dirty(node->tree);
    }
    return 1;
}

LGDEF int lg_node_events(const lg_node *node) {
    return node && node->last_draw == node->tree->last_draw ? node->events : 0;
}

static int lg__node_box_room(unsigned int id) {
    const lg__box *b = lg__box_slot(id);
    return b && (b->id != id || b->last_frame != lg__c.frame);
}

static int lg__node_draw_list(lg_node *node);
static int lg__node_draw(lg_node *node);

/* what :hover and the rest see; taken right after the node's own widget is made */
/* a window or panel, while it is open: hovered when the mouse is anywhere in it */
static void lg__node_inside(lg_node *node) {
    int s = lg__box_hovered() ? LG__S_HOVER : 0;
    if (s != node->states) { node->states = s; if (node->tree->css) lg_request_frame(); }
}
static void lg__node_state(lg_node *node) {
    lg__ctx *c = &lg__c;
    int kind = node->desc.kind, s = 0;
    if (c->item_hovered) s |= LG__S_HOVER;
    if (c->active == node->id) s |= LG__S_ACTIVE;
    if (c->focus == node->id || (c->nav_show && c->nav_id == node->id)) s |= LG__S_FOCUS;
    if ((kind == LG_NODE_CHECKBOX || kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) && node->value != 0) s |= LG__S_CHECKED;
    if (kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL) return;        /* see lg__node_inside */
    if (kind == LG_NODE_ROW || kind == LG_NODE_COLUMN) s &= LG__S_HOVER;
    else if (kind == LG_NODE_SEPARATOR || kind >= LG_NODE_CUSTOM) s = 0;
    if (s != node->states) { node->states = s; if (node->tree->css) lg_request_frame(); }
}
/* a container's children: its own box styles come off, what they inherit stays */
static int lg__node_draw_children(lg_node *node, const lg_style *outer, unsigned int inherit) {
    lg_style own;
    int ok;
    if (!node->tree->css) return lg__node_draw_list(node->children.first);
    own = lg__c.style;
    lg__c.style = *outer;
    lg__css_inherit(&own, inherit);
    ok = lg__node_draw_list(node->children.first);
    lg__c.style = own;
    return ok;
}

/* the width a row's child asks for, from its .css or its own w; 0: a share of what is left */
/* what every node is inside and after, written down before the tree is drawn */
static void lg__node_places(lg_node *node, const lg__css_who *up) {
    const lg__css_who *prev = 0;
    for (; node; node = node->next) {
        node->who.kind = node->desc.kind; node->who.states = node->states;
        node->who.name = node->name; node->who.classes = node->classes;
        node->who.up = up; node->who.prev = prev;
        lg__node_places(node->children.first, &node->who);
        if (node->visible) prev = &node->who;
    }
}
static float lg__node_wanted(lg_node *node) {
    float effect[9], w = -1, h;
    if (node->tree->css && (node->fx || (node->fx = lg__css_node_new()))) {
        lg_style outer = lg__c.style;
        lg__css_apply(node->tree->css, node->fx, node->desc.kind, node->name, node->classes, node->states, &node->who, &w, &h, effect);
        lg__c.style = outer;
    }
    if (w > 0) return w;
    return lg__node_pixels(node->desc.w) && node->desc.w > 0 ? node->desc.w : 0;
}

/* A row or a column: the children are laid out in their own strip of the box, then the
   whole block takes its place in the layout like one widget. */
static int lg__node_group(lg_node *node, float width, const lg_style *outer, unsigned int inherit) {
    lg__ctx *c = &lg__c;
    lg__layout *l = &c->box->lay, parent = *l;
    int row = node->desc.kind == LG_NODE_ROW, n = 0, started = 0, ok = 1;
    float inner, x = lg__next_x(), y = parent.same_line ? parent.line_y : parent.cy, bottom = y, gap, fixed = 0;
    lg_node *child;
    lg_style own = c->style;
    float px = 0, py = 0, top = y, left = x;
    if (!(width > 0)) width = lg__max(0, parent.x1 - x);
    if (node->tree->css) {
        px = own.padding_x; py = own.padding_y;
        /* behind the cells, so drawn first, with the height they had last time */
        if (node->height > 0) {
            lg__rect r = lg__r(left, top, width, node->height);
            lg__fill_round(r, own.colors[LG_COL_FRAME], own.rounding, 15);
            if (own.border > 0) lg__outline_round(r, own.border, own.colors[LG_COL_BORDER], own.rounding, 15);
        }
        c->style = *outer; lg__css_inherit(&own, inherit);
    }
    x += px; y += py; bottom = y;
    inner = lg__max(0, width - 2 * px);
    gap = c->style.spacing_x;
    {
        lg_node *first = node->children.first;
        float line_y = y, f = node->align == 1 ? 0.5f : node->align == 2 ? 1.0f : 0.0f;
        while (row && first) {              /* one line at a time; only a wrapping row has more */
            lg_node *end;
            float share, between = gap, at = x, high = 0, line_bottom = line_y, used;
            int count = 0, flexible = 0;
            fixed = 0;
            for (end = first; end; end = end->next) {
                float w, least;
                if (!end->visible) continue;
                w = lg__node_wanted(end);
                least = w > 0 ? w : 80;     /* what a child without a width needs when wrapping */
                if (node->wrap && count && fixed + 80.0f * (float)flexible + least + gap * (float)count > inner) break;
                if (w > 0) fixed += w; else flexible++;
                high = lg__max(high, end->tall);
                count++;
            }
            if (!count) break;
            share = flexible ? lg__max(0, lg__floor((inner - fixed - gap * (float)(count - 1)) / (float)flexible)) : 0;
            used = fixed + share * (float)flexible + gap * (float)(count - 1);
            if (!flexible && used < inner) {
                if (node->justify == 1) at += lg__floor((inner - used) / 2);
                else if (node->justify == 2) at += inner - used;
                else if (node->justify == 3 && count > 1) between += (inner - used) / (float)(count - 1);
            }
            for (child = first; child != end; child = child->next) {
                float w, top_at;
                if (!child->visible) continue;
                w = lg__node_wanted(child);
                if (!(w > 0)) w = share;
                top_at = line_y + lg__floor(lg__max(0, high - child->tall) * f);
                memset(l, 0, sizeof *l);
                l->x0 = l->max_x = at; l->x1 = at + w;
                l->cy = l->max_y = top_at;
                if (child->desc.kind == LG_NODE_BUTTON) c->next_w = lg__max(1, w);   /* buttons fill their cell */
                if (!lg__node_draw(child)) ok = 0;
                if (l->max_y - top_at != child->tall) { child->tall = l->max_y - top_at; if (f > 0) lg_request_frame(); }
                line_bottom = lg__max(line_bottom, line_y + child->tall);
                n++;
                at += w + between;
            }
            bottom = lg__max(bottom, line_bottom);
            line_y = line_bottom + gap;
            first = end;
        }
        for (child = row ? 0 : node->children.first; child; child = child->next) {
            float w, left_at = x, wide = inner;
            if (!child->visible) continue;
            w = f > 0 ? lg__node_wanted(child) : 0;
            if (w > 0 && w < inner) { wide = w; left_at = x + lg__floor((inner - w) * f); }
            if (!started || f > 0) {        /* one strip, or one for every child when they are aligned */
                float from = started ? bottom + c->style.spacing_y : y;
                memset(l, 0, sizeof *l);
                l->x0 = l->max_x = left_at; l->x1 = left_at + wide;
                l->cy = l->max_y = from;
            }
            if (child->desc.kind == LG_NODE_BUTTON) c->next_w = lg__max(1, wide);
            if (!lg__node_draw(child)) ok = 0;
            bottom = lg__max(bottom, l->max_y);
            started = 1;
            n++;
        }
    }
    *l = parent;
    c->next_w = c->next_h = 0;
    {
        float height = n ? bottom - y + 2 * py : 0;
        if (node->tree->css && height != node->height) { node->height = height; lg_request_frame(); }
        if (n) lg__place(width, height);
    }
    c->style = own;
    return ok;
}

static int lg__node_draw(lg_node *node) {
    lg_node_desc shown = node->desc;
    const lg_node_desc *d = &shown;
    lg__css_scope scope;
    int styled = 0;
    const char *label = d->label;
    unsigned int id = node->id;
    int value = node->value != 0, old = value, result = 1, input;
    int clip_need = d->kind == LG_NODE_WINDOW || d->kind == LG_NODE_EDITOR ? 2 : 1;
    if (!node->visible) return 1;
    if (lg__c.nids >= LOGUIA_ID_STACK || lg__c.nclips > LOGUIA_CLIP_STACK - clip_need ||
        lg__c.nax_stack >= (int)(sizeof lg__c.ax_stack / sizeof lg__c.ax_stack[0])) return 0;
    if ((d->kind == LG_NODE_WINDOW || d->kind == LG_NODE_PANEL) && !lg__node_box_room(id)) return 0;
    if (d->kind == LG_NODE_EDITOR && !lg__node_box_room(lg__hash("#edit", 5, id))) return 0;

    node->last_draw = node->tree->last_draw;
    node->events = 0;
    if (d->kind != LG_NODE_WINDOW && d->kind != LG_NODE_PANEL && d->kind != LG_NODE_EDITOR && d->kind < LG_NODE_CUSTOM) {
        if (d->w != 0 && lg__node_pixels(d->w)) lg_set_next_width(d->w);
        if (d->h > 0 && lg__node_pixels(d->h)) lg_set_next_height(d->h);
    }
    if (node->tree->css && (node->fx || (node->fx = lg__css_node_new()))) {
        float w, h;
        lg__css_enter(&scope, node->tree->css, node->fx, d->kind, node->name, node->classes, node->states, &node->who, &w, &h);
        styled = 1;
        node->justify = (int)(scope.effect[6] + 0.5f); node->align = (int)(scope.effect[7] + 0.5f); node->wrap = scope.effect[8] > 0.5f;
        if (d->kind == LG_NODE_PANEL || d->kind == LG_NODE_EDITOR || d->kind > LG_NODE_CUSTOM) { if (w > 0) shown.w = w; if (h > 0) shown.h = h; }
        else if (d->kind != LG_NODE_WINDOW) { if (w > 0) lg_set_next_width(w); if (h > 0) lg_set_next_height(h); }
    } else { scope.prior = scope.own = lg__c.style; scope.inherit = 0; }
    if (d->same_line) lg_same_line();
    switch (d->kind) {
    case LG_NODE_WINDOW:
        input = lg__begin_window(id, label, d->x, d->y, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS);
        lg__node_inside(node);
        if (input)
            result = lg__node_draw_children(node, &scope.prior, scope.inherit);
        lg_end();
        break;
    case LG_NODE_PANEL:
        lg__begin_panel(id, label, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS);
        lg__node_inside(node);
        result = lg__node_draw_children(node, &scope.prior, scope.inherit);
        lg_end_panel();
        break;
    case LG_NODE_TREE:
        input = lg__tree_begin(id, label, d->flags, &value);
        node->value = (float)value;
        lg__node_state(node);
        if (input) {
            result = lg__node_draw_children(node, &scope.prior, scope.inherit);
            lg_tree_end();
        }
        if (value != old) node->events = LG_NODE_CHANGED;
        break;
    case LG_NODE_LABEL: lg__text_colored(id, lg__col(LG_COL_TEXT), label); break;
    case LG_NODE_WRAPPED_LABEL: lg__text_wrapped(id, label); break;
    case LG_NODE_BUTTON:
        if (lg__button(id, label)) node->events = LG_NODE_ACTIVATED;
        break;
    case LG_NODE_CHECKBOX:
        if (lg__checkbox(id, label, &value)) node->events = LG_NODE_CHANGED;
        node->value = (float)value;
        break;
    case LG_NODE_SLIDER:
        if (lg__slider(id, label, &node->value, d->min, d->max, 0)) node->events = LG_NODE_CHANGED;
        break;
    case LG_NODE_INPUT:
    case LG_NODE_EDITOR:
        input = lg__edit(id, label, node->text, d->capacity,
                         (d->flags & 0xFF) | (d->kind == LG_NODE_EDITOR ? LG__EDIT_MULTI : 0), d->w, d->h, NULL);
        if (input & LG_INPUT_CHANGED) node->events |= LG_NODE_CHANGED;
        if (input & LG_INPUT_ENTER) node->events |= LG_NODE_SUBMITTED;
        break;
    case LG_NODE_SELECTABLE:
        if (lg__selectable(id, label, value)) node->events = LG_NODE_ACTIVATED;
        break;
    case LG_NODE_PROGRESS: lg__progress(id, node->value, *label ? label : NULL); break;
    case LG_NODE_SEPARATOR: lg__separator(id); break;
    case LG_NODE_CUSTOM:
        lg__push(id);
        d->draw(d->user);
        lg_pop_id();
        break;
    case LG_NODE_ROW:
    case LG_NODE_COLUMN:
        lg__push(id);               /* counts the nesting, which has a limit */
        result = lg__node_group(node, d->w, &scope.prior, scope.inherit);
        lg_pop_id();
        break;
    }
    if (d->kind != LG_NODE_TREE) lg__node_state(node);
    if (styled) { lg__css_leave(&scope); lg__c.style = scope.prior; }
    return result;
}

static int lg__node_draw_list(lg_node *node) {
    int ok = 1;
    for (; node; node = node->next) if (!lg__node_draw(node)) ok = 0;
    return ok;
}

LGDEF int lg_retained_draw(lg_retained *tree) {
    lg_node *root;
    int ok;
    if (!tree || tree->drawing || !lg__c.frame_open || tree->last_draw == lg__frame_serial) return 0;
    root = tree->roots.first;
    if (root && (root->desc.kind == LG_NODE_WINDOW ? lg__c.box != NULL || lg__c.nclips || lg__c.nids : !lg__c.box))
        return 0;
    tree->last_draw = lg__frame_serial;
    tree->drawing = 1;
    if (tree->css) lg__node_places(root, 0);
    ok = lg__node_draw_list(root);
    tree->drawing = 0;
    if (tree->dirty) lg_request_frame();
    tree->dirty = 0;
    return ok;
}
/* -------- src/modules/ui.c */
/* .ui files: JSON that says what is on screen, built into a retained tree. */

enum { LG__J_NULL, LG__J_BOOL, LG__J_NUMBER, LG__J_STRING, LG__J_ARRAY, LG__J_OBJECT };
typedef struct lg__js {             /* one JSON value */
    int type, line;
    char *key, *str;
    double num;
    struct lg__js *first, *next;
} lg__js;
typedef struct { const char *p; int line, depth, error_size; char *error; } lg__jp;

static int lg__ui_fail(lg__jp *j, int line, const char *what, const char *name) {
    char text[200], number[12];
    int n = 0, i;
    const char *parts[5];
    if (!j->error || j->error_size < 1 || j->error[0]) return 0;      /* the first error is the useful one */
    lg__itoa((unsigned int)line, number);
    parts[0] = "line "; parts[1] = number; parts[2] = ": "; parts[3] = what; parts[4] = name ? name : "";
    for (i = 0; i < 5; i++) { const char *s = parts[i]; while (*s && n < (int)sizeof text - 1) text[n++] = *s++; }
    if (n >= j->error_size) n = j->error_size - 1;
    memcpy(j->error, text, (size_t)n);
    j->error[n] = 0;
    return 0;
}
static void lg__js_free(lg__js *v) {
    while (v) {
        lg__js *next = v->next;
        lg__js_free(v->first);          /* no deeper than the parser allows */
        LOGUIA_FREE(v->key); LOGUIA_FREE(v->str); LOGUIA_FREE(v);
        v = next;
    }
}
static void lg__js_space(lg__jp *j) {
    while (*j->p == ' ' || *j->p == '\t' || *j->p == '\r' || *j->p == '\n') if (*j->p++ == '\n') j->line++;
}
static int lg__js_hex(const char *p, unsigned int *out) {
    int i;
    *out = 0;
    for (i = 0; i < 4; i++) {
        int c = p[i], d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        *out = *out * 16 + (unsigned int)d;
    }
    return 1;
}
static char *lg__js_string(lg__jp *j) {
    const char *end;
    char *out;
    int n = 0;
    if (*j->p != '"') { lg__ui_fail(j, j->line, "expected a string", 0); return 0; }
    for (end = ++j->p; *end && *end != '"'; end++) if (*end == '\\' && end[1]) end++;
    if (!*end) { lg__ui_fail(j, j->line, "unfinished string", 0); return 0; }
    out = (char *)LOGUIA_MALLOC((size_t)(end - j->p) + 1);      /* escapes only get shorter */
    if (!out) { lg__ui_fail(j, j->line, "out of memory", 0); return 0; }
    while (j->p < end) {
        unsigned int c = (unsigned char)*j->p++, low;
        if (c < 32) goto bad;
        if (c != '\\') { out[n++] = (char)c; continue; }
        c = (unsigned char)*j->p++;
        if (c == 'n') out[n++] = '\n';
        else if (c == 't') out[n++] = '\t';
        else if (c == 'r') out[n++] = '\r';
        else if (c == 'b') out[n++] = '\b';
        else if (c == 'f') out[n++] = '\f';
        else if (c == '"' || c == '\\' || c == '/') out[n++] = (char)c;
        else if (c == 'u' && lg__js_hex(j->p, &c)) {
            j->p += 4;
            if (c >= 0xD800 && c < 0xDC00) {
                if (j->p[0] != '\\' || j->p[1] != 'u' || !lg__js_hex(j->p + 2, &low) || low < 0xDC00 || low >= 0xE000) goto bad;
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                j->p += 6;
            } else if (!c || (c >= 0xDC00 && c < 0xE000)) goto bad;
            n += lg__utf8_put(c, out + n);
        } else goto bad;
    }
    j->p++;
    out[n] = 0;
    return out;
bad:
    LOGUIA_FREE(out);
    lg__ui_fail(j, j->line, "bad character or escape in a string", 0);
    return 0;
}
static lg__js *lg__js_value(lg__jp *j) {
    lg__js *v, **tail;
    lg__js_space(j);
    v = (lg__js *)LOGUIA_MALLOC(sizeof *v);
    if (!v) { lg__ui_fail(j, j->line, "out of memory", 0); return 0; }
    memset(v, 0, sizeof *v);
    v->line = j->line;
    if (*j->p == '{' || *j->p == '[') {
        char close = *j->p == '{' ? '}' : ']';
        v->type = close == '}' ? LG__J_OBJECT : LG__J_ARRAY;
        if (++j->depth > 64) { lg__ui_fail(j, j->line, "nested too deeply", 0); goto bad; }
        j->p++;
        lg__js_space(j);
        tail = &v->first;
        while (*j->p != close) {
            char *key = 0;
            if (v->type == LG__J_OBJECT) {
                lg__js_space(j);
                if (!(key = lg__js_string(j))) goto bad;
                lg__js_space(j);
                if (*j->p != ':') { LOGUIA_FREE(key); lg__ui_fail(j, j->line, "expected ':'", 0); goto bad; }
                j->p++;
            }
            if (!(*tail = lg__js_value(j))) { LOGUIA_FREE(key); goto bad; }
            (*tail)->key = key;
            tail = &(*tail)->next;
            lg__js_space(j);
            if (*j->p == ',') {
                j->p++;
                lg__js_space(j);
                if (*j->p == close) { lg__ui_fail(j, j->line, "trailing comma", 0); goto bad; }
            } else if (*j->p != close) { lg__ui_fail(j, j->line, "expected ',' or the end", 0); goto bad; }
        }
        j->p++;
        j->depth--;
    } else if (*j->p == '"') {
        v->type = LG__J_STRING;
        if (!(v->str = lg__js_string(j))) goto bad;
    } else if (!strncmp(j->p, "true", 4)) { v->type = LG__J_BOOL; v->num = 1; j->p += 4; }
    else if (!strncmp(j->p, "false", 5)) { v->type = LG__J_BOOL; j->p += 5; }
    else if (!strncmp(j->p, "null", 4)) { j->p += 4; }
    else {                              /* a number; read by hand, as strtod follows the locale */
        double n = 0, f = 0.1;
        int negative = *j->p == '-', digits = 0, e = 0, down = 0;
        if (negative) j->p++;
        for (; *j->p >= '0' && *j->p <= '9'; j->p++, digits++) n = n * 10 + (*j->p - '0');
        if (*j->p == '.') for (j->p++; *j->p >= '0' && *j->p <= '9'; j->p++, f *= 0.1) n += (*j->p - '0') * f;
        if (digits && (*j->p == 'e' || *j->p == 'E')) {
            j->p++;
            if (*j->p == '-' || *j->p == '+') down = *j->p++ == '-';
            for (; *j->p >= '0' && *j->p <= '9'; j->p++) if (e < 100) e = e * 10 + (*j->p - '0');
            while (e-- > 0) n = down ? n / 10 : n * 10;
        }
        if (!digits || !(n <= 1e30)) { lg__ui_fail(j, j->line, "expected a value", 0); goto bad; }
        v->type = LG__J_NUMBER;
        v->num = negative ? -n : n;
    }
    return v;
bad:
    lg__js_free(v);
    return 0;
}

/* ---- from JSON to nodes */
static const char *const lg__ui_types[] = {      /* in LG_NODE_ order */
    "window", "panel", "tree", "label", "wrapped_label", "button", "checkbox",
    "slider", "input", "editor", "selectable", "progress", "separator",
    "", "row", "column"                           /* "": custom nodes are made in C */
};
static const lg__js *lg__js_get(const lg__js *object, const char *key) {
    const lg__js *v;
    for (v = object->first; v; v = v->next) if (!strcmp(v->key, key)) return v;
    return 0;
}
static int lg__ui_node(lg__jp *j, lg_retained *tree, lg_node *parent, const lg__js *o) {
    static const struct { const char *key; int type; } keys[] = {
        {"type", LG__J_STRING}, {"id", LG__J_STRING}, {"class", LG__J_STRING}, {"label", LG__J_STRING},
        {"text", LG__J_STRING}, {"rect", LG__J_ARRAY}, {"width", LG__J_NUMBER}, {"height", LG__J_NUMBER},
        {"min", LG__J_NUMBER}, {"max", LG__J_NUMBER}, {"capacity", LG__J_NUMBER}, {"value", LG__J_NUMBER},
        {"same_line", LG__J_BOOL}, {"visible", LG__J_BOOL}, {"children", LG__J_ARRAY}
    };
    lg_node_desc d;
    lg_node *node;
    const lg__js *v, *child;
    int i, count = (int)(sizeof keys / sizeof keys[0]);
    if (o->type != LG__J_OBJECT) return lg__ui_fail(j, o->line, "a node must be an object", 0);
    memset(&d, 0, sizeof d);
    d.max = 1;
    for (v = o->first; v; v = v->next) {
        for (i = 0; i < count && strcmp(v->key, keys[i].key); i++) ;
        if (i == count) return lg__ui_fail(j, v->line, "unknown key: ", v->key);
        if (v->type != keys[i].type && !(v->type == LG__J_BOOL && !strcmp(v->key, "value")))
            return lg__ui_fail(j, v->line, "wrong kind of value for ", v->key);
        if (lg__js_get(o, v->key) != v) return lg__ui_fail(j, v->line, "given twice: ", v->key);
    }
    if (!(v = lg__js_get(o, "type"))) return lg__ui_fail(j, o->line, "a node needs a type", 0);
    count = (int)(sizeof lg__ui_types / sizeof lg__ui_types[0]);
    for (i = 0; i < count && strcmp(v->str, lg__ui_types[i]); i++) ;
    if (i == count || !*v->str) return lg__ui_fail(j, v->line, "unknown type: ", v->str);
    d.kind = (lg_node_kind)(LG_NODE_WINDOW + i);
    if ((v = lg__js_get(o, "label"))) d.label = v->str;
    if ((v = lg__js_get(o, "min"))) d.min = (float)v->num;
    if ((v = lg__js_get(o, "max"))) d.max = (float)v->num;
    if ((v = lg__js_get(o, "width"))) d.w = (float)v->num;
    if ((v = lg__js_get(o, "height"))) d.h = (float)v->num;
    if ((v = lg__js_get(o, "same_line"))) d.same_line = v->num != 0;
    if ((v = lg__js_get(o, "capacity"))) {
        if (!(v->num >= 0 && v->num <= 1 << 24)) return lg__ui_fail(j, v->line, "capacity out of range", 0);
        d.capacity = (int)v->num;
    }
    if (d.kind == LG_NODE_WINDOW) { d.x = d.y = 20; if (!d.w) d.w = 320; if (!d.h) d.h = 240; }
    if ((v = lg__js_get(o, "rect"))) {
        float r[4];
        for (child = v->first, i = 0; child && i < 4 && child->type == LG__J_NUMBER; child = child->next, i++) r[i] = (float)child->num;
        if (i != 4 || child) return lg__ui_fail(j, v->line, "rect needs four numbers: x, y, width, height", 0);
        d.x = r[0]; d.y = r[1]; d.w = r[2]; d.h = r[3];
    }
    if (!(node = lg_node_add(tree, parent, &d)))
        return lg__ui_fail(j, o->line, "this node cannot go here, or has a bad size or range", 0);
    if ((v = lg__js_get(o, "id"))) {
        if (!*v->str || lg_ui_find(tree, v->str)) return lg__ui_fail(j, v->line, "ids must be unique and not empty: ", v->str);
        if (!(node->name = lg__node_copy(v->str))) return lg__ui_fail(j, v->line, "out of memory", 0);
    }
    if ((v = lg__js_get(o, "class")) && !lg_node_set_class(node, v->str))
        return lg__ui_fail(j, v->line, "out of memory", 0);
    if ((v = lg__js_get(o, "value")) && !lg_node_set_value(node, (float)v->num))
        return lg__ui_fail(j, v->line, "this node takes no value", 0);
    if ((v = lg__js_get(o, "text")) && !lg_node_set_text(node, v->str))
        return lg__ui_fail(j, v->line, "this node takes no text, or the text is too long", 0);
    if ((v = lg__js_get(o, "visible"))) lg_node_set_visible(node, v->num != 0);
    if ((v = lg__js_get(o, "children")))
        for (child = v->first; child; child = child->next)
            if (!lg__ui_node(j, tree, node, child)) return 0;
    return 1;
}

LGDEF lg_retained *lg_ui_load(const char *json, char *error, int error_size) {
    lg__jp j;
    lg__js *top;
    const lg__js *version, *root, *v;
    lg_retained *tree = 0;
    int ok = 0;
    j.p = json; j.line = 1; j.depth = 0; j.error = error; j.error_size = error_size;
    if (error && error_size > 0) error[0] = 0;
    if (!json || !(top = lg__js_value(&j))) return 0;
    lg__js_space(&j);
    version = top->type == LG__J_OBJECT ? lg__js_get(top, "version") : 0;
    root = top->type == LG__J_OBJECT ? lg__js_get(top, "root") : 0;
    if (*j.p) lg__ui_fail(&j, j.line, "text after the end", 0);
    else if (!version || version->type != LG__J_NUMBER || version->num != 1) lg__ui_fail(&j, top->line, "expected \"version\": 1", 0);
    else if (!root || root->type != LG__J_ARRAY) lg__ui_fail(&j, top->line, "expected a \"root\" array", 0);
    else if (!(tree = lg_retained_create())) lg__ui_fail(&j, 1, "out of memory", 0);
    else {
        ok = 1;
        for (v = root->first; v && ok; v = v->next) ok = lg__ui_node(&j, tree, 0, v);
        if (ok && !(tree->source = lg__node_copy(json))) ok = lg__ui_fail(&j, 1, "out of memory", 0);
    }
    lg__js_free(top);
    if (!ok) { lg_retained_destroy(tree); return 0; }
    return tree;
}

/* the node after n, walking the whole tree without recursion */
static lg_node *lg__node_following(const lg_node *n) {
    if (n->children.first) return n->children.first;
    while (n && !n->next) n = n->parent;
    return n ? n->next : 0;
}
LGDEF lg_node *lg_ui_find(const lg_retained *tree, const char *id) {
    lg_node *n;
    if (!tree || !id) return 0;
    for (n = tree->roots.first; n; n = lg__node_following(n)) if (n->name && !strcmp(n->name, id)) return n;
    return 0;
}

#ifndef LOGUIA_NO_STDIO
static char *lg__ui_read(const char *path) {
    FILE *f = fopen(path, "rb");
    char *text = 0;
    long n;
    if (!f) return 0;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) >= 0 && n < (1 << 24) && !fseek(f, 0, SEEK_SET) &&
        (text = (char *)LOGUIA_MALLOC((size_t)n + 1))) {
        if (fread(text, 1, (size_t)n, f) == (size_t)n) text[n] = 0;
        else { LOGUIA_FREE(text); text = 0; }
    }
    fclose(f);
    return text;
}
LGDEF lg_retained *lg_ui_load_file(const char *path, char *error, int error_size) {
    char *text = lg__ui_read(path);
    lg_retained *tree;
    if (!text) {
        lg__jp j;
        j.error = error; j.error_size = error_size;
        if (error && error_size > 0) error[0] = 0;
        lg__ui_fail(&j, 0, "cannot read ", path);
        return 0;
    }
    tree = lg_ui_load(text, error, error_size);
    LOGUIA_FREE(text);
    return tree;
}
LGDEF int lg_ui_reload_file(lg_retained **tree, const char *path, char *error, int error_size) {
    lg_retained *fresh;
    lg_node *n, *old;
    char *text;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || (*tree && (*tree)->drawing) || !(text = lg__ui_read(path))) return -1;   /* e.g. an editor is saving it */
    if (*tree && (*tree)->source && !strcmp((*tree)->source, text)) { LOGUIA_FREE(text); return 0; }
    fresh = lg_ui_load(text, error, error_size);
    LOGUIA_FREE(text);
    if (!fresh) return -1;
    /* what the user has set or typed stays, in nodes with the same id and type */
    for (n = fresh->roots.first; n; n = lg__node_following(n)) {
        if (!n->name || !(old = lg_ui_find(*tree, n->name)) || old->desc.kind != n->desc.kind) continue;
        n->id = old->id;        /* so a moved window, scrolling and focus stay too */
        if (n->text) lg_node_set_text(n, old->text);
        else if (n->desc.kind != LG_NODE_PROGRESS) lg_node_set_value(n, old->value);
    }
    if (*tree) { fresh->css = (*tree)->css; (*tree)->css = 0; }     /* the style sheet stays */
    lg_retained_destroy(*tree);
    *tree = fresh;
    return 1;
}
#endif
/* -------- src/modules/css.c */
/* .css files for retained trees: a small, fixed subset of CSS (see UI-FORMAT.md). A node's
   style is worked out each frame, laid over lg_style while the node draws, then taken off. */

enum { LG__P_COLOR, LG__P_BACKGROUND, LG__P_BORDER_COLOR, LG__P_ACCENT, LG__P_TITLE, LG__P_SHADOW_COLOR,     /* colours first */
       LG__P_BORDER_WIDTH, LG__P_RADIUS, LG__P_PADDING, LG__P_GAP, LG__P_WIDTH, LG__P_HEIGHT, LG__P_SHADOW,
       LG__P_OPACITY, LG__P_TRANSLATE,
       LG__P_SCALE, LG__P_ROTATE, LG__P_FONT, LG__P_JUSTIFY, LG__P_ALIGN, LG__P_WRAP, LG__P_COUNT };
#define LG__P_FAMILY LG__P_COUNT        /* a name, not a number: only an inherit bit */
#define LG__P_STYLE (LG__P_COUNT + 1)   /* font-weight and font-style, the same */
#define LG__CSS_ANIMATIONS 4
#define LG__COLORS (LG__P_SHADOW_COLOR + 1)
enum { LG__FILL_BACKWARDS = 1, LG__FILL_FORWARDS = 2 };
#define LG__CSS_POINTS 32

typedef struct { int curve, n; float at[LG__CSS_POINTS], value[LG__CSS_POINTS]; } lg__css_ease;    /* curve < 0: linear(...) */
typedef struct {
    char name[48];
    int plays, alternate, ease;         /* plays: 0 for ever */
    int fill;                           /* LG__FILL_*: what shows before and after */
    float period, delay;
} lg__css_anim;
enum { LG__INSIDE, LG__CHILD, LG__NEXT, LG__AFTER };       /* "a b", "a > b", "a + b", "a ~ b" */
typedef struct {                        /* another widget in a selector: `panel > .row button` */
    char type[16], cls[96], id[48];
    int states, link;                   /* link: where it is, seen from the part after it */
} lg__css_part;
typedef struct {
    char type[16], cls[96], id[48];     /* cls: class names with spaces between, all needed */
    int states, weight;
    int nup;
    lg__css_part up[3];                 /* nearest first */
    unsigned int set;                   /* which properties it gives */
    float value[LG__P_COUNT][4];
    int has_transition;
    float seconds[LG__P_COUNT];
    int ease[LG__P_COUNT];              /* into the sheet's eases */
    int has_animation, nanimations;
    lg__css_anim animations[LG__CSS_ANIMATIONS];
    char family[32];                    /* "": not given */
    int bold, italic;                   /* 0: not given, 1: no, 2: yes */
} lg__css_rule;
typedef struct {                        /* one step of an @keyframes */
    char name[48];
    float at;
    unsigned int set;
    float value[LG__P_COUNT][4];
} lg__css_key;
struct lg__css {
    lg__css_rule *rules;
    int count, cap;
    lg__css_ease *eases;
    int neases, capeases;
    lg__css_key *keys;
    int nkeys, capkeys;
    char *source;
};
struct lg__css_node {                   /* a node's values on their way */
    int started[LG__P_COUNT];
    float now[LG__P_COUNT][4], from[LG__P_COUNT][4], to[LG__P_COUNT][4];
    double when[LG__P_COUNT];
    char running[LG__CSS_ANIMATIONS][48];       /* the animations, since when, and the frame last seen in */
    double began[LG__CSS_ANIMATIONS];
    int frame;
};

static void lg__css_free(lg__css *css) {
    if (!css) return;
    LOGUIA_FREE(css->rules); LOGUIA_FREE(css->eases); LOGUIA_FREE(css->keys); LOGUIA_FREE(css->source);
    LOGUIA_FREE(css);
}

/* ---- reading */
typedef struct { const char *p; int line, failed, error_size; char *error; } lg__cp;

static int lg__css_fail(lg__cp *c, const char *what) {
    lg__jp j;
    if (c->failed) return 0;
    c->failed = 1;
    j.error = c->error; j.error_size = c->error_size;
    return lg__ui_fail(&j, c->line, what, 0);
}
static void lg__css_space(lg__cp *c) {
    for (;;) {
        if (*c->p == '\n') { c->line++; c->p++; }
        else if (*c->p == ' ' || *c->p == '\t' || *c->p == '\r') c->p++;
        else if (c->p[0] == '/' && c->p[1] == '*') {
            for (c->p += 2; *c->p && !(c->p[0] == '*' && c->p[1] == '/'); c->p++) if (*c->p == '\n') c->line++;
            if (*c->p) c->p += 2; else lg__css_fail(c, "unfinished comment");
        } else return;
    }
}
static int lg__css_take(lg__cp *c, char ch) {
    lg__css_space(c);
    if (*c->p != ch) return 0;
    c->p++;
    return 1;
}
static int lg__css_word(lg__cp *c, char *out, int size) {
    int n = 0;
    lg__css_space(c);
    while ((*c->p >= 'a' && *c->p <= 'z') || (*c->p >= 'A' && *c->p <= 'Z') || *c->p == '-' || *c->p == '_' || (n && *c->p >= '0' && *c->p <= '9')) {
        if (n >= size - 1) return lg__css_fail(c, "name too long");
        out[n++] = *c->p++;
    }
    out[n] = 0;
    return n;
}
static int lg__css_number(lg__cp *c, float *out) {
    double n = 0, f = 0.1;
    int negative, digits = 0;
    lg__css_space(c);
    negative = *c->p == '-';
    if (negative) c->p++;
    for (; *c->p >= '0' && *c->p <= '9'; c->p++, digits++) n = n * 10 + (*c->p - '0');
    if (*c->p == '.') for (c->p++; *c->p >= '0' && *c->p <= '9'; c->p++, f *= 0.1, digits++) n += (*c->p - '0') * f;
    if (!digits || !(n <= 100000)) return lg__css_fail(c, "expected a number");
    *out = (float)(negative ? -n : n);
    return 1;
}
static int lg__css_length(lg__cp *c, float *out) {      /* pixels, never below 0 */
    if (!lg__css_number(c, out)) return 0;
    if (c->p[0] == 'p' && c->p[1] == 'x') c->p += 2;
    else if (*out != 0) return lg__css_fail(c, "lengths are written in px");
    return *out >= 0 ? 1 : lg__css_fail(c, "a length cannot be negative");
}
static int lg__css_color(lg__cp *c, float *rgba) {
    char word[16];
    int i, n = 0;
    unsigned int digit[8];
    lg__css_space(c);
    if (*c->p == '#') {
        for (c->p++; n < 8; c->p++, n++) {
            int h = *c->p;
            if (h >= '0' && h <= '9') digit[n] = (unsigned int)(h - '0');
            else if (h >= 'a' && h <= 'f') digit[n] = (unsigned int)(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') digit[n] = (unsigned int)(h - 'A' + 10);
            else break;
        }
        rgba[3] = 255;
        if (n == 3 || n == 4) for (i = 0; i < n; i++) rgba[i] = (float)(digit[i] * 17);
        else if (n == 6 || n == 8) for (i = 0; i < n / 2; i++) rgba[i] = (float)(digit[2 * i] * 16 + digit[2 * i + 1]);
        else return lg__css_fail(c, "a colour is #rgb, #rgba, #rrggbb or #rrggbbaa");
        return 1;
    }
    if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a colour");
    if (!strcmp(word, "transparent")) { rgba[0] = rgba[1] = rgba[2] = rgba[3] = 0; return 1; }
    if (!strcmp(word, "white") || !strcmp(word, "black")) { rgba[0] = rgba[1] = rgba[2] = word[0] == 'w' ? 255.0f : 0.0f; rgba[3] = 255; return 1; }
    if (strcmp(word, "rgb") && strcmp(word, "rgba")) return lg__css_fail(c, "unknown colour");
    if (!lg__css_take(c, '(')) return lg__css_fail(c, "expected '('");
    rgba[3] = 255;
    for (i = 0; i < 4; i++) {
        if (i == 3 && !lg__css_take(c, ',')) break;
        if (i && i < 3 && !lg__css_take(c, ',')) return lg__css_fail(c, "expected ','");
        if (!lg__css_number(c, &rgba[i])) return 0;
        if (i == 3) rgba[i] *= 255;
        rgba[i] = lg__clamp(rgba[i], 0, 255);
    }
    return lg__css_take(c, ')') ? 1 : lg__css_fail(c, "expected ')'");
}
/* linear(0, 0.4 20%, 1.1 60%, 1): any curve at all, as points */
static int lg__css_points(lg__cp *c, lg__css_ease *e) {
    int i, j;
    e->curve = -1; e->n = 0;
    if (!lg__css_take(c, '(')) return lg__css_fail(c, "expected '('");
    do {
        float value, pct;
        int stops = 0;
        if (!lg__css_number(c, &value)) return 0;
        for (;;) {
            lg__css_space(c);
            if (stops == 2 || !((*c->p >= '0' && *c->p <= '9') || *c->p == '.' || *c->p == '-')) break;
            if (!lg__css_number(c, &pct) || *c->p++ != '%') return lg__css_fail(c, "a position ends in %");
            if (e->n >= LG__CSS_POINTS) return lg__css_fail(c, "too many points");
            e->at[e->n] = pct / 100; e->value[e->n++] = value; stops++;
        }
        if (!stops) {
            if (e->n >= LG__CSS_POINTS) return lg__css_fail(c, "too many points");
            e->at[e->n] = -1e9f; e->value[e->n++] = value;          /* its place is worked out below */
        }
    } while (lg__css_take(c, ','));
    if (!lg__css_take(c, ')')) return lg__css_fail(c, "expected ')'");
    if (e->n < 2) return lg__css_fail(c, "linear() needs at least two points");
    if (e->at[0] < -1e8f) e->at[0] = 0;
    if (e->at[e->n - 1] < -1e8f) e->at[e->n - 1] = lg__max(1, e->at[e->n - 2]);
    for (i = 1; i < e->n; i = j + 1) {          /* points without a position are spread evenly */
        for (j = i; e->at[j] < -1e8f; j++) ;
        for (; i < j; i++) e->at[i] = e->at[i - 1] + (e->at[j] - e->at[i - 1]) / (float)(j - i + 1);
        if (e->at[j] < e->at[j - 1]) e->at[j] = e->at[j - 1];
    }
    return 1;
}
static const struct { const char *name; int prop; } lg__css_names[] = {
    {"color", LG__P_COLOR}, {"background", LG__P_BACKGROUND}, {"background-color", LG__P_BACKGROUND},
    {"border-color", LG__P_BORDER_COLOR}, {"accent-color", LG__P_ACCENT}, {"title-background", LG__P_TITLE}, {"border-width", LG__P_BORDER_WIDTH},
    {"border-radius", LG__P_RADIUS}, {"padding", LG__P_PADDING}, {"gap", LG__P_GAP}, {"width", LG__P_WIDTH},
    {"height", LG__P_HEIGHT}, {"box-shadow", LG__P_SHADOW},
    {"opacity", LG__P_OPACITY}, {"translate", LG__P_TRANSLATE},
    {"scale", LG__P_SCALE}, {"rotate", LG__P_ROTATE}, {"font-size", LG__P_FONT},
    {"justify-content", LG__P_JUSTIFY}, {"align-items", LG__P_ALIGN}, {"flex-wrap", LG__P_WRAP}
};
static int lg__css_prop(const char *name) {
    int i;
    for (i = 0; i < (int)(sizeof lg__css_names / sizeof lg__css_names[0]); i++)
        if (!strcmp(name, lg__css_names[i].name)) return lg__css_names[i].prop;
    return -1;
}
static int lg__css_time(lg__cp *c, float *out) {
    if (!lg__css_number(c, out)) return 0;
    if (c->p[0] == 'm' && c->p[1] == 's') { *out /= 1000; c->p += 2; }
    else if (*c->p == 's') c->p++;
    else return lg__css_fail(c, "a time ends in s or ms");
    return *out >= 0 && *out <= 60 ? 1 : lg__css_fail(c, "time out of range");
}
/* an easing by its name, already read; 0: it is no easing */
static int lg__css_easing(lg__cp *c, const char *word, lg__css_ease *e) {
    if (!strcmp(word, "linear")) {
        lg__css_space(c);
        if (*c->p == '(') return lg__css_points(c, e);
        e->curve = LG_EASE_LINEAR;
    } else if (!strcmp(word, "ease-in")) e->curve = LG_EASE_IN;
    else if (!strcmp(word, "ease-out")) e->curve = LG_EASE_OUT;
    else if (!strcmp(word, "spring")) e->curve = LG_EASE_SPRING;
    else if (!strcmp(word, "ease") || !strcmp(word, "ease-in-out")) e->curve = LG_EASE_IN_OUT;
    else return 0;
    return 1;
}
static int lg__css_keep_ease(lg__cp *c, lg__css *css, const lg__css_ease *e) {
    if (css->neases == css->capeases) {
        int cap = css->capeases * 2 + 8;
        lg__css_ease *more = (lg__css_ease *)LOGUIA_REALLOC(css->eases, (size_t)cap * sizeof *more);
        if (!more) return lg__css_fail(c, "out of memory");
        css->eases = more; css->capeases = cap;
    }
    css->eases[css->neases++] = *e;
    return 1;
}
/* animation: pulse 1s ease-in-out infinite alternate */
static int lg__css_animation(lg__cp *c, lg__css *css, lg__css_rule *r) {
    r->has_animation = 1;
    r->nanimations = 0;
    do {
        lg__css_anim *a;
        lg__css_ease e;
        if (r->nanimations == LG__CSS_ANIMATIONS) return lg__css_fail(c, "at most 4 animations");
        a = &r->animations[r->nanimations];
        memset(a, 0, sizeof *a);
        a->plays = 1;
        if (!lg__css_word(c, a->name, sizeof a->name)) return lg__css_fail(c, "expected a name or none");
        if (!strcmp(a->name, "none") && !r->nanimations) return 1;
        if (!lg__css_time(c, &a->period)) return 0;
        if (!(a->period > 0)) return lg__css_fail(c, "an animation needs a time above 0");
        memset(&e, 0, sizeof e);
        e.curve = LG_EASE_IN_OUT;
        for (;;) {
            char word[32];
            lg__css_space(c);
            if (*c->p == ';' || *c->p == '}' || *c->p == ',' || !*c->p) break;
            if (*c->p >= '0' && *c->p <= '9') {
                const char *at = c->p;
                float n;
                if (!lg__css_number(c, &n)) return 0;
                if (*c->p == 's' || (c->p[0] == 'm' && c->p[1] == 's')) {      /* a second time: the delay */
                    c->p = at;
                    if (!lg__css_time(c, &a->delay)) return 0;
                    continue;
                }
                if (n < 1 || n != (float)(int)n) return lg__css_fail(c, "plays is a whole number");
                a->plays = (int)n;
            } else {
                if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "unexpected text in animation");
                if (!strcmp(word, "infinite")) a->plays = 0;
                else if (!strcmp(word, "alternate")) a->alternate = 1;
                else if (!strcmp(word, "backwards")) a->fill |= LG__FILL_BACKWARDS;
                else if (!strcmp(word, "forwards")) a->fill |= LG__FILL_FORWARDS;
                else if (!strcmp(word, "both")) a->fill |= LG__FILL_BACKWARDS | LG__FILL_FORWARDS;
                else if (!lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown word in animation");
            }
        }
        a->ease = css->neases;
        if (!lg__css_keep_ease(c, css, &e)) return 0;
        r->nanimations++;
    } while (lg__css_take(c, ','));
    return 1;
}
/* transition: background 120ms ease-out, border-radius 0.3s spring */
static int lg__css_transition(lg__cp *c, lg__css *css, lg__css_rule *r) {
    r->has_transition = 1;
    memset(r->seconds, 0, sizeof r->seconds);
    do {
        char word[32];
        float time;
        int prop, i;
        lg__css_ease e;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a property, all or none");
        if (!strcmp(word, "none")) return 1;
        prop = !strcmp(word, "all") ? LG__P_COUNT : lg__css_prop(word);
        if (prop < 0) return lg__css_fail(c, "unknown property in transition");
        if (!lg__css_time(c, &time)) return 0;
        memset(&e, 0, sizeof e);
        e.curve = LG_EASE_IN_OUT;
        lg__css_space(c);
        if (*c->p != ',' && *c->p != ';' && *c->p != '}') {
            if (!lg__css_word(c, word, sizeof word) || !lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown easing");
        }
        for (i = 0; i < LG__P_COUNT; i++)
            if (prop == LG__P_COUNT || prop == i) { r->seconds[i] = time; r->ease[i] = css->neases; }
        if (!lg__css_keep_ease(c, css, &e)) return 0;
    } while (lg__css_take(c, ','));
    return 1;
}
static int lg__css_declaration(lg__cp *c, lg__css *css, lg__css_rule *r) {
    char name[32], word[8];
    float *v;
    int prop;
    if (!lg__css_word(c, name, sizeof name)) return lg__css_fail(c, "expected a property");
    if (!lg__css_take(c, ':')) return lg__css_fail(c, "expected ':'");
    if (!strcmp(name, "transition")) return lg__css_transition(c, css, r);
    if (!strcmp(name, "animation")) return lg__css_animation(c, css, r);
    if (!strcmp(name, "font-weight") || !strcmp(name, "font-style")) {
        int weight = name[5] == 'w';
        char value[16];
        float n;
        lg__css_space(c);
        if (weight && *c->p >= '0' && *c->p <= '9') {
            if (!lg__css_number(c, &n) || n < 100 || n > 900) return lg__css_fail(c, "a weight is 100 to 900");
            r->bold = n >= 600 ? 2 : 1;
            return 1;
        }
        if (lg__css_word(c, value, sizeof value)) {
            if (!strcmp(value, "normal")) { if (weight) r->bold = 1; else r->italic = 1; return 1; }
            if (!strcmp(value, weight ? "bold" : "italic")) { if (weight) r->bold = 2; else r->italic = 2; return 1; }
        }
        return lg__css_fail(c, weight ? "expected normal, bold or a number" : "expected normal or italic");
    }
    if (!strcmp(name, "font-family")) {     /* a name given to lg_font_family, quoted or not */
        char quote;
        int n = 0;
        lg__css_space(c);
        quote = *c->p == '"' || *c->p == '\'' ? *c->p++ : 0;
        while (*c->p && *c->p != '\n' && (quote ? *c->p != quote : *c->p != ';' && *c->p != '}' && *c->p != ' ')) {
            if (n >= (int)sizeof r->family - 1) return lg__css_fail(c, "font-family name too long");
            r->family[n++] = *c->p++;
        }
        r->family[n] = 0;
        if (quote && *c->p++ != quote) return lg__css_fail(c, "unfinished name");
        return n ? 1 : lg__css_fail(c, "expected a name");
    }
    if ((prop = lg__css_prop(name)) < 0) return lg__css_fail(c, "unknown property");
    v = r->value[prop];
    r->set |= 1u << prop;
    if (prop < LG__COLORS) return lg__css_color(c, v);
    if (prop == LG__P_OPACITY) {
        if (!lg__css_number(c, v)) return 0;
        return v[0] >= 0 && v[0] <= 1 ? 1 : lg__css_fail(c, "opacity is 0 to 1");
    }
    if (prop == LG__P_TRANSLATE) {          /* right and down, either may be negative; or none */
        int i;
        v[0] = v[1] = 0;
        lg__css_space(c);
        if (*c->p == 'n') return lg__css_word(c, word, sizeof word) && !strcmp(word, "none") ? 1 : lg__css_fail(c, "expected none or lengths");
        for (i = 0; i < 2; i++) {
            if (!lg__css_number(c, &v[i])) return 0;
            if (c->p[0] == 'p' && c->p[1] == 'x') c->p += 2;
            lg__css_space(c);
            if (*c->p == ';' || *c->p == '}') break;
        }
        return 1;
    }
    if (prop == LG__P_SCALE) {              /* one factor, or across then down */
        if (!lg__css_number(c, &v[0])) return 0;
        v[1] = v[0];
        lg__css_space(c);
        if (*c->p != ';' && *c->p != '}' && !lg__css_number(c, &v[1])) return 0;
        return v[0] >= 0 && v[1] >= 0 && v[0] <= 100 && v[1] <= 100 ? 1 : lg__css_fail(c, "scale is 0 to 100");
    }
    if (prop == LG__P_ROTATE) {             /* clockwise, kept in degrees */
        if (!lg__css_number(c, v)) return 0;
        if (!strncmp(c->p, "deg", 3)) c->p += 3;
        else if (!strncmp(c->p, "turn", 4)) { c->p += 4; v[0] *= 360; }
        else if (v[0] != 0) return lg__css_fail(c, "an angle ends in deg or turn");
        return 1;
    }
    if (prop == LG__P_FONT) {               /* kept as a part of the parent's size, and pixels */
        float n;
        if (!lg__css_number(c, &n)) return 0;
        v[0] = v[1] = 0;
        if (*c->p == '%') { c->p++; v[0] = n / 100; }
        else if (c->p[0] == 'e' && c->p[1] == 'm') { c->p += 2; v[0] = n; }
        else if (c->p[0] == 'p' && c->p[1] == 'x') { c->p += 2; v[1] = n; }
        else return lg__css_fail(c, "font-size ends in px, em or %");
        return (v[1] ? n >= 4 && n <= 400 : v[0] >= 0.25f && v[0] <= 16) ? 1 : lg__css_fail(c, "font-size out of range");
    }
    if (prop == LG__P_JUSTIFY || prop == LG__P_ALIGN || prop == LG__P_WRAP) {
        static const char *const words[3][4] = {{"start", "center", "end", "space-between"},
                                                {"start", "center", "end", 0}, {"nowrap", "wrap", 0, 0}};
        char value[16];
        int i, k = prop - LG__P_JUSTIFY;
        if (lg__css_word(c, value, sizeof value))
            for (i = 0; i < 4 && words[k][i]; i++) if (!strcmp(value, words[k][i])) { v[0] = (float)i; return 1; }
        return lg__css_fail(c, "unknown value");
    }
    if (prop == LG__P_SHADOW) {             /* none, or a size and maybe a colour */
        lg__css_space(c);
        if (*c->p == 'n') return lg__css_word(c, word, sizeof word) && !strcmp(word, "none") ? (v[0] = 0, 1) : lg__css_fail(c, "expected none or a size");
        if (!lg__css_length(c, v)) return 0;
        lg__css_space(c);
        if (*c->p == ';' || *c->p == '}') return 1;
        r->set |= 1u << LG__P_SHADOW_COLOR;
        return lg__css_color(c, r->value[LG__P_SHADOW_COLOR]);
    }
    if (!lg__css_length(c, v)) return 0;
    if (prop == LG__P_PADDING) {            /* one value, or up-and-down then left-and-right as in CSS */
        v[1] = v[0];
        lg__css_space(c);
        if (*c->p != ';' && *c->p != '}' && !lg__css_length(c, v)) return 0;
    }
    return 1;
}
/* every name in `wanted` is in `list` */
static int lg__css_has_class(const char *list, const char *name);
static int lg__css_has_all(const char *list, const char *wanted) {
    while (*wanted) {
        char one[48];
        size_t n = 0;
        while (*wanted && *wanted != ' ' && n < sizeof one - 1) one[n++] = *wanted++;
        one[n] = 0;
        while (*wanted == ' ') wanted++;
        if (!lg__css_has_class(list, one)) return 0;
    }
    return 1;
}
static const char *const lg__css_extra[] = {"radio", "toggle", "spin", "toolbar", "list", "splitter", "image",
    "header", "menubar", "menu", "menuitem", "combo", "tabs", "table", "popup", "tooltip", "tab", "tr", "td", "th"};
static const char *lg__css_type(int kind) {
    if (kind >= LG_NODE_WINDOW && kind <= LG_NODE_COLUMN) return lg__ui_types[kind - LG_NODE_WINDOW];
    return kind >= LG__CSS_RADIO && kind < LG__CSS_END ? lg__css_extra[kind - LG__CSS_RADIO] : "";
}
/* one compound selector: button.primary:hover */
static int lg__css_compound(lg__cp *c, lg__css_rule *r) {
    static const char *const states[] = {"hover", "active", "focus", "checked"};
    char word[48];
    int parts = 0, i;
    lg__css_space(c);
    if (*c->p == '*') { c->p++; parts++; }
    else if (*c->p != '.' && *c->p != '#' && *c->p != ':') {
        int kind;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a selector");
        for (kind = LG_NODE_WINDOW; kind < LG__CSS_END && strcmp(word, lg__css_type(kind)); kind++) ;
        if (kind == LG__CSS_END) return lg__css_fail(c, "unknown widget type");
        strcpy(r->type, word);
        r->weight += 1; parts++;
    }
    while (*c->p == '.' || *c->p == '#' || *c->p == ':') {
        char kind = *c->p++;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a name");
        if (kind == ':') {
            for (i = 0; i < 4 && strcmp(word, states[i]); i++) ;
            if (i == 4) return lg__css_fail(c, "the states are :hover, :active, :focus and :checked");
            r->states |= 1 << i; r->weight += 10;
        } else if (kind == '.') {
            size_t n = strlen(r->cls);
            if (n + strlen(word) + 2 > sizeof r->cls) return lg__css_fail(c, "too many classes");
            if (n) r->cls[n++] = ' ';
            strcpy(r->cls + n, word); r->weight += 10;
        } else { strcpy(r->id, word); r->weight += 100; }
        parts++;
    }
    return parts ? 1 : lg__css_fail(c, "expected a selector");
}
/* compounds separated by spaces or '>': the last is the widget, those before are around it */
static int lg__css_selector(lg__cp *c, lg__css_rule *r) {
    memset(r, 0, sizeof *r);
    if (!lg__css_compound(c, r)) return 0;
    for (;;) {
        lg__css_part above;
        int link = LG__INSIDE, i;
        lg__css_space(c);
        if (*c->p == ',' || *c->p == '{' || !*c->p) return 1;
        if (*c->p == '>') { c->p++; link = LG__CHILD; }
        else if (*c->p == '+') { c->p++; link = LG__NEXT; }
        else if (*c->p == '~') { c->p++; link = LG__AFTER; }
        if (r->nup == 3) return lg__css_fail(c, "a selector has at most 4 parts");
        for (i = r->nup; i > 0; i--) r->up[i] = r->up[i - 1];
        strcpy(above.type, r->type); strcpy(above.cls, r->cls); strcpy(above.id, r->id);
        above.states = r->states; above.link = link;
        r->up[0] = above; r->nup++;
        r->type[0] = r->cls[0] = r->id[0] = 0; r->states = 0;
        if (!lg__css_compound(c, r)) return 0;
    }
}
/* the declarations between braces, the opening one already taken */
static int lg__css_body(lg__cp *c, lg__css *css, lg__css_rule *body) {
    memset(body, 0, sizeof *body);
    while (!lg__css_take(c, '}')) {
        if (!*c->p) return lg__css_fail(c, "expected '}'");
        if (!lg__css_declaration(c, css, body)) return 0;
        if (!lg__css_take(c, ';') && *c->p != '}') return lg__css_fail(c, "expected ';'");
    }
    return !c->failed;
}
static int lg__css_keyframes(lg__cp *c, lg__css *css) {
    char word[48], name[48];
    if (!lg__css_word(c, word, sizeof word) || strcmp(word, "keyframes")) return lg__css_fail(c, "the only @ rule is @keyframes");
    if (!lg__css_word(c, name, sizeof name) || !lg__css_take(c, '{')) return lg__css_fail(c, "expected a name and '{'");
    while (!lg__css_take(c, '}')) {
        int first = css->nkeys, i;
        lg__css_rule body;
        do {                            /* from, to or 50%, maybe several */
            float at;
            lg__css_space(c);
            if (*c->p >= '0' && *c->p <= '9') {
                if (!lg__css_number(c, &at) || *c->p++ != '%' || at > 100) return lg__css_fail(c, "a step is 0% to 100%");
                at /= 100;
            } else {
                if (!lg__css_word(c, word, sizeof word) || (strcmp(word, "from") && strcmp(word, "to"))) return lg__css_fail(c, "expected from, to or a percentage");
                at = word[0] == 't' ? 1.0f : 0.0f;
            }
            if (css->nkeys == css->capkeys) {
                int cap = css->capkeys * 2 + 8;
                lg__css_key *more = (lg__css_key *)LOGUIA_REALLOC(css->keys, (size_t)cap * sizeof *more);
                if (!more) return lg__css_fail(c, "out of memory");
                css->keys = more; css->capkeys = cap;
            }
            memset(&css->keys[css->nkeys], 0, sizeof *css->keys);
            strcpy(css->keys[css->nkeys].name, name);
            css->keys[css->nkeys++].at = at;
        } while (lg__css_take(c, ','));
        if (!lg__css_take(c, '{')) return lg__css_fail(c, "expected '{'");
        if (!lg__css_body(c, css, &body)) return 0;
        if (body.has_transition || body.has_animation || *body.family || body.bold || body.italic) return lg__css_fail(c, "a step holds values only");
        for (i = first; i < css->nkeys; i++) {
            css->keys[i].set = body.set;
            memcpy(css->keys[i].value, body.value, sizeof body.value);
        }
    }
    return 1;
}
static lg__css *lg__css_parse(const char *text, char *error, int error_size) {
    lg__cp c;
    lg__css *css = (lg__css *)LOGUIA_MALLOC(sizeof *css);
    c.p = text; c.line = 1; c.failed = 0; c.error = error; c.error_size = error_size;
    if (error && error_size > 0) error[0] = 0;
    if (!css) { lg__css_fail(&c, "out of memory"); return 0; }
    memset(css, 0, sizeof *css);
    for (;;) {
        int first = css->count, i;
        lg__css_rule body;
        lg__css_space(&c);
        if (!*c.p || c.failed) break;
        if (*c.p == '@') {
            c.p++;
            if (!lg__css_keyframes(&c, css)) break;
            continue;
        }
        do {                                /* a rule for every selector in the list */
            if (css->count == css->cap) {
                int cap = css->cap * 2 + 16;
                lg__css_rule *more = (lg__css_rule *)LOGUIA_REALLOC(css->rules, (size_t)cap * sizeof *more);
                if (!more) { lg__css_fail(&c, "out of memory"); break; }
                css->rules = more; css->cap = cap;
            }
            if (!lg__css_selector(&c, &css->rules[css->count])) break;
            css->count++;
        } while (lg__css_take(&c, ','));
        if (c.failed) break;
        if (!lg__css_take(&c, '{')) { lg__css_fail(&c, "expected '{'"); break; }
        if (!lg__css_body(&c, css, &body)) break;
        for (i = first; i < css->count; i++) {
            lg__css_rule *r = &css->rules[i];
            r->set = body.set; r->has_transition = body.has_transition;
            memcpy(r->value, body.value, sizeof r->value);
            memcpy(r->seconds, body.seconds, sizeof r->seconds);
            memcpy(r->ease, body.ease, sizeof r->ease);
            r->has_animation = body.has_animation; r->nanimations = body.nanimations;
            memcpy(r->animations, body.animations, sizeof r->animations);
            strcpy(r->family, body.family);
            r->bold = body.bold; r->italic = body.italic;
        }
    }
    if (!c.failed) {                    /* every animation asked for exists */
        int i, k, n;
        for (i = 0; i < css->count; i++)
            for (n = 0; n < css->rules[i].nanimations; n++) {
                for (k = 0; k < css->nkeys && strcmp(css->keys[k].name, css->rules[i].animations[n].name); k++) ;
                if (k == css->nkeys) lg__css_fail(&c, "an animation names no @keyframes");
            }
    }
    if (c.failed) { lg__css_free(css); return 0; }
    return css;
}

/* ---- applying */
static int lg__css_has_class(const char *list, const char *name) {
    size_t n = strlen(name);
    while (list && *list) {
        const char *end = strchr(list, ' ');
        size_t len = end ? (size_t)(end - list) : strlen(list);
        if (len == n && !memcmp(list, name, n)) return 1;
        list = end ? end + 1 : 0;
    }
    return 0;
}
/* where the value comes from when no rule gives one, so a :hover rule has something to move from */
static int lg__css_slot(int kind, int prop, int states) {
    int hover = states & LG__S_HOVER;
    if (prop == LG__P_COLOR) return kind == LG_NODE_WINDOW ? LG_COL_TITLE_TEXT : LG_COL_TEXT;
    if (prop == LG__P_BORDER_COLOR) return LG_COL_BORDER;
    if (prop == LG__P_ACCENT) return LG_COL_ACCENT;
    if (prop == LG__P_SHADOW_COLOR) return LG_COL_SHADOW;
    if (prop == LG__P_TITLE) return LG_COL_TITLE_ACTIVE;
    switch (kind) {                     /* background */
    case LG__CSS_MENUBAR: case LG__CSS_TABLE: return prop == LG__P_BACKGROUND && kind == LG__CSS_TABLE ? LG_COL_HOVER : LG_COL_TITLE;
    case LG__CSS_POPUP: case LG__CSS_TOOLTIP: return LG_COL_WINDOW;
    case LG__CSS_MENU: case LG__CSS_MENUITEM: return LG_COL_HOVER;
    case LG__CSS_HEADER: case LG__CSS_TABS: return LG_COL_BUTTON;
    case LG__CSS_TAB: return states & LG__S_CHECKED ? LG_COL_BUTTON : hover ? LG_COL_BUTTON_HOVER : LG_COL_FRAME;
    case LG__CSS_LIST: return LG_COL_PANEL;
    case LG_NODE_WINDOW: return LG_COL_WINDOW;
    case LG_NODE_PANEL: return LG_COL_PANEL;
    case LG_NODE_BUTTON: return states & LG__S_ACTIVE ? LG_COL_BUTTON_ACTIVE : hover ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON;
    case LG_NODE_SELECTABLE:
    case LG_NODE_TREE: return states & LG__S_CHECKED ? LG_COL_SELECTED : LG_COL_HOVER;
    default: return hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME;
    }
}
static void lg__css_default(const lg_style *s, int kind, int prop, int states, float *v) {
    v[0] = v[1] = v[2] = v[3] = 0;
    if (prop < LG__COLORS) {
        unsigned int c = s->colors[lg__css_slot(kind, prop, states)];
        v[0] = (float)(c >> 24); v[1] = (float)(c >> 16 & 255); v[2] = (float)(c >> 8 & 255); v[3] = (float)(c & 255);
    } else if (prop == LG__P_FONT) { v[0] = 1; v[1] = 0; }
    else if (prop >= LG__P_JUSTIFY) v[0] = 0;
    else if (prop == LG__P_OPACITY) v[0] = 1;
    else if (prop == LG__P_SCALE) v[0] = v[1] = 1;
    else if (prop == LG__P_ROTATE) v[0] = 0;
    else if (prop == LG__P_BORDER_WIDTH) v[0] = s->border;
    else if (prop == LG__P_RADIUS) v[0] = s->rounding;
    else if (prop == LG__P_PADDING) { v[0] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_x;
                                      v[1] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_y; }
    else if (prop == LG__P_GAP) v[0] = s->spacing_y;
    else if (prop == LG__P_SHADOW) v[0] = s->material.lift;
}
static float lg__css_curve(const lg__css_ease *e, float t) {
    int i;
    if (e->curve >= 0) return lg_ease(t, e->curve);
    for (i = 1; i < e->n - 1 && t > e->at[i]; i++) ;
    if (e->at[i] <= e->at[i - 1]) return e->value[i];
    return e->value[i - 1] + (e->value[i] - e->value[i - 1]) * (t - e->at[i - 1]) / (e->at[i] - e->at[i - 1]);
}
/* One property `t` of the way (0 to 1) through the animation. 0: its steps do not give it.
   under: the value without the animation, standing in for a missing 0% or 100%; or NULL. */
static int lg__css_step(const lg__css *css, const lg__css_anim *anim, int prop, float t, const float *under, float *out) {
    const lg__css_key *a = 0, *b = 0, *k;
    const float *from, *to;
    float at_a, at_b, e;
    int i, given = 0;
    for (i = 0; i < css->nkeys; i++) {
        k = &css->keys[i];
        if (!(k->set >> prop & 1) || strcmp(k->name, anim->name)) continue;
        given = 1;
        if (k->at <= t && (!a || k->at >= a->at)) a = k;
        if (k->at > t && (!b || k->at < b->at)) b = k;
    }
    if (!given) return 0;
    from = a ? a->value[prop] : under ? under : b->value[prop];
    to = b ? b->value[prop] : (a && a->at >= 1) || !under ? a->value[prop] : under;
    at_a = a ? a->at : 0;
    at_b = b ? b->at : 1;
    e = at_b > at_a ? lg__css_curve(&css->eases[anim->ease], (t - at_a) / (at_b - at_a)) : 1;
    for (i = 0; i < 4; i++) out[i] = from[i] + (to[i] - from[i]) * e;
    return 1;
}
static unsigned int lg__css_pack(const float *v) {
    unsigned int c = 0;
    int i;
    for (i = 0; i < 4; i++) c = c << 8 | (unsigned int)(lg__clamp(v[i], 0, 255) + 0.5f);    /* a curve may overshoot */
    return c;
}
static void lg__css_put(lg_style *s, int kind, int prop, const float *v) {
    int container = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL || kind == LG__CSS_LIST || kind == LG__CSS_POPUP;
    float n = lg__max(0, v[0]);
    unsigned int c = prop < LG__COLORS ? lg__css_pack(v) : 0;
    switch (prop) {
    case LG__P_COLOR: s->colors[LG_COL_TEXT] = s->colors[LG_COL_TITLE_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = c; break;
    case LG__P_BACKGROUND:
        if (kind == LG_NODE_WINDOW || kind == LG__CSS_POPUP || kind == LG__CSS_TOOLTIP) s->colors[LG_COL_WINDOW] = c;
        else if (kind == LG_NODE_PANEL || kind == LG__CSS_LIST) s->colors[LG_COL_PANEL] = c;
        else if (kind == LG__CSS_MENUBAR) { s->colors[LG_COL_TITLE] = c; if (s->material.bevel > 1) s->colors[LG_COL_WINDOW] = c; }
        else if (kind == LG__CSS_MENU || kind == LG__CSS_MENUITEM) s->colors[LG_COL_HOVER] = s->colors[LG_COL_SELECTED] = c;
        else if (kind == LG__CSS_TABLE) s->colors[LG_COL_HOVER] = c;
        else if (kind == LG__CSS_HEADER) s->colors[LG_COL_BUTTON] = c;
        else if (kind == LG__CSS_TABS || kind == LG__CSS_TAB) s->colors[LG_COL_BUTTON] = s->colors[LG_COL_BUTTON_HOVER] = s->colors[LG_COL_FRAME] = c;
        else if (kind == LG_NODE_BUTTON) s->colors[LG_COL_BUTTON] = s->colors[LG_COL_BUTTON_HOVER] = s->colors[LG_COL_BUTTON_ACTIVE] = c;
        else if (kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) s->colors[LG_COL_HOVER] = s->colors[LG_COL_SELECTED] = c;
        else s->colors[LG_COL_FRAME] = s->colors[LG_COL_FRAME_HOVER] = c;
        break;
    case LG__P_BORDER_COLOR: s->colors[LG_COL_BORDER] = c; break;
    case LG__P_ACCENT: s->colors[LG_COL_ACCENT] = c; break;
    case LG__P_SHADOW_COLOR: s->colors[LG_COL_SHADOW] = c; break;
    case LG__P_TITLE: s->colors[LG_COL_TITLE] = s->colors[LG_COL_TITLE_ACTIVE] = c; s->material.title_fade = 0; break;
    case LG__P_BORDER_WIDTH: s->border = n; break;
    case LG__P_RADIUS: s->rounding = n; s->material.pill = 0; break;
    case LG__P_PADDING:
        if (container) s->window_padding = n;
        else { s->padding_x = n; s->padding_y = lg__max(0, v[1]); }
        break;
    case LG__P_GAP: s->spacing_x = s->spacing_y = n; break;
    case LG__P_SHADOW: s->material.lift = n; break;
    }
}
/* Lays the node's style over lg__c.style. width, height: set when a rule gives them, else -1.
   Returns the properties that children inherit, as bits. */
/* Are the rule's other widgets there, from part i on, seen from w? states 0: in whatever state. */
static int lg__css_around(const lg__css_rule *r, int i, const lg__css_who *w, int states) {
    const lg__css_part *p;
    const lg__css_who *x;
    if (i == r->nup) return 1;
    if (!w) return 0;
    p = &r->up[i];
    for (x = p->link >= LG__NEXT ? w->prev : w->up; x; x = p->link == LG__AFTER ? x->prev : x->up) {
        if ((!*p->type || !strcmp(p->type, lg__css_type(x->kind))) && (!*p->id || (x->name && !strcmp(p->id, x->name))) &&
            lg__css_has_all(x->classes, p->cls) && (!states || (p->states & x->states) == p->states) &&
            lg__css_around(r, i + 1, x, states)) return 1;
        if (p->link == LG__CHILD || p->link == LG__NEXT) break;
    }
    return 0;
}
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, const lg__css_who *self, float *width, float *height, float *effect) {
    const char *type = lg__css_type(kind);
    const lg__css_rule *best[LG__P_COUNT], *moving = 0, *playing = 0;
    unsigned int ever = 0, applied = 0;
    lg_style before = lg__c.style;
    int i, p, k;
    float played[LG__CSS_ANIMATIONS];   /* how far through each animation, or -1 */
    const char *family = 0;
    int familyweight = 0, anyplays = 0;
    const lg__css_rule *bold = 0, *italic = 0;
    memset(best, 0, sizeof best);
    for (i = 0; i < css->count; i++) {
        const lg__css_rule *r = &css->rules[i];
        if ((*r->type && strcmp(r->type, type)) || (*r->id && (!id || strcmp(r->id, id))) ||
            !lg__css_has_all(classes, r->cls) || !lg__css_around(r, 0, self, 0)) continue;
        ever |= r->set;
        if ((r->states & states) != r->states || !lg__css_around(r, 0, self, 1)) continue;
        if (*r->family && (!family || r->weight >= familyweight)) { family = r->family; familyweight = r->weight; }
        if (r->bold && (!bold || r->weight >= bold->weight)) bold = r;
        if (r->italic && (!italic || r->weight >= italic->weight)) italic = r;
        for (p = 0; p < LG__P_COUNT; p++)
            if ((r->set >> p & 1) && (!best[p] || r->weight >= best[p]->weight)) best[p] = r;
        if (r->has_transition && (!moving || r->weight >= moving->weight)) moving = r;
        if (r->has_animation && (!playing || r->weight >= playing->weight)) playing = r;
    }
    for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
        const lg__css_anim *a = playing && i < playing->nanimations ? &playing->animations[i] : 0;
        double since, turns;
        float end;
        played[i] = -1;
        if (!a) { fx->running[i][0] = 0; continue; }
        /* how it ends: where the last play stopped */
        end = a->alternate && a->plays && !(a->plays & 1) ? 0.0f : 1.0f;
        /* it starts when the node first gets it, and again after the node was away */
        if (strcmp(fx->running[i], a->name) || fx->frame < lg__c.frame - 1) {
            strcpy(fx->running[i], a->name);
            fx->began[i] = lg__c.time;
        }
        since = lg__c.time - fx->began[i] - a->delay;
        turns = since / a->period;
        if (lg__c.reduced_motion) {
            if (a->fill & LG__FILL_FORWARDS) played[i] = end;
        } else if (since < 0) {
            if (a->fill & LG__FILL_BACKWARDS) played[i] = 0;
            lg_request_frame();
        } else if (!a->plays || turns < a->plays) {
            double whole = (double)(uint64_t)turns;
            played[i] = (float)(turns - whole);
            if (a->alternate && ((uint64_t)turns & 1)) played[i] = 1 - played[i];
            lg_request_frame();
        } else if (a->fill & LG__FILL_FORWARDS) played[i] = end;
        if (played[i] >= 0) anyplays = 1;
    }
    fx->frame = lg__c.frame;
    *width = *height = -1;
    effect[0] = effect[3] = effect[4] = 1;              /* opacity, right, down, scale across, down, degrees */
    effect[1] = effect[2] = effect[5] = effect[6] = effect[7] = effect[8] = 0;     /* then justify, align, wrap */
    if (family) lg__c.style.font_face = lg__font_face(family);
    if (bold) lg__c.style.font_style = (lg__c.style.font_style & ~LG_FONT_BOLD) | (bold->bold == 2 ? LG_FONT_BOLD : 0);
    if (italic) lg__c.style.font_style = (lg__c.style.font_style & ~LG_FONT_ITALIC) | (italic->italic == 2 ? LG_FONT_ITALIC : 0);
    for (p = 0; p < LG__P_COUNT; p++) {
        float target[4], step[4], *now = fx->now[p], seconds = moving ? moving->seconds[p] : 0;
        const float *shown = now;
        int sized = p == LG__P_WIDTH || p == LG__P_HEIGHT;
        if (!(ever >> p & 1) || (!best[p] && sized)) {          /* no rule gives it now; an animation still may */
            int found = 0;
            memset(step, 0, sizeof step);
            fx->started[p] = 0;
            if (!anyplays) continue;
            if (!sized) lg__css_default(&before, kind, p, states, step);
            for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
                float under[4];
                memcpy(under, step, sizeof under);
                if (played[i] >= 0 && lg__css_step(css, &playing->animations[i], p, played[i], sized && !found ? 0 : under, step)) found = 1;
            }
            if (!found) continue;
            shown = step;
            goto put;
        }
        if (best[p]) memcpy(target, best[p]->value[p], sizeof target);
        else lg__css_default(&before, kind, p, states, target);
        if (!fx->started[p] || !(seconds > 0) || lg__c.reduced_motion) {
            fx->started[p] = 1;
            memcpy(now, target, sizeof target); memcpy(fx->to[p], target, sizeof target); memcpy(fx->from[p], target, sizeof target);
            fx->when[p] = -1e9;
        } else {
            float t;
            if (memcmp(target, fx->to[p], sizeof target)) {         /* a new goal: start from what is on screen */
                memcpy(fx->from[p], now, sizeof target); memcpy(fx->to[p], target, sizeof target);
                fx->when[p] = lg__c.time;
            }
            t = (float)((lg__c.time - fx->when[p]) / seconds);
            if (t >= 1) memcpy(now, target, sizeof target);
            else {
                float e = lg__css_curve(&css->eases[moving->ease[p]], lg__max(0, t));
                for (k = 0; k < 4; k++) now[k] = fx->from[p][k] + (fx->to[p][k] - fx->from[p][k]) * e;
                lg_request_frame();
            }
        }
        if (anyplays)                   /* over the value, not into it; a later animation over an earlier */
            for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
                float under[4];
                memcpy(under, shown, sizeof under);
                if (played[i] >= 0 && lg__css_step(css, &playing->animations[i], p, played[i], under, step)) shown = step;
            }
    put:
        if (p == LG__P_WIDTH) *width = lg__max(1, shown[0]);
        else if (p == LG__P_HEIGHT) *height = lg__max(1, shown[0]);
        else if (p == LG__P_OPACITY) effect[0] = lg__clamp(shown[0], 0, 1);        /* a spring overshoots */
        else if (p == LG__P_TRANSLATE) { effect[1] = shown[0]; effect[2] = shown[1]; }
        else if (p == LG__P_SCALE) { effect[3] = lg__max(0, shown[0]); effect[4] = lg__max(0, shown[1]); }
        else if (p == LG__P_ROTATE) effect[5] = shown[0];
        else if (p == LG__P_FONT) lg__c.style.font_scale = lg__clamp(before.font_scale * shown[0] + shown[1] / lg__font_em(), 0.25f, 16);
        else if (p >= LG__P_JUSTIFY) effect[6 + p - LG__P_JUSTIFY] = shown[0];
        else lg__css_put(&lg__c.style, kind, p, shown);
        applied |= 1u << p;
    }
    if (family) applied |= 1u << LG__P_FAMILY;
    if (bold || italic) applied |= 1u << LG__P_STYLE;
    return applied & (1u << LG__P_STYLE | 1u << LG__P_FAMILY | 1u << LG__P_COLOR | 1u << LG__P_ACCENT | 1u << LG__P_GAP | 1u << LG__P_FONT);
}

static struct lg__css_node *lg__css_node_new(void) {
    struct lg__css_node *fx = (struct lg__css_node *)LOGUIA_MALLOC(sizeof *fx);
    if (fx) memset(fx, 0, sizeof *fx);
    return fx;
}
static void lg__css_inherit(const lg_style *from, unsigned int which) {
    lg_style *s = &lg__c.style;
    if (which >> LG__P_COLOR & 1) {
        s->colors[LG_COL_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = from->colors[LG_COL_SELECTED_TEXT];
        s->colors[LG_COL_TITLE_TEXT] = from->colors[LG_COL_TITLE_TEXT];
    }
    if (which >> LG__P_FAMILY & 1) s->font_face = from->font_face;
    if (which >> LG__P_STYLE & 1) s->font_style = from->font_style;
    if (which >> LG__P_FONT & 1) s->font_scale = from->font_scale;
    if (which >> LG__P_ACCENT & 1) s->colors[LG_COL_ACCENT] = from->colors[LG_COL_ACCENT];
    if (which >> LG__P_GAP & 1) { s->spacing_x = from->spacing_x; s->spacing_y = from->spacing_y; }
}

static void lg__css_enter(lg__css_scope *s, const lg__css *css, struct lg__css_node *fx, int kind, const char *name,
                          const char *classes, int states, const lg__css_who *self, float *width, float *height) {
    lg__ctx *c = &lg__c;
    s->prior = c->style;
    s->move_x = c->move_x; s->move_y = c->move_y; s->fade = c->fade;
    if (kind == LG_NODE_ROW || kind == LG_NODE_COLUMN || (kind >= LG__CSS_TR && kind <= LG__CSS_TH)) {        /* nothing shows unless a rule asks */
        if (kind < LG__CSS_TR) c->style.padding_x = c->style.padding_y = c->style.border = 0;     /* cells keep theirs */
        c->style.colors[LG_COL_FRAME] = c->style.colors[LG_COL_FRAME_HOVER] = 0;
    }
    s->inherit = lg__css_apply(css, fx, kind, name, classes, states, self, width, height, s->effect);
    s->own = c->style;
    c->fade = 1 - (1 - s->fade) * s->effect[0];
    /* whole screen pixels, so text stays sharp */
    c->move_x += lg__floor(s->effect[1] * c->pixel_scale + 0.5f) / c->pixel_scale;
    c->move_y += lg__floor(s->effect[2] * c->pixel_scale + 0.5f) / c->pixel_scale;
    s->vertex0 = c->nv; s->cmd0 = c->ncmd; s->clip0 = lg__clip();
}
/* the transform and where it moved to; putting lg_style back is the caller's part */
static void lg__css_leave(lg__css_scope *s) {
    if (s->effect[3] != 1 || s->effect[4] != 1 || s->effect[5] != 0)
        lg__transform(s->vertex0, s->cmd0, s->clip0, s->effect[3], s->effect[4], s->effect[5]);
    lg__c.move_x = s->move_x; lg__c.move_y = s->move_y; lg__c.fade = s->fade;
}

/* ---- immediate mode: the same rules, with each widget's moving values kept by its id */
#define LG__IM_DEPTH 32
/* one widget of this frame, as selectors see it; in blocks, so they stay where they are */
typedef struct { lg__css_who who; char name[48], classes[96]; } lg__im_seen;
typedef struct lg__im_block { struct lg__im_block *next; int used; lg__im_seen seen[64]; } lg__im_block;
typedef struct {
    unsigned int key;                   /* 0: free */
    int states, frame;
    struct lg__css_node *fx;
} lg__im_item;
typedef struct {
    lg__css_scope scope;
    lg_style saved;                     /* what to put back */
    unsigned int item;
    int kind;
    const void *holds;                  /* a container: what ends it. NULL: a single widget */
    lg__css_who *who;                   /* this one, and ... */
    const lg__css_who *last;            /* ... the latest inside it */
} lg__im_level;
struct lg_stylesheet {
    lg__css *css;
    lg__im_item *items;
    int count, cap;
    int depth, over;                    /* over: widgets nested too deep to be styled */
    unsigned int serial;                /* tells apart widgets that have no id */
    lg__im_level levels[LG__IM_DEPTH];
    lg__im_block *blocks, *block;       /* block: the one being filled */
    const lg__css_who *last;            /* the latest widget that is inside none */
};

static lg__im_item *lg__im_find(lg_stylesheet *s, unsigned int key) {
    unsigned int i;
    if (s->count * 2 >= s->cap) {       /* grow, and drop what has not been drawn for a while */
        int cap = s->cap ? s->cap * 2 : 64, k;
        lg__im_item *more = (lg__im_item *)LOGUIA_MALLOC((size_t)cap * sizeof *more);
        if (!more) return 0;
        memset(more, 0, (size_t)cap * sizeof *more);
        s->count = 0;
        for (k = 0; k < s->cap; k++) {
            lg__im_item *old = &s->items[k];
            if (!old->key) continue;
            if (old->frame < lg__c.frame - 600) { LOGUIA_FREE(old->fx); continue; }
            for (i = old->key & (unsigned int)(cap - 1); more[i].key; i = (i + 1) & (unsigned int)(cap - 1)) ;
            more[i] = *old;
            s->count++;
        }
        LOGUIA_FREE(s->items);
        s->items = more; s->cap = cap;
    }
    for (i = key & (unsigned int)(s->cap - 1); s->items[i].key; i = (i + 1) & (unsigned int)(s->cap - 1))
        if (s->items[i].key == key) return &s->items[i];
    if (!(s->items[i].fx = lg__css_node_new())) return 0;
    s->items[i].key = key; s->items[i].states = 0;
    s->count++;
    return &s->items[i];
}
/* inside a styled container, its own box styles come off a child, and what children inherit stays */
static void lg__im_strip(const lg__css_scope *parent) {
    unsigned char *now = (unsigned char *)&lg__c.style;
    const unsigned char *own = (const unsigned char *)&parent->own, *prior = (const unsigned char *)&parent->prior;
    size_t i;
    for (i = 0; i + 4 <= sizeof(lg_style); i += 4)
        if (memcmp(now + i, own + i, 4) == 0 && memcmp(own + i, prior + i, 4) != 0) memcpy(now + i, prior + i, 4);
    lg__css_inherit(&parent->own, parent->inherit);
}
static void lg__im_begin(int kind, unsigned int id, const char *label, float *w, float *h) {
    lg_stylesheet *s = lg__c.sheet;
    lg__im_level *level;
    lg__im_item *item;
    const char *name = label ? strstr(label, "##") : 0;
    float width, height;
    unsigned int key;
    if (!s) return;
    if (s->depth == LG__IM_DEPTH) { s->over++; return; }
    if (!id) { s->serial++; id = lg__hash(&s->serial, (int)sizeof s->serial, 2166136261u); }
    key = lg__hash(&kind, (int)sizeof kind, id);
    if (!key) key = 1;
    if (!(item = lg__im_find(s, key))) { s->over++; return; }
    item->frame = lg__c.frame;
    level = &s->levels[s->depth];
    level->saved = lg__c.style;
    level->kind = kind; level->item = key; level->holds = 0;
    if (s->depth && s->levels[s->depth - 1].holds && s->levels[s->depth - 1].kind != LG__CSS_TABS && s->levels[s->depth - 1].kind != LG__CSS_TABLE)
        lg__im_strip(&s->levels[s->depth - 1].scope);
    {
        const char *shown = name ? name + 2 : label;
        size_t n = shown ? strlen(shown) : 0;
        lg__im_level *around = 0;
        lg__im_seen *seen;
        int i;
        if (!s->block || s->block->used == 64) {
            lg__im_block *next = s->block ? s->block->next : s->blocks;
            if (!next) {
                if (!(next = (lg__im_block *)LOGUIA_MALLOC(sizeof *next))) { s->over++; return; }
                next->next = 0;
                if (s->block) s->block->next = next; else s->blocks = next;
            }
            next->used = 0;
            s->block = next;
        }
        seen = &s->block->seen[s->block->used++];
        if (n >= sizeof seen->name) n = sizeof seen->name - 1;
        if (n) memcpy(seen->name, shown, n);
        seen->name[n] = 0;
        strcpy(seen->classes, lg__c.next_class);
        for (i = s->depth - 1; i >= 0; i--) if (s->levels[i].holds) { around = &s->levels[i]; break; }
        seen->who.kind = kind; seen->who.states = item->states;
        seen->who.name = seen->name; seen->who.classes = seen->classes;
        seen->who.up = around ? around->who : 0;
        seen->who.prev = around ? around->last : s->last;
        if (around) around->last = &seen->who; else s->last = &seen->who;
        level->who = &seen->who; level->last = 0;
        lg__css_enter(&level->scope, s->css, item->fx, kind, shown, lg__c.next_class, item->states, &seen->who, &width, &height);
    }
    lg__c.next_class[0] = 0;
    s->depth++;
    if (kind == LG_NODE_PANEL || kind == LG_NODE_EDITOR) {
        if (w && width > 0) *w = width;
        if (h && height > 0) *h = height;
    } else if (kind != LG_NODE_WINDOW) {
        if (width > 0) lg_set_next_width(width);
        if (height > 0) lg_set_next_height(height);
    }
}
/* takes the top level off; `checked` is what :checked looks at next time */
static void lg__im_pop(lg_stylesheet *s, int checked) {
    lg__im_level *level = &s->levels[--s->depth];
    lg__im_item *item = lg__im_find(s, level->item);
    if (item && !level->holds && level->kind != LG_NODE_SEPARATOR && level->kind != LG_NODE_WINDOW && level->kind != LG_NODE_PANEL) {
        lg__ctx *c = &lg__c;
        int states = 0;
        if (c->item_hovered) states |= LG__S_HOVER;
        if (c->item_id && c->active == c->item_id) states |= LG__S_ACTIVE;
        if (c->item_id && (c->focus == c->item_id || (c->nav_show && c->nav_id == c->item_id))) states |= LG__S_FOCUS;
        if (checked) states |= LG__S_CHECKED;
        if (states != item->states) { item->states = states; lg_request_frame(); }
    }
    lg__css_leave(&level->scope);
    lg__c.style = level->saved;
}
static void lg__im_end(int checked) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->over) s->over--;
    else if (s->depth && !s->levels[s->depth - 1].holds) lg__im_pop(s, checked);
}
static void lg__im_mark(const void *key) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->over) s->over--;
    else if (s->depth) {
        lg__im_level *level = &s->levels[s->depth - 1];
        level->holds = key;
        if (level->kind == LG_NODE_WINDOW || level->kind == LG_NODE_PANEL || level->kind == LG__CSS_LIST || level->kind == LG__CSS_POPUP) {
            lg__im_item *item = lg__im_find(s, level->item);
            int states = lg__box_hovered() ? LG__S_HOVER : 0;
            if (item && states != item->states) { item->states = states; lg_request_frame(); }
        }
    }
}
static void lg__im_close(const void *key) {
    lg_stylesheet *s = lg__c.sheet;
    if (s && s->depth && s->levels[s->depth - 1].holds == key) lg__im_pop(s, 0);
}
/* a table row or cell is hovered when the mouse is where it ended up */
static void lg__im_hover(const void *key, lg__rect r) {
    lg_stylesheet *s = lg__c.sheet;
    lg__im_item *item;
    int states;
    if (!s || !s->depth || s->levels[s->depth - 1].holds != key) return;
    item = lg__im_find(s, s->levels[s->depth - 1].item);
    states = lg__c.win == lg__c.hover_win && lg__in(r, lg__c.mx, lg__c.my) ? LG__S_HOVER : 0;
    if (item && states != item->states) { item->states = states; lg_request_frame(); }
}
static void lg__im_frame(void) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->depth) lg__c.style = s->levels[0].saved;     /* something was left open */
    s->depth = s->over = 0;
    s->serial = 0;
    s->block = 0; s->last = 0;
}
LGDEF lg_stylesheet *lg_stylesheet_load(const char *text, char *error, int error_size) {
    lg_stylesheet *s;
    if (error && error_size > 0) error[0] = 0;
    if (!text || !(s = (lg_stylesheet *)LOGUIA_MALLOC(sizeof *s))) return 0;
    memset(s, 0, sizeof *s);
    if (!(s->css = lg__css_parse(text, error, error_size))) { LOGUIA_FREE(s); return 0; }
    return s;
}
LGDEF void lg_stylesheet_free(lg_stylesheet *s) {
    int i;
    if (!s) return;
    if (lg__c.sheet == s) lg_set_stylesheet(0);
    for (i = 0; i < s->cap; i++) if (s->items[i].key) LOGUIA_FREE(s->items[i].fx);
    LOGUIA_FREE(s->items);
    while (s->blocks) { lg__im_block *next = s->blocks->next; LOGUIA_FREE(s->blocks); s->blocks = next; }
    lg__css_free(s->css);
    LOGUIA_FREE(s);
}
LGDEF void lg_set_stylesheet(lg_stylesheet *s) {
    if (lg__c.sheet == s) return;
    lg__im_frame();                     /* the old one lets go of what it has open */
    lg__c.sheet = s;
    lg__c.next_class[0] = 0;
    if (s) { s->depth = s->over = 0; s->serial = 0; s->block = 0; s->last = 0; }
}
LGDEF void lg_set_next_class(const char *classes) {
    size_t n = classes ? strlen(classes) : 0;
    if (n >= sizeof lg__c.next_class) n = sizeof lg__c.next_class - 1;
    if (n) memcpy(lg__c.next_class, classes, n);
    lg__c.next_class[n] = 0;
}

LGDEF int lg_ui_style(lg_retained *tree, const char *text, char *error, int error_size) {
    lg__css *css = 0;
    lg_node *n;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || tree->drawing) return 0;
    if (text) {
        if (!(css = lg__css_parse(text, error, error_size))) return 0;
        if (!(css->source = lg__node_copy(text))) { lg__css_free(css); return 0; }
    }
    lg__css_free(tree->css);
    tree->css = css;
    if (!css) for (n = tree->roots.first; n; n = lg__node_following(n)) { LOGUIA_FREE(n->fx); n->fx = 0; }
    lg__node_dirty(tree);
    return 1;
}
#ifndef LOGUIA_NO_STDIO
LGDEF int lg_ui_style_file(lg_retained *tree, const char *path, char *error, int error_size) {
    char *text;
    int result;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || !(text = lg__ui_read(path))) return -1;
    if (tree->css && !strcmp(tree->css->source, text)) result = 0;
    else result = lg_ui_style(tree, text, error, error_size) ? 1 : -1;
    LOGUIA_FREE(text);
    return result;
}
#endif
#ifdef LOGUIA_WINDOW
/* -------- src/window/common.c */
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
#if defined(_WIN32)
#ifndef LOGUIA_NO_UIA
/* -------- src/window/win32_access.c */
/* Windows UI Automation. COM clients read the last completed frame, even when the
   window thread is drawing. Actions go back to that thread before the next frame. */
#include <windows.h>
#include <uiautomationcore.h>
#include <uiautomationclient.h>
#include <limits.h>

#define LG__UIA_ROOT_ID (-25)
#define LG__UIA_WAKE (WM_APP + 0x4C7)
#define LG__UIA_UNAVAILABLE ((HRESULT)0x80040201L)
#define LG__UIA_DISABLED ((HRESULT)0x80040200L)
#define LG__UIA_INVALID_OPERATION ((HRESULT)0x80131509L)

enum {
    LG__UIA_SIMPLE, LG__UIA_FRAGMENT, LG__UIA_ROOT, LG__UIA_INVOKE, LG__UIA_TOGGLE,
    LG__UIA_RANGE, LG__UIA_VALUE, LG__UIA_EXPAND, LG__UIA_SELECTION, LG__UIA_SELECT_ITEM,
    LG__UIA_SCROLL_ITEM, LG__UIA_TEXT, LG__UIA_INTERFACE_COUNT
};

/* The first pointer in each interface is its COM vtable in both C and C++. */
typedef struct lg__uia_provider lg__uia_provider;
typedef struct { const void *vtbl; lg__uia_provider *owner; } lg__uia_interface;
struct lg__uia_provider {
    lg__uia_interface iface[LG__UIA_INTERFACE_COUNT];
    LONG refs;
    unsigned int id;                 /* zero is the native window itself */
};

typedef struct { int layer; lg__rect clip; } lg__uia_node_geometry;

typedef struct {
    lg__uia_provider *provider;
    int parent, first, last, next, previous;
    int text_first, text_count;
    lg__uia_node_geometry geometry;
} lg__uia_row;

typedef struct {
    unsigned int id;
    int start, end, next, positions;   /* UTF-8 byte offsets, and where this line's x coordinates start */
    int span_first, span_count;
    float trailing;
    lg__rect clip;
} lg__uia_line;

typedef struct {
    lg__uia_line *lines;
    float *positions;
    lg__text_span *spans;
    int count, line_capacity, used, position_capacity;
    int span_used, span_capacity;
} lg__uia_layout;

typedef struct {
    HWND hwnd;
    POINT origin;
    RECT window;
    double scale_x, scale_y;
    int count, focus, active, offscreen;
    lg_access_node *nodes;
    lg__uia_row *rows;                /* row 0 is the root, row i + 1 wraps nodes[i] */
    char *text;
    int *map, map_cap;
    lg__uia_layout layout;
} lg__uia_tree;

typedef struct {
    lg__uia_provider *provider;
    int action, start, end;
    float value;
    char *text;
} lg__uia_request;

static SRWLOCK lg__uia_lock = SRWLOCK_INIT;
static lg__uia_tree *lg__uia_current;
static lg__uia_request lg__uia_requests[8];
static int lg__uia_pending;
static int lg__uia_allowed, lg__uia_started;       /* only the window thread changes these */
static lg__uia_layout lg__uia_edit_layout;
static lg__uia_node_geometry *lg__uia_node_positions;
static int lg__uia_position_count, lg__uia_position_capacity;

static LRESULT (WINAPI *lg__uia_return)(HWND, WPARAM, LPARAM, IRawElementProviderSimple *);
static HRESULT (WINAPI *lg__uia_host)(HWND, IRawElementProviderSimple **);
static HRESULT (WINAPI *lg__uia_disconnect)(IRawElementProviderSimple *);
static BOOL (WINAPI *lg__uia_listening)(void);
static HRESULT (WINAPI *lg__uia_event)(IRawElementProviderSimple *, EVENTID);
static HRESULT (WINAPI *lg__uia_property_event)(IRawElementProviderSimple *, PROPERTYID, VARIANT, VARIANT);
static HRESULT (WINAPI *lg__uia_structure_event)(IRawElementProviderSimple *, enum StructureChangeType, int *, int);
static HRESULT (WINAPI *lg__uia_notification)(IRawElementProviderSimple *, enum NotificationKind, enum NotificationProcessing, BSTR, BSTR);
static HRESULT (WINAPI *lg__uia_unsupported_value)(IUnknown **);
static BOOL (WINAPI *lg__uia_physical)(HWND, LPPOINT);
static BSTR (WINAPI *lg__uia_alloc_string)(const OLECHAR *, UINT);
static void (WINAPI *lg__uia_free_string)(BSTR);
static UINT (WINAPI *lg__uia_string_length)(BSTR);
static SAFEARRAY *(WINAPI *lg__uia_array)(VARTYPE, LONG, ULONG);
static HRESULT (WINAPI *lg__uia_array_put)(SAFEARRAY *, LONG *, void *);
static HRESULT (WINAPI *lg__uia_array_free)(SAFEARRAY *);

static int lg__uia_load(void) {
    static int loaded;
    HMODULE uia, ole;
    if (loaded) return lg__uia_return != NULL;
    loaded = 1;
    /* COM clients can hold providers after the window has closed. Keep these functions loaded. */
    uia = LoadLibraryW(L"uiautomationcore.dll");
    ole = LoadLibraryW(L"oleaut32.dll");
    if (!uia || !ole) return 0;
#define LG__UIA_LOAD(out, dll, name, type) out = (type)(void (*)(void))GetProcAddress(dll, name)
    LG__UIA_LOAD(lg__uia_return, uia, "UiaReturnRawElementProvider", LRESULT (WINAPI *)(HWND, WPARAM, LPARAM, IRawElementProviderSimple *));
    LG__UIA_LOAD(lg__uia_host, uia, "UiaHostProviderFromHwnd", HRESULT (WINAPI *)(HWND, IRawElementProviderSimple **));
    LG__UIA_LOAD(lg__uia_disconnect, uia, "UiaDisconnectProvider", HRESULT (WINAPI *)(IRawElementProviderSimple *));
    LG__UIA_LOAD(lg__uia_listening, uia, "UiaClientsAreListening", BOOL (WINAPI *)(void));
    LG__UIA_LOAD(lg__uia_event, uia, "UiaRaiseAutomationEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, EVENTID));
    LG__UIA_LOAD(lg__uia_property_event, uia, "UiaRaiseAutomationPropertyChangedEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, PROPERTYID, VARIANT, VARIANT));
    LG__UIA_LOAD(lg__uia_structure_event, uia, "UiaRaiseStructureChangedEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, enum StructureChangeType, int *, int));
    LG__UIA_LOAD(lg__uia_notification, uia, "UiaRaiseNotificationEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, enum NotificationKind, enum NotificationProcessing, BSTR, BSTR));
    LG__UIA_LOAD(lg__uia_unsupported_value, uia, "UiaGetReservedNotSupportedValue", HRESULT (WINAPI *)(IUnknown **));
    LG__UIA_LOAD(lg__uia_physical, GetModuleHandleW(L"user32.dll"), "LogicalToPhysicalPointForPerMonitorDPI", BOOL (WINAPI *)(HWND, LPPOINT));
    LG__UIA_LOAD(lg__uia_alloc_string, ole, "SysAllocStringLen", BSTR (WINAPI *)(const OLECHAR *, UINT));
    LG__UIA_LOAD(lg__uia_free_string, ole, "SysFreeString", void (WINAPI *)(BSTR));
    LG__UIA_LOAD(lg__uia_string_length, ole, "SysStringLen", UINT (WINAPI *)(BSTR));
    LG__UIA_LOAD(lg__uia_array, ole, "SafeArrayCreateVector", SAFEARRAY *(WINAPI *)(VARTYPE, LONG, ULONG));
    LG__UIA_LOAD(lg__uia_array_put, ole, "SafeArrayPutElement", HRESULT (WINAPI *)(SAFEARRAY *, LONG *, void *));
    LG__UIA_LOAD(lg__uia_array_free, ole, "SafeArrayDestroy", HRESULT (WINAPI *)(SAFEARRAY *));
#undef LG__UIA_LOAD
    if (!lg__uia_host || !lg__uia_alloc_string || !lg__uia_free_string || !lg__uia_string_length ||
        !lg__uia_array || !lg__uia_array_put || !lg__uia_array_free) lg__uia_return = NULL;
    return lg__uia_return != NULL;
}

static BSTR lg__uia_wide(const char *text) {
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    BSTR wide = length ? lg__uia_alloc_string(NULL, (UINT)(length - 1)) : NULL;
    if (wide) MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, length);
    return wide;
}

static void lg__uia_unref(lg__uia_provider *provider) {
    if (InterlockedDecrement(&provider->refs) == 0) HeapFree(GetProcessHeap(), 0, provider);
}

static lg__uia_interface *lg__uia_ref(lg__uia_provider *provider, int iface) {
    InterlockedIncrement(&provider->refs);
    return &provider->iface[iface];
}

static IRawElementProviderSimple *lg__uia_simple(lg__uia_provider *provider) {
    return (IRawElementProviderSimple *)&provider->iface[LG__UIA_SIMPLE];
}

static ULONG STDMETHODCALLTYPE lg__uia_add_ref(lg__uia_interface *self) {
    return (ULONG)InterlockedIncrement(&self->owner->refs);
}

static ULONG STDMETHODCALLTYPE lg__uia_release(lg__uia_interface *self) {
    lg__uia_provider *provider = self->owner;
    LONG count = InterlockedDecrement(&provider->refs);
    if (!count) HeapFree(GetProcessHeap(), 0, provider);
    return (ULONG)count;
}

static int lg__uia_row_for_id(const lg__uia_tree *tree, unsigned int id) {
    int index;
    if (!tree) return -1;
    if (!id) return 0;
    index = lg__ax_lookup(tree->nodes, tree->map, tree->map_cap, id);
    return index < 0 ? -1 : index + 1;
}

static int lg__uia_find(const lg__uia_tree *tree, const lg__uia_provider *provider) {
    int row = lg__uia_row_for_id(tree, provider->id);
    return row >= 0 && tree->rows[row].provider == provider ? row : -1;
}

static const lg_access_node *lg__uia_node(const lg__uia_tree *tree, int row) {
    return row > 0 ? &tree->nodes[row - 1] : NULL;
}

static int lg__uia_selected(const lg_access_node *node) {
    return (node->state & (node->role == LG_ROLE_RADIO ? LG_ACCESS_CHECKED : LG_ACCESS_SELECTED)) != 0;
}

static int lg__uia_read_only(const lg_access_node *node) {
    return !(node->state & LG_ACCESS_EDITABLE) || (node->state & LG_ACCESS_READ_ONLY);
}

static unsigned int lg__uia_patterns(const lg_access_node *node) {
    unsigned int patterns = 0;
    if (!node) return 0;
    if (node->state & LG_ACCESS_EXPANDABLE) patterns |= 1U << LG__UIA_EXPAND;
    if ((node->state & LG_ACCESS_CHECKABLE) && node->role != LG_ROLE_RADIO) patterns |= 1U << LG__UIA_TOGGLE;
    if ((node->state & LG_ACCESS_SELECTABLE) || node->role == LG_ROLE_RADIO) patterns |= 1U << LG__UIA_SELECT_ITEM;
    if (node->state & LG_ACCESS_FOCUSABLE) patterns |= 1U << LG__UIA_SCROLL_ITEM;
    switch (node->role) {
    case LG_ROLE_BUTTON: case LG_ROLE_LINK: case LG_ROLE_MENU_ITEM:
        if (!(node->state & LG_ACCESS_EXPANDABLE)) patterns |= 1U << LG__UIA_INVOKE;
        break;
    case LG_ROLE_SLIDER: case LG_ROLE_PROGRESS: case LG_ROLE_SPIN_BUTTON: case LG_ROLE_SPLITTER:
        patterns |= 1U << LG__UIA_RANGE;
        break;
    case LG_ROLE_TEXT_FIELD: case LG_ROLE_TEXT_EDITOR:
        patterns |= 1U << LG__UIA_TEXT;
        /* fall through */
    case LG_ROLE_COMBO_BOX:
        patterns |= 1U << LG__UIA_VALUE;
        break;
    case LG_ROLE_LIST: case LG_ROLE_TAB_LIST: case LG_ROLE_TREE:
        patterns |= 1U << LG__UIA_SELECTION;
        break;
    }
    return patterns;
}

static const GUID lg__uia_iids[] = {
    {0xd6dd68d1, 0x86fd, 0x4332, {0x86,0x66,0x9a,0xbe,0xde,0xa2,0xd2,0x4c}},
    {0xf7063da8, 0x8359, 0x439c, {0x92,0x97,0xbb,0xc5,0x29,0x9a,0x7d,0x87}},
    {0x620ce2a5, 0xab8f, 0x40a9, {0x86,0xcb,0xde,0x3c,0x75,0x59,0x9b,0x58}},
    {0x54fcb24b, 0xe18e, 0x47a2, {0xb4,0xd3,0xec,0xcb,0xe7,0x75,0x99,0xa2}},
    {0x56d00bd0, 0xc4f4, 0x433c, {0xa8,0x36,0x1a,0x52,0xa5,0x7e,0x08,0x92}},
    {0x36dc7aef, 0x33e6, 0x4691, {0xaf,0xe1,0x2b,0xe7,0x27,0x4b,0x3d,0x33}},
    {0xc7935180, 0x6fb3, 0x4201, {0xb1,0x74,0x7d,0xf7,0x3a,0xdb,0xf6,0x4a}},
    {0xd847d3a5, 0xcab0, 0x4a98, {0x8c,0x32,0xec,0xb4,0x5c,0x59,0xad,0x24}},
    {0xfb8b03af, 0x3bdf, 0x48d4, {0xbd,0x36,0x1a,0x65,0x79,0x3b,0xe1,0x68}},
    {0x2acad808, 0xb2d4, 0x452d, {0xa4,0x07,0x91,0xff,0x1a,0xd1,0x67,0xb2}},
    {0x2360c714, 0x4bf1, 0x4b26, {0xba,0x65,0x9b,0x21,0x31,0x61,0x27,0xeb}},
    {0x3589c92c, 0x63f3, 0x4367, {0x99,0xbb,0xad,0xa6,0x53,0xb7,0x7c,0xf2}}
};
static const GUID lg__uia_unknown = {0, 0, 0, {0xc0,0,0,0,0,0,0,0x46}};

#ifdef __cplusplus
#define LG__UIA_IID(iid) (&(iid))
#else
#define LG__UIA_IID(iid) (iid)
#endif

static HRESULT STDMETHODCALLTYPE lg__uia_query(lg__uia_interface *self, REFIID iid, void **out) {
    lg__uia_provider *provider = self->owner;
    int i;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!memcmp(LG__UIA_IID(iid), &lg__uia_unknown, sizeof(GUID))) i = LG__UIA_SIMPLE;
    else {
        for (i = 0; i < LG__UIA_INTERFACE_COUNT; i++)
            if (!memcmp(LG__UIA_IID(iid), &lg__uia_iids[i], sizeof(GUID))) break;
    }
    if (i == LG__UIA_INTERFACE_COUNT || !provider->iface[i].vtbl) return E_NOINTERFACE;
    *out = lg__uia_ref(provider, i);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_options(lg__uia_interface *self, enum ProviderOptions *out) {
    (void)self;
    *out = ProviderOptions_ServerSideProvider;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_pattern(lg__uia_interface *self, PATTERNID id, IUnknown **out) {
    const PATTERNID patterns[] = {
        UIA_InvokePatternId, UIA_TogglePatternId, UIA_RangeValuePatternId, UIA_ValuePatternId,
        UIA_ExpandCollapsePatternId, UIA_SelectionPatternId, UIA_SelectionItemPatternId, UIA_ScrollItemPatternId,
        UIA_TextPatternId
    };
    int i, row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) {
        unsigned int available = lg__uia_patterns(lg__uia_node(lg__uia_current, row));
        for (i = 0; i < (int)(sizeof patterns / sizeof *patterns); i++) {
            int iface = LG__UIA_INVOKE + i;
            if (id == patterns[i] && (available & (1U << iface))) {
                *out = (IUnknown *)lg__uia_ref(self->owner, iface);
                break;
            }
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static int lg__uia_control_type(int role) {
    switch (role) {
    case LG_ROLE_WINDOW: case LG_ROLE_DIALOG: case LG_ROLE_PANEL: case LG_ROLE_POPUP: return UIA_PaneControlTypeId;
    case LG_ROLE_TOOLBAR: return UIA_ToolBarControlTypeId;
    case LG_ROLE_STATUS: return UIA_StatusBarControlTypeId;
    case LG_ROLE_LABEL: case LG_ROLE_HEADING: return UIA_TextControlTypeId;
    case LG_ROLE_LINK: return UIA_HyperlinkControlTypeId;
    case LG_ROLE_IMAGE: return UIA_ImageControlTypeId;
    case LG_ROLE_SEPARATOR: return UIA_SeparatorControlTypeId;
    case LG_ROLE_BUTTON: case LG_ROLE_TOGGLE_BUTTON: case LG_ROLE_EXPANDER: return UIA_ButtonControlTypeId;
    case LG_ROLE_CHECKBOX: return UIA_CheckBoxControlTypeId;
    case LG_ROLE_RADIO: return UIA_RadioButtonControlTypeId;
    case LG_ROLE_SLIDER: return UIA_SliderControlTypeId;
    case LG_ROLE_PROGRESS: return UIA_ProgressBarControlTypeId;
    case LG_ROLE_TEXT_FIELD: case LG_ROLE_TEXT_EDITOR: case LG_ROLE_PASSWORD_FIELD: return UIA_EditControlTypeId;
    case LG_ROLE_COMBO_BOX: return UIA_ComboBoxControlTypeId;
    case LG_ROLE_LIST: return UIA_ListControlTypeId;
    case LG_ROLE_LIST_ITEM: return UIA_ListItemControlTypeId;
    case LG_ROLE_MENU_BAR: return UIA_MenuBarControlTypeId;
    case LG_ROLE_MENU: return UIA_MenuControlTypeId;
    case LG_ROLE_MENU_ITEM: case LG_ROLE_CHECK_MENU_ITEM: return UIA_MenuItemControlTypeId;
    case LG_ROLE_TOOLTIP: return UIA_ToolTipControlTypeId;
    case LG_ROLE_TAB_LIST: return UIA_TabControlTypeId;
    case LG_ROLE_TAB: return UIA_TabItemControlTypeId;
    case LG_ROLE_TABLE: return UIA_TableControlTypeId;
    case LG_ROLE_CELL: return UIA_DataItemControlTypeId;
    case LG_ROLE_COLUMN_HEADER: return UIA_HeaderItemControlTypeId;
    case LG_ROLE_TREE: return UIA_TreeControlTypeId;
    case LG_ROLE_TREE_ITEM: return UIA_TreeItemControlTypeId;
    case LG_ROLE_DOCUMENT: return UIA_DocumentControlTypeId;
    case LG_ROLE_SPIN_BUTTON: return UIA_SpinnerControlTypeId;
    case LG_ROLE_SPLITTER: return UIA_ThumbControlTypeId;
    default: return UIA_GroupControlTypeId;
    }
}

static void lg__uia_bool(VARIANT *out, int value) {
    V_VT(out) = VT_BOOL; V_BOOL(out) = value ? VARIANT_TRUE : VARIANT_FALSE;
}

static void lg__uia_int(VARIANT *out, int value) {
    V_VT(out) = VT_I4; V_I4(out) = value;
}

static void lg__uia_number(VARIANT *out, double value) {
    V_VT(out) = VT_R8; V_R8(out) = value;
}

static HRESULT lg__uia_string(VARIANT *out, const char *text) {
    BSTR value = lg__uia_wide(text);
    if (!value) return E_OUTOFMEMORY;
    V_VT(out) = VT_BSTR; V_BSTR(out) = value;
    return S_OK;
}

static HRESULT lg__uia_get_property(const lg__uia_tree *tree, int row, PROPERTYID id, VARIANT *out) {
    const lg_access_node *node = lg__uia_node(tree, row);
    int flags = node ? node->state : LG_ACCESS_FOCUSABLE;
    memset(out, 0, sizeof *out);
    /* Microsoft's C headers declare the IDs as const long. */
    if (id == UIA_ControlTypePropertyId)
        lg__uia_int(out, node ? lg__uia_control_type(node->role) : UIA_WindowControlTypeId);
    else if (id == UIA_FrameworkIdPropertyId) return lg__uia_string(out, "Loguia");
    else if (id == UIA_NamePropertyId && node) return lg__uia_string(out, node->name); /* the HWND supplies its own title */
    else if (id == UIA_HelpTextPropertyId && node) return lg__uia_string(out, node->description);
    else if (id == UIA_AcceleratorKeyPropertyId && node) return lg__uia_string(out, node->shortcut);
    else if (id == UIA_HasKeyboardFocusPropertyId) lg__uia_bool(out, tree->active && tree->focus == row);
    else if (id == UIA_IsKeyboardFocusablePropertyId) lg__uia_bool(out, flags & LG_ACCESS_FOCUSABLE);
    else if (id == UIA_IsEnabledPropertyId) lg__uia_bool(out, !(flags & LG_ACCESS_DISABLED));
    else if (id == UIA_IsOffscreenPropertyId)
        lg__uia_bool(out, (flags & LG_ACCESS_OFFSCREEN) || tree->offscreen);
    else if (id == UIA_IsPasswordPropertyId) lg__uia_bool(out, node && node->role == LG_ROLE_PASSWORD_FIELD);
    else if (id == UIA_IsControlElementPropertyId) lg__uia_bool(out, 1);
    else if (id == UIA_IsContentElementPropertyId) lg__uia_bool(out, !node || node->role != LG_ROLE_SEPARATOR);
    else if (id == UIA_IsRequiredForFormPropertyId) lg__uia_bool(out, flags & LG_ACCESS_REQUIRED);
    else if (id == UIA_IsDataValidForFormPropertyId) lg__uia_bool(out, !(flags & LG_ACCESS_INVALID));
    else if (node) {
        if (id == UIA_ValueValuePropertyId && (lg__uia_patterns(node) & (1U << LG__UIA_VALUE)))
            return lg__uia_string(out, node->text);
        else if (id == UIA_ValueIsReadOnlyPropertyId) lg__uia_bool(out, lg__uia_read_only(node));
        else if (id == UIA_RangeValueValuePropertyId) lg__uia_number(out, node->value);
        else if (id == UIA_RangeValueMinimumPropertyId) lg__uia_number(out, node->min);
        else if (id == UIA_RangeValueMaximumPropertyId) lg__uia_number(out, node->max);
        else if (id == UIA_ToggleToggleStatePropertyId)
            lg__uia_int(out, (flags & LG_ACCESS_CHECKED) ? ToggleState_On : ToggleState_Off);
        else if (id == UIA_ExpandCollapseExpandCollapseStatePropertyId)
            lg__uia_int(out, (flags & LG_ACCESS_EXPANDED) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed);
        else if (id == UIA_SelectionItemIsSelectedPropertyId) lg__uia_bool(out, lg__uia_selected(node));
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_property(lg__uia_interface *self, PROPERTYID id, VARIANT *out) {
    int row;
    HRESULT result = LG__UIA_UNAVAILABLE;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row >= 0) result = lg__uia_get_property(lg__uia_current, row, id, out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_host_provider(lg__uia_interface *self, IRawElementProviderSimple **out) {
    int row;
    HWND hwnd = NULL;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (!row) hwnd = lg__uia_current->hwnd;
    ReleaseSRWLockShared(&lg__uia_lock);
    if (hwnd) return lg__uia_host(hwnd, out);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_navigate(lg__uia_interface *self, enum NavigateDirection direction,
                                                    IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int row, target = -1;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row >= 0) {
        const lg__uia_row *entry = &tree->rows[row];
        switch (direction) {
        case NavigateDirection_Parent: target = entry->parent; break;
        case NavigateDirection_FirstChild: target = entry->first; break;
        case NavigateDirection_LastChild: target = entry->last; break;
        case NavigateDirection_NextSibling: target = entry->next; break;
        case NavigateDirection_PreviousSibling: target = entry->previous; break;
        }
        if (target >= 0) *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[target].provider, LG__UIA_FRAGMENT);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_runtime_id(lg__uia_interface *self, SAFEARRAY **out) {
    int row;
    LONG first = 0, second = 1, append = 3;    /* UiaAppendRuntimeId */
    LONG id = (LONG)self->owner->id;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    if (row < 0) return LG__UIA_UNAVAILABLE;
    if (!row) return S_OK;                    /* UI Automation already has an ID for this HWND */
    *out = lg__uia_array(VT_I4, 0, 2);
    if (!*out) return E_OUTOFMEMORY;
    if (FAILED(lg__uia_array_put(*out, &first, &append)) || FAILED(lg__uia_array_put(*out, &second, &id))) {
        lg__uia_array_free(*out);
        *out = NULL;
        return E_FAIL;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_bounds(lg__uia_interface *self, struct UiaRect *out) {
    const lg__uia_tree *tree;
    int row;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        const lg_access_node *node = lg__uia_node(tree, row);
        out->left = tree->origin.x + node->x * tree->scale_x;
        out->top = tree->origin.y + node->y * tree->scale_y;
        out->width = node->w * tree->scale_x;
        out->height = node->h * tree->scale_y;
    } else if (!row) {
        out->left = tree->window.left; out->top = tree->window.top;
        out->width = tree->window.right - tree->window.left;
        out->height = tree->window.bottom - tree->window.top;
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_embedded(lg__uia_interface *self, SAFEARRAY **out) {
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_fragment_root(lg__uia_interface *self, IRawElementProviderFragmentRoot **out) {
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row >= 0) *out = (IRawElementProviderFragmentRoot *)lg__uia_ref(lg__uia_current->rows[0].provider, LG__UIA_ROOT);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_from_point(lg__uia_interface *self, double x, double y, IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int i, row, hit = -1;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (!row && !tree->offscreen) {
        RECT rect = tree->window;
        if (x >= rect.left && y >= rect.top && x < rect.right && y < rect.bottom) {
            hit = 0;
            x = (x - tree->origin.x) / tree->scale_x;
            y = (y - tree->origin.y) / tree->scale_y;
            for (i = tree->count; i > 0; i--) {
                const lg_access_node *node = lg__uia_node(tree, i);
                const lg__uia_node_geometry *geometry = &tree->rows[i].geometry;
                lg__rect clip = geometry->clip;
                if (tree->rows[i].provider && !(node->state & LG_ACCESS_OFFSCREEN) &&
                    (!hit || geometry->layer > tree->rows[hit].geometry.layer) &&
                    x >= clip.x && y >= clip.y && x < clip.x + clip.w && y < clip.y + clip.h &&
                    x >= node->x && y >= node->y && x < node->x + node->w && y < node->y + node->h)
                    hit = i;
            }
        }
        if (hit >= 0) *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[hit].provider, LG__UIA_FRAGMENT);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_focus(lg__uia_interface *self, IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (!row && tree->active)
        *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[tree->focus].provider, LG__UIA_FRAGMENT);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

/* Requires the exclusive lock. Ownership of text passes to the queue on success. */
static HRESULT lg__uia_enqueue(lg__uia_provider *provider, int action, float value, char *text, int start, int end) {
    int i;
    for (i = 0; i < lg__uia_pending; i++)
        if (lg__uia_requests[i].provider == provider && lg__uia_requests[i].action == action) break;
    if (i == (int)(sizeof lg__uia_requests / sizeof *lg__uia_requests)) return E_FAIL;
    if (!PostMessageW(lg__uia_current->hwnd, LG__UIA_WAKE, 0, 0)) return E_FAIL;
    if (i == lg__uia_pending) {
        lg__uia_ref(provider, LG__UIA_SIMPLE);
        lg__uia_pending++;
    } else if (lg__uia_requests[i].text) {
        HeapFree(GetProcessHeap(), 0, lg__uia_requests[i].text);
    }
    lg__uia_requests[i].provider = provider;
    lg__uia_requests[i].action = action;
    lg__uia_requests[i].value = value;
    lg__uia_requests[i].text = text;
    lg__uia_requests[i].start = start;
    lg__uia_requests[i].end = end;
    return S_OK;
}

static HRESULT lg__uia_action(lg__uia_interface *self, int iface, int action, double value, char *text) {
    const lg_access_node *node;
    int row;
    HRESULT result = LG__UIA_UNAVAILABLE;
    AcquireSRWLockExclusive(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    node = lg__uia_node(lg__uia_current, row);
    if (row >= 0) {
        if (node && (node->state & LG_ACCESS_DISABLED)) result = LG__UIA_DISABLED;
        else if (iface && !(lg__uia_patterns(node) & (1U << iface))) result = LG__UIA_INVALID_OPERATION;
        else if (action == LG_ACCESS_FOCUS && node && !(node->state & LG_ACCESS_FOCUSABLE)) result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_RANGE && (node->role == LG_ROLE_PROGRESS || (node->state & LG_ACCESS_READ_ONLY)))
            result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_RANGE && !(value >= node->min && value <= node->max)) result = E_INVALIDARG;
        else if (iface == LG__UIA_VALUE && lg__uia_read_only(node)) result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_SELECT_ITEM && lg__uia_selected(node)) result = S_OK;
        else {
            result = lg__uia_enqueue(self->owner, action, (float)value, text, 0, 0);
            if (SUCCEEDED(result)) text = NULL;
        }
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    if (text) HeapFree(GetProcessHeap(), 0, text);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_set_focus(lg__uia_interface *self) {
    return lg__uia_action(self, 0, LG_ACCESS_FOCUS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_invoke(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_INVOKE, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_toggle(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_TOGGLE, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_toggle_state(lg__uia_interface *self, enum ToggleState *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ToggleToggleStatePropertyId, &value);
    *out = V_VT(&value) == VT_I4 ? (enum ToggleState)V_I4(&value) : ToggleState_Off;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_set_number(lg__uia_interface *self, double value) {
    return lg__uia_action(self, LG__UIA_RANGE, LG_ACCESS_SET_VALUE, value, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_range_read_only(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = TRUE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) {
        const lg_access_node *node = lg__uia_node(lg__uia_current, row);
        *out = node->role == LG_ROLE_PROGRESS || (node->state & LG_ACCESS_READ_ONLY);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

#define LG__UIA_RANGE_GET(fn, field) \
    static HRESULT STDMETHODCALLTYPE fn(lg__uia_interface *self, double *out) { \
        int row; \
        *out = 0; \
        AcquireSRWLockShared(&lg__uia_lock); \
        row = lg__uia_find(lg__uia_current, self->owner); \
        if (row > 0) { \
            const lg_access_node *node = lg__uia_node(lg__uia_current, row); \
            *out = (field); \
        } \
        ReleaseSRWLockShared(&lg__uia_lock); \
        return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK; \
    }
LG__UIA_RANGE_GET(lg__uia_range_value, node->value)
LG__UIA_RANGE_GET(lg__uia_range_minimum, node->min)
LG__UIA_RANGE_GET(lg__uia_range_maximum, node->max)
LG__UIA_RANGE_GET(lg__uia_range_small_change, node->step)
LG__UIA_RANGE_GET(lg__uia_range_large_change, node->step > 0 ? lg__min(node->step * 10, node->max - node->min) : 0)
#undef LG__UIA_RANGE_GET

static HRESULT STDMETHODCALLTYPE lg__uia_set_text(lg__uia_interface *self, LPCWSTR value) {
    int length;
    char *utf8;
    if (!value) return E_INVALIDARG;
    length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, NULL, 0, NULL, NULL);
    if (!length) return E_INVALIDARG;
    utf8 = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)length);
    if (!utf8) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, utf8, length, NULL, NULL);
    return lg__uia_action(self, LG__UIA_VALUE, LG_ACCESS_SET_TEXT, 0, utf8);
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_value(lg__uia_interface *self, BSTR *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ValueValuePropertyId, &value);
    *out = V_VT(&value) == VT_BSTR ? V_BSTR(&value) : NULL;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_value_read_only(lg__uia_interface *self, BOOL *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ValueIsReadOnlyPropertyId, &value);
    *out = V_VT(&value) != VT_BOOL || V_BOOL(&value) == VARIANT_TRUE;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_expand(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_EXPAND, LG_ACCESS_SET_EXPANDED, 1, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_collapse(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_EXPAND, LG_ACCESS_SET_EXPANDED, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_expand_state(lg__uia_interface *self, enum ExpandCollapseState *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ExpandCollapseExpandCollapseStatePropertyId, &value);
    *out = V_VT(&value) == VT_I4 ? (enum ExpandCollapseState)V_I4(&value) : ExpandCollapseState_LeafNode;
    return result;
}

static int lg__uia_selection_parent(const lg__uia_tree *tree, int row) {
    int parent;
    for (parent = tree->rows[row].parent; parent > 0; parent = tree->rows[parent].parent) {
        if (lg__uia_patterns(lg__uia_node(tree, parent)) & (1U << LG__UIA_SELECTION)) return parent;
    }
    return -1;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_selection(lg__uia_interface *self, SAFEARRAY **out) {
    const lg__uia_tree *tree;
    int row, child, count = 0;
    LONG index = 0;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        for (child = tree->rows[row].first; child > 0; child = tree->rows[child].next)
            count += lg__uia_selected(lg__uia_node(tree, child));
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)count);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (child = tree->rows[row].first; SUCCEEDED(result) && child > 0; child = tree->rows[child].next) {
            if (lg__uia_selected(lg__uia_node(tree, child))) {
                result = lg__uia_array_put(*out, &index, lg__uia_simple(tree->rows[child].provider));
                index++;
            }
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_multiple_selection(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = FALSE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_required_selection(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = FALSE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) *out = lg__uia_node(lg__uia_current, row)->role == LG_ROLE_TAB_LIST;
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_select(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_SELECT_ITEM, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_is_selected(lg__uia_interface *self, BOOL *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_SelectionItemIsSelectedPropertyId, &value);
    *out = V_VT(&value) == VT_BOOL && V_BOOL(&value) == VARIANT_TRUE;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_remove_selection(lg__uia_interface *self) {
    BOOL selected;
    HRESULT result = lg__uia_is_selected(self, &selected);
    return SUCCEEDED(result) && selected ? LG__UIA_INVALID_OPERATION : result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_selection_parent(lg__uia_interface *self, IRawElementProviderSimple **out) {
    const lg__uia_tree *tree;
    int row, parent;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        parent = lg__uia_selection_parent(tree, row);
        if (parent > 0) *out = (IRawElementProviderSimple *)lg__uia_ref(tree->rows[parent].provider, LG__UIA_SIMPLE);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_scroll_item(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_SCROLL_ITEM, LG_ACCESS_SHOW, 0, NULL);
}

/* -------- src/window/win32_access_text.c */
/* Included by the Win32 UI Automation bridge after its shared provider code. */

/* Keep line breaks and visible text positions from the actual editor draw pass. */
static void lg__uia_record_text(unsigned int id, const char *text, int start, int end, int next,
                               float x, float y, float height, lg__rect clip, const lg__text_span *spans, int count) {
    lg__uia_layout *layout = &lg__uia_edit_layout;
    lg__uia_line *line;
    int i, j;
    float scale;
    if (!lg__uia_started || !lg__c.ax_on || lg__current != lg__native_context) return;
    if (!lg__ax_grow((void **)&layout->lines, &layout->line_capacity, layout->count + 1, (int)sizeof *line)) return;
    line = &layout->lines[layout->count++];
    memset(line, 0, sizeof *line);
    line->id = id;
    line->start = start;
    line->end = end;
    line->next = next;
    line->positions = -1;
    if (y + height <= clip.y || y >= clip.y + clip.h || clip.w <= 0) return;
    line->clip = lg__r(clip.x, lg__max(clip.y, y), clip.w,
                     lg__min(y + height, clip.y + clip.h) - lg__max(clip.y, y));
    scale = lg__c.pixel_scale;
    x = lg__floor(x * scale) / scale;
    if (next > end) line->trailing = lg__text_w(" ", &" "[1]) / 2;
    if (count > 0 && count <= INT_MAX - layout->span_used &&
        lg__ax_grow((void **)&layout->spans, &layout->span_capacity, layout->span_used + count, (int)sizeof *spans)) {
        line->span_first = layout->span_used;
        line->span_count = count;
        for (i = 0; i < count; i++) {
            lg__text_span *part = &layout->spans[layout->span_used++];
            *part = spans[i];
            part->start += start; part->end += start;
            part->left += x; part->right += x;
        }
        return;
    }
    if (end - start >= INT_MAX - layout->used) return;
    if (!lg__ax_grow((void **)&layout->positions, &layout->position_capacity, layout->used + end - start + 1,
                     (int)sizeof *layout->positions)) return;
    line->positions = layout->used;
    layout->used += end - start + 1;
    for (i = start; i < end; i = j) {
        unsigned int cp;
        const char *after = lg__utf8(text + i, text + end, &cp);
        for (j = i; text + j < after; j++)
            layout->positions[line->positions + j - start] = x;
        x += lg__adv(lg__glyph(cp), cp) * lg__fs();
    }
    layout->positions[line->positions + end - start] = x;
}

typedef struct {
    const void *vtbl;
    lg__uia_provider *provider;
    LONG refs;
    int start, end;                   /* UTF-8 byte offsets, clamped to the current text */
} lg__uia_text_range;

typedef struct {
    const lg__uia_tree *tree;
    const lg__uia_row *row;
    const lg_access_node *node;
    const char *text;
    int length;
} lg__uia_document;

static int lg__uia_document_for(lg__uia_provider *provider, lg__uia_document *doc) {
    int row = lg__uia_find(lg__uia_current, provider);
    const lg_access_node *node = lg__uia_node(lg__uia_current, row);
    if (!node || !(lg__uia_patterns(node) & (1U << LG__UIA_TEXT))) return 0;
    doc->tree = lg__uia_current;
    doc->row = &doc->tree->rows[row];
    doc->node = node;
    doc->text = node->text;
    doc->length = (int)strlen(node->text);
    return 1;
}

static int lg__uia_text_offset(const lg__uia_document *doc, int offset) {
    if (offset >= doc->length) return doc->length;
    if (offset < 0) return 0;
    while (offset > 0 && ((unsigned char)doc->text[offset] & 0xC0) == 0x80) offset--;
    return offset;
}

static const lg__uia_line *lg__uia_text_lines(const lg__uia_document *doc) {
    return doc->row->text_count ? doc->tree->layout.lines + doc->row->text_first : NULL;
}

static float lg__uia_text_x(const lg__uia_document *doc, const lg__uia_line *line, int offset) {
    if (offset > line->end)
        return doc->tree->layout.positions[line->positions + line->end - line->start] + line->trailing;
    return doc->tree->layout.positions[line->positions + offset - line->start];
}

static int lg__uia_offset_at(const lg__uia_document *doc, const lg__uia_line *line, double x) {
    int at, next;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        for (at = 0; at < line->span_count; at++) {
            const lg__text_span *part = &spans[at];
            if (x < (part->left + part->right) / 2) return part->rtl ? part->end : part->start;
            if (x <= part->right || at + 1 == line->span_count) return part->rtl ? part->start : part->end;
        }
    }
    for (at = line->start; at < line->end; at = next) {
        next = lg__next_char(doc->text, at, line->end);
        if (x < (lg__uia_text_x(doc, line, at) + lg__uia_text_x(doc, line, next)) / 2) break;
    }
    return at;
}

static int lg__uia_line_range(const lg__uia_document *doc, const lg__uia_line *line, int *start, int *end) {
    int i;
    const float *positions;
    float left = line->clip.x, right = left + line->clip.w;
    if (doc->tree->offscreen) return 0;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        *start = line->next; *end = line->start;
        for (i = 0; i < line->span_count; i++) {
            const lg__text_span *part = &spans[i];
            if (part->right <= left || part->left >= right) continue;
            if (part->start < *start) *start = part->start;
            if (part->end > *end) *end = part->end;
        }
        if (*end == line->end) *end = line->next;
        return *start < *end;
    }
    if (line->positions < 0) return 0;
    positions = doc->tree->layout.positions + line->positions;
    if (positions[0] > right || positions[line->end - line->start] + line->trailing < left) return 0;
    for (i = line->start; i < line->end;) {
        int next = lg__next_char(doc->text, i, line->end);
        if (positions[next - line->start] >= left) break;
        i = next;
    }
    *start = i;
    while (i < line->end && positions[i - line->start] < right)
        i = lg__next_char(doc->text, i, line->end);
    *end = i == line->end && positions[i - line->start] < right ? line->next : i;
    return 1;
}

static ULONG STDMETHODCALLTYPE lg__uia_text_range_ref(lg__uia_text_range *self) {
    return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG STDMETHODCALLTYPE lg__uia_text_range_unref(lg__uia_text_range *self) {
    LONG remaining = InterlockedDecrement(&self->refs);
    if (!remaining) {
        lg__uia_unref(self->provider);
        HeapFree(GetProcessHeap(), 0, self);
    }
    return (ULONG)remaining;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_range_query(lg__uia_text_range *self, REFIID iid, void **out) {
    static const GUID range = {0x5347ad7b, 0xc355, 0x46f8, {0xaf,0xf5,0x90,0x90,0x33,0x58,0x2f,0x63}};
    if (!out) return E_POINTER;
    *out = NULL;
    if (memcmp(LG__UIA_IID(iid), &range, sizeof(GUID)) && memcmp(LG__UIA_IID(iid), &lg__uia_unknown, sizeof(GUID)))
        return E_NOINTERFACE;
    lg__uia_text_range_ref(self);
    *out = self;
    return S_OK;
}

static HRESULT lg__uia_new_text_range(lg__uia_provider *provider, int start, int end, ITextRangeProvider **out);

static HRESULT STDMETHODCALLTYPE lg__uia_text_clone(lg__uia_text_range *self, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc))
        result = lg__uia_new_text_range(self->provider, lg__uia_text_offset(&doc, self->start),
                                        lg__uia_text_offset(&doc, self->end), out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static const lg__uia_text_range *lg__uia_other_range(const lg__uia_text_range *self, ITextRangeProvider *range) {
    const lg__uia_text_range *other = (const lg__uia_text_range *)range;
    return other && other->vtbl == self->vtbl && other->provider == self->provider ? other : NULL;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_compare(lg__uia_text_range *self, ITextRangeProvider *range, BOOL *out) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    *out = FALSE;
    if (!other) return S_OK;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = lg__uia_text_offset(&doc, self->start) == lg__uia_text_offset(&doc, other->start) &&
                     lg__uia_text_offset(&doc, self->end) == lg__uia_text_offset(&doc, other->end);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static int lg__uia_endpoint(const lg__uia_document *doc, const lg__uia_text_range *range, enum TextPatternRangeEndpoint which) {
    return lg__uia_text_offset(doc, which == TextPatternRangeEndpoint_Start ? range->start : range->end);
}

static void lg__uia_set_endpoint(lg__uia_text_range *range, enum TextPatternRangeEndpoint which, int at) {
    if (which == TextPatternRangeEndpoint_Start) {
        range->start = at;
        if (range->end < at) range->end = at;
    } else {
        range->end = at;
        if (range->start > at) range->start = at;
    }
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_compare_endpoints(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    ITextRangeProvider *range, enum TextPatternRangeEndpoint target, int *out) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    *out = 0;
    if (!other) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = lg__uia_endpoint(&doc, self, which) - lg__uia_endpoint(&doc, other, target);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static int lg__uia_word_class(const lg__uia_document *doc, int at) {
    wchar_t text[2];
    WORD type[2] = {0, 0};
    int end = lg__next_char(doc->text, at, doc->length);
    int count = MultiByteToWideChar(CP_UTF8, 0, doc->text + at, end - at, text, 2);
    if (count) GetStringTypeW(CT_CTYPE1, text, count, type);
    if (type[0] & C1_SPACE) return 0;
    return (type[0] & (C1_ALPHA | C1_DIGIT)) || doc->text[at] == '_' || count == 2 ? 1 : 2;
}

static int lg__uia_unit_boundary(const lg__uia_document *doc, enum TextUnit unit, int at) {
    if (!at || at == doc->length) return 1;
    switch (unit) {
    case TextUnit_Character: return 1;
    case TextUnit_Format: case TextUnit_Word: {
        int group = lg__uia_word_class(doc, at);
        return group && lg__uia_word_class(doc, lg__prev_char(doc->text, at)) != group;
    }
    case TextUnit_Line: {
        const lg__uia_line *lines = lg__uia_text_lines(doc);
        int a = 0, b = doc->row->text_count;
        if (!b) return doc->text[at - 1] == '\n';
        while (a < b) {
            int middle = a + (b - a) / 2;
            if (lines[middle].start == at) return 1;
            if (lines[middle].start < at) a = middle + 1;
            else b = middle;
        }
        return 0;
    }
    case TextUnit_Paragraph: return doc->text[at - 1] == '\n';
    default: return 0;                /* page and document are the whole field */
    }
}

static int lg__uia_step_unit(const lg__uia_document *doc, enum TextUnit unit, int at, int direction) {
    if (unit == TextUnit_Page || unit == TextUnit_Document) return direction < 0 ? 0 : doc->length;
    do {
        at = direction < 0 ? lg__prev_char(doc->text, at) : lg__next_char(doc->text, at, doc->length);
    } while (!lg__uia_unit_boundary(doc, unit, at));
    return at;
}

static int lg__uia_unit_start(const lg__uia_document *doc, enum TextUnit unit, int at) {
    if (at == doc->length && at) at = lg__prev_char(doc->text, at);
    return lg__uia_unit_boundary(doc, unit, at) ? at : lg__uia_step_unit(doc, unit, at, -1);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_expand_unit(lg__uia_text_range *self, enum TextUnit unit) {
    lg__uia_document doc;
    int live;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) {
        self->start = lg__uia_unit_start(&doc, unit, lg__uia_text_offset(&doc, self->start));
        self->end = lg__uia_step_unit(&doc, unit, self->start, 1);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_find_attribute(lg__uia_text_range *self, TEXTATTRIBUTEID id, VARIANT value,
                                                              BOOL backward, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    (void)backward;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        result = S_OK;
        if (id == UIA_IsReadOnlyAttributeId && V_VT(&value) == VT_BOOL &&
            lg__uia_read_only(doc.node) == (V_BOOL(&value) != VARIANT_FALSE))
            result = lg__uia_new_text_range(self->provider, lg__uia_text_offset(&doc, self->start),
                                            lg__uia_text_offset(&doc, self->end), out);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static BSTR lg__uia_text_slice(const char *text, int bytes) {
    int size = bytes ? MultiByteToWideChar(CP_UTF8, 0, text, bytes, NULL, 0) : 0;
    BSTR result = lg__uia_alloc_string(NULL, (UINT)size);
    if (result && size) MultiByteToWideChar(CP_UTF8, 0, text, bytes, result, size);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_find_text(lg__uia_text_range *self, BSTR text, BOOL backward,
                                                         BOOL ignore_case, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    int size = (int)lg__uia_string_length(text);
    *out = NULL;
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        BSTR haystack = lg__uia_text_slice(doc.text + start, end - start);
        result = haystack ? S_OK : E_OUTOFMEMORY;
        if (haystack) {
            int last = (int)lg__uia_string_length(haystack) - size;
            int at = backward ? last : 0, step = backward ? -1 : 1;
            for (; at >= 0 && at <= last; at += step) {
                if ((haystack[at] >= 0xDC00 && haystack[at] < 0xE000) ||
                    (haystack[at + size] >= 0xDC00 && haystack[at + size] < 0xE000)) continue;
                if (CompareStringOrdinal(haystack + at, size, text, size, ignore_case) == CSTR_EQUAL) {
                    int first_byte = WideCharToMultiByte(CP_UTF8, 0, haystack, at, NULL, 0, NULL, NULL);
                    int last_byte = WideCharToMultiByte(CP_UTF8, 0, haystack, at + size, NULL, 0, NULL, NULL);
                    if (at && !first_byte) continue;
                    result = lg__uia_new_text_range(self->provider, start + first_byte, start + last_byte, out);
                    break;
                }
            }
            lg__uia_free_string(haystack);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_attribute(lg__uia_text_range *self, TEXTATTRIBUTEID id, VARIANT *out) {
    lg__uia_document doc;
    int live;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live && id == UIA_IsReadOnlyAttributeId) lg__uia_bool(out, lg__uia_read_only(doc.node));
    ReleaseSRWLockShared(&lg__uia_lock);
    if (!live) return LG__UIA_UNAVAILABLE;
    if (V_VT(out) == VT_EMPTY && lg__uia_unsupported_value) {
        HRESULT result = lg__uia_unsupported_value(&V_UNKNOWN(out));
        if (SUCCEEDED(result)) V_VT(out) = VT_UNKNOWN;
        return result;
    }
    return S_OK;
}

static int lg__uia_range_rect(const lg__uia_document *doc, const lg__uia_line *line, int start, int end, double rect[4]) {
    int a = start > line->start ? start : line->start;
    int b = end < line->next ? end : line->next;
    float left, right;
    if (a >= b || doc->tree->offscreen) return 0;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        int i;
        left = line->clip.x + line->clip.w; right = line->clip.x;
        for (i = 0; i < line->span_count; i++) {
            const lg__text_span *part = &spans[i];
            if (part->end > a && part->start < b) {
                left = lg__min(left, part->left);
                right = lg__max(right, part->right);
            }
            if (b > line->end && part->end == line->end) {
                left = lg__min(left, part->rtl ? part->left - line->trailing : part->right);
                right = lg__max(right, part->rtl ? part->left : part->right + line->trailing);
            }
        }
    } else {
        if (line->positions < 0) return 0;
        left = lg__uia_text_x(doc, line, a);
        right = lg__uia_text_x(doc, line, b);
    }
    left = lg__max(left, line->clip.x);
    right = lg__min(right, line->clip.x + line->clip.w);
    if (right <= left) return 0;
    rect[0] = doc->tree->origin.x + left * doc->tree->scale_x;
    rect[1] = doc->tree->origin.y + line->clip.y * doc->tree->scale_y;
    rect[2] = (right - left) * doc->tree->scale_x;
    rect[3] = line->clip.h * doc->tree->scale_y;
    return 1;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_rects(lg__uia_text_range *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        double rect[4];
        int i, j, count = 0;
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        LONG index = 0;
        for (i = 0; i < doc.row->text_count; i++)
            count += lg__uia_range_rect(&doc, &lines[i], start, end, rect);
        *out = lg__uia_array(VT_R8, 0, (ULONG)count * 4);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (i = 0; SUCCEEDED(result) && index < count * 4 && i < doc.row->text_count; i++) {
            if (!lg__uia_range_rect(&doc, &lines[i], start, end, rect)) continue;
            for (j = 0; j < 4 && SUCCEEDED(result); j++, index++)
                result = lg__uia_array_put(*out, &index, &rect[j]);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_enclosing(lg__uia_text_range *self, IRawElementProviderSimple **out) {
    lg__uia_document doc;
    int live;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = (IRawElementProviderSimple *)lg__uia_ref(self->provider, LG__UIA_SIMPLE);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_get(lg__uia_text_range *self, int maximum, BSTR *out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    if (maximum < -1) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        if (maximum >= 0) {
            int at = start;
            while (at < end && maximum) {
                unsigned int cp;
                const char *next = lg__utf8(doc.text + at, doc.text + end, &cp);
                maximum -= cp > 0xFFFF ? 2 : 1;
                if (maximum < 0) break;
                at = (int)(next - doc.text);
            }
            end = at;
        }
        *out = lg__uia_text_slice(doc.text + start, end - start);
        result = *out ? S_OK : E_OUTOFMEMORY;
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move(lg__uia_text_range *self, enum TextUnit unit, int count, int *out) {
    lg__uia_document doc;
    int live;
    *out = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live && count) {
        int at = lg__uia_text_offset(&doc, self->start);
        int empty = at == lg__uia_text_offset(&doc, self->end);
        int step = count < 0 ? -1 : 1;
        if (!empty) at = lg__uia_unit_start(&doc, unit, at);
        while (*out != count) {
            int next = lg__uia_step_unit(&doc, unit, at, step);
            if (next == at || (!empty && next == doc.length)) break;
            at = next;
            *out += step;
        }
        self->start = at;
        self->end = empty ? at : lg__uia_step_unit(&doc, unit, at, 1);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move_endpoint(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    enum TextUnit unit, int count, int *out) {
    lg__uia_document doc;
    int live;
    *out = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) {
        int at = lg__uia_endpoint(&doc, self, which), step = count < 0 ? -1 : 1;
        while (*out != count) {
            int next = lg__uia_step_unit(&doc, unit, at, step);
            if (next == at) break;
            at = next;
            *out += step;
        }
        lg__uia_set_endpoint(self, which, at);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move_to_range(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    ITextRangeProvider *range, enum TextPatternRangeEndpoint target) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    if (!other) return E_INVALIDARG;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) lg__uia_set_endpoint(self, which, lg__uia_endpoint(&doc, other, target));
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT lg__uia_text_request(lg__uia_text_range *self, int action, BOOL top) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    AcquireSRWLockExclusive(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        if (doc.node->state & LG_ACCESS_DISABLED) result = LG__UIA_DISABLED;
        else result = lg__uia_enqueue(self->provider, action, top != FALSE, NULL,
                                      lg__ax_chars(doc.text, lg__uia_text_offset(&doc, self->start)),
                                      lg__ax_chars(doc.text, lg__uia_text_offset(&doc, self->end)));
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_select(lg__uia_text_range *self) {
    return lg__uia_text_request(self, LG__AX_SELECT_TEXT, FALSE);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_multiselect(lg__uia_text_range *self) {
    (void)self;
    return LG__UIA_INVALID_OPERATION;       /* The editor has a single selection. */
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_scroll(lg__uia_text_range *self, BOOL top) {
    return lg__uia_text_request(self, LG__AX_SCROLL_TEXT, top);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_children(lg__uia_text_range *self, SAFEARRAY **out) {
    lg__uia_document doc;
    int live;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    ReleaseSRWLockShared(&lg__uia_lock);
    if (!live) return LG__UIA_UNAVAILABLE;
    *out = lg__uia_array(VT_UNKNOWN, 0, 0);
    return *out ? S_OK : E_OUTOFMEMORY;
}

#define LG__UIA_TEXT_METHOD(name, ...) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_text_range *, __VA_ARGS__)
#define LG__UIA_TEXT_NOARG(name) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_text_range *)
static const struct {
    LG__UIA_TEXT_METHOD(query, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__uia_text_range *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__uia_text_range *);
    LG__UIA_TEXT_METHOD(clone, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(compare, ITextRangeProvider *, BOOL *);
    LG__UIA_TEXT_METHOD(compare_endpoints, enum TextPatternRangeEndpoint, ITextRangeProvider *, enum TextPatternRangeEndpoint, int *);
    LG__UIA_TEXT_METHOD(expand_unit, enum TextUnit);
    LG__UIA_TEXT_METHOD(find_attribute, TEXTATTRIBUTEID, VARIANT, BOOL, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(find_text, BSTR, BOOL, BOOL, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(attribute, TEXTATTRIBUTEID, VARIANT *);
    LG__UIA_TEXT_METHOD(rects, SAFEARRAY **);
    LG__UIA_TEXT_METHOD(enclosing, IRawElementProviderSimple **);
    LG__UIA_TEXT_METHOD(text, int, BSTR *);
    LG__UIA_TEXT_METHOD(move, enum TextUnit, int, int *);
    LG__UIA_TEXT_METHOD(move_endpoint, enum TextPatternRangeEndpoint, enum TextUnit, int, int *);
    LG__UIA_TEXT_METHOD(move_to_range, enum TextPatternRangeEndpoint, ITextRangeProvider *, enum TextPatternRangeEndpoint);
    LG__UIA_TEXT_NOARG(select);
    LG__UIA_TEXT_NOARG(add_to_selection);
    LG__UIA_TEXT_NOARG(remove_from_selection);
    LG__UIA_TEXT_METHOD(scroll, BOOL);
    LG__UIA_TEXT_METHOD(children, SAFEARRAY **);
} lg__uia_text_range_vtbl = {
    lg__uia_text_range_query, lg__uia_text_range_ref, lg__uia_text_range_unref,
    lg__uia_text_clone, lg__uia_text_compare, lg__uia_text_compare_endpoints, lg__uia_text_expand_unit,
    lg__uia_text_find_attribute, lg__uia_text_find_text, lg__uia_text_attribute, lg__uia_text_rects,
    lg__uia_text_enclosing, lg__uia_text_get, lg__uia_text_move, lg__uia_text_move_endpoint, lg__uia_text_move_to_range,
    lg__uia_text_select, lg__uia_text_multiselect, lg__uia_text_multiselect, lg__uia_text_scroll, lg__uia_text_children
};
#undef LG__UIA_TEXT_NOARG
#undef LG__UIA_TEXT_METHOD

static HRESULT lg__uia_new_text_range(lg__uia_provider *provider, int start, int end, ITextRangeProvider **out) {
    lg__uia_text_range *range = (lg__uia_text_range *)HeapAlloc(GetProcessHeap(), 0, sizeof *range);
    *out = NULL;
    if (!range) return E_OUTOFMEMORY;
    lg__uia_ref(provider, LG__UIA_SIMPLE);
    range->vtbl = &lg__uia_text_range_vtbl;
    range->provider = provider;
    range->refs = 1;
    range->start = start;
    range->end = end;
    *out = (ITextRangeProvider *)range;
    return S_OK;
}

static HRESULT lg__uia_put_text_range(SAFEARRAY *array, LONG index, lg__uia_provider *provider, int start, int end) {
    ITextRangeProvider *range;
    HRESULT result = lg__uia_new_text_range(provider, start, end, &range);
    if (SUCCEEDED(result)) {
        result = lg__uia_array_put(array, &index, range);
        lg__uia_text_range_unref((lg__uia_text_range *)range);
    }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_selection(lg__uia_interface *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        int focused = (doc.node->state & LG_ACCESS_FOCUSED) != 0;
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)focused);
        result = *out ? S_OK : E_OUTOFMEMORY;
        if (SUCCEEDED(result) && focused) {
            int a = lg__ax_bytes(doc.text, doc.node->caret), b = lg__ax_bytes(doc.text, doc.node->selection);
            result = lg__uia_put_text_range(*out, 0, self->owner, a < b ? a : b, a < b ? b : a);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_visible(lg__uia_interface *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        int start, end, i, count = 0;
        LONG index = 0;
        for (i = 0; i < doc.row->text_count; i++)
            count += lg__uia_line_range(&doc, &lines[i], &start, &end);
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)count);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (i = 0; SUCCEEDED(result) && index < count && i < doc.row->text_count; i++) {
            if (lg__uia_line_range(&doc, &lines[i], &start, &end))
                result = lg__uia_put_text_range(*out, index++, self->owner, start, end);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_from_child(lg__uia_interface *self, IRawElementProviderSimple *child,
                                                         ITextRangeProvider **out) {
    (void)self; (void)child;
    *out = NULL;
    return E_INVALIDARG;              /* Plain text has no embedded elements. */
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_from_point(lg__uia_interface *self, struct UiaPoint point, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        double x = (point.x - doc.tree->origin.x) / doc.tree->scale_x;
        double y = (point.y - doc.tree->origin.y) / doc.tree->scale_y;
        const lg__uia_line *nearest = NULL;
        int i, at = 0;
        for (i = 0; i < doc.row->text_count; i++) {
            if (lines[i].positions < 0 && !lines[i].span_count) continue;
            nearest = &lines[i];
            if (y < nearest->clip.y + nearest->clip.h) break;
        }
        if (nearest) {
            if (x < nearest->clip.x) x = nearest->clip.x;
            if (x > nearest->clip.x + nearest->clip.w) x = nearest->clip.x + nearest->clip.w;
            at = lg__uia_offset_at(&doc, nearest, x);
        }
        result = lg__uia_new_text_range(self->owner, at, at, out);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_document(lg__uia_interface *self, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) result = lg__uia_new_text_range(self->owner, 0, doc.length, out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_selection_support(lg__uia_interface *self, enum SupportedTextSelection *out) {
    lg__uia_document doc;
    int live;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->owner, &doc);
    ReleaseSRWLockShared(&lg__uia_lock);
    *out = live ? SupportedTextSelection_Single : SupportedTextSelection_None;
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

#define LG__UIA_METHOD(name, ...) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_interface *, __VA_ARGS__)
#define LG__UIA_NOARG(name) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_interface *)
#define LG__UIA_IUNKNOWN \
    LG__UIA_METHOD(query, REFIID, void **); \
    ULONG (STDMETHODCALLTYPE *add_ref)(lg__uia_interface *); \
    ULONG (STDMETHODCALLTYPE *release)(lg__uia_interface *)
#define LG__UIA_COM lg__uia_query, lg__uia_add_ref, lg__uia_release

/* Method order and signatures follow the UI Automation provider interfaces. */
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(options, enum ProviderOptions *);
    LG__UIA_METHOD(pattern, PATTERNID, IUnknown **);
    LG__UIA_METHOD(property, PROPERTYID, VARIANT *);
    LG__UIA_METHOD(host, IRawElementProviderSimple **);
} lg__uia_simple_vtbl = {
    LG__UIA_COM, lg__uia_options, lg__uia_pattern, lg__uia_property, lg__uia_host_provider
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(navigate, enum NavigateDirection, IRawElementProviderFragment **);
    LG__UIA_METHOD(runtime_id, SAFEARRAY **);
    LG__UIA_METHOD(bounds, struct UiaRect *);
    LG__UIA_METHOD(embedded, SAFEARRAY **);
    LG__UIA_NOARG(set_focus);
    LG__UIA_METHOD(root, IRawElementProviderFragmentRoot **);
} lg__uia_fragment_vtbl = {
    LG__UIA_COM, lg__uia_navigate, lg__uia_runtime_id, lg__uia_bounds, lg__uia_embedded,
    lg__uia_set_focus, lg__uia_fragment_root
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(from_point, double, double, IRawElementProviderFragment **);
    LG__UIA_METHOD(get_focus, IRawElementProviderFragment **);
} lg__uia_root_vtbl = {LG__UIA_COM, lg__uia_from_point, lg__uia_get_focus};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(invoke);
} lg__uia_invoke_vtbl = {LG__UIA_COM, lg__uia_invoke};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(toggle);
    LG__UIA_METHOD(state, enum ToggleState *);
} lg__uia_toggle_vtbl = {LG__UIA_COM, lg__uia_toggle, lg__uia_toggle_state};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(set, double);
    LG__UIA_METHOD(value, double *);
    LG__UIA_METHOD(read_only, BOOL *);
    LG__UIA_METHOD(maximum, double *);
    LG__UIA_METHOD(minimum, double *);
    LG__UIA_METHOD(large_change, double *);
    LG__UIA_METHOD(small_change, double *);
} lg__uia_range_vtbl = {
    LG__UIA_COM, lg__uia_set_number, lg__uia_range_value, lg__uia_range_read_only,
    lg__uia_range_maximum, lg__uia_range_minimum, lg__uia_range_large_change, lg__uia_range_small_change
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(set, LPCWSTR);
    LG__UIA_METHOD(value, BSTR *);
    LG__UIA_METHOD(read_only, BOOL *);
} lg__uia_value_vtbl = {LG__UIA_COM, lg__uia_set_text, lg__uia_get_value, lg__uia_value_read_only};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(expand);
    LG__UIA_NOARG(collapse);
    LG__UIA_METHOD(state, enum ExpandCollapseState *);
} lg__uia_expand_vtbl = {LG__UIA_COM, lg__uia_expand, lg__uia_collapse, lg__uia_expand_state};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(get_selection, SAFEARRAY **);
    LG__UIA_METHOD(multiple, BOOL *);
    LG__UIA_METHOD(required, BOOL *);
} lg__uia_selection_vtbl = {LG__UIA_COM, lg__uia_get_selection, lg__uia_multiple_selection, lg__uia_required_selection};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(select);
    LG__UIA_NOARG(add);
    LG__UIA_NOARG(remove);
    LG__UIA_METHOD(is_selected, BOOL *);
    LG__UIA_METHOD(parent, IRawElementProviderSimple **);
} lg__uia_select_item_vtbl = {
    LG__UIA_COM, lg__uia_select, lg__uia_select, lg__uia_remove_selection,
    lg__uia_is_selected, lg__uia_get_selection_parent
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(scroll_item);
} lg__uia_scroll_item_vtbl = {LG__UIA_COM, lg__uia_scroll_item};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(selection, SAFEARRAY **);
    LG__UIA_METHOD(visible, SAFEARRAY **);
    LG__UIA_METHOD(from_child, IRawElementProviderSimple *, ITextRangeProvider **);
    LG__UIA_METHOD(from_point, struct UiaPoint, ITextRangeProvider **);
    LG__UIA_METHOD(document, ITextRangeProvider **);
    LG__UIA_METHOD(selection_support, enum SupportedTextSelection *);
} lg__uia_text_vtbl = {
    LG__UIA_COM, lg__uia_text_selection, lg__uia_text_visible, lg__uia_text_from_child,
    lg__uia_text_from_point, lg__uia_text_document, lg__uia_text_selection_support
};
#undef LG__UIA_COM
#undef LG__UIA_IUNKNOWN
#undef LG__UIA_NOARG
#undef LG__UIA_METHOD
#undef LG__UIA_IID

static lg__uia_provider *lg__uia_new_provider(unsigned int id) {
    static const void *const tables[] = {
        &lg__uia_simple_vtbl, &lg__uia_fragment_vtbl, &lg__uia_root_vtbl, &lg__uia_invoke_vtbl,
        &lg__uia_toggle_vtbl, &lg__uia_range_vtbl, &lg__uia_value_vtbl, &lg__uia_expand_vtbl,
        &lg__uia_selection_vtbl, &lg__uia_select_item_vtbl, &lg__uia_scroll_item_vtbl, &lg__uia_text_vtbl
    };
    lg__uia_provider *provider = (lg__uia_provider *)HeapAlloc(GetProcessHeap(), 0, sizeof *provider);
    int i;
    if (!provider) return NULL;
    provider->refs = 1;
    provider->id = id;
    for (i = 0; i < LG__UIA_INTERFACE_COUNT; i++) {
        provider->iface[i].owner = provider;
        provider->iface[i].vtbl = (i == LG__UIA_ROOT && id) ? NULL : tables[i];
    }
    return provider;
}

static void lg__uia_free_tree(lg__uia_tree *tree) {
    int i;
    if (!tree) return;
    if (tree->rows) {
        for (i = 0; i <= tree->count; i++)
            if (tree->rows[i].provider) lg__uia_unref(tree->rows[i].provider);
    }
    LOGUIA_FREE(tree->rows);
    LOGUIA_FREE(tree->nodes);
    LOGUIA_FREE(tree->text);
    LOGUIA_FREE(tree->map);
    LOGUIA_FREE(tree->layout.lines);
    LOGUIA_FREE(tree->layout.positions);
    LOGUIA_FREE(tree->layout.spans);
    LOGUIA_FREE(tree);
}

static void lg__uia_geometry(lg__uia_tree *tree) {
    RECT rect;
    POINT origin = {0, 0};
    POINT corner = {lg__w.w, lg__w.h};
    HWND hwnd = tree->hwnd;
    tree->offscreen = IsIconic(hwnd) || !IsWindowVisible(hwnd);
    tree->scale_x = tree->scale_y = lg__w.scale;
    if (GetWindowRect(hwnd, &rect)) {
        POINT first = {rect.left, rect.top}, last = {rect.right, rect.bottom};
        if (lg__uia_physical && lg__uia_physical(hwnd, &first) && lg__uia_physical(hwnd, &last))
            SetRect(&rect, first.x, first.y, last.x, last.y);
        tree->window = rect;
    }
    if (ClientToScreen(hwnd, &origin)) {
        POINT first = origin;
        tree->origin = origin;
        if (lg__w.w > 0 && lg__w.h > 0 && ClientToScreen(hwnd, &corner) && lg__uia_physical &&
            lg__uia_physical(hwnd, &first) && lg__uia_physical(hwnd, &corner) && corner.x > first.x && corner.y > first.y) {
            tree->origin = first;
            tree->scale_x *= (double)(corner.x - first.x) / lg__w.w;
            tree->scale_y *= (double)(corner.y - first.y) / lg__w.h;
        }
    }
}

static void lg__uia_record_node(int index, int layer, lg__rect clip) {
    if (!lg__uia_started || lg__current != lg__native_context || index != lg__uia_position_count) return;
    if (!lg__ax_grow((void **)&lg__uia_node_positions, &lg__uia_position_capacity, index + 1,
                     (int)sizeof *lg__uia_node_positions)) return;
    lg__uia_node_positions[index].layer = layer;
    lg__uia_node_positions[index].clip = clip;
    lg__uia_position_count++;
}

static void lg__uia_attach_text(lg__uia_tree *tree) {
    int i, next;
    tree->layout = lg__uia_edit_layout;
    memset(&lg__uia_edit_layout, 0, sizeof lg__uia_edit_layout);
    for (i = 0; i < tree->layout.count; i = next) {
        unsigned int id = tree->layout.lines[i].id;
        int row = lg__uia_row_for_id(tree, id);
        for (next = i + 1; next < tree->layout.count && tree->layout.lines[next].id == id &&
             tree->layout.lines[next].start != 0; next++) {}
        if (row > 0 && tree->rows[row].provider && !tree->rows[row].text_count) {
            tree->rows[row].text_first = i;
            tree->rows[row].text_count = next - i;
        }
    }
}

static lg__uia_tree *lg__uia_make_tree(HWND hwnd, const lg__uia_tree *old) {
    lg__uia_tree *tree = (lg__uia_tree *)LOGUIA_MALLOC(sizeof *tree);
    int i, count = old ? lg__c.nax : 0;
    if (!tree) return NULL;
    memset(tree, 0, sizeof *tree);
    tree->hwnd = hwnd;
    lg__uia_geometry(tree);
    tree->count = count;
    tree->active = GetFocus() == hwnd;
    tree->rows = (lg__uia_row *)LOGUIA_MALLOC(((size_t)count + 1) * sizeof *tree->rows);
    if (!tree->rows) goto fail;
    memset(tree->rows, 0, ((size_t)count + 1) * sizeof *tree->rows);
    if (count) {
        tree->nodes = (lg_access_node *)LOGUIA_MALLOC((size_t)count * sizeof *tree->nodes);
        tree->text = (char *)LOGUIA_MALLOC((size_t)lg__c.ntxt);
        if (!tree->nodes || !tree->text) goto fail;
        memcpy(tree->nodes, lg__c.ax, (size_t)count * sizeof *tree->nodes);
        memcpy(tree->text, lg__c.ax_txt, (size_t)lg__c.ntxt);
        lg__ax_index(tree->nodes, count, &tree->map, &tree->map_cap);
        if (!tree->map_cap) goto fail;
    }
    for (i = 0; i <= count; i++) {
        lg__uia_row *row = &tree->rows[i];
        lg_access_node *node = i ? &tree->nodes[i - 1] : NULL;
        unsigned int id = node ? node->id : 0;
        int previous = lg__uia_row_for_id(old, id);
        row->first = row->last = row->next = row->previous = -1;
        row->parent = node ? node->parent + 1 : -1;
        if (node) {
            const int *offset = &lg__c.ax_soff[(i - 1) * 4];
            node->name = tree->text + offset[0];
            node->description = tree->text + offset[1];
            node->text = tree->text + offset[2];
            node->shortcut = tree->text + offset[3];
            if (i <= lg__uia_position_count) row->geometry = lg__uia_node_positions[i - 1];
            else row->geometry.clip = lg__r(0, 0, lg__c.w, lg__c.h);
            if ((node->state & LG_ACCESS_HIDDEN) || !tree->rows[row->parent].provider ||
                lg__uia_row_for_id(tree, id) != i) continue;
        }
        row->provider = previous >= 0 ? old->rows[previous].provider : NULL;
        if (row->provider) lg__uia_ref(row->provider, LG__UIA_SIMPLE);
        else row->provider = lg__uia_new_provider(id);
        if (!row->provider) goto fail;
        if (row->parent >= 0) {
            lg__uia_row *parent = &tree->rows[row->parent];
            row->previous = parent->last;
            if (parent->last >= 0) tree->rows[parent->last].next = i;
            else parent->first = i;
            parent->last = i;
        }
        if (node && lg__c.ax_focus == i - 1) tree->focus = i;
    }
    if (old) lg__uia_attach_text(tree);
    return tree;
fail:
    lg__uia_free_tree(tree);
    return NULL;
}

static int lg__uia_children_changed(const lg__uia_tree *tree, int row, const lg__uia_tree *old, int previous) {
    int child = tree->rows[row].first, old_child = old->rows[previous].first;
    while (child >= 0 && old_child >= 0) {
        if (tree->rows[child].provider != old->rows[old_child].provider) return 1;
        child = tree->rows[child].next;
        old_child = old->rows[old_child].next;
    }
    return child != old_child;
}

static int lg__uia_same_property(const VARIANT *a, const VARIANT *b) {
    if (V_VT(a) != V_VT(b)) return 0;
    switch (V_VT(a)) {
    case VT_BSTR: return !wcscmp(V_BSTR(a), V_BSTR(b));
    case VT_BOOL: return V_BOOL(a) == V_BOOL(b);
    case VT_I4: return V_I4(a) == V_I4(b);
    case VT_R8: return V_R8(a) == V_R8(b);
    default: return 1;
    }
}

static void lg__uia_emit_property(const lg__uia_tree *tree, int row, const lg__uia_tree *old, int previous, PROPERTYID id) {
    VARIANT a, b;
    HRESULT before = lg__uia_get_property(old, previous, id, &a);
    HRESULT after = lg__uia_get_property(tree, row, id, &b);
    if (SUCCEEDED(before) && SUCCEEDED(after) && !lg__uia_same_property(&a, &b))
        lg__uia_property_event(lg__uia_simple(tree->rows[row].provider), id, a, b);
    if (V_VT(&a) == VT_BSTR) lg__uia_free_string(V_BSTR(&a));
    if (V_VT(&b) == VT_BSTR) lg__uia_free_string(V_BSTR(&b));
}

static void lg__uia_events(const lg__uia_tree *tree, const lg__uia_tree *old) {
    const struct { int changes; PROPERTYID id; } properties[] = {
        {LG_ACCESS_NAME_CHANGED, UIA_NamePropertyId},
        {LG_ACCESS_DESCRIPTION_CHANGED, UIA_HelpTextPropertyId},
        {LG_ACCESS_TEXT_CHANGED, UIA_ValueValuePropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueValuePropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueMinimumPropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueMaximumPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_IsEnabledPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_IsOffscreenPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_ToggleToggleStatePropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_ExpandCollapseExpandCollapseStatePropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_SelectionItemIsSelectedPropertyId}
    };
    int i, urgent;
    const char *announcement;
    IRawElementProviderSimple *root = lg__uia_simple(tree->rows[0].provider);
    if (!lg__uia_listening || !lg__uia_listening()) return;
    for (i = 0; i <= tree->count; i++) {
        const lg_access_node *node = lg__uia_node(tree, i);
        lg__uia_provider *provider = tree->rows[i].provider;
        int previous, j;
        if (!provider) continue;
        previous = lg__uia_find(old, provider);
        if (previous < 0) continue;
        if (lg__uia_structure_event && lg__uia_children_changed(tree, i, old, previous))
            lg__uia_structure_event(lg__uia_simple(provider), StructureChangeType_ChildrenInvalidated, NULL, 0);
        if (!node) continue;
        if (lg__uia_property_event) {
            for (j = 0; j < (int)(sizeof properties / sizeof *properties); j++)
                if (properties[j].changes & node->changes)
                    lg__uia_emit_property(tree, i, old, previous, properties[j].id);
        }
        if (lg__uia_event && (node->state & LG_ACCESS_SELECTABLE || node->role == LG_ROLE_RADIO) &&
            lg__uia_selected(node) && !lg__uia_selected(lg__uia_node(old, previous)))
            lg__uia_event(lg__uia_simple(provider), UIA_SelectionItem_ElementSelectedEventId);
        if (lg__uia_event && (lg__uia_patterns(node) & (1U << LG__UIA_TEXT))) {
            if (node->changes & LG_ACCESS_TEXT_CHANGED)
                lg__uia_event(lg__uia_simple(provider), UIA_Text_TextChangedEventId);
            if (node->changes & LG_ACCESS_CARET_MOVED)
                lg__uia_event(lg__uia_simple(provider), UIA_Text_TextSelectionChangedEventId);
        }
    }
    if (lg__uia_event && tree->active &&
        (!old->active || tree->rows[tree->focus].provider != old->rows[old->focus].provider))
        lg__uia_event(lg__uia_simple(tree->rows[tree->focus].provider), UIA_AutomationFocusChangedEventId);
    announcement = lg_access_announcement(&urgent);
    if (announcement && lg__uia_notification) {
        BSTR message = lg__uia_wide(announcement);
        BSTR activity = lg__uia_alloc_string(L"Loguia", 6);
        if (message && activity) lg__uia_notification(root, NotificationKind_Other,
            urgent ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_All, message, activity);
        lg__uia_free_string(message);
        lg__uia_free_string(activity);
    }
}

static void lg__uia_drop_request(lg__uia_request *request) {
    if (request->text) HeapFree(GetProcessHeap(), 0, request->text);
    lg__uia_unref(request->provider);
}

static void lg__uia_start(HWND hwnd) {
    lg__uia_tree *tree;
    if (!lg__uia_allowed || lg__uia_started || !lg__uia_load()) return;
    tree = lg__uia_make_tree(hwnd, NULL);
    if (!tree) return;
    AcquireSRWLockExclusive(&lg__uia_lock);
    lg__uia_current = tree;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_started = 1;
}

static LRESULT lg__uia_get_object(HWND hwnd, WPARAM wparam, LPARAM lparam) {
    lg__uia_start(hwnd);
    if (!lg__uia_started) return 0;
    return lg__uia_return(hwnd, wparam, lparam, lg__uia_simple(lg__uia_current->rows[0].provider));
}

static void lg__uia_open(HWND hwnd) {
    wchar_t setting[2];
    DWORD length = GetEnvironmentVariableW(L"LOGUIA_ACCESSIBILITY", setting, 2);
    lg__uia_allowed = length != 1 || setting[0] != L'0';
    if (length == 1 && setting[0] == L'1') lg__uia_start(hwnd);
}

static void lg__uia_prepare(void) {
    lg__uia_request pending[sizeof lg__uia_requests / sizeof *lg__uia_requests];
    int i, count;
    HWND hwnd;
    if (!lg__uia_started) return;
    if (!lg_access_enabled()) lg_access_enable(1);
    lg__uia_edit_layout.count = lg__uia_edit_layout.used = lg__uia_edit_layout.span_used = 0;
    lg__uia_position_count = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    count = lg__uia_pending;
    hwnd = lg__uia_current->hwnd;
    memcpy(pending, lg__uia_requests, (size_t)count * sizeof *pending);
    lg__uia_pending = 0;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    for (i = 0; i < count; i++) {
        lg__uia_request *request = &pending[i];
        if (lg__uia_find(lg__uia_current, request->provider) >= 0) {
            if (request->action == LG_ACCESS_FOCUS && GetFocus() != hwnd) SetFocus(hwnd);
            if (request->action == LG__AX_SELECT_TEXT) {
                if (GetFocus() != hwnd) SetFocus(hwnd);
                lg_access_select_text(request->provider->id, request->start, request->end);
            } else if (request->action == LG__AX_SCROLL_TEXT) {
                lg__ax_request *scroll = lg__ax_queue(request->provider->id, LG__AX_SCROLL_TEXT);
                if (scroll) {
                    scroll->start = request->start;
                    scroll->end = request->end;
                    scroll->value = request->value;
                }
            } else if (request->provider->id) {
                lg_access_do(request->provider->id, request->action, request->value, request->text);
            }
        }
        lg__uia_drop_request(request);
    }
}

static void lg__uia_frame(void) {
    lg__uia_tree *old = lg__uia_current, *tree;
    if (!old) return;
    tree = lg__uia_make_tree(old->hwnd, old);
    if (!tree) return;
    AcquireSRWLockExclusive(&lg__uia_lock);
    lg__uia_current = tree;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_events(tree, old);
    lg__uia_edit_layout = old->layout;
    memset(&old->layout, 0, sizeof old->layout);
    lg__uia_free_tree(old);
}

static void lg__uia_close(void) {
    lg__uia_tree *old;
    int i;
    AcquireSRWLockExclusive(&lg__uia_lock);
    old = lg__uia_current;
    lg__uia_current = NULL;
    for (i = 0; i < lg__uia_pending; i++) lg__uia_drop_request(&lg__uia_requests[i]);
    lg__uia_pending = 0;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_started = 0;
    lg__uia_allowed = 0;
    if (old && lg__uia_disconnect) lg__uia_disconnect(lg__uia_simple(old->rows[0].provider));
    lg__uia_free_tree(old);
    LOGUIA_FREE(lg__uia_edit_layout.lines);
    LOGUIA_FREE(lg__uia_edit_layout.positions);
    LOGUIA_FREE(lg__uia_edit_layout.spans);
    memset(&lg__uia_edit_layout, 0, sizeof lg__uia_edit_layout);
    LOGUIA_FREE(lg__uia_node_positions);
    lg__uia_node_positions = NULL;
    lg__uia_position_count = lg__uia_position_capacity = 0;
}
#endif
/* -------- src/window/win32.c */
/* ---------------------------------------------------------------- Win32 */
#include <windows.h>
#include <imm.h>
#include <ole2.h>

/* the input method functions come from imm32.dll, loaded when the window opens: nothing more to link */
typedef HIMC (WINAPI *lg__imm_get)(HWND);
typedef BOOL (WINAPI *lg__imm_release)(HWND, HIMC);
typedef BOOL (WINAPI *lg__imm_comp)(HIMC, LPCOMPOSITIONFORM);
typedef BOOL (WINAPI *lg__imm_cand)(HIMC, LPCANDIDATEFORM);

/* drag and drop is OLE's, from ole32.dll and shell32.dll, loaded when the window opens */
typedef HRESULT (WINAPI *lg__ole_init)(LPVOID);
typedef void (WINAPI *lg__ole_uninit)(void);
typedef HRESULT (WINAPI *lg__ole_register)(HWND, IDropTarget *);
typedef HRESULT (WINAPI *lg__ole_revoke)(HWND);
typedef HRESULT (WINAPI *lg__ole_dodrag)(IDataObject *, IDropSource *, DWORD, DWORD *);
typedef void (WINAPI *lg__ole_release)(STGMEDIUM *);
typedef void (WINAPI *lg__ole_free)(LPVOID);
typedef UINT (WINAPI *lg__shell_files)(HDROP, UINT, LPWSTR, UINT);
typedef HRESULT (WINAPI *lg__shell_enum)(UINT, const FORMATETC *, IEnumFORMATETC **);

static struct {
    HWND hwnd; DWORD last; unsigned int high;
    HMODULE imm; lg__imm_get get; lg__imm_release release; lg__imm_comp comp; lg__imm_cand cand;
    POINT spot;
    /* drag and drop */
    HMODULE ole, shell;
    int ole_on;
    lg__ole_uninit uninit; lg__ole_revoke revoke; lg__ole_dodrag dodrag; lg__ole_release release_medium; lg__ole_free task_free;
    lg__shell_files files; lg__shell_enum enum_formats;
    IDataObject *in;                /* another program's drag over us */
    CLIPFORMAT in_cf[LOGUIA_DRAG_TYPES];        /* the format each type we told Loguia about is in ... */
    char in_name[LOGUIA_DRAG_TYPES][64];        /* ... and the type's name */
    int nin, self, self_drop;       /* self: our own drag, back over us; self_drop: let go there */
    POINT self_at;
    int dragging;                   /* our drag is out (DoDragDrop runs) */
    void *own_data;                 /* its data object: when it comes back over us, it is ours */
} lg__w32;

/* the input method's window and its list of candidates go where the caret is */
static void lg__w32_ime(void) {
    float x, y, w, h;
    HIMC ctx;
    COMPOSITIONFORM cf;
    CANDIDATEFORM cand;
    POINT at;
    if (!lg__w32.get || !lg_ime_rect(&x, &y, &w, &h)) return;
    at.x = (LONG)(x * lg__w.scale); at.y = (LONG)(y * lg__w.scale);
    if (at.x == lg__w32.spot.x && at.y == lg__w32.spot.y) return;
    if ((ctx = lg__w32.get(lg__w32.hwnd)) == 0) return;
    lg__w32.spot = at;
    memset(&cf, 0, sizeof cf);
    cf.dwStyle = CFS_POINT; cf.ptCurrentPos = at;
    lg__w32.comp(ctx, &cf);
    memset(&cand, 0, sizeof cand);
    cand.dwStyle = CFS_EXCLUDE; cand.ptCurrentPos = at;
    cand.rcArea.left = at.x; cand.rcArea.top = at.y;
    cand.rcArea.right = at.x + (LONG)(w * lg__w.scale) + 1; cand.rcArea.bottom = at.y + (LONG)(h * lg__w.scale);
    lg__w32.cand(ctx, &cand);
    lg__w32.release(lg__w32.hwnd, ctx);
}


/* ---- drag and drop (OLE). Loguia's own COM objects are plain structs with a table of
   functions first, laid out as COM lays them out, so this stays C (and compiles as C++). */
static const GUID lg__iid_unknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_drop_target = {0x00000122, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_drop_source = {0x00000121, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_data_object = {0x0000010E, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
/* calling other programs' objects: in C through their table, in C++ as methods */
#ifdef __cplusplus
#define LG__CALL(o, f) (o)->f(
#define LG__CALL0(o, f) (o)->f(
#else
#define LG__CALL(o, f) (o)->lpVtbl->f(o,
#define LG__CALL0(o, f) (o)->lpVtbl->f(o
#endif

typedef struct lg__unk { const void *vtbl; } lg__unk;
static ULONG STDMETHODCALLTYPE lg__com_ref(lg__unk *self) { (void)self; return 1; }     /* they live as long as the window */
#ifdef __cplusplus
#define LG__IID(r) (&(r))               /* REFIID is a reference in C++, a pointer in C */
#else
#define LG__IID(r) (r)
#endif
static int lg__com_is(REFIID riid, const GUID *own) {
    return !memcmp(LG__IID(riid), &lg__iid_unknown, sizeof(GUID)) || !memcmp(LG__IID(riid), own, sizeof(GUID));
}

/* text: UTF-8 <-> UTF-16 */
static char *lg__w32_utf8(const wchar_t *w, int *size) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, 0, 0, 0, 0);
    char *p = n > 0 ? (char *)LOGUIA_MALLOC((size_t)n) : 0;
    if (!p) { if (size) *size = 0; return 0; }
    WideCharToMultiByte(CP_UTF8, 0, w, -1, p, n, 0, 0);
    if (size) *size = n - 1;
    return p;
}
static HGLOBAL lg__w32_wide(const char *s, int size) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, size, 0, 0);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, ((SIZE_T)n + 1) * sizeof(wchar_t));
    if (h) { MultiByteToWideChar(CP_UTF8, 0, s, size, (wchar_t *)GlobalLock(h), n); GlobalUnlock(h); }
    return h;
}
/* files: Windows hands them over as a list of paths (CF_HDROP), Loguia's programs as
   file:// addresses, one per line (text/uri-list) */
static char *lg__w32_paths_to_uris(HDROP drop, int *size) {
    UINT i, n = lg__w32.files ? lg__w32.files(drop, 0xFFFFFFFF, 0, 0) : 0;
    char *out = 0;
    size_t len = 0, cap = 0;
    for (i = 0; i < n; i++) {
        wchar_t path[1024];
        char *u8;
        const unsigned char *p;
        int k;
        if (!lg__w32.files(drop, i, path, 1024)) continue;
        u8 = lg__w32_utf8(path, &k);
        if (!u8) continue;
        if (len + (size_t)k * 3 + 16 > cap) {
            char *more = (char *)LOGUIA_REALLOC(out, cap = (len + (size_t)k * 3 + 16) * 2);
            if (!more) { LOGUIA_FREE(u8); break; }
            out = more;
        }
        memcpy(out + len, "file:///", 8); len += 8;
        for (p = (const unsigned char *)u8; *p; p++) {
            unsigned char c = *p == '\\' ? '/' : *p;
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/:-._~", c)) out[len++] = (char)c;
            else { out[len++] = '%'; out[len++] = "0123456789ABCDEF"[c >> 4]; out[len++] = "0123456789ABCDEF"[c & 15]; }
        }
        out[len++] = '\r'; out[len++] = '\n';
        LOGUIA_FREE(u8);
    }
    if (out) out[len] = 0;
    *size = (int)len;
    return out;
}
static int lg__w32_hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static HGLOBAL lg__w32_uris_to_paths(const char *uris, int size) {
    /* DROPFILES: where the names start, a point, two flags; then the names, wide, each ended by 0, and a last 0 */
    struct { DWORD files; POINT pt; BOOL nc, wide; } head;
    char *paths = (char *)LOGUIA_MALLOC((size_t)size + 2), *q = paths;
    const char *p = uris, *end = uris + size;
    HGLOBAL h;
    int n;
    if (!paths) return 0;
    while (p < end) {
        const char *e = p;
        while (e < end && *e != '\r' && *e != '\n') e++;
        if (e - p > 8 && !strncmp(p, "file:///", 8)) {
            for (p += 8; p < e; p++) {
                int a, b;
                if (*p == '%' && e - p >= 3 && (a = lg__w32_hex(p[1])) >= 0 && (b = lg__w32_hex(p[2])) >= 0) { *q++ = (char)(a * 16 + b); p += 2; }
                else *q++ = *p == '/' ? '\\' : *p;
            }
            *q++ = 0;
        }
        p = e;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    *q++ = 0;
    n = MultiByteToWideChar(CP_UTF8, 0, paths, (int)(q - paths), 0, 0);
    h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof head + ((SIZE_T)n + 1) * sizeof(wchar_t));
    if (h) {
        char *dst = (char *)GlobalLock(h);
        memset(&head, 0, sizeof head);
        head.files = sizeof head;
        head.wide = TRUE;
        memcpy(dst, &head, sizeof head);
        MultiByteToWideChar(CP_UTF8, 0, paths, (int)(q - paths), (wchar_t *)(dst + sizeof head), n);
        GlobalUnlock(h);
    }
    LOGUIA_FREE(paths);
    return h;
}
/* the clipboard format a Loguia type travels as on Windows */
static CLIPFORMAT lg__w32_format(const char *type) {
    if (!strcmp(type, "text/plain")) return CF_UNICODETEXT;
    if (!strcmp(type, "text/uri-list")) return CF_HDROP;
    return (CLIPFORMAT)RegisterClipboardFormatA(type);
}

/* ---- in: another program's drag */
static void lg__w32_at(POINTL pt) {
    POINT p;
    p.x = pt.x; p.y = pt.y;
    ScreenToClient(lg__w32.hwnd, &p);
    lg_input_mouse_pos((float)p.x / lg__w.scale, (float)p.y / lg__w.scale);
    lg__w.idle = 3;
}
static DWORD lg__w32_effect(DWORD allowed) {
    int action = 0;
    if (!lg_drop_wanted(&action)) return DROPEFFECT_NONE;
    if (action == LG_DROP_MOVE && (allowed & DROPEFFECT_MOVE)) return DROPEFFECT_MOVE;
    return allowed & DROPEFFECT_COPY ? DROPEFFECT_COPY : allowed & DROPEFFECT_MOVE;
}
static void lg__w32_add_type(CLIPFORMAT cf) {
    char name[64];
    int i;
    if (lg__w32.nin >= LOGUIA_DRAG_TYPES) return;
    if (cf == CF_HDROP) strcpy(name, "text/uri-list");
    else if (cf == CF_UNICODETEXT || cf == CF_TEXT) strcpy(name, "text/plain");
    else if (cf < 0xC000 || GetClipboardFormatNameA(cf, name, (int)sizeof name) <= 0 || !strchr(name, '/')) return;    /* only MIME types someone registered */
    for (i = 0; i < lg__w32.nin; i++)
        if (!strcmp(lg__w32.in_name[i], name)) { if (cf == CF_UNICODETEXT || cf == CF_HDROP) lg__w32.in_cf[i] = cf; return; }   /* the better of two */
    memcpy(lg__w32.in_name[lg__w32.nin], name, sizeof name);
    lg__w32.in_cf[lg__w32.nin++] = cf;
}
static HRESULT STDMETHODCALLTYPE lg__dt_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_drop_target)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_enter(lg__unk *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect) {
    const char *names[LOGUIA_DRAG_TYPES];
    IEnumFORMATETC *e = 0;
    FORMATETC f;
    int i;
    (void)self; (void)keys;
    lg__w32.nin = 0;
    lg__w32.self = lg__w32.own_data && (void *)data == lg__w32.own_data;
    lg__w32_at(pt);
    if (lg__w32.self) {                 /* our own drag, back over the window */
        *effect = lg_drag_allows_move() ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
        return S_OK;
    }
    if (LG__CALL(data, EnumFormatEtc) DATADIR_GET, &e) == S_OK && e) {
        ULONG got = 0;
        while (LG__CALL(e, Next) 1, &f, &got) == S_OK && got == 1) {
            if (f.ptd && lg__w32.task_free) lg__w32.task_free(f.ptd);
            if (f.tymed & TYMED_HGLOBAL) lg__w32_add_type(f.cfFormat);
        }
        LG__CALL0(e, Release));
    } else {                            /* it does not list them: ask for the usual two */
        static const CLIPFORMAT usual[2] = { CF_HDROP, CF_UNICODETEXT };
        for (i = 0; i < 2; i++) {
            memset(&f, 0, sizeof f);
            f.cfFormat = usual[i]; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
            if (LG__CALL(data, QueryGetData) &f) == S_OK) lg__w32_add_type(usual[i]);
        }
    }
    LG__CALL0(data, AddRef));
    lg__w32.in = data;
    for (i = 0; i < lg__w32.nin; i++) names[i] = lg__w32.in_name[i];
    lg_input_drag_enter(names, lg__w32.nin);
    *effect = DROPEFFECT_NONE;          /* the next frame says where it may go */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_over(lg__unk *self, DWORD keys, POINTL pt, DWORD *effect) {
    (void)self; (void)keys;
    lg__w32_at(pt);
    if (lg__w32.self) { *effect = lg_drag_allows_move() ? DROPEFFECT_MOVE : DROPEFFECT_COPY; return S_OK; }
    *effect = lg__w32_effect(*effect);
    return S_OK;
}
static void lg__w32_in_forget(void) {
    if (lg__w32.in) LG__CALL0(lg__w32.in, Release));
    lg__w32.in = 0;
    lg__w32.nin = 0;
}
static HRESULT STDMETHODCALLTYPE lg__dt_leave(lg__unk *self) {
    (void)self;
    if (!lg__w32.self) lg_input_drag_leave();
    lg__w32.self = 0;
    lg__w32_in_forget();
    lg__w.idle = 3;                     /* draw it without the drag */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_drop(lg__unk *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect) {
    int action = 0, i, size = 0;
    const char *want;
    char *bytes = 0;
    FORMATETC f;
    STGMEDIUM m;
    (void)self; (void)keys; (void)data;
    lg__w32_at(pt);
    if (lg__w32.self) {                 /* our own drag: Loguia's targets take it once DoDragDrop is over */
        lg__w32.self_drop = 1;
        lg__w32.self_at.x = pt.x; lg__w32.self_at.y = pt.y;
        lg__w32.self = 0;
        *effect = DROPEFFECT_COPY;
        return S_OK;
    }
    want = lg_drop_wanted(&action);
    *effect = lg__w32_effect(*effect);
    for (i = 0; want && i < lg__w32.nin; i++) {
        if (strcmp(want, lg__w32.in_name[i])) continue;
        memset(&f, 0, sizeof f);
        f.cfFormat = lg__w32.in_cf[i]; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
        memset(&m, 0, sizeof m);
        if (!lg__w32.in || LG__CALL(lg__w32.in, GetData) &f, &m) != S_OK) break;
        if (m.tymed == TYMED_HGLOBAL && m.hGlobal) {
            void *p = GlobalLock(m.hGlobal);
            if (p) {
                if (f.cfFormat == CF_HDROP) bytes = lg__w32_paths_to_uris((HDROP)m.hGlobal, &size);
                else if (f.cfFormat == CF_UNICODETEXT) bytes = lg__w32_utf8((const wchar_t *)p, &size);
                else {
                    size = (int)GlobalSize(m.hGlobal);
                    if (f.cfFormat == CF_TEXT) size = (int)strlen((const char *)p);
                    bytes = (char *)LOGUIA_MALLOC((size_t)size + 1);
                    if (bytes) memcpy(bytes, p, (size_t)size);
                }
                GlobalUnlock(m.hGlobal);
            }
        }
        if (lg__w32.release_medium) lg__w32.release_medium(&m);
        break;
    }
    if (bytes) lg_input_drop(want, bytes, size);
    else { lg_input_drag_leave(); *effect = DROPEFFECT_NONE; }
    LOGUIA_FREE(bytes);
    lg__w32_in_forget();
    return S_OK;
}
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *enter)(lg__unk *, IDataObject *, DWORD, POINTL, DWORD *);
    HRESULT (STDMETHODCALLTYPE *over)(lg__unk *, DWORD, POINTL, DWORD *);
    HRESULT (STDMETHODCALLTYPE *leave)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *drop)(lg__unk *, IDataObject *, DWORD, POINTL, DWORD *);
} lg__w32_target_vtbl = { lg__dt_query, lg__com_ref, lg__com_ref, lg__dt_enter, lg__dt_over, lg__dt_leave, lg__dt_drop };
static lg__unk lg__w32_target = { &lg__w32_target_vtbl };

/* ---- out: our drag, to other programs. The data object answers with what Loguia offers. */
static int lg__w32_offers(FORMATETC *out, int max) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, k = 0;
    for (i = 0; i < n && k < max; i++) {
        memset(&out[k], 0, sizeof out[k]);
        out[k].cfFormat = lg__w32_format(types[i]); out[k].dwAspect = DVASPECT_CONTENT; out[k].lindex = -1; out[k].tymed = TYMED_HGLOBAL;
        k++;
        if (!strcmp(types[i], "text/uri-list") && k < max) {        /* also under its own name, for programs that look for that */
            out[k] = out[k - 1];
            out[k].cfFormat = (CLIPFORMAT)RegisterClipboardFormatA("text/uri-list");
            k++;
        }
    }
    return k;
}
static const char *lg__w32_type_of(CLIPFORMAT cf) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i;
    for (i = 0; i < n; i++) if (lg__w32_format(types[i]) == cf) return types[i];
    if (cf == (CLIPFORMAT)RegisterClipboardFormatA("text/uri-list")) return "text/uri-list";
    return 0;
}
static HRESULT STDMETHODCALLTYPE lg__do_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_data_object)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__do_get(lg__unk *self, FORMATETC *f, STGMEDIUM *m) {
    const char *type = lg__w32_type_of(f->cfFormat);
    const void *data;
    int size = 0;
    HGLOBAL h = 0;
    (void)self;
    if (!type || !(f->tymed & TYMED_HGLOBAL)) return DV_E_FORMATETC;
    data = lg_drag_data(type, &size);
    if (!data) return DV_E_FORMATETC;
    if (f->cfFormat == CF_UNICODETEXT) h = lg__w32_wide((const char *)data, size);
    else if (f->cfFormat == CF_HDROP) h = lg__w32_uris_to_paths((const char *)data, size);
    else if ((h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)size + 1)) != 0) {
        char *p = (char *)GlobalLock(h);
        memcpy(p, data, (size_t)size);
        p[size] = 0;
        GlobalUnlock(h);
    }
    if (!h) return E_OUTOFMEMORY;
    m->tymed = TYMED_HGLOBAL;
    m->hGlobal = h;
    m->pUnkForRelease = 0;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__do_get_here(lg__unk *self, FORMATETC *f, STGMEDIUM *m) { (void)self; (void)f; (void)m; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE lg__do_has(lg__unk *self, FORMATETC *f) {
    (void)self;
    return lg__w32_type_of(f->cfFormat) && (f->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC;
}
static HRESULT STDMETHODCALLTYPE lg__do_canon(lg__unk *self, FORMATETC *in, FORMATETC *out) { (void)self; (void)in; out->ptd = 0; return DATA_S_SAMEFORMATETC; }
static HRESULT STDMETHODCALLTYPE lg__do_set(lg__unk *self, FORMATETC *f, STGMEDIUM *m, BOOL release) { (void)self; (void)f; (void)m; (void)release; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE lg__do_enum(lg__unk *self, DWORD dir, IEnumFORMATETC **out) {
    FORMATETC f[LOGUIA_DRAG_TYPES * 2];
    (void)self;
    *out = 0;
    if (dir != DATADIR_GET || !lg__w32.enum_formats) return E_NOTIMPL;
    return lg__w32.enum_formats((UINT)lg__w32_offers(f, LOGUIA_DRAG_TYPES * 2), f, out);
}
static HRESULT STDMETHODCALLTYPE lg__do_advise(lg__unk *self, FORMATETC *f, DWORD a, IAdviseSink *s, DWORD *c) { (void)self; (void)f; (void)a; (void)s; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE lg__do_unadvise(lg__unk *self, DWORD c) { (void)self; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE lg__do_enum_advise(lg__unk *self, IEnumSTATDATA **out) { (void)self; *out = 0; return OLE_E_ADVISENOTSUPPORTED; }
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *get)(lg__unk *, FORMATETC *, STGMEDIUM *);
    HRESULT (STDMETHODCALLTYPE *get_here)(lg__unk *, FORMATETC *, STGMEDIUM *);
    HRESULT (STDMETHODCALLTYPE *has)(lg__unk *, FORMATETC *);
    HRESULT (STDMETHODCALLTYPE *canon)(lg__unk *, FORMATETC *, FORMATETC *);
    HRESULT (STDMETHODCALLTYPE *set)(lg__unk *, FORMATETC *, STGMEDIUM *, BOOL);
    HRESULT (STDMETHODCALLTYPE *enumerate)(lg__unk *, DWORD, IEnumFORMATETC **);
    HRESULT (STDMETHODCALLTYPE *advise)(lg__unk *, FORMATETC *, DWORD, IAdviseSink *, DWORD *);
    HRESULT (STDMETHODCALLTYPE *unadvise)(lg__unk *, DWORD);
    HRESULT (STDMETHODCALLTYPE *enum_advise)(lg__unk *, IEnumSTATDATA **);
} lg__w32_data_vtbl = { lg__do_query, lg__com_ref, lg__com_ref, lg__do_get, lg__do_get_here, lg__do_has, lg__do_canon, lg__do_set,
                        lg__do_enum, lg__do_advise, lg__do_unadvise, lg__do_enum_advise };
static lg__unk lg__w32_data_obj = { &lg__w32_data_vtbl };

static HRESULT STDMETHODCALLTYPE lg__ds_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_drop_source)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__ds_continue(lg__unk *self, BOOL escape, DWORD keys) {
    (void)self;
    if (escape) return DRAGDROP_S_CANCEL;
    return keys & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP;
}
static HRESULT STDMETHODCALLTYPE lg__ds_feedback(lg__unk *self, DWORD effect) { (void)self; (void)effect; return DRAGDROP_S_USEDEFAULTCURSORS; }
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *keep_going)(lg__unk *, BOOL, DWORD);
    HRESULT (STDMETHODCALLTYPE *feedback)(lg__unk *, DWORD);
} lg__w32_source_vtbl = { lg__ds_query, lg__com_ref, lg__com_ref, lg__ds_continue, lg__ds_feedback };
static lg__unk lg__w32_source = { &lg__w32_source_vtbl };

/* our drag left the window: Windows carries it from here (DoDragDrop returns once it is let go) */
static void lg__w32_drag_out(void) {
    DWORD effect = DROPEFFECT_NONE, allowed = DROPEFFECT_COPY | (lg_drag_allows_move() ? DROPEFFECT_MOVE : 0);
    HRESULT r;
    if (!lg__w32.ole_on || lg__w32.dragging || lg_drag_types(0, 0) == 0) return;
    lg__w32.dragging = 1;
    lg__w32.self_drop = 0;
    lg__w32.own_data = &lg__w32_data_obj;
    lg_drag_outside();
    r = lg__w32.dodrag((IDataObject *)(void *)&lg__w32_data_obj, (IDropSource *)(void *)&lg__w32_source, allowed, &effect);
    lg__w32.dragging = 0;
    lg__w32.own_data = 0;
    ReleaseCapture();
    if (lg__w32.self_drop) {            /* let go over our own window: as if it never left */
        POINT p = lg__w32.self_at;
        ScreenToClient(lg__w32.hwnd, &p);
        lg_drag_returned();
        lg_input_mouse_pos((float)p.x / lg__w.scale, (float)p.y / lg__w.scale);
        lg_input_mouse_button(0, 0);
    } else {
        lg_input_mouse_button(0, 0);
        lg_drag_outside_done(r == DRAGDROP_S_DROP ? (effect & DROPEFFECT_MOVE ? LG_DROP_MOVE : effect & DROPEFFECT_COPY ? LG_DROP_COPY : 0) : 0);
    }
    lg__w.idle = 3;
}
static void lg__w32_dnd_open(void) {
    lg__ole_init init;
    lg__ole_register reg;
    lg__w32.ole = LoadLibraryA("ole32.dll");
    lg__w32.shell = LoadLibraryA("shell32.dll");
    if (!lg__w32.ole || !lg__w32.shell) return;
    init = (lg__ole_init)(void (*)(void))GetProcAddress(lg__w32.ole, "OleInitialize");
    reg = (lg__ole_register)(void (*)(void))GetProcAddress(lg__w32.ole, "RegisterDragDrop");
    lg__w32.uninit = (lg__ole_uninit)(void (*)(void))GetProcAddress(lg__w32.ole, "OleUninitialize");
    lg__w32.revoke = (lg__ole_revoke)(void (*)(void))GetProcAddress(lg__w32.ole, "RevokeDragDrop");
    lg__w32.dodrag = (lg__ole_dodrag)(void (*)(void))GetProcAddress(lg__w32.ole, "DoDragDrop");
    lg__w32.release_medium = (lg__ole_release)(void (*)(void))GetProcAddress(lg__w32.ole, "ReleaseStgMedium");
    lg__w32.task_free = (lg__ole_free)(void (*)(void))GetProcAddress(lg__w32.ole, "CoTaskMemFree");
    lg__w32.files = (lg__shell_files)(void (*)(void))GetProcAddress(lg__w32.shell, "DragQueryFileW");
    lg__w32.enum_formats = (lg__shell_enum)(void (*)(void))GetProcAddress(lg__w32.shell, "SHCreateStdEnumFmtEtc");
    if (!init || !reg || !lg__w32.uninit || !lg__w32.revoke || !lg__w32.dodrag || !lg__w32.files) return;
    if (FAILED(init(0))) return;        /* the program set COM up another way: no drag and drop with other programs */
    lg__w32.ole_on = 1;
    reg(lg__w32.hwnd, (IDropTarget *)(void *)&lg__w32_target);
}
static void lg__w32_dnd_close(void) {
    lg__w32_in_forget();
    if (lg__w32.ole_on) { lg__w32.revoke(lg__w32.hwnd); lg__w32.uninit(); }
    if (lg__w32.ole) FreeLibrary(lg__w32.ole);
    if (lg__w32.shell) FreeLibrary(lg__w32.shell);
}

static int lg__w32_key(WPARAM vk) {
    switch (vk) {
    case VK_LEFT: return LG_KEY_LEFT;       case VK_RIGHT: return LG_KEY_RIGHT;
    case VK_UP: return LG_KEY_UP;           case VK_DOWN: return LG_KEY_DOWN;
    case VK_HOME: return LG_KEY_HOME;       case VK_END: return LG_KEY_END;
    case VK_BACK: return LG_KEY_BACKSPACE;  case VK_DELETE: return LG_KEY_DELETE;
    case VK_RETURN: return LG_KEY_ENTER;    case VK_TAB: return LG_KEY_TAB;
    case VK_ESCAPE: return LG_KEY_ESCAPE;   case VK_SPACE: return LG_KEY_SPACE;
    case VK_PRIOR: return LG_KEY_PAGE_UP;   case VK_NEXT: return LG_KEY_PAGE_DOWN;
    case VK_CONTROL: return LG_KEY_CTRL;    case VK_SHIFT: return LG_KEY_SHIFT;
    case 'A': return LG_KEY_A;              case 'C': return LG_KEY_C;
    case 'V': return LG_KEY_V;              case 'X': return LG_KEY_X;
    case 'Z': return LG_KEY_Z;              case 'Y': return LG_KEY_Y;
    }
    return LG_KEY_NONE;
}
static void lg__w32_button(HWND hwnd, int button, int down) {
    if (down) SetCapture(hwnd); else ReleaseCapture();       /* a drag goes on outside the window */
    lg_input_mouse_button(button, down);
}
static LRESULT lg__w32_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
#ifndef LOGUIA_NO_UIA
    if (msg == WM_GETOBJECT && (LONG)lp == LG__UIA_ROOT_ID && hwnd == lg__w32.hwnd) {
        if (!lg__uia_started && lg__uia_allowed) lg__w.idle = 3;
        return lg__uia_get_object(hwnd, wp, lp);
    }
#endif
    lg__w.idle = 3;
    switch (msg) {
#ifndef LOGUIA_NO_UIA
    case LG__UIA_WAKE: return 0;
#endif
    case WM_CLOSE: lg__w.open = 0; return 0;
    case WM_SIZE: if (wp != SIZE_MINIMIZED) lg__w_size(LOWORD(lp), HIWORD(lp)); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(hwnd, 0); return 0;
    case WM_MOUSEMOVE: {
        RECT r;
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        lg_input_mouse_pos((float)x / lg__w.scale, (float)y / lg__w.scale);
        GetClientRect(hwnd, &r);
        if ((wp & MK_LBUTTON) && (x < r.left || y < r.top || x >= r.right || y >= r.bottom)) lg__w32_drag_out();     /* a drag from here left the window */
        return 0;
    }
    case WM_LBUTTONDOWN: lg__w32_button(hwnd, 0, 1); return 0;
    case WM_LBUTTONUP: lg__w32_button(hwnd, 0, 0); return 0;
    case WM_RBUTTONDOWN: lg__w32_button(hwnd, 1, 1); return 0;
    case WM_RBUTTONUP: lg__w32_button(hwnd, 1, 0); return 0;
    case WM_MBUTTONDOWN: lg__w32_button(hwnd, 2, 1); return 0;
    case WM_MBUTTONUP: lg__w32_button(hwnd, 2, 0); return 0;
    case WM_MOUSEWHEEL: lg_input_scroll(0, (float)(short)HIWORD(wp) / 120.0f); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: lg_input_key(lg__w32_key(wp), 1); break;
    case WM_KEYUP: case WM_SYSKEYUP: lg_input_key(lg__w32_key(wp), 0); break;
    case WM_KILLFOCUS: lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0); break;
    case WM_CHAR:           /* UTF-16: characters outside the basic plane come in two halves */
        if (wp >= 0xD800 && wp < 0xDC00) lg__w32.high = (unsigned int)wp;
        else if (wp >= 0xDC00 && wp < 0xE000) lg_input_char(0x10000 + ((lg__w32.high - 0xD800) << 10) + ((unsigned int)wp - 0xDC00));
        else lg_input_char((unsigned int)wp);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
static LRESULT CALLBACK lg__w32_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    lg_context *previous = lg_context_get();
    LRESULT result;
    if (lg__native_context) lg_context_set(lg__native_context);
    result = lg__w32_message(hwnd, msg, wp, lp);
    lg_context_set(previous);
    return result;
}
static const char *lg__w32_get_clip(void *user) {
    HANDLE h;
    (void)user;
    if (!OpenClipboard(lg__w32.hwnd)) return "";
    h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t *wide = (const wchar_t *)GlobalLock(h);
        if (wide) {
            int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, 0, 0, 0, 0);
            LOGUIA_FREE(lg__w.clip);
            lg__w.clip = (char *)LOGUIA_MALLOC((size_t)n + 1);
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, lg__w.clip, n, 0, 0);
            lg__w.clip[n] = 0;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return h && lg__w.clip ? lg__w.clip : "";
}
static void lg__w32_set_clip(void *user, const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, 0, 0);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)n * sizeof(wchar_t));
    (void)user;
    if (!h) return;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, (wchar_t *)GlobalLock(h), n);
    GlobalUnlock(h);
    if (OpenClipboard(lg__w32.hwnd)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
        CloseClipboard();
    } else GlobalFree(h);
}
static int lg__window_open(const char *title, int width, int height) {
    WNDCLASSW wc;
    RECT r;
    DWORD style;
    wchar_t wide[256];
    HDC dc = GetDC(0);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__w32, 0, sizeof lg__w32);
    lg__w.scale = (float)GetDeviceCaps(dc, LOGPIXELSX) / 96.0f;
    ReleaseDC(0, dc);
    if (lg__w.scale < 1) lg__w.scale = 1;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = lg__w32_proc;
    wc.hInstance = GetModuleHandleW(0);
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    wc.lpszClassName = L"Loguia";
    RegisterClassW(&wc);
    r.left = r.top = 0; r.right = (LONG)((float)width * lg__w.scale); r.bottom = (LONG)((float)height * lg__w.scale);
    style = lg__fixed_size ? (WS_OVERLAPPEDWINDOW & ~(DWORD)(WS_THICKFRAME | WS_MAXIMIZEBOX)) : WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&r, style, FALSE);
    wide[MultiByteToWideChar(CP_UTF8, 0, title, -1, wide, 255) > 0 ? 255 : 0] = 0;
    lg_init();
    lg__w.open = 1;
    lg__w32.hwnd = CreateWindowExW(0, L"Loguia", wide, style, CW_USEDEFAULT, CW_USEDEFAULT,
                                   r.right - r.left, r.bottom - r.top, 0, 0, wc.hInstance, 0);
    if (!lg__w32.hwnd) { lg__w.open = 0; lg_shutdown(); return 0; }
    lg_set_clipboard(lg__w32_get_clip, lg__w32_set_clip, 0);
    lg__w32.imm = LoadLibraryA("imm32.dll");
    if (lg__w32.imm) {
        lg__w32.get = (lg__imm_get)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmGetContext");
        lg__w32.release = (lg__imm_release)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmReleaseContext");
        lg__w32.comp = (lg__imm_comp)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmSetCompositionWindow");
        lg__w32.cand = (lg__imm_cand)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmSetCandidateWindow");
        if (!lg__w32.release || !lg__w32.comp || !lg__w32.cand) lg__w32.get = 0;
    }
    lg__w32.spot.x = lg__w32.spot.y = -1;
    lg__w32_dnd_open();
#ifndef LOGUIA_NO_UIA
    lg__uia_open(lg__w32.hwnd);
#endif
    ShowWindow(lg__w32.hwnd, SW_SHOW);
    lg__w32.last = GetTickCount();
    return 1;
}
static int lg__window_begin_frame(void) {
    MSG m;
    DWORD now;
    for (;;) {
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
        if (MsgWaitForMultipleObjects(0, 0, FALSE, 250, QS_ALLINPUT) == WAIT_TIMEOUT) lg__w.idle = 1;     /* the caret blinks */
    }
    now = GetTickCount();
#ifndef LOGUIA_NO_UIA
    lg__uia_prepare();
#endif
    lg__w_begin((float)(now - lg__w32.last) / 1000.0f);
    lg__w32.last = now;
    return 1;
}
static void lg__window_end_frame(unsigned int background_rgba) {
    BITMAPINFO bi;
    HDC dc = GetDC(lg__w32.hwnd);
    lg__w_draw(background_rgba, 1);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = lg__w.w; bi.bmiHeader.biHeight = -lg__w.h;      /* minus: the first row is the top one */
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, (DWORD)lg__w.w, (DWORD)lg__w.h, 0, 0, 0, (UINT)lg__w.h, lg__w.px, &bi, DIB_RGB_COLORS);
    ReleaseDC(lg__w32.hwnd, dc);
#ifndef LOGUIA_NO_UIA
    lg__uia_frame();
#endif
    lg__w32_ime();
}
static void lg__window_close(void) {
#ifndef LOGUIA_NO_UIA
    int uia_started = lg__uia_started;
    lg__uia_close();
#endif
    lg__w32_dnd_close();
    if (lg__w32.hwnd) DestroyWindow(lg__w32.hwnd);
#ifndef LOGUIA_NO_UIA
    if (uia_started) lg__uia_return(lg__w32.hwnd, 0, 0, NULL);
#endif
    if (lg__w32.imm) FreeLibrary(lg__w32.imm);
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__w32, 0, sizeof lg__w32);
    lg_shutdown();
}
#elif defined(__APPLE__)
/* -------- src/window/cocoa_runtime.h */
/* ---------------------------------------------------------------- macOS (Cocoa, called through the Objective-C runtime, so this stays C) */
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <CoreGraphics/CoreGraphics.h>

#if OBJC_BOOL_IS_BOOL
#define LG__MAC_BOOL "B"
#else
#define LG__MAC_BOOL "c"
#endif

#ifdef __cplusplus
extern "C" {
#endif
extern id NSDefaultRunLoopMode, NSPasteboardTypeString, NSPasteboardTypeFileURL, NSPasteboardTypeURL;
#ifdef __cplusplus
}
#endif

static struct { id app, window, view, delegate, pool; double last; } lg__mac;

/* [object message] with nothing, one object or one number as the argument */
static id lg__m(id o, const char *sel) { return ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static id lg__m1(id o, const char *sel, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, sel_registerName(sel), a); }
static void lg__mi(id o, const char *sel, long a) { ((void (*)(id, SEL, long))objc_msgSend)(o, sel_registerName(sel), a); }
static void lg__mv(id o, const char *sel) { ((void (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static void lg__mv1(id o, const char *sel, id a) { ((void (*)(id, SEL, id))objc_msgSend)(o, sel_registerName(sel), a); }
static BOOL lg__mb(id o, const char *sel) { return ((BOOL (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static BOOL lg__mac_yes(id self, SEL cmd) { (void)self; (void)cmd; return YES; }
static id lg__mac_class(const char *name) { return (id)objc_getClass(name); }
static id lg__mac_string(const char *text) {
    return ((id (*)(id, SEL, const char *))objc_msgSend)(lg__mac_class("NSString"), sel_registerName("stringWithUTF8String:"), text);
}
static CGRect lg__mac_bounds(void) {
#if defined(__x86_64__)
    return ((CGRect (*)(id, SEL))objc_msgSend_stret)(lg__mac.view, sel_registerName("bounds"));
#else
    return ((CGRect (*)(id, SEL))objc_msgSend)(lg__mac.view, sel_registerName("bounds"));
#endif
}
typedef struct { unsigned long location, length; } lg__mac_range;      /* NSRange */
static const char *lg__mac_text(id s) {             /* an NSString or an NSAttributedString, as UTF-8 */
    const char *t;
    if (!s) return "";
    if (((BOOL (*)(id, SEL, id))objc_msgSend)(s, sel_registerName("isKindOfClass:"), lg__mac_class("NSAttributedString"))) s = lg__m(s, "string");
    t = s ? ((const char *(*)(id, SEL))objc_msgSend)(s, sel_registerName("UTF8String")) : 0;
    return t ? t : "";
}
static int lg__mac_byte(const char *t, unsigned long u16) {   /* a place counted in UTF-16 units, as a byte offset */
    const char *p = t, *e = t + strlen(t);
    unsigned long n = 0;
    while (p < e && n < u16) { unsigned int cp; p = lg__utf8(p, e, &cp); n += cp >= 0x10000 ? 2 : 1; }
    return (int)(p - t);
}
static CGRect lg__mac_rect_call(id o, const char *sel, CGRect r, id arg, int with_arg) {
#if defined(__x86_64__)
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend_stret)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend_stret)(o, sel_registerName(sel), r);
#else
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend)(o, sel_registerName(sel), r);
#endif
}
static CGPoint lg__mac_view_point(CGPoint p) {
    return ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(lg__mac.view, sel_registerName("convertPoint:fromView:"), p, NULL);
}
static CGRect lg__mac_screen_rect(CGRect r) {
    r = lg__mac_rect_call(lg__mac.view, "convertRect:toView:", r, NULL, 1);
    return lg__mac_rect_call(lg__mac.window, "convertRectToScreen:", r, NULL, 0);
}
static id lg__mac_at(id array, unsigned long index) {
    return ((id (*)(id, SEL, unsigned long))objc_msgSend)(array, sel_registerName("objectAtIndex:"), index);
}
static unsigned long lg__mac_count(id array) {
    return ((unsigned long (*)(id, SEL))objc_msgSend)(array, sel_registerName("count"));
}
static int lg__mac_contains(id array, id object) {
    return ((BOOL (*)(id, SEL, id))objc_msgSend)(array, sel_registerName("containsObject:"), object) != NO;
}
static void lg__mac_add(id array, id object) {
    ((void (*)(id, SEL, id))objc_msgSend)(array, sel_registerName("addObject:"), object);
}
static void lg__mac_protocol(Class cls, const char *name) {
    Protocol *protocol = objc_getProtocol(name);
    if (protocol) class_addProtocol(cls, protocol);
}
/* -------- src/window/cocoa_drag.c */
/* Dragging pasteboard. Use AppKit's text and URL types for other apps.
   Loguia's other MIME types travel under a private pasteboard type. */
#include <limits.h>

enum { LG__MAC_COPY = 1, LG__MAC_MOVE = 16, LG__MAC_MIME_SIZE = 128 };
static const char lg__mac_drag_marker[] = "org.loguia.drag";
static const char lg__mac_mime_prefix[] = "org.loguia.mime.";
static struct {
    id mouse_down;
    int active, returned, drop_pending;
    CGPoint drop;
} lg__mac_drag;

static void lg__mac_drag_mouse_down(id event) {
    id retained = event ? lg__m(event, "retain") : NULL;
    if (lg__mac_drag.mouse_down) lg__mv(lg__mac_drag.mouse_down, "release");
    lg__mac_drag.mouse_down = retained;
}

static id lg__mac_mime_type(const char *mime) {
    static const char digits[] = "0123456789abcdef";
    char name[sizeof lg__mac_mime_prefix + 2 * LG__MAC_MIME_SIZE], *p;
    size_t i, n = strlen(mime);
    if (!n || n >= LG__MAC_MIME_SIZE) return NULL;
    memcpy(name, lg__mac_mime_prefix, sizeof lg__mac_mime_prefix - 1);
    p = name + sizeof lg__mac_mime_prefix - 1;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)mime[i];
        *p++ = digits[c >> 4]; *p++ = digits[c & 15];
    }
    *p = 0;
    return lg__mac_string(name);
}
static int lg__mac_unhex(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}
static int lg__mac_mime_name(id type, char name[LG__MAC_MIME_SIZE]) {
    const char *p = lg__mac_text(type);
    size_t prefix = sizeof lg__mac_mime_prefix - 1, n, i;
    if (strncmp(p, lg__mac_mime_prefix, prefix)) return 0;
    p += prefix;
    n = strlen(p);
    if (!n || n % 2 || n / 2 >= LG__MAC_MIME_SIZE) return 0;
    for (i = 0; i < n / 2; i++) {
        int high = lg__mac_unhex(p[2 * i]), low = lg__mac_unhex(p[2 * i + 1]);
        if (high < 0 || low < 0 || !(high || low)) return 0;
        name[i] = (char)(high * 16 + low);
    }
    name[i] = 0;
    return 1;
}

static int lg__mac_drag_set(id item, const char *selector, id value, id type) {
    return value && type && ((BOOL (*)(id, SEL, id, id))objc_msgSend)(item, sel_registerName(selector), value, type);
}
static id lg__mac_drag_string(const char *bytes, size_t size) {
    id s = lg__m(lg__mac_class("NSString"), "alloc");
    s = ((id (*)(id, SEL, const void *, unsigned long, unsigned long))objc_msgSend)(
        s, sel_registerName("initWithBytes:length:encoding:"), bytes, (unsigned long)size, 4ul /* UTF-8 */);
    return s ? lg__m(s, "autorelease") : NULL;
}
static id lg__mac_drag_data(const void *bytes, int size) {
    return ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
        lg__mac_class("NSData"), sel_registerName("dataWithBytes:length:"), bytes, (unsigned long)size);
}
static id lg__mac_drag_item(void) {
    return lg__m(lg__m(lg__m(lg__mac_class("NSPasteboardItem"), "alloc"), "init"), "autorelease");
}

/* A native file drag has a pasteboard item per URL. Put the first URL and
   the other representations on the same item. */
static int lg__mac_drag_add_urls(id items, id first, const char *p, int size) {
    const char *end = p + size;
    int any = 0;
    while (p < end) {
        const char *e = p;
        while (e < end && *e != '\r' && *e != '\n') e++;
        if (e > p && *p != '#') {
            id string = lg__mac_drag_string(p, (size_t)(e - p));
            id url = string ? lg__m1(lg__mac_class("NSURL"), "URLWithString:", string) : NULL;
            if (url && lg__m(url, "scheme")) {
                id item = any ? lg__mac_drag_item() : first;
                id type = lg__mb(url, "isFileURL") ? NSPasteboardTypeFileURL : NSPasteboardTypeURL;
                if (lg__mac_drag_set(item, "setString:forType:", lg__m(url, "absoluteString"), type)) {
                    if (any) lg__mac_add(items, item);
                    any = 1;
                }
            }
        }
        p = e;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    return any;
}
static id lg__mac_drag_writers(void) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, any = 0, custom = 0;
    id items = lg__m(lg__mac_class("NSMutableArray"), "array"), first = lg__mac_drag_item();
    lg__mac_add(items, first);
    for (i = 0; i < n; i++) {
        int size;
        const char *bytes = (const char *)lg_drag_data(types[i], &size);
        if (!strcmp(types[i], "text/plain"))
            any |= lg__mac_drag_set(first, "setString:forType:", lg__mac_drag_string(bytes, (size_t)size), NSPasteboardTypeString);
        else if (!strcmp(types[i], "text/uri-list"))
            any |= lg__mac_drag_add_urls(items, first, bytes, size);
        else
            custom |= lg__mac_drag_set(first, "setData:forType:", lg__mac_drag_data(bytes, size), lg__mac_mime_type(types[i]));
    }
    if (custom) lg__mac_drag_set(first, "setData:forType:", lg__mac_drag_data("1", 1), lg__mac_string(lg__mac_drag_marker));
    return any || custom ? items : NULL;
}

/* Copy a text/uri-list from the individual file or URL items. */
static id lg__mac_drag_urls(id board) {
    id items = lg__m(board, "pasteboardItems"), bytes = lg__m(lg__mac_class("NSMutableData"), "data");
    unsigned long i, count = lg__mac_count(items);
    for (i = 0; i < count; i++) {
        id item = lg__mac_at(items, i), s = lg__m1(item, "stringForType:", NSPasteboardTypeFileURL);
        const char *text;
        size_t size;
        if (!s) s = lg__m1(item, "stringForType:", NSPasteboardTypeURL);
        if (!s) continue;
        text = lg__mac_text(s);
        size = strlen(text);
        if (!size || strpbrk(text, "\r\n")) continue;
        ((void (*)(id, SEL, const void *, unsigned long))objc_msgSend)(bytes, sel_registerName("appendBytes:length:"), text, (unsigned long)size);
        ((void (*)(id, SEL, const void *, unsigned long))objc_msgSend)(bytes, sel_registerName("appendBytes:length:"), "\r\n", 2ul);
    }
    return ((unsigned long (*)(id, SEL))objc_msgSend)(bytes, sel_registerName("length")) ? bytes : NULL;
}

static CGPoint lg__mac_drag_point(id info) {
    return lg__mac_view_point(((CGPoint (*)(id, SEL))objc_msgSend)(info, sel_registerName("draggingLocation")));
}
static int lg__mac_drag_own(id info) { return lg__mac_drag.active && lg__m(info, "draggingSource") == lg__mac.view; }
static unsigned long lg__mac_drag_mask(id info) {
    return ((unsigned long (*)(id, SEL))objc_msgSend)(info, sel_registerName("draggingSourceOperationMask"));
}
static unsigned long lg__mac_drag_effect(id info, CGPoint at) {
    unsigned long allowed = lg__mac_drag_mask(info);
    int action;
    if (lg__mac_drag_own(info)) return allowed & LG__MAC_COPY ? LG__MAC_COPY : allowed & LG__MAC_MOVE;
    if (lg__c.drag.on != 2 || !lg_drop_wanted(&action) || !lg__in(lg__c.drag.want_rect, (float)at.x, (float)at.y)) return 0;
    if (action == LG_DROP_MOVE && (allowed & LG__MAC_MOVE)) return LG__MAC_MOVE;
    return allowed & LG__MAC_COPY;
}
static unsigned long lg__mac_drag_updated(id self, SEL cmd, id info) {
    CGPoint p;
    (void)cmd;
    if (self != lg__mac.view || !lg__w.open) return 0;
    p = lg__mac_drag_point(info);
    lg_input_mouse_pos((float)p.x, (float)p.y);
    lg__w.idle = 3;
    return lg__mac_drag_effect(info, p);
}
static unsigned long lg__mac_drag_entered(id self, SEL cmd, id info) {
    const char *types[LOGUIA_DRAG_TYPES];
    char names[LOGUIA_DRAG_TYPES][LG__MAC_MIME_SIZE];
    int n = 0;
    if (self != lg__mac.view || !lg__w.open) return 0;
    if (!lg__mac_drag_own(info)) {
        id offered = lg__m(lg__m(info, "draggingPasteboard"), "types");
        unsigned long i, count = lg__mac_count(offered);
        /* Match the type order apps advertised, or fall back to the two common types. */
        for (i = 0; i < count && n < LOGUIA_DRAG_TYPES; i++) {
            id type = lg__mac_at(offered, i);
            if (lg__mac_mime_name(type, names[n])) { types[n] = names[n]; n++; }
        }
        if (n < LOGUIA_DRAG_TYPES && (lg__mac_contains(offered, NSPasteboardTypeFileURL) || lg__mac_contains(offered, NSPasteboardTypeURL)))
            types[n++] = "text/uri-list";
        if (n < LOGUIA_DRAG_TYPES && lg__mac_contains(offered, NSPasteboardTypeString)) types[n++] = "text/plain";
        lg_input_drag_enter(types, n);
    }
    return lg__mac_drag_updated(self, cmd, info);
}
static void lg__mac_drag_exited(id self, SEL cmd, id info) {
    (void)cmd; (void)info;
    if (self != lg__mac.view) return;
    lg_input_drag_leave();
    lg__w.idle = 3;
}
static BOOL lg__mac_drag_prepare(id self, SEL cmd, id info) {
    return lg__mac_drag_updated(self, cmd, info) ? YES : NO;
}
static BOOL lg__mac_drag_perform(id self, SEL cmd, id info) {
    const char *want, *bytes = NULL;
    unsigned long size = 0, effect = lg__mac_drag_updated(self, cmd, info);
    id board, data = NULL;
    if (!effect) return NO;
    if (lg__mac_drag_own(info)) {
        lg__mac_drag.returned = 1;
        lg__mac_drag.drop = lg__mac_drag_point(info);
        return YES;
    }
    want = lg_drop_wanted(NULL);
    if (!want) return NO;
    board = lg__m(info, "draggingPasteboard");
    if (!strcmp(want, "text/plain")) {
        id text = lg__m1(board, "stringForType:", NSPasteboardTypeString);
        data = ((id (*)(id, SEL, unsigned long))objc_msgSend)(text, sel_registerName("dataUsingEncoding:"), 4ul /* UTF-8 */);
    } else if (!strcmp(want, "text/uri-list")) data = lg__mac_drag_urls(board);
    else data = lg__m1(board, "dataForType:", lg__mac_mime_type(want));
    if (data) {
        size = ((unsigned long (*)(id, SEL))objc_msgSend)(data, sel_registerName("length"));
        bytes = size ? ((const char *(*)(id, SEL))objc_msgSend)(data, sel_registerName("bytes")) : "";
    }
    if (bytes && size <= INT_MAX && lg__input_drop(want, bytes, (int)size, effect == LG__MAC_MOVE ? LG_DROP_MOVE : LG_DROP_COPY)) {
        lg__mac_drag.drop = lg__mac_drag_point(info);
        lg__mac_drag.drop_pending = 1;
        return YES;
    }
    lg__drag_clear();
    return NO;
}

static unsigned long lg__mac_drag_source_mask(id self, SEL cmd, id session, long context) {
    (void)cmd; (void)session; (void)context;
    return self == lg__mac.view ? LG__MAC_COPY | (lg_drag_allows_move() ? LG__MAC_MOVE : 0) : 0;
}
static void lg__mac_drag_ended(id self, SEL cmd, id session, CGPoint screen, unsigned long operation) {
    (void)cmd; (void)session; (void)screen;
    if (self != lg__mac.view || !lg__mac_drag.active) return;
    lg__mac_drag.active = 0;
    lg__mac_drag_mouse_down(NULL);
    lg_input_mouse_button(0, 0);
    if (lg__mac_drag.returned) {
        lg_drag_returned();
        lg_input_mouse_pos((float)lg__mac_drag.drop.x, (float)lg__mac_drag.drop.y);
        lg__mac_drag.drop_pending = 1;
    } else lg_drag_outside_done(operation & LG__MAC_MOVE ? LG_DROP_MOVE : operation & LG__MAC_COPY ? LG_DROP_COPY : 0);
    lg__w.idle = 3;
}

static void lg__mac_drag_before_frame(void) {
    if (!lg__mac_drag.drop_pending) return;
    lg_input_mouse_pos((float)lg__mac_drag.drop.x, (float)lg__mac_drag.drop.y);
    lg__mac_drag.drop_pending = 0;
}

static void lg__mac_drag_start(void) {
    id writers, items, event, icon, session;
    CGPoint down;
    unsigned long i, count;
    if (!lg__w.open || lg__mac_drag.active || !lg__mac_drag.mouse_down || !lg_mouse_down(0) ||
        !lg_drag_types(NULL, 0) || CGRectContainsPoint(lg__mac_bounds(), CGPointMake(lg__c.mx, lg__c.my))) return;
    writers = lg__mac_drag_writers();
    if (!writers) return;
    count = lg__mac_count(writers);
    items = lg__m(lg__mac_class("NSMutableArray"), "array");
    icon = lg__m1(lg__mac_class("NSImage"), "imageNamed:", lg__mac_string(count > 1 ? "NSMultipleDocuments" : "NSGenericDocument"));
    event = lg__m(lg__mac_drag.mouse_down, "retain");     /* the completion callback can release our saved event */
    down = lg__mac_view_point(((CGPoint (*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow")));
    for (i = 0; i < count; i++) {
        id item = lg__m1(lg__m(lg__mac_class("NSDraggingItem"), "alloc"), "initWithPasteboardWriter:", lg__mac_at(writers, i));
        ((void (*)(id, SEL, CGRect, id))objc_msgSend)(item, sel_registerName("setDraggingFrame:contents:"),
                                                     CGRectMake(down.x - 12, down.y - 12, 24, 24), icon);
        lg__mac_add(items, item);
        lg__mv(item, "release");
    }
    lg__mac_drag.active = 1;
    lg__mac_drag.returned = 0;
    lg_drag_outside();
    session = ((id (*)(id, SEL, id, id, id))objc_msgSend)(lg__mac.view, sel_registerName("beginDraggingSessionWithItems:event:source:"),
                                                         items, event, lg__mac.view);
    lg__mv(event, "release");
    if (!session && lg__mac_drag.active) {
        lg__mac_drag.active = 0;
        lg_drag_returned();
    }
}

static void lg__mac_drag_methods(Class view) {
    lg__mac_protocol(view, "NSDraggingDestination");
    lg__mac_protocol(view, "NSDraggingSource");
    class_addMethod(view, sel_registerName("draggingEntered:"), (IMP)lg__mac_drag_entered, "Q@:@");
    class_addMethod(view, sel_registerName("draggingUpdated:"), (IMP)lg__mac_drag_updated, "Q@:@");
    class_addMethod(view, sel_registerName("draggingExited:"), (IMP)lg__mac_drag_exited, "v@:@");
    class_addMethod(view, sel_registerName("wantsPeriodicDraggingUpdates"), (IMP)lg__mac_yes, LG__MAC_BOOL "@:");
    class_addMethod(view, sel_registerName("prepareForDragOperation:"), (IMP)lg__mac_drag_prepare, LG__MAC_BOOL "@:@");
    class_addMethod(view, sel_registerName("performDragOperation:"), (IMP)lg__mac_drag_perform, LG__MAC_BOOL "@:@");
    class_addMethod(view, sel_registerName("draggingSession:sourceOperationMaskForDraggingContext:"), (IMP)lg__mac_drag_source_mask, "Q@:@q");
    class_addMethod(view, sel_registerName("draggingSession:endedAtPoint:operation:"), (IMP)lg__mac_drag_ended, "v@:@{CGPoint=dd}Q");
}

static void lg__mac_drag_register(void) {
    id types = lg__m(lg__mac_class("NSMutableArray"), "array");
    lg__mac_add(types, NSPasteboardTypeFileURL);
    lg__mac_add(types, NSPasteboardTypeURL);
    lg__mac_add(types, NSPasteboardTypeString);
    lg__mac_add(types, lg__mac_string(lg__mac_drag_marker));
    ((void (*)(id, SEL, id))objc_msgSend)(lg__mac.view, sel_registerName("registerForDraggedTypes:"), types);
}
/* -------- src/window/cocoa_access.c */
/* Keep one NSAccessibilityElement per exposed widget. Its methods read the
   last completed Loguia frame, including while the next frame is being made. */
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
extern void NSAccessibilityPostNotification(id element, id notification);
extern void NSAccessibilityPostNotificationWithUserInfo(id element, id notification, id user_info);
extern id NSAccessibilityLayoutChangedNotification, NSAccessibilityValueChangedNotification;
extern id NSAccessibilityFocusedUIElementChangedNotification, NSAccessibilitySelectedTextChangedNotification;
extern id NSAccessibilityAnnouncementRequestedNotification, NSAccessibilityAnnouncementKey, NSAccessibilityPriorityKey;
#ifdef __cplusplus
}
#endif

typedef struct {
    id element;
    int parent, child, next;
} lg__mac_ax_row;
static struct {
    id elements;
    lg__mac_ax_row *rows;
    int count, capacity, first, focus;
    int force, requested;
} lg__mac_ax;
static char lg__mac_ax_key;

static id lg__mac_ax_key_for(unsigned int id_number) {
    return ((id (*)(id, SEL, unsigned int))objc_msgSend)(
        lg__mac_class("NSNumber"), sel_registerName("numberWithUnsignedInt:"), id_number);
}
static id lg__mac_ax_number(float value) {
    return ((id (*)(id, SEL, float))objc_msgSend)(lg__mac_class("NSNumber"), sel_registerName("numberWithFloat:"), value);
}
static void lg__mac_ax_put(id dict, id key, id value) {
    ((void (*)(id, SEL, id, id))objc_msgSend)(dict, sel_registerName("setObject:forKey:"), value, key);
}
static lg__ctx *lg__mac_ax_context(void) {
    return lg__native_context ? &lg__native_context->state : &lg__c;
}
static const lg_access_node *lg__mac_ax_snapshot(int *count) {
    lg__ctx *c = lg__mac_ax_context();
    if (c->frame_open) { *count = c->nax_old; return c->ax_old; }
    *count = c->nax;
    return c->ax;
}
static int lg__mac_ax_index(id self) {
    id key = objc_getAssociatedObject(self, &lg__mac_ax_key);
    int count, i;
    unsigned int id_number;
    const lg_access_node *nodes;
    lg__ctx *c = lg__mac_ax_context();
    if (!key || !lg__mac_ax.count || !c->ax_on) return -1;
    id_number = ((unsigned int (*)(id, SEL))objc_msgSend)(key, sel_registerName("unsignedIntValue"));
    nodes = lg__mac_ax_snapshot(&count);
    if (!count) return -1;
    i = lg__ax_lookup(nodes, c->ax_map, c->capmap, id_number);
    return i >= 0 && i < count && i < lg__mac_ax.count && lg__mac_ax.rows[i].element == self ? i : -1;
}
static const lg_access_node *lg__mac_ax_node(id self) {
    int i = lg__mac_ax_index(self), count;
    const lg_access_node *nodes = lg__mac_ax_snapshot(&count);
    return i < 0 ? NULL : &nodes[i];
}
static int lg__mac_ax_is(id value, const char *cls) {
    return value && ((BOOL (*)(id, SEL, id))objc_msgSend)(value, sel_registerName("isKindOfClass:"), lg__mac_class(cls));
}
static BOOL lg__mac_ax_element(id self, SEL cmd) { (void)cmd; return lg__mac_ax_index(self) >= 0 ? YES : NO; }
static BOOL lg__mac_ax_view_element(id self, SEL cmd) { (void)cmd; return self == lg__mac.view && lg__mac_ax.force != 0 ? YES : NO; }

static id lg__mac_ax_role(id self, SEL cmd) {
    static const char *const roles[LG_ROLE_COUNT] = {
        "AXGroup", "AXGroup", "AXGroup", "AXGroup", "AXGroup", "AXToolbar", "AXStaticText",
        "AXStaticText", "AXHeading", "AXLink", "AXImage", "AXSplitter",
        "AXButton", "AXCheckBox", "AXCheckBox", "AXRadioButton", "AXSlider", "AXProgressIndicator",
        "AXTextField", "AXTextField", "AXTextArea", "AXComboBox",
        "AXList", "AXRow", "AXMenuBar", "AXMenu", "AXMenuItem", "AXMenuItem",
        "AXMenu", "AXHelpTag", "AXTabGroup", "AXRadioButton", "AXTable", "AXCell", "AXColumn",
        "AXOutline", "AXRow", "AXDisclosureTriangle", "AXGroup", "AXIncrementor", "AXSplitter"
    };
    const lg_access_node *n = self == lg__mac.view ? NULL : lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_string(n && n->role > LG_ROLE_NONE && n->role < LG_ROLE_COUNT ? roles[n->role] : "AXGroup");
}
static id lg__mac_ax_subrole(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!n) return NULL;
    if (n->role == LG_ROLE_PASSWORD_FIELD) return lg__mac_string("AXSecureTextField");
    if (n->role == LG_ROLE_TREE_ITEM) return lg__mac_string("AXOutlineRow");
    return NULL;
}
static id lg__mac_ax_label(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && *n->name ? lg__mac_string(n->name) : NULL;
}
static id lg__mac_ax_help(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && *n->description ? lg__mac_string(n->description) : NULL;
}
static int lg__mac_ax_text_node(const lg_access_node *n) {
    return n && (n->role == LG_ROLE_TEXT_FIELD || n->role == LG_ROLE_TEXT_EDITOR || n->role == LG_ROLE_PASSWORD_FIELD);
}
static int lg__mac_ax_adjustable(const lg_access_node *n) {
    return n && (n->role == LG_ROLE_SLIDER || n->role == LG_ROLE_SPIN_BUTTON || n->role == LG_ROLE_SPLITTER);
}
static int lg__mac_ax_number_node(const lg_access_node *n) {
    return lg__mac_ax_adjustable(n) || (n && n->role == LG_ROLE_PROGRESS);
}
static id lg__mac_ax_value(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!n) return NULL;
    if (lg__mac_ax_number_node(n)) return lg__mac_ax_number(n->value);
    if (n->state & LG_ACCESS_CHECKABLE) return lg__mac_ax_number((n->state & LG_ACCESS_CHECKED) != 0);
    if (n->role == LG_ROLE_TAB || n->role == LG_ROLE_RADIO) return lg__mac_ax_number((n->state & LG_ACCESS_SELECTED) != 0);
    if (n->role == LG_ROLE_EXPANDER) return lg__mac_ax_number((n->state & LG_ACCESS_EXPANDED) != 0);
    if (lg__mac_ax_text_node(n) || *n->text) return lg__mac_string(n->text);
    if (n->role == LG_ROLE_LABEL || n->role == LG_ROLE_STATUS || n->role == LG_ROLE_HEADING) return lg__mac_string(n->name);
    return NULL;
}
static id lg__mac_ax_min(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_number_node(n) ? lg__mac_ax_number(n->min) : NULL;
}
static id lg__mac_ax_max(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_number_node(n) ? lg__mac_ax_number(n->max) : NULL;
}
static CGRect lg__mac_ax_frame_rect(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n ? lg__mac_screen_rect(CGRectMake(n->x, n->y, n->w, n->h)) : CGRectMake(0, 0, 0, 0);
}
static id lg__mac_ax_parent(id self, SEL cmd) {
    int i = lg__mac_ax_index(self), p;
    (void)cmd;
    if (i < 0) return NULL;
    p = lg__mac_ax.rows[i].parent;
    return p < 0 ? lg__mac.view : lg__mac_ax.rows[p].element;
}
static void lg__mac_ax_wake(void) {
    if (lg__mac_ax.force == 0) return;
    lg__mac_ax.requested = 1;
    if (lg__w.idle < 1) lg__w.idle = 1;
}
static id lg__mac_ax_children(id self, SEL cmd) {
    int i;
    id children = lg__m(lg__mac_class("NSMutableArray"), "array");
    (void)cmd;
    if (self == lg__mac.view) {
        if (!lg__mac_ax_context()->ax_on) { lg__mac_ax_wake(); return children; }
        i = lg__mac_ax.count ? lg__mac_ax.first : -1;
    } else {
        i = lg__mac_ax_index(self);
        i = i >= 0 ? lg__mac_ax.rows[i].child : -1;
    }
    for (; i >= 0; i = lg__mac_ax.rows[i].next) lg__mac_add(children, lg__mac_ax.rows[i].element);
    return children;
}
static id lg__mac_ax_focused_element(id self, SEL cmd) {
    (void)cmd;
    if (self != lg__mac.view || lg__mac_ax.force == 0) return NULL;
    if (!lg__mac_ax_context()->ax_on) { lg__mac_ax_wake(); return self; }
    return lg__mac_ax.focus >= 0 ? lg__mac_ax.rows[lg__mac_ax.focus].element : self;
}
static id lg__mac_ax_hit(id self, SEL cmd, CGPoint screen) {
    int count, i;
    CGPoint p;
    const lg_access_node *nodes;
    (void)cmd;
    if (self != lg__mac.view || lg__mac_ax.force == 0) return NULL;
    if (!lg__mac_ax_context()->ax_on) lg__mac_ax_wake();
    nodes = lg__mac_ax_snapshot(&count);
    p = ((CGPoint (*)(id, SEL, CGPoint))objc_msgSend)(lg__mac.window, sel_registerName("convertPointFromScreen:"), screen);
    p = lg__mac_view_point(p);
    i = count < lg__mac_ax.count ? count : lg__mac_ax.count;
    while (i-- > 0) {
        const lg_access_node *n = &nodes[i];
        if (lg__mac_ax.rows[i].element && !(n->state & LG_ACCESS_OFFSCREEN) &&
            lg__in(lg__r(n->x, n->y, n->w, n->h), (float)p.x, (float)p.y)) return lg__mac_ax.rows[i].element;
    }
    return self;
}

static BOOL lg__mac_ax_enabled(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && !(n->state & LG_ACCESS_DISABLED) ? YES : NO;
}
static BOOL lg__mac_ax_focused(id self, SEL cmd) { (void)cmd; return self == lg__mac_ax_focused_element(lg__mac.view, NULL) ? YES : NO; }
static BOOL lg__mac_ax_selected(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && (n->state & LG_ACCESS_SELECTED) ? YES : NO;
}
static BOOL lg__mac_ax_expanded(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && (n->state & LG_ACCESS_EXPANDED) ? YES : NO;
}
static void lg__mac_ax_do(const lg_access_node *n, int action, float value, const char *text) {
    lg_context *previous = lg_context_get();
    if (lg__native_context) lg_context_set(lg__native_context);
    lg_access_do(n->id, action, value, text);
    lg_context_set(previous);
    lg__mac_ax_wake();
}
static int lg__mac_ax_actionable(const lg_access_node *n) {
    return n && (n->state & LG_ACCESS_FOCUSABLE) && !(n->state & LG_ACCESS_DISABLED);
}
static int lg__mac_ax_can_press(const lg_access_node *n) {
    if (!lg__mac_ax_actionable(n)) return 0;
    switch (n->role) {
    case LG_ROLE_BUTTON: case LG_ROLE_TOGGLE_BUTTON: case LG_ROLE_CHECKBOX: case LG_ROLE_RADIO: case LG_ROLE_LINK:
    case LG_ROLE_COMBO_BOX: case LG_ROLE_LIST_ITEM: case LG_ROLE_MENU: case LG_ROLE_MENU_ITEM: case LG_ROLE_CHECK_MENU_ITEM:
    case LG_ROLE_TAB: case LG_ROLE_TREE_ITEM: case LG_ROLE_EXPANDER: case LG_ROLE_COLUMN_HEADER: case LG_ROLE_SPIN_BUTTON:
        return 1;
    }
    return 0;
}
static int lg__mac_ax_can_set_value(const lg_access_node *n) {
    return lg__mac_ax_actionable(n) && (lg__mac_ax_adjustable(n) ||
        (lg__mac_ax_text_node(n) && (n->state & LG_ACCESS_EDITABLE) && !(n->state & LG_ACCESS_READ_ONLY)));
}
static void lg__mac_ax_set_focus(id self, SEL cmd, BOOL focus) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (focus && lg__mac_ax_actionable(n)) lg__mac_ax_do(n, LG_ACCESS_FOCUS, 0, NULL);
}
static BOOL lg__mac_ax_press(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_can_press(n)) return NO;
    lg__mac_ax_do(n, LG_ACCESS_PRESS, 0, NULL);
    return YES;
}
static BOOL lg__mac_ax_step(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    float step;
    if (!lg__mac_ax_actionable(n) || !lg__mac_ax_adjustable(n)) return NO;
    step = n->step > 0 ? n->step : (n->max - n->min) / 100;
    if (cmd == sel_registerName("accessibilityPerformDecrement")) step = -step;
    lg__mac_ax_do(n, LG_ACCESS_SET_VALUE, lg__clamp(n->value + step, n->min, n->max), NULL);
    return YES;
}
static void lg__mac_ax_set_value(id self, SEL cmd, id value) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_can_set_value(n)) return;
    if (lg__mac_ax_adjustable(n)) {
        float v;
        if (!lg__mac_ax_is(value, "NSNumber")) return;
        v = ((float (*)(id, SEL))objc_msgSend)(value, sel_registerName("floatValue"));
        if (v == v) lg__mac_ax_do(n, LG_ACCESS_SET_VALUE, lg__clamp(v, n->min, n->max), NULL);
    } else if (lg__mac_ax_is(value, "NSString")) lg__mac_ax_do(n, LG_ACCESS_SET_TEXT, 0, lg__mac_text(value));
}

static unsigned long lg__mac_ax_utf16(const char *text, int chars) {
    const char *p = text, *end = p + strlen(p);
    unsigned long units = 0;
    while (p < end && chars-- > 0) {
        unsigned int cp;
        p = lg__utf8(p, end, &cp);
        units += cp >= 0x10000 ? 2 : 1;
    }
    return units;
}
static long lg__mac_ax_text_length(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_text_node(n) ? (long)lg__mac_ax_utf16(n->text, INT_MAX) : 0;
}
static lg__mac_range lg__mac_ax_selection(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    lg__mac_range r = {0, 0};
    (void)cmd;
    if (lg__mac_ax_text_node(n)) {
        unsigned long a = lg__mac_ax_utf16(n->text, n->caret), b = lg__mac_ax_utf16(n->text, n->selection);
        r.location = a < b ? a : b;
        r.length = a > b ? a - b : b - a;
    }
    return r;
}
static id lg__mac_ax_string_range(id self, SEL cmd, lg__mac_range r) {
    const lg_access_node *n = lg__mac_ax_node(self);
    unsigned long count;
    (void)cmd;
    if (!lg__mac_ax_text_node(n)) return NULL;
    count = lg__mac_ax_utf16(n->text, INT_MAX);
    if (r.location > count || r.length > count - r.location) return NULL;
    return ((id (*)(id, SEL, lg__mac_range))objc_msgSend)(lg__mac_string(n->text), sel_registerName("substringWithRange:"), r);
}
static id lg__mac_ax_selected_text(id self, SEL cmd) {
    (void)cmd;
    return lg__mac_ax_string_range(self, NULL, lg__mac_ax_selection(self, NULL));
}
static void lg__mac_ax_set_selection(id self, SEL cmd, lg__mac_range r) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_actionable(n) || !lg__mac_ax_text_node(n) || r.length) return;
    if (!(n->state & LG_ACCESS_FOCUSED)) lg__mac_ax_do(n, LG_ACCESS_FOCUS, 0, NULL);
    lg__mac_ax_do(n, LG_ACCESS_SET_CARET, (float)lg__ax_chars(n->text, lg__mac_byte(n->text, r.location)), NULL);
}
static BOOL lg__mac_ax_allowed(id self, SEL cmd, SEL selector) {
    const lg_access_node *n = lg__mac_ax_node(self);
    struct objc_super base;
    if (selector == sel_registerName("accessibilityPerformPress")) return lg__mac_ax_can_press(n) ? YES : NO;
    if (selector == sel_registerName("accessibilityPerformIncrement") || selector == sel_registerName("accessibilityPerformDecrement"))
        return lg__mac_ax_actionable(n) && lg__mac_ax_adjustable(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilityValue:")) return lg__mac_ax_can_set_value(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilityFocused:")) return lg__mac_ax_actionable(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilitySelectedTextRange:"))
        return lg__mac_ax_actionable(n) && lg__mac_ax_text_node(n) ? YES : NO;
    base.receiver = self;
    base.super_class = objc_getClass("NSAccessibilityElement");
    return ((BOOL (*)(struct objc_super *, SEL, SEL))objc_msgSendSuper)(&base, cmd, selector);
}

static void lg__mac_ax_methods(Class view) {
    Class cls = objc_getClass("LoguiaAccessibilityElement");
    if (!cls) {
        cls = objc_allocateClassPair(objc_getClass("NSAccessibilityElement"), "LoguiaAccessibilityElement", 0);
        class_addMethod(cls, sel_registerName("isAccessibilityElement"), (IMP)lg__mac_ax_element, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityRole"), (IMP)lg__mac_ax_role, "@@:");
        class_addMethod(cls, sel_registerName("accessibilitySubrole"), (IMP)lg__mac_ax_subrole, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityLabel"), (IMP)lg__mac_ax_label, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityHelp"), (IMP)lg__mac_ax_help, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityValue"), (IMP)lg__mac_ax_value, "@@:");
        class_addMethod(cls, sel_registerName("setAccessibilityValue:"), (IMP)lg__mac_ax_set_value, "v@:@");
        class_addMethod(cls, sel_registerName("accessibilityMinValue"), (IMP)lg__mac_ax_min, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityMaxValue"), (IMP)lg__mac_ax_max, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityFrame"), (IMP)lg__mac_ax_frame_rect, "{CGRect={CGPoint=dd}{CGSize=dd}}@:");
        class_addMethod(cls, sel_registerName("accessibilityParent"), (IMP)lg__mac_ax_parent, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityChildren"), (IMP)lg__mac_ax_children, "@@:");
        class_addMethod(cls, sel_registerName("isAccessibilityEnabled"), (IMP)lg__mac_ax_enabled, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("isAccessibilityFocused"), (IMP)lg__mac_ax_focused, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("setAccessibilityFocused:"), (IMP)lg__mac_ax_set_focus, "v@:" LG__MAC_BOOL);
        class_addMethod(cls, sel_registerName("isAccessibilitySelected"), (IMP)lg__mac_ax_selected, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("isAccessibilityExpanded"), (IMP)lg__mac_ax_expanded, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformPress"), (IMP)lg__mac_ax_press, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformIncrement"), (IMP)lg__mac_ax_step, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformDecrement"), (IMP)lg__mac_ax_step, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityNumberOfCharacters"), (IMP)lg__mac_ax_text_length, "q@:");
        class_addMethod(cls, sel_registerName("accessibilitySelectedTextRange"), (IMP)lg__mac_ax_selection, "{_NSRange=QQ}@:");
        class_addMethod(cls, sel_registerName("setAccessibilitySelectedTextRange:"), (IMP)lg__mac_ax_set_selection, "v@:{_NSRange=QQ}");
        class_addMethod(cls, sel_registerName("accessibilitySelectedText"), (IMP)lg__mac_ax_selected_text, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityStringForRange:"), (IMP)lg__mac_ax_string_range, "@@:{_NSRange=QQ}");
        class_addMethod(cls, sel_registerName("isAccessibilitySelectorAllowed:"), (IMP)lg__mac_ax_allowed, LG__MAC_BOOL "@::");
        objc_registerClassPair(cls);
    }
    class_addMethod(view, sel_registerName("isAccessibilityElement"), (IMP)lg__mac_ax_view_element, LG__MAC_BOOL "@:");
    class_addMethod(view, sel_registerName("accessibilityRole"), (IMP)lg__mac_ax_role, "@@:");
    class_addMethod(view, sel_registerName("accessibilityChildren"), (IMP)lg__mac_ax_children, "@@:");
    class_addMethod(view, sel_registerName("accessibilityFocusedUIElement"), (IMP)lg__mac_ax_focused_element, "@@:");
    class_addMethod(view, sel_registerName("accessibilityHitTest:"), (IMP)lg__mac_ax_hit, "@@:{CGPoint=dd}");
}

static void lg__mac_ax_open(void) {
    const char *force = getenv("LOGUIA_ACCESSIBILITY");
    memset(&lg__mac_ax, 0, sizeof lg__mac_ax);
    lg__mac_ax.force = force && !strcmp(force, "0") ? 0 : force && !strcmp(force, "1") ? 1 : -1;
    lg__mac_ax.first = lg__mac_ax.focus = -1;
}
static int lg__mac_ax_workspace(id workspace, const char *selector) {
    SEL sel = sel_registerName(selector);
    return ((BOOL (*)(id, SEL, SEL))objc_msgSend)(workspace, sel_registerName("respondsToSelector:"), sel) &&
           ((BOOL (*)(id, SEL))objc_msgSend)(workspace, sel);
}
static void lg__mac_ax_prepare(void) {
    id workspace;
    if (lg__mac_ax.force == 0 || lg_access_enabled()) return;
    workspace = lg__m(lg__mac_class("NSWorkspace"), "sharedWorkspace");
    if (lg__mac_ax.force == 1 || lg__mac_ax.requested ||
        lg__mac_ax_workspace(workspace, "isVoiceOverEnabled") || lg__mac_ax_workspace(workspace, "isSwitchControlEnabled"))
        lg_access_enable(1);
}
static void lg__mac_ax_close(void) {
    lg__mv(lg__mac_ax.elements, "release");
    LOGUIA_FREE(lg__mac_ax.rows);
    memset(&lg__mac_ax, 0, sizeof lg__mac_ax);
    lg__mac_ax.first = lg__mac_ax.focus = -1;
}

static void lg__mac_ax_announce(void) {
    int urgent;
    const char *say = lg_access_announcement(&urgent);
    id info, message = say ? lg__mac_string(say) : NULL;
    if (!message) return;
    info = lg__m(lg__mac_class("NSMutableDictionary"), "dictionary");
    lg__mac_ax_put(info, NSAccessibilityAnnouncementKey, message);
    lg__mac_ax_put(info, NSAccessibilityPriorityKey, lg__mac_ax_number(urgent ? 90 : 50));
    NSAccessibilityPostNotificationWithUserInfo(lg__mac.window, NSAccessibilityAnnouncementRequestedNotification, info);
}
static void lg__mac_ax_frame(void) {
    int count, i, layout, focus;
    const lg_access_node *nodes;
    id next, old, cls, before, after;
    if (lg__mac_ax.force == 0) return;
    if (!lg_access_enabled()) {
        if (lg__mac_ax.elements) {
            lg__mv(lg__mac_ax.elements, "release");
            lg__mac_ax.elements = NULL;
            lg__mac_ax.count = 0;
            lg__mac_ax.first = lg__mac_ax.focus = -1;
            NSAccessibilityPostNotification(lg__mac.view, NSAccessibilityLayoutChangedNotification);
        }
        lg__mac_ax_announce();
        return;
    }
    nodes = lg_access_nodes(&count);
    old = lg__mac_ax.elements;
    before = lg__mac_ax.focus >= 0 ? lg__mac_ax.rows[lg__mac_ax.focus].element : NULL;
    layout = count != lg__mac_ax.count || !old;
    if (!lg__ax_grow((void **)&lg__mac_ax.rows, &lg__mac_ax.capacity, count, (int)sizeof *lg__mac_ax.rows)) return;
    next = lg__m(lg__m(lg__mac_class("NSMutableDictionary"), "alloc"), "init");
    cls = lg__mac_class("LoguiaAccessibilityElement");
    for (i = 0; i < count; i++) {
        lg__mac_ax_row *row = &lg__mac_ax.rows[i];
        int parent = nodes[i].parent;
        row->child = row->next = -1;
        row->parent = parent;
        row->element = NULL;
        if (nodes[i].state & LG_ACCESS_HIDDEN || (parent >= 0 && !lg__mac_ax.rows[parent].element)) continue;
        {
            id key = lg__mac_ax_key_for(nodes[i].id), element = lg__m1(old, "objectForKey:", key);
            if (lg__m1(next, "objectForKey:", key)) continue;   /* the first of two identical widget IDs wins */
            if (!element) {
                element = lg__m(lg__m(cls, "alloc"), "init");
                if (!element) continue;
                objc_setAssociatedObject(element, &lg__mac_ax_key, key, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                lg__mv(element, "autorelease");
                layout = 1;
            }
            row->element = element;
            lg__mac_ax_put(next, key, element);
        }
    }
    lg__mac_ax.first = -1;
    for (i = count - 1; i >= 0; i--) {
        lg__mac_ax_row *row = &lg__mac_ax.rows[i];
        int *head;
        if (!row->element) continue;
        head = row->parent < 0 ? &lg__mac_ax.first : &lg__mac_ax.rows[row->parent].child;
        row->next = *head;
        *head = i;
    }
    layout |= lg__mac_count(old) != lg__mac_count(next);
    lg__mac_ax.count = count;
    lg__mac_ax.elements = next;
    focus = lg_access_focus();
    after = focus >= 0 && focus < count ? lg__mac_ax.rows[focus].element : NULL;
    lg__mac_ax.focus = after ? focus : -1;
    for (i = 0; i < count; i++) {
        const lg_access_node *n = &nodes[i];
        id element = lg__mac_ax.rows[i].element;
        if (!element || (n->changes & LG_ACCESS_NEW)) continue;
        if (n->changes & (LG_ACCESS_CHILDREN_CHANGED | LG_ACCESS_NAME_CHANGED | LG_ACCESS_DESCRIPTION_CHANGED)) layout = 1;
        if (n->changes & (LG_ACCESS_VALUE_CHANGED | LG_ACCESS_TEXT_CHANGED | LG_ACCESS_STATE_CHANGED))
            NSAccessibilityPostNotification(element, NSAccessibilityValueChangedNotification);
        if (n->changes & LG_ACCESS_CARET_MOVED)
            NSAccessibilityPostNotification(element, NSAccessibilitySelectedTextChangedNotification);
    }
    if (layout) NSAccessibilityPostNotification(lg__mac.view, NSAccessibilityLayoutChangedNotification);
    if (before != after) NSAccessibilityPostNotification(after ? after : lg__mac.view, NSAccessibilityFocusedUIElementChangedNotification);
    lg__mv(old, "release");
    lg__mac_ax_announce();
}
/* -------- src/window/cocoa.c */
static int lg__mac_key(unsigned int code) {
    switch (code) {
    case 123: return LG_KEY_LEFT;       case 124: return LG_KEY_RIGHT;
    case 126: return LG_KEY_UP;         case 125: return LG_KEY_DOWN;
    case 115: return LG_KEY_HOME;       case 119: return LG_KEY_END;
    case 51: return LG_KEY_BACKSPACE;   case 117: return LG_KEY_DELETE;
    case 36: case 76: return LG_KEY_ENTER;
    case 48: return LG_KEY_TAB;         case 53: return LG_KEY_ESCAPE;
    case 49: return LG_KEY_SPACE;
    case 116: return LG_KEY_PAGE_UP;    case 121: return LG_KEY_PAGE_DOWN;
    case 0: return LG_KEY_A;            case 8: return LG_KEY_C;
    case 9: return LG_KEY_V;            case 7: return LG_KEY_X;
    case 6: return LG_KEY_Z;            case 16: return LG_KEY_Y;
    }
    return LG_KEY_NONE;
}
/* the view draws the picture that the software module made */
static void lg__mac_draw(id self, SEL cmd, CGRect dirty) {
    CGRect b = lg__mac_bounds();
    CGContextRef ctx = (CGContextRef)lg__m(lg__m(lg__mac_class("NSGraphicsContext"), "currentContext"), "CGContext");
    CGColorSpaceRef space;
    CGDataProviderRef data;
    CGImageRef image;
    (void)self; (void)cmd; (void)dirty;
    if (!ctx || !lg__w.px) return;
    space = CGColorSpaceCreateDeviceRGB();
    data = CGDataProviderCreateWithData(0, lg__w.px, (size_t)lg__w.w * (size_t)lg__w.h * 4, 0);
    image = CGImageCreate((size_t)lg__w.w, (size_t)lg__w.h, 8, 32, (size_t)lg__w.w * 4, space, (CGBitmapInfo)kCGImageAlphaNoneSkipLast, data, 0, 0, kCGRenderingIntentDefault);
    CGContextTranslateCTM(ctx, 0, b.size.height);       /* the view counts from the top, pictures from the bottom */
    CGContextScaleCTM(ctx, 1, -1);
    CGContextDrawImage(ctx, CGRectMake(0, 0, b.size.width, b.size.height), image);
    CGImageRelease(image);
    CGDataProviderRelease(data);
    CGColorSpaceRelease(space);
}
/* Input methods: the view takes part in the system's text input, so the composing word comes here */
static void lg__mac_insert(id self, SEL cmd, id text, lg__mac_range r) {
    const char *t = lg__mac_text(text), *e = t + strlen(t);
    (void)self; (void)cmd; (void)r;
    while (t < e) { unsigned int cp; t = lg__utf8(t, e, &cp); if (cp < 0xF700 || cp > 0xF8FF) lg_input_char(cp); }
    lg_input_compose(0, 0);
    lg__w.idle = 3;
}
static void lg__mac_set_marked(id self, SEL cmd, id text, lg__mac_range sel, lg__mac_range rep) {
    const char *t = lg__mac_text(text);
    (void)self; (void)cmd; (void)rep;
    lg_input_compose(t, lg__mac_byte(t, sel.location));
    lg__w.idle = 3;
}
static void lg__mac_unmark(id self, SEL cmd) { (void)self; (void)cmd; lg_input_compose(0, 0); lg__w.idle = 3; }
static BOOL lg__mac_has_marked(id self, SEL cmd) { (void)self; (void)cmd; return lg__c.compose[0] ? YES : NO; }
static lg__mac_range lg__mac_marked_range(id self, SEL cmd) {
    lg__mac_range r;
    const char *p = lg__c.compose, *e = p + strlen(p);
    (void)self; (void)cmd;
    r.location = lg__c.compose[0] ? 0 : ~0ul >> 1; r.length = 0;        /* nothing marked: NSNotFound */
    while (p < e) { unsigned int cp; p = lg__utf8(p, e, &cp); r.length += cp >= 0x10000 ? 2 : 1; }
    return r;
}
static lg__mac_range lg__mac_selected_range(id self, SEL cmd) { lg__mac_range r; (void)self; (void)cmd; r.location = r.length = 0; return r; }
static id lg__mac_no_attrs(id self, SEL cmd) { (void)self; (void)cmd; return lg__m(lg__mac_class("NSArray"), "array"); }
static id lg__mac_substring(id self, SEL cmd, lg__mac_range r, lg__mac_range *actual) { (void)self; (void)cmd; (void)r; (void)actual; return 0; }
static unsigned long lg__mac_char_at(id self, SEL cmd, CGPoint p) { (void)self; (void)cmd; (void)p; return 0; }
static void lg__mac_command(id self, SEL cmd, SEL what) { (void)self; (void)cmd; (void)what; }   /* keys reach Loguia on their own */
/* where on the screen the caret is: the list of candidates opens there */
static CGRect lg__mac_first_rect(id self, SEL cmd, lg__mac_range r, lg__mac_range *actual) {
    float x = 0, y = 0, w = 0, h = 0;
    (void)self; (void)cmd; (void)r; (void)actual;
    lg_ime_rect(&x, &y, &w, &h);
    return lg__mac_screen_rect(CGRectMake(x, y, w, h));
}
static BOOL lg__mac_should_close(id self, SEL cmd, id sender) { (void)self; (void)cmd; (void)sender; lg__w.open = 0; return NO; }

static const char *lg__mac_get_clip(void *user) {
    id text = lg__m1(lg__m(lg__mac_class("NSPasteboard"), "generalPasteboard"), "stringForType:", NSPasteboardTypeString);
    const char *utf8 = text ? ((const char *(*)(id, SEL))objc_msgSend)(text, sel_registerName("UTF8String")) : 0;
    (void)user;
    if (!utf8) return "";
    {                                   /* the system's own copy lives only until the end of the frame */
        char *copy = (char *)LOGUIA_MALLOC(strlen(utf8) + 1);
        if (!copy) return "";
        strcpy(copy, utf8);
        LOGUIA_FREE(lg__w.clip);
        lg__w.clip = copy;
    }
    return lg__w.clip;
}
static void lg__mac_set_clip(void *user, const char *text) {
    id board = lg__m(lg__mac_class("NSPasteboard"), "generalPasteboard");
    (void)user;
    lg__m(board, "clearContents");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(board, sel_registerName("setString:forType:"), lg__mac_string(text), NSPasteboardTypeString);
}
/* the size of the view in points, and how many pixels a point is */
static void lg__mac_measure(void) {
    CGRect b = lg__mac_bounds();
    float scale = (float)((CGFloat (*)(id, SEL))objc_msgSend)(lg__mac.window, sel_registerName("backingScaleFactor"));
    int w, h;
    if (scale < 1) scale = 1;
    w = (int)((float)b.size.width * scale + 0.5f); h = (int)((float)b.size.height * scale + 0.5f);
    lg__w.scale = scale;
    if (w != lg__w.w || h != lg__w.h || !lg__w.px) lg__w_size(w, h);
}
static void lg__mac_event(id ev) {
    unsigned long type = ((unsigned long (*)(id, SEL))objc_msgSend)(ev, sel_registerName("type"));
    unsigned long mods = ((unsigned long (*)(id, SEL))objc_msgSend)(ev, sel_registerName("modifierFlags"));
    int key = type == 10 || type == 11, mouse = (type >= 1 && type <= 7) || (type >= 25 && type <= 27);
    lg__w.idle = 3;
    if (mouse) {
        CGPoint at = ((CGPoint (*)(id, SEL))objc_msgSend)(ev, sel_registerName("locationInWindow"));
        int here;
        at = lg__mac_view_point(at);
        here = lg__m(ev, "window") == lg__mac.window && CGRectContainsPoint(lg__mac_bounds(), at);
        if (!lg__mac_drag.active && lg__m(ev, "window") == lg__mac.window) lg_input_mouse_pos((float)at.x, (float)at.y);
        if (here || type == 2 || type == 4 || type == 26) {       /* the title bar has its own pointer events */
            if (!lg__mac_drag.active && (type == 1 || type == 2)) {
                lg__mac_drag_mouse_down(type == 1 ? ev : NULL);
                lg_input_mouse_button(0, type == 1);
            }
            if (type == 3 || type == 4) lg_input_mouse_button(1, type == 3);
            if (type == 25 || type == 26) lg_input_mouse_button(2, type == 25);
        }
    } else if (type == 22) {
        lg_input_scroll(0, (float)((CGFloat (*)(id, SEL))objc_msgSend)(ev, sel_registerName("scrollingDeltaY")) *
                           (((BOOL (*)(id, SEL))objc_msgSend)(ev, sel_registerName("hasPreciseScrollingDeltas")) ? 0.1f : 1.0f));
    } else if (key || type == 12) {
        /* the Command key does what Ctrl does elsewhere */
        lg_input_key(LG_KEY_CTRL, (mods & ((1ul << 18) | (1ul << 20))) != 0);
        lg_input_key(LG_KEY_SHIFT, (mods & (1ul << 17)) != 0);
        if (key) {
            unsigned int code = ((unsigned short (*)(id, SEL))objc_msgSend)(ev, sel_registerName("keyCode"));
            id ctx = lg__m(lg__mac.view, "inputContext");
            if (type != 10 || !lg__c.compose[0]) lg_input_key(lg__mac_key(code), type == 10);     /* while composing, keys belong to the input method */
            if (type == 10 && (mods & (1ul << 20)) && code == 12) lg__w.open = 0;      /* Command+Q */
            if (type == 10 && !(mods & ((1ul << 18) | (1ul << 20))) && ctx) {
                ((BOOL (*)(id, SEL, id))objc_msgSend)(ctx, sel_registerName("handleEvent:"), ev);     /* text arrives in insertText */
            } else if (type == 10 && !(mods & ((1ul << 18) | (1ul << 20)))) {
                id chars = lg__m(ev, "characters");
                const char *p = chars ? ((const char *(*)(id, SEL))objc_msgSend)(chars, sel_registerName("UTF8String")) : 0, *end;
                for (end = p ? p + strlen(p) : p; p && p < end;) {
                    unsigned int cp;
                    p = lg__utf8(p, end, &cp);
                    if (cp < 0xF700 || cp > 0xF8FF) lg_input_char(cp);     /* arrows and function keys arrive as private characters */
                }
            }
            return;                     /* not passed on: the system would beep at every key */
        }
    }
    lg__m1(lg__mac.app, "sendEvent:", ev);
}
static int lg__window_open(const char *title, int width, int height) {
    Class view_class, delegate_class;
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__mac, 0, sizeof lg__mac);
    memset(&lg__mac_drag, 0, sizeof lg__mac_drag);
    lg__mac_ax_open();
    lg__mac.pool = lg__m(lg__m(lg__mac_class("NSAutoreleasePool"), "alloc"), "init");
    lg__mac.app = lg__m(lg__mac_class("NSApplication"), "sharedApplication");
    if (!lg__mac.app) { lg__window_close(); return 0; }
    lg__mi(lg__mac.app, "setActivationPolicy:", 0);         /* an ordinary program with a Dock icon */
    view_class = objc_getClass("LoguiaView");
    if (!view_class) {
        view_class = objc_allocateClassPair(objc_getClass("NSView"), "LoguiaView", 0);
        class_addMethod(view_class, sel_registerName("drawRect:"), (IMP)lg__mac_draw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(view_class, sel_registerName("isFlipped"), (IMP)lg__mac_yes, LG__MAC_BOOL "@:");
        class_addMethod(view_class, sel_registerName("acceptsFirstResponder"), (IMP)lg__mac_yes, LG__MAC_BOOL "@:");
        class_addMethod(view_class, sel_registerName("insertText:replacementRange:"), (IMP)lg__mac_insert, "v@:@{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("setMarkedText:selectedRange:replacementRange:"), (IMP)lg__mac_set_marked, "v@:@{_NSRange=QQ}{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("unmarkText"), (IMP)lg__mac_unmark, "v@:");
        class_addMethod(view_class, sel_registerName("hasMarkedText"), (IMP)lg__mac_has_marked, LG__MAC_BOOL "@:");
        class_addMethod(view_class, sel_registerName("markedRange"), (IMP)lg__mac_marked_range, "{_NSRange=QQ}@:");
        class_addMethod(view_class, sel_registerName("selectedRange"), (IMP)lg__mac_selected_range, "{_NSRange=QQ}@:");
        class_addMethod(view_class, sel_registerName("validAttributesForMarkedText"), (IMP)lg__mac_no_attrs, "@@:");
        class_addMethod(view_class, sel_registerName("attributedSubstringForProposedRange:actualRange:"), (IMP)lg__mac_substring, "@@:{_NSRange=QQ}^{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("characterIndexForPoint:"), (IMP)lg__mac_char_at, "Q@:{CGPoint=dd}");
        class_addMethod(view_class, sel_registerName("firstRectForCharacterRange:actualRange:"), (IMP)lg__mac_first_rect, "{CGRect={CGPoint=dd}{CGSize=dd}}@:{_NSRange=QQ}^{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("doCommandBySelector:"), (IMP)lg__mac_command, "v@::");
        lg__mac_protocol(view_class, "NSTextInputClient");
        lg__mac_drag_methods(view_class);
        lg__mac_ax_methods(view_class);
        objc_registerClassPair(view_class);
        delegate_class = objc_allocateClassPair(objc_getClass("NSObject"), "LoguiaDelegate", 0);
        class_addMethod(delegate_class, sel_registerName("windowShouldClose:"), (IMP)lg__mac_should_close, LG__MAC_BOOL "@:@");
        objc_registerClassPair(delegate_class);
    }
    lg__mac.window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        lg__m(lg__mac_class("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0, 0, width, height), lg__fixed_size ? 7ul : 15ul /* title, close, minimise, resize */, 2ul, NO);
    if (!lg__mac.window) { lg__window_close(); return 0; }
    lg__mac.view = lg__m(lg__m((id)view_class, "alloc"), "init");
    lg__mac.delegate = lg__m(lg__m(lg__mac_class("LoguiaDelegate"), "alloc"), "init");
    lg__m1(lg__mac.window, "setTitle:", lg__mac_string(title));
    lg__m1(lg__mac.window, "setContentView:", lg__mac.view);
    lg__mv1(lg__mac.window, "setDelegate:", lg__mac.delegate);
    lg__mac_drag_register();
    lg__mi(lg__mac.window, "setAcceptsMouseMovedEvents:", 1);
    lg__mi(lg__mac.window, "setReleasedWhenClosed:", 0);
    lg__m(lg__mac.window, "center");
    lg__m1(lg__mac.window, "makeFirstResponder:", lg__mac.view);
    lg__m(lg__mac.app, "finishLaunching");
    lg__m1(lg__mac.window, "makeKeyAndOrderFront:", (id)0);
    lg__mi(lg__mac.app, "activateIgnoringOtherApps:", 1);
    lg_init();
    lg_set_clipboard(lg__mac_get_clip, lg__mac_set_clip, 0);
    lg__mac_measure();
    lg__mac.last = CFAbsoluteTimeGetCurrent();
    lg__w.open = 1;
    return 1;
}
static int lg__window_begin_frame(void) {
    double now;
    if (!lg__w.open) return 0;
    for (;;) {
        id until, ev;
        lg__m(lg__mac.pool, "drain");           /* what the system lent us during the last frame goes back */
        lg__mac.pool = lg__m(lg__m(lg__mac_class("NSAutoreleasePool"), "alloc"), "init");
        until = lg__w.idle > 0 ? lg__m(lg__mac_class("NSDate"), "distantPast")
                               : ((id (*)(id, SEL, double))objc_msgSend)(lg__mac_class("NSDate"), sel_registerName("dateWithTimeIntervalSinceNow:"), 0.25);
        ev = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(lg__mac.app, sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:"),
                                                                       ~0ul, until, NSDefaultRunLoopMode, YES);
        if (ev) {
            lg__mac_event(ev);
            /* take whatever else is waiting, without sleeping */
            while ((ev = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(lg__mac.app, sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:"),
                                                                                   ~0ul, lg__m(lg__mac_class("NSDate"), "distantPast"), NSDefaultRunLoopMode, YES)) != 0)
                lg__mac_event(ev);
        } else if (lg__w.idle <= 0) lg__w.idle = 1;     /* nothing happened: one frame, so the caret blinks */
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
    }
    lg__mac_measure();
    lg__mac_ax_prepare();
    lg__mac_drag_before_frame();
    now = CFAbsoluteTimeGetCurrent();
    lg__w_begin((float)(now - lg__mac.last));
    lg__mac.last = now;
    return 1;
}
static void lg__window_end_frame(unsigned int background_rgba) {
    lg__w_draw(background_rgba, 0);
    lg__mac_ax_frame();
    lg__mv(lg__mac.view, "display");
    lg__mac_drag_start();
}
static void lg__window_close(void) {
    lg__w.open = 0;
    lg__mac_drag.active = 0;
    lg__mac_drag_mouse_down(NULL);
    lg__mac_ax_close();
    lg__mv(lg__mac.view, "unregisterDraggedTypes");
    lg__mv1(lg__mac.window, "setDelegate:", NULL);
    lg__mv(lg__mac.window, "close");
    lg__mv(lg__mac.window, "release");
    lg__mv(lg__mac.view, "release");
    lg__mv(lg__mac.delegate, "release");
    lg__mv(lg__mac.pool, "drain");
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__mac, 0, sizeof lg__mac);
    lg_shutdown();
}
#else
/* -------- src/window/unix.c */
#include <poll.h>
#include <time.h>

static void lg__w_keep(const char *text, size_t n) {
    char *copy = (char *)LOGUIA_MALLOC(n + 1);
    if (!copy) return;                  /* keep what was there */
    memcpy(copy, text, n);
    copy[n] = 0;
    LOGUIA_FREE(lg__w.clip);            /* after the copy: text may be the old clip itself */
    lg__w.clip = copy;
}
#ifdef LOGUIA_WAYLAND
/* -------- src/window/wayland.c */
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
}
static void lg__wl_device_offer(void *d, struct wl_data_device *dev, struct wl_data_offer *o) {
    (void)d; (void)dev;
    lg__wl.fresh = o; lg__wl.fresh_text = 0;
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
static const char *lg__wl_get_clip(void *user) {
    char *text = 0;
    size_t n = 0, cap = 0;
    int fds[2];
    (void)user;
    if (lg__wl.source) return lg__w.clip ? lg__w.clip : "";        /* it is our own text */
    if (!lg__wl.offer || !lg__wl.offer_text || pipe(fds) != 0) return "";
    wl_data_offer_receive(lg__wl.offer, lg__wl.offer_text == 1 ? "text/plain;charset=utf-8" : "text/plain", fds[1]);
    close(fds[1]);
    wl_display_flush(lg__wl.display);
    for (;;) {                  /* the other program writes into the pipe; half a second of silence is the end */
        struct pollfd fd;
        ssize_t got;
        fd.fd = fds[0]; fd.events = POLLIN;
        if (poll(&fd, 1, 500) <= 0) break;
        if (n + 4096 > cap) {
            char *more = (char *)LOGUIA_REALLOC(text, cap * 2 + 8192);
            if (!more) break;
            text = more; cap = cap * 2 + 8192;
        }
        got = read(fds[0], text + n, 4096);
        if (got <= 0) break;
        n += (size_t)got;
    }
    close(fds[0]);
    lg__w_keep(text ? text : "", n);
    LOGUIA_FREE(text);
    return lg__w.clip ? lg__w.clip : "";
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
#endif
#ifndef LOGUIA_NO_X11
/* -------- src/window/x11.c */
/* ---------------------------------------------------------------- X11 (Linux, BSD; under Wayland through XWayland) */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <locale.h>
#include <stdlib.h>
#include <wchar.h>

static struct {
    Display *dpy;
    Window win;
    GC gc;
    XImage *img;
    XIM im;
    XIC ic;
    XIMCallback pe_cb[4];           /* the input method tells what it is composing (start, done, draw, caret) */
    unsigned int pe[256];
    int pe_len, pe_caret;
    XPoint spot;
    Atom wm_delete, clipboard, utf8, targets, prop;
    int bgr;
    int focused, moved;             /* for screen readers: has the keyboard; moved or focus changed since they were told */
    struct timespec last;
    struct {                        /* drag and drop, XDND (version 5) */
        Atom aware, enter, position, status, leave, drop, finished, selection, type_list, copy, move, got;
        /* a drag from another program over us */
        Window from;
        int status_due;             /* it asked whether it can be let go here: answered after the next frame */
        Atom atoms[LOGUIA_DRAG_TYPES];      /* what each type we told Loguia about is called in X */
        int natoms;
        /* a drag from us over other programs */
        int out, to_version, accepted, finishing;
        Window to;
        Atom action;
        Time time;
    } dnd;
} lg__x;

/* Xlib ends the program on any error by default. The ones that can happen here are harmless:
   another program asked for the clipboard and left, or the window was destroyed from outside. */
static int lg__x_error(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }

static int lg__x_key(KeySym k) {
    switch (k) {
    case XK_Left: return LG_KEY_LEFT;           case XK_Right: return LG_KEY_RIGHT;
    case XK_Up: return LG_KEY_UP;               case XK_Down: return LG_KEY_DOWN;
    case XK_Home: return LG_KEY_HOME;           case XK_End: return LG_KEY_END;
    case XK_BackSpace: return LG_KEY_BACKSPACE; case XK_Delete: return LG_KEY_DELETE;
    case XK_Return: case XK_KP_Enter: return LG_KEY_ENTER;
    case XK_Tab: case XK_ISO_Left_Tab: return LG_KEY_TAB;
    case XK_Escape: return LG_KEY_ESCAPE;       case XK_space: return LG_KEY_SPACE;
    case XK_Prior: return LG_KEY_PAGE_UP;       case XK_Next: return LG_KEY_PAGE_DOWN;
    case XK_Control_L: case XK_Control_R: return LG_KEY_CTRL;
    case XK_Shift_L: case XK_Shift_R: return LG_KEY_SHIFT;
    case XK_a: return LG_KEY_A;                 case XK_c: return LG_KEY_C;
    case XK_v: return LG_KEY_V;                 case XK_x: return LG_KEY_X;
    case XK_z: return LG_KEY_Z;                 case XK_y: return LG_KEY_Y;
    }
    return LG_KEY_NONE;
}
/* the word being composed, as the input method describes it piece by piece */
static void lg__x_compose(void) {
    char out[256 * 4 + 1];
    int n = 0, i, caret = -1;
    for (i = 0; i < lg__x.pe_len && n < (int)sizeof out - 5; i++) {
        if (i == lg__x.pe_caret) caret = n;
        n += lg__utf8_put(lg__x.pe[i], out + n);
    }
    out[n] = 0;
    lg_input_compose(out, caret);
    lg__w.idle = 3;
}
static int lg__x_pe_start(XIC ic, XPointer user, XPointer data) { (void)ic; (void)user; (void)data; lg__x.pe_len = lg__x.pe_caret = 0; return -1; }
static void lg__x_pe_done(XIC ic, XPointer user, XPointer data) { (void)ic; (void)user; (void)data; lg__x.pe_len = lg__x.pe_caret = 0; lg__x_compose(); }
static void lg__x_pe_draw(XIC ic, XPointer user, XPointer data) {
    XIMPreeditDrawCallbackStruct *d = (XIMPreeditDrawCallbackStruct *)data;
    unsigned int add[256];
    int n = 0, first = d->chg_first, len = d->chg_length, i, keep;
    (void)ic; (void)user;
    if (d->text && d->text->encoding_is_wchar && d->text->string.wide_char)
        for (i = 0; i < d->text->length && n < 256; i++) add[n++] = (unsigned int)d->text->string.wide_char[i];
    else if (d->text && !d->text->encoding_is_wchar && d->text->string.multi_byte) {
        wchar_t wide[256];
        int k = (int)mbstowcs(wide, d->text->string.multi_byte, 256);
        for (i = 0; i < k && n < 256; i++) add[n++] = (unsigned int)wide[i];
    }
    if (first < 0) first = 0;
    if (first > lg__x.pe_len) first = lg__x.pe_len;
    if (len < 0) len = 0;
    if (len > lg__x.pe_len - first) len = lg__x.pe_len - first;
    keep = lg__x.pe_len - first - len;
    if (first + n + keep > 256) n = 256 - first - keep;
    memmove(lg__x.pe + first + n, lg__x.pe + first + len, (size_t)keep * sizeof *lg__x.pe);
    memcpy(lg__x.pe + first, add, (size_t)n * sizeof *add);
    lg__x.pe_len = first + n + keep;
    lg__x.pe_caret = d->caret < 0 ? 0 : d->caret > lg__x.pe_len ? lg__x.pe_len : d->caret;
    lg__x_compose();
}
static void lg__x_pe_caret(XIC ic, XPointer user, XPointer data) {
    XIMPreeditCaretCallbackStruct *c = (XIMPreeditCaretCallbackStruct *)data;
    int at = lg__x.pe_caret;
    (void)ic; (void)user;
    switch (c->direction) {
    case XIMForwardChar: at++; break;
    case XIMBackwardChar: at--; break;
    case XIMLineStart: at = 0; break;
    case XIMLineEnd: at = lg__x.pe_len; break;
    case XIMAbsolutePosition: at = c->position; break;
    default: break;
    }
    lg__x.pe_caret = c->position = at < 0 ? 0 : at > lg__x.pe_len ? lg__x.pe_len : at;
    lg__x_compose();
}
/* the input method's list of candidates goes where the caret is */
static void lg__x_ime(void) {
    float x, y, w, h;
    XPoint at;
    XVaNestedList list;
    if (!lg__x.ic || !lg_ime_rect(&x, &y, &w, &h)) return;
    at.x = (short)(x * lg__w.scale); at.y = (short)((y + h) * lg__w.scale);
    if (at.x == lg__x.spot.x && at.y == lg__x.spot.y) return;
    lg__x.spot = at;
    list = XVaCreateNestedList(0, XNSpotLocation, &at, (char *)0);
    XSetICValues(lg__x.ic, XNPreeditAttributes, list, (char *)0);
    XFree(list);
}
static void lg__x_resize(int w, int h) {
    if (lg__x.img) { lg__x.img->data = 0; XDestroyImage(lg__x.img); }       /* the pixels are ours, not Xlib's */
    lg__w_size(w, h);
    lg__x.img = XCreateImage(lg__x.dpy, DefaultVisual(lg__x.dpy, DefaultScreen(lg__x.dpy)),
                             (unsigned int)DefaultDepth(lg__x.dpy, DefaultScreen(lg__x.dpy)), ZPixmap, 0, (char *)lg__w.px,
                             (unsigned int)lg__w.w, (unsigned int)lg__w.h, 32, 0);
    lg__x.img->byte_order = LSBFirst;
}
/* another program asks for the text we copied */
static void lg__x_give(XSelectionRequestEvent *q) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xselection.type = SelectionNotify;
    ev.xselection.requestor = q->requestor; ev.xselection.selection = q->selection;
    ev.xselection.target = q->target; ev.xselection.time = q->time;
    ev.xselection.property = q->property ? q->property : q->target;
    if (q->target == lg__x.targets) {
        Atom list[3];
        list[0] = lg__x.targets; list[1] = lg__x.utf8; list[2] = XA_STRING;
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, XA_ATOM, 32, PropModeReplace, (unsigned char *)list, 3);
    } else if ((q->target == lg__x.utf8 || q->target == XA_STRING) && lg__w.clip) {
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, q->target, 8, PropModeReplace,
                        (unsigned char *)lg__w.clip, (int)strlen(lg__w.clip));
    } else ev.xselection.property = None;
    XSendEvent(lg__x.dpy, q->requestor, False, 0, &ev);
}

/* ---- drag and drop (XDND): https://freedesktop.org/wiki/Specifications/XDND */
static void lg__x_dnd_send(Window to, Atom what, long l1, long l2, long l3, long l4) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage;
    ev.xclient.window = to;
    ev.xclient.message_type = what;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = (long)lg__x.win;
    ev.xclient.data.l[1] = l1; ev.xclient.data.l[2] = l2; ev.xclient.data.l[3] = l3; ev.xclient.data.l[4] = l4;
    XSendEvent(lg__x.dpy, to, False, NoEventMask, &ev);
}
static int lg__x_is_text(const char *name) {        /* what other programs call plain UTF-8 text */
    return !strcmp(name, "UTF8_STRING") || !strcmp(name, "text/plain;charset=utf-8") || !strcmp(name, "text/plain;charset=UTF-8");
}
/* XDND names the drop's actions with atoms */
static int lg__x_action(Atom a) { return a == lg__x.dnd.move ? LG_DROP_MOVE : a ? LG_DROP_COPY : 0; }

/* in: another program's drag came in. Its types go to Loguia under the names Loguia's programs use. */
static void lg__x_dnd_enter(XClientMessageEvent *m) {
    Atom list[64], *types = list, type;
    unsigned char *data = 0;
    unsigned long n = 0, left, i;
    int format, k, text = -1;
    const char *names[LOGUIA_DRAG_TYPES];
    char *owned[LOGUIA_DRAG_TYPES];
    lg__x.dnd.from = (Window)m->data.l[0];
    lg__x.dnd.natoms = 0;
    if (m->data.l[1] & 1) {             /* more than three: they are in a list on its window */
        if (XGetWindowProperty(lg__x.dpy, lg__x.dnd.from, lg__x.dnd.type_list, 0, 64, False, XA_ATOM, &type, &format, &n, &left, &data) == Success && data)
            types = (Atom *)data;
        else n = 0;
    } else for (i = 0; i < 3; i++) if (m->data.l[2 + i]) list[n++] = (Atom)m->data.l[2 + i];
    for (i = 0; i < n && lg__x.dnd.natoms < LOGUIA_DRAG_TYPES; i++) {
        char *name = XGetAtomName(lg__x.dpy, types[i]);
        if (!name) continue;
        k = lg__x.dnd.natoms;
        if (lg__x_is_text(name) || !strcmp(name, "text/plain") || !strcmp(name, "STRING")) {
            if (text >= 0) {            /* one text/plain is enough: the UTF-8 one is the best */
                if (lg__x_is_text(name)) lg__x.dnd.atoms[text] = types[i];
                XFree(name);
                continue;
            }
            text = k;
            owned[k] = 0;
            names[k] = "text/plain";
            XFree(name);
        } else names[k] = owned[k] = name;
        lg__x.dnd.atoms[k] = types[i];
        lg__x.dnd.natoms++;
    }
    lg_input_drag_enter(names, lg__x.dnd.natoms);
    for (k = 0; k < lg__x.dnd.natoms; k++) if (owned[k]) XFree(owned[k]);
    if (data) XFree(data);
}
static Atom lg__x_dnd_atom_of(const char *name) {
    int k;
    for (k = 0; k < lg__x.dnd.natoms; k++) {
        char *n = XGetAtomName(lg__x.dpy, lg__x.dnd.atoms[k]);
        int same = n && (!strcmp(n, name) || (!strcmp(name, "text/plain") && (lg__x_is_text(n) || !strcmp(n, "STRING"))));
        if (n) XFree(n);
        if (same) return lg__x.dnd.atoms[k];
    }
    return None;
}
static void lg__x_dnd_position(XClientMessageEvent *m) {
    int x = 0, y = 0;
    Window child;
    if ((Window)m->data.l[0] != lg__x.dnd.from) return;
    XTranslateCoordinates(lg__x.dpy, DefaultRootWindow(lg__x.dpy), lg__x.win, (int)((unsigned long)m->data.l[2] >> 16), (int)(m->data.l[2] & 0xFFFF), &x, &y, &child);
    lg_input_mouse_pos((float)x / lg__w.scale, (float)y / lg__w.scale);
    lg__x.dnd.status_due = 1;
    lg__w.idle = 1;
}
/* after a frame: can it be let go where the pointer is? */
static void lg__x_dnd_answer(void) {
    int action = 0;
    const char *want;
    if (!lg__x.dnd.from || !lg__x.dnd.status_due) return;
    want = lg_drop_wanted(&action);
    lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.status, want ? 3 : 2, 0, 0, (long)(!want ? None : action == LG_DROP_MOVE ? lg__x.dnd.move : lg__x.dnd.copy));
    lg__x.dnd.status_due = 0;
}
static void lg__x_dnd_drop(XClientMessageEvent *m) {
    const char *want = lg_drop_wanted(0);
    Atom a = want ? lg__x_dnd_atom_of(want) : None;
    if ((Window)m->data.l[0] != lg__x.dnd.from) return;
    if (a == None) {                    /* let go where nothing takes it */
        lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.finished, 0, None, 0, 0);
        lg__x.dnd.from = 0;
        lg_input_drag_leave();
        return;
    }
    XConvertSelection(lg__x.dpy, lg__x.dnd.selection, a, lg__x.dnd.got, lg__x.win, (Time)m->data.l[2]);
}
/* the dropped data arrived */
static void lg__x_dnd_got(XSelectionEvent *e) {
    Atom type;
    int format, action = 0;
    unsigned long n = 0, left;
    unsigned char *data = 0;
    const char *want = lg_drop_wanted(&action);
    if (e->property != None &&
        XGetWindowProperty(lg__x.dpy, lg__x.win, lg__x.dnd.got, 0, 1 << 22, True, AnyPropertyType, &type, &format, &n, &left, &data) == Success && data && want)
        lg_input_drop(want, data, (int)(n * (unsigned long)(format / 8)));
    else lg_input_drag_leave();
    if (data) XFree(data);
    if (lg__x.dnd.from)
        lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.finished, want && e->property != None ? 1 : 0,
                       (long)(want && e->property != None ? (action == LG_DROP_MOVE ? lg__x.dnd.move : lg__x.dnd.copy) : None), 0, 0);
    lg__x.dnd.from = 0;
}

/* out: the window under the pointer that speaks XDND, and its version (0: none) */
static Window lg__x_dnd_target(int rx, int ry, int *version) {
    Window root = DefaultRootWindow(lg__x.dpy), w = root, child = None;
    int x, y, depth;
    *version = 0;
    for (depth = 0; depth < 16; depth++) {
        Atom type;
        int format;
        unsigned long n, left;
        unsigned char *data = 0;
        if (!XTranslateCoordinates(lg__x.dpy, root, w, rx, ry, &x, &y, &child) || child == None) return None;
        w = child;
        if (XGetWindowProperty(lg__x.dpy, w, lg__x.dnd.aware, 0, 1, False, XA_ATOM, &type, &format, &n, &left, &data) == Success && data) {
            if (n) *version = (int)*(Atom *)data;
            XFree(data);
            if (*version) return w;
        } else if (data) XFree(data);
    }
    return None;
}
/* the types a drag from here offers, as X names them (text also under the names others look for) */
static int lg__x_dnd_offer(Atom *atoms, int max) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, k = 0;
    for (i = 0; i < n && k < max; i++) {
        if (!strcmp(types[i], "text/plain") && k + 4 <= max) {
            atoms[k++] = lg__x.utf8;
            atoms[k++] = XInternAtom(lg__x.dpy, "text/plain;charset=utf-8", False);
            atoms[k++] = XInternAtom(lg__x.dpy, "text/plain", False);
            atoms[k++] = XA_STRING;
        } else atoms[k++] = XInternAtom(lg__x.dpy, types[i], False);
    }
    return k;
}
static void lg__x_dnd_motion(int rx, int ry, Time time) {
    int version = 0, inside;
    Window to;
    if (lg_drag_types(0, 0) == 0) return;
    inside = rx >= 0;
    if (inside) {                       /* over our own window? */
        int x, y;
        Window child;
        XTranslateCoordinates(lg__x.dpy, DefaultRootWindow(lg__x.dpy), lg__x.win, rx, ry, &x, &y, &child);
        inside = x >= 0 && y >= 0 && x < lg__w.w && y < lg__w.h;
    }
    if (!lg__x.dnd.out) {
        if (inside) return;
        lg__x.dnd.out = 1;              /* it left: other programs may take it now */
        lg__x.dnd.to = None;
        lg_drag_outside();
        XSetSelectionOwner(lg__x.dpy, lg__x.dnd.selection, lg__x.win, time);
        {
            Atom atoms[LOGUIA_DRAG_TYPES + 3];
            int n = lg__x_dnd_offer(atoms, LOGUIA_DRAG_TYPES + 3);
            XChangeProperty(lg__x.dpy, lg__x.win, lg__x.dnd.type_list, XA_ATOM, 32, PropModeReplace, (unsigned char *)atoms, n);
        }
    }
    to = inside ? None : lg__x_dnd_target(rx, ry, &version);
    if (to == lg__x.win) to = None;
    if (to != lg__x.dnd.to) {
        if (lg__x.dnd.to) lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.leave, 0, 0, 0, 0);
        lg__x.dnd.to = to;
        lg__x.dnd.accepted = 0;
        lg__x.dnd.action = None;
        if (to) {
            Atom atoms[LOGUIA_DRAG_TYPES + 3];
            int n = lg__x_dnd_offer(atoms, LOGUIA_DRAG_TYPES + 3);
            lg__x.dnd.to_version = version < 5 ? version : 5;
            lg__x_dnd_send(to, lg__x.dnd.enter, ((long)lg__x.dnd.to_version << 24) | (n > 3 ? 1 : 0),
                           n > 0 ? (long)atoms[0] : 0, n > 1 ? (long)atoms[1] : 0, n > 2 ? (long)atoms[2] : 0);
        }
    }
    if (inside) {                       /* back over us: our own targets have it again */
        lg__x.dnd.out = 0;
        lg_drag_returned();
        return;
    }
    if (to) lg__x_dnd_send(to, lg__x.dnd.position, 0, ((long)rx << 16) | (ry & 0xFFFF), (long)time,
                           (long)(lg_drag_allows_move() ? lg__x.dnd.move : lg__x.dnd.copy));
    lg__x.dnd.time = time;
}
static void lg__x_dnd_release(Time time) {
    if (!lg__x.dnd.out) return;
    if (lg__x.dnd.to && lg__x.dnd.accepted) {
        lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.drop, 0, (long)time, 0, 0);
        lg__x.dnd.finishing = 1;        /* it asks for the data, then says it is finished */
    } else {
        if (lg__x.dnd.to) lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.leave, 0, 0, 0, 0);
        lg_drag_outside_done(0);
        lg__x.dnd.to = None;
    }
    lg__x.dnd.out = 0;
}
/* another program asks for what we drag */
static void lg__x_dnd_give(XSelectionRequestEvent *q) {
    XEvent ev;
    char *name = XGetAtomName(lg__x.dpy, q->target);
    const void *data = 0;
    int size = 0;
    memset(&ev, 0, sizeof ev);
    ev.xselection.type = SelectionNotify;
    ev.xselection.requestor = q->requestor; ev.xselection.selection = q->selection;
    ev.xselection.target = q->target; ev.xselection.time = q->time;
    ev.xselection.property = q->property ? q->property : q->target;
    if (q->target == lg__x.targets) {
        Atom atoms[LOGUIA_DRAG_TYPES + 4];
        int n = lg__x_dnd_offer(atoms + 1, LOGUIA_DRAG_TYPES + 3);
        atoms[0] = lg__x.targets;
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, XA_ATOM, 32, PropModeReplace, (unsigned char *)atoms, n + 1);
    } else {
        if (name) data = lg_drag_data(name, &size);
        if (!data && name && (lg__x_is_text(name) || !strcmp(name, "STRING"))) data = lg_drag_data("text/plain", &size);
        if (data) XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, q->target, 8, PropModeReplace, (const unsigned char *)data, size);
        else ev.xselection.property = None;
    }
    if (name) XFree(name);
    XSendEvent(lg__x.dpy, q->requestor, False, 0, &ev);
}
static int lg__x_dnd_message(XClientMessageEvent *m) {
    Atom t = m->message_type;
    if (t != lg__x.dnd.enter && t != lg__x.dnd.position && t != lg__x.dnd.leave && t != lg__x.dnd.drop && t != lg__x.dnd.status && t != lg__x.dnd.finished) return 0;
    if (m->message_type == lg__x.dnd.enter) lg__x_dnd_enter(m);
    else if (m->message_type == lg__x.dnd.position) lg__x_dnd_position(m);
    else if (m->message_type == lg__x.dnd.leave) { if ((Window)m->data.l[0] == lg__x.dnd.from) { lg__x.dnd.from = 0; lg_input_drag_leave(); } }
    else if (m->message_type == lg__x.dnd.drop) lg__x_dnd_drop(m);
    else if (m->message_type == lg__x.dnd.status) {
        if ((Window)m->data.l[0] == lg__x.dnd.to) { lg__x.dnd.accepted = (int)(m->data.l[1] & 1); lg__x.dnd.action = (Atom)m->data.l[4]; }
    } else if (m->message_type == lg__x.dnd.finished) {
        if ((Window)m->data.l[0] == lg__x.dnd.to && lg__x.dnd.finishing) {
            int ok = lg__x.dnd.to_version < 5 || (m->data.l[1] & 1);
            Atom a = lg__x.dnd.to_version >= 5 ? (Atom)m->data.l[2] : lg__x.dnd.action;
            lg_drag_outside_done(ok ? (lg__x_action(a) ? lg__x_action(a) : LG_DROP_COPY) : 0);
            lg__x.dnd.to = None;
            lg__x.dnd.finishing = 0;
        }
    }
    return 1;
}
static void lg__x_event(XEvent *ev) {
    lg__w.idle = 3;
    switch (ev->type) {
    case ClientMessage:
        if (!lg__x_dnd_message(&ev->xclient) && (Atom)ev->xclient.data.l[0] == lg__x.wm_delete) lg__w.open = 0;
        break;
    case ConfigureNotify:
        lg__x.moved = 1;
        if (ev->xconfigure.width != lg__w.w || ev->xconfigure.height != lg__w.h) lg__x_resize(ev->xconfigure.width, ev->xconfigure.height);
        break;
    case MotionNotify:
        lg_input_mouse_pos((float)ev->xmotion.x / lg__w.scale, (float)ev->xmotion.y / lg__w.scale);
        if (ev->xmotion.state & Button1Mask) lg__x_dnd_motion(ev->xmotion.x_root, ev->xmotion.y_root, ev->xmotion.time);
        break;
    case ButtonPress: case ButtonRelease: {
        int b = (int)ev->xbutton.button, down = ev->type == ButtonPress;
        lg_input_mouse_pos((float)ev->xbutton.x / lg__w.scale, (float)ev->xbutton.y / lg__w.scale);
        if (b == 4 || b == 5) { if (down) lg_input_scroll(0, b == 4 ? 1.0f : -1.0f); }      /* the wheel is buttons 4 and 5 */
        else if (b >= 1 && b <= 3) lg_input_mouse_button(b == 1 ? 0 : b == 3 ? 1 : 2, down);
        if (b == 1 && !down) lg__x_dnd_release(ev->xbutton.time);
        break;
    }
    case KeyPress: {
        char text[64];
        const char *p = text, *end;
        int n;
        KeySym sym = 0;
        Status status;
        lg_input_key(lg__x_key(XLookupKeysym(&ev->xkey, 0)), 1);
        if (lg__x.ic) n = Xutf8LookupString(lg__x.ic, &ev->xkey, text, (int)sizeof text - 1, &sym, &status);
        else n = XLookupString(&ev->xkey, text, (int)sizeof text - 1, &sym, 0);
        if (n < 0 || n >= (int)sizeof text) n = 0;
        for (end = text + n; p < end;) { unsigned int cp; p = lg__utf8(p, end, &cp); lg_input_char(cp); }
        break;
    }
    case KeyRelease: lg_input_key(lg__x_key(XLookupKeysym(&ev->xkey, 0)), 0); break;
    case MappingNotify: XRefreshKeyboardMapping(&ev->xmapping); break;      /* the keyboard layout changed */
    case DestroyNotify: lg__w.open = 0; break;
    case FocusIn: if (lg__x.ic) XSetICFocus(lg__x.ic); lg__x.focused = lg__x.moved = 1; break;
    case FocusOut:
        lg__x.focused = 0; lg__x.moved = 1;
        lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0);
        if (lg__x.ic) XUnsetICFocus(lg__x.ic);
        break;
    case SelectionRequest:
        if (ev->xselectionrequest.selection == lg__x.dnd.selection) lg__x_dnd_give(&ev->xselectionrequest);
        else lg__x_give(&ev->xselectionrequest);
        break;
    case SelectionNotify: if (ev->xselection.property == lg__x.dnd.got || (ev->xselection.selection == lg__x.dnd.selection)) lg__x_dnd_got(&ev->xselection); break;
    }
}
static void lg__x_set_clip(void *user, const char *text) {
    (void)user;
    lg__w_keep(text, strlen(text));
    XSetSelectionOwner(lg__x.dpy, lg__x.clipboard, lg__x.win, CurrentTime);
}
static const char *lg__x_get_clip(void *user) {
    XEvent ev;
    int tries;
    (void)user;
    if (XGetSelectionOwner(lg__x.dpy, lg__x.clipboard) == lg__x.win) return lg__w.clip ? lg__w.clip : "";
    XConvertSelection(lg__x.dpy, lg__x.clipboard, lg__x.utf8, lg__x.prop, lg__x.win, CurrentTime);
    XFlush(lg__x.dpy);
    for (tries = 0; tries < 50; tries++) {          /* the other program answers within half a second, or we give up */
        struct pollfd fd;
        if (XCheckTypedWindowEvent(lg__x.dpy, lg__x.win, SelectionNotify, &ev)) {
            Atom type;
            int format;
            unsigned long n, left;
            unsigned char *data = 0;
            if (ev.xselection.property == None) return "";
            if (XGetWindowProperty(lg__x.dpy, lg__x.win, lg__x.prop, 0, 1 << 20, True, AnyPropertyType, &type, &format, &n, &left, &data) != Success || !data) return "";
            if (format == 8) lg__w_keep((const char *)data, n); else lg__w_keep("", 0);
            XFree(data);
            return lg__w.clip ? lg__w.clip : "";
        }
        fd.fd = ConnectionNumber(lg__x.dpy); fd.events = POLLIN;
        poll(&fd, 1, 10);
    }
    return "";
}
static int lg__x_open(const char *title, int width, int height) {
    Display *d;
    Visual *vis;
    const char *res, *dpi;
    int screen;
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__x, 0, sizeof lg__x);
    { const char *loc = setlocale(LC_CTYPE, 0); if (!loc || strcmp(loc, "C") == 0) setlocale(LC_CTYPE, ""); }     /* typed text in the user's language */
    d = lg__x.dpy = XOpenDisplay(0);
    if (!d) return 0;
    XSetErrorHandler(lg__x_error);
    screen = DefaultScreen(d);
    vis = DefaultVisual(d, screen);
    if (DefaultDepth(d, screen) < 24 || (vis->red_mask != 0xFF0000 && vis->red_mask != 0xFF)) { XCloseDisplay(d); return 0; }
    lg__x.bgr = vis->red_mask == 0xFF0000;
    lg__w.scale = 1;
    res = XResourceManagerString(d);            /* "Xft.dpi: 144" is how desktops announce a scaled screen */
    dpi = res ? strstr(res, "Xft.dpi:") : 0;
    if (dpi) {
        float v = 0;
        for (dpi += 8; *dpi == ' ' || *dpi == '\t'; dpi++) {}
        for (; *dpi >= '0' && *dpi <= '9'; dpi++) v = v * 10 + (float)(*dpi - '0');
        if (v >= 96 && v <= 960) lg__w.scale = v / 96;
    }
    lg__x.win = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, (unsigned int)((float)width * lg__w.scale),
                                    (unsigned int)((float)height * lg__w.scale), 0, 0, 0);
    XSelectInput(d, lg__x.win, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                 ButtonReleaseMask | PointerMotionMask | FocusChangeMask);
    lg__x.wm_delete = XInternAtom(d, "WM_DELETE_WINDOW", False);
    lg__x.clipboard = XInternAtom(d, "CLIPBOARD", False);
    lg__x.utf8 = XInternAtom(d, "UTF8_STRING", False);
    lg__x.targets = XInternAtom(d, "TARGETS", False);
    lg__x.prop = XInternAtom(d, "LOGUIA_PASTE", False);
    {
        static const char *const names[12] = { "XdndAware", "XdndEnter", "XdndPosition", "XdndStatus", "XdndLeave", "XdndDrop",
            "XdndFinished", "XdndSelection", "XdndTypeList", "XdndActionCopy", "XdndActionMove", "LOGUIA_DROP" };
        Atom *a = &lg__x.dnd.aware, version = 5;
        int i;
        for (i = 0; i < 12; i++) a[i] = XInternAtom(d, names[i], False);
        XChangeProperty(d, lg__x.win, lg__x.dnd.aware, XA_ATOM, 32, PropModeReplace, (unsigned char *)&version, 1);    /* things can be dropped here */
    }
    XSetWMProtocols(d, lg__x.win, &lg__x.wm_delete, 1);
    XStoreName(d, lg__x.win, title);
    if (lg__fixed_size) {               /* the same smallest and largest size: window managers then offer no resizing */
        XSizeHints hints;
        memset(&hints, 0, sizeof hints);
        hints.flags = PMinSize | PMaxSize;
        hints.min_width = hints.max_width = (int)((float)width * lg__w.scale);
        hints.min_height = hints.max_height = (int)((float)height * lg__w.scale);
        XSetWMNormalHints(d, lg__x.win, &hints);
    }
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_NAME", False), lg__x.utf8, 8, PropModeReplace, (const unsigned char *)title, (int)strlen(title));
    lg__x.gc = XCreateGC(d, lg__x.win, 0, 0);
    XSetLocaleModifiers("");
    lg__x.im = XOpenIM(d, 0, 0, 0);
    if (lg__x.im) {
        /* Input methods (Chinese, Japanese, Korean...): best when they tell us what they are composing,
           so Loguia shows it at the caret; otherwise they show it in a little window of their own. */
        XIMStyles *styles = 0;
        int told = 0, i;
        long mask = 0;
        if (XGetIMValues(lg__x.im, XNQueryInputStyle, &styles, (char *)0) == 0 && styles) {
            for (i = 0; i < styles->count_styles; i++) if (styles->supported_styles[i] == (XIMPreeditCallbacks | XIMStatusNothing)) told = 1;
            XFree(styles);
        }
        if (told) {
            XVaNestedList pe;
            lg__x.pe_cb[0].callback = (XIMProc)(void (*)(void))lg__x_pe_start;
            lg__x.pe_cb[1].callback = (XIMProc)(void (*)(void))lg__x_pe_done;      /* they get the XIC, whatever XIMProc says */
            lg__x.pe_cb[2].callback = (XIMProc)(void (*)(void))lg__x_pe_draw;
            lg__x.pe_cb[3].callback = (XIMProc)(void (*)(void))lg__x_pe_caret;
            pe = XVaCreateNestedList(0, XNPreeditStartCallback, &lg__x.pe_cb[0], XNPreeditDoneCallback, &lg__x.pe_cb[1],
                                     XNPreeditDrawCallback, &lg__x.pe_cb[2], XNPreeditCaretCallback, &lg__x.pe_cb[3], (char *)0);
            lg__x.ic = XCreateIC(lg__x.im, XNInputStyle, XIMPreeditCallbacks | XIMStatusNothing, XNClientWindow, lg__x.win,
                                 XNFocusWindow, lg__x.win, XNPreeditAttributes, pe, (char *)0);
            XFree(pe);
        }
        if (!lg__x.ic) lg__x.ic = XCreateIC(lg__x.im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, lg__x.win, XNFocusWindow, lg__x.win, (char *)0);
        if (lg__x.ic) {             /* the input method may want to see more events than the window asked for */
            XGetICValues(lg__x.ic, XNFilterEvents, &mask, (char *)0);
            XSelectInput(d, lg__x.win, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                         ButtonReleaseMask | PointerMotionMask | FocusChangeMask | mask);
            XSetICFocus(lg__x.ic);
        }
    }
    lg_init();
    lg_set_clipboard(lg__x_get_clip, lg__x_set_clip, 0);
    lg__x_resize((int)((float)width * lg__w.scale), (int)((float)height * lg__w.scale));
    XMapWindow(d, lg__x.win);
    clock_gettime(CLOCK_MONOTONIC, &lg__x.last);
    lg__w.open = 1;
#ifdef LOGUIA_ATSPI
    lg_atspi_open(title, title);
    lg__x.moved = 1;
#endif
    return 1;
}
static int lg__x_begin_frame(void) {
    struct timespec now;
    XEvent ev;
    if (!lg__w.open) return 0;
    for (;;) {
        struct pollfd fd[2];
        int nfd = 1;
        while (XPending(lg__x.dpy)) {
            XNextEvent(lg__x.dpy, &ev);
            if (!XFilterEvent(&ev, None)) lg__x_event(&ev);
        }
        if (!lg__w.open) return 0;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_read() && lg__w.idle < 1) lg__w.idle = 1;     /* a screen reader asked for something: a frame does it */
        if (lg__x.moved) {
            int x = 0, y = 0;
            Window child;
            XTranslateCoordinates(lg__x.dpy, lg__x.win, DefaultRootWindow(lg__x.dpy), 0, 0, &x, &y, &child);
            lg_atspi_window((float)x, (float)y, lg__w.scale, lg__x.focused);
            lg__x.moved = 0;
        }
#endif
        if (lg__w.idle > 0) break;
        fd[0].fd = ConnectionNumber(lg__x.dpy); fd[0].events = POLLIN; fd[0].revents = 0;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_fd() >= 0) { fd[1].fd = lg_atspi_fd(); fd[1].events = POLLIN; fd[1].revents = 0; nfd = 2; }
#endif
        if (poll(fd, (nfds_t)nfd, 250) == 0) lg__w.idle = 1;        /* nothing happened: one frame, so the caret blinks */
    }
    clock_gettime(CLOCK_MONOTONIC, &now);
    lg__w_begin((float)(now.tv_sec - lg__x.last.tv_sec) + (float)(now.tv_nsec - lg__x.last.tv_nsec) / 1e9f);
    lg__x.last = now;
    return 1;
}
static void lg__x_end_frame(unsigned int background_rgba) {
    lg__w_draw(background_rgba, lg__x.bgr);
    lg__x_dnd_answer();
    XPutImage(lg__x.dpy, lg__x.win, lg__x.gc, lg__x.img, 0, 0, 0, 0, (unsigned int)lg__w.w, (unsigned int)lg__w.h);
    lg__x_ime();
    XFlush(lg__x.dpy);
}
static void lg__x_close(void) {
    if (lg__x.dpy) {
        if (lg__x.img) { lg__x.img->data = 0; XDestroyImage(lg__x.img); }
        if (lg__x.ic) XDestroyIC(lg__x.ic);
        if (lg__x.im) XCloseIM(lg__x.im);
        XFreeGC(lg__x.dpy, lg__x.gc);
        XDestroyWindow(lg__x.dpy, lg__x.win);
        XCloseDisplay(lg__x.dpy);
    }
    memset(&lg__x, 0, sizeof lg__x);
}
#endif
/* -------- src/window/unix_open.c */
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
#endif
#endif /* LOGUIA_WINDOW */

#endif /* LOGUIA_IMPLEMENTATION */
