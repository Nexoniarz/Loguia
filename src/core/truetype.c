/* ---------------------------------------------------------------- fonts from TrueType and OpenType files */

#ifdef LOGUIA_SHAPING
#include <hb.h>
#endif

#define LG__AXES 16             /* of a variable font */

/* a piece of the file, and a place in it; reading past its end gives zeros */
typedef struct { const unsigned char *p; int n, at; } lg__rd;

static lg__rd lg__rd_make(const unsigned char *p, int n) { lg__rd r; r.p = p; r.n = n < 0 ? 0 : n; r.at = 0; return r; }
static int lg__rd8(lg__rd *r) { int v = r->at >= 0 && r->at < r->n ? r->p[r->at] : 0; r->at++; return v; }
static unsigned int lg__rdn(lg__rd *r, int bytes) { unsigned int v = 0; while (bytes-- > 0) v = v << 8 | (unsigned int)lg__rd8(r); return v; }
static lg__rd lg__rd_part(const lg__rd *r, int at, int n) {
    if (at < 0 || n < 0 || at > r->n || n > r->n - at) return lg__rd_make(r->p, 0);
    return lg__rd_make(r->p + at, n);
}

typedef struct lg__tt {
    lg_font font;                   /* what lg_set_font copies */
    const unsigned char *data;
    int size;
    void *own_data;                 /* the file, when lg_font_load_file read it */
    unsigned int glyf, loca, hmtx, cmap;
    int cmap_format, loca_long, glyphs_total, hmetrics, units, ascent, descent, gap;
    int cff;                        /* 0: TrueType outlines, 1: CFF, 2: CFF2 */
    lg__rd cfftab, gsubrs, charstrings, subrs, fdarray, fdselect, vstore;
    /* a variable TrueType font: its axes, where each is set (-1 to 1, as the tables count), and the changes */
    lg__rd gvar, avar;
    int naxes, varied;              /* varied: some axis is away from its default */
    struct { char tag[4]; float min, def, max, now, at; } axes[LG__AXES];
    float pixels, scale, k, top;    /* the size; the screen scale it is drawn for; font units to picture pixels; the baseline */
    struct lg__tt *next;            /* where missing characters come from */
    struct lg__tt *faces[7];        /* see lg_font_family */
    char face_names[7][32];
    int builtin;                    /* made from the built-in picture: it has no outlines of its own */
    lg_glyph *glyphs;
    int count, cap, pen_x, pen_y, row_h, full;
    unsigned char *pixels_own;
    float *acc;                     /* the rasteriser's work area */
    int acc_cap;
#ifdef LOGUIA_SHAPING
    hb_font_t *shaper;
#endif
} lg__tt;

static unsigned int lg__t16(const lg__tt *f, unsigned int at) { return f->size >= 2 && at <= (unsigned int)f->size - 2 ? (unsigned int)(f->data[at] << 8 | f->data[at + 1]) : 0; }
static unsigned int lg__t32(const lg__tt *f, unsigned int at) { return f->size >= 4 && at <= (unsigned int)f->size - 4 ? lg__t16(f, at) << 16 | lg__t16(f, at + 2) : 0; }
static int lg__ts16(const lg__tt *f, unsigned int at) { return (int)(short)lg__t16(f, at); }
static unsigned int lg__tt_table(const lg__tt *f, unsigned int font, const char *tag, unsigned int *len) {
    unsigned int count, i;
    if (font > (unsigned int)f->size - 12) return 0;    /* so that the sums below cannot wrap round */
    count = lg__t16(f, font + 4);
    for (i = 0; i < count; i++) {
        unsigned int rec = font + 12 + 16 * i, at, n;
        if (rec + 16 > (unsigned int)f->size) break;
        if (memcmp(f->data + rec, tag, 4) != 0) continue;
        at = lg__t32(f, rec + 8); n = lg__t32(f, rec + 12);
        if (at > (unsigned int)f->size || n > (unsigned int)f->size - at) return 0;
        if (len) *len = n;
        return at;
    }
    return 0;
}

/* which of the font's glyphs draws the character cp; 0 for none */
static int lg__tt_gid(const lg__tt *f, unsigned int cp) {
    unsigned int t = f->cmap, i;
    if (f->cmap_format == 12) {
        unsigned int lo = 0, hi = lg__t32(f, t + 12);
        while (lo < hi) {
            unsigned int mid = (lo + hi) / 2, g = t + 16 + 12 * mid;
            if (cp < lg__t32(f, g)) hi = mid;
            else if (cp > lg__t32(f, g + 4)) lo = mid + 1;
            else return (int)(lg__t32(f, g + 8) + cp - lg__t32(f, g));
        }
        return 0;
    }
    if (f->cmap_format == 4 && cp <= 0xFFFF) {
        unsigned int segs = lg__t16(f, t + 6) / 2, ends = t + 14, starts = ends + 2 * segs + 2, deltas = starts + 2 * segs, ranges = deltas + 2 * segs;
        for (i = 0; i < segs; i++) {
            unsigned int start, delta, ro, g;
            if (cp > lg__t16(f, ends + 2 * i)) continue;
            start = lg__t16(f, starts + 2 * i);
            if (cp < start) return 0;
            delta = lg__t16(f, deltas + 2 * i); ro = lg__t16(f, ranges + 2 * i);
            if (!ro) return (int)((cp + delta) & 0xFFFF);
            g = lg__t16(f, ranges + 2 * i + ro + 2 * (cp - start));
            return g ? (int)((g + delta) & 0xFFFF) : 0;
        }
    }
    return 0;
}

/* An outline becomes straight edges in picture pixels (y going down); curves are cut into short pieces. */
typedef struct { float *seg; int n, cap, open; float k, cx, cy, sx, sy; } lg__path;

static void lg__path_seg(lg__path *p, float x0, float y0, float x1, float y1) {
    if (p->n == p->cap) {
        p->cap = p->cap * 2 + 64;
        p->seg = (float *)LOGUIA_REALLOC(p->seg, (size_t)p->cap * 4 * sizeof(float));
    }
    p->seg[4 * p->n] = x0; p->seg[4 * p->n + 1] = y0; p->seg[4 * p->n + 2] = x1; p->seg[4 * p->n + 3] = y1;
    p->n++;
}
static void lg__path_close(lg__path *p) {
    if (p->open && (p->cx != p->sx || p->cy != p->sy)) lg__path_seg(p, p->cx, p->cy, p->sx, p->sy);
    p->open = 0;
}
/* these take font units */
static void lg__path_move(lg__path *p, float x, float y) { lg__path_close(p); p->cx = p->sx = x * p->k; p->cy = p->sy = -y * p->k; p->open = 1; }
static void lg__path_line(lg__path *p, float x, float y) {
    float X = x * p->k, Y = -y * p->k;
    lg__path_seg(p, p->cx, p->cy, X, Y);
    p->cx = X; p->cy = Y;
}
static int lg__path_steps(float d) { int n = (int)lg__sqrt(d * 2) + 1; return n < 1 ? 1 : n > 24 ? 24 : n; }
static float lg__absf(float v) { return v < 0 ? -v : v; }
static void lg__path_quad(lg__path *p, float qx, float qy, float x, float y) {
    float x0 = p->cx, y0 = p->cy, x1 = qx * p->k, y1 = -qy * p->k, x2 = x * p->k, y2 = -y * p->k;
    int n = lg__path_steps(lg__absf(x1 - x0) + lg__absf(y1 - y0) + lg__absf(x2 - x1) + lg__absf(y2 - y1)), i;
    for (i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        float X = u * u * x0 + 2 * u * t * x1 + t * t * x2, Y = u * u * y0 + 2 * u * t * y1 + t * t * y2;
        lg__path_seg(p, p->cx, p->cy, X, Y);
        p->cx = X; p->cy = Y;
    }
}
static void lg__path_cubic(lg__path *p, float ax, float ay, float bx, float by, float x, float y) {
    float x0 = p->cx, y0 = p->cy, x1 = ax * p->k, y1 = -ay * p->k, x2 = bx * p->k, y2 = -by * p->k, x3 = x * p->k, y3 = -y * p->k;
    int n = lg__path_steps(lg__absf(x1 - x0) + lg__absf(y1 - y0) + lg__absf(x2 - x1) + lg__absf(y2 - y1) + lg__absf(x3 - x2) + lg__absf(y3 - y2)), i;
    for (i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        float X = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
        float Y = u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3;
        lg__path_seg(p, p->cx, p->cy, X, Y);
        p->cx = X; p->cy = Y;
    }
}

/* --- variable fonts: how far gvar moves a glyph's points at the chosen place on each axis */

/* point numbers: how many, then runs of steps from one to the next. -1: every point */
static int lg__var_points(lg__rd *r, int *out, int max) {
    int n = lg__rd8(r), i = 0, v = 0;
    if (n == 0) return -1;
    if (n & 0x80) n = (n & 0x7F) << 8 | lg__rd8(r);
    while (i < n && r->at < r->n) {
        int control = lg__rd8(r), run = (control & 0x7F) + 1;
        for (; run > 0 && i < n; run--, i++) {
            v += (int)lg__rdn(r, control & 0x80 ? 2 : 1);
            if (i < max) out[i] = v;
        }
    }
    return i < max ? i : max;
}
static void lg__var_deltas(lg__rd *r, float *out, int n) {
    int i = 0;
    while (i < n) {
        int control = r->at < r->n ? lg__rd8(r) : 0x80 | 0x3F, run = (control & 0x3F) + 1;
        for (; run > 0 && i < n; run--, i++) {
            if ((control & 0xC0) == 0x80) out[i] = 0;
            else if ((control & 0xC0) == 0x40) out[i] = (float)(short)lg__rdn(r, 2);
            else if (control & 0x40) out[i] = (float)(int)lg__rdn(r, 4);
            else out[i] = (float)(signed char)lg__rd8(r);
        }
    }
}
static float lg__var_f2(lg__rd *r) { return (float)(short)lg__rdn(r, 2) / 16384; }
/* a point the tuple does not name moves with its named neighbours on the same contour */
static float lg__var_between(float c, float c1, float c2, float d1, float d2) {
    if (c1 == c2) return d1 == d2 ? d1 : 0;
    if (c1 > c2) { float t = c1; c1 = c2; c2 = t; t = d1; d1 = d2; d2 = t; }
    if (c <= c1) return d1;
    if (c >= c2) return d2;
    return d1 + (d2 - d1) * (c - c1) / (c2 - c1);
}
static void lg__var_untouched(const float *xy, float *d, const unsigned char *named, int first, int last) {
    int n = last - first + 1, start = -1, i, j, k, a;
    for (i = first; i <= last; i++) if (named[i]) { start = i; break; }
    if (start < 0) return;
    for (i = 0; i < n; i = j) {                 /* from each named point to the next, round the contour */
        int p = first + (start - first + i) % n, q;
        for (j = i + 1; j < n && !named[first + (start - first + j) % n]; j++) ;
        q = first + (start - first + j) % n;
        for (k = i + 1; k < j; k++) {
            int m = first + (start - first + k) % n;
            for (a = 0; a < 2; a++) d[2 * m + a] = lg__var_between(xy[2 * m + a], xy[2 * p + a], xy[2 * q + a], d[2 * p + a], d[2 * q + a]);
        }
    }
}
/* Adds to move (x, y for each of `points` points and the 4 "phantom" ones after them, the first two of
   which are the left and right ends of the advance) what the font says. xy: the points as stored and
   ends: the last point of each contour, both NULL for a glyph made of others. */
static void lg__var_glyph(const lg__tt *f, int gid, int points, const float *xy, const int *ends, int contours, float *move) {
    lg__rd r = f->gvar, head, data, tuple;
    int total = points + 4, shared_n, nshared = -1, glyphs, flags, count, i, t, a, wide;
    unsigned int shared_at, array_at, from, to;
    int *shared, *own;
    float *dx, *dy, *d;
    unsigned char *named;
    if (!f->varied || !r.n) return;
    r.at = 4;
    if ((int)lg__rdn(&r, 2) != f->naxes) return;
    shared_n = (int)lg__rdn(&r, 2); shared_at = lg__rdn(&r, 4);
    glyphs = (int)lg__rdn(&r, 2); flags = (int)lg__rdn(&r, 2); array_at = lg__rdn(&r, 4);
    if (gid >= glyphs) return;
    wide = flags & 1 ? 4 : 2;
    r.at = 20 + wide * gid;
    from = lg__rdn(&r, wide); to = lg__rdn(&r, wide);
    if (wide == 2) { from *= 2; to *= 2; }
    if (to <= from || array_at > (unsigned int)r.n || to > (unsigned int)r.n - array_at) return;
    head = lg__rd_part(&r, (int)(array_at + from), (int)(to - from));
    count = (int)lg__rdn(&head, 2);
    from = lg__rdn(&head, 2);
    data = lg__rd_part(&head, (int)from, head.n - (int)from);
    shared = (int *)LOGUIA_MALLOC((size_t)total * 2 * sizeof(int));
    dx = (float *)LOGUIA_MALLOC((size_t)total * 4 * sizeof(float));
    named = (unsigned char *)LOGUIA_MALLOC((size_t)total);
    if (!shared || !dx || !named) { LOGUIA_FREE(shared); LOGUIA_FREE(dx); LOGUIA_FREE(named); return; }
    own = shared + total; dy = dx + total; d = dy + total;
    if (count & 0x8000) nshared = lg__var_points(&data, shared, total);
    tuple = data;
    for (t = 0; t < (count & 0x0FFF) && head.at < head.n; t++) {
        int size = (int)lg__rdn(&head, 2), index = (int)lg__rdn(&head, 2), npts;
        float peak[LG__AXES], lo[LG__AXES], hi[LG__AXES], scalar = 1;
        const int *list;
        lg__rd body = lg__rd_part(&data, tuple.at, size);
        tuple.at += size;
        if (index & 0x8000) for (a = 0; a < f->naxes; a++) peak[a] = lg__var_f2(&head);
        else {
            lg__rd s = f->gvar;
            if ((index & 0x0FFF) >= shared_n || shared_at > (unsigned int)s.n) break;
            s.at = (int)shared_at + (index & 0x0FFF) * f->naxes * 2;
            for (a = 0; a < f->naxes; a++) peak[a] = lg__var_f2(&s);
        }
        if (index & 0x4000) {
            for (a = 0; a < f->naxes; a++) lo[a] = lg__var_f2(&head);
            for (a = 0; a < f->naxes; a++) hi[a] = lg__var_f2(&head);
        }
        for (a = 0; a < f->naxes && scalar != 0; a++) {      /* how much of this tuple applies here */
            float v = f->axes[a].at, p = peak[a];
            if (p == 0 || v == p) continue;
            if (index & 0x4000) {
                if (lo[a] > p || p > hi[a] || (lo[a] < 0 && hi[a] > 0)) continue;
                if (v < lo[a] || v > hi[a]) scalar = 0;
                else if (v < p) scalar *= p == lo[a] ? 1 : (v - lo[a]) / (p - lo[a]);
                else scalar *= p == hi[a] ? 1 : (hi[a] - v) / (hi[a] - p);
            } else if (v == 0 || v < lg__min(0, p) || v > lg__max(0, p)) scalar = 0;
            else scalar *= v / p;
        }
        if (scalar == 0) continue;
        npts = nshared; list = shared;
        if (index & 0x2000) { npts = lg__var_points(&body, own, total); list = own; }
        if (npts < 0) {                             /* every point */
            lg__var_deltas(&body, dx, total);
            lg__var_deltas(&body, dy, total);
            for (i = 0; i < total; i++) { move[2 * i] += scalar * dx[i]; move[2 * i + 1] += scalar * dy[i]; }
            continue;
        }
        lg__var_deltas(&body, dx, npts);
        lg__var_deltas(&body, dy, npts);
        memset(d, 0, (size_t)total * 2 * sizeof(float));
        memset(named, 0, (size_t)total);
        for (i = 0; i < npts; i++)
            if (list[i] >= 0 && list[i] < total) { named[list[i]] = 1; d[2 * list[i]] = dx[i]; d[2 * list[i] + 1] = dy[i]; }
        if (xy && ends) {
            int c, first = 0;
            for (c = 0; c < contours; first = ends[c] + 1, c++)
                if (ends[c] >= first && ends[c] < points) lg__var_untouched(xy, d, named, first, ends[c]);
        }
        for (i = 0; i < 2 * total; i++) move[i] += scalar * d[i];
    }
    LOGUIA_FREE(shared); LOGUIA_FREE(dx); LOGUIA_FREE(named);
}
/* where an axis value falls between -1 and 1: by its ends, then bent as avar says */
static void lg__var_place(lg__tt *f) {
    lg__rd r = f->avar;
    int a, i, pairs;
    r.at = 8;
    f->varied = 0;
    for (a = 0; a < f->naxes; a++) {
        float v = f->axes[a].now, def = f->axes[a].def, n = 0, from0 = -1, to0 = -1;
        if (v < def && def > f->axes[a].min) n = (v - def) / (def - f->axes[a].min);
        else if (v > def && f->axes[a].max > def) n = (v - def) / (f->axes[a].max - def);
        n = lg__clamp(n, -1, 1);
        pairs = r.at < r.n ? (int)lg__rdn(&r, 2) : 0;
        for (i = 0; i < pairs && r.at < r.n; i++) {
            float from = lg__var_f2(&r), to = lg__var_f2(&r);
            if (n >= from0 && n <= from && from > from0) {
                n = to0 + (to - to0) * (n - from0) / (from - from0);
                r.at += 4 * (pairs - i - 1);
                break;
            }
            from0 = from; to0 = to;
        }
        f->axes[a].at = lg__floor(n * 16384 + 0.5f) / 16384;
        if (f->axes[a].at != 0) f->varied = 1;
    }
}

/* --- TrueType outlines (the glyf table): straight lines and quadratic curves */
/* advance: set to how much a variable font changes the glyph's advance, in font units */
static void lg__glyf_outline(const lg__tt *f, int gid, lg__path *p, const float *m, int depth, float *advance) {
    unsigned int a, b, g;
    int contours;
    if (gid < 0 || gid >= f->glyphs_total || depth > 8) return;
    if (f->loca_long) { a = lg__t32(f, f->loca + 4 * (unsigned int)gid); b = lg__t32(f, f->loca + 4 * (unsigned int)gid + 4); }
    else { a = 2 * lg__t16(f, f->loca + 2 * (unsigned int)gid); b = 2 * lg__t16(f, f->loca + 2 * (unsigned int)gid + 2); }
    if (a >= b) {                       /* an empty glyph: a space, whose width may still vary */
        float move[8] = { 0 };
        lg__var_glyph(f, gid, 0, 0, 0, 0, move);
        if (advance) *advance = move[2] - move[0];
        return;
    }
    g = f->glyf + a;
    contours = lg__ts16(f, g);
    if (contours >= 0) {
        unsigned int ends = g + 10, at;
        int points = contours ? (int)lg__t16(f, ends + 2 * (unsigned int)(contours - 1)) + 1 : 0, i, c, s0 = 0;
        unsigned char *fl;
        float *xy;
        int v = 0;
        if (points <= 0 || points > 0xFFFF) return;
        fl = (unsigned char *)LOGUIA_MALLOC((size_t)points);
        xy = (float *)LOGUIA_MALLOC((size_t)points * 2 * sizeof(float));
        at = ends + 2 * (unsigned int)contours;
        at += 2 + lg__t16(f, at);       /* past the instructions */
        for (i = 0; i < points;) {      /* flags, some of them repeated */
            int flag = at < (unsigned int)f->size ? f->data[at++] : 0, rep = 0;
            if (flag & 8) rep = at < (unsigned int)f->size ? f->data[at++] : 0;
            for (; rep >= 0 && i < points; rep--) fl[i++] = (unsigned char)flag;
        }
        for (i = 0; i < points; i++) {  /* x, then y: each a change from the point before */
            int flag = fl[i];
            if (flag & 2) { int d = at < (unsigned int)f->size ? f->data[at] : 0; at++; v += flag & 16 ? d : -d; }
            else if (!(flag & 16)) { v += lg__ts16(f, at); at += 2; }
            xy[2 * i] = (float)v;
        }
        for (i = 0, v = 0; i < points; i++) {
            int flag = fl[i];
            if (flag & 4) { int d = at < (unsigned int)f->size ? f->data[at] : 0; at++; v += flag & 32 ? d : -d; }
            else if (!(flag & 32)) { v += lg__ts16(f, at); at += 2; }
            xy[2 * i + 1] = (float)v;
        }
        if (f->varied) {
            float *move = (float *)LOGUIA_MALLOC(((size_t)points + 4) * 2 * sizeof(float));
            int *last = (int *)LOGUIA_MALLOC((size_t)contours * sizeof(int) + 1);
            if (move && last) {
                memset(move, 0, ((size_t)points + 4) * 2 * sizeof(float));
                for (c = 0; c < contours; c++) last[c] = (int)lg__t16(f, ends + 2 * (unsigned int)c);
                lg__var_glyph(f, gid, points, xy, last, contours, move);
                for (i = 0; i < points; i++) {      /* the left end of the advance stays at 0 */
                    xy[2 * i] += move[2 * i] - move[2 * points];
                    xy[2 * i + 1] += move[2 * i + 1];
                }
                if (advance) *advance = move[2 * points + 2] - move[2 * points];
            }
            LOGUIA_FREE(move); LOGUIA_FREE(last);
        }
        for (i = 0; i < points; i++) {  /* through the transform of a composite glyph */
            float x = xy[2 * i], y = xy[2 * i + 1];
            xy[2 * i] = m[0] * x + m[2] * y + m[4];
            xy[2 * i + 1] = m[1] * x + m[3] * y + m[5];
        }
        for (c = 0; c < contours; c++) {
            int e = (int)lg__t16(f, ends + 2 * (unsigned int)c), n = e - s0 + 1, first = -1, j, pend = 0;
            float px = 0, py = 0, sx, sy;
            if (n <= 0 || e >= points) break;
            for (j = 0; j < n; j++) if (fl[s0 + j] & 1) { first = j; break; }
            /* start on a point that is on the curve; when there is none, half-way between the last and the first */
            if (first >= 0) { sx = xy[2 * (s0 + first)]; sy = xy[2 * (s0 + first) + 1]; }
            else { sx = (xy[2 * s0] + xy[2 * e]) / 2; sy = (xy[2 * s0 + 1] + xy[2 * e + 1]) / 2; }
            lg__path_move(p, sx, sy);
            for (j = first >= 0 ? 1 : 0; j <= (first >= 0 ? n : n - 1); j++) {
                int i2 = s0 + (first >= 0 ? (first + j) % n : j);
                float x = xy[2 * i2], y = xy[2 * i2 + 1];
                if (fl[i2] & 1) {
                    if (pend) lg__path_quad(p, px, py, x, y); else lg__path_line(p, x, y);
                    pend = 0;
                } else {
                    if (pend) lg__path_quad(p, px, py, (px + x) / 2, (py + y) / 2);     /* two off points: one on point is between them */
                    px = x; py = y; pend = 1;
                }
            }
            if (pend) lg__path_quad(p, px, py, sx, sy);
            lg__path_close(p);
            s0 = e + 1;
        }
        LOGUIA_FREE(fl); LOGUIA_FREE(xy);
    } else {                            /* made of other glyphs, each moved, maybe turned or scaled */
        unsigned int at = g + 10, flags;
        float *move = 0, origin = 0;
        int parts = 0, part = 0;
        if (f->varied) {                /* a composite glyph varies where its parts are put */
            unsigned int scan = at;
            do {
                flags = lg__t16(f, scan);
                scan += 4 + (flags & 1 ? 4 : 2) + (flags & 8 ? 2 : flags & 0x40 ? 4 : flags & 0x80 ? 8 : 0);
                parts++;
            } while ((flags & 0x20) && scan < (unsigned int)f->size && parts < 4096);
            move = (float *)LOGUIA_MALLOC(((size_t)parts + 4) * 2 * sizeof(float));
            if (move) {
                memset(move, 0, ((size_t)parts + 4) * 2 * sizeof(float));
                lg__var_glyph(f, gid, parts, 0, 0, 0, move);
                origin = move[2 * parts];
                if (advance) *advance = move[2 * parts + 2] - origin;
            }
        }
        do {
            float t[4] = { 1, 0, 0, 1 }, dx, dy, mm[6];
            int child;
            flags = lg__t16(f, at); child = (int)lg__t16(f, at + 2); at += 4;
            if (flags & 1) { dx = (float)lg__ts16(f, at); dy = (float)lg__ts16(f, at + 2); at += 4; }
            else { dx = (float)(signed char)(at < (unsigned int)f->size ? f->data[at] : 0); dy = (float)(signed char)(at + 1 < (unsigned int)f->size ? f->data[at + 1] : 0); at += 2; }
            if (!(flags & 2)) dx = dy = 0;      /* matched points: rare, left where they are */
            else if (move && part < parts) { dx += move[2 * part] - origin; dy += move[2 * part + 1]; }
            part++;
            if (flags & 8) { t[0] = t[3] = (float)lg__ts16(f, at) / 16384; at += 2; }
            else if (flags & 0x40) { t[0] = (float)lg__ts16(f, at) / 16384; t[3] = (float)lg__ts16(f, at + 2) / 16384; at += 4; }
            else if (flags & 0x80) { t[0] = (float)lg__ts16(f, at) / 16384; t[1] = (float)lg__ts16(f, at + 2) / 16384; t[2] = (float)lg__ts16(f, at + 4) / 16384; t[3] = (float)lg__ts16(f, at + 6) / 16384; at += 8; }
            mm[0] = m[0] * t[0] + m[2] * t[1]; mm[1] = m[1] * t[0] + m[3] * t[1];
            mm[2] = m[0] * t[2] + m[2] * t[3]; mm[3] = m[1] * t[2] + m[3] * t[3];
            mm[4] = m[0] * dx + m[2] * dy + m[4]; mm[5] = m[1] * dx + m[3] * dy + m[5];
            lg__glyf_outline(f, child, p, mm, depth + 1, 0);
        } while ((flags & 0x20) && at < (unsigned int)f->size);
        LOGUIA_FREE(move);
    }
}

/* --- CFF and CFF2 outlines (OpenType .otf): little programs that draw lines and cubic curves */
static lg__rd lg__cff_index(lg__rd *r, int ver) {      /* an INDEX at r's place; r moves past it */
    int start = r->at, count = (int)lg__rdn(r, ver == 2 ? 4 : 2), size, last;
    if (count <= 0) return lg__rd_part(r, start, r->at - start);
    size = lg__rd8(r);
    if (size < 1 || size > 4 || count > r->n / size) { r->at = r->n; return lg__rd_make(r->p, 0); }
    r->at += size * count;
    last = (int)lg__rdn(r, size);
    r->at += last - 1;
    return lg__rd_part(r, start, r->at - start);
}
static int lg__cff_count(lg__rd idx, int ver) { idx.at = 0; return (int)lg__rdn(&idx, ver == 2 ? 4 : 2); }
static lg__rd lg__cff_get(lg__rd idx, int ver, int i) {
    int cs = ver == 2 ? 4 : 2, count, size, a, b;
    idx.at = 0;
    count = (int)lg__rdn(&idx, cs); size = lg__rd8(&idx);
    if (i < 0 || i >= count || size < 1 || size > 4 || count >= idx.n / size) return lg__rd_make(idx.p, 0);
    idx.at = cs + 1 + i * size;
    a = (int)lg__rdn(&idx, size); b = (int)lg__rdn(&idx, size);
    return lg__rd_part(&idx, cs + (count + 1) * size + a, b - a);
}
static lg__rd lg__cff_index_at(lg__rd table, int at, int ver) {
    lg__rd r = table;
    if (at <= 0 || at >= table.n) return lg__rd_make(table.p, 0);
    r.at = at;
    return lg__cff_index(&r, ver);
}
/* the numbers in front of the key in a DICT; returns how many there were */
static int lg__dict(lg__rd d, int key, int max, int *out) {
    d.at = 0;
    while (d.at < d.n) {
        int n = 0, op;
        while (d.at < d.n && d.p[d.at] >= 28 && d.p[d.at] != 31 && d.p[d.at] != 255) {
            int b0 = lg__rd8(&d), v = 0;
            if (b0 == 30) {             /* a real number: skipped, Loguia needs none */
                while (d.at < d.n) { int b = lg__rd8(&d); if ((b & 15) == 15 || (b >> 4) == 15) break; }
            } else if (b0 == 28) v = (int)(short)lg__rdn(&d, 2);
            else if (b0 == 29) v = (int)lg__rdn(&d, 4);
            else if (b0 < 247) v = b0 - 139;
            else if (b0 < 251) v = (b0 - 247) * 256 + lg__rd8(&d) + 108;
            else v = -(b0 - 251) * 256 - lg__rd8(&d) - 108;
            if (n < max) out[n] = v;
            n++;
        }
        if (d.at >= d.n) break;
        op = lg__rd8(&d);
        if (op == 12) op = 0x100 | lg__rd8(&d);
        if (op == key) return n;
    }
    return 0;
}
static int lg__cff_bias(int count) { return count < 1240 ? 107 : count < 33900 ? 1131 : 32768; }
/* how many numbers each blended value carries in a CFF2 font, for the variation data number vs */
static int lg__cff_regions(const lg__tt *f, int vs) {
    lg__rd v = f->vstore;
    int count, at;
    v.at = 2 + 6;                       /* the length, the format and the region list come first */
    count = (int)lg__rdn(&v, 2);
    if (vs < 0 || vs >= count) return 0;
    v.at = 2 + 8 + 4 * vs;
    at = (int)lg__rdn(&v, 4);
    v.at = 2 + at + 4;
    return (int)lg__rdn(&v, 2);
}
/* a CID-keyed or CFF2 font keeps its subroutines per group of glyphs: the group of glyph gid */
static int lg__cff_fd(const lg__tt *f, int gid) {
    lg__rd r = f->fdselect;
    int format, n, i;
    if (!r.n) return 0;
    format = lg__rd8(&r);
    if (format == 0) { r.at = 1 + gid; return lg__rd8(&r); }
    if (format == 3 || format == 4) {
        int w = format == 3 ? 2 : 4, first, fd, next;
        n = (int)lg__rdn(&r, w);
        first = (int)lg__rdn(&r, w);
        for (i = 0; i < n; i++) {
            fd = (int)lg__rdn(&r, format == 3 ? 1 : 2);
            next = (int)lg__rdn(&r, w);
            if (gid >= first && gid < next) return fd;
            first = next;
        }
    }
    return 0;
}
static void lg__cff_curve(lg__path *p, float *x, float *y, float d1, float d2, float d3, float d4, float d5, float d6) {
    float ax = *x + d1, ay = *y + d2, bx = ax + d3, by = ay + d4;
    *x = bx + d5; *y = by + d6;
    lg__path_cubic(p, ax, ay, bx, by, *x, *y);
}
static void lg__cff_line(lg__path *p, float *x, float *y, float dx, float dy) { *x += dx; *y += dy; lg__path_line(p, *x, *y); }

static int lg__cff_outline(const lg__tt *f, int gid, lg__path *p) {
    lg__rd b = lg__cff_get(f->charstrings, f->cff, gid), subrs = f->subrs, stack[10];
    float s[513], x = 0, y = 0;
    int sp = 0, depth = 0, header = 1, maskbits = 0, vs = 0, i, clear;
    if (f->fdarray.n) {                 /* the subroutines of this glyph's group */
        lg__rd fd = lg__cff_get(f->fdarray, f->cff, lg__cff_fd(f, gid));
        int pv[2] = { 0, 0 }, so = 0, vv = 0;
        if (lg__dict(fd, 18, 2, pv) >= 2) {
            lg__rd priv = lg__rd_part(&f->cfftab, pv[1], pv[0]);
            if (lg__dict(priv, 19, 1, &so) >= 1) subrs = lg__cff_index_at(f->cfftab, pv[1] + so, f->cff);
            else subrs = lg__rd_make(priv.p, 0);
            if (lg__dict(priv, 22, 1, &vv) >= 1) vs = vv;
        }
    }
    if (!b.n) return 0;
    for (;;) {
        int b0;
        if (b.at >= b.n) {              /* the end of a subroutine (CFF2 has no return) or of the glyph */
            if (depth > 0) { b = stack[--depth]; continue; }
            break;
        }
        b0 = lg__rd8(&b);
        i = 0; clear = 1;
        switch (b0) {
        case 19: case 20:               /* hintmask, cntrmask: hints, skipped */
            if (header) maskbits += sp / 2;
            header = 0;
            b.at += (maskbits + 7) / 8;
            break;
        case 1: case 3: case 18: case 23: maskbits += sp / 2; break;       /* stems: only counted */
        case 21: if (sp < 2) return 0; header = 0; lg__path_close(p); x += s[sp - 2]; y += s[sp - 1]; lg__path_move(p, x, y); break;
        case 4: if (sp < 1) return 0; header = 0; lg__path_close(p); y += s[sp - 1]; lg__path_move(p, x, y); break;
        case 22: if (sp < 1) return 0; header = 0; lg__path_close(p); x += s[sp - 1]; lg__path_move(p, x, y); break;
        case 5: for (; i + 1 < sp; i += 2) lg__cff_line(p, &x, &y, s[i], s[i + 1]); break;
        case 6: case 7: {               /* hlineto, vlineto: the lines take turns */
            int h = b0 == 6;
            for (; i < sp; i++, h = !h) lg__cff_line(p, &x, &y, h ? s[i] : 0, h ? 0 : s[i]);
            break;
        }
        case 30: case 31: {             /* vhcurveto, hvcurveto */
            int h = b0 == 31;
            for (; i + 3 < sp; i += 4, h = !h) {
                float last = sp - i == 5 ? s[i + 4] : 0;
                if (h) lg__cff_curve(p, &x, &y, s[i], 0, s[i + 1], s[i + 2], last, s[i + 3]);
                else lg__cff_curve(p, &x, &y, 0, s[i], s[i + 1], s[i + 2], s[i + 3], last);
            }
            break;
        }
        case 8: for (; i + 5 < sp; i += 6) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]); break;
        case 24:                        /* rcurveline */
            for (; i + 5 < sp - 2; i += 6) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]);
            if (i + 1 < sp) lg__cff_line(p, &x, &y, s[i], s[i + 1]);
            break;
        case 25:                        /* rlinecurve */
            for (; i + 1 < sp - 6; i += 2) lg__cff_line(p, &x, &y, s[i], s[i + 1]);
            if (i + 5 < sp) lg__cff_curve(p, &x, &y, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5]);
            break;
        case 26: case 27: {             /* vvcurveto, hhcurveto */
            float first = 0;
            if (sp & 1) first = s[i++];
            for (; i + 3 < sp; i += 4, first = 0) {
                if (b0 == 27) lg__cff_curve(p, &x, &y, s[i], first, s[i + 1], s[i + 2], s[i + 3], 0);
                else lg__cff_curve(p, &x, &y, first, s[i], s[i + 1], s[i + 2], 0, s[i + 3]);
            }
            break;
        }
        case 10: case 29: {             /* callsubr, callgsubr */
            lg__rd list = b0 == 10 ? subrs : f->gsubrs;
            int v;
            if (sp < 1 || depth >= 10) return 0;
            v = (int)s[--sp] + lg__cff_bias(lg__cff_count(list, f->cff));
            stack[depth++] = b;
            b = lg__cff_get(list, f->cff, v);
            if (!b.n) return 0;
            clear = 0;
            break;
        }
        case 11: if (depth <= 0) return 0; b = stack[--depth]; clear = 0; break;    /* return */
        case 14: lg__path_close(p); return 1;                                       /* endchar */
        case 15: if (sp >= 1) vs = (int)s[sp - 1]; break;                          /* vsindex (CFF2) */
        case 16: {                      /* blend (CFF2): the default values stay, the changes for other weights go */
            int n, k = lg__cff_regions(f, vs), base;
            if (sp < 1) return 0;
            n = (int)s[sp - 1];
            base = sp - 1 - n * (k + 1);
            if (n < 0 || base < 0) return 0;
            sp = base + n;
            clear = 0;
            break;
        }
        case 12: {                      /* the flex curves */
            int b1 = lg__rd8(&b);
            float dx, dy, d6;
            if (b1 == 35 && sp >= 13) {
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], s[5]);
                lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], s[10], s[11]);
            } else if (b1 == 34 && sp >= 7) {
                lg__cff_curve(p, &x, &y, s[0], 0, s[1], s[2], s[3], 0);
                lg__cff_curve(p, &x, &y, s[4], 0, s[5], -s[2], s[6], 0);
            } else if (b1 == 36 && sp >= 9) {
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], 0);
                lg__cff_curve(p, &x, &y, s[5], 0, s[6], s[7], s[8], -(s[1] + s[3] + s[7]));
            } else if (b1 == 37 && sp >= 11) {
                dx = s[0] + s[2] + s[4] + s[6] + s[8]; dy = s[1] + s[3] + s[5] + s[7] + s[9]; d6 = s[10];
                lg__cff_curve(p, &x, &y, s[0], s[1], s[2], s[3], s[4], s[5]);
                if (lg__absf(dx) > lg__absf(dy)) lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], d6, -dy);
                else lg__cff_curve(p, &x, &y, s[6], s[7], s[8], s[9], -dx, d6);
            } else return 0;
            break;
        }
        default: {                      /* a number */
            float v;
            if (b0 == 28) v = (float)(short)lg__rdn(&b, 2);
            else if (b0 == 255) v = (float)(int)lg__rdn(&b, 4) / 65536.0f;
            else if (b0 >= 32 && b0 <= 246) v = (float)(b0 - 139);
            else if (b0 >= 247 && b0 <= 250) v = (float)((b0 - 247) * 256 + lg__rd8(&b) + 108);
            else if (b0 >= 251 && b0 <= 254) v = (float)(-(b0 - 251) * 256 - lg__rd8(&b) - 108);
            else return 0;
            if (sp >= 513) return 0;
            s[sp++] = v;
            clear = 0;
        }
        }
        if (clear) sp = 0;
    }
    lg__path_close(p);
    return 1;
}

/* --- the rasteriser: how much of every pixel the edges cover, added up along each row */
static void lg__raster_line(float *a, int stride, int h, float x0, float y0, float x1, float y1) {
    float dir = 1, dxdy, x, lim = (float)(stride - 2);
    int y, yend;
    if (y0 == y1) return;
    if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1; }
    dxdy = (x1 - x0) / (y1 - y0);
    x = x0;
    if (y0 < 0) { x -= y0 * dxdy; y0 = 0; }
    yend = (int)-lg__floor(-y1);
    if (yend > h) yend = h;
    for (y = (int)lg__floor(y0); y < yend; y++) {
        float *row = a + y * stride;
        float dy = lg__min((float)(y + 1), y1) - lg__max((float)y, y0), xn = x + dxdy * dy, d = dy * dir;
        float xa = lg__clamp(lg__min(x, xn), 0, lim), xb = lg__clamp(lg__max(x, xn), 0, lim), xaf = lg__floor(xa), xbc = -lg__floor(-xb);
        int xai = (int)xaf, xbi = (int)xbc;
        if (xbi <= xai + 1) {
            float mid = 0.5f * (xa + xb) - xaf;
            row[xai] += d - d * mid;
            row[xai + 1] += d * mid;
        } else {
            float sl = 1 / (xb - xa), f0 = xa - xaf, a0 = 0.5f * sl * (1 - f0) * (1 - f0), f1 = xb - xbc + 1, am = 0.5f * sl * f1 * f1;
            row[xai] += d * a0;
            if (xbi == xai + 2) row[xai + 1] += d * (1 - a0 - am);
            else {
                float a1 = sl * (1.5f - f0);
                int xi;
                row[xai + 1] += d * (a1 - a0);
                for (xi = xai + 2; xi < xbi - 1; xi++) row[xi] += d * sl;
                row[xbi - 1] += d * (1 - (a1 + (float)(xbi - xai - 3) * sl) - am);
            }
            row[xbi] += d * am;
        }
        x = xn;
    }
}

static void lg__tt_sync(lg__tt *f) {
    f->font.pixels = f->pixels_own; f->font.glyphs = f->glyphs; f->font.glyph_count = f->count;
    f->font.version++;
    if (lg__c.font.source == f) lg__c.font = f->font;
}
#ifndef LOGUIA_NO_DEFAULT_FONT
/* the built-in characters, with room below them for those of faces and fallbacks */
static void lg__tt_builtin(lg__tt *f, int big) {
    const char *const *rle = lg__font_rle;
    const lg_glyph *glyphs = lg__glyphs;
    int w = LG__ATLAS_W, h = LG__ATLAS_H, n = LG__FONT_GLYPHS, i;
    float line = LG__FONT_LINE, scale = 1;
    unsigned char *pixels;
    lg_glyph *own;
#ifdef LG__FONT2_GLYPHS
    if (big) { rle = lg__font2_rle; glyphs = lg__glyphs2; w = LG__ATLAS2_W; h = LG__ATLAS2_H; n = LG__FONT2_GLYPHS; line = LG__FONT2_LINE; scale = 2; }
#endif
    (void)big;
    pixels = lg__unpack_font(rle, w * h);
    own = (lg_glyph *)LOGUIA_MALLOC((size_t)n * sizeof *own);
    if (!pixels || !own) { LOGUIA_FREE(pixels); LOGUIA_FREE(own); return; }
    memcpy(own, glyphs, (size_t)n * sizeof *own);
    LOGUIA_FREE(f->pixels_own); LOGUIA_FREE(f->glyphs);
    f->pixels_own = pixels; f->glyphs = own; f->count = f->cap = n; f->full = 0;
    f->font.width = w; f->font.height = h;
    f->font.line_height = line; f->font.scale = scale;
    f->top = 0;
    for (i = 0; i < n; i++) if (own[i].cp == 'H') f->top = (float)(own[i].yo + own[i].h);     /* the baseline */
    f->pen_x = 0; f->pen_y = h; f->row_h = 0;
    lg__tt_sync(f);
}
#endif
/* starts the picture again: for another screen scale, or when it is full */
static void lg__tt_reset(lg__tt *f, float scale) {
    float lh;
    if (scale <= 0) scale = 1;
    f->scale = scale;
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (f->builtin) { lg__tt_builtin(f, scale >= 1.25f); return; }
#endif
    f->k = f->pixels * scale / (float)f->units;
    lh = (float)(f->ascent - f->descent + f->gap) * f->k;
    f->font.line_height = lg__floor(lh + 0.5f);
    f->top = lg__floor((float)f->ascent * f->k + (float)f->gap * f->k / 2 + 0.5f);
    f->font.scale = scale;
    if (!f->pixels_own) {
        f->font.width = f->pixels * scale > 40 ? 1024 : 512;
        f->font.height = 256;
        f->pixels_own = (unsigned char *)LOGUIA_MALLOC((size_t)f->font.width * (size_t)f->font.height);
    }
    memset(f->pixels_own, 0, (size_t)f->font.width * (size_t)f->font.height);
    f->pixels_own[0] = f->pixels_own[1] = f->pixels_own[f->font.width] = f->pixels_own[f->font.width + 1] = 255;    /* the solid corner */
    f->count = 0; f->full = 0;
    f->pen_x = 4; f->pen_y = 0; f->row_h = 4;
    lg__tt_sync(f);
}
/* a taller picture. What this frame has drawn already points into the picture by fractions of
   its height: those are corrected, so nothing moves. */
static int lg__tt_grow(lg__tt *f) {
    lg__ctx *c = &lg__c;
    int old = f->font.height, i;
    unsigned int k;
    if (old >= 4096) return 0;
    f->pixels_own = (unsigned char *)LOGUIA_REALLOC(f->pixels_own, (size_t)f->font.width * (size_t)old * 2);
    memset(f->pixels_own + (size_t)f->font.width * (size_t)old, 0, (size_t)f->font.width * (size_t)old);
    f->font.height = old * 2;
    if (c->font.source == f)
        for (i = 0; i < c->ncmd; i++) {
            unsigned int lo = 0xFFFFFFFFu, hi = 0;
            if (c->cmds[i].texture) continue;
            for (k = 0; k < c->cmds[i].index_count; k++) {
                unsigned int v = c->idx[c->cmds[i].first_index + k];
                if (v < lo) lo = v;
                if (v > hi) hi = v;
            }
            for (k = lo; k <= hi && lo <= hi; k++) c->v[k].v *= 0.5f;
        }
    return 1;
}
/* A character drawn at another size than the font's (style.font_scale) is kept as its own glyph:
   its key is the character with the size above it, in eighths (LG__ZOOM_SHIFT). */
#define LG__ZOOM_SHIFT 21
#define LG__GLYPH_ID (1u << 30)
/* the face, 0 to 7, in the key bits left over: 28, 29 and 31 */
#define LG__FACE_BITS(face) ((((unsigned int)(face) & 3u) << 28) | (((unsigned int)(face) >> 2) << 31))
static const lg_glyph *lg__tt_add(lg__tt *f, unsigned int key) {
    lg__path p;
    lg_glyph g;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    const lg__tt *src = f;
    unsigned int cp = key & ((1u << LG__ZOOM_SHIFT) - 1), eighths = (key >> LG__ZOOM_SHIFT) & 127u;
    float zoom = eighths ? (float)eighths / 8 : 1, widen = 0, adv;
    int gid = 0, i, w = 0, h = 0, lo = 0, hi = f->count, guard = 0;
    if (key & LG__GLYPH_ID) {
        if (f->builtin) return 0;
        if (cp >= (unsigned int)f->glyphs_total) return 0;
        gid = (int)cp;
    } else {
        int face = (int)(((key >> 28) & 3u) | ((key >> 31) << 2));
        if (face && f->faces[face - 1] && (gid = lg__tt_gid(f->faces[face - 1], cp)) != 0) src = f->faces[face - 1];
        else for (; src && guard < 16; src = src->next, guard++) if (!src->builtin && (gid = lg__tt_gid(src, cp)) != 0) break;
        if (!gid || !src) return 0;
    }
    if (f->full) return 0;
    memset(&p, 0, sizeof p);
    memset(&g, 0, sizeof g);
    p.k = f->pixels * f->font.scale * zoom / (float)src->units;
    if (src->cff) lg__cff_outline(src, gid, &p);
    else { static const float id[6] = { 1, 0, 0, 1, 0, 0 }; lg__glyf_outline(src, gid, &p, id, 0, &widen); }
    for (i = 0; i < p.n; i++) {
        x0 = lg__min(x0, lg__min(p.seg[4 * i], p.seg[4 * i + 2])); x1 = lg__max(x1, lg__max(p.seg[4 * i], p.seg[4 * i + 2]));
        y0 = lg__min(y0, lg__min(p.seg[4 * i + 1], p.seg[4 * i + 3])); y1 = lg__max(y1, lg__max(p.seg[4 * i + 1], p.seg[4 * i + 3]));
    }
    g.cp = key;
    adv = (float)lg__t16(src, src->hmtx + 4 * (unsigned int)(gid < src->hmetrics ? gid : src->hmetrics - 1)) + widen;
    g.adv = (unsigned short)lg__floor(lg__clamp(adv * p.k, 0, 60000) + 0.5f);
    /* a damaged font can put points anywhere: such a character is left blank */
    if (p.n && x0 > -16000 && y0 > -16000 && x1 < 16000 && y1 < 16000) {
        x0 = lg__floor(x0); y0 = lg__floor(y0);
        w = (int)-lg__floor(-x1) - (int)x0; h = (int)-lg__floor(-y1) - (int)y0;
        if (w + 2 > f->font.width || h > 1000) w = h = 0;
    }
    if (w > 0 && h > 0) {
        int stride = w + 2, y, x;
        float *a;
        if (f->pen_x + w + 2 > f->font.width) { f->pen_x = 0; f->pen_y += f->row_h; f->row_h = 0; }    /* a new shelf */
        while (f->pen_y + h + 2 > f->font.height)
            if (!lg__tt_grow(f)) { f->full = 1; LOGUIA_FREE(p.seg); return 0; }      /* starts again next frame */
        if (stride * h > f->acc_cap) { f->acc_cap = stride * h; f->acc = (float *)LOGUIA_REALLOC(f->acc, (size_t)f->acc_cap * sizeof(float)); }
        a = f->acc;
        memset(a, 0, (size_t)(stride * h) * sizeof(float));
        for (i = 0; i < p.n; i++)
            lg__raster_line(a, stride, h, p.seg[4 * i] - x0, p.seg[4 * i + 1] - y0, p.seg[4 * i + 2] - x0, p.seg[4 * i + 3] - y0);
        for (y = 0; y < h; y++) {
            float sum = 0;
            unsigned char *out = f->pixels_own + (size_t)(f->pen_y + 1 + y) * (size_t)f->font.width + (size_t)(f->pen_x + 1);
            for (x = 0; x < w; x++) {
                float v;
                sum += a[y * stride + x];
                v = lg__absf(sum);
                out[x] = (unsigned char)(v >= 1 ? 255 : v * 255 + 0.5f);
            }
        }
        g.x = (unsigned short)(f->pen_x + 1); g.y = (unsigned short)(f->pen_y + 1);
        g.w = (unsigned short)w; g.h = (unsigned short)h;
        g.xo = (short)x0; g.yo = (short)(y0 + lg__floor(f->top * zoom + 0.5f));
        f->pen_x += w + 2;
        if (h + 2 > f->row_h) f->row_h = h + 2;
    }
    LOGUIA_FREE(p.seg);
    while (lo < hi) { int mid = (lo + hi) / 2; if (f->glyphs[mid].cp < key) lo = mid + 1; else hi = mid; }
    if (f->count == f->cap) { f->cap = f->cap * 2 + 128; f->glyphs = (lg_glyph *)LOGUIA_REALLOC(f->glyphs, (size_t)f->cap * sizeof *f->glyphs); }
    memmove(f->glyphs + lo + 1, f->glyphs + lo, (size_t)(f->count - lo) * sizeof *f->glyphs);
    f->glyphs[lo] = g;
    f->count++;
    lg__tt_sync(f);
    return &f->glyphs[lo];
}

LGDEF lg_font *lg_font_load(const void *data, int size, float pixels) {
    const unsigned char *d = (const unsigned char *)data;
    unsigned int font = 0, head, hhea, maxp, cmap, n, i, len, best = 0, cff, len2;
    int best_rank = 0;
    lg__tt *f;
    if (!d || size < 12 || !(pixels > 0)) return 0;
    f = (lg__tt *)LOGUIA_MALLOC(sizeof *f);
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->data = d; f->size = size;
    if (memcmp(d, "ttcf", 4) == 0) font = lg__t32(f, 12);       /* a collection: its first font */
    head = lg__tt_table(f, font, "head", 0); hhea = lg__tt_table(f, font, "hhea", 0);
    maxp = lg__tt_table(f, font, "maxp", 0); cmap = lg__tt_table(f, font, "cmap", 0);
    f->hmtx = lg__tt_table(f, font, "hmtx", 0);
    f->units = (int)lg__t16(f, head + 18); f->loca_long = lg__ts16(f, head + 50) != 0;
    f->glyphs_total = (int)lg__t16(f, maxp + 4); f->hmetrics = (int)lg__t16(f, hhea + 34);
    f->ascent = lg__ts16(f, hhea + 4); f->descent = lg__ts16(f, hhea + 6); f->gap = lg__ts16(f, hhea + 8);
    n = lg__t16(f, cmap + 2);
    for (i = 0; i < n; i++) {           /* the best map from characters to glyphs: all of Unicode first */
        unsigned int pl = lg__t16(f, cmap + 4 + 8 * i), enc = lg__t16(f, cmap + 6 + 8 * i), at = cmap + lg__t32(f, cmap + 8 + 8 * i);
        int format = (int)lg__t16(f, at), rank = 0;
        if (format == 12 && (pl == 0 || (pl == 3 && enc == 10))) rank = 2;
        else if (format == 4 && (pl == 0 || (pl == 3 && (enc == 1 || enc == 0)))) rank = 1;
        if (rank > best_rank) { best_rank = rank; best = at; f->cmap_format = format; }
    }
    f->cmap = best;
    f->glyf = lg__tt_table(f, font, "glyf", 0); f->loca = lg__tt_table(f, font, "loca", 0);
    if ((cff = lg__tt_table(f, font, "CFF ", &len)) != 0) {
        lg__rd r = lg__rd_make(d + cff, (int)len), top;
        int v[2] = { 0, 0 };
        f->cff = 1;
        f->cfftab = r;
        r.at = r.n > 2 ? r.p[2] : 0;
        lg__cff_index(&r, 1);                                   /* the names */
        top = lg__cff_get(lg__cff_index(&r, 1), 1, 0);          /* the top DICT */
        lg__cff_index(&r, 1);                                   /* the strings */
        f->gsubrs = lg__cff_index(&r, 1);
        if (lg__dict(top, 17, 1, v)) f->charstrings = lg__cff_index_at(f->cfftab, v[0], 1);
        if (lg__dict(top, 0x124, 1, v)) f->fdarray = lg__cff_index_at(f->cfftab, v[0], 1);
        if (lg__dict(top, 0x125, 1, v)) f->fdselect = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
        if (lg__dict(top, 18, 2, v) >= 2) {
            lg__rd priv = lg__rd_part(&f->cfftab, v[1], v[0]);
            int so = 0;
            if (lg__dict(priv, 19, 1, &so)) f->subrs = lg__cff_index_at(f->cfftab, v[1] + so, 1);
        }
    } else if ((cff = lg__tt_table(f, font, "CFF2", &len2)) != 0) {
        lg__rd r = lg__rd_make(d + cff, (int)len2), top;
        int v[2] = { 0, 0 }, hdr = r.n > 4 ? r.p[2] : 0, tl = r.n > 4 ? r.p[3] << 8 | r.p[4] : 0;
        f->cff = 2;
        f->cfftab = r;
        top = lg__rd_part(&r, hdr, tl);
        r.at = hdr + tl;
        f->gsubrs = lg__cff_index(&r, 2);
        if (lg__dict(top, 17, 1, v)) f->charstrings = lg__cff_index_at(f->cfftab, v[0], 2);
        if (lg__dict(top, 0x124, 1, v)) f->fdarray = lg__cff_index_at(f->cfftab, v[0], 2);
        if (lg__dict(top, 0x125, 1, v)) f->fdselect = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
        if (lg__dict(top, 24, 1, v)) f->vstore = lg__rd_part(&f->cfftab, v[0], f->cfftab.n - v[0]);
    }
    if (!head || !hhea || !f->hmtx || !f->cmap || f->units <= 0 || f->hmetrics <= 0 ||
        (f->cff ? !f->charstrings.n : (!f->glyf || !f->loca))) { LOGUIA_FREE(f); return 0; }
    {
        unsigned int fvar, gvar, avar, flen = 0, glen = 0, alen = 0;
        fvar = lg__tt_table(f, font, "fvar", &flen);
        gvar = lg__tt_table(f, font, "gvar", &glen);
        avar = lg__tt_table(f, font, "avar", &alen);
        if (fvar && gvar && !f->cff) {          /* CFF2 fonts stay at their default */
            lg__rd r = lg__rd_make(d + fvar, (int)flen);
            int at, na, step, a;
            r.at = 4;
            at = (int)lg__rdn(&r, 2); r.at += 2;
            na = (int)lg__rdn(&r, 2); step = (int)lg__rdn(&r, 2);
            if (na > 0 && na <= LG__AXES && step >= 20 && at + na * step <= r.n) {
                for (a = 0; a < na; a++) {
                    r.at = at + a * step;
                    for (i = 0; i < 4; i++) f->axes[a].tag[i] = (char)lg__rd8(&r);
                    f->axes[a].min = (float)(int)lg__rdn(&r, 4) / 65536;
                    f->axes[a].def = f->axes[a].now = (float)(int)lg__rdn(&r, 4) / 65536;
                    f->axes[a].max = (float)(int)lg__rdn(&r, 4) / 65536;
                }
                f->naxes = na;
                f->gvar = lg__rd_make(d + gvar, (int)glen);
                if (avar) f->avar = lg__rd_make(d + avar, (int)alen);
            }
        }
    }
    f->pixels = lg__clamp(pixels, 4, 256);
    f->font.source = f;
    lg__tt_reset(f, lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1);
    return &f->font;
}
#ifndef LOGUIA_NO_STDIO
LGDEF lg_font *lg_font_load_file(const char *path, float pixels) {
    FILE *fp = fopen(path, "rb");
    long n;
    unsigned char *d;
    lg_font *font = 0;
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END); n = ftell(fp); fseek(fp, 0, SEEK_SET);
    d = n > 0 && n < 0x7FFFFFFF ? (unsigned char *)LOGUIA_MALLOC((size_t)n) : 0;
    if (d && fread(d, 1, (size_t)n, fp) == (size_t)n) font = lg_font_load(d, (int)n, pixels);
    fclose(fp);
    if (font) ((lg__tt *)font->source)->own_data = d;
    else LOGUIA_FREE(d);
    return font;
}
#endif
static int lg__font_axis_at(const lg__tt *f, const char *tag) {
    int a;
    if (!f || !tag || strlen(tag) != 4) return -1;
    for (a = 0; a < f->naxes; a++) if (!memcmp(f->axes[a].tag, tag, 4)) return a;
    return -1;
}
LGDEF int lg_font_axis(const lg_font *font, const char *tag, float *min, float *def, float *max) {
    const lg__tt *f = font ? (const lg__tt *)font->source : 0;
    int a = lg__font_axis_at(f, tag);
    if (a < 0) return 0;
    if (min) *min = f->axes[a].min;
    if (def) *def = f->axes[a].def;
    if (max) *max = f->axes[a].max;
    return 1;
}
LGDEF int lg_font_set_axis(lg_font *font, const char *tag, float value) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    int a = lg__font_axis_at(f, tag);
    if (a < 0 || value != value) return 0;
    value = lg__clamp(value, f->axes[a].min, f->axes[a].max);
    if (value == f->axes[a].now) return 1;
    f->axes[a].now = value;
    lg__var_place(f);
#ifdef LOGUIA_SHAPING
    if (f->shaper) { hb_font_destroy(f->shaper); f->shaper = 0; }      /* made again at the new place */
#endif
    lg__tt_reset(f, f->scale);          /* the characters are drawn again */
    return 1;
}
LGDEF void lg_font_fallback(lg_font *font, lg_font *other) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    if (!f || (other && other->source == f)) return;
    f->next = other ? (lg__tt *)other->source : 0;
    lg__tt_reset(f, f->scale);          /* characters drawn before may come out differently now */
}
LGDEF int lg_font_family(lg_font *font, const char *name, lg_font *face) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    int i, at = -1;
    if (!f || !name || !*name || strlen(name) >= sizeof f->face_names[0] || (face && (!face->source || face->source == f))) return 0;
    for (i = 0; i < 7; i++) if (!strcmp(f->face_names[i], name)) at = i;
    for (i = 0; i < 7 && at < 0; i++) if (!f->face_names[i][0]) at = i;
    if (at < 0) return 0;
    f->faces[at] = face ? (lg__tt *)face->source : 0;
    strcpy(f->face_names[at], face ? name : "");
    lg__tt_reset(f, f->scale);
    return 1;
}
/* the number lg_style.font_face takes for a name, 0 when the current font has no such face */
static int lg__font_face(const char *name) {
    lg__tt *f = (lg__tt *)lg__c.font.source;
    int i;
    for (i = 0; f && i < 7; i++) if (f->faces[i] && !strcmp(f->face_names[i], name)) return i + 1;
    return 0;
}
/* the size of the current font's letters, what `font-size: 15px` is compared with */
static float lg__font_em(void) { return lg__c.font.source ? ((lg__tt *)lg__c.font.source)->pixels : 15; }
LGDEF lg_font *lg_font_builtin(void) {
#ifndef LOGUIA_NO_DEFAULT_FONT
    lg__tt *f = (lg__tt *)LOGUIA_MALLOC(sizeof *f);
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->builtin = 1; f->units = 1; f->pixels = 15;
    f->font.source = f;
    lg__tt_reset(f, lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1);
    if (f->pixels_own) return &f->font;
    LOGUIA_FREE(f);
#endif
    return 0;
}
LGDEF void lg_font_free(lg_font *font) {
    lg__tt *f = font ? (lg__tt *)font->source : 0;
    lg_context *ctx, *previous = lg__current;
    if (!f) return;
    for (ctx = &lg__default_context; ctx; ctx = ctx->next) {
        if (ctx->state.font.source != f) continue;
        lg__current = ctx;
#ifndef LOGUIA_NO_DEFAULT_FONT
        lg__default_font(lg__c.pixel_scale >= 1.25f);
#else
        memset(&lg__c.font, 0, sizeof lg__c.font);
#endif
    }
    lg__current = previous;
#ifdef LOGUIA_SHAPING
    if (f->shaper) hb_font_destroy(f->shaper);
#endif
    LOGUIA_FREE(f->pixels_own); LOGUIA_FREE(f->glyphs); LOGUIA_FREE(f->acc); LOGUIA_FREE(f->own_data);
    LOGUIA_FREE(f);
}

LGDEF void lg_set_font(const lg_font *font) {
    lg__c.font = *font;
    if (font->source && ((lg__tt *)font->source)->scale != (lg__c.pixel_scale > 0 ? lg__c.pixel_scale : 1))
        lg__tt_reset((lg__tt *)font->source, lg__c.pixel_scale);
}
LGDEF const lg_font *lg_get_font(void) { return &lg__c.font; }
LGDEF void lg_set_pixel_scale(float scale) {
    lg__ctx *c = &lg__c;
    c->pixel_scale = scale > 0 ? scale : 1;
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (c->font.pixels && (c->font.pixels == c->own_pixels || c->font.pixels == c->own_pixels2))
        lg__default_font(c->pixel_scale >= 1.25f);
#endif
    if (c->font.source && ((lg__tt *)c->font.source)->scale != c->pixel_scale) lg__tt_reset((lg__tt *)c->font.source, c->pixel_scale);
}
/* The size a loaded font draws its characters at, over its own: style.font_scale in eighths
   (1 to 31 times). The built-in font is a fixed picture, so 1 for it. */
/* The face to draw with now, 0 for the font itself. left: the LG_FONT_* that no face gives, so
   they have to be made from the letters. */
static int lg__face_now(int *left) {
    const lg__tt *f = (const lg__tt *)lg__c.font.source;
    int base = lg__c.style.font_face, style = lg__c.style.font_style & 3, i, k;
    if (!f || base < 1 || base > 7 || !f->faces[base - 1]) base = 0;
    if (left) *left = style;
    if (!f || !style) return base;
    for (k = style; k > 0; k--) {       /* both together, then italic, then bold */
        static const char *const words[4] = {"", "bold", "italic", "bold italic"};
        char name[64];
        size_t n = base ? strlen(f->face_names[base - 1]) : 0;
        if ((k & style) != k) continue;
        if (n) { memcpy(name, f->face_names[base - 1], n); name[n++] = ' '; }
        strcpy(name + n, words[k]);
        for (i = 0; i < 7; i++)
            if (f->faces[i] && !strcmp(f->face_names[i], name)) {
                if (left) *left = style & ~k;
                return i + 1;
            }
    }
    return base;
}
static unsigned int lg__zoom_eighths(void) {
    float z = lg__c.style.font_scale;
    if (!lg__c.font.source || (z > 0.99f && z < 1.01f)) return 0;
    if (((lg__tt *)lg__c.font.source)->builtin) {       /* its own characters can only be stretched */
        if (!lg__face_now(0)) return 0;
    }
    z = lg__floor(z * 8 + 0.5f);
    return z < 1 ? 1 : z > 127 ? 127 : (unsigned int)z;
}
/* font picture pixels to interface units */
static float lg__fs(void) {
    unsigned int z = lg__zoom_eighths();
    return lg__c.style.font_scale / (lg__c.font.scale > 0 ? lg__c.font.scale : 1) / (z ? (float)z / 8 : 1);
}

static const lg_glyph *lg__find_glyph(unsigned int cp) {
    int lo = 0, hi = lg__c.font.glyph_count - 1;
    if (!(cp & LG__GLYPH_ID)) cp |= LG__FACE_BITS(lg__face_now(0));
    cp |= lg__zoom_eighths() << LG__ZOOM_SHIFT;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        unsigned int m = lg__c.font.glyphs[mid].cp;
        if (m == cp) return &lg__c.font.glyphs[mid];
        if (m < cp) lo = mid + 1; else hi = mid - 1;
    }
    return lg__c.font.source ? lg__tt_add((lg__tt *)lg__c.font.source, cp) : 0;     /* a loaded font draws it now */
}
static lg_glyph lg__shape_glyph;
static int lg__is_a_shape(unsigned int cp) { return (cp >= 0x2500 && cp <= 0x259F) || (cp >= 0x2800 && cp <= 0x28FF); }
static const lg_glyph *lg__glyph(unsigned int cp) {
    const lg_glyph *g = lg__find_glyph(cp == '\t' ? ' ' : cp);
    if (!g && (lg__c.style.font_face || lg__c.style.font_style)) {      /* a face without it: the font itself may have it */
        int face = lg__c.style.font_face, style = lg__c.style.font_style;
        lg__c.style.font_face = lg__c.style.font_style = 0;
        g = lg__find_glyph(cp == '\t' ? ' ' : cp);
        lg__c.style.font_face = face; lg__c.style.font_style = style;
    }
    if (!g && lg__is_a_shape(cp)) {     /* no font has it: lg__text draws it, as wide as a space */
        const lg_glyph *space = lg__find_glyph(' ');
        if (space) { lg__shape_glyph = *space; lg__shape_glyph.w = 0; return &lg__shape_glyph; }
    }
    return g ? g : lg__find_glyph('?');
}
/* how far a character moves the pen, in font pixels; a tab counts as four spaces */
static float lg__adv(const lg_glyph *g, unsigned int cp) { return g ? (float)g->adv * (cp == '\t' ? 4 : 1) : 0; }

/* reads one UTF-8 character, returns where the next one starts */
static const char *lg__utf8(const char *s, const char *end, unsigned int *cp) {
    unsigned int c = (unsigned char)*s++;
    int more = c < 0x80 ? 0 : c < 0xC0 ? -1 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : c < 0xF8 ? 3 : -1;
    if (more < 0) { *cp = 0xFFFD; return s; }
    if (more) c &= 0x3Fu >> more;
    while (more-- > 0) {
        if (s >= end || ((unsigned char)*s & 0xC0) != 0x80) { *cp = 0xFFFD; return s; }
        c = (c << 6) | ((unsigned char)*s++ & 0x3F);
    }
    *cp = c;
    return s;
}

/* writes one character as UTF-8, returns how many bytes */
static int lg__utf8_put(unsigned int cp, char *u) {
    int n = 0;
    if (cp < 0x80) u[n++] = (char)cp;
    else if (cp < 0x800) { u[n++] = (char)(0xC0 | (cp >> 6)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { u[n++] = (char)(0xE0 | (cp >> 12)); u[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    else { u[n++] = (char)(0xF0 | (cp >> 18)); u[n++] = (char)(0x80 | ((cp >> 12) & 0x3F)); u[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[n++] = (char)(0x80 | (cp & 0x3F)); }
    return n;
}

/* a picture standing for the text at s: the bytes it takes, or 0 */
static int lg__picture(const char *s, const char *end, void **texture) {
    int n;
    *texture = 0;
    if (!lg__c.picture || lg__c.mask_cp || (unsigned char)*s < 0xE2) return 0;
    n = lg__c.picture(lg__c.picture_user, s, end, texture);
    return n > 0 && n <= end - s && *texture ? n : 0;
}
static float lg__picture_w(void) { return (float)lg__c.font.line_height; }     /* in font pixels, as lg__adv */
LGDEF void lg_text_pictures(lg_picture_fn fn, void *user) { lg__c.picture = fn; lg__c.picture_user = user; }

static float lg__text_w(const char *s, const char *end) {
    float w = 0;
    unsigned int cp;
    while (s < end) {
        const lg_glyph *g;
        void *texture;
        int n = lg__picture(s, end, &texture);
        if (n) { s += n; w += lg__picture_w(); continue; }
        s = lg__utf8(s, end, &cp);
        if (lg__c.mask_cp) cp = lg__c.mask_cp;
        g = lg__glyph(cp);
        w += lg__adv(g, cp);
    }
    return w * lg__fs();
}
static float lg__line_h(void) {         /* the font's line height is at its own size */
    return lg__floor(lg__c.font.line_height * lg__c.style.font_scale / (lg__c.font.scale > 0 ? lg__c.font.scale : 1) + 0.5f);
}
LGDEF float lg_text_width(const char *text) { return lg__text_w(text, text + strlen(text)); }
LGDEF float lg_line_height(void) { return lg__line_h(); }
