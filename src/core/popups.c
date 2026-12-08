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
    sv->move_x = c->move_x; sv->move_y = c->move_y; sv->fade = c->fade;
    c->move_x = c->over_x; c->move_y = c->over_y; c->fade = c->disabled ? 1 - (1 - c->over_fade) * 0.5f : c->over_fade;
    c->over_x = c->over_y = c->over_fade = 0;
    sv->vertex0 = c->nv; sv->cmd0 = c->ncmd;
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
    if (!lg__c.sheet || !lg__popup_is_open(id)) {
        lg__c.next_class[0] = 0;        /* it was meant for this popup, not for what follows */
        return lg__begin_popup(id);
    }
    lg__im_begin(LG__CSS_POPUP, id, name, 0, 0);
    lg__im_over();
    open = lg__begin_popup(id);
    lg__c.over_x = lg__c.over_y = lg__c.over_fade = 0;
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
    c->move_x = sv->move_x; c->move_y = sv->move_y; c->fade = sv->fade;
    lg__overlay_done(sv->vertex0, sv->cmd0);
    lg__im_close(b);
}
LGDEF void lg_close_popup(void) { if (lg__c.pdepth > 0) lg__close_popups(lg__c.pdepth - 1); }
LGDEF void lg_close_popups(void) { lg__close_popups(0); }

static void lg__tooltip(const char *text) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *p, *e;
    float w = 0, h = 0, lh = lg__line_h(), x, y;
    int layer = c->layer, vertex0, cmd0;
    float move_x = c->move_x, move_y = c->move_y, fade = c->fade;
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
    c->move_x = c->over_x; c->move_y = c->over_y; c->fade = c->disabled ? 1 - (1 - c->over_fade) * 0.5f : c->over_fade;
    c->over_x = c->over_y = c->over_fade = 0;
    vertex0 = c->nv; cmd0 = c->ncmd;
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
    c->move_x = move_x; c->move_y = move_y; c->fade = fade;
    lg__overlay_done(vertex0, cmd0);
}
LGDEF void lg_tooltip(const char *text) {
    if (!lg__c.sheet || !lg__c.item_hovered) { lg__c.next_class[0] = 0; lg__tooltip(text); return; }    /* nothing will show */
    lg__im_begin(LG__CSS_TOOLTIP, 0, 0, 0, 0);
    lg__im_over();
    lg__tooltip(text);
    lg__c.over_x = lg__c.over_y = lg__c.over_fade = 0;     /* it may not have shown */
    lg__im_end(0);
}
