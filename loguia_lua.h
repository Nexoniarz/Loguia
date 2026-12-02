/* loguia_lua.h - Loguia from Lua, in a sandbox: scripts that draw, and that paint Loguia's parts.

   A script gets Loguia's drawing and nothing else: no files, no programs, no network, no other
   scripts, no precompiled code. Each call into it has a budget of steps and the whole script one
   of memory, so a script that loops forever or eats memory is stopped instead of the program.
   That makes it safe to run a script someone else wrote: a theme, say.

   Use it with Lua 5.4. In one C file:
       #define LOGUIA_IMPLEMENTATION
       #include "loguia.h"
       #define LOGUIA_LUA_IMPLEMENTATION
       #include "loguia_lua.h"

       char error[256];
       lua_State *L = lg_lua_open(8 << 20);                 at most 8 MB
       if (!lg_lua_run(L, text, length, "theme.lua", error, sizeof error)) puts(error);
       lg_set_painter(lg_lua_painter, L);                   its `parts` draw Loguia's parts
       ...
       lg_lua_close(L);

   In the script, colours are whole numbers 0xRRGGBBAA, and everything is in the `lg` table:
       lg.rect(x, y, w, h, colour)                    lg.rounded(x, y, w, h, radius, colour)
       lg.outline(x, y, w, h, thickness, colour)       lg.rounded_outline(x, y, w, h, radius, thickness, colour)
       lg.gradient(x, y, w, h, top, bottom)            lg.rounded_gradient(x, y, w, h, radius, top, bottom)
       lg.shadow(x, y, w, h, radius, size, colour)     lg.line(x0, y0, x1, y1, thickness, colour)
       lg.triangle(x0, y0, x1, y1, x2, y2, colour)     lg.circle(cx, cy, radius, colour)
       lg.arc(cx, cy, radius, from, to, thickness, colour)
       lg.text(x, y, text, colour)                     lg.text_width(text)
       lg.push_clip(x, y, w, h)  lg.pop_clip()
       lg.rgba(r, g, b, a)   lg.mix(a, b, amount)   lg.fade(colour, alpha 0-1)
       lg.color(name)   the style's colours, LG_COL_'s names in lower case: "text", "accent", "window", ...
       lg.anim(key, target, seconds)   eases towards target, as lg_anim
       lg.time()   seconds   lg.mouse()   x, y   lg.again()   draw another frame soon

   A painter script sets `parts`: a function for each part it draws itself (the names are
   lg_part's, lower case, without LG_PART_), each given a table with x, y, w, h, hover, open,
   value, held, focused and checked. It returns true when it has drawn the part:
       parts = {}
       function parts.button(p)
           lg.rounded(p.x, p.y, p.w, p.h, p.h / 2, lg.mix(lg.color("button"), lg.color("accent"), p.hover))
           return true
       end

   Under the Apache License 2.0, as Loguia. */
#ifndef LOGUIA_LUA_H
#define LOGUIA_LUA_H

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#ifndef LOGUIA_LUA_STEPS
#define LOGUIA_LUA_STEPS 2000000     /* Lua instructions one call may take, about a few milliseconds */
#endif

/* A sandboxed Lua with Loguia's drawing in it, which may use at most memory_limit bytes. */
LGDEF lua_State *lg_lua_open(size_t memory_limit);
LGDEF void lg_lua_close(lua_State *L);
/* Runs a script's text (never precompiled code). 0, with the reason in error, when it fails. */
LGDEF int lg_lua_run(lua_State *L, const char *text, size_t length, const char *name, char *error, int error_size);
/* Calls the global function name with the table at the top of the stack as its argument (or none
   when the stack is empty from the caller's side: pass with_table 0), within the step budget.
   1 when it ran and gave back true. Errors go to lg_lua_last_error. */
LGDEF int lg_lua_call(lua_State *L, const char *name, int with_table);
LGDEF const char *lg_lua_last_error(lua_State *L);
/* lua_pcall within the step budget: every call into a script should go through it (or the calls
   above), or a script that loops forever hangs the program. 1 when it ran; on an error nothing
   is left on the stack and the reason is in lg_lua_last_error. */
LGDEF int lg_lua_pcall(lua_State *L, int args, int results);
/* A painter for lg_set_painter, with the lua_State as its user pointer. */
LGDEF int lg_lua_painter(void *L, const lg_part_state *part);

#endif /* LOGUIA_LUA_H */

#ifdef LOGUIA_LUA_IMPLEMENTATION
#ifndef LOGUIA_LUA_DONE
#define LOGUIA_LUA_DONE

#include <stdlib.h>
#include <string.h>

typedef struct lg__lua_extra {
    size_t used, limit;
    long steps;                 /* left in this call */
    char error[256];
} lg__lua_extra;

static lg__lua_extra *lg__lua_x(lua_State *L) { return *(lg__lua_extra **)lua_getextraspace(L); }

/* Lua's memory goes through here: it gets nothing more once it has used its limit. */
static void *lg__lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    lg__lua_extra *x = (lg__lua_extra *)ud;
    if (!ptr) osize = 0;
    if (nsize == 0) { free(ptr); x->used -= osize; return NULL; }
    if (nsize > osize && x->used + (nsize - osize) > x->limit) return NULL;
    ptr = realloc(ptr, nsize);
    if (ptr) x->used = x->used - osize + nsize;
    return ptr;
}
/* Called every 1000 steps: stops a call that has taken its budget. */
static void lg__lua_hook(lua_State *L, lua_Debug *ar) {
    lg__lua_extra *x = lg__lua_x(L);
    (void)ar;
    if ((x->steps -= 1000) < 0) luaL_error(L, "took too long");
}

static float lg__lua_f(lua_State *L, int i) { return (float)luaL_checknumber(L, i); }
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
    lg_draw_arc(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4), lg__lua_f(L, 5), lg__lua_f(L, 6), lg__lua_c(L, 7));
    return 0;
}
static int lg__l_text(lua_State *L) { lg_draw_text(lg__lua_f(L, 1), lg__lua_f(L, 2), luaL_checkstring(L, 3), lg__lua_c(L, 4)); return 0; }
static int lg__l_text_width(lua_State *L) { lua_pushnumber(L, lg_text_width(luaL_checkstring(L, 1))); return 1; }
static int lg__l_push_clip(lua_State *L) { lg_push_clip(lg__lua_f(L, 1), lg__lua_f(L, 2), lg__lua_f(L, 3), lg__lua_f(L, 4)); return 0; }
static int lg__l_pop_clip(lua_State *L) { (void)L; lg_pop_clip(); return 0; }
static int lg__l_rgba(lua_State *L) {
    lua_pushinteger(L, lg_rgba((int)luaL_checkinteger(L, 1), (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3),
                               (int)luaL_optinteger(L, 4, 255)));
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

LGDEF lua_State *lg_lua_open(size_t memory_limit) {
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
    lg__lua_extra *x = (lg__lua_extra *)calloc(1, sizeof *x);
    lua_State *L;
    int i;
    if (!x) return NULL;
    x->limit = memory_limit;
    L = lua_newstate(lg__lua_alloc, x);
    if (!L) { free(x); return NULL; }
    *(lg__lua_extra **)lua_getextraspace(L) = x;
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
    luaL_newlib(L, draw);
    lua_setglobal(L, "lg");
    lua_sethook(L, lg__lua_hook, LUA_MASKCOUNT, 1000);
    return L;
}

LGDEF void lg_lua_close(lua_State *L) {
    lg__lua_extra *x;
    if (!L) return;
    x = lg__lua_x(L);
    lua_close(L);
    free(x);
}

static int lg__lua_pcall(lua_State *L, int args, int results) {
    lg__lua_extra *x = lg__lua_x(L);
    x->steps = LOGUIA_LUA_STEPS;
    if (lua_pcall(L, args, results, 0) == LUA_OK) return 1;
    strncpy(x->error, lua_tostring(L, -1) ? lua_tostring(L, -1) : "error", sizeof x->error - 1);
    x->error[sizeof x->error - 1] = 0;
    lua_pop(L, 1);
    return 0;
}

LGDEF int lg_lua_pcall(lua_State *L, int args, int results) { return lg__lua_pcall(L, args, results); }

LGDEF int lg_lua_run(lua_State *L, const char *text, size_t length, const char *name, char *error, int error_size) {
    lg__lua_extra *x = lg__lua_x(L);
    int ok = luaL_loadbufferx(L, text, length, name, "t") == LUA_OK;
    if (!ok) {
        strncpy(x->error, lua_tostring(L, -1) ? lua_tostring(L, -1) : "error", sizeof x->error - 1);
        x->error[sizeof x->error - 1] = 0;
        lua_pop(L, 1);
    } else
        ok = lg__lua_pcall(L, 0, 0);
    if (!ok && error && error_size > 0) {
        strncpy(error, x->error, (size_t)error_size - 1);
        error[error_size - 1] = 0;
    }
    return ok;
}

LGDEF int lg_lua_call(lua_State *L, const char *name, int with_table) {
    int result;
    lua_getglobal(L, name);
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1 + (with_table != 0)); return 0; }
    if (with_table) lua_insert(L, -2);
    if (!lg__lua_pcall(L, with_table ? 1 : 0, 1)) return 0;
    result = lua_toboolean(L, -1);
    lua_pop(L, 1);
    return result;
}

LGDEF const char *lg_lua_last_error(lua_State *L) { return lg__lua_x(L)->error; }

LGDEF int lg_lua_painter(void *user, const lg_part_state *p) {
    static const char *const names[LG_PART_COUNT] = {"button", "checkbox", "slider", "slider_knob", "progress",
                                                     "progress_fill", "combo", "field", "popup", "tooltip"};
    lua_State *L = (lua_State *)user;
    int drawn, top;
    if (!L || p->part < 0 || p->part >= LG_PART_COUNT) return 0;
    top = lua_gettop(L);
    if (lua_getglobal(L, "parts") != LUA_TTABLE || lua_getfield(L, -1, names[p->part]) != LUA_TFUNCTION) {
        lua_settop(L, top);
        return 0;
    }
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
    drawn = lg__lua_pcall(L, 1, 1) && lua_toboolean(L, -1);
    lua_settop(L, top);
    return drawn;
}

#endif /* LOGUIA_LUA_DONE */
#endif /* LOGUIA_LUA_IMPLEMENTATION */
