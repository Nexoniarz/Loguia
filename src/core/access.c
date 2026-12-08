/* ---------------------------------------------------------------- accessibility */

static int lg__ax_grow(void **p, int *cap, int need, int size) {
    int n = *cap ? *cap : 64;
    void *q;
    if (need <= *cap) return 1;
    while (n < need) n *= 2;
    q = LOGUIA_REALLOC(*p, (size_t)n * (size_t)size);
    if (!q) return 0;
    *p = q; *cap = n;
    return 1;
}
/* text kept for this frame's nodes; 0 is "" */
static int lg__ax_str(const char *s, const char *e) {
    lg__ctx *c = &lg__c;
    int n = s ? (int)(e ? e - s : (long)strlen(s)) : 0, at;
    if (n <= 0) return 0;
    if (!lg__ax_grow((void **)&c->ax_txt, &c->captxt, c->ntxt + n + 1, 1)) return 0;
    at = c->ntxt;
    memcpy(c->ax_txt + at, s, (size_t)n);
    c->ax_txt[at + n] = 0;
    c->ntxt += n + 1;
    return at;
}
/* a text with every character shown as a dot, as a password field shows it */
static int lg__ax_dots(const char *s) {
    char dots[3 * 256];
    int n = 0;
    while (*s && n < (int)sizeof dots - 3) {
        unsigned int cp;
        s = lg__utf8(s, s + 4, &cp);
        dots[n++] = (char)0xE2; dots[n++] = (char)0x80; dots[n++] = (char)0xA2;
    }
    return lg__ax_str(dots, dots + n);
}
static int lg__ax_chars(const char *s, int bytes) {      /* how many characters the first `bytes` are */
    int n = 0, i;
    for (i = 0; i < bytes && s[i]; i++) n += ((unsigned char)s[i] & 0xC0) != 0x80;
    return n;
}
static int lg__ax_bytes(const char *s, int chars) {      /* where character number `chars` starts */
    int i = 0;
    while (s[i] && chars > 0) { i++; while (((unsigned char)s[i] & 0xC0) == 0x80) i++; chars--; }
    return i;
}
static int lg__ax_parent(void) { return lg__c.nax_stack ? lg__c.ax_stack[lg__c.nax_stack - 1].node : -1; }
static int lg__ax_parent_role(void) { int p = lg__ax_parent(); return p >= 0 ? lg__c.ax[p].role : LG_ROLE_NONE; }
/* a node for the part just made: id 0 gives one that stays the same while the parts around it do */
static int lg__ax_add(int role, unsigned int id, lg__rect r, const char *name, const char *name_end, int state) {
    lg__ctx *c = &lg__c;
    lg_access_node *n;
    lg__rect cl;
    int i, parent;
    if (!c->ax_on) return -1;
    if (!lg__ax_grow((void **)&c->ax, &c->capax, c->nax + 1, (int)sizeof *c->ax) ||
        !lg__ax_grow((void **)&c->ax_soff, &c->capsoff, (c->nax + 1) * 4, (int)sizeof(int))) return -1;
    parent = lg__ax_parent();
    if (!id) {
        int k = c->nax_stack ? c->ax_stack[c->nax_stack - 1].anon++ : c->ax_top_anon++;
        id = lg__hash(&k, (int)sizeof k, (parent >= 0 ? c->ax[parent].id : 0x51EDu) ^ 0xA11Cu);
    }
    i = c->nax++;
    n = &c->ax[i];
    memset(n, 0, sizeof *n);
    n->id = id; n->parent = parent; n->role = role; n->depth = c->nax_stack;
    n->x = r.x; n->y = r.y; n->w = r.w; n->h = r.h;
    n->row = n->column = -1;
    if (c->disabled) state = (state & ~LG_ACCESS_FOCUSABLE) | LG_ACCESS_DISABLED;
    if (c->win && c->win->hidden) state |= LG_ACCESS_HIDDEN;
    else if (c->nclips) {
        cl = lg__clip();
        if (r.x >= cl.x + cl.w || r.y >= cl.y + cl.h || r.x + r.w <= cl.x || r.y + r.h <= cl.y) state |= LG_ACCESS_OFFSCREEN;
    }
    if ((state & LG_ACCESS_FOCUSABLE) && (c->focus ? c->focus == id : c->nav_id == id) && !(state & LG_ACCESS_HIDDEN)) {
        state |= LG_ACCESS_FOCUSED;
        c->ax_focus = i;
    }
    n->state = state;
    c->ax_soff[i * 4] = lg__ax_str(name, name_end);
    c->ax_soff[i * 4 + 1] = c->ax_soff[i * 4 + 2] = c->ax_soff[i * 4 + 3] = 0;
    c->ax_last = i;
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
    lg__uia_record_node(i, c->layer, c->nclips ? lg__clip() : lg__r(0, 0, c->w, c->h));
#endif
    return i;
}
static void lg__ax_push(int node) {
    lg__ctx *c = &lg__c;
    if (c->nax_stack >= (int)(sizeof c->ax_stack / sizeof c->ax_stack[0])) { c->nax_stack++; return; }
    c->ax_stack[c->nax_stack].node = node;
    c->ax_stack[c->nax_stack].anon = 0;
    c->nax_stack++;
}
static void lg__ax_pop_to(int depth) { if (lg__c.nax_stack > depth) lg__c.nax_stack = depth < 0 ? 0 : depth; }
static void lg__ax_set_text(int i, int which, const char *s, const char *e) { if (i >= 0) lg__c.ax_soff[i * 4 + which] = lg__ax_str(s, e); }
enum { LG__AX_SELECT_TEXT = LG_ACCESS_SET_EXPANDED + 1, LG__AX_SCROLL_TEXT };

static int lg__ax_take_request(unsigned int id, int action, lg__ax_request *out) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++) {
        if (c->ax_do[k].id != id || c->ax_do[k].action != action) continue;
        *out = c->ax_do[k];
        c->ax_do[k] = c->ax_do[--c->nax_do];
        c->again = 1;
        return 1;
    }
    return 0;
}

/* a request from lg_access_do for this widget, taken: 1 when there was one */
static int lg__ax_take(unsigned int id, int action, float *value, char **text) {
    lg__ax_request request;
    if (!lg__ax_take_request(id, action, &request)) return 0;
    if (lg__c.disabled) { LOGUIA_FREE(request.text); return 0; }
    if (value) *value = request.value;
    if (text) *text = request.text;
    else LOGUIA_FREE(request.text);
    return 1;
}

static void lg__ax_index(const lg_access_node *n, int count, int **map, int *cap) {
    int size = 16, i;
    while (size < count * 2) size *= 2;
    if (*cap < size) {
        int *m = (int *)LOGUIA_REALLOC(*map, (size_t)size * sizeof(int));
        if (!m) { *cap = 0; return; }
        *map = m; *cap = size;
    }
    memset(*map, 0, (size_t)*cap * sizeof(int));
    for (i = 0; i < count; i++) {
        unsigned int h = n[i].id & (unsigned int)(*cap - 1);
        while ((*map)[h]) { if (n[(*map)[h] - 1].id == n[i].id) break; h = (h + 1) & (unsigned int)(*cap - 1); }
        if (!(*map)[h]) (*map)[h] = i + 1;            /* the first of two with one id wins */
    }
}
static int lg__ax_lookup(const lg_access_node *n, const int *map, int cap, unsigned int id) {
    unsigned int h;
    if (!cap) return -1;
    for (h = id & (unsigned int)(cap - 1); map[h]; h = (h + 1) & (unsigned int)(cap - 1))
        if (n[map[h] - 1].id == id) return map[h] - 1;
    return -1;
}
static int lg__ax_same(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : "") == 0; }
/* at the end of a frame: the texts in place, what changed since the frame before, and this frame kept for the next */
static void lg__ax_finish(void) {
    lg__ctx *c = &lg__c;
    int i;
    for (i = 0; i < c->nax; i++) {
        lg_access_node *n = &c->ax[i];
        const char *t = c->ax_txt ? c->ax_txt : "";
        n->name = c->ax_txt ? t + c->ax_soff[i * 4] : "";
        n->description = c->ax_txt ? t + c->ax_soff[i * 4 + 1] : "";
        n->text = c->ax_txt ? t + c->ax_soff[i * 4 + 2] : "";
        n->shortcut = c->ax_txt ? t + c->ax_soff[i * 4 + 3] : "";
    }
    lg__ax_index(c->ax, c->nax, &c->ax_map, &c->capmap);
    lg__ax_index(c->ax_old, c->nax_old, &c->ax_map_old, &c->capmap_old);
    for (i = 0; i < c->nax; i++) {
        lg_access_node *n = &c->ax[i];
        int o = lg__ax_lookup(c->ax_old, c->ax_map_old, c->capmap_old, n->id);
        if (o < 0) {
            n->changes = LG_ACCESS_NEW;
            if (n->parent >= 0) c->ax[n->parent].changes |= LG_ACCESS_CHILDREN_CHANGED;
            continue;
        } else {
            const lg_access_node *p = &c->ax_old[o];
            if (!lg__ax_same(n->name, p->name)) n->changes |= LG_ACCESS_NAME_CHANGED;
            if (!lg__ax_same(n->description, p->description)) n->changes |= LG_ACCESS_DESCRIPTION_CHANGED;
            if (!lg__ax_same(n->text, p->text)) n->changes |= LG_ACCESS_TEXT_CHANGED;
            if (n->value != p->value || n->min != p->min || n->max != p->max) n->changes |= LG_ACCESS_VALUE_CHANGED;
            if (n->state != p->state) n->changes |= LG_ACCESS_STATE_CHANGED;
            if (n->caret != p->caret || n->selection != p->selection) n->changes |= LG_ACCESS_CARET_MOVED;
            if (n->x != p->x || n->y != p->y || n->w != p->w || n->h != p->h) n->changes |= LG_ACCESS_MOVED;
            if ((n->parent >= 0 ? c->ax[n->parent].id : 0) != (p->parent >= 0 ? c->ax_old[p->parent].id : 0) && n->parent >= 0)
                c->ax[n->parent].changes |= LG_ACCESS_CHILDREN_CHANGED;
        }
    }
    c->ngone = 0;
    for (i = 0; i < c->nax_old; i++) {
        int now;
        if (lg__ax_lookup(c->ax, c->ax_map, c->capmap, c->ax_old[i].id) >= 0) continue;
        if (!lg__ax_grow((void **)&c->ax_gone, &c->capgone, c->ngone + 1, (int)sizeof(unsigned int)) ||
            !lg__ax_grow((void **)&c->ax_gone_in, &c->capgone_in, c->ngone + 1, (int)sizeof(unsigned int))) break;
        c->ax_gone_in[c->ngone] = c->ax_old[i].parent >= 0 ? c->ax_old[c->ax_old[i].parent].id : 0;
        c->ax_gone[c->ngone++] = c->ax_old[i].id;
        now = c->ax_old[i].parent >= 0 ? lg__ax_lookup(c->ax, c->ax_map, c->capmap, c->ax_old[c->ax_old[i].parent].id) : -1;
        if (now >= 0) c->ax[now].changes |= LG_ACCESS_CHILDREN_CHANGED;
    }
}
/* the frame after: this frame's nodes become the old ones (lg_begin_frame) */
static void lg__ax_keep(void) {
    lg__ctx *c = &lg__c;
    int i;
    if (!lg__ax_grow((void **)&c->ax_old, &c->capax_old, c->nax, (int)sizeof *c->ax) ||
        !lg__ax_grow((void **)&c->ax_txt_old, &c->captxt_old, c->ntxt + 1, 1)) { c->nax_old = 0; return; }
    if (c->nax) memcpy(c->ax_old, c->ax, (size_t)c->nax * sizeof *c->ax);
    if (c->ntxt) memcpy(c->ax_txt_old, c->ax_txt, (size_t)c->ntxt);
    c->nax_old = c->nax;
    for (i = 0; i < c->nax; i++) {      /* the texts now point into the old copy */
        lg_access_node *n = &c->ax_old[i];
        n->name = c->ax_txt_old + c->ax_soff[i * 4];
        n->description = c->ax_txt_old + c->ax_soff[i * 4 + 1];
        n->text = c->ax_txt_old + c->ax_soff[i * 4 + 2];
        n->shortcut = c->ax_txt_old + c->ax_soff[i * 4 + 3];
    }
}
static void lg__ax_begin_frame(void) {
    lg__ctx *c = &lg__c;
    if (c->ax_on && c->ax_txt) lg__ax_keep();
    c->nax = 0; c->nax_stack = 0; c->ax_top_anon = 0;
    c->ntxt = 0;
    if (c->ax_on && lg__ax_grow((void **)&c->ax_txt, &c->captxt, 1, 1)) { c->ax_txt[0] = 0; c->ntxt = 1; }
    c->ax_focus = c->ax_last = -1;
    c->ax_popup_owner = -1;
    c->ax_said = 0;
}
static void lg__ax_end_frame(void) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++)             /* asked before this frame and nothing took it: its widget is gone */
        if (c->ax_do[k].frame < c->frame) { LOGUIA_FREE(c->ax_do[k].text); c->ax_do[k--] = c->ax_do[--c->nax_do]; }
    if (c->ax_on) lg__ax_finish();
}
static void lg__ax_free(void) {
    lg__ctx *c = &lg__c;
    int k;
    for (k = 0; k < c->nax_do; k++) LOGUIA_FREE(c->ax_do[k].text);
    LOGUIA_FREE(c->ax); LOGUIA_FREE(c->ax_old); LOGUIA_FREE(c->ax_soff); LOGUIA_FREE(c->ax_txt); LOGUIA_FREE(c->ax_txt_old);
    LOGUIA_FREE(c->ax_map); LOGUIA_FREE(c->ax_map_old); LOGUIA_FREE(c->ax_gone); LOGUIA_FREE(c->ax_gone_in);
}

LGDEF void lg_access_enable(int on) {
    lg__ctx *c = &lg__c;
    if (!on == !c->ax_on) return;
    c->ax_on = on != 0;
    c->nax = c->nax_old = c->ngone = 0;
    c->again = 1;
}
LGDEF int lg_access_enabled(void) { return lg__c.ax_on; }
LGDEF const lg_access_node *lg_access_nodes(int *count) { if (count) *count = lg__c.nax; return lg__c.ax; }
LGDEF int lg_access_removed(const unsigned int **ids, const unsigned int **parents) {
    if (ids) *ids = lg__c.ax_gone;
    if (parents) *parents = lg__c.ax_gone_in;
    return lg__c.ngone;
}
LGDEF const lg_access_node *lg_access_before(unsigned int id) {
    int i = lg__ax_lookup(lg__c.ax_old, lg__c.ax_map_old, lg__c.capmap_old, id);
    return i >= 0 ? &lg__c.ax_old[i] : 0;
}
LGDEF int lg_access_find(unsigned int id) { return lg__ax_lookup(lg__c.ax, lg__c.ax_map, lg__c.capmap, id); }
LGDEF int lg_access_focus(void) { return lg__c.ax_focus; }
static lg__ax_request *lg__ax_queue(unsigned int id, int action) {
    lg__ctx *c = &lg__c;
    lg__ax_request *request;
    int k;
    for (k = 0; k < c->nax_do; k++)           /* the newest request for a widget replaces an older one of the same kind */
        if (c->ax_do[k].id == id && c->ax_do[k].action == action) { LOGUIA_FREE(c->ax_do[k].text); c->ax_do[k] = c->ax_do[--c->nax_do]; break; }
    if (c->nax_do >= (int)(sizeof c->ax_do / sizeof c->ax_do[0])) return NULL;
    request = &c->ax_do[c->nax_do++];
    memset(request, 0, sizeof *request);
    request->id = id; request->action = action; request->frame = c->frame;
    c->again = 1;
    return request;
}
LGDEF void lg_access_do(unsigned int id, int action, float value, const char *text) {
    lg__ax_request *request = lg__ax_queue(id, action);
    if (!request) return;
    request->value = value;
    if (text) {
        size_t n = strlen(text);
        request->text = (char *)LOGUIA_MALLOC(n + 1);
        if (request->text) memcpy(request->text, text, n + 1);
    }
}
LGDEF void lg_access_select_text(unsigned int id, int start, int end) {
    lg__ax_request *request = lg__ax_queue(id, LG__AX_SELECT_TEXT);
    if (!request) return;
    request->start = start;
    request->end = end;
}
LGDEF int lg_access_waiting(void) { return lg__c.nax_do > 0; }
LGDEF void lg_announce(const char *text, int urgent) {
    lg__ctx *c = &lg__c;
    size_t n = strlen(text);
    if (n >= sizeof c->ax_say) n = sizeof c->ax_say - 1;
    while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) n--;      /* never half a character */
    memcpy(c->ax_say, text, n);
    c->ax_say[n] = 0;
    c->ax_said = 1;
    c->ax_urgent = urgent != 0;
}
LGDEF const char *lg_access_announcement(int *urgent) {
    if (urgent) *urgent = lg__c.ax_urgent;
    return lg__c.ax_said ? lg__c.ax_say : 0;
}
LGDEF void lg_access_item(int role, const char *name, int state) {
    lg__ctx *c = &lg__c;
    lg_access_node *n;
    if (c->ax_last < 0 || !c->ax_on) return;
    n = &c->ax[c->ax_last];
    n->role = role;
    if (name) lg__ax_set_text(c->ax_last, 0, name, lg__label_end(name));
    n->state = state | (n->state & (LG_ACCESS_FOCUSED | LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN | LG_ACCESS_FOCUSABLE));
}
LGDEF void lg_access_value(float value, float lo, float hi, const char *text) {
    lg__ctx *c = &lg__c;
    if (c->ax_last < 0 || !c->ax_on) return;
    c->ax[c->ax_last].value = value; c->ax[c->ax_last].min = lo; c->ax[c->ax_last].max = hi;
    if (text) lg__ax_set_text(c->ax_last, 2, text, 0);
}
LGDEF void lg_access_description(const char *text) { if (lg__c.ax_on && text) lg__ax_set_text(lg__c.ax_last, 1, text, 0); }
LGDEF int lg_access_add(int role, const char *name, float x, float y, float w, float h, int state) {
    return lg__ax_add(role, 0, lg__r(x, y, w, h), name, name ? lg__label_end(name) : 0, state);
}
LGDEF void lg_access_begin_group(int role, const char *name, float x, float y, float w, float h) {
    lg__ax_push(lg__ax_add(role, name && *name ? lg__id(name) : 0, lg__r(x, y, w, h), name, name ? lg__label_end(name) : 0, 0));
}
LGDEF void lg_access_end_group(void) { lg__ax_pop_to(lg__c.nax_stack - 1); }
LGDEF void lg_set_reduced_motion(int on) { lg__c.reduced_motion = on != 0; }
LGDEF int lg_reduced_motion(void) { return lg__c.reduced_motion; }
