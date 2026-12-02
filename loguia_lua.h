/* Compatibility for the original Lua header. New code can define LOGUIA_LUA
   alongside LOGUIA_IMPLEMENTATION and include loguia.h directly. */
#ifndef LOGUIA_LUA_H
#define LOGUIA_LUA_H

#ifdef __cplusplus
extern "C" {
#endif
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#ifdef __cplusplus
}
#endif

#endif /* LOGUIA_LUA_H */

#include "loguia.h"
