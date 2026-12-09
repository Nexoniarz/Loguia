# Loguia API reference

This reference covers the public C API in `loguia.h` and the two style packs. For an introduction and a complete first program, start with the [README](README.md).

- [Setup and build options](#setup-and-build-options)
- [Contexts, frames and animation](#contexts-frames-and-animation)
- [Input and clipboard](#input-and-clipboard)
- [Style and fonts](#style-and-fonts)
- [Windows, menus and tables](#windows-menus-and-tables)
- [Layout and widget IDs](#layout-and-widget-ids)
- [Widgets and text editing](#widgets-and-text-editing)
- [Custom widgets and draw lists](#custom-widgets-and-draw-lists)
- [Drawing backends](#drawing-backends)
- [Native windows and GLFW](#native-windows-and-glfw)
- [Drag and drop](#drag-and-drop)
- [Accessibility](#accessibility)
- [Retained widget trees](#retained-widget-trees)
- [Types and constants](#types-and-constants)

## Setup and build options

Define `LOGUIA_IMPLEMENTATION` before including `loguia.h` in one C or C++ translation unit. Include the same header in files that call the API. Bindings for other languages can use the public C interface. Check `LOGUIA_VERSION` in the header for the version being compiled.

Define these optional modules in the implementation file before including the header. Define `LOGUIA_VULKAN`, `LOGUIA_D3D11` or `LOGUIA_D3D12` in callers that need the corresponding native API declarations as well.

| Define | Enables and requires |
| --- | --- |
| `LOGUIA_WINDOW` | One native window, input, clipboard, accessibility and software presentation. See the [platform build commands](README.md#a-whole-program). |
| `LOGUIA_WAYLAND` | Native Wayland in the window module. Link Wayland client and xkbcommon libraries. The fallback uses X11 when enabled. |
| `LOGUIA_GLFW` | Input, clipboard, timing and scaling from an app-owned GLFW window. Link GLFW. |
| `LOGUIA_SOFTWARE` | Software drawing into an RGBA buffer. The window module enables it automatically. |
| `LOGUIA_GL` | OpenGL 1.1 compatibility drawing. Use the platform's OpenGL headers and library. |
| `LOGUIA_GL3` | OpenGL 3.3 core or OpenGL ES 3.0 drawing. Supply a function loader. |
| `LOGUIA_VULKAN` | Vulkan drawing. Use Vulkan 1.3 or newer headers and link the Vulkan loader. |
| `LOGUIA_METAL` | Metal drawing. Link Foundation and Metal. |
| `LOGUIA_D3D11`, `LOGUIA_D3D12` | Direct3D drawing on Windows. Use the corresponding SDK headers and the system shader compiler DLL. |
| `LOGUIA_ATSPI` | AT-SPI on Linux and BSD. Enabled by default with the native window module on those platforms. |
| `LOGUIA_SHAPING` | Shaped labels and bidirectional editing. Link HarfBuzz and FriBidi. |

| Build setting | Effect |
| --- | --- |
| `LOGUIA_STATIC` | Gives the implementation internal linkage. Define it before the first include in the file that contains the implementation. |
| `LOGUIA_MALLOC(n)`, `LOGUIA_REALLOC(p, n)`, `LOGUIA_FREE(p)` | Supply all three together to use your own allocator. The defaults are the C library allocation functions. |
| `LOGUIA_ASSERT(x)` | Replaces the default C assertion. |
| `LOGUIA_NO_DEFAULT_FONT` | Omits the built-in font. Set a font before drawing. |
| `LOGUIA_NO_FONT_2X` | Omits the double-size copy of the built-in font. |
| `LOGUIA_PNG` | Adds `lg_png_decode(data, size, &w, &h)`, which turns a PNG file in memory into RGBA bytes (free with `lg_png_free`); interlaced files are not read. |
| `LOGUIA_NO_STDIO` | Omits `lg_textf` and `lg_font_load_file`. |
| `LOGUIA_NO_X11` | Omits the native window module's X11 path. |
| `LOGUIA_NO_ATSPI` | Suppresses the native window module's automatic AT-SPI inclusion. |
| `LOGUIA_NO_UIA` | Omits the Windows UI Automation bridge. |
| `LOGUIA_GL_HEADER` | Overrides the header included by the compatibility OpenGL module. |
| `LOGUIA_MAX_BOXES` | Remembered windows and panels. Default 64. |
| `LOGUIA_STATE_SLOTS` | Remembered widget state slots. Default 1024. Use a power of two. |
| `LOGUIA_ID_STACK`, `LOGUIA_CLIP_STACK` | Limits for nested IDs and clips. Default 32 each. |
| `LOGUIA_MAX_POPUPS`, `LOGUIA_MAX_LAYOUTS` | Limits for nested popups and layouts. Defaults 4 and 8. |
| `LOGUIA_MAX_COLUMNS` | Table columns or layout tracks. Default 16. |
| `LOGUIA_MAX_DOCKS` | Dock layout nodes. Default 32. |
| `LOGUIA_DRAG_TYPES` | Number of types a drag can offer. Default 8. |
| `LOGUIA_UNDO_LEVELS` | Text undo history limit. Default 64. |

## Contexts, frames and animation

For an app-owned window, initialize Loguia, feed input, begin a frame, describe all visible widgets, then end and draw the frame. Pass elapsed time in seconds and a positive size in layout units. Keep the same context selected from input through drawing. Use the [native window loop](#native-windows-and-glfw) for built-in presentation.

All coordinates use an origin at the top left. Text is UTF-8. Colours use `0xRRGGBBAA`, with alpha in the low byte. Many calls mean “return 1 if it happened this frame.” Use the documented bit flags for text and retained events.

| Signature | What it does |
| --- | --- |
| `lg_context *lg_context_create(void)` | Allocates and initializes an independent context. Returns `NULL` on allocation failure. |
| `lg_context *lg_context_get(void)` | Returns the selected context. |
| `lg_context *lg_context_set(lg_context *ctx)` | Selects a context and returns the previous context. Pass `NULL` to select the original context. |
| `int lg_context_destroy(lg_context *ctx)` | Frees an allocated context. Returns 1 on success. A context with an open frame, a native window or a compatibility OpenGL font texture cannot be destroyed yet. The original context is permanent. |
| `void lg_init(void)` | Initializes the selected context for use with an app-owned loop. |
| `void lg_shutdown(void)` | Releases the selected context's resources. Use `lg_context_destroy` to free the context object itself. |
| `void lg_begin_frame(float width, float height, float dt)` | Starts a frame with layout width and height and elapsed time `dt` in seconds. |
| `void lg_end_frame(void)` | Finishes the frame and makes its draw list and accessibility snapshot available. |
| `double lg_time(void)` | Returns the accumulated frame time in seconds. |
| `void lg_request_frame(void)` | Requests another frame when visual state changes without input. |
| `int lg_wants_frame(void)` | After ending a frame, returns whether another frame is needed without waiting for input. |
| `float lg_anim(const char *id, float target, float seconds)` | Eases a value toward a target using a string ID and a time in seconds. Starts at the target the first time that ID is seen. |
| `float lg_spring(const char *id, float from, float target, float seconds, float damping)` | A value on a damped spring: overshoots, settles, and keeps its speed when retargeted. Starts at `from` the first time. Damping 0.6 overshoots about 9 %, 1 not at all. |
| `void lg_effect_begin(void)` / `void lg_effect_end(float x, float y, float scale_x, float scale_y, float opacity)` | Scales (around x, y) and fades what is drawn between them. Picture only: hit testing and clipping do not move. |
| `void lg_set_mouse_cursor(int shape)` / `int lg_mouse_cursor(void)` | `LG_CURSOR_ARROW`, `_TEXT` or `_HAND` for this frame; text fields ask for `_TEXT` themselves. Shown by the X11 and Win32 windows. |
| `int lg_font_set_axis(lg_font *font, const char *tag, float value)` | Moves one axis of a variable font (`"wght"`, `"wdth"`, `"opsz"`, ...). TrueType outlines; CFF2 fonts stay at their default. Returns 0 when there is no such axis. |
| `int lg_font_axis(const lg_font *font, const char *tag, float *min, float *def, float *max)` | The ends and usual value of an axis. Returns 0 when there is no such axis. |
| `lg_draw_corners` / `lg_draw_corners_outline` | A rectangle with its own radius at each corner. |
| `void lg_draw_polyline_colors(const float *points, const unsigned int *rgba, int count, float thickness)` | A line with a colour at each point, blended along it. |
| `float lg_ease(float progress, int curve)` | Maps progress through an `LG_EASE_*` curve. |
| `float lg_animate(lg_animation *animation, float target, float seconds, int curve)` | Updates a caller-owned animation and returns its current value. Start with a zeroed `lg_animation` and keep one per animated property. |

## Input and clipboard

For a custom host, send events before `lg_begin_frame`. Send printable text as Unicode code points and send navigation or shortcut keys through `lg_input_key`. Mouse button numbers are 0 for left, 1 for right and 2 for middle.

| Signature | What it does |
| --- | --- |
| `void lg_input_mouse_pos(float x, float y)` | Sets the mouse position in the same logical coordinates used for layout. |
| `void lg_input_mouse_button(int button, int down)` | Reports a mouse button press or release using `down` equal to 1 or 0. |
| `void lg_input_scroll(float dx, float dy)` | Adds vertical wheel movement. Positive `dy` is up. The core currently ignores `dx`. |
| `void lg_input_key(int key, int down)` | Reports a key press, repeat or release using an `LG_KEY_*` code. |
| `void lg_input_char(unsigned int codepoint)` | Adds one committed Unicode code point to the input for the frame. |
| `void lg_input_compose(const char *text, int caret)` | Sets UTF-8 preedit text and the caret's byte offset. Pass `NULL` or an empty string when composition ends. |
| `int lg_ime_rect(float *x, float *y, float *w, float *h)` | Returns 1 and writes the edit caret rectangle when available. Convert it to the host's candidate-window coordinates. |
| `void lg_set_clipboard(const char *(*get)(void *user), void (*set)(void *user, const char *text), void *user)` | Installs UTF-8 clipboard read and write callbacks and their user pointer. Pass null callbacks to disconnect them. |
| `void lg_copy_text(const char *text)` | Puts text on the clipboard, for a Copy button. |
| `int lg_wants_mouse(void)` | Reports whether the interface is under the pointer or interacting with the mouse. |
| `int lg_wants_keyboard(void)` | Reports whether editing, keyboard navigation or an open popup wants keyboard input. |
| `int lg_key_down(int key)` | Reports whether an `LG_KEY_*` key is held. |
| `int lg_key_pressed(int key)` | 1 if the key was pressed since the last frame, even if already released. For shortcuts. |
| `void lg_set_keyboard_nav(int on)` | Enables or disables built-in keyboard navigation between widgets. |
| `void lg_mouse(float *x, float *y)` | Writes the current logical mouse position. |
| `float lg_mouse_wheel(void)` | Returns vertical wheel movement for this frame. Scroll containers can consume it. |
| `int lg_mouse_pressed(int button)` | Reports whether the given button was pressed this frame. |
| `int lg_mouse_released(int button)` | Reports whether the given button was released this frame. |
| `int lg_mouse_down(int button)` | Reports whether the given button is held. |

## Style and fonts

The selected context owns its style. A painter supplies the face of a supported control. Return 1 from the painter after drawing the face, or 0 to use the normal face. Loguia adds the label, value or icon where applicable.

| Signature | What it does |
| --- | --- |
| `lg_style *lg_get_style(void)` | Returns the selected context's editable `lg_style`. |
| `void lg_set_painter(lg_painter painter, void *user)` | Sets a painter and its user pointer. Pass `NULL` to return to the standard drawing. |
| `void lg_style_dark(void)` | Applies the built-in dark style. |
| `void lg_style_light(void)` | Applies the built-in light style. |
| `void lg_style_high_contrast(int dark)` | Applies a dark or light high-contrast style according to `dark`. |
| `void lg_set_color(int which, unsigned int rgba)` | Sets one style colour indexed by an `LG_COL_*` constant. |
| `unsigned int lg_rgba(int r, int g, int b, int a)` | Packs red, green, blue and alpha channels into an RGBA colour. |
| `unsigned int lg_mix(unsigned int a, unsigned int b, float amount)` | Interpolates two colours, including alpha. An amount of 0 gives `a` and 1 gives `b`. |
| `void lg_style_soft(int dark, unsigned int brand)` | Applies the Soft style. Include `styles/soft.h` after `loguia.h`. Pass 0 for the default brand colour. |
| `void lg_style_classic(int dark)` | Applies the Classic style. Include `styles/classic.h` after `loguia.h`. |
| `lg_font *lg_font_load(const void *data, int size, float pixels)` | Loads a TrueType or OpenType font from memory at the requested size. Returns `NULL` on failure. Keep the source bytes alive until the font is freed. |
| `lg_font *lg_font_load_file(const char *path, float pixels)` | Loads a font from a file and manages the file data for you. Available when stdio is enabled. |
| `void lg_font_free(lg_font *font)` | Frees a loaded font. Stop using it as a current font or fallback before freeing it. |
| `void lg_font_fallback(lg_font *font, lg_font *other)` | Adds a loaded fallback font for missing characters. Keep the fallback alive while linked. Pass `NULL` to remove it. |
| `void lg_set_font(const lg_font *font)` | Selects the font for subsequent text. The context borrows the font. |
| `const lg_font *lg_get_font(void)` | Returns the current font and its atlas details. A custom backend can use `version` to detect updated atlas pixels. |
| `float lg_text_width(const char *text)` | Returns the width of text using the current font and style scale. |
| `float lg_line_height(void)` | Returns the current text line height in layout units. |
| `void lg_set_pixel_scale(float scale)` | Sets the number of framebuffer pixels per layout unit for font rasterization and drawing. The window and GLFW modules set it automatically. |

Load a font with the scripts you need before using `LOGUIA_SHAPING`. The shaped drawing calls handle a single line and use `LG_TEXT_AUTO`, `LG_TEXT_LTR` or `LG_TEXT_RTL`. Measure and draw with the same direction. Text fields and editors pick up shaping automatically.

| Signature | What it does |
| --- | --- |
| `float lg_shaped_text_width(const char *text, int direction)` | Measures the first line of shaped UTF-8 text. |
| `void lg_draw_shaped_text(float x, float y, const char *text, int direction, unsigned int rgba)` | Draws the first line of shaped UTF-8 text at a position. |
| `void lg_shaped_label(const char *text, int direction)` | Reserves layout space and draws a single shaped line as a label. |

## Windows, menus and tables

These functions manage Loguia containers inside a frame. Call `lg_end` after every `lg_begin`, including when the window is hidden behind another dock tab. For popups and menus, call the matching end only when begin returns 1.

| Signature | What it does |
| --- | --- |
| `int lg_begin(const char *title, float x, float y, float w, float h, int flags)` | Begins a Loguia window with an initial rectangle and `LG_WINDOW_*` flags. A hidden dock tab returns 0. |
| `void lg_end(void)` | Ends the Loguia window opened by `lg_begin`. |
| `void lg_begin_panel(const char *name, float w, float h, int flags)` | Begins a scrolling panel inside the current container. Positive sizes are fixed, zero fills the available space and a negative size leaves that much space free. |
| `void lg_end_panel(void)` | Ends the current panel. |
| `float lg_scroll_y(void)` | How far the current panel or window is scrolled, in pixels. |
| `float lg_scroll_max_y(void)` | How far it could be scrolled when last drawn; 0 if everything fits. |
| `void lg_set_scroll_y(float y)` | Scrolls the current panel or window when it ends. Kept within the contents, so a very large number means "to the end". |
| `void lg_dock_window(const char *title, const char *next_to, int side, float share)` | Docks a window by title next to another titled window or against the screen when `next_to` is `NULL`. `share` is the fraction to take, with zero using the default. Use `LG_DOCK_NONE` to float it. |
| `void lg_dock_space(float *x, float *y, float *w, float *h)` | Writes the rectangle left by docked windows and the main menu bar. |
| `int lg_dock_save(char *buffer, int capacity)` | Writes saved dock and window geometry as text. Returns the required length excluding the terminator. The text fits when the result is less than `capacity`. |
| `void lg_dock_load(const char *text)` | Restores saved geometry. Call after initialization, before or between frames. |
| `void lg_open_popup(const char *name)` | Requests a named popup at the mouse position. |
| `void lg_open_popup_at(const char *name, float x, float y)` | Requests a popup at a particular top-left position. Loguia moves it as needed to fit the screen. |
| `int lg_begin_popup(const char *name)` | Begins the named popup if open and returns 1 when the body should be drawn. |
| `void lg_end_popup(void)` | Ends the open popup body. |
| `void lg_close_popup(void)` | Closes the popup whose body is being drawn. |
| `void lg_close_popups(void)` | Closes all open popups. |
| `void lg_tooltip(const char *text)` | Attaches a tooltip to the most recently drawn widget. |
| `int lg_begin_menu_bar(void)` | Opens a window's menu bar, or the main menu bar when called outside any window. Call it right after `lg_begin` for a window menu. |
| `void lg_end_menu_bar(void)` | Ends a menu bar when begin succeeded. |
| `int lg_begin_menu(const char *label)` | Adds a menu or submenu trigger. Returns 1 while its contents should be drawn. |
| `void lg_end_menu(void)` | Ends a menu when begin succeeded. |
| `int lg_menu_item(const char *label, const char *shortcut, int checked)` | Returns 1 when this menu item is selected. `shortcut` is display text, and `checked` draws a check mark. |
| `void lg_begin_table(const char *name, int columns, const float *widths, int flags)` | Begins a table with `LG_TABLE_*` flags. Widths are fixed when positive and share remaining width when zero. Use `NULL` for equal widths. |
| `void lg_table_next(void)` | Enters the next cell. Call before every cell, including the first. Rows advance automatically. |
| `void lg_end_table(void)` | Ends the table and continues the surrounding layout. |
| `int lg_table_sort(int *column, int *descending)` | Reads the selected sort column and descending flag inside a sortable table. Returns 0 until a sort is selected. The caller orders the rows. |

## Layout and widget IDs

Labels identify widgets within the current scope. Use `Open##left` and `Open##right` to display the same label while giving each widget a distinct ID. In loops, push a stable item ID so state follows the item through reordering.

| Signature | What it does |
| --- | --- |
| `void lg_same_line(void)` | Places the next widget to the right of the previous one. |
| `void lg_set_next_width(float w)` | Sets the next widget width using the same fixed, fill and remaining-space convention as panels. |
| `void lg_set_next_height(float h)` | Sets the next widget height in layout units. |
| `void lg_set_keyboard_focus_here(void)` | Moves keyboard focus to the next widget. Call when focus should change. |
| `void lg_set_cursor(float x, float y)` | Sets the screen coordinates of the next item and resumes layout from that position. |
| `void lg_spacing(float height)` | Adds vertical space in the current layout. |
| `void lg_indent(float w)` | Indents subsequent items. Pass zero to use the style's indent. |
| `void lg_unindent(float w)` | Removes an indent. Pass zero to use the style's indent. |
| `void lg_separator(void)` | Adds a visual divider in the layout. |
| `float lg_available_width(void)` | Returns the current horizontal space available for placing a widget. |
| `int lg_layout_split(lg_rect area, int axis, int count, const float *tracks, float gap, lg_rect *cells)` | Divides an area into `count` cells along `LG_HORIZONTAL` or `LG_VERTICAL`. Positive tracks are fixed, zero has weight 1 and negative tracks use their absolute value as a weight. Use `NULL` for equal shares. Returns 1 on success. |
| `int lg_layout_begin(const char *id, int axis, float w, float h, int count, const float *tracks, float gap)` | Reserves an area for nested cells in a window or panel. Uses the same track rules as `lg_layout_split`. Call `lg_layout_end` after success. |
| `int lg_layout_next(void)` | Moves into the next clipped cell and returns 1 while cells remain. |
| `void lg_layout_end(void)` | Ends the grid and resumes its parent layout. |
| `void lg_push_id(int n)` | Adds an integer to the current widget ID scope. |
| `void lg_push_id_str(const char *s)` | Adds a string to the current widget ID scope. |
| `void lg_pop_id(void)` | Removes the most recent ID scope. |

## Widgets and text editing

Pass mutable state for controls that edit a value. Text buffers hold null-terminated UTF-8, and their capacity includes the terminator. Use `LG_INPUT_CHANGED` and `LG_INPUT_ENTER` to read single-line events. With optional shaping, horizontal movement follows visual order and clipboard text is kept in logical order.

| Signature | What it does |
| --- | --- |
| `void lg_text(const char *text)` | Adds a plain label. Newlines make separate lines. |
| `void lg_text_colored(unsigned int rgba, const char *text)` | Adds a label in the requested colour. |
| `void lg_text_wrapped(const char *text)` | Adds a label wrapped to the available width. |
| `void lg_textf(const char *fmt, ...)` | Formats a label like `printf`. Available when stdio is enabled. |
| `int lg_button(const char *label)` | Returns 1 when the button is activated. |
| `int lg_checkbox(const char *label, int *value)` | Toggles an integer boolean and returns 1 when it changes. |
| `int lg_radio(const char *label, int *selection, int choice)` | Sets the shared selection to this radio button's `choice` when picked. Returns 1 on a selection change. |
| `int lg_toggle(const char *label, int *value)` | Draws an on/off switch and returns 1 when the integer boolean changes. |
| `int lg_spin_int(const char *label, int *value, int min, int max, int step)` | Edits an integer between `min` and `max`. The buttons and arrows change it by `step`. Returns 1 on change. |
| `int lg_splitter(const char *id, lg_rect area, int axis, float *first_size, float first_min, float second_min, lg_rect *first, lg_rect *second)` | Draws a draggable divider in `area`. Updates `first_size` along the selected axis, respects pane minimums where space permits and returns 1 when the size changes. Either output rectangle may be null. |
| `void lg_begin_toolbar(const char *name)` | Starts a toolbar group and ID scope inside a container. |
| `int lg_toolbar_button(const char *label)` | Adds a toolbar button and positions the next item on the same row. Returns 1 when activated. |
| `void lg_toolbar_separator(void)` | Adds a vertical toolbar divider. |
| `void lg_end_toolbar(void)` | Ends the toolbar and resumes the surrounding layout. |
| `int lg_virtual_list_begin(const char *name, int count, float row_height, float w, float h, int *first, int *end)` | Begins a scrolling area with fixed-height rows. On success writes a half-open range `[first, end)` of rows to draw. Include row spacing in `row_height`. |
| `void lg_virtual_list_row(int row)` | Positions the cursor at the specified visible row. Call before drawing that row. |
| `void lg_virtual_list_end(void)` | Ends a virtual list after a successful begin. |
| `int lg_list_view(const char *name, int count, int *selected, lg_list_text text, void *user, float w, float h)` | Draws a single-selection list using a callback for visible row labels. A selection of `-1` means none. Returns 1 on a selection change. |
| `int lg_slider(const char *label, float *value, float lo, float hi)` | Edits a float in the supplied range. Clicking its numeric value or using Enter opens direct entry. Returns 1 on change. |
| `int lg_slider_int(const char *label, int *value, int lo, int hi)` | Edits an integer with the same slider interaction. Returns 1 on change. |
| `int lg_input_text(const char *label, char *buffer, int capacity)` | Edits one line and returns `LG_INPUT_*` event bits. |
| `void lg_set_next_edit_flags(int flags)` | Applies `LG_EDIT_*` flags to the next text field only. |
| `void lg_set_edit_menu_words(const char *const words[6])` | Localizes Undo, Cut, Copy, Paste, Delete and Select all, in that order. Keep the array and strings alive while in use. Pass `NULL` to restore English. |
| `int lg_input_text_hint(const char *label, const char *hint, char *buffer, int capacity)` | Edits one line and shows a hint while the field is empty. Returns `LG_INPUT_*` bits. |
| `int lg_input_password(const char *label, const char *hint, char *buffer, int capacity)` | Edits a masked single line with an optional hint. Disables copy, cut and password undo snapshots. Returns `LG_INPUT_*` bits. The caller retains the original buffer. |
| `int lg_input_text_multiline(const char *label, char *buffer, int capacity, float w, float h, int flags)` | Edits multiple lines with the supplied dimensions and `LG_EDIT_*` flags. Returns `LG_INPUT_CHANGED` when the buffer changes, and `LG_INPUT_ENTER` on Enter with `LG_EDIT_ENTER_SUBMITS`. |
| `int lg_combo(const char *label, int *current, const char *const *items, int count)` | Shows a drop-down with a supplied array of choices and updates the current index. Returns 1 when the choice changes. |
| `int lg_begin_combo(const char *label, const char *preview)` | Opens a drop-down for custom contents. Use `lg_end_popup` after a successful begin. |
| `int lg_tabs(const char *name, const char *const *labels, int count, int *current)` | Draws a tab bar and updates the selected index. Returns 1 when the selection changes. Draw the selected tab's body separately. |
| `int lg_selectable(const char *label, int selected)` | Draws a selectable row from caller-owned selected state. Returns 1 when activated. |
| `void lg_progress(float fraction, const char *text)` | Draws a progress bar with a fraction from 0 to 1 and optional display text. |
| `int lg_header(const char *label, int default_open)` | Draws a collapsible header and returns 1 while its section is open. |
| `void lg_image(void *texture, float w, float h)` | Places an image widget in the layout. Use the texture handle expected by the drawing backend. |
| `int lg_tree_begin(const char *label, int flags)` | Draws a disclosure row and returns 1 when children should be drawn. A leaf returns 0. |
| `void lg_tree_end(void)` | Ends the child scope of an open tree node. |
| `int lg_item_hovered(void)` | Reports whether the most recent widget is under the pointer. |
| `int lg_item_clicked(void)` | Reports whether the mouse button went down on the most recent widget this frame. |
| `int lg_item_active(void)` | Reports whether the most recent widget is held or dragged. |
| `int lg_item_focused(void)` | Reports whether the most recent widget has text input focus. |
| `void lg_item_rect(float *x, float *y, float *w, float *h)` | Writes the most recent widget's logical screen rectangle. |

## Custom widgets and draw lists

A custom widget can reserve space with `lg_reserve`, process interaction with `lg_interact`, and draw using the functions below. The drawing calls use absolute logical coordinates and respect the current clip. See [Accessibility](#accessibility) to name custom controls and report their roles.

| Signature | What it does |
| --- | --- |
| `void lg_reserve(float w, float h, float *x, float *y)` | Reserves an item-sized rectangle in the current layout and writes its origin. |
| `int lg_interact(const char *name, float x, float y, float w, float h)` | Makes a named rectangle interactive and returns 1 when activated. |
| `void lg_draw_rect(float x, float y, float w, float h, unsigned int rgba)` | Fills an axis-aligned rectangle. |
| `void lg_draw_rounded(float x, float y, float w, float h, float radius, unsigned int rgba)` | Fills a rounded rectangle of the given radius. |
| `void lg_draw_outline(float x, float y, float w, float h, float thickness, unsigned int rgba)` | Draws a rectangular border of the supplied thickness. |
| `void lg_draw_rounded_outline(float x, float y, float w, float h, float radius, float thickness, unsigned int rgba)` | Draws a rounded border inside the supplied rectangle. |
| `void lg_push_clip(float x, float y, float w, float h)` | Intersects a new clip rectangle with the current clip. |
| `void lg_pop_clip(void)` | Restores the previous clip. |
| `void lg_draw_line(float x0, float y0, float x1, float y1, float thickness, unsigned int rgba)` | Draws a stroke between two points. |
| `void lg_draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int rgba)` | Fills a triangle. |
| `void lg_draw_circle(float cx, float cy, float radius, unsigned int rgba)` | Fills a circle from its centre and radius. |
| `void lg_draw_arc(float cx, float cy, float radius, float from, float to, float thickness, unsigned int rgba)` | Strokes a circular arc. Angles are degrees clockwise from the right, with 90 pointing down. |
| `void lg_draw_polyline(const float *points, int count, float thickness, unsigned int rgba)` | Draws an open stroke through `count` pairs of x and y coordinates. |
| `void lg_draw_gradient(float x, float y, float w, float h, unsigned int top, unsigned int bottom)` | Fills a rectangle with a vertical colour gradient. |
| `void lg_draw_rounded_gradient(float x, float y, float w, float h, float radius, unsigned int top, unsigned int bottom)` | Fills a rounded rectangle with a vertical colour gradient. |
| `void lg_draw_shadow(float x, float y, float w, float h, float radius, float size, unsigned int rgba)` | Draws a soft shadow extending around a box. Draw it before the box itself. |
| `void lg_draw_text(float x, float y, const char *text, unsigned int rgba)` | Draws text at an explicit position without placing a widget. |
| `void lg_draw_image(void *texture, float x, float y, float w, float h, unsigned int rgba)` | Draws a backend texture at an explicit rectangle with an RGBA tint. White preserves the source colours. |
| `int lg_overlay_rect(float *x, float *y, float *w, float *h)` | Writes the bounds of floating overlays drawn this frame and returns 1 when present. |
| `const lg_draw_list *lg_get_draw_list(void)` | Returns the selected context's draw list after `lg_end_frame`. Consume it before starting another frame there, or copy what you need. |

A draw list contains vertices, triangle indices and ordered commands. Draw each command's index range with its clip rectangle and texture. A null texture refers to the font atlas from `lg_get_font`. Preserve command order so layers and alpha blending work correctly. See [Drawing](README.md#drawing) for framebuffer scaling.

## Drawing backends

Pass the target size in framebuffer pixels. Images use a native handle for the selected backend. Keep the handle and its resources alive while the drawing operation uses them. For the explicit backends, finish preparing and recording a Loguia frame before starting a new frame on that context.

### Software and OpenGL

For software drawing, use tightly packed RGBA rows and fill the destination with your background before calling the backend. For OpenGL, make the correct context current and bind the target framebuffer. Pass an `lg_soft_image *` for software or a GL texture name carried as `(void *)(uintptr_t)texture` for either GL backend.

| Signature | What it does |
| --- | --- |
| `void lg_soft_render(unsigned char *rgba, int w, int h)` | Blends the current draw list over a caller-owned RGBA pixel buffer. |
| `void lg_gl_init(void)` | Creates or uploads the font texture for compatibility OpenGL. The render call also initializes it on demand. |
| `void lg_gl_render(int framebuffer_w, int framebuffer_h)` | Draws with the OpenGL 1.1 compatibility module. |
| `void lg_gl_shutdown(void)` | Deletes the selected context's compatibility OpenGL font texture. Call while its GL context is current. |
| `lg_gl3 *lg_gl3_create(lg_gl3_load load, int embedded_gl)` | Creates the core OpenGL or OpenGL ES backend with the supplied function loader. Set `embedded_gl` to 0 for OpenGL 3.3 core or 1 for OpenGL ES 3.0. Returns `NULL` on failure. |
| `void lg_gl3_render(lg_gl3 *renderer, int framebuffer_w, int framebuffer_h)` | Draws through the supplied OpenGL backend into the bound framebuffer. |
| `void lg_gl3_destroy(lg_gl3 *renderer)` | Releases the backend. Call while its GL context is current. |

### Vulkan

Supply a render pass and subpass, or use dynamic rendering with the feature enabled on your device. Match the target's formats and sample count. Use a graphics command buffer. Wait for the previous use of a slot to complete before preparing that slot again.

| Signature | What it does |
| --- | --- |
| `lg_vk *lg_vk_create(const lg_vk_info *info)` | Creates the backend and its frame slots from `lg_vk_info`. Returns `NULL` on failure. |
| `VkResult lg_vk_prepare(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer)` | Records font uploads and stages geometry after `lg_end_frame` and outside the render pass. Returns a `VkResult`. Draw after `VK_SUCCESS`. |
| `void lg_vk_render(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer, int framebuffer_w, int framebuffer_h)` | Records drawing inside the compatible pass with the same slot and command buffer used to prepare the current frame. |
| `void lg_vk_discard(lg_vk *renderer, unsigned int slot)` | Invalidates the slot after abandoning a prepared recording without submission. |
| `lg_vk_texture *lg_vk_texture_create(lg_vk *renderer, VkImageView view, VkSampler sampler, VkImageLayout layout)` | Wraps a sampled image view and its layout for use as a Loguia image. A null sampler uses Loguia's linear sampler. Returns `NULL` on failure. The app owns the image, view and optional sampler. |
| `void lg_vk_texture_destroy(lg_vk *renderer, lg_vk_texture *texture)` | Releases the image binding after its GPU work completes. |
| `void lg_vk_destroy(lg_vk *renderer)` | Releases the backend after its GPU work completes. |

### Metal

Supply an app-owned `MTLDevice` and an `MTLRenderCommandEncoder`. Match target formats and sample count. Use command buffers that retain their resources. For images, pass an `MTLTexture` as an opaque pointer. Objective-C callers using ARC can use `(__bridge void *)`.

| Signature | What it does |
| --- | --- |
| `lg_metal *lg_metal_create(void *device, lg_metal_target target)` | Creates the backend using the given Metal device and target configuration. Returns `NULL` on failure. |
| `int lg_metal_render(lg_metal *renderer, void *encoder, int framebuffer_w, int framebuffer_h)` | Encodes drawing on the supplied encoder. Returns 1 on success. Set up your own desired encoder state before adding more drawing. |
| `void lg_metal_destroy(lg_metal *renderer)` | Releases the backend. |

### Direct3D 11

Use feature level 10.0 or above. Bind the render target on the supplied context before drawing. Use an `ID3D11ShaderResourceView *` for images.

| Signature | What it does |
| --- | --- |
| `lg_d3d11 *lg_d3d11_create(ID3D11Device *device)` | Creates the backend from a Direct3D 11 device. Returns `NULL` on failure. |
| `int lg_d3d11_render(lg_d3d11 *renderer, ID3D11DeviceContext *context, int framebuffer_w, int framebuffer_h)` | Draws into the bound target and returns 1 on success. Rebind the pipeline state before drawing more with the same device context. |
| `void lg_d3d11_destroy(lg_d3d11 *renderer)` | Releases the backend. |

### Direct3D 12

Use a direct command list and one frame slot per outstanding frame. Reuse a slot after its fence signals. Match the pipeline configuration to the bound target and optional depth attachment.

| Signature | What it does |
| --- | --- |
| `lg_d3d12 *lg_d3d12_create(const lg_d3d12_info *info)` | Creates the backend and frame slots from `lg_d3d12_info`. Returns `NULL` on failure. |
| `int lg_d3d12_prepare(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands)` | Stages geometry and records font uploads after `lg_end_frame` and before any render pass. Returns 1 on success. |
| `void lg_d3d12_render(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands, int framebuffer_w, int framebuffer_h)` | Records drawing with the prepared list and slot after the app binds the render target. Rebind your descriptor heaps and pipeline state before drawing more. |
| `void lg_d3d12_discard(lg_d3d12 *renderer, unsigned int slot)` | Invalidates a slot after dropping its prepared recording without submitting it. |
| `lg_d3d12_texture *lg_d3d12_texture_create(lg_d3d12 *renderer, ID3D12Resource *image, const D3D12_SHADER_RESOURCE_VIEW_DESC *view)` | Wraps a 2D resource from the same device and retains a reference to it. Pass `NULL` for the default view. Use a pixel-shader-readable resource state when drawing. Returns `NULL` on failure. |
| `void lg_d3d12_texture_destroy(lg_d3d12 *renderer, lg_d3d12_texture *texture)` | Releases the texture binding and resource reference after the GPU finishes using them. |
| `void lg_d3d12_destroy(lg_d3d12 *renderer)` | Releases the backend after the GPU finishes using it. |

## Native windows and GLFW

The native window module opens one platform window. Its frame calls handle events and present a software-rendered frame. Use GLFW when the app already owns a GLFW window and handles its graphics context and presentation.

| Signature | What it does |
| --- | --- |
| `void lg_window_fixed_size(int fixed)` | Chooses whether the next native window can be resized. Set it before opening the window. |
| `void lg_window_panel(int edge, int x, int y, int reserve)` | Before opening: a dock or bar window at a screen edge, on every desktop, with `reserve` pixels kept free of other windows (X11). |
| `void lg_window_watch_fd(int fd)`, `int lg_window_focused(void)` | Wake the frame loop when another descriptor (a second X connection, a socket) is readable (X11); whether the window has the keyboard focus. |
| `void lg_window_set_rect(int x, int y, int w, int h)`, `int lg_window_screen_size(int *w, int *h)` | Move and resize the open window (a panel keeps its strip in step); the screen size. Not on Wayland. |
| `void lg_window_borderless(int)`, `int lg_window_is_borderless(void)` | A window whose title bar the program draws (X11, Windows). Ask before opening. |
| `void lg_window_drag(int)`, `lg_window_minimize`, `lg_window_toggle_maximize`, `lg_window_quit` | What that title bar needs: move or resize (`LG_EDGE_*`), minimize, maximize, close. |
| `void lg_window_icon(const unsigned char *rgba, int w, int h)` | The window's picture in task bars (X11 and Windows). |
| `const void *lg_window_clipboard_picture(int *size)` | A copied picture as PNG or BMP file bytes, or NULL. |
| `const char *lg_window_renderer(void)` | `"opengl"` or `"software"`: what the window draws with. OpenGL needs `LOGUIA_GL3` defined with `LOGUIA_WINDOW`. |
| `int lg_window_open(const char *title, int width, int height)` | Opens a native window and initializes Loguia. Returns 1 on success. |
| `int lg_window_begin_frame(void)` | Processes events and starts the next frame. It can wait while idle and returns 0 when the window closes. |
| `void lg_window_end_frame(unsigned int background_rgba)` | Ends the frame, draws over the specified background colour and presents it. |
| `void *lg_window_texture(void *texture, const unsigned char *rgba, int w, int h)` | Makes (from `NULL`) or replaces a texture from RGBA pixels, for `lg_image` and `lg_draw_image` in this window with either renderer. The pixels are copied. |
| `void lg_window_texture_free(void *texture)` | Frees it, once no frame that drew it is still being built. |
| `int lg_typed(unsigned int *out, int max)` | This frame's characters, control ones too, for a widget of your own such as a terminal. |
| `int lg_ctrl_pressed(int key)` | Ctrl was held when the key went down this frame, even if both are up again. |
| `void lg_text_pictures(lg_picture_fn fn, void *user)` | Pictures in place of characters, such as colour emoji. |
| `int lg_draw_box_char(unsigned int cp, float x, float y, float w, float h, unsigned int rgba)` | Box drawing, blocks and braille as shapes filling a cell. |
| `const char *lg_clipboard_text(void)` | What there is to paste. |
| `void lg_window_close(void)` | Releases the native window and its Loguia state. |
| `void lg_glfw_init(struct GLFWwindow *window)` | Attaches a GLFW window to the selected Loguia context and installs input callbacks. |
| `void lg_glfw_begin_frame(void)` | Begins a frame using the attached GLFW window's size, scale and timing. Use the usual `lg_end_frame`, draw and present afterward. |

## Drag and drop

A source advertises payload types, normally MIME strings such as `text/plain` and `text/uri-list`. Offer the preferred type first. Targets can see that a type is offered before drop delivery. Act on a payload when its `dropped` field is set and copy the data if you need it after delivery. Use `LG_DROP_COPY` and `LG_DROP_MOVE` to distinguish copies from moves.

| Signature | What it does |
| --- | --- |
| `int lg_begin_drag(int flags)` | Checks whether the last widget is being dragged and begins the source body when it returns 1. Accepts `LG_DRAG_MOVE` and `LG_DRAG_AT_ONCE`. |
| `void lg_drag_offer(const char *type, const void *data, int size)` | Adds a payload type with its data and byte length. Use `-1` for null-terminated text. |
| `void lg_drag_label(const char *text)` | Draws a label next to the drag pointer. |
| `void lg_end_drag(void)` | Ends a successful drag source body. |
| `int lg_drag_ended(void)` | After the source widget, reports a completed and accepted drop once as `LG_DROP_COPY` or `LG_DROP_MOVE`. Returns 0 otherwise. |
| `int lg_dragging(const char *type)` | Tests whether a drag is active and offering the given type. Pass `NULL` to check for any drag. |
| `int lg_begin_drop(void)` | Starts a target for the last widget and returns 1 while a drag is over it. |
| `int lg_begin_drop_rect(float x, float y, float w, float h)` | Starts a drop target for an explicit rectangle. |
| `const lg_payload *lg_accept_drop(const char *type, int flags)` | Returns the matching payload when the type is offered. Flags choose move or copy and can suppress the target outline. |
| `void lg_end_drop(void)` | Ends a successful drop target body. |

### Connecting a custom window host

The native window module handles the platform exchange for these calls. A custom host uses them to bridge to its own window system.

| Signature | What it does |
| --- | --- |
| `void lg_input_drag_enter(const char *const *types, int count)` | Reports the types offered by an incoming native drag. Keep the pointer position up to date with `lg_input_mouse_pos`. |
| `void lg_input_drag_leave(void)` | Reports that the incoming drag left without dropping on the window. |
| `const char *lg_drop_wanted(int *action)` | Returns the accepted type and optionally the action for the current target after drawing. Returns `NULL` when no target accepts it. |
| `void lg_input_drop(const char *type, const void *data, int size)` | Feeds the delivered type and data to the target on the next frame. |
| `int lg_drag_types(const char **types, int max)` | Writes up to `max` offered type names and returns the total offered count, which can exceed `max`. Pass `NULL` to query only the count. |
| `const void *lg_drag_data(const char *type, int *size)` | Returns borrowed data for an offered type and optionally writes the byte length. |
| `int lg_drag_allows_move(void)` | Reports whether the outgoing drag permits a move. |
| `void lg_drag_outside(void)` | Marks an active drag as handed to the native host. |
| `void lg_drag_returned(void)` | Lets Loguia targets handle the drag again when it comes back over the window. |
| `void lg_drag_outside_done(int action)` | Completes a native drag with copy, move or 0 for an unaccepted drop. |

## Accessibility

The native window module bridges to AT-SPI on Linux and BSD, NSAccessibility on macOS and UI Automation on Windows. Set the environment variable `LOGUIA_ACCESSIBILITY=1` to request accessibility at startup or `LOGUIA_ACCESSIBILITY=0` to disable the bridge. A custom bridge can enable and consume the same tree directly. Copy any snapshot data you need to keep across frames.

| Signature | What it does |
| --- | --- |
| `void lg_access_enable(int on)` | Enables or disables collection of the selected context's accessibility tree. |
| `int lg_access_enabled(void)` | Reports whether accessibility collection is enabled. |
| `const lg_access_node *lg_access_nodes(int *count)` | After `lg_end_frame`, returns the current nodes and optionally their count. Parents appear before children. |
| `int lg_access_removed(const unsigned int **ids, const unsigned int **parents)` | Returns the count of IDs removed since the previous frame. The optional outputs receive removed IDs and their former parent IDs, with 0 for the root. |
| `const lg_access_node *lg_access_before(unsigned int id)` | Returns the previous frame's node with the given ID, or `NULL`. |
| `int lg_access_find(unsigned int id)` | Returns the index of the node with the given ID, or `-1`. |
| `int lg_access_focus(void)` | Returns the focused node's index in the current snapshot, or `-1`. |
| `void lg_access_do(unsigned int id, int action, float value, const char *text)` | Queues an `LG_ACCESS_*` action by node ID for the next frame. Use `value` for value, caret or expansion requests, and `text` for setting text. |
| `void lg_access_select_text(unsigned int id, int start, int end)` | Queues a selection by character offsets for the next frame. Equal endpoints move the caret without selecting text. |
| `int lg_access_waiting(void)` | Reports whether an accessibility request is waiting for a frame. |
| `void lg_announce(const char *text, int urgent)` | Queues an announcement such as “Saved” without moving focus. A nonzero `urgent` requests an interruption. |
| `const char *lg_access_announcement(int *urgent)` | Reads the current frame's announcement and optionally its urgency after `lg_end_frame`. Returns `NULL` when there is none. |
| `void lg_access_item(int role, const char *name, int state)` | Sets the role, accessible name and state bits of the most recently described widget. |
| `void lg_access_value(float value, float lo, float hi, const char *text)` | Sets numeric range, current value and optional value text for the last accessibility node. |
| `void lg_access_description(const char *text)` | Sets the description of the last accessibility node. |
| `int lg_access_add(int role, const char *name, float x, float y, float w, float h, int state)` | Adds an accessible element for something drawn without a widget. Returns the new node index or `-1` when it cannot be added. |
| `void lg_access_begin_group(int role, const char *name, float x, float y, float w, float h)` | Begins a group in the accessibility tree. Subsequent described items are children of the group. |
| `void lg_access_end_group(void)` | Ends the current accessibility group. |
| `void lg_set_reduced_motion(int on)` | Toggles reduced motion for the selected context. |
| `int lg_reduced_motion(void)` | Reports whether reduced motion is enabled. |

### AT-SPI with a custom host

Use `LOGUIA_ATSPI` on Linux or BSD. After opening the bridge, check its file descriptor each time you enter the host event loop. It can change when assistive technology connects. Draw a new frame when `lg_atspi_read` asks for one.

| Signature | What it does |
| --- | --- |
| `int lg_atspi_open(const char *app_name, const char *window_title)` | Initializes the bridge with the application and window names. Returns 0 if accessibility is disabled or setup fails. Use `lg_atspi_listening` to check for an active accessibility connection. |
| `void lg_atspi_title(const char *window_title)` | Updates the window title used by AT-SPI. |
| `int lg_atspi_fd(void)` | Returns the file descriptor to poll, or `-1` when none is available. |
| `int lg_atspi_read(void)` | Handles readable bus messages. Returns 1 when Loguia needs a frame to act on a request. |
| `void lg_atspi_frame(void)` | Publishes the accessibility changes after `lg_end_frame`. |
| `void lg_atspi_window(float x, float y, float scale, int active)` | Reports the screen origin in pixels, pixel scale and whether the native window is active. |
| `int lg_atspi_listening(void)` | Reports whether the accessibility bus connection is active. |
| `void lg_atspi_close(void)` | Closes the bridge. |

## Retained widget trees

Retained mode is always included. Use it to create a tree once and draw it each frame. Windows go at the root of their own tree. Widget roots can be drawn inside an immediate-mode window or panel. Draw once per frame per tree. Apply state changes between draws and read event bits from the most recent draw. `LG_NODE_ROW` places its children side by side and `LG_NODE_COLUMN` stacks them as one block.

| Signature | What it does |
| --- | --- |
| `lg_retained *lg_retained_create(void)` | Allocates an empty tree. Returns `NULL` on failure. |
| `void lg_retained_destroy(lg_retained *tree)` | Frees the tree and all of its nodes. |
| `lg_node *lg_node_add(lg_retained *tree, lg_node *parent, const lg_node_desc *desc)` | Appends a node under the given parent, or at the root when the parent is `NULL`. Copies the label. Returns `NULL` when it cannot add the node. |
| `int lg_node_remove(lg_node *node)` | Removes and frees the node and its descendants. Returns 1 on success. |
| `int lg_node_move(lg_node *node, lg_node *parent, lg_node *before)` | Moves or reorders a node within its tree while keeping its ID. Pass `NULL` for `before` to append. Returns 1 on success. |
| `int lg_node_set_visible(lg_node *node, int visible)` | Shows or hides an entire branch and returns 1 on success. |
| `int lg_node_set_label(lg_node *node, const char *label)` | Copies a new label while keeping the node's ID. Returns 1 on success. |
| `const char *lg_node_text(const lg_node *node)` | Returns borrowed text for an input field or editor, or `NULL` if it has no text buffer. |
| `int lg_node_set_text(lg_node *node, const char *text)` | Sets a text node's contents. Returns 0 if the node has no text buffer or the string exceeds its capacity. |
| `float lg_node_value(const lg_node *node)` | Reads the current value of a checkbox, tree, selectable, slider or progress node. |
| `int lg_node_set_value(lg_node *node, float value)` | Sets the node's value, constrained to that node's range. Returns 0 for unsupported nodes or invalid values. |
| `int lg_node_events(const lg_node *node)` | Returns that node's `LG_NODE_ACTIVATED`, `LG_NODE_CHANGED` and `LG_NODE_SUBMITTED` bits from the most recent draw. |
| `int lg_retained_draw(lg_retained *tree)` | Draws the tree inside the current frame. Returns 0 if the full tree could not be drawn within the layout or nesting limits. |

### `.ui` files

The format is described in [UI-FORMAT.md](UI-FORMAT.md).

| Function | What it does |
| --- | --- |
| `lg_retained *lg_ui_load(const char *json, char *error, int error_size)` | Builds a tree from `.ui` text. Returns `NULL` on a mistake and writes the line and reason to `error`. |
| `lg_retained *lg_ui_load_file(const char *path, char *error, int error_size)` | The same from a file. Needs stdio. |
| `lg_node *lg_ui_find(const lg_retained *tree, const char *id)` | The node with that `id`, or `NULL`. |
| `int lg_ui_reload_file(lg_retained **tree, const char *path, char *error, int error_size)` | Reloads a changed file, keeping values and text of nodes with the same `id` and type. Returns 1 when `*tree` was replaced (old node pointers are then invalid), 0 when unchanged, -1 on failure, leaving the tree alone. `*tree` may start as `NULL`. Needs stdio. |
| `int lg_ui_style(lg_retained *tree, const char *css, char *error, int error_size)` | Gives the tree a style sheet, replacing the one before; `NULL` removes it. Returns 0 on a mistake and keeps the old sheet. |
| `int lg_ui_style_file(lg_retained *tree, const char *path, char *error, int error_size)` | The same from a file. Returns 1 when applied, 0 when unchanged, -1 on failure. Needs stdio. |
| `lg_stylesheet *lg_stylesheet_load(const char *css, char *error, int error_size)` | Reads `.css` for immediate-mode widgets, or NULL on a mistake. |
| `void lg_set_stylesheet(lg_stylesheet *sheet)` | Styles the widget calls that follow. NULL turns it off. |
| `void lg_set_next_class(const char *classes)` | Classes for the next widget. |
| `void lg_stylesheet_free(lg_stylesheet *sheet)` | Frees a sheet. |
| `int lg_font_family(lg_font *font, const char *name, lg_font *face)` | Adds a named face for `font-family`. |
| `lg_font *lg_font_builtin(void)` | The built-in font as one that takes faces and fallbacks. Free it with `lg_font_free`. |
| `lg_begin_disabled`, `lg_end_disabled` | greyed-out widgets that take no input |
| `lg_set_prefers_dark` | what `@media (prefers-color-scheme)` answers |
| `lg_node_set_disabled` | disable a node of a tree and its children |
| `int lg_node_set_class(lg_node *node, const char *classes)` | Sets the names `.class` selectors match, separated by spaces. |

## Types and constants

The declarations below show the fields, callback signatures and constants used by the functions above. Combine flag sets as bit masks where the parameter accepts flags. Use the public header when compiling bindings so native types and structure layout match your platform.

### Core types and constants

`lg_context` is opaque. `lg_style` holds dimensions and indexed colours, and `lg_material` controls how raised and recessed parts look. A custom `lg_font` supplies sorted glyphs and an eight-bit alpha atlas. Its top-left 2 × 2 pixels must be fully opaque for solid shapes. Keep externally supplied font data alive while in use.

```c
enum {
    LG_COL_TEXT, LG_COL_TEXT_DIM,
    LG_COL_WINDOW, LG_COL_TITLE, LG_COL_TITLE_ACTIVE, LG_COL_BORDER, LG_COL_PANEL,
    LG_COL_BUTTON, LG_COL_BUTTON_HOVER, LG_COL_BUTTON_ACTIVE,
    LG_COL_FRAME, LG_COL_FRAME_HOVER,          /* text fields, sliders, checkboxes */
    LG_COL_ACCENT,                             /* check marks, slider handles, progress, focus */
    LG_COL_SELECTED, LG_COL_HOVER,             /* rows in trees and lists */
    LG_COL_SEPARATOR,
    LG_COL_SCROLLBAR, LG_COL_SCROLL_THUMB, LG_COL_SCROLL_THUMB_HOVER,
    LG_COL_TEXT_SELECT,
    LG_COL_SHADOW,                             /* under popups and tooltips */
    LG_COL_TITLE_TEXT,                         /* the words on a title bar */
    LG_COL_SELECTED_TEXT,                      /* text on a selected row, and on the menu row under the pointer */
    LG_COL_COUNT
};

typedef struct lg_material {
    unsigned int outline;       /* a line just outside raised parts and fields */
    unsigned int edge;          /* the line on a raised part's own edge */
    unsigned int highlight;     /* light along the top inside edge of raised parts */
    unsigned int lowlight;      /* shade along the bottom inside edge of raised parts */
    unsigned int sheen_top;     /* laid over raised faces: this at the top ... */
    unsigned int sheen_bottom;  /* ... fading to this at the bottom */
    unsigned int inset;         /* shade inside fields, from their top edge down: they look sunk in */
    unsigned int ledge;         /* a light line under fields: the lip of the hole they sit in */
    float lift;                 /* how far the shadow under raised parts reaches, 0 for none */
    float press;                /* how far a held button's face and text sink, in pixels */
    int bevel;                  /* 1: hard 3D edges, highlight top and left, lowlight bottom and right;
                                   2: two lines deep, as on desktops of the late nineties (with light) */
    unsigned int light;         /* bevel 2: the inner light line, under the highlight */
    unsigned int title_fade;    /* the active title bar fades from LG_COL_TITLE_ACTIVE to this, left to right; 0: no fade */
    int menu_lit;               /* 1: the menu row under the pointer is lit like a selected row (LG_COL_SELECTED,
                                   LG_COL_SELECTED_TEXT); 0: it takes LG_COL_HOVER, as any row */
    int pill;                   /* 1: buttons and fields fully round at their ends */
    float motion;               /* seconds popups and menus take to open and hover takes to fade, 0: at once */
} lg_material;

typedef struct lg_style {
    unsigned int colors[LG_COL_COUNT];  /* 0xRRGGBBAA */
    float padding_x, padding_y;         /* space inside a widget, around its text */
    float spacing_x, spacing_y;         /* space between widgets */
    float window_padding;               /* space between a window's edge and its contents */
    float indent;                       /* how far tree children move right */
    float scrollbar_size;
    float border;                       /* outline thickness, 0 for none */
    float rounding;                     /* corner radius, 0 for square corners */
    float font_scale;                   /* 1 = the size the font was made for; a loaded font draws its
                                           characters again at the new size, so they stay sharp */
    float shadow;                       /* how far the shadow of popups and tooltips reaches, 0 for none */
    lg_material material;               /* how parts are drawn (see lg_material) */
} lg_style;

typedef enum lg_part {
    LG_PART_BUTTON, LG_PART_CHECKBOX, LG_PART_SLIDER, LG_PART_SLIDER_KNOB, LG_PART_PROGRESS,
    LG_PART_PROGRESS_FILL, LG_PART_COMBO, LG_PART_FIELD, LG_PART_POPUP, LG_PART_TOOLTIP, LG_PART_COUNT
} lg_part;

typedef struct lg_part_state {
    lg_part part;
    float x, y, w, h;
    float hover;        /* 0 to 1: under the pointer (fading with the material's motion) */
    float open;         /* popups: 0 to 1, how far opened; combos: 1 while their list is open */
    float value;        /* sliders: where the knob is, 0 to 1; progress: how much is done */
    int held;           /* pressed down */
    int focused;        /* typing into it, or reached with the keyboard */
    int checked;        /* check boxes */
} lg_part_state;

typedef int (*lg_painter)(void *user, const lg_part_state *part);

typedef struct lg_glyph {
    unsigned int cp;
    unsigned short x, y, w, h;
    short xo, yo;
    unsigned short adv;
} lg_glyph;

typedef struct lg_font {
    const unsigned char *pixels;
    int width, height;
    const lg_glyph *glyphs;
    int glyph_count;
    float line_height;
    float scale;        /* how many times bigger than normal the picture is: 2 for a font made at
                           double size for HiDPI screens. 0 means 1. */
    unsigned int version;   /* goes up whenever the picture changes: a renderer of your own uploads it again then */
    void *source;           /* a font from lg_font_load: where its characters come from. NULL otherwise */
} lg_font;

typedef struct lg_context lg_context;

enum { LG_EASE_LINEAR, LG_EASE_IN, LG_EASE_OUT, LG_EASE_IN_OUT };

typedef struct lg_animation {
    double when;
    float start, target, duration;
    int curve, initialized;
} lg_animation;

enum {
    LG_KEY_NONE, LG_KEY_LEFT, LG_KEY_RIGHT, LG_KEY_UP, LG_KEY_DOWN, LG_KEY_HOME, LG_KEY_END,
    LG_KEY_BACKSPACE, LG_KEY_DELETE, LG_KEY_ENTER, LG_KEY_TAB, LG_KEY_ESCAPE,
    LG_KEY_CTRL, LG_KEY_SHIFT, LG_KEY_A, LG_KEY_C, LG_KEY_V, LG_KEY_X,
    LG_KEY_SPACE, LG_KEY_PAGE_UP, LG_KEY_PAGE_DOWN, LG_KEY_Z, LG_KEY_Y,
    LG_KEY_COUNT
};

enum {
    LG_WINDOW_NO_TITLE      = 1,
    LG_WINDOW_NO_MOVE       = 2,
    LG_WINDOW_NO_RESIZE     = 4,
    LG_WINDOW_NO_SCROLL     = 8,
    LG_WINDOW_NO_BACKGROUND = 16,
    LG_WINDOW_FILL          = 32,    /* always covers the whole screen, behind every other window */
    LG_WINDOW_DOCK          = 64     /* the user may dock it: see "docking" below */
};

enum { LG_DOCK_NONE, LG_DOCK_LEFT, LG_DOCK_RIGHT, LG_DOCK_TOP, LG_DOCK_BOTTOM, LG_DOCK_TAB };

enum {
    LG_TABLE_BORDERS = 1,
    LG_TABLE_STRIPES = 2,
    LG_TABLE_HEADER  = 4,     /* the first row is a heading */
    LG_TABLE_RESIZE  = 8,     /* the user can drag the lines between the columns */
    LG_TABLE_SORT    = 16     /* a click on a heading picks the column to sort by (with LG_TABLE_HEADER) */
};

typedef struct lg_rect { float x, y, w, h; } lg_rect;

enum { LG_HORIZONTAL, LG_VERTICAL };

enum { LG_TREE_LEAF = 1, LG_TREE_SELECTED = 2, LG_TREE_DEFAULT_OPEN = 4, LG_TREE_OPEN_ON_ARROW = 8 };

enum { LG_INPUT_CHANGED = 1, LG_INPUT_ENTER = 2 };

enum {
    LG_EDIT_WRAP            = 1,     /* long lines are folded to the width of the editor */
    LG_EDIT_READ_ONLY       = 2,     /* the text can be selected and copied, not changed */
    LG_EDIT_NO_LINE_NUMBERS = 4,
    LG_EDIT_PASSWORD        = 8,     /* one-line fields: every character shows as a dot, nothing is copied */
    LG_EDIT_KEEP_FOCUS      = 16,    /* one-line fields: Enter leaves the keyboard in the field, as in a search box */
    LG_EDIT_ENTER_SUBMITS   = 32     /* editors: Enter returns LG_INPUT_ENTER, Shift+Enter starts a new line */
};

typedef const char *(*lg_list_text)(int row, void *user);
```

### Draw output and backend types

`lg_vertex` positions use layout units, UVs address the associated texture, and colours are individual RGBA bytes. `lg_cmd.first_index` and `lg_cmd.index_count` select entries in the draw list's index array. Backend renderer and texture handles are opaque.

```c
typedef struct lg_vertex { float x, y, u, v; unsigned char r, g, b, a; } lg_vertex;

typedef struct lg_cmd {
    float clip_x, clip_y, clip_w, clip_h;
    void *texture;
    unsigned int first_index, index_count;
} lg_cmd;

typedef struct lg_draw_list {
    const lg_vertex *vertices;  int vertex_count;
    const unsigned int *indices; int index_count;     /* triangles */
    const lg_cmd *cmds;         int cmd_count;        /* in drawing order */
} lg_draw_list;

enum { LG_TEXT_AUTO, LG_TEXT_LTR, LG_TEXT_RTL };

typedef struct lg_gl3 lg_gl3;

typedef void (*lg_gl3_proc)(void);

typedef lg_gl3_proc (*lg_gl3_load)(const char *name);

typedef struct lg_metal lg_metal;

typedef struct lg_metal_target {
    unsigned long color_format, depth_format, stencil_format;  /* MTLPixelFormat values, zero for absent attachments */
    unsigned long samples;                                     /* zero means one sample */
} lg_metal_target;

typedef struct lg_soft_image {
    int width, height;
    const unsigned char *rgba;
} lg_soft_image;

typedef struct lg_vk lg_vk;

typedef struct lg_vk_texture lg_vk_texture;

typedef struct lg_vk_info {
    VkPhysicalDevice physical_device;
    VkDevice device;
    VkRenderPass render_pass;          /* compatible render pass, or VK_NULL_HANDLE for Vulkan 1.3 dynamic rendering */
    uint32_t subpass;
    VkFormat color_format, depth_format, stencil_format;  /* dynamic rendering only */
    VkSampleCountFlagBits samples;     /* zero means VK_SAMPLE_COUNT_1_BIT */
    unsigned int frames_in_flight;    /* at least one, each slot stays in use until its fence signals */
    unsigned int max_textures;        /* zero reserves room for 64 user images */
} lg_vk_info;

typedef struct lg_d3d11 lg_d3d11;

typedef struct lg_d3d12 lg_d3d12;

typedef struct lg_d3d12_texture lg_d3d12_texture;

typedef struct lg_d3d12_info {
    ID3D12Device *device;
    DXGI_FORMAT color_format, depth_format;    /* DXGI_FORMAT_UNKNOWN for an absent depth attachment */
    DXGI_SAMPLE_DESC samples;                 /* a zero count means one sample */
    unsigned int frames_in_flight;            /* reuse a slot after its fence signals */
    unsigned int max_textures;                /* zero reserves room for 64 user images */
} lg_d3d12_info;
```

### Drag payload and flags

`LG_DRAG_MOVE` tells the source to allow moves. Use `LG_DROP_MOVE` when accepting a move and `LG_DROP_NO_OUTLINE` to suppress the target border.

```c
enum {
    LG_DROP_COPY = 1, LG_DROP_MOVE = 2,     /* what a drop did (lg_drag_ended) or does (lg_accept_drop's flags) */
    LG_DRAG_MOVE = 2,                       /* lg_begin_drag: the thing may be moved away, not only copied */
    LG_DRAG_AT_ONCE = 4,                    /* lg_begin_drag: starts as soon as the mouse is held, not after it moved a little */
    LG_DROP_NO_OUTLINE = 8                  /* lg_accept_drop: no outline around the target */
};

typedef struct lg_payload {
    const char *type;
    const void *data;   /* NULL while a drag from another program is still in the air: its data comes when it is let go */
    int size;           /* bytes in data (a text's ends with a 0 not counted here) */
    int dropped;        /* 1 in the frame it was let go here: now is the time to take it */
    int outside;        /* it came from another program */
    int action;         /* LG_DROP_COPY or LG_DROP_MOVE */
} lg_payload;
```

### Accessibility nodes and constants

`lg_access_node.id` identifies an element across frames. `parent` is an index into the snapshot with `-1` for top-level nodes. Use role constants for the kind of element, state flags for its current condition, and change flags to compare consecutive frames. Action constants are requests to `lg_access_do`. An expansion request uses a nonzero value to open and zero to close.

```c
enum {
    LG_ROLE_NONE, LG_ROLE_WINDOW, LG_ROLE_DIALOG, LG_ROLE_PANEL, LG_ROLE_GROUP, LG_ROLE_TOOLBAR, LG_ROLE_STATUS,
    LG_ROLE_LABEL, LG_ROLE_HEADING, LG_ROLE_LINK, LG_ROLE_IMAGE, LG_ROLE_SEPARATOR,
    LG_ROLE_BUTTON, LG_ROLE_TOGGLE_BUTTON, LG_ROLE_CHECKBOX, LG_ROLE_RADIO, LG_ROLE_SLIDER, LG_ROLE_PROGRESS,
    LG_ROLE_TEXT_FIELD, LG_ROLE_PASSWORD_FIELD, LG_ROLE_TEXT_EDITOR, LG_ROLE_COMBO_BOX,
    LG_ROLE_LIST, LG_ROLE_LIST_ITEM, LG_ROLE_MENU_BAR, LG_ROLE_MENU, LG_ROLE_MENU_ITEM, LG_ROLE_CHECK_MENU_ITEM,
    LG_ROLE_POPUP, LG_ROLE_TOOLTIP, LG_ROLE_TAB_LIST, LG_ROLE_TAB, LG_ROLE_TABLE, LG_ROLE_CELL, LG_ROLE_COLUMN_HEADER,
    LG_ROLE_TREE, LG_ROLE_TREE_ITEM, LG_ROLE_EXPANDER, LG_ROLE_DOCUMENT, LG_ROLE_SPIN_BUTTON, LG_ROLE_SPLITTER,
    LG_ROLE_COUNT
};

enum {      /* lg_access_node.state */
    LG_ACCESS_FOCUSABLE  = 1 << 0,  LG_ACCESS_FOCUSED   = 1 << 1,  LG_ACCESS_CHECKABLE = 1 << 2,
    LG_ACCESS_CHECKED    = 1 << 3,  LG_ACCESS_SELECTABLE = 1 << 4, LG_ACCESS_SELECTED  = 1 << 5,
    LG_ACCESS_EXPANDABLE = 1 << 6,  LG_ACCESS_EXPANDED  = 1 << 7,  LG_ACCESS_EDITABLE  = 1 << 8,
    LG_ACCESS_MULTILINE  = 1 << 9,  LG_ACCESS_READ_ONLY = 1 << 10, LG_ACCESS_HIDDEN    = 1 << 11,     /* not shown at all: a tab behind another */
    LG_ACCESS_OFFSCREEN  = 1 << 12, /* scrolled out of sight */      LG_ACCESS_HAS_POPUP = 1 << 13,
    LG_ACCESS_ACTIVE     = 1 << 14, /* the window in front */        LG_ACCESS_DISABLED  = 1 << 15,
    LG_ACCESS_PRESSED    = 1 << 16, LG_ACCESS_MODAL     = 1 << 17,  LG_ACCESS_REQUIRED  = 1 << 18,
    LG_ACCESS_INVALID    = 1 << 19, /* what was typed is not right */ LG_ACCESS_BUSY = 1 << 20
};

enum {      /* lg_access_node.changes: what is different from the frame before */
    LG_ACCESS_NEW = 1, LG_ACCESS_NAME_CHANGED = 2, LG_ACCESS_TEXT_CHANGED = 4, LG_ACCESS_VALUE_CHANGED = 8,
    LG_ACCESS_STATE_CHANGED = 16, LG_ACCESS_CARET_MOVED = 32, LG_ACCESS_CHILDREN_CHANGED = 64,
    LG_ACCESS_DESCRIPTION_CHANGED = 128, LG_ACCESS_MOVED = 256
};

enum {      /* what lg_access_do asks for */
    LG_ACCESS_PRESS = 1,        /* as a click, or Enter: a button presses, a check box flips, a menu opens */
    LG_ACCESS_FOCUS,            /* the keyboard goes there (a text field starts typing) */
    LG_ACCESS_SET_VALUE,        /* a slider takes `value` */
    LG_ACCESS_SET_TEXT,         /* a text field takes `text` */
    LG_ACCESS_SET_CARET,        /* the caret of the text field being typed into goes to character `value` */
    LG_ACCESS_SHOW,             /* scrolled into view */
    LG_ACCESS_SET_EXPANDED      /* open when value is nonzero, close when it is zero */
};

typedef struct lg_access_node {
    unsigned int id;            /* the same from frame to frame while the part is there */
    int parent;                 /* the node it is inside, as an index into the list; -1 at the top */
    int role, state, changes;   /* LG_ROLE_*, LG_ACCESS_* state bits, LG_ACCESS_*_CHANGED bits */
    int depth;                  /* 0 for windows */
    float x, y, w, h;           /* where it is, in the interface's own units (as lg_begin_frame's size) */
    const char *name;           /* a button's words, a field's label or hint, a window's title ("" when none) */
    const char *description;    /* more about it: its tooltip */
    const char *text;           /* a text field's text (dots for a password), a combo box's choice, a slider's number */
    const char *shortcut;       /* a menu item's keys, such as "Ctrl+O" */
    float value, min, max, step;    /* sliders and progress bars */
    int caret, selection;       /* text with the keyboard in it: the caret and the other end of the selection, in characters */
    int level;                  /* tree items: 1 at the top */
    int row, column;            /* table cells, from 0 */
} lg_access_node;
```

### Retained node descriptors and events

Initialize an `lg_node_desc` to zero and set its kind and any fields used by that widget. Window, panel and editor dimensions follow the corresponding immediate-mode APIs. A leaf tree node cannot contain children.

```c
typedef struct lg_retained lg_retained;

typedef struct lg_node lg_node;

typedef enum lg_node_kind {
    LG_NODE_WINDOW = 1, LG_NODE_PANEL, LG_NODE_TREE,
    LG_NODE_LABEL, LG_NODE_WRAPPED_LABEL, LG_NODE_BUTTON, LG_NODE_CHECKBOX,
    LG_NODE_SLIDER, LG_NODE_INPUT, LG_NODE_EDITOR, LG_NODE_SELECTABLE,
    LG_NODE_PROGRESS, LG_NODE_SEPARATOR, LG_NODE_CUSTOM
} lg_node_kind;

typedef struct lg_node_desc {
    lg_node_kind kind;
    const char *label;           /* copied when the node is added */
    int flags;                  /* LG_WINDOW_* for windows and panels, LG_TREE_* for trees,
                                  LG_EDIT_* for text fields and editors */
    float x, y, w, h;            /* initial window rectangle; w, h for panels and editors */
    float min, max;              /* slider range */
    int capacity;               /* text capacity in bytes, including the terminator; 0 = 4096 */
    int same_line;              /* put this node to the right of the previous widget */
    void (*draw)(void *user);   /* LG_NODE_CUSTOM: issue immediate-mode calls inside the window */
    void *user;
} lg_node_desc;

enum { LG_NODE_ACTIVATED = 1, LG_NODE_CHANGED = 2, LG_NODE_SUBMITTED = 4 };
```

## File manager (`LOGUIA_FILES`)

An "open file" / "choose folder" browser drawn with the current style. Define `LOGUIA_FILES` next to
`LOGUIA_IMPLEMENTATION` (MinGW also needs `-lshell32`).

- Sidebar: home folders, the system's pinned folders (GTK bookmarks on Linux), disks with free space, network mounts.
- Columns (as in Finder and NeXTSTEP) or a sortable list; search in the current folder; hidden files.
- Info panel: kind, size, date, permissions, and a preview of text files.
- Right click or "Actions": new folder, rename, copy, cut, paste, pin, copy path, move to trash.
  Nothing is ever deleted outright or overwritten.

| Function | What it does |
| --- | --- |
| `lg_files *lg_files_open(const char *folder, int flags)` | `LG_FILES_FOLDER` chooses folders, `LG_FILES_MULTIPLE` several (Ctrl click). |
| `int lg_files_show(lg_files *f, float w, float h)` | Draws it inside the current window. 0 still choosing, 1 chosen, -1 cancelled. |
| `int lg_files_count(f)` / `const char *lg_files_path(f, i)` | What was chosen. |
| `lg_files_folder(f)` / `lg_files_go(f, folder)` / `lg_files_close(f)` | Where it is, going elsewhere, freeing it. |

Not there yet: image thumbnails, drag and drop, and labels in other languages.

Drag items onto a folder or a place in the sidebar to move them (nothing is overwritten). `lg_files_translate` replaces the English labels.

## Selecting text

Draw lines with `lg_select_text` between `lg_select_begin(id)` and `lg_select_end()` and the user can drag across them, double-click a word and copy with Ctrl+C or the right-click menu. `LG_FILES_SAVE` turns the file manager into a "save as" dialog (`lg_files_set_name` offers a name).
