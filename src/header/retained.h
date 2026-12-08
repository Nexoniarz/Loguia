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
LGDEF int lg_node_set_disabled(lg_node *node, int disabled);      /* greys out the whole branch */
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
