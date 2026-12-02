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
