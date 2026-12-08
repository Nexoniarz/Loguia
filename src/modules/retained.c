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
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, float *width, float *height, float *effect);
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
    float height;               /* a row or column: how tall it was, for its background */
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
static void lg__node_state(lg_node *node) {
    lg__ctx *c = &lg__c;
    int kind = node->desc.kind, s = 0;
    if (c->item_hovered) s |= LG__S_HOVER;
    if (c->active == node->id) s |= LG__S_ACTIVE;
    if (c->focus == node->id || (c->nav_show && c->nav_id == node->id)) s |= LG__S_FOCUS;
    if ((kind == LG_NODE_CHECKBOX || kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) && node->value != 0) s |= LG__S_CHECKED;
    if (kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL || kind == LG_NODE_SEPARATOR || kind >= LG_NODE_CUSTOM) s = 0;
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
static float lg__node_wanted(lg_node *node) {
    float effect[6], w = -1, h;
    if (node->tree->css && (node->fx || (node->fx = lg__css_node_new()))) {
        lg_style outer = lg__c.style;
        lg__css_apply(node->tree->css, node->fx, node->desc.kind, node->name, node->classes, node->states, &w, &h, effect);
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
    int row = node->desc.kind == LG_NODE_ROW, n = 0, flexible = 0, started = 0, ok = 1;
    float inner, x = lg__next_x(), y = parent.same_line ? parent.line_y : parent.cy, bottom = y, at, gap, fixed = 0, share = 0;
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
    for (child = node->children.first; child; child = child->next) {
        float w;
        if (!child->visible) continue;
        n++;
        if (!row) continue;
        w = lg__node_wanted(child);
        if (w > 0) fixed += w; else flexible++;
    }
    if (flexible) share = lg__max(0, lg__floor((inner - fixed - gap * (float)(n - 1)) / (float)flexible));
    for (child = node->children.first, at = x; child; child = child->next) {
        float w = inner;
        if (!child->visible) continue;
        if (row) { w = lg__node_wanted(child); if (!(w > 0)) w = share; }
        if (row || !started) {          /* a new strip: every cell of a row, once for a column */
            memset(l, 0, sizeof *l);
            l->x0 = l->max_x = at; l->x1 = at + w;
            l->cy = l->max_y = y;
        }
        if (child->desc.kind == LG_NODE_BUTTON) c->next_w = lg__max(1, w);   /* buttons fill their cell or column */
        if (!lg__node_draw(child)) ok = 0;
        bottom = lg__max(bottom, l->max_y);
        started = 1;
        if (row) at += w + gap;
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
    lg_style outer;
    unsigned int inherit = 0;
    lg__rect clip0;
    int vertex0, cmd0;
    float effect[6] = {1, 0, 0, 1, 1, 0}, move_x = lg__c.move_x, move_y = lg__c.move_y, fade = lg__c.fade;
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
        outer = lg__c.style;
        if (d->kind == LG_NODE_ROW || d->kind == LG_NODE_COLUMN) {     /* nothing shows unless a rule asks */
            lg__c.style.padding_x = lg__c.style.padding_y = lg__c.style.border = 0;
            lg__c.style.colors[LG_COL_FRAME] = lg__c.style.colors[LG_COL_FRAME_HOVER] = 0;
        }
        inherit = lg__css_apply(node->tree->css, node->fx, d->kind, node->name, node->classes, node->states, &w, &h, effect);
        lg__c.fade = 1 - (1 - fade) * effect[0];
        /* whole screen pixels, so text stays sharp */
        lg__c.move_x += lg__floor(effect[1] * lg__c.pixel_scale + 0.5f) / lg__c.pixel_scale;
        lg__c.move_y += lg__floor(effect[2] * lg__c.pixel_scale + 0.5f) / lg__c.pixel_scale;
        if (d->kind == LG_NODE_PANEL || d->kind == LG_NODE_EDITOR || d->kind > LG_NODE_CUSTOM) { if (w > 0) shown.w = w; if (h > 0) shown.h = h; }
        else if (d->kind != LG_NODE_WINDOW) { if (w > 0) lg_set_next_width(w); if (h > 0) lg_set_next_height(h); }
    }
    if (d->same_line) lg_same_line();
    vertex0 = lg__c.nv; cmd0 = lg__c.ncmd; clip0 = lg__clip();
    switch (d->kind) {
    case LG_NODE_WINDOW:
        if (lg__begin_window(id, label, d->x, d->y, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS))
            result = lg__node_draw_children(node, &outer, inherit);
        lg_end();
        break;
    case LG_NODE_PANEL:
        lg__begin_panel(id, label, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS);
        result = lg__node_draw_children(node, &outer, inherit);
        lg_end_panel();
        break;
    case LG_NODE_TREE:
        input = lg__tree_begin(id, label, d->flags, &value);
        node->value = (float)value;
        lg__node_state(node);
        if (input) {
            result = lg__node_draw_children(node, &outer, inherit);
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
        result = lg__node_group(node, d->w, &outer, inherit);
        lg_pop_id();
        break;
    }
    if (d->kind != LG_NODE_TREE) lg__node_state(node);
    if (effect[3] != 1 || effect[4] != 1 || effect[5] != 0) lg__transform(vertex0, cmd0, clip0, effect[3], effect[4], effect[5]);
    if (node->tree->css && node->fx) lg__c.style = outer;
    lg__c.move_x = move_x; lg__c.move_y = move_y; lg__c.fade = fade;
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
    ok = lg__node_draw_list(root);
    tree->drawing = 0;
    if (tree->dirty) lg_request_frame();
    tree->dirty = 0;
    return ok;
}
