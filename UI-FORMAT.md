# `.ui` layout and `.css` style

`.ui` files (JSON) say what is on screen, `.css` files say how it looks. Both are for retained trees.

## The two files

`settings.ui` says what is on screen:

```json
{
  "version": 1,
  "root": [
    { "type": "window", "id": "settings", "label": "Settings", "rect": [20, 20, 320, 200],
      "children": [
        { "type": "checkbox", "id": "sound", "label": "Sound", "value": true },
        { "type": "slider",   "id": "volume", "label": "Volume", "min": 0, "max": 100 },
        { "type": "button",   "id": "save", "label": "Save", "class": "primary" }
      ] }
  ]
}
```

`settings.css` says how it looks:

```css
window          { background: #0e1116; border-radius: 8px; padding: 10px; }
checkbox        { accent-color: #ff7ab6; }
button          { background: #2a3140; transition: background 120ms ease-out; }
button:hover    { background: #394357; }
button.primary  { background: #3b82f6; }
#save:active    { background: #2563eb; }
```

Behaviour stays in C:

```c
char error[128];
lg_retained *ui = lg_ui_load_file("settings.ui", error, sizeof error);
if (!ui || lg_ui_style_file(ui, "settings.css", error, sizeof error) < 0) puts(error);
/* in the frame */
lg_retained_draw(ui);
if (lg_node_events(lg_ui_find(ui, "save")) & LG_NODE_ACTIVATED) save();
```

To pick up edits while the app runs, call `lg_ui_reload_file` and `lg_ui_style_file` now and
then (once a second is plenty).

## `.ui` keys

`type` (required): `window`, `panel`, `tree`, `label`, `wrapped_label`, `button`, `checkbox`,
`slider`, `input`, `editor`, `selectable`, `progress`, `separator`, `row`, `column`.

Optional: `id`, `class` (one or more names, spaces between), `label`, `text`, `value`,
`rect` (`[x, y, width, height]`), `width`, `height`, `min`, `max`, `capacity`, `same_line`,
`visible`, `children`. Unknown keys are errors.

## Rows and columns

```json
{ "type": "row", "children": [
  { "type": "column", "width": 120, "children": [
    { "type": "button", "label": "New" }, { "type": "button", "label": "Open" } ] },
  { "type": "editor", "height": 200 }
] }
```

A `row` puts its children side by side. Children with a `width` (in `.ui` or CSS) keep it; the
others share what is left equally. A `column` stacks its children as one block. Buttons fill
their share of a row, or the width of a column. Nothing is clipped, so something wider than its share overlaps its neighbour. In
CSS, rows and columns are elements like any widget (a background, border, corners or padding draw a box
around their children).

## CSS: real CSS, through LibVeyra

Style sheets are read by [LibVeyra](https://github.com/Nexoniarz/LibVeyra), a complete CSS engine Loguia links
as a library. They are real CSS: anything a browser's cascade understands works here, and anything a browser
would drop (an unknown property, a value of the wrong type, a selector it cannot read) is dropped the same
way, without an error.

**Elements.** Every styled widget is an element named by its type (`window`, `panel`, `button`, `label`,
`input`, `row`, `column`... and the immediate-mode types below), with its `id` and `class`. Windows are the
top elements, under a root you can style with `:root` (or `loguia`). Widgets have the states `:hover`,
`:active`, `:focus`, `:focus-visible`, `:focus-within`, `:checked`, `:disabled` and `:enabled`.

**Selectors and cascade.** Selectors 4 (`:is()`, `:where()`, `:not()`, `:nth-child()`, `+`, `~`, `>`...),
nesting, `@layer`, `@scope`, `@media`, `@supports`, custom properties,
`@property`, `@function`, `calc()` and the other math functions, every CSS colour (`oklch()`, `color-mix()`,
relative colours, `light-dark()`), `!important` and the usual specificity and source order. A widget is styled as it is drawn,
before what comes after it, so selectors that look at its children or at later siblings (`:has()`,
`:last-child`, `:nth-last-child()`, `:empty`) do not match.

**What Loguia draws from the computed style.** Properties no rule declares (on the widget, or on an
ancestor for inherited ones) keep the theme's look:

| Property | What it styles |
| --- | --- |
| `color` | text (inherited) |
| `accent-color` | check marks, slider handles, focus (inherited) |
| `background-color` | the widget's face; on `selectable` and `tree`, the highlight of a hovered or selected row |
| `--title-background` | a window's title bar (a registered `<color>` custom property) |
| `border-color`, `border-width` (with a `border-style`) | the edge; a border needs a style, as in any CSS |
| `border-radius` | the four corners |
| `padding` | left and top for widgets; windows and panels use the left one all round |
| `row-gap`, `column-gap` (`gap`) | space between widgets inside (inherited by their children) |
| `width`, `height`, `min-width`, `min-height` | sizes; not on windows: use `rect` |
| `margin`, `margin-*` | room around widgets, panels, rows and columns (margins add up) |
| `box-shadow` | the first shadow's colour and blur (or offset down): how high the widget is lifted |
| `outline` (`outline-width`, `-style`, `-color`, `-offset`) | drawn around, taking no room |
| `font-size` | in pixels; `medium` (`1em` at the root) is the theme font's size (inherited) |
| `font-weight`, `font-style`, `font-family` | bold from 600, italic or oblique, a face added with `lg_font_family` (inherited) |
| `justify-content` | rows: `start`, `center`, `end`, `space-between` (and `flex-start`, `left`...) |
| `align-items` | `start`, `center`, `end` |
| `flex-wrap` | rows: `nowrap`, `wrap` |
| `opacity`, `translate`, `scale`, `rotate` | see below |
| `transition`, `animation` | see below |

Rows and columns show nothing of their own unless a rule gives them a background, a border, corners or
padding.

## Animation

```css
button { transition: background-color 150ms ease-out, width 400ms linear(0, 1.12 40%, 0.98 70%, 1); }
@media (prefers-reduced-motion: reduce) { * { transition: none; animation: none; } }
```

Transitions and `@keyframes` animations are CSS's own: every easing (`cubic-bezier()`, `steps()`, `linear()`
with stops for springs and bounces), delays, iteration counts, directions, fill modes, `animation-composition`,
`@starting-style`, discrete transitions. Their time is Loguia's frame clock. Reduced motion is the
`prefers-reduced-motion` media feature (`lg_set_reduced_motion`), so a sheet decides what it turns off.

### Fading, moving, scaling and turning

`opacity: 0` to `1`, and `translate: 8px -2px` (right, then down). Both include the widget's
children, can be transitioned and animated, and change only what is drawn: layout and clicks
stay where the widget was placed. Opacity applies to each shape separately, so overlapping
parts show through each other while faded.

`scale: 1.1` (or `1.2 1`, across then down) and `rotate: 45deg` or `0.5turn` (clockwise) work
the same way, around the middle of what the widget draws. Inside a turned editor or panel, the
clipped area stays an upright box.

```css
@keyframes spin { to { rotate: 1turn } }
#busy           { animation: spin 1s linear infinite; }
button:active   { scale: 0.96; }
```

```css
@keyframes arrive { from { opacity: 0; translate: 0 12px } }
window            { animation: arrive 250ms ease-out; }
button            { transition: translate 120ms; }
button:hover      { translate: 0 -2px; }
```

### Keyframes

```css
@keyframes pulse { from { box-shadow: 0 0 4px #7c5cff88 } to { box-shadow: 0 0 16px #7c5cffcc } }
button.primary   { animation: pulse 900ms ease-in-out infinite alternate; }
```

An animation starts when the widget first gets it, and again each time the widget reappears (it was hidden or
closed for a frame) or the animation is reapplied, for example by `:hover`.

## Fonts

`font-family` picks a face you registered on the app's font. Faces come from `lg_font_load`; the
font is one from there too, or the built-in one through `lg_font_builtin()`. Line height stays the main font's, and shaped text (`LOGUIA_SHAPING`)
keeps the main font.

```c
lg_font *font = lg_font_load_file("Inter.ttf", 15), *mono = lg_font_load_file("Mono.ttf", 15);
lg_font_family(font, "mono", mono);     /* editor { font-family: mono } */
lg_set_font(font);
```

Bold and italic use faces named `bold`, `italic` and `bold italic` (`mono bold` and so on for
the family `mono`). Without them the letters are thickened or slanted, which also works with the
built-in font. A font takes up to seven faces. Text widths are the same either way.

Sizes other than the font's own stay sharp with a loaded font; the built-in one is stretched.

## Immediate mode

The same `.css` works without a tree:

```c
lg_stylesheet *sheet = lg_stylesheet_load(css_text, error, sizeof error);
lg_set_stylesheet(sheet);
/* each frame */
lg_set_next_class("primary");
if (lg_button("Save##save")) save();          /* button.primary, #save */
```

It styles every widget. Besides the `.ui` types there are `radio`, `toggle`, `spin`, `toolbar`,
`list`, `splitter`, `image`, `header`, `menubar`, `menu`, `menuitem`, `combo`, `tabs`, `table`,
`popup`, `tooltip`, `tab`, `tr`, `td` and `th` (cells of a header row). A `menu` or `combo` rule styles the word or field; its list is a `popup`.
`tabs` is the whole bar and `tab` one of them, `:checked` when chosen. `lg_text_colored` keeps
your colour. `#name` is the label, or what follows `##` in it. There are no `row` or `column`
rules: immediate mode lays out in code.
To reload, load a new sheet, set it, and free the old one.

## Variables, `calc()` and media queries

```css
:root { --accent: #7c5cff; --gap: 8px; }
.danger { --accent: #c33; }            /* for this widget and everything inside it */
button { background: var(--accent); margin: var(--gap) 0; width: calc(var(--gap) * 20); }
@media (max-width: 600px) { .side { width: 120px; } }
@media (prefers-color-scheme: light) { :root { --accent: #5a3fd6; } }
```

Custom properties, `var()` with fallbacks and every math function work as in CSS. Media queries see the size
given to `lg_begin_frame`, `prefers-color-scheme` (what you told `lg_set_prefers_dark`) and
`prefers-reduced-motion`, besides everything else Media Queries 5 asks.

## Disabled widgets

In a `.ui` file give a node `"disabled": true`, or call `lg_node_set_disabled`. In immediate mode
put widgets between `lg_begin_disabled(1)` and `lg_end_disabled()`. Disabled widgets are drawn at
half strength and take no input; `:disabled` rules style them further.

## Building

The CSS engine is LibVeyra, linked as a library (C++20 inside, a C API to Loguia). Install it once
(`cmake --install` from its repository, see its README) and link it with every program that includes
`loguia.h`:

```sh
cc -std=c99 app.c $(pkg-config --cflags --libs libveyra) -lX11          # with a shared libveyra
cc -std=c99 app.c $(pkg-config --static --cflags --libs libveyra) -lX11 # with a static one
```

In CMake, `find_package(LibVeyra 26.12 REQUIRED)` and link `veyra::css`.
