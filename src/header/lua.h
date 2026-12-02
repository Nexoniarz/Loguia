/* LOGUIA_LUA: compile with Lua 5.4's headers and link its library. */
#include <stddef.h>
struct lua_State;

#ifdef __cplusplus
extern "C" {
#endif

/* A Lua state with drawing and an allocation limit in bytes. Use open_app to
   also provide windows, layout, widgets and input. Close with lg_lua_close. */
LGDEF struct lua_State *lg_lua_open(size_t memory_limit);
LGDEF struct lua_State *lg_lua_open_app(size_t memory_limit);
LGDEF void lg_lua_close(struct lua_State *L);

/* Loads and runs a text chunk. Returns 0 and writes error on failure. */
LGDEF int lg_lua_run(struct lua_State *L, const char *text, size_t length, const char *name, char *error, int error_size);
/* Calls the app's global frame() between lg_begin_frame and lg_end_frame.
   The host owns the native window and render loop. Returns 1 on success. */
LGDEF int lg_lua_frame(struct lua_State *L);
/* Calls a named global. Takes the argument table from the stack when
   with_table is set. Returns the truth value of the result, or 0 on error. */
LGDEF int lg_lua_call(struct lua_State *L, const char *name, int with_table);
/* Like lua_pcall with a step budget. Returns 1 on success. On failure it
   consumes the function and arguments and saves the error here. */
LGDEF int lg_lua_pcall(struct lua_State *L, int args, int results);
LGDEF const char *lg_lua_last_error(struct lua_State *L);

/* A painter for lg_set_painter. Pass the Lua state as the user pointer. */
LGDEF int lg_lua_painter(void *L, const lg_part_state *part);

#ifdef __cplusplus
}
#endif
