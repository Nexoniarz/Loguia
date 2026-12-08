/* ---------------------------------------------------------------- setup, input, frames */

#include <stdint.h>
static uint64_t lg__frame_serial;       /* keeps counting if lg_init starts over */

LGDEF void lg_init(void) {
    lg_shutdown();
    lg__c.pixel_scale = 1;
    lg__c.docks[0].kind = LG__D_HOLE;
    lg__c.docks[0].parent = -1;
    lg_style_dark();
#ifndef LOGUIA_NO_DEFAULT_FONT
    lg__default_font(0);
#endif
}
LGDEF void lg_shutdown(void) {
    while (lg__c.nundo > 0) LOGUIA_FREE(lg__c.undo[--lg__c.nundo].text);
    while (lg__c.nredo > 0) LOGUIA_FREE(lg__c.redo[--lg__c.nredo].text);
    LOGUIA_FREE(lg__c.own_pixels); LOGUIA_FREE(lg__c.own_pixels2); LOGUIA_FREE(lg__c.v); LOGUIA_FREE(lg__c.idx);
    LOGUIA_FREE(lg__c.cmds); LOGUIA_FREE(lg__c.cmd_layer);
    lg__ax_free();
    lg__drag_clear();
    memset(&lg__c, 0, sizeof lg__c);
#ifdef LOGUIA_GLFW
    lg__current->glfw_window = NULL;
#endif
}

LGDEF lg_context *lg_context_get(void) { return lg__current; }
LGDEF lg_context *lg_context_set(lg_context *ctx) {
    lg_context *previous = lg__current;
    lg__current = ctx ? ctx : &lg__default_context;
    return previous;
}
LGDEF lg_context *lg_context_create(void) {
    lg_context *ctx = (lg_context *)LOGUIA_MALLOC(sizeof *ctx), *previous;
    if (!ctx) return NULL;
    memset(ctx, 0, sizeof *ctx);
    previous = lg_context_set(ctx);
    lg_init();
    lg_context_set(previous);
#ifndef LOGUIA_NO_DEFAULT_FONT
    if (!ctx->state.font.pixels) { LOGUIA_FREE(ctx); return NULL; }
#endif
    ctx->next = lg__default_context.next;
    lg__default_context.next = ctx;
    return ctx;
}
LGDEF int lg_context_destroy(lg_context *ctx) {
    lg_context **link, *previous;
    if (!ctx || ctx == &lg__default_context || ctx->state.frame_open) return 0;
#ifdef LOGUIA_WINDOW
    if (ctx == lg__native_context) return 0;
#endif
#ifdef LOGUIA_GL
    if (ctx->gl_font) return 0;
#endif
    for (link = &lg__default_context.next; *link && *link != ctx; link = &(*link)->next) ;
    if (!*link) return 0;
    *link = ctx->next;
    previous = lg_context_set(ctx);
    lg_shutdown();
    lg_context_set(previous == ctx ? NULL : previous);
    LOGUIA_FREE(ctx);
    return 1;
}

LGDEF void lg_input_mouse_pos(float x, float y) { lg__c.mx = x; lg__c.my = y; }
LGDEF void lg_input_mouse_button(int button, int down) {
    if (button < 0 || button > 2) return;
    if (down && !lg__c.mdown[button]) lg__c.mpressed[button] = 1;
    if (!down && lg__c.mdown[button]) lg__c.mreleased[button] = 1;
    lg__c.mdown[button] = down != 0;
}
LGDEF void lg_input_scroll(float dx, float dy) { (void)dx; lg__c.wheel += dy; }
LGDEF void lg_input_key(int key, int down) {
    if (key <= 0 || key >= LG_KEY_COUNT) return;
    lg__c.key_down[key] = down != 0;
    if (down && lg__c.key_pressed[key] < 255) lg__c.key_pressed[key]++;
    /* remembered per key press: a quick Ctrl+A can begin and end between two frames */
    if (down && lg__c.key_down[LG_KEY_CTRL]) lg__c.key_ctrl[key] = 1;
    if (down && lg__c.key_down[LG_KEY_SHIFT]) lg__c.key_shift[key] = 1;
}
LGDEF int lg_typed(unsigned int *out, int max) {
    int i, n = lg__c.ntyped < max ? lg__c.ntyped : max;
    for (i = 0; out && i < n; i++) out[i] = lg__c.typed[i];
    return n < 0 ? 0 : n;
}
LGDEF const char *lg_clipboard_text(void) {
    const char *text = lg__c.clip_get ? lg__c.clip_get(lg__c.clip_user) : 0;
    return text ? text : "";
}
LGDEF void lg_input_char(unsigned int cp) {
    if (cp > 0 && cp <= 0x10FFFF && !(cp >= 0xD800 && cp < 0xE000) && lg__c.ntyped < 64) lg__c.typed[lg__c.ntyped++] = cp;
    if (cp < 32 || cp == 127 || (cp >= 0xD800 && cp < 0xE000) || cp > 0x10FFFF) return;   /* not a character to type */
    if (lg__c.nchars < 32) lg__c.chars[lg__c.nchars++] = cp;
}
LGDEF void lg_input_compose(const char *text, int caret) {
    lg__ctx *c = &lg__c;
    int n = text ? (int)strlen(text) : 0;
    if (n > (int)sizeof c->compose - 1) n = (int)sizeof c->compose - 1;
    while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) n--;        /* whole characters only */
    if (n) memcpy(c->compose, text, (size_t)n);
    c->compose[n] = 0;
    c->compose_caret = caret < 0 || caret > n ? n : caret;
}
LGDEF int lg_ime_rect(float *x, float *y, float *w, float *h) {
    lg__ctx *c = &lg__c;
    int on = c->focus && c->ime_frame >= c->frame - 1 && c->ime_frame > 0;
    if (x) *x = on ? c->ime.x : 0;
    if (y) *y = on ? c->ime.y : 0;
    if (w) *w = on ? c->ime.w : 0;
    if (h) *h = on ? c->ime.h : 0;
    return on;
}
LGDEF void lg_set_clipboard(const char *(*get)(void *), void (*set)(void *, const char *), void *user) {
    lg__c.clip_get = get; lg__c.clip_set = set; lg__c.clip_user = user;
}
LGDEF void lg_copy_text(const char *text) { if (lg__c.clip_set && text) lg__c.clip_set(lg__c.clip_user, text); }
LGDEF int lg_wants_mouse(void) { return lg__c.hover_win != 0 || lg__c.active != 0; }
LGDEF int lg_wants_keyboard(void) { return lg__c.focus != 0 || lg__c.nav_show || lg__c.npopups > 0; }
LGDEF int lg_key_down(int key) { return key >= 0 && key < LG_KEY_COUNT && lg__c.key_down[key]; }
LGDEF int lg_key_pressed(int key) { return key > 0 && key < LG_KEY_COUNT && lg__c.key_pressed[key]; }
LGDEF int lg_ctrl_pressed(int key) { return key > 0 && key < LG_KEY_COUNT && lg__c.key_pressed[key] && lg__c.key_ctrl[key]; }
LGDEF void lg_set_keyboard_nav(int on) { lg__c.nav_off = !on; if (!on) lg__c.nav_show = 0; }

static void lg__close_popups(int keep) {
    if (keep < lg__c.npopups) { lg__c.npopups = keep; lg__c.nav_id = lg__c.popup_nav[keep]; }
}

LGDEF void lg_begin_frame(float width, float height, float dt) {
    lg__ctx *c = &lg__c;
    int i;
    LOGUIA_ASSERT(c->font.pixels && "lg_init() or lg_set_font() first");
    c->frame_open = 1;
    lg__frame_serial++;
    c->w = width; c->h = height; c->dt = dt; c->time += dt;
    c->frame++;
    c->again = 0;
    c->mouse_cursor = LG_CURSOR_ARROW;
    lg__ax_begin_frame();
    c->nv = c->ni = c->ncmd = c->nclips = c->nids = 0;
    c->move_x = c->move_y = c->fade = 0;
    c->disabled = c->ndisabled = 0;
    c->next_margin[0] = c->next_margin[1] = c->next_margin[2] = c->next_margin[3] = c->next_min[0] = c->next_min[1] = 0;
    c->place_rect = 0;
    c->over_x = c->over_y = c->over_fade = 0;
    c->noverlays = 0;
    lg__im_frame();
    if (c->font.source && ((lg__tt *)c->font.source)->full) lg__tt_reset((lg__tt *)c->font.source, c->pixel_scale);
    c->box = c->win = c->scroll_box = 0;
    c->layer = 0;
    c->next_w = c->next_h = 0;
    c->has_next_pos = c->has_overlay = 0;
    c->focus_seen = c->focus_keep = 0;
    c->in_bar = c->main_bar = 0;
    lg__dock_frame();
    /* the window under the mouse is the top one that was shown last frame (while dragging too: it is where things are dropped) */
    if (!c->active || c->drag.on) {
        c->hover_win = 0;
        for (i = 0; i < LOGUIA_MAX_BOXES; i++) {
            lg__box *b = &c->boxes[i];
            if (b->id && b->is_window && b->last_frame == c->frame - 1 && lg__in(b->rect, c->mx, c->my) &&
                (!c->hover_win || lg__level(b) > lg__level(c->hover_win))) c->hover_win = b;
        }
        if (!c->active && c->hover_win && c->mpressed[0] && !c->hover_win->is_popup && c->hover_win->z != c->top_z) {
            c->hover_win->z = ++c->top_z;
            if (c->hover_win->dock && lg__dock_root(c->hover_win->dock - 1)) c->docks[lg__dock_root(c->hover_win->dock - 1)].z = c->top_z;     /* its whole group comes up */
        }
    }
    /* popups: forget the ones nobody showed, close on Escape or on a click somewhere else */
    while (c->npopups && c->popup_seen[c->npopups - 1] < c->frame - 1) lg__close_popups(c->npopups - 1);
    if (c->npopups && c->key_pressed[LG_KEY_ESCAPE]) lg__close_popups(c->npopups - 1);
    else if (c->npopups && (c->mpressed[0] || c->mpressed[1] || c->mpressed[2])) {
        int keep = 0;
        for (i = 0; i < c->npopups; i++) if (c->hover_win && c->hover_win->id == c->popups[i]) keep = i + 1;
        if (keep < c->npopups) { c->popup_closed = c->popups[keep]; lg__close_popups(keep); }
    } else if (c->key_pressed[LG_KEY_ESCAPE] && !c->focus) c->nav_show = 0;
    if (c->edit_cmd) {          /* picked in a text field's menu: the field gets the keyboard back and the key */
        c->focus = c->edit_menu;
        c->key_pressed[c->edit_cmd]++;
        if (c->edit_cmd != LG_KEY_DELETE) c->key_ctrl[c->edit_cmd] = 1;
        c->edit_cmd = 0;
    }
    c->pdepth = 0;
    c->table.on = 0;
    c->nlayouts = 0;
    lg__dock_splits();
    /* keyboard navigation: which way to go this frame */
    c->nav_first = c->nav_last = 0;
    c->nav_req = c->nav_take = c->nav_wrap = 0;
    if (!c->focus) c->edit_multi = 0;
    if (!c->nav_off && !c->edit_multi) {
        if (c->key_pressed[LG_KEY_TAB]) c->nav_req = c->key_shift[LG_KEY_TAB] ? -1 : 1;
        else if (!c->focus && c->key_pressed[LG_KEY_DOWN]) c->nav_req = 1;
        else if (!c->focus && c->key_pressed[LG_KEY_UP]) c->nav_req = -1;
        if (c->nav_auto && c->nav_show) c->nav_req = 1;     /* a popup opened: step into it */
    }
    c->nav_auto = 0;
    if (c->nav_req) { c->nav_show = 1; c->nav_arrived = 0; }
}

LGDEF void lg_end_frame(void) {
    lg__ctx *c = &lg__c;
    int i, j;
    LOGUIA_ASSERT(!c->box && "lg_begin without lg_end");
    LOGUIA_ASSERT(!c->nlayouts && "lg_layout_begin without lg_layout_end");
    c->frame_open = 0;
    /* windows draw in their stacking order; inside one window the order stays as it was made */
    for (i = 1; i < c->ncmd; i++) {
        lg_cmd cmd = c->cmds[i];
        int layer = c->cmd_layer[i];
        for (j = i; j > 0 && c->cmd_layer[j - 1] > layer; j--) {
            c->cmds[j] = c->cmds[j - 1];
            c->cmd_layer[j] = c->cmd_layer[j - 1];
        }
        c->cmds[j] = cmd;
        c->cmd_layer[j] = layer;
    }
    c->list.vertices = c->v;  c->list.vertex_count = c->nv;
    c->list.indices = c->idx; c->list.index_count = c->ni;
    c->list.cmds = c->cmds;   c->list.cmd_count = c->ncmd;

    if (c->scroll_box && c->wheel != 0) c->scroll_box->scroll -= c->wheel * lg__line_h() * 3;
    /* a step that found no next widget starts again from the other end */
    if (c->nav_req > 0) c->nav_id = c->nav_first;
    else if (c->nav_req < 0 || c->nav_wrap) c->nav_id = c->nav_last;
    if (c->nav_req || c->nav_wrap) { c->nav_arrived = c->nav_id; c->nav_scroll = 1; }
    c->popup_closed = 0;
    lg__drag_end_frame();
    if (!c->mdown[0]) c->active = 0;
    if ((c->mpressed[0] && !c->focus_keep) || !c->focus_seen) c->focus = 0;
    c->wheel = 0;
    c->pmx = c->mx; c->pmy = c->my;
    c->nchars = 0;
    c->ntyped = 0;
    memset(c->mpressed, 0, sizeof c->mpressed);
    memset(c->mreleased, 0, sizeof c->mreleased);
    memset(c->key_pressed, 0, sizeof c->key_pressed);
    memset(c->key_ctrl, 0, sizeof c->key_ctrl);
    memset(c->key_shift, 0, sizeof c->key_shift);
    lg__ax_end_frame();
}
LGDEF const lg_draw_list *lg_get_draw_list(void) { return &lg__c.list; }
