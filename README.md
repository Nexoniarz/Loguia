<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img alt="Loguia" src="assets/logo.svg" width="420">
  </picture>
</p>

<p align="center"><b>A complete immediate-mode GUI in one C file.</b><br>
Docking, menus, tables, a code editor, any font, every input method, screen readers, native windows on Windows, macOS, X11 and Wayland. No dependencies.</p>

---

Copy `loguia.h` into your project. That is the whole installation: no build system, no libraries, the font is inside the file.

```c
#define LOGUIA_IMPLEMENTATION      /* in exactly one .c file */
#include "loguia.h"

if (lg_begin("Hello", 20, 20, 300, 200, 0)) {
    lg_text("Some text");
    if (lg_button("Press me")) puts("pressed");
    lg_checkbox("Enabled", &enabled);
    lg_slider("Volume", &volume, 0, 1);
    lg_input_text("Name", name, sizeof name);
}
lg_end();
```

There are no widget objects to create and keep in sync. Every frame you describe the interface with plain function calls, and a call like `lg_button` answers straight away whether it was clicked.

## Where it fits

Loguia aims to be enough for three kinds of program:

- **Tools inside games and engines**, where Dear ImGui is usual: the same way of writing an interface, plus a native window, input methods, any font and themes, with no backends to pick and glue.
- **Desktop programs**, where Qt or GTK is usual: menus, docking, tables, a text editor, the clipboard, input methods for every language, HiDPI, sharp fractional scaling on Wayland, and screen readers, in one C file that builds with any compiler in a second, with no framework to install, no code generator and no licence to buy.
- **Small programs** that just need a window: `lg_window_open` and a loop, and that is the whole program.

What is not there yet, so you can decide honestly:

| | Loguia now | Coming |
|---|---|---|
| Screen readers | Linux and BSD (AT-SPI: Orca and others) | Windows (UI Automation), macOS (NSAccessibility) |
| Drag and drop between programs | X11 (XDND), Wayland, Windows (OLE) | macOS |
| Text | left to right, any script a font has, every input method | right-to-left (Arabic, Hebrew) and shaping of joined scripts |
| Drawing | software, OpenGL 1.1 | Vulkan, Metal, Direct3D through painters of your own today |
| Native look | its own looks and style packs | |

## A whole program

```c
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_WINDOW
#include "loguia.h"

int main(void) {
    if (!lg_window_open("Hello", 400, 300)) return 1;
    while (lg_window_begin_frame()) {          /* sleeps while nothing happens */
        if (lg_begin("Hello", 20, 20, 300, 200, 0)) lg_text("Hello, world");
        lg_end();
        lg_window_end_frame(0x0E1116FF);
    }
    lg_window_close();
    return 0;
}
```

```sh
cc hello.c -lX11                                              # Linux, BSD
cc -DLOGUIA_WAYLAND hello.c -lwayland-client -lxkbcommon -lX11  # Linux, BSD, as a native Wayland window
cc hello.c -lgdi32                                            # Windows
cc hello.c -framework Cocoa                                   # macOS
```

## Modules

The core is plain C99 and never talks to the system: mouse and keyboard go in, a list of coloured triangles comes out. Everything around it is optional and switched on with one `#define`:

| Define | What it gives |
|---|---|
| `LOGUIA_WINDOW` | `lg_window_*`: a native window with its input, clipboard, input methods and drawing; `lg_window_fixed_size(1)` before opening makes a window the user cannot resize (dialogs). Win32 on Windows, Cocoa on macOS, X11 on Linux and BSD |
| `LOGUIA_WAYLAND` | with `LOGUIA_WINDOW`: a native Wayland window, sharp at fractional scales like 125 % and 150 %, falling back to X11 where Wayland is not there. `LOGUIA_NO_X11` drops X11 entirely |
| `LOGUIA_GL` | `lg_gl_render`: drawing with OpenGL |
| `LOGUIA_ATSPI` | `lg_atspi_*`: screen readers on Linux and BSD over AT-SPI. Comes by itself with `LOGUIA_WINDOW` there (`LOGUIA_NO_ATSPI` leaves it out); with your own window, see [Accessibility](#accessibility) |
| `LOGUIA_LUA` | `lg_lua_*` for [Lua 5.4 painters and applications](#lua) |
| `LOGUIA_RETAINED` | `lg_retained_*` and `lg_node_*` for a [persistent widget tree](#retained-mode) |
| `LOGUIA_GLFW` | `lg_glfw_*`: input, clipboard and timing from a GLFW window |
| `LOGUIA_SOFTWARE` | `lg_soft_render`: drawing into an RGBA pixel buffer, no GPU needed, pictures (`lg_soft_image`) included |

Already have a window and a renderer (SDL, raylib, Vulkan, a game engine)? Use none of them: feed the `lg_input_*` functions and draw the triangle list yourself. `lg_gl_render` is a 30-line example of a renderer.

## Widgets

Windows that move, resize, stack and scroll; scrolling panels; text and wrapped text; buttons, checkboxes, sliders (click the number to type a value); text fields (with a hint, or as a password field that shows dots and is never copied) and a multi-line editor with line numbers, undo and redo, word wrap and a read-only mode; combo boxes, popups and tooltips; tab bars; tables with columns the user resizes and sorts; menu bars with nested menus; tree nodes, collapsing headers, progress bars, selectable rows and images.

```c
static const char *langs[] = { "C", "Finch", "Rust" };
static const char *tabs[] = { "Files", "Settings" };

lg_tabs("tabs", tabs, 2, &tab);                       /* then show what belongs to tabs[tab] */
lg_combo("Language", &lang, langs, 3);
lg_input_text_multiline("##code", code, sizeof code, 0, 200, LG_EDIT_WRAP);
if (first_frame) lg_set_keyboard_focus_here();          /* typing starts in the next field */
lg_input_password("##password", "Password", password, sizeof password);

if (lg_button("Menu")) lg_open_popup("menu");
/* or lg_open_popup_at("menu", x, y): its corner at a point you choose, such as under the button */
lg_tooltip("Shown while the mouse rests on the button");
if (lg_begin_popup("menu")) {
    if (lg_selectable("Save", 0)) save();
    lg_end_popup();
}

lg_begin_table("files", 2, NULL, LG_TABLE_BORDERS | LG_TABLE_HEADER | LG_TABLE_RESIZE | LG_TABLE_SORT);
if (lg_table_sort(&column, &descending)) sort_rows(column, descending);
lg_table_next(); lg_text("Name");   lg_table_next(); lg_text("Size");
lg_table_next(); lg_text("a.fch");  lg_table_next(); lg_text("12 kB");
lg_end_table();
```

### Menus

A menu bar belongs to the window it is called in. Called outside every window, it is the main menu bar along the top of the screen.

```c
if (lg_begin_menu_bar()) {
    if (lg_begin_menu("File")) {
        if (lg_menu_item("Open...", "Ctrl+O", 0)) open_file();
        if (lg_begin_menu("Recent")) { ...; lg_end_menu(); }
        lg_end_menu();
    }
    if (lg_begin_menu("View")) {
        if (lg_menu_item("Word wrap", NULL, wrap)) wrap = !wrap;      /* the last argument draws a check mark */
        lg_end_menu();
    }
    lg_end_menu_bar();
}
```

### Docking

Give a window `LG_WINDOW_DOCK` and the user can drag it by its title onto the squares that appear: at an edge of the screen, or beside, above, below or onto another window, where they become tabs. The gaps between docked windows can be dragged. Two floating windows dropped onto each other become a group that floats together. Pulling a title or tab away makes the window float again. It is a choice per window: windows without the flag stay where they are.

```c
lg_dock_window("Files", NULL, LG_DOCK_LEFT, 0.2f);        /* a starting layout, from code */
lg_dock_window("Output", NULL, LG_DOCK_BOTTOM, 0.3f);
lg_dock_window("Problems", "Output", LG_DOCK_TAB, 0);

if (lg_begin("Files", 0, 0, 300, 400, LG_WINDOW_DOCK)) { ... }    /* 0: a tab behind another one */
lg_end();

lg_dock_space(&x, &y, &w, &h);                 /* the free middle, for your own drawing */
lg_dock_save(text, sizeof text);               /* the layout the user made, as text to keep in a file */
lg_dock_load(text);                            /* and back, on the next start */
```

### Fonts

The built-in font is JetBrains Mono, with a double-size copy for HiDPI screens. Any TrueType or OpenType font (`.ttf`, `.otf`, `.ttc`, variable fonts included) can be loaded at any size while the program runs. Characters are drawn the first time they appear, so a Chinese, Japanese or Korean font with tens of thousands of them costs only what is on screen. A second font can stand behind the first for the characters it lacks.

```c
lg_font *cjk = lg_font_load_file("NotoSansCJK.ttc", 16);
lg_font *latin = lg_font_load_file("Inter.ttf", 16);
lg_font_fallback(cjk, latin);                  /* what the first font lacks comes from the second */
lg_set_font(cjk);
```

### Input methods

Chinese, Japanese, Korean and every other language typed through an input method work in every text field. The word being composed shows at the caret, and the system's list of candidates opens next to it. With `LOGUIA_WINDOW` this is automatic on all systems: XIM on X11, text-input on Wayland, IMM on Windows, NSTextInputClient on macOS. With your own window code, pass the composing text to `lg_input_compose` and ask `lg_ime_rect` where the caret is.

### Keyboard

Tab and Shift+Tab (or Up and Down) walk through the widgets, Enter or Space presses, Left and Right move sliders and open or close tree nodes, Escape closes a popup. In text: arrows, Home, End, PageUp and PageDown move, Shift selects, Ctrl+A, C, X and V do what they always do, Ctrl+Z takes a change back and Ctrl+Y brings it again. On macOS, Command does what Ctrl does.

### Drag and drop

Anything can be dragged: after a widget, `lg_begin_drag` says it is being dragged, and it offers what it carries as one or more types. Standard MIME types like `text/plain` and `text/uri-list` (files, as file managers drag them), or a name of your own like `application/x-my-row` for things only your program understands. After another widget (or any rectangle, with `lg_begin_drop_rect`), `lg_begin_drop` and `lg_accept_drop` take it.

```c
lg_selectable(name, 0);
if (lg_begin_drag(LG_DRAG_MOVE)) {
    lg_drag_offer("application/x-my-row", &row, sizeof row);
    lg_drag_offer("text/plain", name, -1);
    lg_drag_label(name);                      /* follows the pointer */
    lg_end_drag();
}
if (lg_drag_ended() == LG_DROP_MOVE) remove_row(row);   /* it was moved somewhere */

if (lg_begin_drop()) {
    const lg_payload *p = lg_accept_drop("text/uri-list", 0);
    if (p && p->dropped) open_files(p->data);
    lg_end_drop();
}
```

With `LOGUIA_WINDOW`, the same code drags between programs in each system's standard way: drop files from a file manager into your program, or drag a row out of it into a text editor. On X11 this is XDND, and on Wayland the data device of the compositor; both are tested against GTK in both directions, and a drag can leave the window and come back. On Windows it is OLE (files come as the usual list of paths, texts as Unicode), with nothing more to link than before. macOS follows. A drag can be a copy or a move, Escape lets go of it, and a widget that was dragged is never also clicked. With window code of your own, `lg_input_drag_enter`, `lg_drop_wanted` and `lg_input_drop` bring drags in, and `lg_drag_types`, `lg_drag_data` and `lg_drag_outside_done` take them out.

### Accessibility

Loguia programs work with screen readers. Every frame Loguia also builds a description of what is on the screen: what each widget is (button, check box, slider, text field, menu, tab, table cell, tree item ...), its name, value and state, where it is, and what changed since the last frame. With `LOGUIA_WINDOW` on Linux and BSD this goes to Orca and other screen readers through AT-SPI, and they can press buttons, flip check boxes, set sliders, type into fields, open menus and move focus. It costs nothing until the desktop says a screen reader is on (`LOGUIA_ACCESSIBILITY=1` in the environment joins anyway, `=0` never does).

- **Names come from the labels you already wrote.** `lg_tooltip` text becomes the description; menu shortcuts are read out with their item.
- **Your own widgets**: after drawing one, `lg_access_item(LG_ROLE_BUTTON, "Play", LG_ACCESS_FOCUSABLE)` describes it, `lg_access_value` gives a slider's numbers, `lg_access_add` describes a part at any place, and `lg_access_begin_group` / `lg_access_end_group` put parts inside one another.
- **Saying something**: `lg_announce("Saved", 0)` is read out without moving focus; 1 interrupts.
- **With your own window**: `lg_atspi_open`, wait on `lg_atspi_fd()` next to your window's events, call `lg_atspi_read()` and draw a frame when it returns 1, and `lg_atspi_frame()` after each `lg_end_frame`. The header's comment shows the loop.
- **Any other system**: `lg_access_nodes()` gives the whole description and `lg_access_do()` acts on it, so a bridge to something else (or a test) is a few hundred lines.
- **Seeing and moving**: `lg_style_high_contrast(dark)` is black and white with a strong accent and thick edges; `lg_set_reduced_motion(1)` turns off easing, fading and unrolling.

## Make it yours

- **Look**: `lg_get_style()` returns every colour and size: padding, spacing, indent, borders, corner rounding, font scale. `lg_style_dark()` and `lg_style_light()` are starting points. Colours are written `0xRRGGBBAA`.
- **Materials and style packs**: `lg_get_style()->material` says how parts are drawn: an outline, a bevel (light along the top, shade along the bottom), a sheen over faces, fields sunk in, the shadow raised parts cast, pill-round ends, hard 3D edges one or two lines deep, a title bar that fades across, and `motion`: how long popups and menus take to unroll and hover takes to fade. Every widget follows it. All zero is the plain look. Two ready looks live in `styles/`, one header each, included after `loguia.h` (their code comes with `LOGUIA_IMPLEMENTATION`, as for `loguia.h`):
  - `styles/soft.h`: `lg_style_soft(dark, brand)`, flat and friendly, with pill buttons in a tint of the brand colour;
  - `styles/classic.h`: `lg_style_classic(dark)`, the desktop of the late nineties: grey faces with edges two lines deep, white sunken fields, a navy title bar fading to blue, navy selections with white text, square corners.

  Each sets the sizes, the colours and the material; change any of them after. `brand` is a colour like `0x80C0DFFF`, or 0 for the pack's own.
- **Painters**: `lg_set_painter(fn, user)` hands each part (button, check box, slider and its knob, progress and its fill, combo, text field, popup, tooltip) to `fn` before it is drawn, with where it is and how it is: under the pointer (fading), held, focused, checked, how far a popup has opened, a slider's value. `fn` draws it with `lg_draw_*` and returns 1, or returns 0 for the style's own drawing. Labels and values are drawn on top by Loguia.
- **HiDPI**: `lg_set_pixel_scale(1.5)` keeps text and curves sharp on scaled screens. The window and GLFW modules set it themselves.
- **Memory**: `LOGUIA_MALLOC`, `LOGUIA_REALLOC`, `LOGUIA_FREE`.
- **Size**: `LOGUIA_NO_DEFAULT_FONT`, `LOGUIA_NO_FONT_2X` and `LOGUIA_NO_STDIO` leave parts out; `LOGUIA_STATIC` keeps everything private to one file.
- **Limits**: `LOGUIA_MAX_BOXES`, `LOGUIA_MAX_DOCKS`, `LOGUIA_MAX_COLUMNS`, `LOGUIA_MAX_POPUPS`, `LOGUIA_UNDO_LEVELS` and a few more, all listed at the top of `loguia.h`.
- **Your own widgets**: `lg_reserve` takes space in the layout, `lg_interact` handles the mouse, `lg_draw_*` paints: boxes, gradients, soft shadows, and lines, arcs, circles and triangles with smooth edges. `lg_mouse_down` and `lg_mouse_released` follow a button through a drag of your own; `lg_mouse_wheel` gives the wheel to a list that scrolls its own way, and `lg_push_clip` keeps its rows inside it. A program that draws only when something happens calls `lg_wants_frame` after `lg_end_frame`: true when one more frame is needed (a popup opened from code is shown one frame later, once its size is known). `lg_anim("id", target, seconds)` eases a number toward a target, for widgets that fade, slide or grow, and asks for frames until it gets there; `lg_time()` is the frames' clock and `lg_request_frame()` asks for one more.

Every function has a one-line description next to it in `loguia.h`.

## Examples

```sh
cd examples
cc demo_window.c -o demo_window -lX11 && ./demo_window      # every widget in one window
./demo_window NotoSansCJK.ttc Inter.ttf                     # the same with fonts of your choice
cc demo_glfw.c -o demo -lglfw -lGL                          # through GLFW and OpenGL
cc -std=c99 headless.c -o headless && mkdir -p out && ./headless out   # no window: plays the mouse and keyboard, checks every widget, saves pictures
```

`headless.c` is also Loguia's test suite. Give it font files as further arguments to test fonts too.

## Retained mode

Define `LOGUIA_RETAINED` alongside `LOGUIA_IMPLEMENTATION`. Create an `lg_retained` tree, add its nodes once, and call `lg_retained_draw` each frame. Windows, panels and disclosure nodes can have children. A tree with windows at its root draws between `lg_begin_frame` and `lg_end_frame`. A tree with widgets at its root draws inside an open window or panel, alongside regular Loguia calls.

```c
lg_retained *ui = lg_retained_create();
lg_node_desc window = {0}, checkbox = {0};
lg_node *settings, *sound;

window.kind = LG_NODE_WINDOW;
window.label = "Settings";
window.x = 20; window.y = 20; window.w = 320; window.h = 180;
settings = lg_node_add(ui, NULL, &window);
if (!settings) { lg_retained_destroy(ui); return 1; }

checkbox.kind = LG_NODE_CHECKBOX;
checkbox.label = "Sound";
sound = lg_node_add(ui, settings, &checkbox);
if (!sound) { lg_retained_destroy(ui); return 1; }
lg_node_set_value(sound, 1);

/* Inside the frame, after feeding input. */
lg_retained_draw(ui);
if (lg_node_events(sound) & LG_NODE_CHANGED)
    set_sound_enabled(lg_node_value(sound) != 0);

/* When the program is done. */
lg_retained_destroy(ui);
```

Nodes own their labels and editable text. Use `lg_node_set_label`, `lg_node_set_value` and `lg_node_set_text` to update them. Use `lg_node_set_visible` to hide or show a branch, `lg_node_move` to reorder or reparent a node, and `lg_node_remove` to free it and its descendants. Renaming and moving a node preserve its widget ID. Poll events after drawing, then apply your changes. Event bits cover activation, value or text changes, and Enter in a single-line text field.

The tree uses the same layout, theme, input and accessibility code as immediate mode. The built-in nodes include panels, disclosure trees, labels, buttons, checkboxes, sliders, text fields, editors, selectable rows, progress bars and separators. A custom node calls your immediate-mode drawing function for widgets you want to add yourself. Drawing follows the core's window, panel and nesting limits. `lg_retained_draw` returns zero if any visible branch exceeds those limits.

## Lua

Define `LOGUIA_LUA` alongside `LOGUIA_IMPLEMENTATION` before including `loguia.h`, and compile with Lua 5.4's headers and library. A state opened with `lg_lua_open(bytes)` has the drawing API. A state opened with `lg_lua_open_app(bytes)` also has windows, widgets, layout and input. Both accept source text through `lg_lua_run` and have a Lua heap limit and an instruction budget. They expose no filesystem, process, network or module loading API.

An application defines a global `frame(width, height, dt)`. Lua locals and tables live across frames, so use them to hold application state.

```lua
local count = 0
local enabled = true
local name = ""

function frame(width, height, dt)
    lg.window("Counter", 20, 20, 320, 220, 0, function()
        name = lg.input_text("Name", name, 256, "Your name")
        enabled = lg.checkbox("Count clicks", enabled)
        if lg.button("Add one") and enabled then
            count = count + 1
        end
        lg.label("Total: " .. count)
    end)
end
```

In the host, load the source with `lg_lua_run(L, source, length, "app.lua", error, sizeof error)`. Call `lg_lua_frame(L)` after `lg_begin_frame` and before `lg_end_frame` (or between the corresponding `lg_window_*` calls). On failure it returns zero and `lg_lua_last_error(L)` gives the message. Call the end-of-frame function even after a Lua error. The host opens the native window, feeds input and renders as usual. Close the Lua state with `lg_lua_close(L)` when finished.

| Lua app functions | Arguments and results |
| --- | --- |
| `window`, `panel` | `window(title, x, y, w, h, flags, body)` returns whether the body was visible. `panel(name, w, h, flags, body)` makes a scrolling area. Use `0` or combine `lg.WINDOW_*` flags with `\|`. |
| `tree`, `with_id` | `tree(label, flags, body)` calls the body when the node is open. The `lg.TREE_*` flags match the C API. `with_id(id, body)` scopes repeated labels. |
| `open_popup`, `popup` | `open_popup(name)` opens at the mouse. `popup(name, body)` calls the body while open. |
| `label`, `label_wrapped`, `button`, `selectable`, `progress` | `button(label)` and `selectable(label, selected)` return a click event. `progress(fraction, text)` takes optional text. |
| `checkbox`, `slider`, `input_text` | `checkbox(label, value)` and `slider(label, value, min, max)` return the updated value and a changed boolean. `input_text(label, value, capacity, hint)` returns the updated text, changed and Enter booleans. Capacity counts bytes including the terminator and defaults to 4096. Hint is optional. |
| Layout and last item | `same_line()`, `next_width(w)`, `next_height(h)`, `spacing(h)`, `separator()`, `focus_next()`, `tooltip(text)`, `item_hovered()`, `item_focused()`, `item_rect()` (x, y, w, h). |
| Input | `mouse_pressed(button)`, `mouse_released(button)` and `mouse_down(button)` default to button 0 (left). `mouse_wheel()` gives vertical movement. `key_pressed(name)` and `key_down(name)` take names such as `"left"`, `"enter"` and `"page_down"`. |

Painters define a global `parts` table. Install it with `lg_set_painter(lg_lua_painter, L)`. Each part receives `x`, `y`, `w`, `h`, `hover`, `open`, `value`, `held`, `focused` and `checked`. Return true to keep the scripted drawing. Part names match the lower-case `LG_PART_*` names.

```lua
parts = {}
function parts.button(p)
    lg.rounded(p.x, p.y, p.w, p.h, p.h / 2,
               lg.mix(lg.color("button"), lg.color("accent"), p.hover))
    return true
end
```

The drawing API includes `rect`, `rounded`, `outline`, `rounded_outline`, `gradient`, `rounded_gradient`, `shadow`, `line`, `triangle`, `circle`, `arc`, `text`, `text_width`, `push_clip` and `pop_clip`. The arguments follow the C drawing functions. Colours use `0xRRGGBBAA`. Use `rgba`, `mix`, `fade`, and `color(name)` for style colours. `anim`, `time`, `mouse` and `again` expose animation, time, mouse position and repaint requests.

## Working on Loguia

`loguia.h` is made from the files in `src/`, one per subject: `src/core/` is the heart (drawing, layout, widgets, text fields, docking, accessibility), `src/modules/` the optional modules, `src/window/` the native window on each system, and `src/header/` what programs see. `src/loguia.h` lists them in order. Change those files, never `loguia.h` itself, then join them:

```sh
cc tools/join.c -o join && ./join     # writes loguia.h
./join --check                        # is loguia.h up to date? (CI runs this)
```

While working, include `src/loguia.h` instead of `loguia.h`: it finds the parts by itself, so there is nothing to join until you commit. In `loguia.h`, a line like `/* -------- src/core/widgets.c */` says where each part came from.

## Licence

Apache License 2.0, see [LICENSE](LICENSE). The built-in font is JetBrains Mono, under the SIL Open Font License 1.1.
