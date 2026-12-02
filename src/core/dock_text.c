/* ---------------------------------------------------------------- the docked layout as text */

/* One line per place ("N") and per window ("W"), each a list of whole numbers. */
static void lg__save_num(char *buf, int cap, int *n, int negative, unsigned int v, char end) {
    char t[12];
    int i, len = lg__itoa(v, t);
    if (negative) { if (*n < cap - 1) buf[*n] = '-'; ++*n; }
    for (i = 0; i < len; i++, ++*n) if (*n < cap - 1) buf[*n] = t[i];
    if (*n < cap - 1) buf[*n] = end;
    ++*n;
}
static void lg__save_int(char *buf, int cap, int *n, float v, char end) {
    int i = (int)lg__floor(v + 0.5f);
    lg__save_num(buf, cap, n, i < 0, i < 0 ? (unsigned int)-i : (unsigned int)i, end);
}
LGDEF int lg_dock_save(char *buf, int cap) {
    lg__ctx *c = &lg__c;
    int n = 0, i;
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) {
        lg__dock *d = &c->docks[i];
        if (d->kind == LG__D_FREE) continue;
        if (n < cap - 1) buf[n] = 'N';
        n++;
        lg__save_int(buf, cap, &n, (float)i, ' ');          lg__save_int(buf, cap, &n, (float)d->kind, ' ');
        lg__save_int(buf, cap, &n, (float)d->a, ' ');       lg__save_int(buf, cap, &n, (float)d->b, ' ');
        lg__save_int(buf, cap, &n, d->share * 10000, ' ');  lg__save_int(buf, cap, &n, (float)d->centre, ' ');
        lg__save_num(buf, cap, &n, 0, d->tab, ' ');         lg__save_int(buf, cap, &n, (float)(d->parent < 0 && i), ' ');
        lg__save_int(buf, cap, &n, d->fr.x, ' ');           lg__save_int(buf, cap, &n, d->fr.y, ' ');
        lg__save_int(buf, cap, &n, d->fr.w, ' ');           lg__save_int(buf, cap, &n, d->fr.h, '\n');
    }
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
        lg__box *b = &c->boxes[i];
        if (!b->id || !b->is_window || b->is_popup || !b->placed || (b->flags & LG__WINDOW_BAR)) continue;
        if (n < cap - 1) buf[n] = 'W';
        n++;
        lg__save_num(buf, cap, &n, 0, b->id, ' ');          lg__save_int(buf, cap, &n, (float)b->dock, ' ');
        lg__save_int(buf, cap, &n, (float)b->order, ' ');   lg__save_int(buf, cap, &n, b->fw, ' ');
        lg__save_int(buf, cap, &n, b->fh, ' ');             lg__save_int(buf, cap, &n, b->rect.x, ' ');
        lg__save_int(buf, cap, &n, b->rect.y, ' ');         lg__save_int(buf, cap, &n, b->dock ? b->fw : b->rect.w, ' ');
        lg__save_int(buf, cap, &n, b->dock ? b->fh : b->rect.h, '\n');
    }
    if (cap > 0) buf[n < cap ? n : cap - 1] = 0;
    return n;
}
static void lg__dock_reset(void) {
    lg__ctx *c = &lg__c;
    int i;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) if (c->boxes[i].dock) lg__undock(&c->boxes[i]);
    memset(c->docks, 0, sizeof c->docks);
    c->docks[0].kind = LG__D_HOLE; c->docks[0].parent = -1;
    c->drop_side = 0;
}
LGDEF void lg_dock_load(const char *text) {
    lg__ctx *c = &lg__c;
    const char *s = text;
    unsigned char seen[LOGUIA_MAX_DOCKS];
    int i, k, ok = 1, floats[LOGUIA_MAX_DOCKS];
    lg__dock_reset();
    memset(floats, 0, sizeof floats);
    while (*s) {
        double v[12];
        int count = 0, tag = *s++;
        memset(v, 0, sizeof v);
        if (tag == '\n') continue;
        while (*s && *s != '\n') {
            double x = 0;
            int neg = 0;
            if (*s == '-' && s[1] >= '0' && s[1] <= '9') { neg = 1; s++; }
            if (*s < '0' || *s > '9') { s++; continue; }
            for (; *s >= '0' && *s <= '9'; s++) x = x * 10 + (*s - '0');
            if (count < 12) v[count++] = neg ? -x : x;
        }
        if (*s) s++;
        if (tag == 'N' && count >= 12 && v[0] >= 0 && v[0] < LOGUIA_MAX_DOCKS && v[1] >= LG__D_HOLE && v[1] <= LG__D_ROWS) {
            lg__dock *d = &c->docks[(int)v[0]];
            memset(d, 0, sizeof *d);
            d->kind = (int)v[1]; d->parent = -1;
            d->a = v[2] > 0 && v[2] < LOGUIA_MAX_DOCKS ? (int)v[2] : 0; d->b = v[3] > 0 && v[3] < LOGUIA_MAX_DOCKS ? (int)v[3] : 0;
            d->share = d->kind >= LG__D_COLS ? lg__clamp((float)v[4] / 10000, 0.02f, 0.98f) : 0; d->centre = v[5] != 0;
            d->tab = v[6] > 0 && v[6] < 4294967296.0 ? (unsigned int)v[6] : 0;
            floats[(int)v[0]] = v[7] != 0;
            d->fr = lg__r((float)v[8], (float)v[9], (float)v[10], (float)v[11]);
        } else if (tag == 'W' && count >= 9 && v[0] >= 1 && v[0] < 4294967296.0) {
            int is_new;
            lg__box *b = lg__get_box((unsigned int)v[0], &is_new);
            if (is_new) { b->is_window = 1; b->z = ++c->top_z; b->last_frame = c->frame; }
            if (!b->is_window || b->is_popup) continue;
            b->placed = 1;
            b->dock = v[1] >= 1 && v[1] <= LOGUIA_MAX_DOCKS ? (int)v[1] : 0;
            b->order = (int)v[2];
            if (b->order > c->dock_order) c->dock_order = b->order;
            b->fw = (float)v[3]; b->fh = (float)v[4];
            b->rect = lg__r((float)v[5], (float)v[6], (float)v[7], (float)v[8]);
        }
    }
    /* a text that was damaged must not leave a tree with loops or loose ends: every place has to hang, once, under a top */
    if (c->docks[0].kind == LG__D_FREE) ok = 0;
    for (i = 0; i < LOGUIA_MAX_DOCKS && ok; i++) {
        lg__dock *d = &c->docks[i];
        if (d->kind < LG__D_COLS) continue;
        if (!d->a || !d->b || d->a == d->b || c->docks[d->a].kind == LG__D_FREE || c->docks[d->b].kind == LG__D_FREE ||
            c->docks[d->a].parent >= 0 || c->docks[d->b].parent >= 0) { ok = 0; break; }
        c->docks[d->a].parent = c->docks[d->b].parent = i;
    }
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) {
        seen[i] = c->docks[i].kind != LG__D_FREE && c->docks[i].parent < 0;
        if (i && seen[i] && !floats[i]) ok = 0;         /* only groups that float may be a top besides the screen */
        if (seen[i] && i) c->docks[i].z = ++c->top_z;
    }
    for (k = 0; k < LOGUIA_MAX_DOCKS && ok; k++)
        for (i = 0; i < LOGUIA_MAX_DOCKS; i++)
            if (seen[i] && c->docks[i].kind >= LG__D_COLS) seen[c->docks[i].a] = seen[c->docks[i].b] = 1;
    for (i = 0; i < LOGUIA_MAX_DOCKS; i++) if (c->docks[i].kind != LG__D_FREE && !seen[i]) ok = 0;
    if (!ok) lg__dock_reset();
    for (i = 0; i < LOGUIA_MAX_BOXES; i++)
        if (c->boxes[i].dock && c->docks[c->boxes[i].dock - 1].kind != LG__D_LEAF) lg__undock(&c->boxes[i]);
    lg__dock_layout();
}
