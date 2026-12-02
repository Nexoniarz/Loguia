/* ---------------------------------------------------------------- layout */

static float lg__next_x(void) {
    lg__layout *l = &lg__c.box->lay;
    return l->same_line ? l->line_x + lg__c.style.spacing_x : l->x0 + l->indent;
}
/* 0 = all that is left, above 0 = that many pixels, below 0 = all that is left minus that */
static float lg__size(float want, float avail) {
    return lg__max(0, lg__floor(want > 0 ? want : avail + want));
}
LGDEF float lg_available_width(void) {
    LOGUIA_ASSERT(lg__c.box && "widgets go between lg_begin and lg_end");
    return lg__max(0, lg__c.box->lay.x1 - (lg__c.has_next_pos ? lg__c.next_x : lg__next_x()));
}
/* the width a widget gets: what lg_set_next_width asked for, or its own default */
static float lg__width(float normal) {
    float w = lg__c.next_w != 0 ? lg__size(lg__c.next_w, lg_available_width()) : normal > 0 ? normal : lg_available_width();
    lg__c.next_w = 0;
    return w;
}
static lg__rect lg__place(float w, float h) {
    lg__layout *l;
    float x, y;
    LOGUIA_ASSERT(lg__c.box && "widgets go between lg_begin and lg_end");
    l = &lg__c.box->lay;
    if (lg__c.next_h > 0) { h = lg__c.next_h; lg__c.next_h = 0; }
    w = lg__floor(w); h = lg__floor(h);
    if (lg__c.has_next_pos) {       /* lg_set_cursor: this row starts where it was asked to */
        x = lg__floor(lg__c.next_x);
        y = l->line_y = lg__floor(lg__c.next_y);
        l->line_h = h;
        lg__c.has_next_pos = 0;
    } else if (x = lg__next_x(), l->same_line) {
        y = l->line_y;
        if (h < l->line_h) y += lg__floor((l->line_h - h) / 2);     /* centre short things on the line */
        else l->line_h = h;
    } else {
        y = l->line_y = l->cy;
        l->line_h = h;
    }
    l->line_x = x + w;
    l->cy = l->line_y + l->line_h + lg__c.style.spacing_y;
    l->max_x = lg__max(l->max_x, x + w);
    l->max_y = lg__max(l->max_y, l->line_y + l->line_h);
    l->same_line = 0;
    l->has_item = 1;
    lg__c.item_id = 0; lg__c.item_pressed = lg__c.item_key = 0;
    lg__c.item_rect = lg__r(x, y, w, h);
    lg__c.item_hovered = lg__hover(lg__c.item_rect);
    return lg__c.item_rect;
}
LGDEF void lg_same_line(void) { if (lg__c.box && lg__c.box->lay.has_item) lg__c.box->lay.same_line = 1; }
LGDEF void lg_set_next_width(float w) { lg__c.next_w = w; }
LGDEF void lg_set_keyboard_focus_here(void) { lg__c.nav_take = 1; lg__c.nav_req = 0; }
LGDEF void lg_set_next_height(float h) { lg__c.next_h = h; }
LGDEF void lg_set_next_edit_flags(int flags) { lg__c.next_edit_flags = flags; }
LGDEF void lg_set_edit_menu_words(const char *const words[6]) { lg__c.edit_words = words; }
LGDEF void lg_set_cursor(float x, float y) { lg__c.next_x = x; lg__c.next_y = y; lg__c.has_next_pos = 1; }
LGDEF void lg_spacing(float height) { if (lg__c.box) lg__c.box->lay.cy += height; }
LGDEF void lg_indent(float w) { if (lg__c.box) lg__c.box->lay.indent += w > 0 ? w : lg__c.style.indent; }
LGDEF void lg_unindent(float w) { if (lg__c.box) lg__c.box->lay.indent -= w > 0 ? w : lg__c.style.indent; }
static void lg__separator(unsigned int id) {
    lg__layout *l = &lg__c.box->lay;
    lg__rect r;
    l->same_line = 0;
    r = lg__place(l->x1 - l->x0 - l->indent, 1);
    lg__ax_add(LG_ROLE_SEPARATOR, id, r, 0, 0, 0);
    lg__fill(r, lg__col(LG_COL_SEPARATOR));
    if (lg__c.style.material.bevel > 1) lg__fill(lg__r(r.x, r.y + 1, r.w, 1), lg__c.style.material.highlight);   /* cut in */
}
LGDEF void lg_separator(void) { lg__separator(0); }
LGDEF void lg_reserve(float w, float h, float *x, float *y) {
    lg__rect r = lg__place(lg__width(w), h);
    if (x) *x = r.x;
    if (y) *y = r.y;
}
LGDEF int lg_interact(const char *name, float x, float y, float w, float h) {
    unsigned int id = lg__id(name);
    int clicked = lg__widget(id, lg__r(x, y, w, h), 0, 0);
    lg__ax_add(LG_ROLE_BUTTON, id, lg__r(x, y, w, h), name, lg__label_end(name), LG_ACCESS_FOCUSABLE);
    return clicked;
}
LGDEF void lg_push_id(int n) { lg__push(lg__hash(&n, (int)sizeof n, lg__seed())); }
LGDEF void lg_push_id_str(const char *s) { lg__push(lg__id(s)); }
LGDEF void lg_pop_id(void) { if (lg__c.nids) lg__c.nids--; }
