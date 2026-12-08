/* Radio buttons, switches, spin boxes, toolbars and scrolling lists. */
#include <stdlib.h>

static int lg__choice(const char *label, int value, int radio) {
    lg_style *s = &lg__c.style;
    const char *end = lg__label_end(label);
    float h = lg__line_h(), w = radio ? h : 1.8f * h;
    lg__rect r = lg__place(w + (end > label ? s->spacing_x + lg__text_w(label, end) : 0), h);
    unsigned int id = lg__id(label);
    int hover, clicked = lg__widget(id, r, &hover, NULL);
    float cy = r.y + r.h / 2, t;
    if (clicked) value = radio || !value;
    t = lg__anim_key(lg__hash("#switch", 7, id), (float)value, s->material.motion);
    lg__ax_add(radio ? LG_ROLE_RADIO : LG_ROLE_TOGGLE_BUTTON, id, r, label, end,
               LG_ACCESS_FOCUSABLE | LG_ACCESS_CHECKABLE | (value ? LG_ACCESS_CHECKED : 0));
    if (radio) {
        lg_draw_circle(r.x + h / 2, cy, h / 2, lg__col(LG_COL_BORDER));
        lg_draw_circle(r.x + h / 2, cy, h / 2 - 1, lg__col(hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME));
        if (value) lg_draw_circle(r.x + h / 2, cy, h / 4, lg__col(LG_COL_ACCENT));
    } else {
        lg_draw_rounded(r.x, cy - h / 2, w, h, h / 2,
                        lg_mix(lg__col(hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME), lg__col(LG_COL_ACCENT), t));
        lg_draw_circle(r.x + h / 2 + t * (w - h), cy, h / 2 - 2, lg__col(LG_COL_TEXT));
    }
    if (end > label) lg__text(r.x + w + s->spacing_x, cy - h / 2, label, end, lg__col(LG_COL_TEXT));
    lg__ring(r);
    return clicked;
}
LGDEF int lg_radio(const char *label, int *selection, int choice) {
    int changed = 0;
    lg__im_begin(LG__CSS_RADIO, lg__id(label), label, 0, 0);
    if (lg__choice(label, *selection == choice, 1) && *selection != choice) { *selection = choice; changed = 1; }
    lg__im_end(*selection == choice);
    return changed;
}
LGDEF int lg_toggle(const char *label, int *value) {
    int clicked;
    lg__im_begin(LG__CSS_TOGGLE, lg__id(label), label, 0, 0);
    clicked = lg__choice(label, *value != 0, 0);
    if (clicked) *value = !*value;
    lg__im_end(*value != 0);
    return clicked;
}

static int lg__spin_int(const char *label, int *value, int min, int max, int step) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    unsigned int id = lg__id(label);
    float h = lg__line_h() + 2 * s->padding_y, w = lg__max(lg__field_width(label), h * 3);
    lg__rect r = lg__place(w, h), number = lg__r(r.x + h, r.y, r.w - h * 2, r.h);
    int old = *value, hov, held, direction = 0, n, typing;
    char text[32], *end;
    long parsed;
    double v;
    if (min > max) { int t = min; min = max; max = t; }
    if (step < 1) step = 1;
    if (lg__ax_take(id, LG_ACCESS_SET_VALUE, &w, NULL) && w == w)
        *value = w <= (double)min ? min : w >= (double)max ? max : (int)w;
    typing = c->num_id == id && c->num_frame == c->frame - 1 && c->focus == id;
    if (typing) {
        lg__edit(id, label, c->num, (int)sizeof c->num, 0, 0, 0, &number);
        c->num_frame = c->frame;
        if (c->focus != id) {
            parsed = strtol(c->num, &end, 10);
            if (!c->key_pressed[LG_KEY_ESCAPE] && end != c->num && !*end)
                *value = parsed < min ? min : parsed > max ? max : (int)parsed;
            c->num_id = 0;
        }
    } else if (lg__widget(id, number, &hov, NULL)) {
        /* Print the exact integer, including values that a float cannot represent. */
        n = lg__itoa_signed(*value, c->num);
        c->num_id = c->focus = id; c->num_frame = c->frame;
        c->focus_seen = c->focus_keep = 1; c->caret = n; c->sel = 0; c->edit_multi = 0; c->edit_scroll = 0;
    }
    if (!typing) {
        lg__fillr(number, lg__col(LG_COL_FRAME));
        n = lg__itoa_signed(*value, text);
        lg__push_clip(number);
        lg__text(number.x + (number.w - lg__text_w(text, text + n)) / 2, r.y + s->padding_y, text, text + n, lg__col(LG_COL_TEXT));
        lg__pop_clip();
        lg__ring(number);
    }
    if (!typing && lg__ax_add(LG_ROLE_SPIN_BUTTON, id, r, label, lg__label_end(label), LG_ACCESS_FOCUSABLE) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->value = (float)*value; a->min = (float)min; a->max = (float)max; a->step = (float)step;
    }
    {
        int i;
        for (i = 0; i < 2; i++) {
            const char *mark = i ? "+" : "-";
            lg__rect b = lg__r(i ? r.x + r.w - h : r.x, r.y, h, r.h);
            unsigned int bid = lg__hash(mark, 1, id);
            if (lg__behavior(bid, b, &hov, &held)) direction = i ? 1 : -1;
            lg__raised(b, lg__col(held ? LG_COL_BUTTON_ACTIVE : hov ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON), s->rounding, held);
            lg__text(b.x + (h - lg__text_w(mark, mark + 1)) / 2, r.y + s->padding_y, mark, mark + 1, lg__col(LG_COL_TEXT));
        }
    }
    if (!typing && c->nav_show && c->nav_id == id)
        direction += c->key_pressed[LG_KEY_RIGHT] - c->key_pressed[LG_KEY_LEFT];
    v = (double)*value + (double)direction * step;
    *value = v < min ? min : v > max ? max : (int)v;
    lg__label_after(r, label);
    c->item_id = id; c->item_rect = r;
    if (*value != old) lg_request_frame();
    return *value != old;
}
LGDEF int lg_spin_int(const char *label, int *value, int min, int max, int step) {
    int result;
    lg__im_begin(LG__CSS_SPIN, lg__id(label), label, 0, 0);
    result = lg__spin_int(label, value, min, max, step);
    lg__im_end(0);
    return result;
}

static int lg__splitter(const char *name, lg_rect area, int axis, float *first_size, float first_min, float second_min,
                      lg_rect *first, lg_rect *second) {
    lg__ctx *c = &lg__c;
    float length = axis == LG_VERTICAL ? area.h : area.w, bar, lo, hi, pos, mouse, requested;
    unsigned int id;
    int hover, held;
    lg_rect grip = area, a = area, b = area;
    if (!first_size || !name || !c->box || !(length >= 0) || (axis != LG_HORIZONTAL && axis != LG_VERTICAL)) return 0;
    bar = lg__min(6, length);
    lo = lg__clamp(first_min, 0, length - bar);
    hi = lg__clamp(length - bar - second_min, lo, length - bar);
    pos = lg__clamp(*first_size, lo, hi);
    id = lg__id(name);
    if (axis == LG_VERTICAL) { grip.y += pos; grip.h = bar; mouse = c->my - area.y; }
    else { grip.x += pos; grip.w = bar; mouse = c->mx - area.x; }
    if (axis == LG_VERTICAL && c->nav_show && c->nav_id == id &&
        (c->key_pressed[LG_KEY_DOWN] || c->key_pressed[LG_KEY_UP])) c->nav_req = 0;
    lg__widget(id, grip, &hover, &held);
    if (c->item_pressed) c->grab_x = mouse - pos;
    else if (held) pos = mouse - c->grab_x;
    if (lg__ax_take(id, LG_ACCESS_SET_VALUE, &requested, NULL) && requested == requested) pos = requested;
    if (c->nav_show && c->nav_id == id)
        pos += 8 * (float)(c->key_pressed[axis == LG_VERTICAL ? LG_KEY_DOWN : LG_KEY_RIGHT] -
                          c->key_pressed[axis == LG_VERTICAL ? LG_KEY_UP : LG_KEY_LEFT]);
    pos = lg__clamp(pos, lo, hi);
    if (axis == LG_VERTICAL) { grip.y = area.y + pos; a.h = pos; b.y += pos + bar; b.h -= pos + bar; }
    else { grip.x = area.x + pos; a.w = pos; b.x += pos + bar; b.w -= pos + bar; }
    lg__fillr(grip, lg__col(held || hover ? LG_COL_ACCENT : LG_COL_SEPARATOR));
    lg__ax_add(LG_ROLE_SPLITTER, id, grip, name, lg__label_end(name), LG_ACCESS_FOCUSABLE);
    lg_access_value(pos, lo, hi, NULL);
    if (c->ax_on && c->ax_last >= 0) c->ax[c->ax_last].step = 8;
    lg__ring(grip);
    c->item_rect = grip;
    if (first) *first = a;
    if (second) *second = b;
    if (pos == *first_size) return 0;
    *first_size = pos;
    lg_request_frame();
    return 1;
}
LGDEF int lg_splitter(const char *name, lg_rect area, int axis, float *first_size, float first_min, float second_min,
                      lg_rect *first, lg_rect *second) {
    int result;
    lg__im_begin(LG__CSS_SPLITTER, lg__id(name), name, 0, 0);
    result = lg__splitter(name, area, axis, first_size, first_min, second_min, first, second);
    lg__im_end(0);
    return result;
}

LGDEF void lg_begin_toolbar(const char *name) {
    lg__layout *lay;
    lg__im_begin(LG__CSS_TOOLBAR, lg__id(name), name, 0, 0);
    lay = &lg__c.box->lay;
    lg_access_begin_group(LG_ROLE_TOOLBAR, name, lg__next_x(), lay->cy, lg_available_width(),
                          lg__line_h() + 2 * lg__c.style.padding_y);
    lg_push_id_str(name);
    lg__im_mark((const void *)(size_t)(0x10000 + lg__c.nids));
}
LGDEF int lg_toolbar_button(const char *label) {
    int clicked = lg_button(label);
    lg_same_line();
    return clicked;
}
LGDEF void lg_toolbar_separator(void) {
    lg__rect r;
    lg__im_begin(LG_NODE_SEPARATOR, 0, 0, 0, 0);
    r = lg__place(1, lg__line_h());
    lg__fill(r, lg__col(LG_COL_SEPARATOR));
    lg__im_end(0);
    lg_same_line();
}
LGDEF void lg_end_toolbar(void) {
    lg__im_close((const void *)(size_t)(0x10000 + lg__c.nids));
    lg__c.box->lay.same_line = 0;
    lg_pop_id();
    lg_access_end_group();
}

LGDEF int lg_virtual_list_begin(const char *name, int count, float row_height, float w, float h, int *first, int *end) {
    lg__ctx *c = &lg__c;
    lg__box *b;
    unsigned int id;
    float view, scroll, total, bottom, top;
    lg__rect clip;
    int lo, hi;
    if (!c->box || !name || count < 0 || !(row_height >= 1 && row_height <= 1e6f) ||
        (double)count * row_height > 1e9 || c->nids >= LOGUIA_ID_STACK || c->nclips > LOGUIA_CLIP_STACK - 2 ||
        !(w >= -1e6f && w <= 1e6f && h >= -1e6f && h <= 1e6f)) { c->next_class[0] = 0; return 0; }
    id = lg__id(name);
    b = lg__box_slot(id);
    if (!b || (b->id == id && b->last_frame == c->frame)) { c->next_class[0] = 0; return 0; }
    total = row_height * (float)count;
    if (b->id == id) b->content_h = total;
    lg__im_begin(LG__CSS_LIST, id, name, &w, &h);
    lg__begin_panel(id, name, w, h, 0);
    lg__im_mark(c->box);             /* lg_end_panel closes it */
    b = c->box;
    b->row_height = row_height; b->row_count = count;
    view = lg__max(0, b->inner.h - 2 * b->pad);
    scroll = lg__clamp(b->scroll, 0, lg__max(0, total - view));
    b->lay.cy += b->scroll - scroll;
    b->scroll = scroll;
    clip = lg__seen();
    top = b->inner.y + b->pad;
    lo = (int)(lg__min(total, scroll + lg__clamp(clip.y - top, 0, view)) / row_height);
    bottom = lg__min(total, scroll + lg__clamp(clip.y + clip.h - top, 0, view)) / row_height;
    hi = (int)bottom + (bottom > (float)(int)bottom);
    if (clip.w <= 0 || clip.h <= 0 || view <= 0) hi = lo;
    if (lo > count) lo = count;
    if (hi > count) hi = count;
    if (first) *first = lo;
    if (end) *end = hi;
    return 1;
}
LGDEF void lg_virtual_list_row(int row) {
    lg__box *b = lg__c.box;
    LOGUIA_ASSERT(b && b->row_height > 0 && row >= 0 && row < b->row_count);
    lg_set_cursor(b->lay.x0, b->inner.y + b->pad - b->scroll + (float)row * b->row_height);
}
LGDEF void lg_virtual_list_end(void) {
    lg__box *b = lg__c.box;
    LOGUIA_ASSERT(b && b->row_height > 0);
    b->lay.max_y = b->inner.y + b->pad - b->scroll + b->row_height * (float)b->row_count;
    b->row_height = 0;
    lg__c.has_next_pos = 0;
    lg_end_panel();
}

LGDEF int lg_list_view(const char *name, int count, int *selected, lg_list_text text, void *user, float w, float h) {
    lg__ctx *c = &lg__c;
    lg__box *b;
    float rh = lg__line_h() + 2 * lg__c.style.padding_y + lg__c.style.spacing_y;
    float jump = -1;
    int lo, hi, row, old, moved = 0;
    if (!selected || !text || !lg_virtual_list_begin(name, count, rh, w, h, &lo, &hi)) return 0;
    b = c->box;
    if (c->ax_on && c->ax_last >= 0) c->ax[c->ax_last].role = LG_ROLE_LIST;
    old = *selected;
    if (*selected < -1 || *selected >= count) *selected = -1;
    for (row = lo; row < hi; row++) {
        const char *label = text(row, user);
        unsigned int id = lg__hash(&row, (int)sizeof row, lg__seed());
        if (!moved && c->nav_show && c->nav_id == id && !c->focus && !c->npopups) {
            int step = (int)(c->key_pressed[LG_KEY_DOWN] != 0) - (int)(c->key_pressed[LG_KEY_UP] != 0);
            if (step) {
                int next = row + step;
                c->nav_req = c->nav_take = 0;
                moved = 1;
                if (next >= 0 && next < count) {
                    if (next < lo) jump = (float)next * rh;
                    if (next >= hi) jump = (float)(next + 1) * rh - (b->inner.h - 2 * b->pad);
                    c->nav_id = lg__hash(&next, (int)sizeof next, lg__seed());
                    *selected = next;
                    lg_request_frame();
                }
            }
        }
        lg_virtual_list_row(row);
        if (lg__selectable(id, label ? label : "", row == *selected)) *selected = row;
    }
    if (jump >= 0) b->scroll = jump;
    lg_virtual_list_end();
    return *selected != old;
}
