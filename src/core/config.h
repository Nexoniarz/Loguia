#include <string.h>
#ifndef LOGUIA_NO_STDIO
#include <stdio.h>
#include <stdarg.h>
#endif
#ifndef LOGUIA_MALLOC
#include <stdlib.h>
#define LOGUIA_MALLOC(n) malloc(n)
#define LOGUIA_REALLOC(p, n) realloc(p, n)
#define LOGUIA_FREE(p) free(p)
#endif
#ifndef LOGUIA_ASSERT
#include <assert.h>
#define LOGUIA_ASSERT(x) assert(x)
#endif
#ifndef LOGUIA_MAX_BOXES
#define LOGUIA_MAX_BOXES 64
#endif
#ifndef LOGUIA_STATE_SLOTS
#define LOGUIA_STATE_SLOTS 1024
#endif
#ifndef LOGUIA_ID_STACK
#define LOGUIA_ID_STACK 32
#endif
#ifndef LOGUIA_CLIP_STACK
#define LOGUIA_CLIP_STACK 32
#endif
#ifndef LOGUIA_MAX_POPUPS
#define LOGUIA_MAX_POPUPS 4
#endif
#ifndef LOGUIA_MAX_COLUMNS
#define LOGUIA_MAX_COLUMNS 16
#endif
#ifndef LOGUIA_MAX_LAYOUTS
#define LOGUIA_MAX_LAYOUTS 8
#endif
#ifndef LOGUIA_MAX_DOCKS
#define LOGUIA_MAX_DOCKS 32
#endif
#ifndef LOGUIA_DRAG_TYPES
#define LOGUIA_DRAG_TYPES 8         /* types one drag can offer */
#endif
#ifndef LOGUIA_UNDO_LEVELS
#define LOGUIA_UNDO_LEVELS 64
#endif
#if defined(LOGUIA_WINDOW) && !defined(LOGUIA_SOFTWARE)
#define LOGUIA_SOFTWARE
#endif
