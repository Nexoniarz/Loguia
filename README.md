<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <img alt="Loguia" src="assets/logo.svg" width="420">
  </picture>
</p>

<p align="center"><b>A GUI library in one header.</b><br>
Make a native window, add a few controls, or draw an interface inside an app you already have.</p>

---

Copy `loguia.h` into your project and define `LOGUIA_IMPLEMENTATION` before including it in exactly one C or C++ file. Include `loguia.h` normally everywhere else. The core comes with a font and needs no extra libraries.

With the immediate-mode API, you describe the interface each frame. `lg_button` tells you right there whether it was clicked. If you prefer to build the interface once and update it as things change, use the [retained widget tree](#retained-mode).

[First window](#a-whole-program) · [API reference](DOCS.md) · [Modules](#modules) · [Drawing](#drawing) · [Widgets](#widgets) · [Lua](#lua) · [Tests and source](#working-on-loguia)

## Where it fits

Use Loguia for a tool inside a game, a small desktop app, or a program with its own window and renderer. The same widgets work in all three. Menus, docking, tables, text editing, input methods and screen readers are already built in.

| Feature | Available today |
|---|---|
| Screen readers | Linux and BSD (AT-SPI), macOS (NSAccessibility), Windows (UI Automation) |
| Drag and drop between programs | X11 (XDND), Wayland, Windows (OLE), macOS (AppKit) |
| Text | UTF-8, font fallbacks, input methods, optional shaping and bidirectional editing |
| Drawing | software, OpenGL 1.1, OpenGL 3.3 core, OpenGL ES 3.0, Vulkan, Metal, Direct3D 11 and 12 |
| Native look | its own looks and style packs |

## A whole program

```c
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_WINDOW
#include "loguia.h"

int main(void) {
    int clicks = 0;
    if (!lg_window_open("Hello", 400, 300)) return 1;
    while (lg_window_begin_frame()) {
        if (lg_begin("Hello", 20, 20, 300, 200, 0)) {
            if (lg_button("Press me")) clicks++;
            lg_textf("Clicks: %d", clicks);
        }
        lg_end();
        lg_window_end_frame(0x0E1116FF);
    }
    lg_window_close();
    return 0;
}
```

Save this as `hello.c` next to `loguia.h` and use the command for your platform.

```sh
cc hello.c -lX11                                              # Linux, BSD
cc -DLOGUIA_WAYLAND hello.c -lwayland-client -lxkbcommon -lX11  # Linux, BSD, as a native Wayland window
cc hello.c -lgdi32                                            # Windows
cc hello.c -framework Cocoa                                   # macOS
```

With MSVC on Windows, run `cl /nologo hello.c user32.lib gdi32.lib` from a Developer Command Prompt.

## Modules

The C99 core turns mouse and keyboard input into a list of coloured triangles. Define a module's switch alongside `LOGUIA_IMPLEMENTATION` to use it.

| Define | What it gives |
|---|---|
| `LOGUIA_WINDOW` | `lg_window_*`: a native window with its input, clipboard, input methods and drawing; `lg_window_fixed_size(1)` before opening makes a window the user cannot resize (dialogs). Win32 on Windows, Cocoa on macOS, X11 on Linux and BSD |
| `LOGUIA_WAYLAND` | with `LOGUIA_WINDOW`: a native Wayland window, sharp at fractional scales like 125 % and 150 %, falling back to X11 where Wayland is not there. `LOGUIA_NO_X11` drops X11 entirely |
| `LOGUIA_GL` | `lg_gl_render`: drawing with OpenGL |
| `LOGUIA_GL3` | [OpenGL 3.3 core and OpenGL ES 3.0](#drawing-with-opengl) |
| `LOGUIA_VULKAN` | [Drawing into a Vulkan render pass](#drawing-with-vulkan) |
| `LOGUIA_METAL` | [Drawing into a Metal command encoder](#drawing-with-metal) |
| `LOGUIA_D3D11` | [Drawing into a Direct3D 11 render target](#drawing-with-direct3d-11) |
| `LOGUIA_D3D12` | [Drawing with a Direct3D 12 command list](#drawing-with-direct3d-12) |
| `LOGUIA_ATSPI` | `lg_atspi_*`: screen readers on Linux and BSD over AT-SPI. Comes by itself with `LOGUIA_WINDOW` there (`LOGUIA_NO_ATSPI` leaves it out); with your own window, see [Accessibility](#accessibility) |
| `LOGUIA_LUA` | `lg_lua_*` for [Lua 5.4 painters and applications](#lua) |
| `LOGUIA_RETAINED` | `lg_retained_*` and `lg_node_*` for a [persistent widget tree](#retained-mode) |
| `LOGUIA_SHAPING` | [Shaped and right-to-left text](#shaped-text) with HarfBuzz and FriBidi |
| `LOGUIA_GLFW` | `lg_glfw_*`: input, clipboard and timing from a GLFW window |
| `LOGUIA_SOFTWARE` | [Drawing into an RGBA pixel buffer](#drawing-in-software) |

### Several interfaces in one app

Use a context for each interface that needs to keep its own input, theme and draw list. For example, a game can have one interface for its editor and another one for its in-game tools. Existing single-interface programs can keep using `lg_init()`.

```c
lg_context *tools = lg_context_create();
if (tools) {
    lg_context *previous = lg_context_set(tools);
    lg_begin_frame(width, height, dt);
    draw_tools();
    lg_end_frame();
    render(lg_get_draw_list());
    lg_context_set(previous);
    lg_context_destroy(tools); /* after the last frame */
}
```

Create each context once and reuse it across frames. Select the context before feeding it input, drawing or reading its output. Switch contexts on the UI thread. When two contexts use the same TrueType file, load a font object for each one so they can build their own font atlases. The built-in window API manages one native window. With GLFW, attach each window by selecting its context and calling `lg_glfw_init(window)`. Input callbacks then go to the right interface, even when another context is selected.

## Drawing

The [first-window example](#a-whole-program) uses `LOGUIA_WINDOW` to handle input, draw in software and present the window. If your app already has a window, feed events through `lg_input_*`, build the interface between `lg_begin_frame()` and `lg_end_frame()`, then draw that frame with a backend below. Your app owns the graphics device, render target and presentation.

Use the same coordinate units for mouse input and the size passed to `lg_begin_frame()`. Give the drawing backend the target size in pixels. For example, a 400 × 300 window in layout units might have an 800 × 600 framebuffer. If you manage input and window sizing yourself, call `lg_set_pixel_scale(2)` before beginning the frame to keep text sharp. The window and GLFW modules set the scale for you.

The handle passed to `lg_image` or `lg_draw_image` depends on the drawing backend. Use a tint of `0xFFFFFFFF` to keep the image's original colours.

### Drawing in software

Define `LOGUIA_SOFTWARE`. After `lg_end_frame()`, call `lg_soft_render(pixels, width, height)` with a tightly packed RGBA buffer of four bytes per pixel. Fill it with the background you want before drawing. For images, pass a pointer to an `lg_soft_image` with its width, height and unpremultiplied RGBA pixels.

### Drawing with OpenGL

Use `LOGUIA_GL3` with an OpenGL 3.3 core or OpenGL ES 3.0 context. Give `lg_gl3_create` your window library's function loader, such as `glfwGetProcAddress`. Pass 0 for desktop OpenGL or 1 for OpenGL ES. After `lg_end_frame()`, call `lg_gl3_render(renderer, width, height)` to draw into the bound framebuffer. Call `lg_gl3_destroy(renderer)` while the same GL context is current.

For an OpenGL 1.1 compatibility context, define `LOGUIA_GL` and use `lg_gl_render(width, height)` and `lg_gl_shutdown()`. With either module, include `<stdint.h>` and pass a texture name cast as `(void *)(uintptr_t)texture` to draw an image. The [GLFW demo](examples/demo_glfw.c) uses the compatibility module, and the [OpenGL test](examples/gl3_test.c) draws with both core OpenGL and OpenGL ES.

### Drawing with Vulkan

Define `LOGUIA_VULKAN`, use Vulkan 1.3 or newer headers, and link the Vulkan loader (`-lvulkan` on Linux). Fill in `lg_vk_info` with your physical device, logical device and number of frames in flight. Supply a compatible render pass and subpass. For dynamic rendering, enable that feature when creating the device, leave the render pass null and supply the attachment formats. Match the sample count to your target, then call `lg_vk_create`. The pipeline draws to one colour attachment.

1. After `lg_end_frame()`, wait for the GPU work from the previous use of your frame slot to finish. Record `lg_vk_prepare(ui, slot, commands)` outside the render pass on a graphics command buffer. Continue if it returns `VK_SUCCESS`.
2. Begin your pass and call `lg_vk_render(ui, slot, commands, width, height)` with the same command buffer and slot. Use the same Loguia frame for both calls. End the pass and submit it. Call `lg_vk_discard(ui, slot)` if you drop the prepared recording.

For images, wrap a sampled image view with `lg_vk_texture_create`. A null sampler uses Loguia's linear sampler. Keep the image in the layout you supplied while Loguia draws it. Wait for the relevant GPU work to finish before calling `lg_vk_texture_destroy` or `lg_vk_destroy`, or releasing the image, view or sampler they use.

The [Vulkan example](examples/vulkan_test.c) runs both kinds of pass and reads back the result. Run `python3 tools/vulkan_shaders.py` with `glslc` on your path if you change the Vulkan shader source, then run `./join`.

### Drawing with Metal

Define `LOGUIA_METAL` and link Foundation and Metal. Call `lg_metal_create(device, target)` with your Metal device and your pass's pixel formats and sample count. After `lg_end_frame()`, call `lg_metal_render` with your render command encoder and framebuffer size. It returns 1 on success. Use a command buffer that retains resources, which is the default.

For images, pass an `MTLTexture` to `lg_image` or `lg_draw_image`. Objective-C apps using ARC can use `(__bridge void *)` for Metal objects passed to Loguia. Call `lg_metal_destroy` when you finish with the renderer. The [Metal example](examples/metal_test.m) shows an offscreen pass from an Objective-C host with Loguia compiled as C.

### Drawing with Direct3D 11

Define `LOGUIA_D3D11` and pass your `ID3D11Device` to `lg_d3d11_create`. The backend needs feature level 10.0 or above and uses the system's `d3dcompiler_47.dll` to compile its shaders. After `lg_end_frame()`, bind your render target and call `lg_d3d11_render(ui, context, width, height)` with your device context and framebuffer size. It returns 1 on success. Rebind your pipeline state before drawing more with that context.

Pass an `ID3D11ShaderResourceView *` to `lg_image` or `lg_draw_image` for images, and call `lg_d3d11_destroy` when you finish with the renderer. The [Direct3D 11 example](examples/d3d11_test.c) uses WARP to check the output without a physical GPU.

### Drawing with Direct3D 12

Define `LOGUIA_D3D12`. Fill in `lg_d3d12_info` with your device, target format and number of frames in flight. Set the sample count, sample quality and depth format to match the targets you bind. Call `lg_d3d12_create` once for that target configuration. The backend compiles its shaders with the system's `d3dcompiler_47.dll`.

1. After `lg_end_frame()`, wait for the GPU work from the previous use of your frame slot to finish. Call `lg_d3d12_prepare(ui, slot, commands)` on a direct command list before beginning any render pass. Continue if it returns 1.
2. Bind your render target and call `lg_d3d12_render(ui, slot, commands, width, height)` with the same list, slot and Loguia frame. Rebind your descriptor heaps and pipeline state before drawing more with that list. Call `lg_d3d12_discard(ui, slot)` if you drop the prepared recording.

For images, use `lg_d3d12_texture_create` to wrap a sampled 2D resource from the same device. The wrapper keeps a reference to the resource. Transition the resource to a pixel-shader-readable state before drawing. Wait for the relevant GPU work to finish before calling `lg_d3d12_texture_destroy` or `lg_d3d12_destroy`.

The [Direct3D 12 example](examples/d3d12_test.c) uses WARP to draw offscreen and checks readback while rotating through two frame slots.

### Using your own backend

Call `lg_get_draw_list()` after `lg_end_frame()`, while the context that built it is still selected. Submit each command in order. A command gives you the first index, index count, clip rectangle and texture handle to use. A null texture means the font atlas from `lg_get_font()`. Consume the draw list before starting another frame on that context, or copy the data you need.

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

Use `lg_radio` when the user can choose one option from a group, and `lg_toggle` for an on/off switch. `lg_spin_int` lets the user type a whole number or nudge it with the buttons or arrow keys. Use `lg_splitter` when the user should be able to resize two panes by dragging the divider. Put frequent actions together with `lg_begin_toolbar`, `lg_toolbar_button` and `lg_end_toolbar`.

### Rows, columns and long lists

Give each cell a fixed size in pixels or a share of the space left over. In this example the first column is 160 pixels wide and the other column fills the rest.

```c
const float columns[] = {160, 0};
if (lg_layout_begin("details", LG_HORIZONTAL, 0, 170, 2, columns, 8)) {
    if (lg_layout_next()) lg_text("Name");
    if (lg_layout_next()) lg_input_text("##name", name, sizeof name);
    lg_layout_end();
}
```

Use negative track sizes for different shares. A track of `-2` gets twice as much leftover space as `-1`. You can put another layout inside a cell.

For a long list, call `lg_list_view` with the row count, a selected index and a function that returns a row's label. The function only runs for rows that are on screen. If you need to draw each row yourself, `lg_virtual_list_begin` gives you the first visible index and the index just after the last visible one. Call `lg_virtual_list_row(index)` before drawing that row and finish with `lg_virtual_list_end`.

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

### Shaped text

For Arabic, Hebrew, ligatures and lines that mix writing directions, enable `LOGUIA_SHAPING` and link HarfBuzz and FriBidi. Load a TrueType or OpenType font that covers the characters you need, then call `lg_shaped_label(text, LG_TEXT_AUTO)`. For custom drawing, measure and paint the line with `lg_shaped_text_width` and `lg_draw_shaped_text`. Use `LG_TEXT_LTR` or `LG_TEXT_RTL` if you want to set the base direction yourself.

With shaping enabled, text fields and multiline editors handle mixed writing directions automatically. Left and Right follow the displayed text. Home and End go to the ends of the displayed row. Hold Shift while moving the caret, or drag with the mouse, to select text. A selection can highlight several pieces of a line, and copying preserves the original UTF-8 text order. Password fields keep their masked display.

### Input methods

Chinese, Japanese, Korean and every other language typed through an input method work in every text field. The word being composed shows at the caret, and the system's list of candidates opens next to it. With `LOGUIA_WINDOW` this is automatic on all systems: XIM on X11, text-input on Wayland, IMM on Windows, NSTextInputClient on macOS. With your own window code, pass the composing text to `lg_input_compose` and ask `lg_ime_rect` where the caret is.

### Keyboard

Tab and Shift+Tab move focus between widgets. Enter or Space activates the focused control. Left and Right adjust sliders and open or close tree nodes. Escape closes a popup. In text fields and editors, hold Shift while moving the caret to select text. Ctrl+A selects all, Ctrl+C copies, Ctrl+X cuts and Ctrl+V pastes. Ctrl+Z undoes a change and Ctrl+Y redoes it. Use Command for these shortcuts on macOS.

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

With `LOGUIA_WINDOW`, the same code drags between programs through XDND on X11, the compositor's data device on Wayland, OLE on Windows, or AppKit on macOS. On macOS, plain text uses the native string type, and files and links travel as URLs. Loguia apps can also exchange their own MIME types. A drag can be a copy or a move, and Escape cancels it. With window code of your own, `lg_input_drag_enter`, `lg_drop_wanted` and `lg_input_drop` bring drags in, and `lg_drag_types`, `lg_drag_data` and `lg_drag_outside_done` take them out.

### Accessibility

Loguia builds a tree of widgets with their names, roles, values and locations. With `LOGUIA_WINDOW`, Linux and BSD share that tree through AT-SPI, macOS through NSAccessibility, and Windows through UI Automation. A screen reader can use it to move focus, press buttons, toggle checkboxes, adjust sliders and edit text fields.

On Windows, the bridge starts when Narrator or another UI Automation client asks for the tree. Windows clients can read and select ranges in text fields and editors. Password fields report that they are password fields and keep their contents private. On macOS, the bridge also starts when VoiceOver or Switch Control is running.

Set `LOGUIA_ACCESSIBILITY=1` to start the bridge when the window opens, or `LOGUIA_ACCESSIBILITY=0` to turn it off. Define `LOGUIA_NO_UIA` to build without the Windows bridge.

- **Names come from the labels you already wrote.** `lg_tooltip` text becomes the description; menu shortcuts are read out with their item.
- **Your own widgets**: after drawing one, `lg_access_item(LG_ROLE_BUTTON, "Play", LG_ACCESS_FOCUSABLE)` describes it, `lg_access_value` gives a slider's numbers, `lg_access_add` describes a part at any place, and `lg_access_begin_group` / `lg_access_end_group` put parts inside one another.
- **Saying something**: `lg_announce("Saved", 0)` is read out without moving focus; 1 interrupts.
- **AT-SPI with your own window.** On Linux and BSD, call `lg_atspi_open` and watch `lg_atspi_fd()` alongside your window events. Call `lg_atspi_read()` when it is readable and draw a frame if it returns 1. Call `lg_atspi_frame()` after each `lg_end_frame()`.
- **Your own bridge or test.** Enable the tree with `lg_access_enable(1)` and read it with `lg_access_nodes()` after `lg_end_frame()`. Use `lg_access_do()` to queue an action for the next frame and `lg_access_select_text()` to select a range by character offset.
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

### Animation

Use `lg_anim` when you want a value to ease toward a target, such as a highlight fading in. Use `lg_animate` when you want to choose the easing curve and how long it takes.

```c
static lg_animation panel = {0};
float height = lg_animate(&panel, expanded ? 200 : 32, 0.18f, LG_EASE_IN_OUT);
```

Changing the target mid-animation starts from the value on screen. Both functions ask for another frame while the value is moving and follow Loguia's reduced-motion setting.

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

Use `loguia.h` for Lua too. Define `LOGUIA_LUA` next to `LOGUIA_IMPLEMENTATION`, and build with Lua 5.4's headers and library. If you're updating a project that used `loguia_lua.h`, replace that include and `LOGUIA_LUA_IMPLEMENTATION` with this setup.

```c
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_LUA
#include "loguia.h"
```

Use `lg_lua_open(bytes)` for a script that paints a theme, or `lg_lua_open_app(bytes)` for a script that builds and runs an interface. `lg_lua_run` loads the source. Both kinds of script have a memory limit and an instruction budget, and run in a sandbox. The budget counts Lua instructions, not time: one call into a library function, such as a badly backtracking `string.find` or `string.rep` of an empty string a huge number of times, can still stall the host. Do not rely on it to run hostile scripts.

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

Edit files in `src/` and let the join tool rebuild `loguia.h`.

| Path | What you'll find there |
|---|---|
| `src/header/` | The public C API |
| `src/core/` | Draw lists, layout, widgets, input and accessibility data |
| `src/drawing/` | Drawing backends for software, OpenGL, Vulkan, Metal and Direct3D |
| `src/modules/` | Optional features such as Lua and shaped text |
| `src/window/` | Native window code for each platform |
| `src/loguia.h` | The order in which the source files are joined |

Run these commands from the Loguia directory.

```sh
cc tools/join.c -o join
./join
./join --check

cd examples
mkdir -p out
cc -std=c99 -Wall -Wextra -pedantic -Werror -fsanitize=address,undefined headless.c -o headless
./headless out
```

The test prints `all checks passed` on success. To test Lua and bidirectional editing from the same directory, build the headless test with the corresponding module enabled. Change the font path if DejaVu Sans is installed elsewhere.

```sh
cc -std=c99 -DLOGUIA_TEST_LUA $(pkg-config --cflags lua5.4) headless.c -o headless_lua $(pkg-config --libs lua5.4)
./headless_lua out

cc -std=c99 -DLOGUIA_TEST_SHAPING $(pkg-config --cflags harfbuzz fribidi) headless.c -o headless_shaping $(pkg-config --libs harfbuzz fribidi)
./headless_shaping out /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

The platform jobs also check offscreen drawing and native accessibility. The drawing tests cover OpenGL and Vulkan on Linux, Metal on macOS, and Direct3D 11 and 12 with WARP on Windows. The Metal test builds on macOS and runs its pixel checks when a Metal device is available. The [CI workflow](.github/workflows/ci.yml) has the build and run commands for each platform.

[ARCHITECTURE.md](ARCHITECTURE.md) explains how the parts fit together.

While editing, you can include `src/loguia.h` to compile the source files directly. The generated header labels each section with its source path.

## Licence

Apache License 2.0, see [LICENSE](LICENSE). The built-in font is JetBrains Mono, under the SIL Open Font License 1.1.
