/* ---------------------------------------------------------------- text fields */

static int lg__prev_char(const char *s, int i) { do i--; while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80); return i < 0 ? 0 : i; }
static int lg__next_char(const char *s, int i, int len) { if (i < len) i++; while (i < len && ((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; }
static int lg__line_start(const char *s, int i) { while (i > 0 && s[i - 1] != '\n') i--; return i; }
static int lg__line_end(const char *s, int i, int len) { while (i < len && s[i] != '\n') i++; return i; }

/* the caret position nearest to x pixels from the start of the text */
static int lg__caret_at(const char *s, int len, float x) {
    int i = 0;
    float w = 0;
    while (i < len) {
        int n = lg__next_char(s, i, len);
        float cw = lg__text_w(s + i, s + n);
        if (x < w + cw / 2) break;
        w += cw;
        i = n;
    }
    return i;
}

/* Text is shown as rows. A row is a line, or a piece of a line when long lines are folded.
   lg__row: where the row starting at a ends; *next is where the following row starts.
   wrap: above 0 folds lines at that width, 0 never folds, below 0 means one-line text. */
static int lg__trow(const char *s, int a, int len, float wrap, int *next) {
    int e;
    if (wrap < 0) { *next = len; return len; }
    if (wrap > 0) {
        const char *n;
        e = (int)(lg__wrap(s + a, wrap, &n) - s);
        *next = (int)(n - s);
        return e;
    }
    e = lg__line_end(s, a, len);
    *next = e < len ? e + 1 : len;
    return e;
}
/* row number `row` (or the last one, when there are fewer): where it starts and ends */
static void lg__row_at(const char *s, int len, float wrap, int row, int *a, int *e) {
    int next;
    for (*a = 0;; *a = next) {
        *e = lg__trow(s, *a, len, wrap, &next);
        if (row-- <= 0 || *e >= len) return;
    }
}
/* the number of the row the caret is on, and where that row starts and ends */
static int lg__row_of(const char *s, int len, float wrap, int caret, int *a, int *e) {
    int next, row = 0;
    for (*a = 0;; *a = next, row++) {
        *e = lg__trow(s, *a, len, wrap, &next);
        if (caret < next || *e >= len) return row;
    }
}
/* the caret position nearest to the point (x, y), measured from the top-left corner of the text */
static int lg__caret_xy(const char *s, int len, float wrap, float x, float y) {
    int a, e;
    lg__row_at(s, len, wrap, wrap < 0 ? 0 : (int)lg__floor(y / lg__line_h()), &a, &e);
    return a + lg__caret_at(s + a, e - a, x);
}
static int lg__delete_selection(char *buf, int len) {
    lg__ctx *c = &lg__c;
    int a = c->caret < c->sel ? c->caret : c->sel, b = c->caret < c->sel ? c->sel : c->caret;
    if (a == b) return 0;
    memmove(buf + a, buf + b, (size_t)(len - b + 1));
    c->caret = c->sel = a;
    return 1;
}
static int lg__insert(char *buf, int cap, const char *text, int n) {
    lg__ctx *c = &lg__c;
    int len = (int)strlen(buf);
    while (n > 0 && len + n + 1 > cap) n = lg__prev_char(text, n);     /* keep only what fits, whole characters */
    if (n <= 0) return 0;
    memmove(buf + c->caret + n, buf + c->caret, (size_t)(len - c->caret + 1));
    memcpy(buf + c->caret, text, (size_t)n);
    c->caret = c->sel = c->caret + n;
    return 1;
}
/* replaces the selection */
static int lg__type(char *buf, int cap, const char *text, int n) {
    int changed = lg__delete_selection(buf, (int)strlen(buf));
    return lg__insert(buf, cap, text, n) | changed;
}
/* Undo: before a change the whole text is put aside, and Ctrl+Z brings it back. Only the field
   that is being edited has a history. */
static void lg__snap_clear(lg__snap *s, int *n) { while (*n > 0) LOGUIA_FREE(s[--*n].text); }
static void lg__snap_push(lg__snap *s, int *n, const char *buf) {
    size_t len = strlen(buf);
    if (*n == LOGUIA_UNDO_LEVELS) {         /* full: the oldest one goes */
        LOGUIA_FREE(s[0].text);
        memmove(s, s + 1, (LOGUIA_UNDO_LEVELS - 1) * sizeof *s);
        --*n;
    }
    s[*n].text = (char *)LOGUIA_MALLOC(len + 1);
    memcpy(s[*n].text, buf, len + 1);
    s[*n].caret = lg__c.caret; s[*n].sel = lg__c.sel;
    ++*n;
}
static void lg__snap_pop(lg__snap *s, int *n, char *buf, int cap) {
    lg__snap *t = &s[--*n];
    int len = (int)strlen(t->text);
    if (len >= cap) len = cap - 1;
    memcpy(buf, t->text, (size_t)len);
    buf[len] = 0;
    lg__c.caret = t->caret < len ? t->caret : len;
    lg__c.sel = t->sel < len ? t->sel : len;
    LOGUIA_FREE(t->text);
}

#define LG__EDIT_MULTI 0x100

/* One-line fields and many-line editors are the same thing; the editor sits in a scrolling panel.
   at: a one-line field exactly there, taking no room in the layout (a slider being typed into). */
static int lg__edit(unsigned int id, const char *label, char *buf, int cap, int flags, float pw, float ph, const lg__rect *at) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__box *b = 0;
    lg__rect r, in, cl;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    int len = (int)strlen(buf), hov, held, result = 0, focused, i, a, e, next, sa, sb, rows = 1, caret0, by_key, page = 1;
    int kind = 0, pushed = 0, lines = 1, line, caret_row;
    int selection_requested = 0;
    lg__ax_request request;
    int shift = c->key_down[LG_KEY_SHIFT];
    const unsigned char *ctrl = c->key_ctrl, *sh = c->key_shift;
    float lh = lg__line_h(), scroll, max_w = 0, view = 0, y, wrap = -1, gutter = 0;

    if (multi) {
        b = lg__panel(lg__hash("#edit", 5, id), pw, ph, 0, s->padding_x, c->focus == id ? LG_COL_FRAME_HOVER : LG_COL_FRAME,
                      c->focus == id ? LG_COL_ACCENT : LG_COL_BORDER);
        if (!(flags & LG_EDIT_NO_LINE_NUMBERS)) {       /* room for the line numbers: at least two digits */
            int digits = 2, n;
            for (i = 0; i < len; i++) lines += buf[i] == '\n';
            for (n = lines; n >= 100; n /= 10) digits++;
            gutter = (float)digits * lg__text_w("0", &"0"[1]) + 2 * s->padding_x;
        }
        r = lg__r(b->inner.x, b->inner.y, b->lay.x1 + b->pad - b->inner.x, b->inner.h);     /* all but the scrollbar */
        in = lg__r(b->lay.x0 + gutter, b->lay.cy, lg__max(1, b->lay.x1 - b->lay.x0 - gutter), lh);
        view = b->inner.h - 2 * b->pad;
        page = (int)(view / lh) > 1 ? (int)(view / lh) - 1 : 1;
        wrap = (flags & LG_EDIT_WRAP) ? in.w : 0;
    } else {
        r = at ? *at : lg__place(lg__field_width(label), lh + 2 * s->padding_y);
        in = lg__r(r.x + s->padding_x, r.y + lg__floor((r.h - lh) / 2), r.w - 2 * s->padding_x, lh);
    }

    lg__widget(id, r, &hov, &held);
    by_key = c->item_key;
    if (c->nax_do) {            /* a screen reader set the text, or moved the caret */
        char *t = 0;
        float at;
        if (lg__ax_take(id, LG_ACCESS_SET_TEXT, 0, &t)) {
            if (t && !fixed) {
                int n = (int)strlen(t);
                if (n > cap - 1) n = cap - 1;
                while (n > 0 && ((unsigned char)t[n] & 0xC0) == 0x80) n--;      /* never half a character */
                memcpy(buf, t, (size_t)n);
                buf[n] = 0;
                len = n;
                result |= LG_INPUT_CHANGED;
                if (c->focus == id) c->caret = c->sel = len;
            }
            LOGUIA_FREE(t);
        }
        if (lg__ax_take(id, LG_ACCESS_SET_CARET, &at, 0) && c->focus == id) c->caret = c->sel = lg__ax_bytes(buf, (int)at);
    }
    if (hov && c->mpressed[1] && !c->active) {     /* a right click: the field's menu, at the mouse */
        if (c->focus != id) { c->focus = id; c->edit_multi = multi; c->edit_scroll = 0; c->sel = c->caret = len; }
        c->edit_menu = id;
        lg__open_popup(lg__hash("#editmenu", 9, 0), c->mx, c->my, 0);
    }
    if (secret) c->mask_cp = lg__find_glyph(0x2022) ? 0x2022 : '*';      /* a bullet, when the font has one */
    if (c->nav_arrived == id || by_key) {       /* the keyboard came here: start typing */
        c->nav_arrived = 0;
        c->focus = id; c->edit_multi = multi; c->edit_scroll = 0;
        c->sel = 0; c->caret = multi ? 0 : len;
    }
    if (c->item_pressed) {
        int twice = c->click_id == id && c->time - c->click_time < 0.35;
        if (c->focus != id) { c->focus = id; c->edit_scroll = 0; }
        c->edit_multi = multi;
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y);
        if (!shift) c->sel = c->caret;
        if (twice) { c->sel = lg__line_start(buf, c->caret); c->caret = lg__line_end(buf, c->caret, len); }   /* a double click takes the line */
        c->click_id = twice ? 0 : id;
        c->click_time = c->time;
        c->focus_keep = 1;
    } else if (held && c->focus == id && (c->mx != c->pmx || c->my != c->pmy)) {
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y);     /* dragging selects */
    }
    if (c->focus == id && c->nav_show && c->nav_id != id) c->focus = 0;     /* Tab went on to another widget */
    if (lg__ax_take_request(id, LG__AX_SELECT_TEXT, &request)) {
        c->focus = c->nav_id = id;
        if (c->nav_arrived == id) c->nav_arrived = 0;
        c->edit_multi = multi;
        c->sel = lg__ax_bytes(buf, request.start);
        c->caret = lg__ax_bytes(buf, request.end);
        selection_requested = 1;
        LOGUIA_FREE(request.text);
    }
    focused = c->focus == id;
    caret0 = c->caret;

    if (focused) {
        c->focus_seen = 1;
        if (c->caret > len) c->caret = len;
        if (c->sel > len) c->sel = len;
        if (c->undo_id != id) {             /* another field: its history starts empty */
            lg__snap_clear(c->undo, &c->nundo); lg__snap_clear(c->redo, &c->nredo);
            c->undo_id = id; c->undo_kind = 0;
        }
        /* what is about to change the text? typing joins into one step, anything else is a step of its own */
        if (!fixed) {
            if (c->nchars) kind = 1;
            if (c->key_pressed[LG_KEY_BACKSPACE] || c->key_pressed[LG_KEY_DELETE] || ctrl[LG_KEY_X] || ctrl[LG_KEY_V] ||
                (multi && !by_key && (c->key_pressed[LG_KEY_ENTER] || c->key_pressed[LG_KEY_TAB]))) kind = 2;
            if (secret) kind = 0;           /* no copies of a password in the history */
            if (kind && !(kind == 1 && c->undo_kind == 1 && c->nundo && c->time - c->undo_time < 1.0)) { lg__snap_push(c->undo, &c->nundo, buf); pushed = 1; }
        }
        for (i = 0; i < c->nchars && !fixed; i++) {
            char u[4];
            result |= lg__type(buf, cap, u, lg__utf8_put(c->chars[i], u));
        }
        if (multi && !by_key && !fixed) {
            for (i = c->key_pressed[LG_KEY_ENTER]; i > 0; i--) result |= lg__type(buf, cap, "\n", 1);
            for (i = c->key_pressed[LG_KEY_TAB]; i > 0; i--) result |= lg__type(buf, cap, "    ", 4);
        }
        len = (int)strlen(buf);
        for (i = c->key_pressed[LG_KEY_LEFT]; i > 0; i--) {
            if (!sh[LG_KEY_LEFT] && c->sel != c->caret) c->caret = c->caret < c->sel ? c->caret : c->sel;
            else c->caret = lg__prev_char(buf, c->caret);
            if (!sh[LG_KEY_LEFT]) c->sel = c->caret;
        }
        for (i = c->key_pressed[LG_KEY_RIGHT]; i > 0; i--) {
            if (!sh[LG_KEY_RIGHT] && c->sel != c->caret) c->caret = c->caret > c->sel ? c->caret : c->sel;
            else c->caret = lg__next_char(buf, c->caret, len);
            if (!sh[LG_KEY_RIGHT]) c->sel = c->caret;
        }
        if (multi) {        /* up and down keep the caret at the same distance from the left */
            for (i = c->key_pressed[LG_KEY_UP] + page * c->key_pressed[LG_KEY_PAGE_UP]; i > 0; i--) {
                int row = lg__row_of(buf, len, wrap, c->caret, &a, &e);
                float x = lg__text_w(buf + a, buf + c->caret);
                if (row == 0) c->caret = 0;
                else { lg__row_at(buf, len, wrap, row - 1, &a, &e); c->caret = a + lg__caret_at(buf + a, e - a, x); }
                if (!sh[LG_KEY_UP] && !sh[LG_KEY_PAGE_UP]) c->sel = c->caret;
            }
            for (i = c->key_pressed[LG_KEY_DOWN] + page * c->key_pressed[LG_KEY_PAGE_DOWN]; i > 0; i--) {
                int row = lg__row_of(buf, len, wrap, c->caret, &a, &e);
                float x = lg__text_w(buf + a, buf + c->caret);
                if (e >= len) c->caret = len;
                else { lg__row_at(buf, len, wrap, row + 1, &a, &e); c->caret = a + lg__caret_at(buf + a, e - a, x); }
                if (!sh[LG_KEY_DOWN] && !sh[LG_KEY_PAGE_DOWN]) c->sel = c->caret;
            }
        }
        if (c->key_pressed[LG_KEY_HOME]) { lg__row_of(buf, len, wrap, c->caret, &a, &e); c->caret = ctrl[LG_KEY_HOME] ? 0 : a; if (!sh[LG_KEY_HOME]) c->sel = c->caret; }
        if (c->key_pressed[LG_KEY_END]) { lg__row_of(buf, len, wrap, c->caret, &a, &e); c->caret = ctrl[LG_KEY_END] ? len : e; if (!sh[LG_KEY_END]) c->sel = c->caret; }
        for (i = c->key_pressed[LG_KEY_BACKSPACE]; i > 0 && !fixed; i--) {
            if (c->sel == c->caret) c->sel = lg__prev_char(buf, c->caret);
            result |= lg__delete_selection(buf, (int)strlen(buf));
        }
        for (i = c->key_pressed[LG_KEY_DELETE]; i > 0 && !fixed; i--) {
            if (c->sel == c->caret) c->sel = lg__next_char(buf, c->caret, (int)strlen(buf));
            result |= lg__delete_selection(buf, (int)strlen(buf));
        }
        len = (int)strlen(buf);
        if (ctrl[LG_KEY_A]) { c->sel = 0; c->caret = len; }
        if ((ctrl[LG_KEY_C] || ctrl[LG_KEY_X]) && c->clip_set && c->sel != c->caret && !secret) {
            char keep;
            a = c->caret < c->sel ? c->caret : c->sel; e = c->caret < c->sel ? c->sel : c->caret;
            keep = buf[e];
            buf[e] = 0;
            c->clip_set(c->clip_user, buf + a);
            buf[e] = keep;
            if (ctrl[LG_KEY_X] && !fixed) result |= lg__delete_selection(buf, len);
        }
        if (ctrl[LG_KEY_V] && c->clip_get && !fixed) {
            const char *t = c->clip_get(c->clip_user);
            if (t && *t) {
                result |= lg__delete_selection(buf, (int)strlen(buf));
                for (;;) {          /* line ends from Windows lose their '\r'; a one-line field takes the first line only */
                    int n = 0;
                    while (t[n] && t[n] != '\r' && (multi || t[n] != '\n')) n++;
                    result |= lg__insert(buf, cap, t, n);
                    if (!multi || t[n] != '\r') break;
                    t += n + 1;
                }
            }
        }
        if (kind && result) { c->undo_kind = kind; c->undo_time = c->time; lg__snap_clear(c->redo, &c->nredo); }
        else if (pushed) LOGUIA_FREE(c->undo[--c->nundo].text);         /* nothing changed after all */
        /* Ctrl+Z takes a step back, Ctrl+Y or Ctrl+Shift+Z forward again */
        if (!fixed && ctrl[LG_KEY_Z] && !sh[LG_KEY_Z] && c->nundo) {
            lg__snap_push(c->redo, &c->nredo, buf);
            lg__snap_pop(c->undo, &c->nundo, buf, cap);
            c->undo_kind = 0; result |= LG_INPUT_CHANGED;
        } else if (!fixed && (ctrl[LG_KEY_Y] || (ctrl[LG_KEY_Z] && sh[LG_KEY_Z])) && c->nredo) {
            lg__snap_push(c->undo, &c->nundo, buf);
            lg__snap_pop(c->redo, &c->nredo, buf, cap);
            c->undo_kind = 0; result |= LG_INPUT_CHANGED;
        }
        len = (int)strlen(buf);
        if (!multi && !by_key && c->key_pressed[LG_KEY_ENTER] && !c->compose[0]) { result |= LG_INPUT_ENTER; if (!(flags & LG_EDIT_KEEP_FOCUS)) c->focus = 0; }
        if (c->key_pressed[LG_KEY_ESCAPE]) c->focus = 0;
    }

    /* how big the text is */
    for (a = 0;; a = next) {
        e = lg__trow(buf, a, len, wrap, &next);
        max_w = lg__max(max_w, lg__text_w(buf + a, buf + e));
        if (e >= len) break;
        rows++;
    }
    if (multi) lg__place(in.w + gutter, lh * (float)rows);
    caret_row = lg__row_of(buf, len, wrap, c->caret < len ? c->caret : len, &a, &e);
    if (focused) {      /* keep the caret in view */
        float cx = lg__text_w(buf + a, buf + c->caret);
        if (cx - c->edit_scroll > in.w - 2) c->edit_scroll = cx - in.w + 2;
        if (cx - c->edit_scroll < 0) c->edit_scroll = cx;
        c->edit_scroll = wrap > 0 ? 0 : lg__max(0, lg__min(c->edit_scroll, lg__max(0, max_w - in.w + 2)));
        if (multi && (c->caret != caret0 || result || selection_requested)) {
            float cy = lh * (float)caret_row;
            if (cy < b->scroll) b->scroll = cy;
            else if (cy + lh > b->scroll + view) b->scroll = cy + lh - view;
        }
    }
    if (lg__ax_take_request(id, LG__AX_SCROLL_TEXT, &request)) {
        if (b) {
            int at = lg__ax_bytes(buf, request.value != 0 ? request.start : request.end);
            int target;
            float top;
            if (!request.value && request.end > request.start) at = lg__prev_char(buf, at);
            target = lg__row_of(buf, len, wrap, at, &a, &e);
            top = lh * (float)target;
            b->scroll = request.value != 0 ? top : top + lh - view;
            b->scroll = lg__clamp(b->scroll, 0, lg__max(0, lh * (float)rows - view));
        }
        LOGUIA_FREE(request.text);
    }
    scroll = focused ? lg__floor(c->edit_scroll) : 0;

    if (!multi) {
        float hot = lg__hot(id, hov || focused), rad = lg__part_round(r.h);
        if (!lg__paint(LG_PART_FIELD, r, hot, 0, focused, 0, 0, 0)) {
            lg__sunken(r, lg_mix(lg__col(LG_COL_FRAME), lg__col(LG_COL_FRAME_HOVER), hot), rad);
            lg__field_edge(r, rad, focused ? lg__col(LG_COL_ACCENT) : lg_mix(lg__col(LG_COL_BORDER), lg__col(LG_COL_ACCENT), hot * 0.4f));
        }
    }
    cl = lg__clip();
    if (gutter > 0) {       /* line numbers: one for every line, not for the folded pieces of a line */
        float gx = b->lay.x0 + gutter - s->padding_x;
        for (a = 0, y = in.y, line = 0, i = 0;; a = next, y += lh, i++) {
            e = lg__trow(buf, a, len, wrap, &next);
            if (a == 0 || buf[a - 1] == '\n') {
                line++;
                if (y + lh > cl.y && y < cl.y + cl.h) {
                    char num[12];
                    int n = lg__itoa((unsigned int)line, num), here = focused && c->caret >= a && c->caret <= lg__line_end(buf, a, len);
                    lg__text(gx - s->padding_x - lg__text_w(num, num + n), y, num, num + n, lg__col(here ? LG_COL_TEXT : LG_COL_TEXT_DIM));
                }
            }
            if (e >= len) break;
        }
        lg__fill(lg__r(gx, b->inner.y, 1, b->inner.h), lg__col(LG_COL_SEPARATOR));
    }
    lg__push_clip(lg__r(in.x, r.y, in.w, r.h));
    cl = lg__clip();
    if (!multi && !len && c->edit_hint && !(focused && c->compose[0])) {
        unsigned int mask = c->mask_cp;
        c->mask_cp = 0;             /* the hint itself is no secret */
        lg__text(in.x, in.y, c->edit_hint, c->edit_hint + strlen(c->edit_hint), lg__col(LG_COL_TEXT_DIM));
        c->mask_cp = mask;
    }
    sa = c->caret < c->sel ? c->caret : c->sel; sb = c->caret < c->sel ? c->sel : c->caret;
    for (a = 0, y = in.y, i = 0;; a = next, y += lh, i++) {
        e = lg__trow(buf, a, len, wrap, &next);
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
        if (!secret) lg__uia_record_text(id, buf, a, e, next, in.x - scroll, y, lh, cl);
#endif
        if (y + lh > cl.y && y < cl.y + cl.h) {         /* only the rows that can be seen */
            if (focused && sa != sb && sa <= e && sb >= a) {
                float x0 = lg__text_w(buf + a, buf + (sa > a ? sa : a)), x1 = lg__text_w(buf + a, buf + (sb < e ? sb : e));
                if (sb > e) x1 += lg__text_w(" ", &" "[1]) / 2;     /* the line end is selected too */
                lg__fill(lg__r(in.x - scroll + x0, y, x1 - x0, lh), lg__col(LG_COL_TEXT_SELECT));
            }
            lg__text(in.x - scroll, y, buf + a, buf + e, lg__col(LG_COL_TEXT));
            if (focused && i == caret_row) {
                float cx = in.x - scroll + lg__text_w(buf + a, buf + c->caret);
                c->ime = lg__r(cx, y, 1, lh);           /* where the system puts its list of candidates */
                c->ime_frame = c->frame;
                if (((int)(c->time * 2) & 1) == 0 && !c->compose[0]) lg__fill(lg__r(cx, y, 1, lh), lg__col(LG_COL_TEXT));
            }
        }
        if (e >= len) break;
    }
    lg__pop_clip();
    c->mask_cp = 0;
    if (focused && c->compose[0] && c->ime_frame == c->frame) {      /* the word an input method is composing, at the caret */
        const char *t = c->compose, *te = t + strlen(t);
        int layer = c->layer;
        float tw = lg__text_w(t, te);
        lg__rect box = lg__r(c->ime.x - 2, c->ime.y - 1, tw + 4, lh + 2);
        c->layer = 0x7FFFFFE8;
        lg__push_clip_raw(lg__r(0, 0, c->w, c->h));
        lg__fill(box, lg__col(LG_COL_FRAME_HOVER));
        lg__text(c->ime.x, c->ime.y, t, te, lg__col(LG_COL_TEXT));
        lg__fill(lg__r(c->ime.x, c->ime.y + lh - 1, tw, 1), lg__col(LG_COL_ACCENT));     /* underlined, as composing text is */
        if (((int)(c->time * 2) & 1) == 0) lg__fill(lg__r(c->ime.x + lg__text_w(t, t + c->compose_caret), c->ime.y, 1, lh), lg__col(LG_COL_TEXT));
        lg__pop_clip();
        c->layer = layer;
    }
    if (multi) {
        lg__end_panel();
        c->item_rect = b->rect;
        c->item_hovered = hov;
    } else if (!at) {
        lg__label_after(r, label);
    }
    c->item_id = id;
    {
        const char *le = lg__label_end(label);
        int role = multi ? LG_ROLE_TEXT_EDITOR : secret ? LG_ROLE_PASSWORD_FIELD : LG_ROLE_TEXT_FIELD;
        if (lg__ax_add(role, id, multi ? b->rect : r, le > label ? label : c->edit_hint, le > label ? le : 0,
                       LG_ACCESS_FOCUSABLE | (fixed ? LG_ACCESS_READ_ONLY : LG_ACCESS_EDITABLE) | (multi ? LG_ACCESS_MULTILINE : 0)) >= 0) {
            int i = c->ax_last;
            if (secret) c->ax_soff[i * 4 + 2] = lg__ax_dots(buf);       /* how long it is, never what it is */
            else lg__ax_set_text(i, 2, buf, 0);
            if (le > label && c->edit_hint) lg__ax_set_text(i, 1, c->edit_hint, 0);
            if (c->focus == id) { c->ax[i].caret = lg__ax_chars(buf, c->caret); c->ax[i].selection = lg__ax_chars(buf, c->sel); }
        }
    }
    lg__ring(multi ? b->rect : r);
    if (c->edit_menu == id) {   /* its menu is drawn when its window ends (lg__edit_menu), in the window's own style */
        c->edit_menu_box = c->win;
        c->edit_menu_flags = (fixed ? 1 : 0) | (secret ? 2 : 0);
    }
    return result;
}
/* the flags lg_set_next_edit_flags asked for, once */
static int lg__next_edit_flags(void) { int f = lg__c.next_edit_flags; lg__c.next_edit_flags = 0; return f; }
LGDEF int lg_input_text(const char *label, char *buf, int cap) { return lg__edit(lg__id(label), label, buf, cap, lg__next_edit_flags(), 0, 0, 0); }
LGDEF int lg_input_text_hint(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__edit(lg__id(label), label, buf, cap, lg__next_edit_flags(), 0, 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_password(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__edit(lg__id(label), label, buf, cap, LG_EDIT_PASSWORD | lg__next_edit_flags(), 0, 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_text_multiline(const char *label, char *buf, int cap, float w, float h, int flags) {
    return lg__edit(lg__id(label), label, buf, cap, (flags & 0xFF) | LG__EDIT_MULTI, w, h, 0);
}
