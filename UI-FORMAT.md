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
their share of a row, or the width of a column. Nothing is clipped, so something wider than its share overlaps its neighbour. For
CSS, rows and columns take `width`, `gap`, `color` and `accent-color`; they have no background.

## CSS: a small, fixed subset

It looks like CSS but is not a browser. Anything unsupported is an error with its line number.

**Selectors:** a type, `*`, `.class`, `#id` and the states `:hover`, `:active`, `:focus`,
`:checked` (or `:selected`), `:disabled` and `:focus-visible` (focus that should be shown: from
the keyboard, or a text field being typed in), combined (`button.primary.wide:hover`) or listed (`input, slider`). Up to four parts
can be joined: `panel button` (anywhere inside), `row > button` (directly inside),
`label + input` (right after) and `label ~ button` (somewhere after, beside it). Windows, panels,
rows and columns have `:hover`, so `panel:hover button` works. `#id` beats `.class` and states,
which beat a type; between equals the later rule wins.

| Property | Value | Notes |
| --- | --- | --- |
| `color` | colour | text; inherited by children |
| `accent-color` | colour | check marks, slider handles, focus; inherited |
| `gap` | length | space between widgets; inherited |
| `background`, `background-color` | colour | on `selectable` and `tree`, the highlight of a hovered or selected row |
| `title-background` | colour | a window's title bar |
| `border-color`, `border-width` | colour, length | |
| `border-radius` | one to four lengths | from the top-left, clockwise, as in CSS |
| `padding` | one or two lengths | up-and-down, then left-and-right; windows and panels use one |
| `width`, `height` | length | not on windows: use `rect` |
| `box-shadow` | `none`, or a size and optional colour | the shadow under raised parts such as buttons; no offsets |
| `font-size` | `px`, `em` or `%` | `em` and `%` are relative to the parent's text; inherited |
| `font-weight` | `normal`, `bold`, `100` to `900` | 600 and up is bold; inherited |
| `font-style` | `normal`, `italic` | inherited |
| `font-family` | one name | a face added with `lg_font_family`; inherited |
| `justify-content` | `start`, `center`, `end`, `space-between` | rows whose children all have a `width` |
| `align-items` | `start`, `center`, `end` | down a row; across a column for children with a `width` |
| `flex-wrap` | `nowrap`, `wrap` | rows; a child without a `width` needs at least 80px of a line |
| `opacity`, `translate`, `scale`, `rotate` | see below | |
| `transition`, `animation` | see below | |

Rows and columns show nothing of their own unless a rule gives them a `background`, a
`border-width` with `border-color`, `border-radius` or `padding`.

Colours: `#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`, `rgb()`, `rgba()`, `white`, `black`,
`transparent`, and `color-mix(in srgb, a 20%, b)` for a colour made of two (state layers, tints). Lengths are in `px`.

## Animation

```css
button { transition: background 150ms ease-out, width 400ms spring; }
panel  { transition: all 0.6s linear(0, 1.2 40%, 0.9 70%, 1); }
```

Easings: `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out` (the default), `spring` and
`linear(...)`. The last is a list of points that describes any curve you like, for any property:
bounces, overshoots, steps, holds or your own easing. Reduced motion turns transitions off.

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
@keyframes pulse { from { box-shadow: 4px #7c5cff88 } to { box-shadow: 16px #7c5cffcc } }
button.primary   { animation: pulse 900ms ease-in-out infinite alternate; }
```

`animation: name time [easing] [delay] [plays | infinite] [alternate] [backwards | forwards | both]`,
or `none`. Up to four, separated by commas; where two set the same property, the later one wins. `backwards` shows the first step during the delay; `forwards` keeps the last one. Steps
are `from`, `to` or percentages, and take the properties above. The easing applies between each
pair of steps. A missing first or last step uses the widget's own value. It starts when the
widget first gets the animation, and again each time the widget reappears or the animation is
reapplied, for example by `:hover`. Without `forwards`, the widget's own style returns when it has played.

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

## Variables and `calc()`

```css
:root { --accent: #7c5cff; --gap: 8px; }
.danger { --accent: #c33; }            /* for this widget and everything inside it */
button { background: var(--accent); margin: var(--gap) 0; width: calc(var(--gap) * 20); }
input { border-color: var(--edge, #444); }      /* the second part is used when --edge is not set */
```

Variables are looked up on the widget, then on what it is inside, then in `:root`. A value whose
variable is missing and has no fallback, or that makes no sense once filled in, is ignored; this
shows up when drawing. A `var()` without a fallback that names a variable set nowhere in the
sheet, such as a misspelt one, is an error when the sheet is loaded. `var()` works for colours, sizes and the
other single values, not in `transition`, `animation` or the font properties other than
`font-size`. `calc()` takes `+ - * /` and brackets; `+` and `-` need spaces around them and one
unit on both sides (`px` with `px`, not `px` with `%` or `em`).

## Media queries

```css
@media (max-width: 600px) { .side { width: 120px; } }
@media (prefers-color-scheme: light) { :root { --accent: #5a3fd6; } }
```

The features are `min-width`, `max-width`, `min-height`, `max-height` (the size given to
`lg_begin_frame`), `prefers-color-scheme` (what you told `lg_set_prefers_dark`) and
`prefers-reduced-motion` (`reduce`, `no-preference`). Join them with `and`, or `,` for "or".

## Margin, least size and outline

| Property | Value | Notes |
| --- | --- | --- |
| `margin` | one to four lengths | top, right, bottom, left; margins add up, they do not collapse |
| `margin-top`, `margin-right`, `margin-bottom`, `margin-left` | length | |
| `min-width`, `min-height` | length | |
| `outline` | `none`, or a width, optionally `solid` and a colour | takes no room |
| `outline-width`, `outline-color`, `outline-offset` | | |

These apply to widgets, panels, rows and columns, not to windows, menu bars, tables, tab bars or
popups, toolbars or splitters. Checkboxes, radio buttons, toggles, selectables and text are as
wide as their words: `width` can only widen them.

## Disabled widgets

In a `.ui` file give a node `"disabled": true`, or call `lg_node_set_disabled`. In immediate mode
put widgets between `lg_begin_disabled(1)` and `lg_end_disabled()`. Disabled widgets are drawn at
half strength and take no input; `:disabled` rules style them further.

## Not there yet

- `:nth-child`, `:not` and other pseudo-classes.
- Single sides of `padding` and borders, percentages for sizes, gradients and images.
