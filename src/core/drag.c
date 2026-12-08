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
    if (!lg__in(lg__seen(), c->mx, c->my) || !lg__in(r, c->mx, c->my)) return 0;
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
        lg__rect r = c->drag.rect, clip = lg__seen();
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
