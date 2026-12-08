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
    if (b->has_bar && c->win == c->hover_win && lg__in(lg__seen(), c->mx, c->my)) c->scroll_box = b;
}

static void lg__box_end(lg__box *b) {
    lg__ctx *c = &lg__c;
    float pad = b->pad, view = lg__max(0, b->inner.h - 2 * pad);
    int needs_bar;
    b->content_w = b->lay.max_x - b->lay.x0;
    b->content_h = b->lay.max_y - (b->inner.y + pad - b->scroll);
    needs_bar = !(b->flags & LG_WINDOW_NO_SCROLL) && b->content_h > view + 0.5f;
    if (b->has_bar != needs_bar) lg_request_frame();            /* the next layout uses the new width */
    if (b->scroll_asked) {      /* only now: changing it earlier would upset the measuring above */
        float to = needs_bar ? lg__floor(lg__clamp(b->scroll_to, 0, b->content_h - view)) : 0;
        if (needs_bar && to != b->scroll) { b->scroll = to; lg_request_frame(); }
        /* when the scrollbar has just come or gone, the contents rewrap: ask once more */
        if (b->has_bar == needs_bar) b->scroll_asked = 0;
    }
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

LGDEF float lg_scroll_y(void) { return lg__c.box ? lg__c.box->scroll : 0; }

LGDEF float lg_scroll_max_y(void) {
    lg__box *b = lg__c.box;
    if (!b || (b->flags & LG_WINDOW_NO_SCROLL)) return 0;
    return lg__max(0, b->content_h - lg__max(0, b->inner.h - 2 * b->pad));
}

LGDEF void lg_set_scroll_y(float y) {
    lg__box *b = lg__c.box;
    if (!b || y != y) return;           /* not a number */
    b->scroll_to = y;
    b->scroll_asked = 1;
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
    /* a window the user can neither move nor resize is wherever the program says now: a dialog
       kept in the middle of the screen follows the screen when that changes size */
    if (!b->placed || (flags & (LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE)) == (LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE)) {
        b->placed = 1; b->rect = lg__r(x, y, w, h); b->fw = w; b->fh = h;
    }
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
