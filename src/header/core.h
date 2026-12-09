#ifndef LGDEF
#if defined(LOGUIA_STATIC) && defined(__GNUC__)
#define LGDEF static __attribute__((unused))
#elif defined(LOGUIA_STATIC)
#define LGDEF static
#else
#define LGDEF extern
#endif
#endif

#define LOGUIA_VERSION "0.23.0"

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
/* Between these, widgets are greyed out and ignore the mouse and keyboard when `disabled` is not 0.
   They nest, and inside a disabled part everything stays disabled. */
LGDEF void lg_begin_disabled(int disabled);
LGDEF void lg_end_disabled(void);
/* What `@media (prefers-color-scheme: ...)` in .css answers. Dark until you say otherwise. */
LGDEF void lg_set_prefers_dark(int dark);

typedef struct lg_style {
    unsigned int colors[LG_COL_COUNT];  /* 0xRRGGBBAA */
    float padding_x, padding_y;         /* space inside a widget, around its text */
    float spacing_x, spacing_y;         /* space between widgets */
    float window_padding;               /* space between a window's edge and its contents */
    float indent;                       /* how far tree children move right */
    float scrollbar_size;
    float border;                       /* outline thickness, 0 for none */
    float rounding;                     /* corner radius, 0 for square corners */
    float corner[4];                    /* with corners_differ: top-left, top-right, bottom-right and */
    int corners_differ;                 /* bottom-left; rounding is then the largest of them */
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
/* Variable fonts (TrueType outlines): one file holds every weight, width and so on, along "axes"
   named by four letters, such as "wght" and "wdth". This moves one; the value is kept between the
   axis's ends. For two cuts at once (body text and a wide bold heading) load the file twice, set
   the second, and give it to the first with lg_font_family. Set axes before that, and between
   frames. Returns 0 when the font has no such axis. Line height does not change. */
LGDEF int lg_font_set_axis(lg_font *font, const char *tag, float value);
/* The ends and the usual value of an axis (any of them may be NULL). 0: no such axis. */
LGDEF int lg_font_axis(const lg_font *font, const char *tag, float *min, float *def, float *max);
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
/* A value on a damped spring: it speeds up, goes past target and settles, and keeps its speed
   when the target changes on the way. `from` is where it is the first time id is seen. `seconds`
   is about how long it takes to come to rest. `damping` 1 never passes the target; lower bounces
   more (0.6 passes it by about 9 %). With reduced motion it is at target at once. */
LGDEF float lg_spring(const char *id, float from, float target, float seconds, float damping);
/* Scales and fades everything drawn between the two calls, like CSS `scale` and `opacity` with
   `transform-origin` at (x, y). Only the picture changes: widgets are still clicked where they
   were laid out, and the clipping stays. Up to 8 may be inside one another. */
LGDEF void lg_effect_begin(void);
/* The shape of the mouse pointer. Text fields ask for LG_CURSOR_TEXT themselves; call
   lg_set_mouse_cursor in a frame to choose another over your own widgets. It is back to the arrow
   at the next frame. The X11 and Win32 windows show it; elsewhere lg_mouse_cursor says what to. */
enum { LG_CURSOR_ARROW, LG_CURSOR_TEXT, LG_CURSOR_HAND };
LGDEF void lg_set_mouse_cursor(int shape);
LGDEF int lg_mouse_cursor(void);
/* A rectangle with its own radius at each corner: top left, top right, bottom right, bottom left. */
LGDEF void lg_draw_corners(float x, float y, float w, float h, float tl, float tr, float br, float bl, unsigned int rgba);
LGDEF void lg_draw_corners_outline(float x, float y, float w, float h, float tl, float tr, float br, float bl, float thickness, unsigned int rgba);
LGDEF void lg_effect_end(float x, float y, float scale_x, float scale_y, float opacity);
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
    LG_KEY_N, LG_KEY_P, LG_KEY_COMMA,      /* for shortcuts such as Ctrl N */
    LG_KEY_S,
    LG_KEY_COUNT
};

LGDEF void lg_input_mouse_pos(float x, float y);
LGDEF void lg_input_mouse_button(int button, int down);     /* 0 left, 1 right, 2 middle */
LGDEF void lg_input_scroll(float dx, float dy);
LGDEF void lg_input_key(int key, int down);                 /* call again for key repeats */
LGDEF void lg_input_char(unsigned int codepoint);           /* typed text, as Unicode */
/* For a widget of your own that takes the keyboard, such as a terminal: the characters of
   this frame as the system gave them, control characters (Enter is 13, Ctrl+C is 3) too.
   Returns how many were written to out. lg_clipboard_text is what there is to paste. */
LGDEF int lg_typed(unsigned int *out, int max);
LGDEF const char *lg_clipboard_text(void);
LGDEF void lg_set_clipboard(const char *(*get)(void *user), void (*set)(void *user, const char *text), void *user);
/* Text that can be selected with the pointer and copied (Ctrl+C or the right-click menu), over
   any number of lines. Draw the lines in reading order between begin and end. join: how a line
   continues the one before it in the copy: 1 the same sentence (a wrapped line), 0 a new line,
   -1 after an empty line, 2 right after it on the same line (a word in another style). */
LGDEF void lg_select_begin(const char *id);
LGDEF void lg_select_text(float x, float y, const char *text, unsigned int rgba, int join);
LGDEF int lg_select_end(void);                              /* 1 when something is selected */
LGDEF const char *lg_select_get(void);                      /* the selected text */
LGDEF void lg_select_labels(const char *copy, const char *select_all);   /* menu words, 0 for English */
/* Puts text on the clipboard, for a "Copy" button. Nothing happens before lg_set_clipboard
   (the window modules call it for you). */
LGDEF void lg_copy_text(const char *text);
LGDEF int lg_wants_mouse(void);      /* the mouse is over the interface: don't use the click yourself */
LGDEF int lg_wants_keyboard(void);   /* a text field is being typed into, a widget is marked, or a popup is open */
LGDEF int lg_key_down(int key);      /* that key (LG_KEY_SHIFT, LG_KEY_CTRL, ...) is held now */
/* Ctrl was held when that key went down this frame, even if both are up again already. */
LGDEF int lg_ctrl_pressed(int key);
/* Pictures in place of text, such as colour emoji from a font of your own reading. Asked where
   a character past U+2000 begins: return how many bytes from text (not past end) one picture
   stands for and set *texture to it, or return 0 to draw the text as usual. The picture is a
   square as tall as the text. In text fields the caret steps over it as one. 0 switches it off. */
typedef int (*lg_picture_fn)(void *user, const char *text, const char *end, void **texture);
LGDEF void lg_text_pictures(lg_picture_fn fn, void *user);
/* Box drawing (U+2500), block elements (U+2580) and braille (U+2800) as shapes filling the
   given cell, for a grid such as a terminal's. 0 when cp is none of them. Text already draws
   them this way when its fonts lack them. */
LGDEF int lg_draw_box_char(unsigned int cp, float x, float y, float w, float h, unsigned int rgba);
/* it was pressed since the last frame, even if it is already up again: for shortcuts */
LGDEF int lg_key_pressed(int key);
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
    LG_WINDOW_NO_MOVE       = 2,     /* with NO_RESIZE as well, x, y, w, h apply on every frame */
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

/* Scrolling from code, for the panel or window being filled. Positions are in pixels from the
   top. lg_scroll_max_y is how far it could be scrolled when it was last drawn, 0 if it all fits.
   lg_set_scroll_y takes effect when the panel or window ends and is kept within its contents,
   so a very large number means "to the end". To follow a log unless the user scrolled up:
       if (lg_scroll_max_y() - lg_scroll_y() < 40) lg_set_scroll_y(1e9f); */
LGDEF float lg_scroll_y(void);
LGDEF float lg_scroll_max_y(void);
LGDEF void lg_set_scroll_y(float y);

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
    LG_EDIT_KEEP_FOCUS      = 16,    /* one-line fields: Enter leaves the keyboard in the field, as in a search box */
    LG_EDIT_ENTER_SUBMITS   = 32     /* editors: Enter returns LG_INPUT_ENTER, Shift+Enter starts a new line */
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
   The label is only its name. flags: LG_EDIT_* (0 for none). Returns LG_INPUT_* bits; LG_INPUT_ENTER only with
   LG_EDIT_ENTER_SUBMITS, for a message box or a console line that may hold several lines. */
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
/* The same with a colour at every point, blended along the line. */
LGDEF void lg_draw_polyline_colors(const float *points, const unsigned int *rgba, int count, float thickness);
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
