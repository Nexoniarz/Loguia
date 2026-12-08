/* ---------------------------------------------------------------- interaction */

static int lg__hover(lg__rect r) {
    return lg__c.win && lg__c.win == lg__c.hover_win && lg__in(lg__seen(), lg__c.mx, lg__c.my) && lg__in(r, lg__c.mx, lg__c.my);
}
LGDEF void lg_begin_disabled(int disabled) {
    lg__ctx *c = &lg__c;
    if (c->ndisabled < 32) {
        c->disabled_stack[c->ndisabled].on = c->disabled;
        c->disabled_stack[c->ndisabled].fade = c->fade;
        if (disabled && !c->disabled) { c->disabled = 1; c->fade = 1 - (1 - c->fade) * 0.5f; }
    }
    c->ndisabled++;
}
LGDEF void lg_end_disabled(void) {
    lg__ctx *c = &lg__c;
    LOGUIA_ASSERT(c->ndisabled > 0 && "lg_end_disabled without lg_begin_disabled");
    if (c->ndisabled <= 0) return;
    if (--c->ndisabled < 32) { c->disabled = c->disabled_stack[c->ndisabled].on; c->fade = c->disabled_stack[c->ndisabled].fade; }
}
LGDEF void lg_set_prefers_dark(int dark) { lg__c.prefers_light = !dark; }
/* the heart of every clickable thing: returns 1 when the mouse was pressed and let go on it */
static int lg__behavior(unsigned int id, lg__rect r, int *hovered, int *held) {
    lg__ctx *c = &lg__c;
    int hov = lg__hover(r) && (!c->active || c->active == id), clicked = 0;
    c->item_id = id;
    c->item_pressed = c->item_key = 0;
    if (c->disabled) {                  /* lets go of anything it held */
        if (c->active == id) c->active = 0;
        if (c->focus == id) c->focus = 0;
        if (c->nav_id == id) c->nav_id = 0;
        c->item_hovered = 0;
        if (hovered) *hovered = 0;
        if (held) *held = 0;
        return 0;
    }
    if (hov && c->mpressed[0] && !c->active) { c->active = id; c->item_pressed = 1; c->press_x = c->mx; c->press_y = c->my; }
    if (c->active == id && c->mreleased[0]) clicked = hov && !(c->drag.on == 1 && c->drag.source == id);   /* dragged, not clicked */
    c->item_hovered = hov;
    if (hovered) *hovered = hov;
    if (held) *held = c->active == id && (c->mdown[0] || c->item_pressed);
    return clicked;
}
/* lg__behavior for real widgets: they also take part in keyboard navigation, and Enter or
   Space on the marked one counts as a click (item_key says it was the keyboard) */
static int lg__box_hovered(void) {
    lg__ctx *c = &lg__c;
    return c->box && c->win == c->hover_win && lg__in(c->box->rect, c->mx, c->my);
}
static int lg__widget(unsigned int id, lg__rect r, int *hovered, int *held) {
    lg__ctx *c = &lg__c;
    int clicked = lg__behavior(id, r, hovered, held);
    if (c->disabled) return 0;
    if (c->nax_do) {            /* a screen reader asked: pressing is the keyboard's Enter, focusing its Tab */
        if (lg__ax_take(id, LG_ACCESS_PRESS, 0, 0)) { clicked = c->item_key = 1; c->nav_id = id; }
        if (lg__ax_take(id, LG_ACCESS_FOCUS, 0, 0)) { c->nav_id = c->nav_arrived = id; c->nav_show = c->nav_scroll = 1; }
        if (lg__ax_take(id, LG_ACCESS_SHOW, 0, 0)) {
            lg__box *b = c->box;
            if (b) {
                float top = b->inner.y + b->pad, bottom = b->inner.y + b->inner.h - b->pad;
                if (r.y < top) b->scroll -= top - r.y;
                else if (r.y + r.h > bottom) b->scroll += r.y + r.h - bottom;
            }
        }
    }
    if (c->nav_off || (c->win && c->win->hidden)) return clicked;
    /* while a popup is open the keyboard stays inside the innermost one */
    if (c->npopups && !(c->win && c->win->is_popup && c->win->id == c->popups[c->npopups - 1])) return clicked;
    if (c->item_pressed) { c->nav_id = id; c->nav_show = 0; }
    if (!c->nav_first) c->nav_first = id;
    if (c->nav_take) { c->nav_id = c->nav_arrived = id; c->nav_take = c->nav_req = 0; c->nav_scroll = 1; }
    else if (c->nav_req > 0 && c->nav_id == id) c->nav_take = 1;
    else if (c->nav_req < 0 && c->nav_id == id) {
        if (c->nav_last) { c->nav_id = c->nav_arrived = c->nav_last; c->nav_scroll = 1; } else c->nav_wrap = 1;
        c->nav_req = 0;
    }
    c->nav_last = id;
    if (c->nav_id == id && c->nav_show) {
        if (c->nav_scroll && c->box) {          /* bring it into view */
            lg__box *b = c->box;
            float top = b->inner.y + b->pad, bottom = b->inner.y + b->inner.h - b->pad;
            if (r.y < top) b->scroll -= top - r.y;
            else if (r.y + r.h > bottom) b->scroll += r.y + r.h - bottom;
            c->nav_scroll = 0;
        }
        if (!c->focus && (c->key_pressed[LG_KEY_ENTER] || c->key_pressed[LG_KEY_SPACE])) c->item_key = clicked = 1;
    }
    return clicked;
}
/* the mark around the widget the keyboard is on */
static void lg__ring(lg__rect r) {
    if (lg__c.nav_show && lg__c.item_id && lg__c.nav_id == lg__c.item_id)
        lg__outliner(r, lg__max(lg__c.style.border, 1) + 1, lg__col(LG_COL_ACCENT));
}
LGDEF int lg_item_hovered(void) { return lg__c.item_hovered; }
LGDEF int lg_item_clicked(void) { return lg__c.item_pressed; }
LGDEF int lg_item_active(void) { return lg__c.item_id && lg__c.active == lg__c.item_id; }
LGDEF int lg_item_focused(void) { return lg__c.item_id && lg__c.focus == lg__c.item_id; }
LGDEF void lg_item_rect(float *x, float *y, float *w, float *h) {
    if (x) *x = lg__c.item_rect.x;
    if (y) *y = lg__c.item_rect.y;
    if (w) *w = lg__c.item_rect.w;
    if (h) *h = lg__c.item_rect.h;
}
