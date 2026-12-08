/* ---------------------------------------------------------------- text fields */

/* One step of the caret: a character, or everything one picture stands for (lg_text_pictures),
   so an emoji made of several is never cut in two. */
static int lg__next_char(const char *s, int i, int len) {
    void *texture;
    int n = i < len ? lg__picture(s + i, s + len, &texture) : 0;
    if (n) return i + n;
    if (i < len) i++;
    while (i < len && ((unsigned char)s[i] & 0xC0) == 0x80) i++;
    return i;
}
static int lg__prev_char(const char *s, int i) {
    int at = i - 1, from;
    while (at > 0 && ((unsigned char)s[at] & 0xC0) == 0x80) at--;
    if (at <= 0) return 0;
    if (!lg__c.picture) return at;
    /* walk forward from a plain character before it, which no picture reaches across */
    from = i - 1;
    while (from > 0 && ((unsigned char)s[from] >= 0x80)) from--;
    while (from < i) {
        int next = lg__next_char(s, from, (int)strlen(s));
        if (next >= i) return from;
        from = next;
    }
    return at;
}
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
#ifdef LOGUIA_SHAPING
#include "core/edit_bidi.c"
#endif

static int lg__cursor_row(const char *s, int len, float wrap, int caret, int trailing, int *a, int *e) {
    int row = lg__row_of(s, len, wrap, caret, a, e);
#ifdef LOGUIA_SHAPING
    if (row && trailing && caret == *a) {
        int start, end;
        lg__row_at(s, len, wrap, row - 1, &start, &end);
        if (end == caret) { *a = start; *e = end; return row - 1; }
    }
#else
    (void)trailing;
#endif
    return row;
}

static float lg__edit_x(const char *s, int len, float wrap, int a, int e, int at, int trailing) {
#ifdef LOGUIA_SHAPING
    lg__shape_row row = {0, 0, 0, 0};
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        float x = lg__edit_visual_x(&row, at - a, trailing);
        LOGUIA_FREE(row.clusters);
        return x;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)len; (void)wrap; (void)trailing;
#endif
    return lg__text_w(s + a, s + (at < e ? at : e));
}

static int lg__edit_hit(const char *s, int len, float wrap, int a, int e, float x, int *trailing) {
    int at;
#ifdef LOGUIA_SHAPING
    lg__shape_row row = {0, 0, 0, 0};
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        at = lg__edit_visual_hit(&row, x, trailing);
        LOGUIA_FREE(row.clusters);
        return a + at;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)len; (void)wrap;
#endif
    at = lg__caret_at(s + a, e - a, x);
    *trailing = at > 0;
    return a + at;
}

static int lg__caret_xy(const char *s, int len, float wrap, float x, float y, int *trailing) {
    int a, e;
    lg__row_at(s, len, wrap, wrap < 0 ? 0 : (int)lg__floor(y / lg__line_h()), &a, &e);
    return lg__edit_hit(s, len, wrap, a, e, x, trailing);
}

static void lg__edit_anchor(void) {
    lg__c.sel = lg__c.caret;
    lg__c.edit_sel_trailing = lg__c.edit_trailing;
}

static void lg__edit_horizontal(const char *s, int len, float wrap, int direction, int select) {
    lg__ctx *c = &lg__c;
#ifdef LOGUIA_SHAPING
    int a, e, row_index;
    lg__shape_row row = {0, 0, 0, 0};
    row_index = lg__cursor_row(s, len, wrap, c->caret, c->edit_trailing, &a, &e);
    if (lg__edit_shape(s, len, wrap, a, e, &row, 0, 0, 0)) {
        float x = lg__edit_visual_x(&row, c->caret - a, c->edit_trailing);
        if (!select && c->sel != c->caret) {
            int sa, se;
            int sel_row = lg__cursor_row(s, len, wrap, c->sel, c->edit_sel_trailing, &sa, &se);
            float sx = sel_row == row_index ? lg__edit_visual_x(&row, c->sel - a, c->edit_sel_trailing) : 0;
            if (direction > 0 ? sel_row > row_index || (sel_row == row_index && sx > x) :
                                sel_row < row_index || (sel_row == row_index && sx < x)) {
                c->caret = c->sel;
                c->edit_trailing = c->edit_sel_trailing;
            }
        } else {
            const lg__text_span *part = lg__edit_visual_step(&row, x, direction);
            if (part) {
                if (select && c->sel == c->caret)
                    c->sel = a + lg__edit_visual_edge(part, direction < 0, &c->edit_sel_trailing);
                c->caret = a + lg__edit_visual_edge(part, direction > 0, &c->edit_trailing);
            } else if (wrap >= 0 && (direction < 0 ? row_index > 0 : e < len)) {
                lg__row_at(s, len, wrap, row_index + direction, &a, &e);
                c->caret = lg__edit_hit(s, len, wrap, a, e, direction < 0 ? 1e30f : -1e30f, &c->edit_trailing);
            }
        }
        LOGUIA_FREE(row.clusters);
        if (!select) lg__edit_anchor();
        return;
    }
    LOGUIA_FREE(row.clusters);
#else
    (void)wrap;
#endif
    if (!select && c->sel != c->caret) {
        if (direction < 0 ? c->sel < c->caret : c->sel > c->caret) c->caret = c->sel;
    } else c->caret = direction < 0 ? lg__prev_char(s, c->caret) : lg__next_char(s, c->caret, len);
    c->edit_trailing = direction >= 0;
    if (!select) lg__edit_anchor();
}

static float lg__edit_row_width(const char *s, int len, float wrap, int a, int e) {
#ifdef LOGUIA_SHAPING
    int start = wrap < 0 ? 0 : lg__line_start(s, a), end = wrap < 0 ? len : lg__line_end(s, e, len), i;
    if (!lg__c.mask_cp) {
        for (i = start; i < end; i++)
            if ((unsigned char)s[i] >= 128)
                return lg__shape_part(s + a, s + e, s + start, s + end, LG_TEXT_AUTO, 0, 0, 0, 0, NULL);
    }
#else
    (void)len; (void)wrap;
#endif
    return lg__text_w(s + a, s + e);
}

static int lg__delete_selection(char *buf, int len) {
    lg__ctx *c = &lg__c;
    int a = c->caret < c->sel ? c->caret : c->sel, b = c->caret < c->sel ? c->sel : c->caret;
    if (a == b) return 0;
    memmove(buf + a, buf + b, (size_t)(len - b + 1));
    c->caret = c->sel = a;
    c->edit_trailing = c->edit_sel_trailing = 0;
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
    c->edit_trailing = c->edit_sel_trailing = 1;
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
static int lg__snap_push(lg__snap *s, int *n, const char *buf) {     /* 0: out of memory, nothing kept */
    size_t len = strlen(buf);
    char *text = (char *)LOGUIA_MALLOC(len + 1);
    if (!text) return 0;
    if (*n == LOGUIA_UNDO_LEVELS) {         /* full: the oldest one goes */
        LOGUIA_FREE(s[0].text);
        memmove(s, s + 1, (LOGUIA_UNDO_LEVELS - 1) * sizeof *s);
        --*n;
    }
    s[*n].text = text;
    memcpy(text, buf, len + 1);
    s[*n].caret = lg__c.caret; s[*n].sel = lg__c.sel;
    s[*n].trailing = lg__c.edit_trailing; s[*n].sel_trailing = lg__c.edit_sel_trailing;
    ++*n;
    return 1;
}
static void lg__snap_pop(lg__snap *s, int *n, char *buf, int cap) {
    lg__snap *t = &s[--*n];
    int len = (int)strlen(t->text);
    if (len >= cap) len = cap - 1;
    memcpy(buf, t->text, (size_t)len);
    buf[len] = 0;
    lg__c.caret = t->caret < len ? t->caret : len;
    lg__c.sel = t->sel < len ? t->sel : len;
    lg__c.edit_trailing = t->trailing; lg__c.edit_sel_trailing = t->sel_trailing;
    LOGUIA_FREE(t->text);
}

#define LG__EDIT_MULTI 0x100

/* Typing, moving, deleting, the clipboard and undo for the focused field. Returns LG_INPUT_*. */
static int lg__edit_keys(unsigned int id, char *buf, int cap, int flags, float wrap, int page, int by_key) {
    lg__ctx *c = &lg__c;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    int len = (int)strlen(buf), result = 0, i, a, e, kind = 0, pushed = 0;
    const unsigned char *ctrl = c->key_ctrl, *sh = c->key_shift;
    int submits = multi && !fixed && (flags & LG_EDIT_ENTER_SUBMITS) && !sh[LG_KEY_ENTER];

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
            (multi && !by_key && ((c->key_pressed[LG_KEY_ENTER] && !submits) || c->key_pressed[LG_KEY_TAB]))) kind = 2;
        if (secret) kind = 0;           /* no copies of a password in the history */
        if (kind && !(kind == 1 && c->undo_kind == 1 && c->nundo && c->time - c->undo_time < 1.0)) pushed = lg__snap_push(c->undo, &c->nundo, buf);
    }
    for (i = 0; i < c->nchars && !fixed; i++) {
        char u[4];
        result |= lg__type(buf, cap, u, lg__utf8_put(c->chars[i], u));
    }
    if (multi && !by_key && !fixed) {
        for (i = submits ? 0 : c->key_pressed[LG_KEY_ENTER]; i > 0; i--) result |= lg__type(buf, cap, "\n", 1);
        if (submits && c->key_pressed[LG_KEY_ENTER] && !c->compose[0]) result |= LG_INPUT_ENTER;
        for (i = c->key_pressed[LG_KEY_TAB]; i > 0; i--) result |= lg__type(buf, cap, "    ", 4);
    }
    len = (int)strlen(buf);
    for (i = c->key_pressed[LG_KEY_LEFT]; i > 0; i--)
        lg__edit_horizontal(buf, len, wrap, -1, sh[LG_KEY_LEFT]);
    for (i = c->key_pressed[LG_KEY_RIGHT]; i > 0; i--)
        lg__edit_horizontal(buf, len, wrap, 1, sh[LG_KEY_RIGHT]);
    if (multi) {        /* up and down keep the caret at the same distance from the left */
        int direction;
        for (direction = -1; direction <= 1; direction += 2) {
            int arrow = direction < 0 ? LG_KEY_UP : LG_KEY_DOWN;
            int page_key = direction < 0 ? LG_KEY_PAGE_UP : LG_KEY_PAGE_DOWN;
            for (i = c->key_pressed[arrow] + page * c->key_pressed[page_key]; i > 0; i--) {
                int row = lg__cursor_row(buf, len, wrap, c->caret, c->edit_trailing, &a, &e);
                float x = lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
                if (direction < 0 ? row == 0 : e >= len) {
                    c->caret = direction < 0 ? 0 : len;
                    c->edit_trailing = direction > 0;
                } else {
                    lg__row_at(buf, len, wrap, row + direction, &a, &e);
                    c->caret = lg__edit_hit(buf, len, wrap, a, e, x, &c->edit_trailing);
                }
                if (!sh[arrow] && !sh[page_key]) lg__edit_anchor();
            }
        }
    }
    if (c->key_pressed[LG_KEY_HOME] || c->key_pressed[LG_KEY_END]) {
        int end = c->key_pressed[LG_KEY_END] != 0, key = end ? LG_KEY_END : LG_KEY_HOME;
        lg__cursor_row(buf, len, wrap, c->caret, c->edit_trailing, &a, &e);
        if (ctrl[key]) { c->caret = end ? len : 0; c->edit_trailing = end; }
        else c->caret = lg__edit_hit(buf, len, wrap, a, e, end ? 1e30f : -1e30f, &c->edit_trailing);
        if (!sh[key]) lg__edit_anchor();
    }
    for (i = c->key_pressed[LG_KEY_BACKSPACE]; i > 0 && !fixed; i--) {
        if (c->sel == c->caret) c->sel = lg__prev_char(buf, c->caret);
        result |= lg__delete_selection(buf, (int)strlen(buf));
    }
    for (i = c->key_pressed[LG_KEY_DELETE]; i > 0 && !fixed; i--) {
        if (c->sel == c->caret) c->sel = lg__next_char(buf, c->caret, (int)strlen(buf));
        result |= lg__delete_selection(buf, (int)strlen(buf));
    }
    len = (int)strlen(buf);
    if (ctrl[LG_KEY_A]) { c->sel = 0; c->caret = len; c->edit_sel_trailing = 0; c->edit_trailing = 1; }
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
    return result;
}

/* line numbers: one for every line, not for the folded pieces of a line */
static void lg__edit_gutter(const lg__box *b, const char *buf, int len, float wrap, lg__rect in, float gutter, lg__rect cl, int focused) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    float lh = lg__line_h(), y = in.y, gx = b->lay.x0 + gutter - s->padding_x;
    int a, e, next, line = 0;
    for (a = 0;; a = next, y += lh) {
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

/* the word an input method is composing, at the caret */
static void lg__edit_composing(void) {
    lg__ctx *c = &lg__c;
    const char *t = c->compose, *te = t + strlen(t);
    int layer = c->layer;
    float lh = lg__line_h(), tw = lg__text_w(t, te);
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

/* the field, as screen readers see it */
static void lg__edit_describe(unsigned int id, const char *label, const char *buf, int flags, lg__rect r) {
    lg__ctx *c = &lg__c;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    const char *le = lg__label_end(label);
    int role = multi ? LG_ROLE_TEXT_EDITOR : secret ? LG_ROLE_PASSWORD_FIELD : LG_ROLE_TEXT_FIELD;
    int i;
    if (lg__ax_add(role, id, r, le > label ? label : c->edit_hint, le > label ? le : 0,
                   LG_ACCESS_FOCUSABLE | (fixed ? LG_ACCESS_READ_ONLY : LG_ACCESS_EDITABLE) | (multi ? LG_ACCESS_MULTILINE : 0)) < 0) return;
    i = c->ax_last;
    if (secret) c->ax_soff[i * 4 + 2] = lg__ax_dots(buf);       /* how long it is, never what it is */
    else lg__ax_set_text(i, 2, buf, 0);
    if (le > label && c->edit_hint) lg__ax_set_text(i, 1, c->edit_hint, 0);
    if (c->focus == id) { c->ax[i].caret = lg__ax_chars(buf, c->caret); c->ax[i].selection = lg__ax_chars(buf, c->sel); }
}

/* One-line fields and many-line editors are the same thing; the editor sits in a scrolling panel.
   at: a one-line field exactly there, taking no room in the layout (a slider being typed into). */
static int lg__edit(unsigned int id, const char *label, char *buf, int cap, int flags, float pw, float ph, const lg__rect *at) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__box *b = 0;
    lg__rect r, in, cl;
    int multi = flags & LG__EDIT_MULTI, fixed = flags & LG_EDIT_READ_ONLY, secret = !multi && (flags & LG_EDIT_PASSWORD);
    int len = (int)strlen(buf), hov, held, result = 0, focused, i, a, e, next, sa, sb, rows = 1, caret0, by_key, page = 1;
    int lines = 1, caret_row;
    int selection_requested = 0;
    lg__ax_request request;
    int shift = c->key_down[LG_KEY_SHIFT];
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
    if (hov || held) c->mouse_cursor = LG_CURSOR_TEXT;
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
        if (lg__ax_take(id, LG_ACCESS_SET_CARET, &at, 0) && c->focus == id) {
            c->caret = c->sel = lg__ax_bytes(buf, (int)at);
            c->edit_trailing = c->edit_sel_trailing = 0;
        }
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
        c->edit_sel_trailing = 0; c->edit_trailing = !multi;
    }
    if (c->item_pressed) {
        int twice = c->click_id == id && c->time - c->click_time < 0.35;
        if (c->focus != id) { c->focus = id; c->edit_scroll = 0; }
        c->edit_multi = multi;
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y, &c->edit_trailing);
        if (!shift) lg__edit_anchor();
        if (twice) { c->sel = lg__line_start(buf, c->caret); c->caret = lg__line_end(buf, c->caret, len); c->edit_sel_trailing = 0; c->edit_trailing = 1; }   /* a double click takes the line */
        c->click_id = twice ? 0 : id;
        c->click_time = c->time;
        c->focus_keep = 1;
    } else if (held && c->focus == id && (c->mx != c->pmx || c->my != c->pmy)) {
        c->caret = lg__caret_xy(buf, len, wrap, c->mx - in.x + c->edit_scroll, c->my - in.y, &c->edit_trailing);     /* dragging selects */
    }
    if (c->focus == id && c->nav_show && c->nav_id != id) c->focus = 0;     /* Tab went on to another widget */
    if (lg__ax_take_request(id, LG__AX_SELECT_TEXT, &request)) {
        if (c->disabled) LOGUIA_FREE(request.text);
        else {
        c->focus = c->nav_id = id;
        if (c->nav_arrived == id) c->nav_arrived = 0;
        c->edit_multi = multi;
        c->sel = lg__ax_bytes(buf, request.start);
        c->caret = lg__ax_bytes(buf, request.end);
        c->edit_sel_trailing = 0; c->edit_trailing = request.end > request.start;
        selection_requested = 1;
        LOGUIA_FREE(request.text);
        }
    }
    focused = c->focus == id;
    caret0 = c->caret;

    if (focused) {
        result |= lg__edit_keys(id, buf, cap, flags, wrap, page, by_key);
        len = (int)strlen(buf);
    }

    /* how big the text is */
    for (a = 0;; a = next) {
        e = lg__trow(buf, a, len, wrap, &next);
        if (wrap <= 0) max_w = lg__max(max_w, lg__edit_row_width(buf, len, wrap, a, e));
        if (e >= len) break;
        rows++;
    }
    if (multi) lg__place(in.w + gutter, lh * (float)rows);
    caret_row = lg__cursor_row(buf, len, wrap, c->caret < len ? c->caret : len, c->edit_trailing, &a, &e);
    if (focused) {      /* keep the caret in view */
        float cx = lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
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
    cl = lg__seen();
    if (gutter > 0) lg__edit_gutter(b, buf, len, wrap, in, gutter, cl, focused);
    lg__push_clip(lg__r(in.x, r.y, in.w, r.h));
    cl = lg__seen();
    if (!multi && !len && c->edit_hint && !(focused && c->compose[0])) {
        unsigned int mask = c->mask_cp;
        c->mask_cp = 0;             /* the hint itself is no secret */
        lg__text(in.x, in.y, c->edit_hint, c->edit_hint + strlen(c->edit_hint), lg__col(LG_COL_TEXT_DIM));
        c->mask_cp = mask;
    }
    sa = c->caret < c->sel ? c->caret : c->sel; sb = c->caret < c->sel ? c->sel : c->caret;
    for (a = 0, y = in.y, i = 0;; a = next, y += lh, i++) {
        float x = in.x - scroll;
        int visible = y + lh > cl.y && y < cl.y + cl.h, shaped = 0;
#ifdef LOGUIA_SHAPING
        lg__shape_row row = {0, 0, 0, 0};
#endif
        e = lg__trow(buf, a, len, wrap, &next);
#ifdef LOGUIA_SHAPING
        shaped = visible && lg__edit_shape(buf, len, wrap, a, e, &row, 0, 0, 0);
#endif
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
        if (!secret) lg__uia_record_text(id, buf, a, e, next, x, y, lh, cl,
#ifdef LOGUIA_SHAPING
                                         shaped ? row.clusters : NULL, shaped ? row.count : 0);
#else
                                         NULL, 0);
#endif
#endif
        if (visible) {
#ifdef LOGUIA_SHAPING
            if (shaped) {
                if (focused && sa != sb)
                    lg__edit_visual_selection(&row, sa - a, sb - a, e - a, next - a, x, y, lh, lg__text_w(" ", &" "[1]) / 2);
                x = lg__floor(x * c->pixel_scale) / c->pixel_scale;
                lg__edit_shape(buf, len, wrap, a, e, &row, x, y, 1);
            }
#endif
            if (!shaped) {
                if (focused && sa != sb && sa <= e && sb >= a) {
                    float x0 = lg__text_w(buf + a, buf + (sa > a ? sa : a)), x1 = lg__text_w(buf + a, buf + (sb < e ? sb : e));
                    if (sb > e) x1 += lg__text_w(" ", &" "[1]) / 2;
                    lg__fill(lg__r(x + x0, y, x1 - x0, lh), lg__col(LG_COL_TEXT_SELECT));
                }
                lg__text(x, y, buf + a, buf + e, lg__col(LG_COL_TEXT));
            }
            if (focused && i == caret_row) {
                float cx = x + lg__edit_x(buf, len, wrap, a, e, c->caret, c->edit_trailing);
                c->ime = lg__r(cx, y, 1, lh);           /* where the system puts its list of candidates */
                c->ime_frame = c->frame;
                if (((int)(c->time * 2) & 1) == 0 && !c->compose[0]) lg__fill(lg__r(cx, y, 1, lh), lg__col(LG_COL_TEXT));
            }
        }
#ifdef LOGUIA_SHAPING
        LOGUIA_FREE(row.clusters);
#endif
        if (e >= len) break;
    }
    lg__pop_clip();
    c->mask_cp = 0;
    if (focused && c->compose[0] && c->ime_frame == c->frame) lg__edit_composing();
    if (multi) {
        lg__end_panel();
        c->item_rect = b->rect;
        c->item_hovered = hov;
    } else if (!at) {
        lg__label_after(r, label);
    }
    c->item_id = id;
    lg__edit_describe(id, label, buf, flags, multi ? b->rect : r);
    lg__ring(multi ? b->rect : r);
    if (c->edit_menu == id) {   /* its menu is drawn when its window ends (lg__edit_menu), in the window's own style */
        c->edit_menu_box = c->win;
        c->edit_menu_flags = (fixed ? 1 : 0) | (secret ? 2 : 0);
    }
    return result;
}
/* the flags lg_set_next_edit_flags asked for, once */
static int lg__next_edit_flags(void) { int f = lg__c.next_edit_flags; lg__c.next_edit_flags = 0; return f; }
static int lg__input(const char *label, char *buf, int cap, int flags, float w, float h) {
    unsigned int id = lg__id(label);
    int result;
    lg__im_begin(flags & LG__EDIT_MULTI ? LG_NODE_EDITOR : LG_NODE_INPUT, id, label, &w, &h);
    result = lg__edit(id, label, buf, cap, flags, w, h, 0);
    lg__im_end(0);
    return result;
}
LGDEF int lg_input_text(const char *label, char *buf, int cap) { return lg__input(label, buf, cap, lg__next_edit_flags(), 0, 0); }
LGDEF int lg_input_text_hint(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__input(label, buf, cap, lg__next_edit_flags(), 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_password(const char *label, const char *hint, char *buf, int cap) {
    int result;
    lg__c.edit_hint = hint;
    result = lg__input(label, buf, cap, LG_EDIT_PASSWORD | lg__next_edit_flags(), 0, 0);
    lg__c.edit_hint = 0;
    return result;
}
LGDEF int lg_input_text_multiline(const char *label, char *buf, int cap, float w, float h, int flags) {
    return lg__input(label, buf, cap, (flags & 0xFF) | LG__EDIT_MULTI, w, h);
}
