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
`:checked`, combined (`button.primary:hover`) or listed (`input, slider`). One class per
selector. No descendant or child selectors. `#id` beats `.class` and states, which beat a type;
between equals the later rule wins.

| Property | Value | Notes |
| --- | --- | --- |
| `color` | colour | text; inherited by children |
| `accent-color` | colour | check marks, slider handles, focus; inherited |
| `gap` | length | space between widgets; inherited |
| `background`, `background-color` | colour | on `selectable` and `tree`, the highlight of a hovered or selected row |
| `title-background` | colour | a window's title bar |
| `border-color`, `border-width` | colour, length | |
| `border-radius` | length | |
| `padding` | one or two lengths | up-and-down, then left-and-right; windows and panels use one |
| `width`, `height` | length | not on windows: use `rect` |
| `box-shadow` | `none`, or a size and optional colour | the shadow under raised parts such as buttons; no offsets |
| `font-size` | `em` or `%` | relative to the parent's text; inherited |
| `opacity`, `translate`, `scale`, `rotate` | see below | |
| `transition`, `animation` | see below | |

Rows and columns show nothing of their own unless a rule gives them a `background`, a
`border-width` with `border-color`, `border-radius` or `padding`.

Colours: `#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`, `rgb()`, `rgba()`, `white`, `black`,
`transparent`. Lengths are in `px`.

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
or `none`. `backwards` shows the first step during the delay; `forwards` keeps the last one. One per widget. Steps
are `from`, `to` or percentages, and take the properties above. The easing applies between each
pair of steps. A missing first or last step uses the widget's own value. It starts when the
widget first gets the animation, and again each time the widget reappears or the animation is
reapplied, for example by `:hover`. Without `forwards`, the widget's own style returns when it has played.

## Not there yet

- Aligning or wrapping inside a row.
- Font family, and font sizes in `px`.
- More than one animation on a widget at a time.
- Immediate-mode widgets do not read CSS.
