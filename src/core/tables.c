/* ---------------------------------------------------------------- tables */

static void lg__table_row_end(void) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    t->bottom = lg__max(t->row_y + lg__line_h() + 2 * c->style.padding_y, c->box->lay.max_y + c->style.padding_y);
    if (t->bg >= 0) c->v[t->bg + 2].y = c->v[t->bg + 3].y = t->bottom + c->v[t->bg].y - t->row_y;      /* the row's background: now its height is known */
    t->bg = -1;
    while (t->ncellbg > 0) { int k = t->cellbg[--t->ncellbg]; c->v[k + 2].y = c->v[k + 3].y = t->bottom + c->v[k].y - t->row_y; }
    if (t->row == 0 && (t->flags & LG_TABLE_HEADER) && (t->flags & LG_TABLE_SORT)) {       /* headings that sort */
        unsigned int key = lg__hash("#sort", 5, t->id);
        int *sort = lg__state(key, 0), i, hov;
        float size = lg__line_h();
        for (i = 0; i < t->cols; i++) {
            lg__rect cell = lg__r(t->colx[i] + 4, t->row_y, t->colx[i + 1] - t->colx[i] - 8, t->bottom - t->row_y);
            if (lg__behavior(lg__hash(&i, (int)sizeof i, key), cell, &hov, 0)) *sort = (*sort >> 1) == i + 1 ? *sort ^ 1 : (i + 1) << 1;
            if (hov) lg__fill(cell, lg__col(LG_COL_BUTTON_HOVER));
            if ((*sort >> 1) == i + 1)
                lg__icon(*sort & 1 ? 0x25BC : 0x25B2, t->colx[i + 1] - size - 4, t->row_y + (t->bottom - t->row_y - size) / 2, size, lg__col(LG_COL_TEXT_DIM));
        }
    }
}
/* how far the user has dragged the line in front of column i */
static int *lg__table_shift(int i) { return lg__state(lg__hash(&i, (int)sizeof i, lg__hash("#col", 4, lg__c.table.id)), 0); }
LGDEF void lg_begin_table(const char *name, int columns, const float *widths, int flags) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    lg__layout *l;
    float total, fixed = 0, share;
    int i, shared = 0;
    LOGUIA_ASSERT(c->box && !t->on && "tables go inside a window, and not inside each other");
    LOGUIA_ASSERT(columns >= 1 && columns <= LOGUIA_MAX_COLUMNS && "raise LOGUIA_MAX_COLUMNS");
    lg__im_begin(LG__CSS_TABLE, lg__id(name), name, 0, 0);
    lg__im_mark(t);
    l = &c->box->lay;
    l->same_line = 0;
    t->colx[0] = l->x0 + l->indent;
    total = lg__max(0, l->x1 - t->colx[0]);
    for (i = 0; i < columns; i++) { if (widths && widths[i] > 0) fixed += widths[i]; else shared++; }
    share = shared ? lg__max(0, total - fixed) / (float)shared : 0;
    for (i = 0; i < columns; i++) t->colx[i + 1] = t->colx[i] + (widths && widths[i] > 0 ? widths[i] : share);
    for (i = 0; i <= columns; i++) t->colx[i] = lg__floor(t->colx[i]);
    t->id = lg__id(name);
    for (i = 1; i < columns && (flags & LG_TABLE_RESIZE); i++)
        t->colx[i] = lg__max(t->colx[i - 1] + 24, lg__min(t->colx[i] + (float)*lg__table_shift(i), t->colx[columns] - 24 * (float)(columns - i)));
    t->on = 1; t->cols = columns; t->col = t->row = t->bg = -1; t->ncellbg = 0; t->flags = flags;
    t->x0 = l->x0; t->x1 = l->x1; t->indent = l->indent;
    t->top = t->row_y = t->bottom = l->cy;
    lg_push_id_str(name);
    c->ax_table_mark = c->nax_stack;
    lg__ax_push(lg__ax_add(LG_ROLE_TABLE, t->id, lg__r(t->colx[0], t->top, t->colx[columns] - t->colx[0], 0), name, lg__label_end(name), 0));
    c->ax_cell_mark = c->nax_stack;
}
/* a box from x0 to x1 whose bottom is set when the row ends; returns where its vertices are */
static int lg__table_back(float x0, float x1, float y, unsigned int col) {
    unsigned int *ix, base;
    lg_vertex *v = lg__prim(4, 6, 0, &ix, &base);
    lg__vert(v, x0, y, lg__wu(), lg__wv(), col);     lg__vert(v + 1, x1, y, lg__wu(), lg__wv(), col);
    lg__vert(v + 2, x1, y, lg__wu(), lg__wv(), col); lg__vert(v + 3, x0, y, lg__wu(), lg__wv(), col);
    ix[0] = base; ix[1] = base + 1; ix[2] = base + 2; ix[3] = base; ix[4] = base + 2; ix[5] = base + 3;
    return (int)base;
}
/* ends the open cell, and the row too when `row` is set */
static void lg__table_leave(int row) {
    lg__table *t = &lg__c.table;
    if (t->col >= 0) {
        lg__pop_clip(); lg_pop_id();
        lg__im_hover(&t->col, lg__r(t->colx[t->col], t->row_y, t->colx[t->col + 1] - t->colx[t->col], lg__max(t->bottom, lg__c.box->lay.max_y) - t->row_y));
        lg__im_close(&t->col);
    }
    if (row && t->row >= 0) {
        lg__table_row_end();
        lg__im_hover(&t->row, lg__r(t->colx[0], t->row_y, t->colx[t->cols] - t->colx[0], t->bottom - t->row_y));
        lg__im_close(&t->row);
    }
}
LGDEF void lg_table_next(void) {
    lg__ctx *c = &lg__c;
    lg_style *s = &c->style;
    lg__table *t = &c->table;
    lg__layout *l = &c->box->lay;
    lg__rect cl;
    int wraps;
    LOGUIA_ASSERT(t->on && "lg_table_next outside a table");
    lg__ax_pop_to(c->ax_cell_mark);
    wraps = t->col + 1 == t->cols || t->row < 0;
    lg__table_leave(wraps);
    t->col++;
    if (wraps) {                                    /* a new row */
        int bg = (t->flags & LG_TABLE_HEADER) && t->row < 0 ? (c->style.material.bevel > 1 ? LG_COL_BUTTON : LG_COL_TITLE) : (t->flags & LG_TABLE_STRIPES) && !(t->row & 1) ? LG_COL_HOVER : -1;
        unsigned int col;
        t->col = 0; t->row++; t->row_y = t->bottom;
        col = bg >= 0 ? lg__col(bg) : 0;
        lg__im_begin(LG__CSS_TR, lg__hash(&t->row, (int)sizeof t->row, t->id), 0, 0, 0);
        lg__im_mark(&t->row);
        if (c->sheet && (c->style.colors[LG_COL_FRAME] & 255)) col = c->style.colors[LG_COL_FRAME];
        if (col & 255) t->bg = lg__table_back(t->colx[0], t->colx[t->cols], t->row_y, col);
        if ((t->flags & LG_TABLE_BORDERS) && t->row > 0)
            lg__fill(lg__r(t->colx[0], t->row_y, t->colx[t->cols] - t->colx[0], s->border), lg__col(LG_COL_BORDER));
    }
    if (c->sheet) {
        int k = t->row * t->cols + t->col;
        lg__im_begin(t->row == 0 && (t->flags & LG_TABLE_HEADER) ? LG__CSS_TH : LG__CSS_TD, lg__hash(&k, (int)sizeof k, t->id ^ 0x7Du), 0, 0, 0);
        lg__im_mark(&t->col);
        if ((c->style.colors[LG_COL_FRAME] & 255) && t->ncellbg < LOGUIA_MAX_COLUMNS)
            t->cellbg[t->ncellbg++] = lg__table_back(t->colx[t->col], t->colx[t->col + 1], t->row_y, c->style.colors[LG_COL_FRAME]);
    }
    l->x0 = t->colx[t->col] + s->padding_x; l->x1 = t->colx[t->col + 1] - s->padding_x; l->indent = 0;
    l->cy = t->row_y + s->padding_y;
    l->same_line = l->has_item = 0;
    cl = lg__seen();
    lg__push_clip(lg__r(t->colx[t->col], cl.y, t->colx[t->col + 1] - t->colx[t->col], cl.h));
    lg_push_id(t->row * t->cols + t->col);          /* the same label may be used in every cell */
    if (c->ax_on) {
        int k = t->row * t->cols + t->col;
        int head = t->row == 0 && (t->flags & LG_TABLE_HEADER);
        lg__ax_push(lg__ax_add(head ? LG_ROLE_COLUMN_HEADER : LG_ROLE_CELL, lg__hash(&k, (int)sizeof k, t->id ^ 0xCE11u),
                               lg__r(t->colx[t->col], t->row_y, t->colx[t->col + 1] - t->colx[t->col], lg__line_h() + 2 * s->padding_y), 0, 0, 0));
        if (c->ax_last >= 0) { c->ax[c->ax_last].row = t->row; c->ax[c->ax_last].column = t->col; }
    }
}
LGDEF void lg_end_table(void) {
    lg__ctx *c = &lg__c;
    lg__table *t = &c->table;
    lg__layout *l = &c->box->lay;
    int i;
    LOGUIA_ASSERT(t->on && "lg_end_table without lg_begin_table");
    lg__ax_pop_to(c->ax_table_mark);
    lg__table_leave(1);
    for (i = 1; i < t->cols && (t->flags & LG_TABLE_RESIZE); i++) {         /* the lines between columns can be dragged */
        int hov, held, *shift = lg__table_shift(i);
        lg__behavior(lg__hash(&i, (int)sizeof i, lg__hash("#line", 5, t->id)), lg__r(t->colx[i] - 3, t->top, 7, t->bottom - t->top), &hov, &held);
        if (c->item_pressed) c->grab_x = c->mx - (float)*shift;
        else if (held) *shift = (int)(c->mx - c->grab_x);
        if (hov || held) lg__fill(lg__r(t->colx[i] - 1, t->top, 3, t->bottom - t->top), lg__col(LG_COL_ACCENT));
    }
    lg_pop_id();
    if (t->flags & LG_TABLE_BORDERS) {
        lg__outline(lg__r(t->colx[0], t->top, t->colx[t->cols] - t->colx[0], t->bottom - t->top), c->style.border, lg__col(LG_COL_BORDER));
        for (i = 1; i < t->cols; i++) lg__fill(lg__r(t->colx[i], t->top, c->style.border, t->bottom - t->top), lg__col(LG_COL_BORDER));
    }
    l->x0 = t->x0; l->x1 = t->x1; l->indent = t->indent;
    l->line_y = t->top; l->line_h = t->bottom - t->top; l->line_x = t->colx[t->cols];
    l->cy = t->bottom + c->style.spacing_y;
    l->max_x = lg__max(l->max_x, t->colx[t->cols]);
    l->max_y = lg__max(l->max_y, t->bottom);
    l->same_line = 0; l->has_item = 1;
    t->on = 0;
    lg__im_close(t);
}
LGDEF int lg_table_sort(int *column, int *descending) {
    int v;
    LOGUIA_ASSERT(lg__c.table.on && "lg_table_sort outside a table");
    v = *lg__state(lg__hash("#sort", 5, lg__c.table.id), 0);
    if (column) *column = (v >> 1) - 1;
    if (descending) *descending = v & 1;
    return v != 0;
}
