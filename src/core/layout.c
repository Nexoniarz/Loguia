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
    float x, y, mt, mr, mb, ml;
    LOGUIA_ASSERT(lg__c.box && "widgets go between lg_begin and lg_end");
    l = &lg__c.box->lay;
    if (lg__c.next_h > 0) { h = lg__c.next_h; lg__c.next_h = 0; }
    mt = lg__c.next_margin[0]; mr = lg__c.next_margin[1]; mb = lg__c.next_margin[2]; ml = lg__c.next_margin[3];
    if (lg__c.next_min[0] > w) w = lg__c.next_min[0];
    if (lg__c.next_min[1] > h) h = lg__c.next_min[1];
    lg__c.next_margin[0] = lg__c.next_margin[1] = lg__c.next_margin[2] = lg__c.next_margin[3] = 0;
    lg__c.next_min[0] = lg__c.next_min[1] = 0;
    w = lg__floor(w); h = lg__floor(h);
    if (lg__c.has_next_pos) {       /* lg_set_cursor: this row starts where it was asked to */
        x = lg__floor(lg__c.next_x);
        y = l->line_y = lg__floor(lg__c.next_y);
        l->line_h = mt + h + mb;
        lg__c.has_next_pos = 0;
    } else if (x = lg__next_x(), l->same_line) {
        y = l->line_y;
        if (mt + h + mb < l->line_h) y += lg__floor((l->line_h - h - mt - mb) / 2);     /* centre short things on the line */
        else l->line_h = mt + h + mb;
    } else {
        y = l->line_y = l->cy;
        l->line_h = mt + h + mb;
    }
    /* something that filled the line gives up room for its margins */
    if ((mr > 0 || ml > 0) && x + ml + w + mr > l->x1 && x + w <= l->x1 + 0.5f) w = lg__max(1, lg__floor(l->x1 - x - ml - mr));
    x += ml; y += mt;
    l->line_x = x + w + mr;
    l->cy = l->line_y + l->line_h + lg__c.style.spacing_y;
    l->max_x = lg__max(l->max_x, x + w + mr);
    l->max_y = lg__max(l->max_y, l->line_y + l->line_h);
    l->same_line = 0;
    l->has_item = 1;
    lg__c.item_id = 0; lg__c.item_pressed = lg__c.item_key = 0;
    lg__c.item_rect = lg__r(x, y, w, h);
    if (lg__c.place_rect) { *lg__c.place_rect = lg__c.item_rect; lg__c.place_rect = 0; }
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
LGDEF void lg_separator(void) {
    lg__im_begin(LG_NODE_SEPARATOR, 0, 0, 0, 0);
    lg__separator(0);
    lg__im_end(0);
}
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

LGDEF int lg_layout_split(lg_rect area, int axis, int count, const float *tracks, float gap, lg_rect *cells) {
    float length = axis == LG_VERTICAL ? area.h : area.w, edge = 0;
    double fixed = 0, weight = 0, free_space;
    int i;
    if (!cells || count < 1 || (axis != LG_HORIZONTAL && axis != LG_VERTICAL) ||
        !(area.w >= 0 && area.h >= 0 && area.w <= 1e9f && area.h <= 1e9f && gap >= 0)) return 0;
    for (i = 0; i < count; i++) {
        float track = tracks ? tracks[i] : 0;
        if (!(track >= -1e9f && track <= 1e9f)) return 0;
        if (track > 0) fixed += track;
        else weight += track < 0 ? -track : 1;
    }
    gap = count > 1 ? lg__min(gap, length / (float)(count - 1)) : 0;
    free_space = lg__max(0, length - gap * (float)(count - 1));
    for (i = 0; i < count; i++) {
        float track = tracks ? tracks[i] : 0;
        float size = track > 0 ? (float)(track * (fixed > free_space ? free_space / fixed : 1)) :
            (float)((track < 0 ? -track : 1) * (free_space > fixed ? (free_space - fixed) / weight : 0));
        lg_rect cell = area;
        size = lg__clamp(size, 0, lg__max(0, length - edge));
        if (axis == LG_VERTICAL) { cell.y += edge; cell.h = size; }
        else { cell.x += edge; cell.w = size; }
        cells[i] = cell;
        edge += size + gap;
    }
    return 1;
}

LGDEF int lg_layout_begin(const char *id, int axis, float w, float h, int count, const float *tracks, float gap) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    lg__rect clip, area;
    lg__layout *lay;
    float y;
    if (!c->box || !id || count < 1 || count > LOGUIA_MAX_COLUMNS || c->nlayouts >= LOGUIA_MAX_LAYOUTS ||
        c->nids > LOGUIA_ID_STACK - 2 || c->nclips > LOGUIA_CLIP_STACK - 2 ||
        !(w >= -1e6f && w <= 1e6f && h >= -1e6f && h <= 1e6f)) return 0;
    f = &c->layouts[c->nlayouts];
    lay = &c->box->lay;
    clip = lg__seen();
    y = c->has_next_pos ? c->next_y : lay->same_line ? lay->line_y : lay->cy;
    w = lg__size(w, lg_available_width());
    h = lg__size(h, lg__max(0, clip.y + clip.h - y));
    if (!lg_layout_split(lg__r(0, 0, w, h), axis, count, tracks, gap, f->cells)) return 0;
    area = lg__place(w, h);
    if (area.h != h) lg_layout_split(lg__r(0, 0, area.w, area.h), axis, count, tracks, gap, f->cells);
    f->box = c->box;
    f->parent = *lay;
    f->count = count;
    f->index = f->active = 0;
    for (count = 0; count < f->count; count++) { f->cells[count].x += area.x; f->cells[count].y += area.y; }
    c->nlayouts++;
    lg_push_id_str(id);
    return 1;
}

static void lg__layout_leave_cell(lg__layout_frame *f) {
    if (!f->active) return;
    lg__pop_clip();
    lg_pop_id();
    f->box->lay = f->parent;
    lg__c.next_w = lg__c.next_h = 0;
    lg__c.has_next_pos = 0;
    f->active = 0;
}
LGDEF int lg_layout_next(void) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    lg__rect r;
    lg__layout *lay;
    if (!c->nlayouts) return 0;
    f = &c->layouts[c->nlayouts - 1];
    LOGUIA_ASSERT(c->box == f->box);
    lg__layout_leave_cell(f);
    if (f->index >= f->count) return 0;
    r = f->cells[f->index];
    lg_push_id(f->index++);
    lg__push_clip(r);
    lay = &f->box->lay;
    memset(lay, 0, sizeof *lay);
    lay->x0 = lay->max_x = r.x; lay->x1 = r.x + r.w;
    lay->cy = lay->max_y = r.y;
    f->active = 1;
    return 1;
}
LGDEF void lg_layout_end(void) {
    lg__ctx *c = &lg__c;
    lg__layout_frame *f;
    LOGUIA_ASSERT(c->nlayouts);
    f = &c->layouts[--c->nlayouts];
    LOGUIA_ASSERT(c->box == f->box);
    lg__layout_leave_cell(f);
    lg_pop_id();
}
