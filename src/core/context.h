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
    float scroll_to;                /* asked for by lg_set_scroll_y, */
    int scroll_asked;               /* applied once the contents are measured */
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
    float move_x, move_y, fade;
    int vertex0, cmd0;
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
    int neffects, effect_start[8];      /* lg_effect_begin */
    int mouse_cursor;                   /* LG_CURSOR_*, asked for this frame */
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
    unsigned int typed[64];             /* every character of the frame, control ones too */
    int ntyped;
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
    lg_picture_fn picture;          /* lg_text_pictures */
    void *picture_user;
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
    int prefers_light;                  /* see lg_set_prefers_dark */
    int disabled, ndisabled;            /* lg_begin_disabled: whether it is, and how deep */
    struct { int on; int neffects, effect_start[8];
    float fade; } disabled_stack[32];
    float next_margin[4], next_min[2];  /* from .css, for the next widget placed: top, right, bottom, left */
    float over_x, over_y, over_fade;    /* the popup or tooltip about to open: its own .css movement */
    struct { int v0, v1, c0, c1; } overlays[16];   /* what a .css transform leaves alone */
    int noverlays;
    lg__rect *place_rect;               /* where to note down where that widget went */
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
static void lg__im_over(void);              /* a popup or tooltip is about to open under the .css just begun */
static void lg__overlay_done(int vertex0, int cmd0);
static void lg__im_hover(const void *key, lg__rect r);
static void lg__ax_begin_frame(void);      /* accessibility: see lg_access_enable */
static void lg__ax_end_frame(void);
static void lg__ax_free(void);
static void lg__drag_clear(void);              /* drag and drop: see lg_begin_drag */
static void lg__drag_end_frame(void);
