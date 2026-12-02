/* ======================================================================================
   LOGUIA_SOFTWARE: draw into a pixel buffer
   ====================================================================================== */
static float lg__edge(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}
/* a pixel exactly on an edge belongs to only one of the two triangles sharing it */
static int lg__owns(float ax, float ay, float bx, float by) { return (ay == by && bx < ax) || by < ay; }
/* how solid the font picture is at (u, v), counted in its pixels; blends the four nearest */
static float lg__soft_font(const lg_font *f, float u, float v) {
    float fx = u - 0.5f, fy = v - 0.5f, top, bottom;
    int x0 = (int)lg__floor(fx), y0 = (int)lg__floor(fy), x1, y1;
    fx -= (float)x0; fy -= (float)y0;
    x1 = x0 + 1; y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= f->width) x1 = f->width - 1;
    if (y1 >= f->height) y1 = f->height - 1;
    if (x0 > x1) x0 = x1;
    if (y0 > y1) y0 = y1;
    top = f->pixels[y0 * f->width + x0] * (1 - fx) + f->pixels[y0 * f->width + x1] * fx;
    bottom = f->pixels[y1 * f->width + x0] * (1 - fx) + f->pixels[y1 * f->width + x1] * fx;
    return (top * (1 - fy) + bottom * fy) / 255.0f;
}
static void lg__soft_blend(unsigned char *p, float r, float g, float b, float al) {
    p[0] = (unsigned char)(p[0] + (r - p[0]) * al + 0.5f);     /* rounded, so a solid colour stays exact */
    p[1] = (unsigned char)(p[1] + (g - p[1]) * al + 0.5f);
    p[2] = (unsigned char)(p[2] + (b - p[2]) * al + 0.5f);
    p[3] = (unsigned char)(p[3] + (255 - p[3]) * al + 0.5f);
}
/* the colour of a picture at (u, v), counted in its pixels; blends the four nearest */
static void lg__soft_image_at(const lg_soft_image *im, float u, float v, float *out) {
    float fx = u - 0.5f, fy = v - 0.5f;
    int x0 = (int)lg__floor(fx), y0 = (int)lg__floor(fy), x1, y1, k;
    const unsigned char *p00, *p10, *p01, *p11;
    fx -= (float)x0; fy -= (float)y0;
    x1 = x0 + 1; y1 = y0 + 1;
    x0 = x0 < 0 ? 0 : x0 >= im->width ? im->width - 1 : x0;  x1 = x1 < 0 ? 0 : x1 >= im->width ? im->width - 1 : x1;
    y0 = y0 < 0 ? 0 : y0 >= im->height ? im->height - 1 : y0; y1 = y1 < 0 ? 0 : y1 >= im->height ? im->height - 1 : y1;
    p00 = im->rgba + ((size_t)y0 * (size_t)im->width + (size_t)x0) * 4; p10 = im->rgba + ((size_t)y0 * (size_t)im->width + (size_t)x1) * 4;
    p01 = im->rgba + ((size_t)y1 * (size_t)im->width + (size_t)x0) * 4; p11 = im->rgba + ((size_t)y1 * (size_t)im->width + (size_t)x1) * 4;
    /* weighted by alpha, so a see-through pixel's colour does not bleed into its neighbours */
    {
        float w00 = (1 - fx) * (1 - fy) * p00[3], w10 = fx * (1 - fy) * p10[3], w01 = (1 - fx) * fy * p01[3], w11 = fx * fy * p11[3];
        float wsum = w00 + w10 + w01 + w11;
        out[3] = wsum / 255.0f;
        for (k = 0; k < 3; k++) out[k] = wsum > 0 ? (p00[k] * w00 + p10[k] * w10 + p01[k] * w01 + p11[k] * w11) / wsum : 0;
    }
}
/* the first pixel whose middle is at or after v */
static int lg__soft_first(float v) { return -(int)lg__floor(0.5f - v); }

LGDEF void lg_soft_render(unsigned char *rgba, int w, int h) {
    const lg_draw_list *d = lg_get_draw_list();
    const lg_font *f = &lg__c.font;
    float sx = lg__c.w > 0 ? (float)w / lg__c.w : 1, sy = lg__c.h > 0 ? (float)h / lg__c.h : 1;
    float fw = (float)f->width, fh = (float)f->height;
    int ci, x, y;
    unsigned int k;
    for (ci = 0; ci < d->cmd_count; ci++) {
        const lg_cmd *cmd = &d->cmds[ci];
        const lg_soft_image *im = (const lg_soft_image *)cmd->texture;
        int cx0 = lg__soft_first(lg__max(0, cmd->clip_x * sx)), cy0 = lg__soft_first(lg__max(0, cmd->clip_y * sy));
        int cx1 = lg__soft_first(lg__min((float)w, (cmd->clip_x + cmd->clip_w) * sx));
        int cy1 = lg__soft_first(lg__min((float)h, (cmd->clip_y + cmd->clip_h) * sy));
        for (k = 0; k + 2 < cmd->index_count; k += 3) {
            const unsigned int *ix = d->indices + cmd->first_index + k;
            const lg_vertex *a = &d->vertices[ix[0]], *b = &d->vertices[ix[1]], *c = &d->vertices[ix[2]];
            float ax = a->x * sx, ay = a->y * sy, bx = b->x * sx, by = b->y * sy, px = c->x * sx, py = c->y * sy, area;
            int x0, y0, x1, y1, flat = im || (a->u == b->u && a->u == c->u && a->v == b->v && a->v == c->v);
            if (im && (!im->rgba || im->width <= 0 || im->height <= 0)) continue;

            /* two triangles that make an upright box of one colour - nearly everything in an
               interface, every letter too - are filled directly, with no edge tests */
            if (k + 5 < cmd->index_count && ix[3] == ix[0] && ix[4] == ix[2]) {
                const lg_vertex *e = &d->vertices[ix[5]];
                if (a->y == b->y && b->x == c->x && c->y == e->y && e->x == a->x && a->x < b->x && a->y < c->y &&
                    memcmp(&a->r, &b->r, 4) == 0 && memcmp(&a->r, &c->r, 4) == 0 && memcmp(&a->r, &e->r, 4) == 0) {
                    float tw = im ? (float)im->width : fw, th = im ? (float)im->height : fh;
                    float al = a->a / 255.0f, du = (c->u - a->u) * tw / (px - ax), dv = (c->v - a->v) * th / (py - ay);
                    x0 = lg__soft_first(ax); x1 = lg__soft_first(px); y0 = lg__soft_first(ay); y1 = lg__soft_first(py);
                    if (x0 < cx0) x0 = cx0;
                    if (y0 < cy0) y0 = cy0;
                    if (x1 > cx1) x1 = cx1;
                    if (y1 > cy1) y1 = cy1;
                    for (y = y0; y < y1; y++) {
                        unsigned char *p = rgba + ((size_t)y * (size_t)w + (size_t)x0) * 4;
                        float v = a->v * th + ((float)y + 0.5f - ay) * dv;
                        for (x = x0; x < x1; x++, p += 4) {
                            float m;
                            if (im) {
                                float t[4];
                                lg__soft_image_at(im, a->u * tw + ((float)x + 0.5f - ax) * du, v, t);
                                m = al * t[3];
                                if (m > 0) lg__soft_blend(p, a->r * t[0] / 255.0f, a->g * t[1] / 255.0f, a->b * t[2] / 255.0f, m > 1 ? 1 : m);
                                continue;
                            }
                            m = flat ? al : al * lg__soft_font(f, a->u * fw + ((float)x + 0.5f - ax) * du, v);
                            if (m >= 1) { p[0] = a->r; p[1] = a->g; p[2] = a->b; p[3] = 255; }
                            else if (m > 0) lg__soft_blend(p, a->r, a->g, a->b, m);
                        }
                    }
                    k += 3;
                    continue;
                }
            }

            area = lg__edge(ax, ay, bx, by, px, py);
            if (area == 0) continue;
            if (area < 0) { const lg_vertex *t = b; float tx = bx, ty = by; b = c; c = t; bx = px; by = py; px = tx; py = ty; area = -area; }
            x0 = (int)lg__max((float)cx0, lg__floor(lg__min(ax, lg__min(bx, px))));
            y0 = (int)lg__max((float)cy0, lg__floor(lg__min(ay, lg__min(by, py))));
            x1 = (int)lg__min((float)cx1, lg__floor(lg__max(ax, lg__max(bx, px))) + 1);
            y1 = (int)lg__min((float)cy1, lg__floor(lg__max(ay, lg__max(by, py))) + 1);
            for (y = y0; y < y1; y++)
                for (x = x0; x < x1; x++) {
                    float qx = (float)x + 0.5f, qy = (float)y + 0.5f;
                    float w0 = lg__edge(bx, by, px, py, qx, qy);
                    float w1 = lg__edge(px, py, ax, ay, qx, qy);
                    float w2 = lg__edge(ax, ay, bx, by, qx, qy);
                    float al;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    if ((w0 == 0 && !lg__owns(bx, by, px, py)) || (w1 == 0 && !lg__owns(px, py, ax, ay)) ||
                        (w2 == 0 && !lg__owns(ax, ay, bx, by))) continue;
                    w0 /= area; w1 /= area; w2 /= area;
                    al = (w0 * a->a + w1 * b->a + w2 * c->a) / 255.0f;
                    if (im) {
                        float t[4];
                        lg__soft_image_at(im, (w0 * a->u + w1 * b->u + w2 * c->u) * (float)im->width,
                                          (w0 * a->v + w1 * b->v + w2 * c->v) * (float)im->height, t);
                        al *= t[3];
                        if (al <= 0) continue;
                        lg__soft_blend(rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, (w0 * a->r + w1 * b->r + w2 * c->r) * t[0] / 255.0f,
                                       (w0 * a->g + w1 * b->g + w2 * c->g) * t[1] / 255.0f, (w0 * a->b + w1 * b->b + w2 * c->b) * t[2] / 255.0f, al > 1 ? 1 : al);
                        continue;
                    }
                    if (!flat) al *= lg__soft_font(f, (w0 * a->u + w1 * b->u + w2 * c->u) * fw, (w0 * a->v + w1 * b->v + w2 * c->v) * fh);
                    if (al <= 0) continue;
                    lg__soft_blend(rgba + ((size_t)y * (size_t)w + (size_t)x) * 4, w0 * a->r + w1 * b->r + w2 * c->r,
                                   w0 * a->g + w1 * b->g + w2 * c->g, w0 * a->b + w1 * b->b + w2 * c->b, al > 1 ? 1 : al);
                }
        }
    }
}
