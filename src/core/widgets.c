/* ---------------------------------------------------------------- widgets */

/* text after a field or a slider: "the label" */
static void lg__label_after(lg__rect r, const char *label) {
    const char *e = lg__label_end(label);
    if (e > label) lg__text(r.x + r.w + lg__c.style.spacing_x, r.y + lg__floor((r.h - lg__line_h()) / 2), label, e, lg__col(LG_COL_TEXT));
}
/* fields leave room on the right for their label, when they have one */
static float lg__field_width(const char *label) {
    const char *e = lg__label_end(label);
    float avail = lg_available_width();
    if (lg__c.next_w != 0 || e == label) return lg__width(0);
    return lg__max(40, lg__min(avail * 0.65f, avail - lg__text_w(label, e) - lg__c.style.spacing_x));
}

static int lg__button(unsigned int id, const char *label) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    float tw = lg__text_w(label, e);
    lg__rect r = lg__place(lg__width(tw + 2 * s->padding_x), lg__line_h() + 2 * s->padding_y);
    int hov, held, clicked = lg__widget(id, r, &hov, &held), down = held && hov;
    float hot = lg__hot(id, hov || held), sink = down ? s->material.press : 0;
    lg__ax_add(LG_ROLE_BUTTON, id, r, label, e, LG_ACCESS_FOCUSABLE | (down ? LG_ACCESS_PRESSED : 0));
    if (!lg__paint(LG_PART_BUTTON, r, hot, down, lg__c.nav_show && lg__c.nav_id == id, 0, 0, 0))
        lg__raised(r, down ? lg__col(LG_COL_BUTTON_ACTIVE) : lg_mix(lg__col(LG_COL_BUTTON), lg__col(LG_COL_BUTTON_HOVER), hot),
                   lg__part_round(r.h), down);
    lg__push_clip(r);
    lg__text(r.x + lg__max(s->padding_x, (r.w - tw) / 2), r.y + lg__floor((r.h - lg__line_h()) / 2) + sink, label, e, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__ring(r);
    return clicked;
}
LGDEF int lg_button(const char *label) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_BUTTON, id, label, 0, 0);
    result = lg__button(id, label);
    lg__im_end(0);
    return result;
}

static int lg__checkbox(unsigned int id, const char *label, int *value) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    float size = lg__line_h(), rad = lg__min(s->rounding, 3);
    lg__rect r = lg__place(size + (e > label ? s->spacing_x + lg__text_w(label, e) : 0), size), box = lg__r(r.x, r.y, size, size);
    int hov, clicked = lg__widget(id, r, &hov, 0);
    float hot = lg__hot(id, hov);
    if (clicked) *value = !*value;
    lg__ax_add(LG_ROLE_CHECKBOX, id, r, label, e, LG_ACCESS_FOCUSABLE | LG_ACCESS_CHECKABLE | (*value ? LG_ACCESS_CHECKED : 0));
    if (!lg__paint(LG_PART_CHECKBOX, box, hot, 0, lg__c.nav_show && lg__c.nav_id == id, *value, 0, (float)*value)) {
        lg__sunken(box, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), hot), rad);
        lg__field_edge(box, rad, lg_mix(lg__col(LG_COL_BORDER), lg__col(LG_COL_ACCENT), hot));
        if (*value) lg__icon(0x2713, box.x, box.y, size, lg__col(LG_COL_ACCENT));
    }
    lg__text(r.x + size + s->spacing_x, r.y, label, e, lg__col(LG_COL_TEXT));
    lg__ring(box);
    return clicked;
}
LGDEF int lg_checkbox(const char *label, int *value) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_CHECKBOX, id, label, 0, 0);
    result = lg__checkbox(id, label, value);
    lg__im_end(*value != 0);
    return result;
}

static int lg__edit(unsigned int id, const char *label, char *buf, int cap, int flags, float pw, float ph, const lg__rect *at);

/* numbers to text and back, without <stdio.h> */
static int lg__itoa(unsigned int v, char *out) {
    char tmp[12];
    int n = 0, len = 0;
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v > 0);
    while (n > 0) out[len++] = tmp[--n];
    out[len] = 0;
    return len;
}
static int lg__itoa_signed(int v, char *out) {
    int n = v < 0;
    if (n) out[0] = '-';
    return n + lg__itoa(v < 0 ? 0u - (unsigned int)v : (unsigned int)v, out + n);
}
static int lg__ftoa(float v, int decimals, char *out) {
    unsigned int scale = 1, whole, i;
    double a = v < 0 ? -(double)v : (double)v;
    int n = 0, d;
    for (d = 0; d < decimals; d++) scale *= 10;
    a = a * scale + 0.5;
    if (!(a < 4e9)) a = 4e9;
    whole = (unsigned int)a;
    if (v < 0 && whole) out[n++] = '-';
    n += lg__itoa(whole / scale, out + n);
    if (decimals) {
        out[n++] = '.';
        for (i = scale / 10; i > 0; i /= 10) out[n++] = (char)('0' + whole / i % 10);
    }
    out[n] = 0;
    return n;
}
static float lg__atof(const char *s) {
    float v = 0, f = 0.1f;
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    for (; *s >= '0' && *s <= '9'; s++) v = v * 10 + (float)(*s - '0');
    if (*s == '.' || *s == ',') for (s++; *s >= '0' && *s <= '9'; s++, f *= 0.1f) v += (float)(*s - '0') * f;
    return neg ? -v : v;
}

static int lg__slider(unsigned int id, const char *label, float *value, float lo, float hi, int whole) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__rect r = lg__place(lg__field_width(label), lg__line_h() + 2 * s->padding_y), knob;
    float grab = 8, in = 2, span = r.w - 2 * in - grab, t, old = *value, tw;
    int hov, held, clicked, n;
    char buf[32];

    if (c->nax_do && lg__ax_take(id, LG_ACCESS_SET_VALUE, &t, 0)) {     /* a screen reader set it */
        if (whole) t = lg__floor(t + 0.5f);
        *value = lo < hi ? lg__clamp(t, lo, hi) : lg__clamp(t, hi, lo);
    }
    if (c->num_id == id) {          /* the number is being typed: the slider is a text field for now */
        int fresh = c->num_frame == c->frame - 1, shown = 0, cancel = !c->num[0];
        if (fresh && c->focus == id) {
            lg__edit(id, label, c->num, (int)sizeof c->num, 0, 0, 0, &r);
            lg__label_after(r, label);
            c->num_frame = c->frame;
            if (c->focus == id) return 0;
            cancel = c->key_pressed[LG_KEY_ESCAPE] || !c->num[0];
            shown = 1;
        }
        c->num_id = 0;              /* Enter, Tab or a click somewhere else: the number is taken. Escape: it is not */
        if (fresh && !cancel) {
            float v = lg__atof(c->num);
            if (whole) v = lg__floor(v + 0.5f);
            *value = lo < hi ? lg__clamp(v, lo, hi) : lg__clamp(v, hi, lo);
        }
        if (shown) return *value != old;
    }

    clicked = lg__widget(id, r, &hov, &held);
    n = lg__ftoa(*value, whole ? 0 : 2, buf);
    tw = lg__text_w(buf, buf + n);
    /* a press on the number waits: a click types a number, a drag slides as usual */
    if (c->item_pressed) c->num_wait = lg__in(lg__r(r.x + (r.w - tw) / 2 - 4, r.y, tw + 8, r.h), c->mx, c->my) ? id : 0;
    if (c->num_wait == id && held && lg__far(3)) c->num_wait = 0;
    if (c->item_key || (clicked && c->num_wait == id)) {
        memcpy(c->num, buf, (size_t)n + 1);
        c->num_id = id; c->num_frame = c->frame; c->num_wait = 0;
        c->focus = id; c->focus_seen = c->focus_keep = 1;
        c->edit_multi = 0; c->edit_scroll = 0; c->sel = 0; c->caret = n;      /* everything selected: typing replaces it */
    } else if (held && c->num_wait != id && span > 0) {
        t = lg__clamp((c->mx - r.x - in - grab / 2) / span, 0, 1);
        *value = lo + t * (hi - lo);
        if (whole) *value = lg__floor(*value + 0.5f);
    }
    if (c->nav_show && c->nav_id == id) {       /* the arrow keys move it by a hundredth, or by one */
        float step = whole ? (hi > lo ? 1.0f : -1.0f) : (hi - lo) / 100;
        *value += step * (float)(c->key_pressed[LG_KEY_RIGHT] - c->key_pressed[LG_KEY_LEFT]);
        *value = lo < hi ? lg__clamp(*value, lo, hi) : lg__clamp(*value, hi, lo);
    }
    t = hi != lo ? lg__clamp((*value - lo) / (hi - lo), 0, 1) : 0;
    /* the handle stays inside the frame, so its corners never stick out of the frame's round ones */
    knob = lg__r(r.x + in + lg__floor(t * lg__max(span, 0)), r.y + in, grab, r.h - 2 * in);
    if (!lg__paint(LG_PART_SLIDER, r, lg__hot(id, hov || held), held, c->nav_show && c->nav_id == id, 0, 0, t)) {
        lg__sunken(r, lg__col(hov || held ? LG_COL_FRAME_HOVER : LG_COL_FRAME), s->rounding);
        if (s->material.bevel < 2)
            lg__fill_round(lg__r(r.x, r.y, knob.x + grab / 2 - r.x, r.h), (lg__col(LG_COL_ACCENT) & 0xFFFFFF00u) | 0x50, s->rounding, 9);   /* the filled part, see-through */
        lg__field_edge(r, s->rounding, lg__col(held ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    if (lg__paint(LG_PART_SLIDER_KNOB, knob, lg__hot(id, hov || held), held, c->nav_show && c->nav_id == id, 0, 0, t)) ;
    else if (s->material.bevel > 1)             /* a grey block, raised like a button */
        lg__raised_lift(lg__r(knob.x - 2, r.y, knob.w + 4, r.h), lg__col(held ? LG_COL_BUTTON_ACTIVE : hov ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON), 0, 0, 0);
    else if (s->material.bevel || (s->material.sheen_top & 255) || (s->material.highlight & 255))
        lg__raised_lift(knob, lg__col(LG_COL_ACCENT), lg__max(0, s->rounding - in), held, 0);
    else
        lg__fill_round(knob, lg__col(LG_COL_ACCENT), lg__max(0, s->rounding - in), 15);
    n = lg__ftoa(*value, whole ? 0 : 2, buf);
    if (lg__ax_add(LG_ROLE_SLIDER, id, r, label, lg__label_end(label), LG_ACCESS_FOCUSABLE) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->value = *value; a->min = lo < hi ? lo : hi; a->max = lo < hi ? hi : lo;
        a->step = whole ? 1 : (a->max - a->min) / 100;
        lg__ax_set_text(c->ax_last, 2, buf, buf + n);
    }
    lg__push_clip(r);
    lg__text(r.x + (r.w - lg__text_w(buf, buf + n)) / 2, r.y + s->padding_y, buf, buf + n, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__label_after(r, label);
    lg__ring(r);
    return *value != old;
}
LGDEF int lg_slider(const char *label, float *value, float lo, float hi) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_SLIDER, id, label, 0, 0);
    result = lg__slider(id, label, value, lo, hi, 0);
    lg__im_end(0);
    return result;
}
LGDEF int lg_slider_int(const char *label, int *value, int lo, int hi) {
    float v = (float)*value;
    unsigned int id = lg__id(label);
    int changed;
    lg__im_begin(LG_NODE_SLIDER, id, label, 0, 0);
    changed = lg__slider(id, label, &v, (float)lo, (float)hi, 1);
    lg__im_end(0);
    *value = (int)v;
    return changed;
}

static void lg__progress(unsigned int id, float fraction, const char *text) {
    lg_style *s = &lg__c.style;
    lg__rect r = lg__place(lg__width(0), lg__line_h() + 2 * s->padding_y);
    if (lg__ax_add(LG_ROLE_PROGRESS, id, r, 0, 0, 0) >= 0) {
        lg__c.ax[lg__c.ax_last].value = lg__clamp(fraction, 0, 1); lg__c.ax[lg__c.ax_last].max = 1;
        if (text) lg__ax_set_text(lg__c.ax_last, 2, text, 0);
    }
    if (!lg__paint(LG_PART_PROGRESS, r, 0, 0, 0, 0, 0, lg__clamp(fraction, 0, 1))) {
        lg__sunken(r, lg__col(LG_COL_FRAME), lg__part_round(r.h));
        lg__field_edge(r, lg__part_round(r.h), lg__col(LG_COL_BORDER));
    }
    if (fraction > 0) {
        lg__rect done = lg__r(r.x, r.y, lg__max(lg__floor(r.w * lg__clamp(fraction, 0, 1)), lg__min(r.w, 2 * lg__part_round(r.h))), r.h);
        if (!lg__paint(LG_PART_PROGRESS_FILL, done, 0, 0, 0, 0, 0, lg__clamp(fraction, 0, 1)))
            lg__raised_lift(done, lg__col(LG_COL_ACCENT), lg__part_round(r.h), 0, 0);
    }
    if (text) {
        float tx = r.x + (r.w - lg_text_width(text)) / 2, filled = r.w * lg__clamp(fraction, 0, 1);
        lg__push_clip(lg__r(r.x + filled, r.y, r.w - filled, r.h));
        lg__text(tx, r.y + s->padding_y, text, text + strlen(text), lg__col(LG_COL_TEXT));
        lg__pop_clip();
        lg__push_clip(lg__r(r.x, r.y, filled, r.h));     /* over the fill: whichever of the two text colours stands out more on it */
        lg__text(tx, r.y + s->padding_y, text, text + strlen(text), lg__on(lg__col(LG_COL_ACCENT)));
        lg__pop_clip();
    }
}
LGDEF void lg_progress(float fraction, const char *text) {
    lg__im_begin(LG_NODE_PROGRESS, 0, text, 0, 0);
    lg__progress(0, fraction, text);
    lg__im_end(0);
}

LGDEF void lg_image(void *texture, float w, float h) {
    lg__rect r;
    lg__im_begin(LG__CSS_IMAGE, 0, 0, 0, 0);
    r = lg__place(w, h);
    lg__ax_add(LG_ROLE_IMAGE, 0, r, 0, 0, 0);
    lg__quad(r.x, r.y, r.w, r.h, 0, 0, 1, 1, 0xFFFFFFFF, texture);
    lg__im_end(0);
}

/* a full-width row: used by selectables, tree nodes and headers. natural: the width it really
   needs, which is what a popup sizes itself by */
static lg__rect lg__row(unsigned int id, float natural, int selected, int base_col, int *hov, int *clicked) {
    lg__layout *l = &lg__c.box->lay;
    lg__rect r;
    float max_x = l->max_x;
    l->same_line = 0;
    r = lg__place(l->x1 - l->x0 - l->indent, lg__line_h() + lg__c.style.padding_y);
    l->max_x = lg__max(max_x, r.x + natural);
    *clicked = lg__widget(id, r, hov, 0);
    if (selected < 0) selected = lg__c.style.material.menu_lit && *hov;      /* a menu row, lit like a selected one if the look says so */
    if (base_col >= 0) lg__fillr(r, lg__col(base_col));
    if (selected) lg__fillr(r, lg__col(LG_COL_SELECTED));
    else if (*hov) lg__fillr(r, lg__col(LG_COL_HOVER));
    lg__c.row_lit = selected != 0;
    return r;
}
/* the colour of text on the last row */
static unsigned int lg__row_text(void) { return lg__col(lg__c.row_lit ? LG_COL_SELECTED_TEXT : LG_COL_TEXT); }

static int lg__ax_expand_popup(unsigned int id, unsigned int popup, int open, float x, float y, float width) {
    float requested;
    if (!lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) return 0;
    if (requested && !open) lg__open_popup(popup, x, y, width);
    if (!requested && open) lg__close_popups(lg__c.pdepth);
    return 1;
}

static int lg__selectable(unsigned int id, const char *label, int selected) {
    lg_style *s = &lg__c.style;
    const char *e = lg__label_end(label);
    int hov, clicked;
    int in_menu = lg__ax_parent_role() == LG_ROLE_MENU || lg__ax_parent_role() == LG_ROLE_POPUP;
    lg__rect r = lg__row(id, lg__text_w(label, e) + 2 * s->padding_x, selected ? 1 : in_menu ? -1 : 0, -1, &hov, &clicked);
    lg__ax_add(in_menu ? LG_ROLE_MENU_ITEM : LG_ROLE_LIST_ITEM, lg__c.item_id, r, label, e,
               LG_ACCESS_FOCUSABLE | (in_menu ? 0 : LG_ACCESS_SELECTABLE) | (selected ? LG_ACCESS_SELECTED : 0));
    lg__push_clip(r);
    lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
    lg__pop_clip();
    lg__ring(r);
    if (clicked && lg__c.win && lg__c.win->is_popup) lg_close_popup();       /* picking from a menu closes it */
    return clicked;
}
LGDEF int lg_selectable(const char *label, int selected) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(LG_NODE_SELECTABLE, id, label, 0, 0);
    result = lg__selectable(id, label, selected);
    lg__im_end(selected);
    return result;
}

LGDEF int lg_begin_menu_bar(void) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__box *b;
    lg__rect strip;
    float h = lg__line_h() + 2 * s->padding_y;
    LOGUIA_ASSERT(!c->in_bar && "lg_begin_menu_bar inside a menu bar");
    c->main_bar = !c->box;
    lg__im_begin(LG__CSS_MENUBAR, 0, 0, 0, 0);
    if (c->main_bar) {          /* the main menu bar is a window that is nothing but its bar */
        lg__begin_window(0, "##mainmenu", 0, 0, 0, h, LG_WINDOW_NO_TITLE | LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE | LG_WINDOW_NO_SCROLL | LG_WINDOW_NO_BACKGROUND | LG__WINDOW_BAR);
        c->bar_frame = c->frame; c->bar_h = h;
    }
    b = c->box;
    LOGUIA_ASSERT(b->is_window && !b->is_popup && "a menu bar goes right after lg_begin, not into a panel or a popup");
    b->bar = c->frame;          /* the window keeps room for the bar from the next frame on */
    if (b->bar_h <= 0 || b->hidden) { lg__im_end(0); return 0; }
    strip = lg__r(b->inner.x, b->bar_y, b->inner.w, b->bar_h);
    c->bar_lay = b->lay;
    lg__push_clip_raw(strip);
    if (c->style.material.bevel > 1) lg__fill(strip, lg__col(LG_COL_WINDOW));      /* the bar is part of the window's face */
    else {
        lg__fill(strip, lg__col(LG_COL_TITLE));
        lg__fill(lg__r(strip.x, strip.y + strip.h - 1, strip.w, 1), lg__col(LG_COL_BORDER));
    }
    memset(&b->lay, 0, sizeof b->lay);
    b->lay.x0 = b->lay.max_x = strip.x; b->lay.x1 = strip.x + strip.w;
    b->lay.cy = b->lay.max_y = strip.y;
    c->in_bar = 1;
    c->ax_bar_mark = c->nax_stack;
    if (!c->main_bar) lg__ax_push(lg__ax_add(LG_ROLE_MENU_BAR, lg__hash("#menubar", 8, b->id), strip, 0, 0, 0));
    lg__im_mark(&c->bar_lay);
    return 1;
}
LGDEF void lg_end_menu_bar(void) {
    lg__ctx *c = &lg__c;
    LOGUIA_ASSERT(c->in_bar && c->box && !c->box->is_popup && "lg_end_menu_bar without lg_begin_menu_bar (or a menu was left open)");
    c->box->lay = c->bar_lay;
    lg__pop_clip();
    lg__ax_pop_to(c->ax_bar_mark);
    c->in_bar = 0;
    if (c->main_bar) lg_end();
    c->main_bar = 0;
    lg__im_close(&c->bar_lay);
}
LGDEF int lg_begin_menu(const char *label) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *e = lg__label_end(label);
    unsigned int id = lg__id(label), pid = lg__hash("#popup", 6, id);
    float tw;
    int hov, clicked, open = lg__popup_is_open(pid);
    lg__rect r;
    lg__im_begin(LG__CSS_MENU, id, label, 0, 0);
    tw = lg__text_w(label, e);
    LOGUIA_ASSERT(c->box && "menus go into a menu bar or a popup");
    if (c->in_bar && !c->box->is_popup) {           /* in the bar: a word that opens the menu under it */
        lg__layout *l = &c->box->lay;
        float gap = s->spacing_x;
        s->spacing_x = 0;
        if (l->has_item) l->same_line = 1;
        r = lg__place(tw + 2 * s->padding_x, c->box->bar_h - 1);
        s->spacing_x = gap;
        lg__widget(id, r, &hov, 0);
        if (open) lg__fill(r, lg__col(LG_COL_SELECTED));
        else if (hov) lg__fill(r, lg__col(LG_COL_HOVER));
        lg__text(r.x + s->padding_x, r.y + s->padding_y, label, e, lg__col(open ? LG_COL_SELECTED_TEXT : LG_COL_TEXT));
        lg__ring(r);
        /* a press opens it (a press on an open one has just closed it); with a menu open, moving over the next word is enough */
        if (lg__ax_expand_popup(id, pid, open, r.x, r.y + r.h + 1, 0)) {
            if (lg__popup_is_open(pid)) c->menu_pid = pid;
        } else if (((c->item_pressed || c->item_key) && !open && c->popup_closed != pid) ||
                   (hov && !open && lg__popup_is_open(c->menu_pid))) {
            lg__open_popup(pid, r.x, r.y + r.h + 1, 0);
            c->menu_pid = pid;
        }
    } else {                                        /* in a menu: a row with an arrow, the menu opens beside it */
        r = lg__row(id, tw + 2 * s->padding_x + lg__line_h(), open ? 1 : -1, -1, &hov, &clicked);
        lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
        lg__icon(0x25B6, r.x + r.w - r.h, r.y, r.h, c->row_lit ? lg__row_text() : lg__col(LG_COL_TEXT_DIM));
        lg__ring(r);
        if (!lg__ax_expand_popup(id, pid, open, r.x + r.w + 2, r.y - s->padding_y - 2, 0) &&
            (hov || clicked) && !open) lg__open_popup(pid, r.x + r.w + 2, r.y - s->padding_y - 2, 0);
    }
    open = lg__popup_is_open(pid);
    c->ax_popup_owner = lg__ax_add(LG_ROLE_MENU, id, r, label, e,
                                   LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | LG_ACCESS_HAS_POPUP | (open ? LG_ACCESS_EXPANDED : 0));
    lg__im_end(open);
    return lg__styled_popup(pid, label);
}
LGDEF void lg_end_menu(void) { lg_end_popup(); }
static int lg__menu_item(const char *label, const char *shortcut, int checked) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    const char *e = lg__label_end(label);
    float sw = shortcut ? lg_text_width(shortcut) : 0, mark = lg__line_h(), x;
    int hov, clicked;
    lg__rect r = lg__row(lg__id(label), lg__text_w(label, e) + 2 * s->padding_x + (sw > 0 ? sw + 2 * s->padding_x : 0) + (checked ? mark : 0), -1, -1, &hov, &clicked);
    x = r.x + r.w - s->padding_x;
    if (lg__ax_add(checked ? LG_ROLE_CHECK_MENU_ITEM : LG_ROLE_MENU_ITEM, c->item_id, r, label, e,
                   LG_ACCESS_FOCUSABLE | (checked ? LG_ACCESS_CHECKABLE | LG_ACCESS_CHECKED : 0)) >= 0 && shortcut)
        lg__ax_set_text(c->ax_last, 3, shortcut, 0);
    lg__text(r.x + s->padding_x, r.y + lg__floor(s->padding_y / 2), label, e, lg__row_text());
    if (checked) { x -= mark; lg__icon(0x2713, x, r.y + (r.h - mark) / 2, mark, c->row_lit ? lg__row_text() : lg__col(LG_COL_ACCENT)); }
    if (shortcut) lg__text(x - sw, r.y + lg__floor(s->padding_y / 2), shortcut, shortcut + strlen(shortcut), c->row_lit ? lg__row_text() : lg__col(LG_COL_TEXT_DIM));
    lg__ring(r);
    if (hov && c->npopups > c->pdepth) lg__close_popups(c->pdepth);     /* a menu that was open beside another row closes */
    if (clicked) lg__close_popups(0);                                   /* picking closes the whole menu */
    return clicked;
}
LGDEF int lg_menu_item(const char *label, const char *shortcut, int checked) {
    int result;
    lg__im_begin(LG__CSS_MENUITEM, lg__id(label), label, 0, 0);
    result = lg__menu_item(label, shortcut, checked);
    lg__im_end(checked);
    return result;
}

static int lg__tree_begin(unsigned int id, const char *label, int flags, int *open) {
    lg__ctx *c = &lg__c;
    const char *e = lg__label_end(label);
    int leaf = flags & LG_TREE_LEAF, hov, clicked;
    float size = lg__line_h() + c->style.padding_y;
    float requested;
    lg__rect r = lg__row(id, size + 2 + lg__text_w(label, e) + c->style.padding_x, flags & LG_TREE_SELECTED, -1, &hov, &clicked);
    if (clicked && !leaf && (c->item_key || !(flags & LG_TREE_OPEN_ON_ARROW) || c->mx < r.x + size)) *open = !*open;
    if (!leaf && c->nav_show && c->nav_id == id) {      /* Right opens, Left closes */
        if (c->key_pressed[LG_KEY_RIGHT]) *open = 1;
        if (c->key_pressed[LG_KEY_LEFT]) *open = 0;
    }
    if (!leaf && lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) *open = requested != 0;
    if (lg__ax_add(LG_ROLE_TREE_ITEM, id, r, label, e, LG_ACCESS_FOCUSABLE |
                   ((flags & LG_TREE_SELECTED) ? LG_ACCESS_SELECTABLE | LG_ACCESS_SELECTED : 0) |
                   (leaf ? 0 : LG_ACCESS_EXPANDABLE | (*open ? LG_ACCESS_EXPANDED : 0))) >= 0) {
        lg_access_node *a = &c->ax[c->ax_last];
        a->level = a->parent >= 0 && c->ax[a->parent].role == LG_ROLE_TREE_ITEM ? c->ax[a->parent].level + 1 : 1;
    }
    if (leaf) lg__fill(lg__r(r.x + lg__floor(size / 2) - 2, r.y + lg__floor(size / 2) - 2, 4, 4), lg__col(LG_COL_TEXT_DIM));
    else lg__icon(*open ? 0x25BC : 0x25B6, r.x, r.y, size, lg__col(LG_COL_TEXT_DIM));
    lg__push_clip(r);
    lg__text(r.x + size + 2, r.y + lg__floor(c->style.padding_y / 2), label, e, lg__row_text());
    lg__pop_clip();
    lg__ring(r);
    if (leaf || !*open) return 0;
    lg_indent(0);
    lg__push(id);
    lg__ax_push(c->ax_last);            /* its children are inside it */
    return 1;
}
LGDEF int lg_tree_begin(const char *label, int flags) {
    unsigned int id = lg__id(label);
    int *open = lg__state(id, (flags & LG_TREE_DEFAULT_OPEN) != 0), result;
    lg__im_begin(LG_NODE_TREE, id, label, 0, 0);
    result = lg__tree_begin(id, label, flags, open);
    if (result) lg__im_mark((const void *)(size_t)lg__c.nids);
    else lg__im_end(0);
    return result;
}
LGDEF void lg_tree_end(void) { lg__im_close((const void *)(size_t)lg__c.nids); lg_unindent(0); lg_pop_id(); lg__ax_pop_to(lg__c.nax_stack - 1); }

static int lg__header(const char *label, int default_open) {
    const char *e = lg__label_end(label);
    unsigned int id = lg__id(label);
    int hov, clicked, *open = lg__state(id, default_open);
    float size = lg__line_h() + lg__c.style.padding_y;
    float requested;
    lg__rect r = lg__row(id, size + 2 + lg__text_w(label, e) + lg__c.style.padding_x, 0, LG_COL_BUTTON, &hov, &clicked);
    if (clicked) *open = !*open;
    if (lg__ax_take(id, LG_ACCESS_SET_EXPANDED, &requested, 0)) *open = requested != 0;
    lg__ax_add(LG_ROLE_EXPANDER, id, r, label, e, LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | (*open ? LG_ACCESS_EXPANDED : 0));
    lg__icon(*open ? 0x25BC : 0x25B6, r.x, r.y, r.h, lg__col(LG_COL_TEXT));
    lg__push_clip(r);
    lg__text(r.x + r.h + 2, r.y + lg__floor(lg__c.style.padding_y / 2), label, e, lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__ring(r);
    return *open;
}
LGDEF int lg_header(const char *label, int default_open) {
    int open;
    lg__im_begin(LG__CSS_HEADER, lg__id(label), label, 0, 0);
    open = lg__header(label, default_open);
    lg__im_end(open);
    return open;
}

LGDEF int lg_begin_combo(const char *label, const char *preview) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    unsigned int id = lg__id(label), pid = lg__hash("#popup", 6, id);
    lg__rect r;
    int hov, open = lg__popup_is_open(pid), pressed;
    lg__im_begin(LG__CSS_COMBO, id, label, 0, 0);
    r = lg__place(lg__field_width(label), lg__line_h() + 2 * s->padding_y);
    lg__widget(id, r, &hov, 0);
    pressed = c->item_pressed || c->item_key;
    if (!lg__paint(LG_PART_COMBO, r, lg__hot(id, hov || open), 0, c->nav_show && c->nav_id == id, 0, open ? 1.0f : 0.0f, 0)) {
        lg__sunken(r, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), lg__hot(id, hov || open)), lg__part_round(r.h));
        lg__field_edge(r, lg__part_round(r.h), lg__col(open ? LG_COL_ACCENT : LG_COL_BORDER));
    }
    lg__push_clip(lg__r(r.x, r.y, r.w - r.h, r.h));
    lg__text(r.x + s->padding_x, r.y + s->padding_y, preview, preview + strlen(preview), lg__col(LG_COL_TEXT));
    lg__pop_clip();
    lg__icon(0x25BC, r.x + r.w - r.h, r.y, r.h, lg__col(LG_COL_TEXT_DIM));
    lg__label_after(r, label);
    lg__ring(r);
    /* a press on the field of an open list has just closed it (a click outside the popup): leave it closed */
    if (!lg__ax_expand_popup(id, pid, open, r.x, r.y + r.h + 2, r.w) &&
        pressed && !open && c->popup_closed != pid) lg__open_popup(pid, r.x, r.y + r.h + 2, r.w);
    open = lg__popup_is_open(pid);
    c->ax_popup_owner = lg__ax_add(LG_ROLE_COMBO_BOX, id, r, label, lg__label_end(label),
                                   LG_ACCESS_FOCUSABLE | LG_ACCESS_EXPANDABLE | LG_ACCESS_HAS_POPUP | (open ? LG_ACCESS_EXPANDED : 0));
    lg__ax_set_text(c->ax_popup_owner, 2, preview, 0);
    lg__im_end(0);
    return lg__styled_popup(pid, label);
}
LGDEF int lg_combo(const char *label, int *current, const char *const *items, int count) {
    int i, changed = 0;
    if (!lg_begin_combo(label, *current >= 0 && *current < count ? items[*current] : "")) return 0;
    for (i = 0; i < count; i++) {
        lg_push_id(i);
        if (lg_selectable(items[i], i == *current) && i != *current) { *current = i; changed = 1; }
        lg_pop_id();
    }
    lg_end_popup();
    return changed;
}

static int lg__tabs(const char *name, const char *const *labels, int count, int *current) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__layout *l = &c->box->lay;
    float gap = s->spacing_x, h = lg__line_h() + 2 * s->padding_y;
    int i, changed = 0, hov;
    lg_push_id_str(name);
    l->same_line = 0;
    s->spacing_x = 2;
    c->ax_tabs_mark = c->nax_stack;
    lg__ax_push(lg__ax_add(LG_ROLE_TAB_LIST, lg__seed(), lg__r(l->x0 + l->indent, l->cy, l->x1 - l->x0 - l->indent, h), 0, 0, 0));
    for (i = 0; i < count; i++) {
        const char *e = lg__label_end(labels[i]);
        float tw, w;
        int on = i == *current;
        lg__rect r;
        lg__im_begin(LG__CSS_TAB, lg__id(labels[i]), labels[i], 0, 0);
        tw = lg__text_w(labels[i], e); w = tw + 2 * s->padding_x;
        if (i && l->line_x + s->spacing_x + w <= l->x1) l->same_line = 1;       /* a full row continues below */
        r = lg__place(w, h);
        lg_push_id(i);
        if (lg__widget(lg__id(labels[i]), r, &hov, 0) && !on) { *current = i; changed = on = 1; }
        lg_pop_id();
        lg__ax_add(LG_ROLE_TAB, c->item_id, r, labels[i], e, LG_ACCESS_FOCUSABLE | LG_ACCESS_SELECTABLE | (on ? LG_ACCESS_SELECTED : 0));
        lg__fill_round(r, lg__col(on ? LG_COL_BUTTON : hov ? LG_COL_BUTTON_HOVER : LG_COL_FRAME), s->rounding, 3);
        if (on) lg__fill(lg__r(r.x, r.y + r.h - 2, r.w, 2), lg__col(LG_COL_ACCENT));
        lg__text(r.x + s->padding_x, r.y + s->padding_y, labels[i], e, lg__col(on ? LG_COL_TEXT : LG_COL_TEXT_DIM));
        lg__ring(r);
        lg__im_end(on);
    }
    s->spacing_x = gap;
    lg__ax_pop_to(c->ax_tabs_mark);
    l->cy -= s->spacing_y;          /* the line sits right under the tabs */
    lg__separator(0);
    lg_pop_id();
    return changed;
}
LGDEF int lg_tabs(const char *name, const char *const *labels, int count, int *current) {
    int result;
    lg__im_begin(LG__CSS_TABS, lg__id(name), name, 0, 0);
    lg__im_mark(&lg__c.ax_tabs_mark);
    result = lg__tabs(name, labels, count, current);
    lg__im_close(&lg__c.ax_tabs_mark);
    return result;
}
