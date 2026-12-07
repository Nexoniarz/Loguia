# Proposal: `.ui` (JSON) layout and `.css` style

**Draft. Nothing here is implemented yet.**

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
button          { background: #2a3140; transition: background 120ms ease-out; }
button:hover    { background: #394357; }
button.primary  { background: #3b82f6; }
#save:active    { background: #2563eb; }
```

Behaviour stays in C: load the files, find a node by `id`, read its events.

## How it fits

- The `.ui` loader builds a tree with the existing retained module (`lg_node_add`). Its node
  types are the `type` values. New: a lookup by `id`.
- The CSS side is the real work. Today there is one global `lg_style`; selectors need a style
  per node.
- Both parsers are small and our own, so there are still no dependencies.

## CSS: a small, fixed subset

- Selectors: type, `.class`, `#id`, `:hover`, `:active`, `:focus`, `:checked`. No descendant
  or child selectors at first.
- Properties: `color`, `background`, `border-color`, `border-width`, `border-radius`,
  `padding`, `gap`, `width`, `height`, `box-shadow`, `transition`.
- Anything else is reported as an error with its line number, not silently ignored.

It looks like CSS but is not a browser. No flexbox, cascade layers or units besides `px`.

## Animation

**Suggestion: CSS transitions first, `@keyframes` later only if needed.**

Transitions cover what an interface mostly needs: hover, press, focus, colour and size changes.
The library already has the engine (`lg_animate`) with `linear`, `ease-in`, `ease-out` and
`ease-in-out`, and it honours reduced motion.

What transitions cannot do: loops (a spinner, a pulse), several steps, or an entrance when
something first appears. `@keyframes` would cover those and can be added without changing
files written before.

## To decide

1. Are transitions enough for version 1?
2. Layout: stacked rows plus `row` / `column` containers (what `lg_layout_*` does now), or
   something closer to flexbox?
3. Reload `.ui` and `.css` while the app runs? Handy for design work.
4. Does immediate mode (`lg_button` in C) also obey the CSS, or only `.ui` trees?

My picks: yes; rows and columns; yes; only `.ui` trees at first.
