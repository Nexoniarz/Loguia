/* ---------------------------------------------------------------- text */

static void lg__text_colored(unsigned int id, unsigned int rgba, const char *text) {
    const char *s = text;
    lg__rect all = lg__r(0, 0, 0, 0);
    int first = 1;
    for (;;) {                                  /* one layout line per line of text */
        const char *e = strchr(s, '\n');
        lg__rect r;
        if (!e) e = s + strlen(s);
        r = lg__place(lg__text_w(s, e), lg__line_h());
        lg__text(r.x, r.y, s, e, rgba);
        if (first) all = r;
        else { all.w = lg__max(all.w, r.x + r.w - all.x); all.h = r.y + r.h - all.y; }
        first = 0;
        if (!*e) break;
        s = e + 1;
    }
    lg__ax_add(LG_ROLE_LABEL, id, all, text, 0, 0);
}
LGDEF void lg_text_colored(unsigned int rgba, const char *text) { lg__text_colored(0, rgba, text); }
LGDEF void lg_text(const char *text) {
    lg__im_begin(LG_NODE_LABEL, 0, text, 0, 0);
    lg_text_colored(lg__col(LG_COL_TEXT), text);
    lg__im_end(0);
}

#ifndef LOGUIA_NO_STDIO
LGDEF void lg_textf(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    lg_text(buf);
}
#endif

/* where a line that may be at most max_w wide has to stop; *next is where the following one starts */
static const char *lg__wrap(const char *s, float max_w, const char **next) {
    const char *p = s, *space = 0;
    float w = 0, sc = lg__fs();
    while (*p && *p != '\n') {
        unsigned int cp;
        const char *q = lg__utf8(p, p + 4, &cp);
        float gw = lg__adv(lg__glyph(cp), cp) * sc;
        void *texture;
        int n = lg__c.picture ? lg__picture(p, p + strlen(p), &texture) : 0;
        if (n) { q = p + n; gw = lg__picture_w() * sc; }
        if (w + gw > max_w && p > s) {
            if (space) { *next = space + 1; return space; }     /* break at the last space */
            *next = p;                                          /* one very long word: cut it */
            return p;
        }
        if (cp == ' ') space = p;
        w += gw;
        p = q;
    }
    *next = *p ? p + 1 : p;
    return p;
}
static void lg__text_wrapped(unsigned int id, const char *text) {
    float max_w = lg__max(lg_available_width(), 20), lh = lg__line_h(), y;
    const char *s = text, *next, *e;
    int lines = 0;
    lg__rect r;
    do { lg__wrap(s, max_w, &next); lines++; s = next; } while (*s);
    r = lg__place(max_w, lh * lines);
    lg__ax_add(LG_ROLE_LABEL, id, r, text, 0, 0);
    for (s = text, y = r.y; lines-- > 0; s = next, y += lh) {
        e = lg__wrap(s, max_w, &next);
        lg__text(r.x, y, s, e, lg__col(LG_COL_TEXT));
    }
}
LGDEF void lg_text_wrapped(const char *text) {
    lg__im_begin(LG_NODE_WRAPPED_LABEL, 0, text, 0, 0);
    lg__text_wrapped(0, text);
    lg__im_end(0);
}
