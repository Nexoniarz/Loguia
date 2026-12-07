/* LOGUIA_LUA: sandboxed painters and immediate-mode Lua applications. */
#ifdef __cplusplus
extern "C" {
#endif
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#ifdef __cplusplus
}
#endif
#include <limits.h>

#ifndef LOGUIA_LUA_STEPS
#define LOGUIA_LUA_STEPS 2000000
#endif

#include <stdlib.h>
#include <string.h>

typedef struct lg__lua_extra {
    size_t used, limit;
    long steps;                 /* left in this call */
    int running, app, in_frame, clip_floor;
    char error[256];
} lg__lua_extra;

static lg__lua_extra *lg__lua_x(lua_State *L) { return *(lg__lua_extra **)lua_getextraspace(L); }

/* Lua's memory goes through here: it gets nothing more once it has used its limit. */
static void *lg__lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    lg__lua_extra *x = (lg__lua_extra *)ud;
    if (!ptr) osize = 0;
    if (nsize == 0) { free(ptr); x->used -= osize; return NULL; }
    if (nsize > osize && nsize - osize > x->limit - x->used) return NULL;
    ptr = realloc(ptr, nsize);
    if (ptr) x->used = x->used - osize + nsize;
    return ptr;
}
/* Called every 1000 steps: stops a call that has taken its budget. */
static void lg__lua_hook(lua_State *L, lua_Debug *ar) {
    lg__lua_extra *x = lg__lua_x(L);
    (void)ar;
    if (x->steps <= 1000) {
        x->steps = 0;
        luaL_error(L, "took too long");
    }
    x->steps -= 1000;
}

/* Bound the coordinates that the core may convert to pixel integers. */
static float lg__lua_f(lua_State *L, int i) {
    lua_Number n = luaL_checknumber(L, i);
    luaL_argcheck(L, n >= -1000000 && n <= 1000000, i, "number out of range");
    return (float)n;
}
static int lg__lua_i(lua_State *L, int i, int fallback) {
    lua_Integer n = luaL_optinteger(L, i, fallback);
    luaL_argcheck(L, n >= INT_MIN && n <= INT_MAX, i, "integer out of range");
    return (int)n;
}
static unsigned int lg__lua_c(lua_State *L, int i) { return (unsigned int)(luaL_checkinteger(L, i) & 0xFFFFFFFF); }

static int lg__l_rect(lua_State *L) { lg_draw_rect(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_c(L, 5)); return 0; }
static int lg__l_rounded(lua_State *L) {
    lg_draw_rounded(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_c(L, 6));
    return 0;
}
static int lg__l_outline(lua_State *L) {
    lg_draw_outline(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_c(L, 6));
    return 0;
}
static int lg__l_rounded_outline(lua_State *L) {
    lg_draw_rounded_outline(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_f(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_gradient(lua_State *L) {
    lg_draw_gradient(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_c(L, 5), lg__lua_c(L, 6));
    return 0;
}
static int lg__l_rounded_gradient(lua_State *L) {
    lg_draw_rounded_gradient(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_c(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_shadow(lua_State *L) {
    lg_draw_shadow(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_f(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_line(lua_State *L) {
    lg_draw_line(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_c(L, 6));
    return 0;
}
static int lg__l_triangle(lua_State *L) {
    lg_draw_triangle(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_f(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_circle(lua_State *L) { lg_draw_circle(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_c(L, 4)); return 0; }
static int lg__l_arc(lua_State *L) {
    float from = lg__lua_f(L, 4), to = lg__lua_f(L, 5);
    /* A sweep of a full turn already draws a closed ring. */
    to = lg__clamp(to, from - 360, from + 360);
    lg_draw_arc(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), from, to, lg__lua_f(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_text(lua_State *L) { lg_draw_text(lg__lua_f(L, 1), lg__lua_f(L, 2), luaL_checkstring(L, 3), lg__lua_c(L, 4)); return 0; }
static int lg__l_text_width(lua_State *L) { lua_pushnumber(L, lg_text_width(luaL_checkstring(L, 1))); return 1; }
static int lg__l_push_clip(lua_State *L) {
    if (lg__c.nclips >= LOGUIA_CLIP_STACK - 1) return luaL_error(L, "too many nested clips");
    lg_push_clip(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4));
    return 0;
}
static int lg__l_pop_clip(lua_State *L) {
    if (lg__c.nclips > lg__lua_x(L)->clip_floor) lg_pop_clip();
    return 0;
}
static int lg__l_rgba(lua_State *L) {
    lua_pushinteger(L, lg_rgba(lg__lua_i(L, 1, 0), lg__lua_i(L, 2, 0), lg__lua_i(L, 3, 0), lg__lua_i(L, 4, 255)));
    return 1;
}
static int lg__l_mix(lua_State *L) { lua_pushinteger(L, lg_mix(lg__lua_c(L, 1), lg__lua_c(L, 2), lg__lua_f(L, 3))); return 1; }
static int lg__l_fade(lua_State *L) {
    unsigned int c = lg__lua_c(L, 1);
    float a = lg__lua_f(L, 2) * (float)(c & 255);
    lua_pushinteger(L, (c & 0xFFFFFF00u) | (unsigned int)(a < 0 ? 0 : a > 255 ? 255 : a + 0.5f));
    return 1;
}
static const char *const lg__lua_colors[] = {
    "text", "text_dim", "window", "title", "title_active", "border", "panel", "button", "button_hover",
    "button_active", "frame", "frame_hover", "accent", "selected", "hover", "separator", "scrollbar",
    "scroll_thumb", "scroll_thumb_hover", "text_select", "shadow", "title_text", "selected_text", NULL};   /* in LG_COL_ order */
static int lg__l_color(lua_State *L) {
    int i = luaL_checkoption(L, 1, NULL, lg__lua_colors);
    lua_pushinteger(L, lg_get_style()->colors[i]);
    return 1;
}
static int lg__l_anim(lua_State *L) {
    lua_pushnumber(L, lg_anim(luaL_checkstring(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3)));
    return 1;
}
static int lg__l_time(lua_State *L) { lua_pushnumber(L, lg_time()); return 1; }
static int lg__l_mouse(lua_State *L) {
    float x, y;
    lg_mouse(&x, &y);
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    return 2;
}
static int lg__l_again(lua_State *L) { (void)L; lg_request_frame(); return 0; }

static void lg__lua_ui(lua_State *L, int need_box) {
    if (!lg__lua_x(L)->in_frame) luaL_error(L, "UI functions need a Lua app frame");
    if (need_box && !lg__c.box) luaL_error(L, "this widget needs a window");
    if (lg__c.nclips > LOGUIA_CLIP_STACK - 4 || lg__c.nids > LOGUIA_ID_STACK - 3)
        luaL_error(L, "too many nested UI scopes");
}

/* A repeated or full box would trip a core assertion. Check before opening it. */
static void lg__lua_box(lua_State *L, unsigned int id) {
    const lg__box *b = lg__box_slot(id);
    if (!b) luaL_error(L, "too many windows and panels");
    if (b && b->id == id && b->last_frame == lg__c.frame && (b->placed || b->parent || b->is_popup))
        luaL_error(L, "window or panel already drawn this frame");
}

/* End the core scope even when its Lua body fails. Leave the error on the
   stack for lua_error so callers can catch it after the scope is closed. */
static int lg__lua_body(lua_State *L) {
    lg__lua_extra *x = lg__lua_x(L);
    int previous_floor = x->clip_floor, status;
    x->clip_floor = lg__c.nclips;
    status = lua_pcall(L, 0, 0, 0);
    lg__c.nclips = x->clip_floor;
    x->clip_floor = previous_floor;
    return status;
}

static int lg__lua_window_flags(lua_State *L, int arg) {
    return lg__lua_i(L, arg, 0) & LG__WINDOW_USER_FLAGS;
}

static int lg__l_window(lua_State *L) {
    const char *title = luaL_checkstring(L, 1);
    float x = lg__lua_f(L, 2), y = lg__lua_f(L, 3), w = lg__lua_f(L, 4), h = lg__lua_f(L, 5);
    int flags = lg__lua_window_flags(L, 6), visible, status = LUA_OK;
    luaL_checktype(L, 7, LUA_TFUNCTION);
    lg__lua_ui(L, 0);
    if (lg__c.box || lg__c.nclips || lg__c.nids) return luaL_error(L, "windows need the top level of the frame");
    lg__lua_box(L, lg__id(title));
    lua_pushvalue(L, 7);
    visible = lg_begin(title, x, y, w, h, flags);
    if (visible) status = lg__lua_body(L);
    lg_end();
    if (status != LUA_OK) return lua_error(L);
    lua_pushboolean(L, visible);
    return 1;
}

static int lg__l_panel(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    float w = lg__lua_f(L, 2), h = lg__lua_f(L, 3);
    int flags = lg__lua_window_flags(L, 4), status;
    luaL_checktype(L, 5, LUA_TFUNCTION);
    lg__lua_ui(L, 1);
    lg__lua_box(L, lg__id(name));
    lua_pushvalue(L, 5);
    lg_begin_panel(name, w, h, flags);
    status = lg__lua_body(L);
    lg_end_panel();
    if (status != LUA_OK) return lua_error(L);
    return 0;
}

static int lg__l_open_popup(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    lg__lua_ui(L, 1);
    lg_open_popup(name);
    return 0;
}

static int lg__l_popup(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    unsigned int id;
    int status;
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lg__lua_ui(L, 1);
    id = lg__id(name);
    if (!lg__popup_is_open(id)) return 0;
    lg__lua_box(L, id);
    lua_pushvalue(L, 2);
    if (!lg_begin_popup(name)) return 0;
    status = lg__lua_body(L);
    lg_end_popup();
    if (status != LUA_OK) return lua_error(L);
    return 0;
}

static int lg__l_with_id(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    int status;
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lg__lua_ui(L, 1);
    lua_pushvalue(L, 2);
    lg_push_id_str(id);
    status = lg__lua_body(L);
    lg_pop_id();
    if (status != LUA_OK) return lua_error(L);
    return 0;
}

static int lg__l_tree(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    int flags = lg__lua_i(L, 2, 0), status;
    luaL_checktype(L, 3, LUA_TFUNCTION);
    lg__lua_ui(L, 1);
    lua_pushvalue(L, 3);
    if (!lg_tree_begin(label, flags)) return 0;
    status = lg__lua_body(L);
    lg_tree_end();
    if (status != LUA_OK) return lua_error(L);
    return 0;
}

static int lg__l_label(lua_State *L) { lg__lua_ui(L, 1); lg_text(luaL_checkstring(L, 1)); return 0; }
static int lg__l_label_wrapped(lua_State *L) { lg__lua_ui(L, 1); lg_text_wrapped(luaL_checkstring(L, 1)); return 0; }
static int lg__l_separator(lua_State *L) { lg__lua_ui(L, 1); lg_separator(); return 0; }
static int lg__l_same_line(lua_State *L) { lg__lua_ui(L, 1); lg_same_line(); return 0; }
static int lg__l_width(lua_State *L) { lg__lua_ui(L, 1); lg_set_next_width(lg__lua_f(L, 1)); return 0; }
static int lg__l_height(lua_State *L) { lg__lua_ui(L, 1); lg_set_next_height(lg__lua_f(L, 1)); return 0; }
static int lg__l_spacing(lua_State *L) { lg__lua_ui(L, 1); lg_spacing(lg__lua_f(L, 1)); return 0; }
static int lg__l_focus_next(lua_State *L) { lg__lua_ui(L, 1); lg_set_keyboard_focus_here(); return 0; }
static int lg__l_button(lua_State *L) {
    lg__lua_ui(L, 1);
    lua_pushboolean(L, lg_button(luaL_checkstring(L, 1)));
    return 1;
}
static int lg__l_checkbox(lua_State *L) {
    int value = lua_toboolean(L, 2), changed;
    lg__lua_ui(L, 1);
    changed = lg_checkbox(luaL_checkstring(L, 1), &value);
    lua_pushboolean(L, value);
    lua_pushboolean(L, changed);
    return 2;
}
static int lg__l_slider(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    float value = lg__lua_f(L, 2), lo = lg__lua_f(L, 3), hi = lg__lua_f(L, 4);
    int changed;
    lg__lua_ui(L, 1);
    changed = lg_slider(label, &value, lo, hi);
    lua_pushnumber(L, value);
    lua_pushboolean(L, changed);
    return 2;
}
static int lg__l_input_text(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    size_t size;
    const char *text = luaL_checklstring(L, 2, &size);
    int capacity = lg__lua_i(L, 3, 4096), event;
    const char *hint = luaL_optstring(L, 4, NULL);
    char *buf;
    lg__lua_ui(L, 1);
    luaL_argcheck(L, capacity > 0 && (size_t)capacity > size, 3, "capacity must include the text and its terminator");
    luaL_argcheck(L, !memchr(text, 0, size), 2, "text contains a zero byte");
    buf = (char *)lua_newuserdatauv(L, (size_t)capacity, 0);
    memcpy(buf, text, size + 1);
    event = lg_input_text_hint(label, hint, buf, capacity);
    if (event & LG_INPUT_CHANGED) lua_pushstring(L, buf);
    else lua_pushvalue(L, 2);
    lua_pushboolean(L, event & LG_INPUT_CHANGED);
    lua_pushboolean(L, event & LG_INPUT_ENTER);
    return 3;
}
static int lg__l_selectable(lua_State *L) {
    lg__lua_ui(L, 1);
    lua_pushboolean(L, lg_selectable(luaL_checkstring(L, 1), lua_toboolean(L, 2)));
    return 1;
}
static int lg__l_progress(lua_State *L) {
    lg__lua_ui(L, 1);
    lg_progress(lg__lua_f(L, 1), luaL_optstring(L, 2, NULL));
    return 0;
}
static int lg__l_tooltip(lua_State *L) { lg__lua_ui(L, 1); lg_tooltip(luaL_checkstring(L, 1)); return 0; }
static int lg__l_item_hovered(lua_State *L) { lg__lua_ui(L, 1); lua_pushboolean(L, lg_item_hovered()); return 1; }
static int lg__l_item_focused(lua_State *L) { lg__lua_ui(L, 1); lua_pushboolean(L, lg_item_focused()); return 1; }
static int lg__l_item_rect(lua_State *L) {
    float x, y, w, h;
    lg__lua_ui(L, 1);
    lg_item_rect(&x, &y, &w, &h);
    lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, w); lua_pushnumber(L, h);
    return 4;
}
static int lg__l_mouse_pressed(lua_State *L) { lua_pushboolean(L, lg_mouse_pressed(lg__lua_i(L, 1, 0))); return 1; }
static int lg__l_mouse_released(lua_State *L) { lua_pushboolean(L, lg_mouse_released(lg__lua_i(L, 1, 0))); return 1; }
static int lg__l_mouse_down(lua_State *L) { lua_pushboolean(L, lg_mouse_down(lg__lua_i(L, 1, 0))); return 1; }
static int lg__l_mouse_wheel(lua_State *L) { lua_pushnumber(L, lg_mouse_wheel()); return 1; }
static int lg__lua_key(lua_State *L) {
    static const char *const keys[] = {
        "none", "left", "right", "up", "down", "home", "end", "backspace", "delete",
        "enter", "tab", "escape", "ctrl", "shift", "a", "c", "v", "x", "space", "page_up",
        "page_down", "z", "y", NULL
    };
    return luaL_checkoption(L, 1, NULL, keys);
}
static int lg__l_key_pressed(lua_State *L) { lua_pushboolean(L, lg__c.key_pressed[lg__lua_key(L)]); return 1; }
static int lg__l_key_down(lua_State *L) { lua_pushboolean(L, lg_key_down(lg__lua_key(L))); return 1; }

static const luaL_Reg lg__lua_app_functions[] = {
    {"window", lg__l_window}, {"panel", lg__l_panel}, {"open_popup", lg__l_open_popup},
    {"popup", lg__l_popup}, {"with_id", lg__l_with_id}, {"tree", lg__l_tree},
    {"label", lg__l_label}, {"label_wrapped", lg__l_label_wrapped}, {"separator", lg__l_separator},
    {"same_line", lg__l_same_line}, {"next_width", lg__l_width}, {"next_height", lg__l_height},
    {"spacing", lg__l_spacing}, {"focus_next", lg__l_focus_next},
    {"button", lg__l_button}, {"checkbox", lg__l_checkbox}, {"slider", lg__l_slider},
    {"input_text", lg__l_input_text}, {"selectable", lg__l_selectable}, {"progress", lg__l_progress},
    {"tooltip", lg__l_tooltip}, {"item_hovered", lg__l_item_hovered}, {"item_focused", lg__l_item_focused},
    {"item_rect", lg__l_item_rect}, {"mouse_pressed", lg__l_mouse_pressed}, {"mouse_released", lg__l_mouse_released},
    {"mouse_down", lg__l_mouse_down}, {"mouse_wheel", lg__l_mouse_wheel},
    {"key_pressed", lg__l_key_pressed}, {"key_down", lg__l_key_down}, {NULL, NULL}
};

/* load, but only for text, and only into the sandbox: no precompiled code, which could break out */
static int lg__l_load(lua_State *L) {
    size_t n;
    const char *s = luaL_checklstring(L, 1, &n);
    const char *name = luaL_optstring(L, 2, "=(load)");
    if (luaL_loadbufferx(L, s, n, name, "t") != LUA_OK) { lua_pushnil(L); lua_insert(L, -2); return 2; }
    lua_pushglobaltable(L);
    lua_setupvalue(L, -2, 1);
    return 1;
}

/* A protected call inside a script may handle normal errors, but cannot
   reset or swallow the instruction budget of the host call. */
static int lg__l_protected(lua_State *L) {
    int nargs = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, nargs, LUA_MULTRET);
    if (lg__lua_x(L)->steps == 0) return luaL_error(L, "took too long");
    return lua_gettop(L);
}

static void lg__lua_protect_global(lua_State *L, const char *name) {
    lua_getglobal(L, name);
    lua_pushcclosure(L, lg__l_protected, 1);
    lua_setglobal(L, name);
}

/* Lua runs no hooks while a hook's own error is being handled, so an xpcall message
   handler could loop for ever there. Once the budget is gone it is not called. */
static int lg__l_handler(lua_State *L) {
    if (lg__lua_x(L)->steps == 0) return 1;     /* the error, unchanged */
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, 1);
    return 1;
}
static int lg__l_xpcall(lua_State *L) {
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushvalue(L, 2);
    lua_pushcclosure(L, lg__l_handler, 1);
    lua_replace(L, 2);
    return lg__l_protected(L);
}

static int lg__lua_setup(lua_State *L) {
    static const luaL_Reg draw[] = {
        {"rect", lg__l_rect}, {"rounded", lg__l_rounded}, {"outline", lg__l_outline},
        {"rounded_outline", lg__l_rounded_outline}, {"gradient", lg__l_gradient},
        {"rounded_gradient", lg__l_rounded_gradient}, {"shadow", lg__l_shadow}, {"line", lg__l_line},
        {"triangle", lg__l_triangle}, {"circle", lg__l_circle}, {"arc", lg__l_arc}, {"text", lg__l_text},
        {"text_width", lg__l_text_width}, {"push_clip", lg__l_push_clip}, {"pop_clip", lg__l_pop_clip},
        {"rgba", lg__l_rgba}, {"mix", lg__l_mix}, {"fade", lg__l_fade}, {"color", lg__l_color},
        {"anim", lg__l_anim}, {"time", lg__l_time}, {"mouse", lg__l_mouse}, {"again", lg__l_again}, {NULL, NULL}};
    /* what a sandboxed script may not have: files, programs, other scripts, the garbage collector's
       switches, and ways round the sandbox (raw access to hidden tables, precompiled code) */
    static const char *const banned[] = {"dofile", "loadfile", "require", "collectgarbage", "rawequal", "rawget",
                                         "rawset", "rawlen", "getmetatable", "setmetatable", NULL};
    int i;
    luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
    luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_pop(L, 5);
    for (i = 0; banned[i]; i++) { lua_pushnil(L); lua_setglobal(L, banned[i]); }
    lua_pushcfunction(L, lg__l_load);
    lua_setglobal(L, "load");
    lua_getglobal(L, "string");          /* string.dump writes precompiled code: not needed */
    lua_pushnil(L);
    lua_setfield(L, -2, "dump");
    lua_pop(L, 1);
    lg__lua_protect_global(L, "pcall");
    lua_getglobal(L, "xpcall");
    lua_pushcclosure(L, lg__l_xpcall, 1);
    lua_setglobal(L, "xpcall");
    luaL_newlib(L, draw);
    if (lg__lua_x(L)->app) {
        luaL_setfuncs(L, lg__lua_app_functions, 0);
        lua_pushinteger(L, LG_WINDOW_FILL); lua_setfield(L, -2, "WINDOW_FILL");
        lua_pushinteger(L, LG_WINDOW_NO_TITLE); lua_setfield(L, -2, "WINDOW_NO_TITLE");
        lua_pushinteger(L, LG_WINDOW_NO_MOVE); lua_setfield(L, -2, "WINDOW_NO_MOVE");
        lua_pushinteger(L, LG_WINDOW_NO_RESIZE); lua_setfield(L, -2, "WINDOW_NO_RESIZE");
        lua_pushinteger(L, LG_WINDOW_NO_SCROLL); lua_setfield(L, -2, "WINDOW_NO_SCROLL");
        lua_pushinteger(L, LG_WINDOW_NO_BACKGROUND); lua_setfield(L, -2, "WINDOW_NO_BACKGROUND");
        lua_pushinteger(L, LG_WINDOW_DOCK); lua_setfield(L, -2, "WINDOW_DOCK");
        lua_pushinteger(L, LG_TREE_LEAF); lua_setfield(L, -2, "TREE_LEAF");
        lua_pushinteger(L, LG_TREE_SELECTED); lua_setfield(L, -2, "TREE_SELECTED");
        lua_pushinteger(L, LG_TREE_DEFAULT_OPEN); lua_setfield(L, -2, "TREE_DEFAULT_OPEN");
        lua_pushinteger(L, LG_TREE_OPEN_ON_ARROW); lua_setfield(L, -2, "TREE_OPEN_ON_ARROW");
    }
    lua_setglobal(L, "lg");
    return 0;
}

static lua_State *lg__lua_open(size_t memory_limit, int app) {
    lg__lua_extra *x = (lg__lua_extra *)calloc(1, sizeof *x);
    lua_State *L;
    if (!x) return NULL;
    x->limit = memory_limit;
    x->app = app;
    L = lua_newstate(lg__lua_alloc, x);
    if (!L) { free(x); return NULL; }
    *(lg__lua_extra **)lua_getextraspace(L) = x;
    lua_pushcfunction(L, lg__lua_setup);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        lg_lua_close(L);
        return NULL;
    }
    lua_sethook(L, lg__lua_hook, LUA_MASKCOUNT, 1000);
    return L;
}

LGDEF lua_State *lg_lua_open(size_t memory_limit) { return lg__lua_open(memory_limit, 0); }
LGDEF lua_State *lg_lua_open_app(size_t memory_limit) { return lg__lua_open(memory_limit, 1); }

LGDEF void lg_lua_close(lua_State *L) {
    lg__lua_extra *x;
    lg_context *ctx;
    if (!L) return;
    for (ctx = &lg__default_context; ctx; ctx = ctx->next) {
        if (ctx->state.painter == lg_lua_painter && ctx->state.painter_user == L) {
            ctx->state.painter = NULL;
            ctx->state.painter_user = NULL;
        }
    }
    x = lg__lua_x(L);
    lua_close(L);
    free(x);
}

static void lg__lua_error(lua_State *L) {
    lg__lua_extra *x = lg__lua_x(L);
    const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "error";
    strncpy(x->error, message, sizeof x->error - 1);
    x->error[sizeof x->error - 1] = 0;
    lua_pop(L, 1);
}

LGDEF int lg_lua_pcall(lua_State *L, int args, int results) {
    lg__lua_extra *x = lg__lua_x(L);
    int floor = x->clip_floor, top = lua_gettop(L) - args - 1, status;
    if (!x->running++) x->steps = LOGUIA_LUA_STEPS;
    x->clip_floor = lg__c.nclips;
    status = lua_pcall(L, args, results, 0);
    lg__c.nclips = x->clip_floor;
    x->clip_floor = floor;
    x->running--;
    if (status != LUA_OK) lg__lua_error(L);
    if (x->steps == 0) {
        lua_settop(L, top);
        strcpy(x->error, "took too long");
        return 0;
    }
    return status == LUA_OK;
}

LGDEF int lg_lua_run(lua_State *L, const char *text, size_t length, const char *name, char *error, int error_size) {
    lg__lua_extra *x = lg__lua_x(L);
    int ok = luaL_loadbufferx(L, text, length, name, "t") == LUA_OK;
    if (!ok) lg__lua_error(L);
    else ok = lg_lua_pcall(L, 0, 0);
    if (!ok && error && error_size > 0) {
        strncpy(error, x->error, (size_t)error_size - 1);
        error[error_size - 1] = 0;
    }
    return ok;
}

static int lg__lua_global(lua_State *L, const char *name) {
    lua_pushglobaltable(L);
    lua_pushstring(L, name);
    lua_rawget(L, -2);
    lua_remove(L, -2);
    return lua_type(L, -1);
}

static int lg__lua_call_global(lua_State *L) {
    const char *name = (const char *)lua_touserdata(L, 1);
    int nargs = lua_gettop(L) - 1;
    if (lg__lua_global(L, name) != LUA_TFUNCTION) return 0;
    lua_insert(L, 2);
    lua_call(L, nargs, 1);
    return 1;
}

LGDEF int lg_lua_call(lua_State *L, const char *name, int with_table) {
    int result, args = with_table ? 2 : 1;
    lua_pushcfunction(L, lg__lua_call_global);
    lua_pushlightuserdata(L, (void *)name);
    if (with_table) lua_rotate(L, -3, -1);
    if (!lg_lua_pcall(L, args, 1)) return 0;
    result = lua_toboolean(L, -1);
    lua_pop(L, 1);
    return result;
}

LGDEF const char *lg_lua_last_error(lua_State *L) { return lg__lua_x(L)->error; }

static int lg__lua_app_frame(lua_State *L) {
    if (lg__lua_global(L, "frame") != LUA_TFUNCTION) return luaL_error(L, "expected a global frame function");
    lua_pushnumber(L, lg__c.w);
    lua_pushnumber(L, lg__c.h);
    lua_pushnumber(L, lg__c.dt);
    lua_call(L, 3, 0);
    return 0;
}

LGDEF int lg_lua_frame(lua_State *L) {
    lg__lua_extra *x = lg__lua_x(L);
    int ok;
    if (!x->app || x->running || !lg__c.frame_open || lg__c.box) {
        strcpy(x->error, "an app state and an open Loguia frame are required");
        return 0;
    }
    x->in_frame = 1;
    lua_pushcfunction(L, lg__lua_app_frame);
    ok = lg_lua_pcall(L, 0, 0);
    x->in_frame = 0;
    return ok;
}

static int lg__lua_part(lua_State *L) {
    static const char *const names[LG_PART_COUNT] = {"button", "checkbox", "slider", "slider_knob", "progress",
                                                     "progress_fill", "combo", "field", "popup", "tooltip"};
    const lg_part_state *p = (const lg_part_state *)lua_touserdata(L, 1);
    if (lg__lua_global(L, "parts") != LUA_TTABLE) return 0;
    lua_pushstring(L, names[p->part]);
    if (lua_rawget(L, -2) != LUA_TFUNCTION) return 0;
    lua_createtable(L, 0, 10);
    lua_pushnumber(L, p->x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, p->y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, p->w); lua_setfield(L, -2, "w");
    lua_pushnumber(L, p->h); lua_setfield(L, -2, "h");
    lua_pushnumber(L, p->hover); lua_setfield(L, -2, "hover");
    lua_pushnumber(L, p->open); lua_setfield(L, -2, "open");
    lua_pushnumber(L, p->value); lua_setfield(L, -2, "value");
    lua_pushboolean(L, p->held); lua_setfield(L, -2, "held");
    lua_pushboolean(L, p->focused); lua_setfield(L, -2, "focused");
    lua_pushboolean(L, p->checked); lua_setfield(L, -2, "checked");
    lua_call(L, 1, 1);
    return 1;
}

LGDEF int lg_lua_painter(void *user, const lg_part_state *p) {
    lua_State *L = (lua_State *)user;
    lg__lua_extra *x;
    int drawn, in_frame, top;
    if (!L || !p || p->part < 0 || p->part >= LG_PART_COUNT || !lua_checkstack(L, 2)) return 0;
    x = lg__lua_x(L);
    top = lua_gettop(L);
    in_frame = x->in_frame;
    x->in_frame = 0;
    lua_pushcfunction(L, lg__lua_part);
    lua_pushlightuserdata(L, (void *)p);
    drawn = lg_lua_pcall(L, 1, 1) && lua_toboolean(L, -1);
    x->in_frame = in_frame;
    lua_settop(L, top);
    return drawn;
}
