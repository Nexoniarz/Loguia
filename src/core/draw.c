/* ---------------------------------------------------------------- drawing */

static lg__rect lg__clip(void) {
    return lg__c.nclips ? lg__c.clips[lg__c.nclips - 1] : lg__r(0, 0, lg__c.w, lg__c.h);
}
/* the clip as drawing code sees it, before a node's movement is added */
static lg__rect lg__seen(void) {
    lg__rect c = lg__clip();
    return lg__r(c.x - lg__c.move_x, c.y - lg__c.move_y, c.w, c.h);
}
static void lg__push_clip(lg__rect r) {
    lg__rect c = lg__clip();
    r.x += lg__c.move_x; r.y += lg__c.move_y;
    float x0 = lg__max(r.x, c.x), y0 = lg__max(r.y, c.y);
    float x1 = lg__min(r.x + r.w, c.x + c.w), y1 = lg__min(r.y + r.h, c.y + c.h);
    LOGUIA_ASSERT(lg__c.nclips < LOGUIA_CLIP_STACK);
    lg__c.clips[lg__c.nclips++] = lg__r(x0, y0, lg__max(0, x1 - x0), lg__max(0, y1 - y0));
}
static void lg__pop_clip(void) { if (lg__c.nclips) lg__c.nclips--; }
LGDEF void lg_push_clip(float x, float y, float w, float h) { lg__push_clip(lg__r(x, y, w, h)); }
LGDEF void lg_pop_clip(void) { lg__pop_clip(); }
/* a clip rectangle that ignores the ones around it: popups and tooltips are not inside anything */
static void lg__push_clip_raw(lg__rect r) {
    LOGUIA_ASSERT(lg__c.nclips < LOGUIA_CLIP_STACK);
    lg__c.clips[lg__c.nclips++] = r;
}

/* makes room for nv vertices and ni indices in a command that matches the current state */
static lg_vertex *lg__prim(int nv, int ni, void *tex, unsigned int **idx, unsigned int *base) {
    lg__ctx *c = &lg__c;
    lg__rect cl = lg__clip();
    lg_cmd *cmd = c->ncmd ? &c->cmds[c->ncmd - 1] : 0;
    if (c->nv + nv > c->capv) {
        c->capv = (c->nv + nv) * 2 + 1024;
        c->v = (lg_vertex *)LOGUIA_REALLOC(c->v, (size_t)c->capv * sizeof *c->v);
    }
    if (c->ni + ni > c->capi) {
        c->capi = (c->ni + ni) * 2 + 2048;
        c->idx = (unsigned int *)LOGUIA_REALLOC(c->idx, (size_t)c->capi * sizeof *c->idx);
    }
    if (!cmd || cmd->texture != tex || c->cmd_layer[c->ncmd - 1] != c->layer || cmd->clip_x != cl.x ||
        cmd->clip_y != cl.y || cmd->clip_w != cl.w || cmd->clip_h != cl.h) {
        if (c->ncmd == c->capcmd) {
            c->capcmd = c->capcmd * 2 + 64;
            c->cmds = (lg_cmd *)LOGUIA_REALLOC(c->cmds, (size_t)c->capcmd * sizeof *c->cmds);
            c->cmd_layer = (int *)LOGUIA_REALLOC(c->cmd_layer, (size_t)c->capcmd * sizeof *c->cmd_layer);
        }
        cmd = &c->cmds[c->ncmd];
        cmd->clip_x = cl.x; cmd->clip_y = cl.y; cmd->clip_w = cl.w; cmd->clip_h = cl.h;
        cmd->texture = tex; cmd->first_index = (unsigned int)c->ni; cmd->index_count = 0;
        c->cmd_layer[c->ncmd++] = c->layer;
    }
    cmd->index_count += (unsigned int)ni;
    *idx = c->idx + c->ni;
    *base = (unsigned int)c->nv;
    c->ni += ni;
    c->nv += nv;
    return c->v + c->nv - nv;
}
/* Scales, then turns, everything drawn since there were first_vertex vertices and first_cmd
   commands, around the middle of it. Clips made inside `outer` follow, as upright boxes. */
static void lg__overlay_done(int vertex0, int cmd0) {
    lg__ctx *c = &lg__c;
    if (c->noverlays >= 16) return;
    c->overlays[c->noverlays].v0 = vertex0; c->overlays[c->noverlays].v1 = c->nv;
    c->overlays[c->noverlays].c0 = cmd0; c->overlays[c->noverlays++].c1 = c->ncmd;
}
static int lg__in_overlay(int i, int cmd) {
    int k;
    for (k = 0; k < lg__c.noverlays; k++)
        if (cmd ? i >= lg__c.overlays[k].c0 && i < lg__c.overlays[k].c1 : i >= lg__c.overlays[k].v0 && i < lg__c.overlays[k].v1) return 1;
    return 0;
}
static void lg__transform(int first_vertex, int first_cmd, lg__rect outer, float sx, float sy, float degrees) {
    lg__ctx *c = &lg__c;
    float x0, y0, x1, y1, mx, my, sn, cs;
    int i, k;
    while (first_vertex < c->nv && lg__in_overlay(first_vertex, 0)) first_vertex++;
    if (first_vertex >= c->nv) return;
    x0 = x1 = c->v[first_vertex].x; y0 = y1 = c->v[first_vertex].y;
    for (i = first_vertex; i < c->nv; i++) {
        if (lg__in_overlay(i, 0)) continue;
        x0 = lg__min(x0, c->v[i].x); x1 = lg__max(x1, c->v[i].x);
        y0 = lg__min(y0, c->v[i].y); y1 = lg__max(y1, c->v[i].y);
    }
    mx = (x0 + x1) / 2; my = (y0 + y1) / 2;
    degrees -= 360 * lg__floor(degrees / 360);
    sn = lg__sin(degrees * LG__PI / 180); cs = lg__cos(degrees * LG__PI / 180);
    for (i = first_vertex; i < c->nv; i++) {
        if (lg__in_overlay(i, 0)) continue;
        {
        float x = (c->v[i].x - mx) * sx, y = (c->v[i].y - my) * sy;
        c->v[i].x = mx + x * cs - y * sn; c->v[i].y = my + x * sn + y * cs;
        }
    }
    for (i = first_cmd; i < c->ncmd; i++) {
        lg_cmd *m = &c->cmds[i];
        float ax = 0, ay = 0, bx = 0, by = 0;
        if (lg__in_overlay(i, 1)) continue;
        if (m->clip_x == outer.x && m->clip_y == outer.y && m->clip_w == outer.w && m->clip_h == outer.h) continue;
        if (m->clip_x < outer.x || m->clip_y < outer.y || m->clip_x + m->clip_w > outer.x + outer.w ||
            m->clip_y + m->clip_h > outer.y + outer.h) continue;       /* a popup: not inside anything */
        for (k = 0; k < 4; k++) {
            float x = (m->clip_x + (k & 1 ? m->clip_w : 0) - mx) * sx, y = (m->clip_y + (k & 2 ? m->clip_h : 0) - my) * sy;
            float px = mx + x * cs - y * sn, py = my + x * sn + y * cs;
            if (!k || px < ax) ax = px;
            if (!k || px > bx) bx = px;
            if (!k || py < ay) ay = py;
            if (!k || py > by) by = py;
        }
        ax = lg__max(ax, outer.x); ay = lg__max(ay, outer.y);
        m->clip_w = lg__max(0, lg__min(bx, outer.x + outer.w) - ax);
        m->clip_h = lg__max(0, lg__min(by, outer.y + outer.h) - ay);
        m->clip_x = ax; m->clip_y = ay;
    }
}
static void lg__vert(lg_vertex *v, float x, float y, float u, float w, unsigned int col) {
    v->x = x + lg__c.move_x; v->y = y + lg__c.move_y; v->u = u; v->v = w;
    v->r = (unsigned char)(col >> 24); v->g = (unsigned char)(col >> 16);
    v->b = (unsigned char)(col >> 8);  v->a = (unsigned char)col;
    if (lg__c.fade > 0) v->a = (unsigned char)((float)v->a * (1 - lg__c.fade) + 0.5f);
}
static void lg__quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned int col, void *tex) {
    lg__rect cl = lg__seen();
    lg_vertex *v;
    unsigned int *i, b;
    if (w <= 0 || h <= 0 || !(col & 255)) return;
    if (x >= cl.x + cl.w || y >= cl.y + cl.h || x + w <= cl.x || y + h <= cl.y) return;    /* not visible */
    v = lg__prim(4, 6, tex, &i, &b);
    lg__vert(v, x, y, u0, v0, col);         lg__vert(v + 1, x + w, y, u1, v0, col);
    lg__vert(v + 2, x + w, y + h, u1, v1, col); lg__vert(v + 3, x, y + h, u0, v1, col);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
/* the solid white corner of the font picture */
static float lg__wu(void) { return 1.0f / (float)lg__c.font.width; }
static float lg__wv(void) { return 1.0f / (float)lg__c.font.height; }

static void lg__fill(lg__rect r, unsigned int col) {
    lg__quad(r.x, r.y, r.w, r.h, lg__wu(), lg__wv(), lg__wu(), lg__wv(), col, 0);
}
static void lg__outline(lg__rect r, float t, unsigned int col) {
    if (t <= 0) return;
    lg__fill(lg__r(r.x, r.y, r.w, t), col);
    lg__fill(lg__r(r.x, r.y + r.h - t, r.w, t), col);
    lg__fill(lg__r(r.x, r.y + t, t, r.h - 2 * t), col);
    lg__fill(lg__r(r.x + r.w - t, r.y + t, t, r.h - 2 * t), col);
}
static void lg__tri(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int col) {
    unsigned int *i, b;
    lg_vertex *v;
    if (!(col & 255)) return;
    v = lg__prim(3, 3, 0, &i, &b);
    lg__vert(v, x0, y0, lg__wu(), lg__wv(), col);
    lg__vert(v + 1, x1, y1, lg__wu(), lg__wv(), col);
    lg__vert(v + 2, x2, y2, lg__wu(), lg__wv(), col);
    i[0] = b; i[1] = b + 1; i[2] = b + 2;
}
/* Shapes with smooth edges. A path is a closed list of points (x, y, x, y, ...) going clockwise.
   Every edge gets a thin see-through rim, so curves do not look like stairs. */
#define LG__PATH_MAX 260     /* points: a rounded box has up to 28, a circle up to 256 */

/* the outline of a rectangle with round corners; corners: 1 top-left, 2 top-right, 4 bottom-right, 8 bottom-left */
static int lg__round_path4(lg__rect r, const float *rads, float *p) {
    static const float cs[7] = { 1, 0.9659258f, 0.8660254f, 0.7071068f, 0.5f, 0.2588190f, 0 };    /* cos 0..90 degrees */
    int n = 0, k, i;
    for (k = 0; k < 4; k++) {
        float cr = rads[k], big = cr * lg__c.pixel_scale;
        int step = big < 3 ? 3 : big < 7 ? 2 : 1;
        float cx = (k == 0 || k == 3) ? r.x + cr : r.x + r.w - cr, cy = k < 2 ? r.y + cr : r.y + r.h - cr;
        for (i = 0; i <= 6; i += step) {
            float co = cs[i] * cr, si = cs[6 - i] * cr, x, y;
            if (k == 0) { x = cx - co; y = cy - si; } else if (k == 1) { x = cx + si; y = cy - co; }
            else if (k == 2) { x = cx + co; y = cy + si; } else { x = cx - si; y = cy + co; }
            if (!n || p[2 * n - 2] != x || p[2 * n - 1] != y) { p[2 * n] = x; p[2 * n + 1] = y; n++; }
            if (cr <= 0) break;
        }
    }
    if (n > 1 && p[0] == p[2 * n - 2] && p[1] == p[2 * n - 1]) n--;
    return n;
}
static int lg__round_path(lg__rect r, float rad, int corners, float *p) {
    const lg_style *s = &lg__c.style;
    float rads[4];
    int k;
    /* A style with unequal corners applies to widgets' own boxes and the rings round them (radius
       `rounding` or more); smaller parts inside, such as a check box's mark, stay even. */
    int own = s->corners_differ && rad >= s->rounding;
    for (k = 0; k < 4; k++) {
        float cr = own ? lg__max(0, s->corner[k] + rad - s->rounding) : rad;
        rads[k] = (corners >> k & 1) ? lg__min(cr, lg__min(r.w, r.h) / 2) : 0;
    }
    return lg__round_path4(r, rads, p);
}
/* for every point: the direction out of the shape, sized so that moving the point by it shifts both its edges by 1 */
static void lg__path_out(const float *p, int n, float *o) {
    float e[2 * LG__PATH_MAX];
    int i;
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float dx = p[2 * j] - p[2 * i], dy = p[2 * j + 1] - p[2 * i + 1], len = lg__sqrt(dx * dx + dy * dy);
        e[2 * i] = len > 0 ? dy / len : 0; e[2 * i + 1] = len > 0 ? -dx / len : 0;
    }
    for (i = 0; i < n; i++) {
        int a = (i + n - 1) % n;
        float mx = (e[2 * a] + e[2 * i]) * 0.5f, my = (e[2 * a + 1] + e[2 * i + 1]) * 0.5f, d2 = mx * mx + my * my;
        if (d2 > 0.000001f) { float inv = 1 / d2; if (inv > 16) inv = 16; mx *= inv; my *= inv; }
        o[2 * i] = mx; o[2 * i + 1] = my;
    }
}
/* a filled convex path; its rim goes from `in` inside the edge (solid) to `out` outside it (clear).
   cols: a colour for every point, or NULL for col everywhere */
static void lg__poly_fill_ex(const float *p, int n, const unsigned int *cols, unsigned int col, float in, float out) {
    float o[2 * LG__PATH_MAX], wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base;
    lg_vertex *v;
    int i;
    if (n < 3 || n > LG__PATH_MAX || (!cols && !(col & 255))) return;
    lg__path_out(p, n, o);
    v = lg__prim(2 * n, (n - 2) * 3 + n * 6, 0, &idx, &base);
    for (i = 0; i < n; i++) {
        unsigned int ci = cols ? cols[i] : col;
        lg__vert(v + 2 * i, p[2 * i] - o[2 * i] * in, p[2 * i + 1] - o[2 * i + 1] * in, wu, wv, ci);
        lg__vert(v + 2 * i + 1, p[2 * i] + o[2 * i] * out, p[2 * i + 1] + o[2 * i + 1] * out, wu, wv, ci & 0xFFFFFF00u);
    }
    for (i = 2; i < n; i++) { *idx++ = base; *idx++ = base + 2 * (unsigned int)(i - 1); *idx++ = base + 2 * (unsigned int)i; }
    for (i = 0; i < n; i++) {
        unsigned int a = base + 2 * (unsigned int)i, b = base + 2 * (unsigned int)((i + 1) % n);
        *idx++ = a; *idx++ = a + 1; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = b;
    }
}
static void lg__poly_fill(const float *p, int n, unsigned int col) {
    float aa = 0.5f / lg__c.pixel_scale;
    lg__poly_fill_ex(p, n, 0, col, aa, aa);
}
/* turns a path clockwise on screen (as the fills want it); 0 when it encloses nothing */
static int lg__clockwise(float *p, int n) {
    float area = 0, t;
    int i;
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
    }
    if (area < 0)
        for (i = 0; i < n / 2; i++) {
            int j = n - 1 - i;
            t = p[2 * i]; p[2 * i] = p[2 * j]; p[2 * j] = t;
            t = p[2 * i + 1]; p[2 * i + 1] = p[2 * j + 1]; p[2 * j + 1] = t;
        }
    return area != 0;
}
/* a line through n points, not closed, with soft long edges. Thinner than a pixel, it fades
   instead of getting thinner */
static void lg__strip_ex(const float *p, int n, float t, unsigned int col, const unsigned int *cols) {
    float aa = 0.5f / lg__c.pixel_scale, h = t * 0.5f, off[4], wu = lg__wu(), wv = lg__wv(), thin = 1;
    unsigned int *idx, base, clear;
    lg_vertex *v;
    int i, k;
    if (n < 2 || t <= 0 || (!cols && !(col & 255))) return;
    if (h < aa) {
        thin = h / aa;
        float al = (float)(col & 255) * h / aa;
        col = (col & 0xFFFFFF00u) | (unsigned int)(al < 1 ? 1 : al);
        h = aa;
    }
    clear = col & 0xFFFFFF00u;
    off[0] = h + aa; off[1] = h - aa; off[2] = -(h - aa); off[3] = -(h + aa);
    v = lg__prim(4 * n, (n - 1) * 18, 0, &idx, &base);
    for (i = 0; i < n; i++) {
        /* the side direction here: the average of the two pieces' sides, long enough that both edges move by 1 */
        float nx = 0, ny = 0, d2;
        int s;
        for (s = -1; s <= 0; s++) {
            int a = i + s, b = i + s + 1;
            float dx, dy, len;
            if (a < 0 || b >= n) continue;
            dx = p[2 * b] - p[2 * a]; dy = p[2 * b + 1] - p[2 * a + 1]; len = lg__sqrt(dx * dx + dy * dy);
            if (len > 0) { nx += -dy / len; ny += dx / len; }
        }
        if (i > 0 && i < n - 1) { nx *= 0.5f; ny *= 0.5f; }
        d2 = nx * nx + ny * ny;
        if (d2 > 0.000001f) { float inv = 1 / d2; if (inv > 4) inv = 4; nx *= inv; ny *= inv; }
        if (cols) {
            col = (cols[i] & 0xFFFFFF00u) | (unsigned int)((float)(cols[i] & 255) * thin + 0.5f);
            clear = col & 0xFFFFFF00u;
        }
        for (k = 0; k < 4; k++)
            lg__vert(v + 4 * i + k, p[2 * i] + nx * off[k], p[2 * i + 1] + ny * off[k], wu, wv, k == 0 || k == 3 ? clear : col);
    }
    for (i = 0; i + 1 < n; i++) {
        unsigned int a = base + 4 * (unsigned int)i, b = a + 4;
        for (k = 0; k < 3; k++, a++, b++) { *idx++ = a; *idx++ = b; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = a + 1; }
    }
}
static void lg__strip(const float *p, int n, float t, unsigned int col) { lg__strip_ex(p, n, t, col, 0); }
/* a line of thickness t along the inside of the path */
static void lg__poly_line(const float *p, int n, float t, unsigned int col) {
    float o[2 * LG__PATH_MAX], off[4], aa = 0.5f / lg__c.pixel_scale, wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base;
    lg_vertex *v;
    int i, k;
    if (n < 3 || t <= 0 || !(col & 255)) return;
    lg__path_out(p, n, o);
    off[0] = aa; off[1] = -aa; off[2] = -lg__max(t - aa, aa); off[3] = off[2] - 2 * aa;
    v = lg__prim(4 * n, n * 18, 0, &idx, &base);
    for (i = 0; i < n; i++)
        for (k = 0; k < 4; k++)
            lg__vert(v + 4 * i + k, p[2 * i] + o[2 * i] * off[k], p[2 * i + 1] + o[2 * i + 1] * off[k], wu, wv,
                     k == 0 || k == 3 ? col & 0xFFFFFF00u : col);
    for (i = 0; i < n; i++) {
        unsigned int a = base + 4 * (unsigned int)i, b = base + 4 * (unsigned int)((i + 1) % n);
        for (k = 0; k < 3; k++, a++, b++) { *idx++ = a; *idx++ = b; *idx++ = b + 1; *idx++ = a; *idx++ = b + 1; *idx++ = a + 1; }
    }
}
static int lg__offscreen(lg__rect r) {
    lg__rect cl = lg__seen();
    return r.w <= 0 || r.h <= 0 || r.x >= cl.x + cl.w || r.y >= cl.y + cl.h || r.x + r.w <= cl.x || r.y + r.h <= cl.y;
}
/* a filled box and an outlined box with round corners (see lg__round_path for corners) */
static void lg__fill_round(lg__rect r, unsigned int col, float rad, int corners) {
    float p[2 * LG__PATH_MAX];
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (rad < 0.5f || !corners) { lg__fill(r, col); return; }
    if (!lg__offscreen(r)) lg__poly_fill(p, lg__round_path(r, rad, corners, p), col);
}
static void lg__outline_round(lg__rect r, float t, unsigned int col, float rad, int corners) {
    float p[2 * LG__PATH_MAX];
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (rad < 0.5f || !corners) { lg__outline(r, t, col); return; }
    if (!lg__offscreen(r)) lg__poly_line(p, lg__round_path(r, rad, corners, p), t, col);
}
/* the usual case: all four corners, as round as the style says */
static void lg__fillr(lg__rect r, unsigned int col) { lg__fill_round(r, col, lg__c.style.rounding, 15); }
static void lg__outliner(lg__rect r, float t, unsigned int col) { lg__outline_round(r, t, col, lg__c.style.rounding, 15); }

/* Lines, blocks and braille, drawn as shapes: most fonts lack them, and shapes join from cell
   to cell without gaps. Each box character: how thick it goes up, right, down and left, two
   bits each (1 light, 2 heavy, 3 double). */
static const unsigned char lg__box_arms[128] = {
    0x44, 0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x14, 0x18, 0x24, 0x28,
    0x50, 0x90, 0x60, 0xa0, 0x05, 0x09, 0x06, 0x0a, 0x41, 0x81, 0x42, 0x82, 0x15, 0x19, 0x16, 0x25,
    0x26, 0x1a, 0x29, 0x2a, 0x51, 0x91, 0x52, 0x61, 0x62, 0x92, 0xa1, 0xa2, 0x54, 0x94, 0x58, 0x98,
    0x64, 0xa4, 0x68, 0xa8, 0x45, 0x85, 0x49, 0x89, 0x46, 0x86, 0x4a, 0x8a, 0x55, 0x95, 0x59, 0x99,
    0x56, 0x65, 0x66, 0x96, 0x5a, 0xa5, 0x69, 0x9a, 0xa9, 0xa6, 0x6a, 0xaa, 0x44, 0x88, 0x11, 0x22,
    0xcc, 0x33, 0x1c, 0x34, 0x3c, 0xd0, 0x70, 0xf0, 0x0d, 0x07, 0x0f, 0xc1, 0x43, 0xc3, 0x1d, 0x37,
    0x3f, 0xd1, 0x73, 0xf3, 0xdc, 0x74, 0xfc, 0xcd, 0x47, 0xcf, 0xdd, 0x77, 0xff, 0x14, 0x50, 0x41,
    0x05, 0x00, 0x00, 0x00, 0x40, 0x01, 0x04, 0x10, 0x80, 0x02, 0x08, 0x20, 0x48, 0x21, 0x84, 0x12
};
static int lg__is_shape(unsigned int cp) { return (cp >= 0x2500 && cp <= 0x259F) || (cp >= 0x2800 && cp <= 0x28FF); }
/* a filled part between whole screen pixels, so that neighbours meet exactly */
static void lg__shape_fill(float x0, float y0, float x1, float y1, unsigned int col) {
    float ps = lg__c.pixel_scale;
    x0 = lg__floor(x0 * ps + 0.5f) / ps; x1 = lg__floor(x1 * ps + 0.5f) / ps;
    y0 = lg__floor(y0 * ps + 0.5f) / ps; y1 = lg__floor(y1 * ps + 0.5f) / ps;
    if (x1 > x0 && y1 > y0) lg__fill(lg__r(x0, y0, x1 - x0, y1 - y0), col);
}
LGDEF int lg_draw_box_char(unsigned int cp, float x, float y, float w, float h, unsigned int col) {
    float ps = lg__c.pixel_scale, cx, cy, t, g;
    int i;
    if (!lg__is_shape(cp)) return 0;
    t = lg__max(1, lg__floor(w * ps / 8 + 0.5f)) / ps;                     /* a light line */
    cx = lg__floor((x + (w - t) / 2) * ps + 0.5f) / ps;                    /* its left edge in the middle */
    cy = lg__floor((y + (h - t) / 2) * ps + 0.5f) / ps;
    g = lg__max(t, lg__floor(w * ps / 5 + 0.5f) / ps);                      /* from the middle to each of a double */
    if (cp >= 0x2800) {
        float d = lg__max(1 / ps, w / 5);
        for (i = 0; i < 8; i++) {
            int side = i == 7 || (i >= 3 && i < 6), row = i >= 6 ? 3 : i % 3;
            float px = x + w * (side ? 0.7f : 0.3f) - d / 2, py = y + h * (0.2f + 0.2f * (float)row) - d / 2;
            if ((cp - 0x2800) >> i & 1) lg__shape_fill(px, py, px + d, py + d, col);
        }
    } else if (cp >= 0x2580) {
        static const unsigned char quads[10] = { 4, 8, 1, 13, 9, 7, 11, 2, 6, 14 };      /* 1 up left, 2 up right, 4 low left, 8 low right */
        if (cp == 0x2580) lg__shape_fill(x, y, x + w, y + h / 2, col);
        else if (cp <= 0x2588) lg__shape_fill(x, y + h - h * (float)(cp - 0x2580) / 8, x + w, y + h, col);
        else if (cp <= 0x258F) lg__shape_fill(x, y, x + w * (float)(0x2590 - cp) / 8, y + h, col);
        else if (cp == 0x2590) lg__shape_fill(x + w / 2, y, x + w, y + h, col);
        else if (cp <= 0x2593) lg__shape_fill(x, y, x + w, y + h, (col & 0xFFFFFF00u) | (col & 255) * (cp - 0x2590) / 4);
        else if (cp == 0x2594) lg__shape_fill(x, y, x + w, y + h / 8, col);
        else if (cp == 0x2595) lg__shape_fill(x + w - w / 8, y, x + w, y + h, col);
        else {
            int q = quads[cp - 0x2596];
            for (i = 0; i < 4; i++)
                if (q >> i & 1) lg__shape_fill(x + (i & 1) * w / 2, y + (i / 2) * h / 2, x + (i & 1) * w / 2 + w / 2, y + (i / 2) * h / 2 + h / 2, col);
        }
    } else if (cp >= 0x2571 && cp <= 0x2573) {
        if (cp != 0x2572) lg_draw_line(x, y + h, x + w, y, t, col);
        if (cp != 0x2571) lg_draw_line(x, y, x + w, y + h, t, col);
    } else {
        int arms = lg__box_arms[cp - 0x2500], a;
        for (a = 0; a < 4; a++) {                   /* up, right, down, left */
            int kind = arms >> (2 * a) & 3, upright = !(a & 1), away = a == 1 || a == 2, s;
            if (!kind) continue;
            for (s = -1; s <= 1; s += 2) {
                float off = kind == 3 ? (float)s * g : 0, thick = kind == 2 ? 2 * t : t, from, centre;
                /* the arms across, on this line's side of it and on the other */
                int near_arm = upright ? (s < 0 ? 3 : 1) : (s < 0 ? 0 : 2), far_arm = near_arm ^ 2;
                int near_kind = arms >> (2 * near_arm) & 3, far_kind = arms >> (2 * far_arm) & 3;
                centre = upright ? cy : cx;
                if (kind == 3 && (near_kind == 3 || far_kind == 3))
                    from = centre + (near_kind == 3 ? 1 : -1) * (away ? g : -g);   /* inner or outer corner */
                else if (near_kind == 3 || far_kind == 3) from = centre + (away ? -g : g);
                else from = centre;
                {
                    float line = (upright ? cx : cy) + off - (kind == 2 ? t / 2 : 0);
                    float edge = away ? (upright ? y + h : x + w) : (upright ? y : x);
                    float a0 = away ? from : edge, a1 = away ? edge : from + (kind == 2 ? 2 * t : t);
                    if (upright) lg__shape_fill(line, a0, line + thick, a1, col);
                    else lg__shape_fill(a0, line, a1, line + thick, col);
                }
                if (kind != 3) break;
            }
        }
    }
    return 1;
}

static void lg__glyph_quad(const lg_glyph *g, float x, float y, unsigned int col) {
    float sc = lg__fs(), fw = (float)lg__c.font.width, fh = (float)lg__c.font.height;
    int made = 0, pass;
    if (!g->w) return;
    if (lg__c.style.font_style) lg__face_now(&made);
    for (pass = 0; pass < (made & LG_FONT_BOLD ? 2 : 1); pass++) {          /* bold: drawn twice, a little apart */
        float dx = pass ? lg__max(1 / lg__c.pixel_scale, lg__line_h() / 24) : 0;
        int before = lg__c.nv;
        lg__quad(x + dx + g->xo * sc, y + g->yo * sc, g->w * sc, g->h * sc,
                 g->x / fw, g->y / fh, (g->x + g->w) / fw, (g->y + g->h) / fh, col, 0);
        if ((made & LG_FONT_ITALIC) && lg__c.nv == before + 4) {             /* leaning around the baseline */
            float base = y + lg__line_h() * 0.78f + lg__c.move_y;
            int i;
            for (i = before; i < lg__c.nv; i++) lg__c.v[i].x += (base - lg__c.v[i].y) * 0.2f;
        }
    }
}
static void lg__text(float x, float y, const char *s, const char *end, unsigned int col) {
    lg__rect cl = lg__seen();
    unsigned int cp;
    float sc = lg__fs(), ps = lg__c.pixel_scale;
    x = lg__floor(x * ps) / ps; y = lg__floor(y * ps) / ps;         /* on whole screen pixels, so it stays sharp */
    if (y >= cl.y + cl.h || y + lg__line_h() <= cl.y) return;
    while (s < end && x < cl.x + cl.w) {
        const lg_glyph *g;
        void *texture;
        int n = lg__picture(s, end, &texture);
        if (n) {
            float side = lg__picture_w() * sc;
            lg__quad(x + side * 0.04f, y + side * 0.04f, side * 0.92f, side * 0.92f, 0, 0, 1, 1, col | 0xFFFFFF00u, texture);
            x += side; s += n;
            continue;
        }
        s = lg__utf8(s, end, &cp);
        if (lg__c.mask_cp) cp = lg__c.mask_cp;
        g = lg__glyph(cp);
        if (!g) continue;
        if (g == &lg__shape_glyph) lg_draw_box_char(cp, x, y, g->adv * sc, lg__line_h(), col);
        else if (cp != '\t' && x + g->adv * sc > cl.x) lg__glyph_quad(g, x, y, col);
        x += lg__adv(g, cp) * sc;
    }
}
/* an arrow or a check mark inside the square (x, y, size): from the font when it has one */
static void lg__icon(unsigned int cp, float x, float y, float size, unsigned int col) {
    const lg_glyph *g = lg__find_glyph(cp);
    float sc = lg__fs(), m = lg__floor(size * 0.3f);
    if (g) {
        lg__glyph_quad(g, lg__floor(x + (size - g->w * sc) / 2 - g->xo * sc),
                       lg__floor(y + (size - g->h * sc) / 2 - g->yo * sc), col);
    } else if (cp == 0x25B6) {
        lg__tri(x + m, y + m, x + size - m, y + size / 2, x + m, y + size - m, col);
    } else if (cp == 0x25BC) {
        lg__tri(x + m, y + m, x + size - m, y + m, x + size / 2, y + size - m, col);
    } else if (cp == 0x25B2) {
        lg__tri(x + m, y + size - m, x + size / 2, y + m, x + size - m, y + size - m, col);
    } else {
        lg__fill(lg__r(x + m, y + m, size - 2 * m, size - 2 * m), col);
    }
}

LGDEF void lg_draw_rect(float x, float y, float w, float h, unsigned int rgba) { lg__fill(lg__r(x, y, w, h), rgba); }
/* the program's own shapes keep the radius it gives, whatever the style says about corners */
static int lg__even_corners(void) { int was = lg__c.style.corners_differ; lg__c.style.corners_differ = 0; return was; }
LGDEF void lg_draw_rounded(float x, float y, float w, float h, float radius, unsigned int rgba) {
    int was = lg__even_corners();
    lg__fill_round(lg__r(x, y, w, h), rgba, radius, 15);
    lg__c.style.corners_differ = was;
}
static int lg__corner_path(lg__rect r, float tl, float tr, float br, float bl, float *p) {
    float rads[4], most = lg__max(0, lg__min(r.w, r.h) / 2);
    int k;
    rads[0] = tl; rads[1] = tr; rads[2] = br; rads[3] = bl;
    for (k = 0; k < 4; k++) rads[k] = lg__clamp(rads[k], 0, most);
    return lg__round_path4(r, rads, p);
}
LGDEF void lg_draw_corners(float x, float y, float w, float h, float tl, float tr, float br, float bl, unsigned int rgba) {
    float p[2 * LG__PATH_MAX], aa = 0.5f / lg__c.pixel_scale;
    lg__rect r = lg__r(x, y, w, h);
    if (w <= 0 || h <= 0 || !(rgba & 255) || lg__offscreen(r)) return;
    lg__poly_fill_ex(p, lg__corner_path(r, tl, tr, br, bl, p), 0, rgba, aa, aa);
}
LGDEF void lg_draw_corners_outline(float x, float y, float w, float h, float tl, float tr, float br, float bl, float t, unsigned int rgba) {
    float p[2 * LG__PATH_MAX];
    lg__rect r = lg__r(x, y, w, h);
    if (w <= 0 || h <= 0 || lg__offscreen(r)) return;
    lg__poly_line(p, lg__corner_path(r, tl, tr, br, bl, p), t, rgba);
}
LGDEF void lg_set_mouse_cursor(int shape) { lg__c.mouse_cursor = shape; }
LGDEF int lg_mouse_cursor(void) { return lg__c.mouse_cursor; }
LGDEF void lg_draw_outline(float x, float y, float w, float h, float t, unsigned int rgba) { lg__outline(lg__r(x, y, w, h), t, rgba); }
LGDEF void lg_draw_rounded_outline(float x, float y, float w, float h, float radius, float t, unsigned int rgba) {
    int was = lg__even_corners();
    lg__outline_round(lg__r(x, y, w, h), t, rgba, radius, 15);
    lg__c.style.corners_differ = was;
}
LGDEF void lg_draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int rgba) {
    float p[6];
    p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1; p[4] = x2; p[5] = y2;
    if (lg__clockwise(p, 3)) lg__poly_fill(p, 3, rgba);
}
LGDEF void lg_draw_line(float x0, float y0, float x1, float y1, float t, unsigned int rgba) {
    float p[4];
    if (x0 == x1 && y0 == y1) return;
    p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1;
    lg__strip(p, 2, t, rgba);
}
LGDEF void lg_draw_polyline(const float *points, int count, float t, unsigned int rgba) {
    if (points) lg__strip(points, count, t, rgba);
}
LGDEF void lg_draw_polyline_colors(const float *points, const unsigned int *rgba, int count, float t) {
    if (points && rgba) lg__strip_ex(points, count, t, 0xFFFFFFFFu, rgba);
}
LGDEF void lg_draw_gradient(float x, float y, float w, float h, unsigned int top, unsigned int bottom) {
    lg_vertex *v;
    unsigned int *i, b;
    if (lg__offscreen(lg__r(x, y, w, h)) || (!(top & 255) && !(bottom & 255))) return;
    v = lg__prim(4, 6, 0, &i, &b);
    lg__vert(v, x, y, lg__wu(), lg__wv(), top);              lg__vert(v + 1, x + w, y, lg__wu(), lg__wv(), top);
    lg__vert(v + 2, x + w, y + h, lg__wu(), lg__wv(), bottom); lg__vert(v + 3, x, y + h, lg__wu(), lg__wv(), bottom);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
LGDEF void lg_draw_rounded_gradient(float x, float y, float w, float h, float rad, unsigned int top, unsigned int bottom) {
    float p[2 * LG__PATH_MAX], aa = 0.5f / lg__c.pixel_scale;
    unsigned int cols[LG__PATH_MAX];
    lg__rect r = lg__r(x, y, w, h);
    int i, n;
    rad = lg__min(rad, lg__min(w, h) / 2);
    if (rad < 0.5f) { lg_draw_gradient(x, y, w, h, top, bottom); return; }
    if (lg__offscreen(r)) return;
    { int was = lg__even_corners(); n = lg__round_path(r, rad, 15, p); lg__c.style.corners_differ = was; }
    for (i = 0; i < n; i++) cols[i] = lg_mix(top, bottom, h > 0 ? lg__clamp((p[2 * i + 1] - y) / h, 0, 1) : 0);
    lg__poly_fill_ex(p, n, cols, 0, aa, aa);
}
/* A wide shadow is a glow: the few points of a small corner would show as streaks, and a straight
   fade as a hard centre. So it gets evenly turned points and rings that fall off smoothly. */
static void lg__glow(lg__rect r, float rad, float size, unsigned int rgba) {
    enum { SIDE = 24, N = 4 * (SIDE + 1), RINGS = 6 };
    float wu = lg__wu(), wv = lg__wv();
    unsigned int *idx, base, alpha = rgba & 255;
    lg_vertex *v;
    int i, k;
    if (!alpha) return;
    v = lg__prim(N * (RINGS + 1), (N - 2) * 3 + N * RINGS * 6, 0, &idx, &base);
    for (k = 0; k <= RINGS; k++) {
        float t = (float)k / RINGS, out = rad + size * t;
        unsigned int col = (rgba & 0xFFFFFF00u) | (unsigned int)((float)alpha * (1 - t) * (1 - t * t) + 0.5f);
        for (i = 0; i < N; i++) {           /* clockwise from the top left corner */
            int corner = i / (SIDE + 1);
            float a = LG__PI * (1 + 0.5f * (float)corner + 0.5f * (float)(i % (SIDE + 1)) / SIDE);
            float cx = (corner == 0 || corner == 3) ? r.x + rad : r.x + r.w - rad;
            float cy = corner < 2 ? r.y + rad : r.y + r.h - rad;
            lg__vert(v + k * N + i, cx + lg__cos(a) * out, cy + lg__sin(a) * out, wu, wv, col);
        }
    }
    for (i = 2; i < N; i++) { *idx++ = base; *idx++ = base + (unsigned int)(i - 1); *idx++ = base + (unsigned int)i; }
    for (k = 0; k < RINGS; k++)
        for (i = 0; i < N; i++) {
            unsigned int a = base + (unsigned int)(k * N + i), b = base + (unsigned int)(k * N + (i + 1) % N);
            *idx++ = a; *idx++ = a + N; *idx++ = b + N; *idx++ = a; *idx++ = b + N; *idx++ = b;
        }
}
LGDEF void lg_draw_shadow(float x, float y, float w, float h, float rad, float size, unsigned int rgba) {
    float p[2 * LG__PATH_MAX];
    lg__rect r = lg__r(x, y, w, h);
    if (size <= 0 || lg__offscreen(lg__r(x - size, y - size, w + 2 * size, h + 2 * size))) return;
    rad = lg__min(rad, lg__min(w, h) / 2);
    if (size > 48) { lg__glow(r, rad, size, rgba); return; }
    {
        int was = lg__even_corners();
        lg__poly_fill_ex(p, lg__round_path(r, rad, 15, p), 0, rgba, 0, size);
        lg__c.style.corners_differ = was;
    }
}
/* ---- the material: how raised parts and fields are drawn (see lg_material) */

static float lg__anim_key(unsigned int key, float target, float seconds);
/* how hot a widget is, 0 to 1: it follows the mouse at once, or fades with the material's motion */
static float lg__hot(unsigned int id, int hot) {
    float m = lg__c.style.material.motion;
    if (m <= 0 || lg__c.reduced_motion) return hot ? 1.0f : 0.0f;
    return lg__anim_key(lg__hash("#hot", 4, id), hot ? 1.0f : 0.0f, m);
}
/* the corner radius of a part h tall: the style's, or half its height for a pill */
static float lg__part_round(float h) {
    return lg__c.style.material.pill ? lg__floor(h / 2) : lg__c.style.rounding;
}
/* the four edges of a box, each a line t thick: a, the top and left; b, the bottom and right */
static void lg__bevel_lines(lg__rect r, float t, unsigned int a, unsigned int b) {
    if (a & 255) { lg__fill(lg__r(r.x, r.y, r.w, t), a); lg__fill(lg__r(r.x, r.y + t, t, r.h - t), a); }
    if (b & 255) { lg__fill(lg__r(r.x, r.y + r.h - t, r.w, t), b); lg__fill(lg__r(r.x + r.w - t, r.y, t, r.h - t), b); }
}
/* a box that fades from one colour on the left to another on the right */
static void lg__fade_across(lg__rect r, unsigned int left, unsigned int right) {
    lg_vertex *v;
    unsigned int *i, b;
    if (lg__offscreen(r)) return;
    v = lg__prim(4, 6, 0, &i, &b);
    lg__vert(v, r.x, r.y, lg__wu(), lg__wv(), left);                lg__vert(v + 1, r.x + r.w, r.y, lg__wu(), lg__wv(), right);
    lg__vert(v + 2, r.x + r.w, r.y + r.h, lg__wu(), lg__wv(), right); lg__vert(v + 3, r.x, r.y + r.h, lg__wu(), lg__wv(), left);
    i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
}
/* offers a part to the painter: 1 when it drew it */
static int lg__paint(lg_part part, lg__rect r, float hover, int held, int focused, int checked, float open, float value) {
    lg_part_state st;
    if (!lg__c.painter) return 0;
    st.part = part; st.x = r.x; st.y = r.y; st.w = r.w; st.h = r.h;
    st.hover = hover; st.held = held; st.focused = focused; st.checked = checked; st.open = open; st.value = value;
    return lg__c.painter(lg__c.painter_user, &st);
}
/* a raised part: a button's face, a popup, a tooltip. held: pressed in. lift: its shadow's reach */
static void lg__raised_lift(lg__rect r, unsigned int fill, float rad, int held, float lift) {
    lg_material *m = &lg__c.style.material;
    float bd = lg__max(lg__c.style.border, 1), in;
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (lift > 0 && !held)
        lg_draw_shadow(r.x, r.y + lift * 0.35f, r.w, r.h, rad, lift, lg__col(LG_COL_SHADOW));
    if (m->bevel) {                 /* hard edges: light from the top left, pressed the other way round */
        unsigned int light = m->bevel > 1 ? m->light : 0;
        lg__fill(r, fill);
        lg__bevel_lines(r, 1, held ? m->outline : m->highlight, held ? m->highlight : m->outline);
        lg__bevel_lines(lg__r(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 1, held ? m->lowlight : light, held ? light : m->lowlight);
        return;
    }
    if (m->outline & 255) lg__outline_round(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, m->outline, rad + 1, 15);
    lg__fill_round(r, fill, rad, 15);
    if ((m->sheen_top & 255) || (m->sheen_bottom & 255))
        lg_draw_rounded_gradient(r.x, r.y, r.w, r.h, rad, held ? m->sheen_bottom : m->sheen_top, held ? m->sheen_top : m->sheen_bottom);
    in = lg__floor(rad * 0.6f) + bd;
    if ((m->highlight & 255) && !held && r.w > 2 * in) lg__fill(lg__r(r.x + in, r.y + bd, r.w - 2 * in, 1), m->highlight);
    if ((m->lowlight & 255) && !held && r.w > 2 * in) lg__fill(lg__r(r.x + in, r.y + r.h - bd - 1, r.w - 2 * in, 1), m->lowlight);
    if (m->edge & 255) lg__outline_round(r, lg__c.style.border > 0 ? lg__c.style.border : 1, m->edge, rad, 15);
}
static void lg__raised(lg__rect r, unsigned int fill, float rad, int held) {
    lg__raised_lift(r, fill, rad, held, lg__c.style.material.lift);
}
/* a sunken part: a text field, a check box, a slider's groove. The caller draws its edge line. */
static void lg__sunken(lg__rect r, unsigned int fill, float rad) {
    lg_material *m = &lg__c.style.material;
    rad = lg__min(rad, lg__min(r.w, r.h) / 2);
    if (m->bevel) {                 /* hard edges, shaded the other way round from a button */
        lg__fill(r, fill);
        lg__bevel_lines(r, 1, m->lowlight, m->highlight);
        lg__bevel_lines(lg__r(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 1, m->outline, m->bevel > 1 ? m->light : 0);
        return;
    }
    if (m->ledge & 255) lg__fill_round(lg__r(r.x, r.y + 1, r.w, r.h), m->ledge, rad, 15);
    if (m->outline & 255) lg__outline_round(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, m->outline, rad + 1, 15);
    lg__fill_round(r, fill, rad, 15);
    if (m->inset & 255) lg_draw_rounded_gradient(r.x, r.y, r.w, lg__min(r.h, 10), lg__min(rad, 5), m->inset, m->inset & 0xFFFFFF00u);
}
/* the edge line of a field, unless hard bevelled edges have drawn it already */
static void lg__field_edge(lg__rect r, float rad, unsigned int col) {
    if (!lg__c.style.material.bevel) lg__outline_round(r, lg__c.style.border, col, rad, 15);
    else if (col == lg__col(LG_COL_ACCENT)) lg__outline(lg__r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 1, col);
}

/* how many straight pieces make a round edge look round: about one every 3 pixels */
static int lg__arc_steps(float radius, float turn) {
    int n = (int)(radius * (turn < 0 ? -turn : turn) / 3) + 1;
    return n < 6 ? 6 : n > 256 ? 256 : n;
}
LGDEF void lg_draw_arc(float cx, float cy, float r, float from, float to, float t, unsigned int rgba) {
    float p[2 * (LG__PATH_MAX + 1)], a0 = from * LG__PI / 180, turn = (to - from) * LG__PI / 180;
    int i, n = lg__arc_steps(r, turn), whole = turn >= 2 * LG__PI - 0.0001f || turn <= -2 * LG__PI + 0.0001f;
    if (r <= 0 || t <= 0) return;
    if (n > LG__PATH_MAX) n = LG__PATH_MAX;
    for (i = 0; i <= n; i++) {        /* the middle of the stroke, one point per step */
        float a = a0 + turn * (float)i / (float)n;
        p[2 * i] = cx + lg__cos(a) * r; p[2 * i + 1] = cy + lg__sin(a) * r;
    }
    if (whole) {                      /* a whole ring: the soft outline of a closed path, so it has no seam */
        float ro = r + t * 0.5f, q[2 * LG__PATH_MAX];
        for (i = 0; i < n; i++) { float a = a0 + turn * (float)i / (float)n; q[2 * i] = cx + lg__cos(a) * ro; q[2 * i + 1] = cy + lg__sin(a) * ro; }
        if (lg__clockwise(q, n)) lg__poly_line(q, n, t, rgba);
        return;
    }
    lg__strip(p, n + 1, t, rgba);
}
LGDEF void lg_draw_circle(float cx, float cy, float r, unsigned int rgba) {
    float p[2 * LG__PATH_MAX];
    int i, n = lg__arc_steps(r, 2 * LG__PI);
    if (r <= 0) return;
    if (n > LG__PATH_MAX) n = LG__PATH_MAX;
    for (i = 0; i < n; i++) {        /* clockwise on screen: the angle grows downwards */
        float a = 2 * LG__PI * (float)i / (float)n;
        p[2 * i] = cx + lg__cos(a) * r; p[2 * i + 1] = cy + lg__sin(a) * r;
    }
    lg__poly_fill(p, n, rgba);
}
LGDEF void lg_draw_text(float x, float y, const char *text, unsigned int rgba) { lg__text(x, y, text, text + strlen(text), rgba); }
LGDEF void lg_draw_image(void *texture, float x, float y, float w, float h, unsigned int rgba) {
    lg__quad(x, y, w, h, 0, 0, 1, 1, rgba, texture);
}
LGDEF void lg_mouse(float *x, float *y) { if (x) *x = lg__c.mx; if (y) *y = lg__c.my; }
LGDEF float lg_mouse_wheel(void) { return lg__c.wheel; }
LGDEF int lg_wants_frame(void) { return lg__c.again; }
LGDEF double lg_time(void) { return lg__c.time; }
LGDEF void lg_request_frame(void) { lg__c.again = 1; }

LGDEF float lg_anim(const char *id, float target, float seconds) {
    return lg__anim_key(lg__hash("#anim", 5, lg__id(id)), target, seconds);
}
static float lg__anim_key(unsigned int key, float target, float seconds) {
    int bits, *slot;
    float value;
    memcpy(&bits, &target, sizeof bits);
    slot = lg__state(key, bits);                    /* the first time: already there */
    memcpy(&value, slot, sizeof value);
    if (value != target) {
        /* an exponential approach, 99% of the way after `seconds`: k = 1 - e^-x, with e^x from
           its first terms (close enough for a frame's step, and no maths library needed) */
        float x = seconds > 0 ? 4.6f * lg__c.dt / seconds : 0;
        float k = seconds > 0 && !lg__c.reduced_motion ? 1.0f - 1.0f / (1 + x + x * x / 2 + x * x * x / 6) : 1.0f;
        value += (target - value) * k;
        if (k >= 1 || lg__absf(target - value) < 0.005f) value = target;
        else lg__c.again = 1;
        memcpy(slot, &value, sizeof value);
    }
    return value;
}
static float *lg__state_float(unsigned int key, float initial) {
    int bits;
    memcpy(&bits, &initial, sizeof bits);
    return (float *)(void *)lg__state(key, bits);
}
LGDEF float lg_spring(const char *id, float from, float target, float seconds, float damping) {
    unsigned int key = lg__hash("#spring", 7, lg__id(id));
    float value, speed, left, w;
    float *v = lg__state_float(key, from), *s;
    memcpy(&value, v, sizeof value);
    s = lg__state_float(lg__hash("v", 1, key), 0);
    memcpy(&speed, s, sizeof speed);
    if (!(seconds > 0) || lg__c.reduced_motion) { value = target; speed = 0; }
    else if (value != target || speed != 0) {
        w = 11.0f / seconds;
        for (left = lg__min(lg__c.dt, 0.05f); left > 0; left -= 0.004f) {      /* small steps, so it never blows up */
            float step = lg__min(left, 0.004f);
            speed += (w * w * (target - value) - 2 * lg__clamp(damping, 0.05f, 2) * w * speed) * step;
            value += speed * step;
        }
        if (lg__absf(target - value) < 0.001f && lg__absf(speed) < 0.02f) { value = target; speed = 0; }
        else lg__c.again = 1;
    }
    v = lg__state_float(key, from);      /* the second look-up may have emptied a full table */
    memcpy(v, &value, sizeof value);
    memcpy(s, &speed, sizeof speed);
    return value;
}
LGDEF void lg_effect_begin(void) {
    if (lg__c.neffects < 8) lg__c.effect_start[lg__c.neffects] = lg__c.nv;
    lg__c.neffects++;
}
LGDEF void lg_effect_end(float x, float y, float scale_x, float scale_y, float opacity) {
    int i;
    LOGUIA_ASSERT(lg__c.neffects > 0 && "lg_effect_end without lg_effect_begin");
    if (--lg__c.neffects >= 8) return;
    x += lg__c.move_x; y += lg__c.move_y;
    opacity = lg__clamp(opacity, 0, 1);
    for (i = lg__c.effect_start[lg__c.neffects]; i < lg__c.nv; i++) {
        lg_vertex *v = &lg__c.v[i];
        v->x = x + (v->x - x) * scale_x;
        v->y = y + (v->y - y) * scale_y;
        v->a = (unsigned char)((float)v->a * opacity + 0.5f);
    }
}
/* a damped spring from 0 to 1: past the target by about 9%, then back */
static float lg__spring(float t) {
    float e = 1 + 6 * t / 64;
    int i;
    if (t >= 1) return 1;
    for (i = 0; i < 6; i++) e *= e;         /* close to e^(6t), without <math.h> */
    return 1 - (lg__cos(8 * t) + 0.75f * lg__sin(8 * t)) / e;
}
LGDEF float lg_ease(float progress, int curve) {
    float t = lg__clamp(progress, 0, 1), a = 1 - t;
    switch (curve) {
    case LG_EASE_IN: return t * t * t;
    case LG_EASE_OUT: return 1 - a * a * a;
    case LG_EASE_IN_OUT: return t * t * (3 - 2 * t);
    case LG_EASE_SPRING: return lg__spring(t);
    default: return t;
    }
}
LGDEF float lg_animate(lg_animation *a, float target, float seconds, int curve) {
    double now = lg_time();
    float progress, value;
    if (!a) return target;
    if (!a->initialized || !(seconds > 0) || lg_reduced_motion() || now < a->when) {
        a->initialized = 1;
        a->when = now;
        a->start = a->target = target;
        a->duration = 0;
        return target;
    }
    progress = a->duration > 0 ? (float)((now - a->when) / a->duration) : 1;
    value = progress >= 1 ? a->target : a->start + (a->target - a->start) * lg_ease(progress, a->curve);
    if (target != a->target) {
        a->when = now;
        a->start = value;
        a->target = target;
        a->duration = seconds;
        a->curve = curve;
    }
    /* a spring passes its target on the way: it is done when its time is up, not when it gets there */
    if (value != a->target || (a->duration > 0 && now - a->when < a->duration)) lg_request_frame();
    return value;
}
LGDEF int lg_mouse_pressed(int button) { return button >= 0 && button < 3 && lg__c.mpressed[button]; }
LGDEF int lg_mouse_released(int button) { return button >= 0 && button < 3 && lg__c.mreleased[button]; }
LGDEF int lg_mouse_down(int button) { return button >= 0 && button < 3 && lg__c.mdown[button]; }
