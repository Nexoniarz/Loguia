# How Loguia is put together

For people changing Loguia. To *use* it, read [README.md](README.md) and [DOC.md](DOC.md).

## Editing

Change files in `src/`, never `loguia.h`: it is generated.

```sh
cc tools/join.c -o join && ./join     # rebuild loguia.h
./join --check                        # is it up to date?
```

`src/loguia.h` sets the order of the parts. They form one translation unit, so a `static`
function is visible to every part joined after it. A part used before it is defined needs a
forward declaration (mostly in `core/context.h`).

## A frame

1. `lg_input_*` records what happened.
2. `lg_begin_frame` finds the hovered window, closes popups and decides keyboard navigation.
3. Each widget takes space (`lg__place`), handles input (`lg__widget` or `lg__behavior`),
   describes itself (`lg__ax_add`) and draws (`lg__fill`, `lg__text`, ...).
4. `lg_end_frame` sorts draw commands by window layer and clears one-frame input.

Widgets are not objects. What survives a frame lives in the context (`lg__ctx`): windows and
panels in `boxes`, small values such as "is this node open" in the `lg__state` table.

## Styling (`modules/css.c`)

`.css` is read by LibVeyra, a CSS engine linked as a library, through its C API (`veyra_c.h`). Each styled
widget has a `struct lg__css_node`: an element of a mirror tree the engine sees (its type as the tag, its id,
classes and states), linked under its parent as widgets are drawn, frame by frame. `lg__css_apply` restyles the
element with `veyra_restyle_subtree` (the frame's time drives transitions and animations) and reads what the
computed style gives `lg_style` (only properties a rule declared), caching it: a widget whose kind, id,
classes, states, parent and previous sibling are as last frame, with nothing moving and the media unchanged,
keeps last frame's values without asking the engine. `lg__css_enter` / `lg__css_leave` lay those values
over the style while the widget draws, as before. A widget that goes away is forgotten by the engine
(`lg__css_node_free`).

## IDs

A widget's ID is a hash of its label, seeded by the ID stack (`lg__id`). Focus, the held
widget, popups and animations are all found by ID.

## Adding a widget

Write an `lg__name(id, ...)` that does the work and a public `lg_name(label, ...)` that calls it
with `lg__id(label)`. The retained module can then reuse the inner one.

Follow `lg__button` in `core/widgets.c`. Then:

- declare it in `src/header/core.h` and document it in `DOC.md`;
- add it to `modules/retained.c`, and to `modules/ui.c` and `modules/css.c` (its element name), if it should have it;
- add checks to `examples/headless.c`.

## Names

`lg_` is public, `lg__` is internal, `LOGUIA_` is a compile-time switch. The core is C99, must
also compile as C++, and does not use `<math.h>`.

## Testing

`examples/headless.c` is the test suite (commands in [README.md](README.md#working-on-loguia)).
It also saves pictures: for a change that should look the same, save them before and after and
compare with `diff -r`.

## Where it is tangled

Known rough edges, worth knowing before you touch them:

- `lg__ctx` holds the state of every feature in one struct.
- `lg__edit` (`core/edit.c`) is still long: focus, mouse, layout and row drawing, with `#ifdef`
  branches for shaping and Windows.
- The Windows accessibility bridge is called from inside the core (`lg__uia_record_*`).
- Modules reach into core internals: retained reads `lg__c` directly.
- Many allocations in the core are not checked for failure.
