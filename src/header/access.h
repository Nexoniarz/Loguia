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
