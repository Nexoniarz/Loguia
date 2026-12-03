/* Loguia - a tiny immediate-mode GUI in one C file.

   Copyright 2026 Nexoniarz
   SPDX-License-Identifier: Apache-2.0
   Licensed under the Apache License, Version 2.0. You may obtain a copy of the License at
   http://www.apache.org/licenses/LICENSE-2.0 (it is also in the LICENSE file next to this one).
   The software is distributed "AS IS", WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND.
   (The built-in font is JetBrains Mono, under the SIL Open Font License 1.1.)

   USING IT
       In every file that calls Loguia:        #include "loguia.h"
       In exactly ONE .c file, before that:    #define LOGUIA_IMPLEMENTATION

   The core knows nothing about your system. You tell it what the mouse and keyboard did,
   you describe the interface every frame, and it gives back a list of triangles to draw:

       lg_init();
       for each frame:
           lg_input_mouse_pos(x, y);  lg_input_mouse_button(0, down);  ...
           lg_begin_frame(width, height, seconds_since_last_frame);
           if (lg_begin("Hello", 20, 20, 300, 200, 0)) {
               lg_text("Some text");
               if (lg_button("Press me")) { ... }
           }
           lg_end();
           lg_end_frame();
           draw lg_get_draw_list() with whatever you like

   OPTIONAL MODULES (define next to LOGUIA_IMPLEMENTATION)
       LOGUIA_GL        lg_gl_*     draws with OpenGL 1.1 (any compatibility / legacy context)
       LOGUIA_GL3       lg_gl3_*    draws with OpenGL 3.3 core or OpenGL ES 3.0
       LOGUIA_VULKAN    lg_vk_*     draws into an application-owned Vulkan pass
       LOGUIA_METAL     lg_metal_*  draws into an application-owned Metal encoder
       LOGUIA_D3D11     lg_d3d11_*  draws into an application-owned Direct3D 11 target
       LOGUIA_D3D12     lg_d3d12_*  records drawing into an application-owned Direct3D 12 command list
       LOGUIA_GLFW      lg_glfw_*   input and timing from a GLFW window
                                    (Linux and BSD on X11 or Wayland, macOS, Windows)
       LOGUIA_SOFTWARE  lg_soft_*   draws into a plain RGBA pixel buffer, no GPU needed
       LOGUIA_WINDOW    lg_window_* a native window with no library at all: Win32 on Windows,
                                    Cocoa on macOS, X11 on Linux and BSD. Draws with LOGUIA_SOFTWARE.
       LOGUIA_WAYLAND   with LOGUIA_WINDOW on Linux and BSD: talk to Wayland directly, and use
                                    X11 only where that is not possible (LOGUIA_NO_X11 leaves X11 out)
       LOGUIA_ATSPI     lg_atspi_*  screen readers on Linux and BSD (AT-SPI, what Orca uses). On by
                                    itself with LOGUIA_WINDOW there; LOGUIA_NO_ATSPI leaves it out
       LOGUIA_LUA       lg_lua_*    Lua 5.4 scripts for painters and applications
       LOGUIA_RETAINED  lg_retained_* and lg_node_* keep a widget tree between frames
       LOGUIA_SHAPING   HarfBuzz and FriBidi for shaped labels and drawing

   ACCESSIBILITY
       Every frame Loguia also builds a description of the interface: what each widget is (a
       button, a check box, a text field ...), its name, value, state and place on the screen.
       lg_access_nodes() returns it. The native window hands it to screen readers through
       AT-SPI on Linux and BSD, NSAccessibility on macOS, and UI Automation on Windows.
       LOGUIA_NO_UIA leaves the Windows bridge out. lg_access_do() lets screen readers press,
       focus, set values and text. lg_announce() says something out loud. Widgets you draw
       yourself describe themselves with lg_access_item() or lg_access_add().
       lg_style_high_contrast() and lg_set_reduced_motion() are for people who need them.

   FONTS AND LANGUAGES
       The built-in font covers Latin scripts. lg_font_load() reads any TrueType or OpenType font
       at any size, Chinese, Japanese and Korean ones too, and lg_font_fallback() chains them.
       Input methods work in every text field (lg_input_compose, lg_ime_rect; the window module
       connects them to the system).

   COMPILE-TIME SETTINGS (define before the implementation)
       LOGUIA_STATIC                 make every function static (private to one file)
       LOGUIA_MALLOC / LOGUIA_REALLOC / LOGUIA_FREE     your own allocator
       LOGUIA_ASSERT(x)              your own assert
       LOGUIA_NO_DEFAULT_FONT        leave the built-in font out; call lg_set_font yourself
       LOGUIA_NO_FONT_2X             leave out the double-size copy of the font (used on HiDPI screens)
       LOGUIA_NO_STDIO               no <stdio.h>: drops lg_textf
       LOGUIA_MAX_BOXES              windows + panels remembered at once (default 64)
       LOGUIA_STATE_SLOTS            remembered open/closed tree nodes (default 1024, power of two)
       LOGUIA_ID_STACK, LOGUIA_CLIP_STACK                nesting depth (default 32)
       LOGUIA_MAX_POPUPS             popups open inside each other (default 4)
       LOGUIA_MAX_COLUMNS            columns in a table or tracks in a layout (default 16)
       LOGUIA_MAX_LAYOUTS            nested layouts (default 8)
       LOGUIA_MAX_DOCKS              pieces the screen can be split into by docked windows (default 32)
       LOGUIA_UNDO_LEVELS            steps Ctrl+Z can take back in a text field (default 64)
       LOGUIA_GL_HEADER              the OpenGL header to include, e.g. <glad/gl.h>

   RUN-TIME SETTINGS
       lg_get_style() returns every colour and size; change any of them at any time.
       lg_font_load() reads a TrueType or OpenType font at any size; lg_set_font() switches to it.
       lg_set_clipboard() connects copy and paste.

   KEYBOARD
       Tab and Shift+Tab (or Up and Down) walk through the widgets, Enter or Space presses the
       one that is marked, Left and Right move sliders and open or close tree nodes, Escape
       closes a popup. lg_set_keyboard_nav(0) turns this off.
       In text: arrows, Home, End, PageUp, PageDown move; Shift selects; Ctrl+A, C, X, V;
       Ctrl+Z takes a change back, Ctrl+Y or Ctrl+Shift+Z brings it again.

   Colours are written 0xRRGGBBAA, for example 0xFF8800FF is opaque orange.

   Labels are also names: two widgets in one window need different labels. Text after "##"
   is part of the name but is not shown: "Delete##row1", "Delete##row2", or just "##field".
*/
#if defined(LOGUIA_WINDOW) && !defined(_WIN32) && !defined(__APPLE__) && !defined(LOGUIA_NO_ATSPI) && !defined(LOGUIA_ATSPI)
#define LOGUIA_ATSPI        /* the window module on Linux and BSD talks to screen readers */
#endif
#if defined(LOGUIA_IMPLEMENTATION) && (defined(LOGUIA_WINDOW) || defined(LOGUIA_ATSPI)) && !defined(_WIN32) && !defined(__APPLE__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE     /* LOGUIA_WINDOW reads the clock, LOGUIA_ATSPI uses sockets: with -std=c99 that needs this, before any system header */
#endif

/* ======================================================================================
   THE SOURCE
   Loguia is written as the files in src/, one per subject; src/loguia.h lists them in order.
   tools/join puts them together into the one loguia.h that people copy. To change Loguia,
   change those files (the comments in loguia.h say which part came from which), then:
       cc tools/join.c -o join && ./join          (./join --check: is loguia.h up to date?)
   While working, src/loguia.h can be included instead of loguia.h: it finds the parts.
   ====================================================================================== */
#ifndef LOGUIA_H
#define LOGUIA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "header/core.h"
#include "header/access.h"
#include "header/drag.h"
#include "header/output.h"
#include "header/modules.h"
#include "header/retained.h"

#ifdef __cplusplus
}
#endif
#endif /* LOGUIA_H */

#include "header/gpu.h"

#if (!defined(LOGUIA_STATIC) || defined(LOGUIA_LUA)) && !defined(LOGUIA_LUA_DECLARED)
#define LOGUIA_LUA_DECLARED
#include "header/lua.h"
#endif

/* ======================================================================================
   IMPLEMENTATION
   ====================================================================================== */
#if defined(LOGUIA_IMPLEMENTATION) && !defined(LOGUIA_IMPLEMENTATION_DONE)
#define LOGUIA_IMPLEMENTATION_DONE

#include "core/config.h"
#include "core/font_data.h"
#include "core/context.h"
#include "core/helpers.c"
#include "core/style.c"
#include "core/font.c"
#include "core/truetype.c"
#include "core/draw.c"
#include "core/dock.c"
#include "core/frame.c"
#if defined(_WIN32) && defined(LOGUIA_WINDOW) && !defined(LOGUIA_NO_UIA)
static void lg__uia_record_node(int index, int layer, lg__rect clip);
static void lg__uia_record_text(unsigned int id, const char *text, int start, int end, int next,
                               float x, float y, float height, lg__rect clip, const lg__text_span *spans, int count);
#endif
#include "core/access.c"
#include "core/interact.c"
#include "core/layout.c"
#include "core/windows.c"
#include "core/popups.c"
#include "core/tables.c"
#include "core/text.c"
#include "core/widgets.c"
#include "core/drag.c"
#ifdef LOGUIA_SHAPING
#include "modules/shaping.c"
#endif
#include "core/edit.c"
#include "core/controls.c"
#include "core/dock_text.c"

#ifdef LOGUIA_SOFTWARE
#include "drawing/software.c"
#endif
#ifdef LOGUIA_GL
#include "drawing/gl.c"
#endif
#ifdef LOGUIA_GL3
#include "drawing/gl3.c"
#endif
#if defined(LOGUIA_VULKAN) || defined(LOGUIA_METAL) || defined(LOGUIA_D3D11) || defined(LOGUIA_D3D12)
#include "drawing/gpu.c"
#endif
#ifdef LOGUIA_VULKAN
#include "drawing/vulkan.c"
#endif
#ifdef LOGUIA_METAL
#include "drawing/metal.c"
#endif
#if defined(LOGUIA_D3D11) || defined(LOGUIA_D3D12)
#include "drawing/d3d.c"
#ifdef LOGUIA_D3D11
#include "drawing/d3d11.c"
#endif
#ifdef LOGUIA_D3D12
#include "drawing/d3d12.c"
#endif
#undef LG__D3D_IID
#undef LG__D3D_RELEASE
#undef LG__D3D_CALL0
#undef LG__D3D_CALL
#endif
#ifdef LOGUIA_GLFW
#include "modules/glfw.c"
#endif
#ifdef LOGUIA_ATSPI
#include "modules/atspi.c"
#endif
#ifdef LOGUIA_RETAINED
#include "modules/retained.c"
#endif
#ifdef LOGUIA_WINDOW
#include "window/common.c"
#if defined(_WIN32)
#ifndef LOGUIA_NO_UIA
#include "window/win32_access.c"
#endif
#include "window/win32.c"
#elif defined(__APPLE__)
#include "window/cocoa_runtime.h"
#include "window/cocoa_drag.c"
#include "window/cocoa_access.c"
#include "window/cocoa.c"
#else
#include "window/unix.c"
#ifdef LOGUIA_WAYLAND
#include "window/wayland.c"
#endif
#ifndef LOGUIA_NO_X11
#include "window/x11.c"
#endif
#include "window/unix_open.c"
#endif
#endif /* LOGUIA_WINDOW */

#ifdef LOGUIA_LUA
#include "modules/lua.c"
#endif

#endif /* LOGUIA_IMPLEMENTATION */
