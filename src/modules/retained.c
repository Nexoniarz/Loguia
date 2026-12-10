/* Retained mode: nodes own their labels and values. Drawing visits the visible
   branches and runs the same layout, input and painting code as immediate mode. */
#include <float.h>
#include <limits.h>

typedef struct { lg_node *first, *last; } lg__node_list;

/* styling, in css.c */
enum { LG__S_HOVER = 1, LG__S_ACTIVE = 2, LG__S_FOCUS = 4, LG__S_CHECKED = 8, LG__S_DISABLED = 16, LG__S_VISIBLE = 32 };
#define LG__EFFECTS 21
typedef struct lg__css lg__css;
struct lg__css_node;
static void lg__css_free(lg__css *css);
/* a widget and what it is inside, for selectors such as `panel button` */
typedef struct lg__css_who {
    int kind, states;
    const char *name, *classes;
    const struct lg__css_who *up, *prev;        /* around it, and before it beside it */
    struct lg__css_node *fx;                    /* its element in the style engine, once styled */
} lg__css_who;
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, const lg__css_who *self, float *width, float *height, float *effect);
/* What lies around a styled widget while it draws: the same for retained and immediate mode. */
typedef struct {
    lg_style prior, own;                /* before the widget's rules, and with them */
    unsigned int inherit;
    float effect[LG__EFFECTS], move_x, move_y, fade;
    lg__rect rect;              /* where the widget went, for its outline */
    int overlay;                /* a popup or tooltip: it is itself what others' transforms leave alone */
    int vertex0, cmd0;
    lg__rect clip0;
} lg__css_scope;
static void lg__css_enter(lg__css_scope *s, const lg__css *css, struct lg__css_node *fx, int kind, const char *name,
                          const char *classes, int states, const lg__css_who *self, float *width, float *height);
static void lg__css_leave(lg__css_scope *s);
static int lg__css_size(int kind, float width, float height);
static void lg__style_back(const lg_style *put, const lg_style *back);
static struct lg__css_node *lg__css_node_new(void);
static void lg__css_node_free(struct lg__css_node *fx);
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
    int visible, events, disabled;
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
            lg__css_node_free(node->fx);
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
    if (c->focus == node->id || (c->nav_show && c->nav_id == node->id)) s |= LG__S_FOCUS | LG__S_VISIBLE;
    if ((kind == LG_NODE_CHECKBOX || kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) && node->value != 0) s |= LG__S_CHECKED;
    if (kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL) return;        /* see lg__node_inside */
    if (kind == LG_NODE_ROW || kind == LG_NODE_COLUMN) s &= LG__S_HOVER;
    else if (kind == LG_NODE_SEPARATOR || kind >= LG_NODE_CUSTOM) s = 0;
    if (s != node->states) { node->states = s; if (node->tree->css) lg_request_frame(); }
}
/* Undoes a change to lg_style: each value still as it was `put` goes `back`; one that the app
   changed in between stays. */
static void lg__style_back(const lg_style *put, const lg_style *back) {
    unsigned char *now = (unsigned char *)&lg__c.style;
    size_t i;
    for (i = 0; i + 4 <= sizeof(lg_style); i += 4)
        if (!memcmp(now + i, (const unsigned char *)put + i, 4)) memcpy(now + i, (const unsigned char *)back + i, 4);
}
/* a container's children: its own box styles come off, what they inherit stays */
static int lg__node_draw_children(lg_node *node, const lg_style *outer, unsigned int inherit) {
    lg_style own, inside;
    int ok;
    if (!node->tree->css) return lg__node_draw_list(node->children.first);
    own = lg__c.style;
    lg__c.style = *outer;
    lg__css_inherit(&own, inherit);
    inside = lg__c.style;
    ok = lg__node_draw_list(node->children.first);
    lg__style_back(&inside, &own);
    return ok;
}

/* the width a row's child asks for, from its .css or its own w; 0: a share of what is left */
/* what every node is inside and after, written down before the tree is drawn */
static void lg__node_places(lg_node *node, const lg__css_who *up) {
    const lg__css_who *prev = 0;
    for (; node; node = node->next) {
        node->who.kind = node->desc.kind;
        node->who.states = node->disabled || (up && (up->states & LG__S_DISABLED)) ? (node->states & LG__S_CHECKED) | LG__S_DISABLED : node->states;
        node->who.name = node->name; node->who.classes = node->classes;
        node->who.up = up; node->who.prev = prev;
        lg__node_places(node->children.first, &node->who);
        if (node->visible) prev = &node->who;
    }
}
/* around: set to its left and right margins together */
static float lg__node_wanted(lg_node *node, float *around) {
    float effect[LG__EFFECTS], w = -1, h;
    *around = 0;
    if (node->tree->css && (node->fx || (node->fx = lg__css_node_new()))) {
        lg_style outer = lg__c.style;
        lg__css_apply(node->tree->css, node->fx, node->desc.kind, node->name, node->classes, node->who.states, &node->who, &w, &h, effect);
        lg__c.style = outer;
        *around = effect[10] + effect[12];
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
    float px = 0, py = 0, top, left, margin[4], least[2];
    lg__rect *note = c->place_rect;
    /* the group's own margin waits until it is placed: its children must not take it */
    memcpy(margin, c->next_margin, sizeof margin); memcpy(least, c->next_min, sizeof least);
    memset(c->next_margin, 0, sizeof c->next_margin); c->next_min[0] = c->next_min[1] = 0;
    c->place_rect = 0;
    x += margin[3]; y += margin[0]; bottom = y; top = y; left = x;
    if (!(width > 0)) width = lg__max(0, parent.x1 - x - margin[1]);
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
                float w, least, around;
                if (!end->visible) continue;
                w = lg__node_wanted(end, &around);
                fixed += around;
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
                float w, top_at, around;
                if (!child->visible) continue;
                w = lg__node_wanted(child, &around);
                if (!(w > 0)) w = share;
                top_at = line_y + lg__floor(lg__max(0, high - child->tall) * f);
                memset(l, 0, sizeof *l);
                l->x0 = l->max_x = at; l->x1 = at + w + around;
                l->cy = l->max_y = top_at;
                if (child->desc.kind == LG_NODE_BUTTON) c->next_w = lg__max(1, w);   /* buttons fill their cell */
                if (!lg__node_draw(child)) ok = 0;
                if (l->max_y - top_at != child->tall) { child->tall = l->max_y - top_at; if (f > 0) lg_request_frame(); }
                line_bottom = lg__max(line_bottom, line_y + child->tall);
                n++;
                at += w + around + between;
            }
            bottom = lg__max(bottom, line_bottom);
            line_y = line_bottom + gap;
            first = end;
        }
        for (child = row ? 0 : node->children.first; child; child = child->next) {
            float w, left_at = x, wide = inner, around = 0;
            if (!child->visible) continue;
            w = f > 0 ? lg__node_wanted(child, &around) : 0;
            if (w > 0) w += around;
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
        memcpy(c->next_margin, margin, sizeof margin); memcpy(c->next_min, least, sizeof least);
        c->place_rect = note;
        if (n) lg__place(width, height);
    }
    c->style = own;
    return ok;
}

static int lg__node_draw(lg_node *node) {
    lg_node_desc shown = node->desc;
    const lg_node_desc *d = &shown;
    lg__css_scope scope;
    int styled = 0, sized = 0;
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
        lg__css_enter(&scope, node->tree->css, node->fx, d->kind, node->name, node->classes, node->who.states, &node->who, &w, &h);
        styled = 1;
        node->justify = (int)(scope.effect[6] + 0.5f); node->align = (int)(scope.effect[7] + 0.5f); node->wrap = scope.effect[8] > 0.5f;
        if (d->kind == LG_NODE_PANEL || d->kind == LG_NODE_EDITOR || d->kind >= LG_NODE_ROW) { if (w > 0) shown.w = w; if (h > 0) shown.h = h; }
        else if (d->kind == LG_NODE_CUSTOM) { if (w > 0) lg_set_next_width(w); if (h > 0) lg_set_next_height(h); }
        else sized = lg__css_size(d->kind, w, h);
    } else { scope.prior = scope.own = lg__c.style; scope.inherit = 0; }
    if (d->same_line) lg_same_line();
    /* a window or panel can still be moved and scrolled: only what is in it is disabled */
    if (d->kind != LG_NODE_WINDOW && d->kind != LG_NODE_PANEL) lg_begin_disabled(node->disabled);
    switch (d->kind) {
    case LG_NODE_WINDOW:
        input = lg__begin_window(id, label, d->x, d->y, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS);
        lg__node_inside(node);
        lg_begin_disabled(node->disabled);
        if (input)
            result = lg__node_draw_children(node, &scope.prior, scope.inherit);
        lg_end_disabled();
        lg_end();
        break;
    case LG_NODE_PANEL:
        lg__begin_panel(id, label, d->w, d->h, d->flags & LG__WINDOW_USER_FLAGS);
        lg__node_inside(node);
        lg_begin_disabled(node->disabled);
        result = lg__node_draw_children(node, &scope.prior, scope.inherit);
        lg_end_disabled();
        lg_end_panel();
        break;
    case LG_NODE_TREE:
        input = lg__tree_begin(id, label, d->flags, &value);
        if (sized & 2) lg__c.next_h = 0;
        sized = 0;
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
    if (d->kind != LG_NODE_WINDOW && d->kind != LG_NODE_PANEL) lg_end_disabled();
    if (sized & 1) lg__c.next_w = 0;
    if (sized & 2) lg__c.next_h = 0;
    if (styled) { lg__css_leave(&scope); lg__style_back(&scope.own, &scope.prior); }
    return result;
}

static int lg__node_draw_list(lg_node *node) {
    int ok = 1;
    for (; node; node = node->next) if (!lg__node_draw(node)) ok = 0;
    return ok;
}

LGDEF int lg_node_set_disabled(lg_node *node, int disabled) {
    if (!node) return 0;
    if (node->disabled != !!disabled) { node->disabled = !!disabled; lg_request_frame(); }
    return 1;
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
