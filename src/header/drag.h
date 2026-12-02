/* ---------------------------------------------------------------- drag and drop */

/* Drag and drop, inside the program and between programs. What is dragged is offered as one
   or more types: MIME names like "text/plain" and "text/uri-list" (files, one file:// address
   per line, as file managers drag them), or a name of your own ("application/x-my-row") for
   things only your program understands. With LOGUIA_WINDOW, drags go to and come from other
   programs too, in each system's own way: XDND on X11, the data device on Wayland, OLE on
   Windows, the dragging pasteboard on macOS.
       lg_selectable(name, 0);
       if (lg_begin_drag(0)) {                                 the row is being dragged
           lg_drag_offer("application/x-my-row", &index, sizeof index);
           lg_drag_offer("text/plain", name, -1);              -1: a text, up to its 0
           lg_drag_label(name);                                drawn next to the pointer
           lg_end_drag();
       }
       lg_selectable(other, 0);
       if (lg_begin_drop()) {                                  something is dragged over it
           const lg_payload *p = lg_accept_drop("application/x-my-row", 0);
           if (p && p->dropped) move_row(*(const int *)p->data);
           lg_end_drop();
       } */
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
LGDEF int lg_begin_drag(int flags);                         /* after a widget: 1 while it is dragged; then lg_end_drag */
LGDEF void lg_drag_offer(const char *type, const void *data, int size);   /* the best type first; size -1: a text */
LGDEF void lg_drag_label(const char *text);                 /* a label that follows the pointer (lg_draw_* work too) */
LGDEF void lg_end_drag(void);
LGDEF int lg_drag_ended(void);                              /* after the source widget, once: LG_DROP_COPY or LG_DROP_MOVE when it was dropped and taken */
LGDEF int lg_dragging(const char *type);                    /* something offering this type (0: anything) is being dragged */
LGDEF int lg_begin_drop(void);                              /* after a widget: 1 while a drag is over it; then lg_end_drop */
LGDEF int lg_begin_drop_rect(float x, float y, float w, float h);     /* the same for any part of the window */
LGDEF const lg_payload *lg_accept_drop(const char *type, int flags);  /* when the drag offers it: what it is; NULL otherwise */
LGDEF void lg_end_drop(void);
/* For window code of your own (LOGUIA_WINDOW does this itself). A drag from another program:
   lg_input_drag_enter with the types it offers, the pointer with lg_input_mouse_pos; after each
   frame lg_drop_wanted says which type the target under the pointer takes (tell the other
   program: it may be let go or not); once let go, fetch that type's data and pass it to
   lg_input_drop, and the target takes it in the next frame. A drag from here that leaves the
   window: lg_drag_types and lg_drag_data say what it offers; call lg_drag_outside when it
   goes to other programs, and lg_drag_outside_done with what became of it. */
LGDEF void lg_input_drag_enter(const char *const *types, int count);
LGDEF void lg_input_drag_leave(void);
LGDEF const char *lg_drop_wanted(int *action);
LGDEF void lg_input_drop(const char *type, const void *data, int size);
LGDEF int lg_drag_types(const char **types, int max);       /* 0 when nothing is dragged from here */
LGDEF const void *lg_drag_data(const char *type, int *size);
LGDEF int lg_drag_allows_move(void);
LGDEF void lg_drag_outside(void);
LGDEF void lg_drag_returned(void);                          /* it came back over the window: Loguia's own targets take it again */
LGDEF void lg_drag_outside_done(int action);                /* 0: nobody took it */
