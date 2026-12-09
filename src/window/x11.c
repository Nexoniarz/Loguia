/* ---------------------------------------------------------------- X11 (Linux, BSD; under Wayland through XWayland) */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <locale.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <wchar.h>

static struct {
    Display *dpy;
    Window win;
    GC gc;
    XImage *img;
    XIM im;
    XIC ic;
    XIMCallback pe_cb[4];           /* the input method tells what it is composing (start, done, draw, caret) */
    unsigned int pe[256];
    int pe_len, pe_caret;
    XPoint spot;
    Atom wm_delete, clipboard, utf8, targets, prop;
    int bgr;
    Cursor cursors[3];
    int cursor;
    int focused, moved;             /* for screen readers: has the keyboard; moved or focus changed since they were told */
    struct timespec last;
#ifdef LOGUIA_GL3
    void *gl_lib, *gl_context;
#endif
    struct {                        /* drag and drop, XDND (version 5) */
        Atom aware, enter, position, status, leave, drop, finished, selection, type_list, copy, move, got;
        /* a drag from another program over us */
        Window from;
        int status_due;             /* it asked whether it can be let go here: answered after the next frame */
        Atom atoms[LOGUIA_DRAG_TYPES];      /* what each type we told Loguia about is called in X */
        int natoms;
        /* a drag from us over other programs */
        int out, to_version, accepted, finishing;
        Window to;
        Atom action;
        Time time;
    } dnd;
} lg__x;

/* Xlib ends the program on any error by default. The ones that can happen here are harmless:
   another program asked for the clipboard and left, or the window was destroyed from outside. */
static int lg__x_error(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }

static int lg__x_key(KeySym k) {
    switch (k) {
    case XK_Left: return LG_KEY_LEFT;           case XK_Right: return LG_KEY_RIGHT;
    case XK_Up: return LG_KEY_UP;               case XK_Down: return LG_KEY_DOWN;
    case XK_Home: return LG_KEY_HOME;           case XK_End: return LG_KEY_END;
    case XK_BackSpace: return LG_KEY_BACKSPACE; case XK_Delete: return LG_KEY_DELETE;
    case XK_Return: case XK_KP_Enter: return LG_KEY_ENTER;
    case XK_Tab: case XK_ISO_Left_Tab: return LG_KEY_TAB;
    case XK_Escape: return LG_KEY_ESCAPE;       case XK_space: return LG_KEY_SPACE;
    case XK_Prior: return LG_KEY_PAGE_UP;       case XK_Next: return LG_KEY_PAGE_DOWN;
    case XK_Control_L: case XK_Control_R: return LG_KEY_CTRL;
    case XK_Shift_L: case XK_Shift_R: return LG_KEY_SHIFT;
    case XK_a: return LG_KEY_A;                 case XK_c: return LG_KEY_C;
    case XK_v: return LG_KEY_V;                 case XK_x: return LG_KEY_X;
    case XK_z: return LG_KEY_Z;                 case XK_y: return LG_KEY_Y;
    case XK_n: return LG_KEY_N;                 case XK_p: return LG_KEY_P;
    case XK_comma: return LG_KEY_COMMA;
    case XK_s: return LG_KEY_S;
    }
    return LG_KEY_NONE;
}
/* the word being composed, as the input method describes it piece by piece */
static void lg__x_compose(void) {
    char out[256 * 4 + 1];
    int n = 0, i, caret = -1;
    for (i = 0; i < lg__x.pe_len && n < (int)sizeof out - 5; i++) {
        if (i == lg__x.pe_caret) caret = n;
        n += lg__utf8_put(lg__x.pe[i], out + n);
    }
    out[n] = 0;
    lg_input_compose(out, caret);
    lg__w.idle = 3;
}
static int lg__x_pe_start(XIC ic, XPointer user, XPointer data) { (void)ic; (void)user; (void)data; lg__x.pe_len = lg__x.pe_caret = 0; return -1; }
static void lg__x_pe_done(XIC ic, XPointer user, XPointer data) { (void)ic; (void)user; (void)data; lg__x.pe_len = lg__x.pe_caret = 0; lg__x_compose(); }
static void lg__x_pe_draw(XIC ic, XPointer user, XPointer data) {
    XIMPreeditDrawCallbackStruct *d = (XIMPreeditDrawCallbackStruct *)data;
    unsigned int add[256];
    int n = 0, first = d->chg_first, len = d->chg_length, i, keep;
    (void)ic; (void)user;
    if (d->text && d->text->encoding_is_wchar && d->text->string.wide_char)
        for (i = 0; i < d->text->length && n < 256; i++) add[n++] = (unsigned int)d->text->string.wide_char[i];
    else if (d->text && !d->text->encoding_is_wchar && d->text->string.multi_byte) {
        wchar_t wide[256];
        int k = (int)mbstowcs(wide, d->text->string.multi_byte, 256);
        for (i = 0; i < k && n < 256; i++) add[n++] = (unsigned int)wide[i];
    }
    if (first < 0) first = 0;
    if (first > lg__x.pe_len) first = lg__x.pe_len;
    if (len < 0) len = 0;
    if (len > lg__x.pe_len - first) len = lg__x.pe_len - first;
    keep = lg__x.pe_len - first - len;
    if (first + n + keep > 256) n = 256 - first - keep;
    memmove(lg__x.pe + first + n, lg__x.pe + first + len, (size_t)keep * sizeof *lg__x.pe);
    memcpy(lg__x.pe + first, add, (size_t)n * sizeof *add);
    lg__x.pe_len = first + n + keep;
    lg__x.pe_caret = d->caret < 0 ? 0 : d->caret > lg__x.pe_len ? lg__x.pe_len : d->caret;
    lg__x_compose();
}
static void lg__x_pe_caret(XIC ic, XPointer user, XPointer data) {
    XIMPreeditCaretCallbackStruct *c = (XIMPreeditCaretCallbackStruct *)data;
    int at = lg__x.pe_caret;
    (void)ic; (void)user;
    switch (c->direction) {
    case XIMForwardChar: at++; break;
    case XIMBackwardChar: at--; break;
    case XIMLineStart: at = 0; break;
    case XIMLineEnd: at = lg__x.pe_len; break;
    case XIMAbsolutePosition: at = c->position; break;
    default: break;
    }
    lg__x.pe_caret = c->position = at < 0 ? 0 : at > lg__x.pe_len ? lg__x.pe_len : at;
    lg__x_compose();
}
/* the input method's list of candidates goes where the caret is */
static void lg__x_ime(void) {
    float x, y, w, h;
    XPoint at;
    XVaNestedList list;
    if (!lg__x.ic || !lg_ime_rect(&x, &y, &w, &h)) return;
    at.x = (short)(x * lg__w.scale); at.y = (short)((y + h) * lg__w.scale);
    if (at.x == lg__x.spot.x && at.y == lg__x.spot.y) return;
    lg__x.spot = at;
    list = XVaCreateNestedList(0, XNSpotLocation, &at, (char *)0);
    XSetICValues(lg__x.ic, XNPreeditAttributes, list, (char *)0);
    XFree(list);
}
static void lg__x_resize(int w, int h) {
    if (lg__x.img) { lg__x.img->data = 0; XDestroyImage(lg__x.img); }       /* the pixels are ours, not Xlib's */
    lg__w_size(w, h);
    lg__x.img = XCreateImage(lg__x.dpy, DefaultVisual(lg__x.dpy, DefaultScreen(lg__x.dpy)),
                             (unsigned int)DefaultDepth(lg__x.dpy, DefaultScreen(lg__x.dpy)), ZPixmap, 0, (char *)lg__w.px,
                             (unsigned int)lg__w.w, (unsigned int)lg__w.h, 32, 0);
    lg__x.img->byte_order = LSBFirst;
}
/* another program asks for the text we copied */
static void lg__x_give(XSelectionRequestEvent *q) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xselection.type = SelectionNotify;
    ev.xselection.requestor = q->requestor; ev.xselection.selection = q->selection;
    ev.xselection.target = q->target; ev.xselection.time = q->time;
    ev.xselection.property = q->property ? q->property : q->target;
    if (q->target == lg__x.targets) {
        Atom list[3];
        list[0] = lg__x.targets; list[1] = lg__x.utf8; list[2] = XA_STRING;
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, XA_ATOM, 32, PropModeReplace, (unsigned char *)list, 3);
    } else if ((q->target == lg__x.utf8 || q->target == XA_STRING) && lg__w.clip) {
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, q->target, 8, PropModeReplace,
                        (unsigned char *)lg__w.clip, (int)strlen(lg__w.clip));
    } else ev.xselection.property = None;
    XSendEvent(lg__x.dpy, q->requestor, False, 0, &ev);
}

/* ---- drag and drop (XDND): https://freedesktop.org/wiki/Specifications/XDND */
static void lg__x_dnd_send(Window to, Atom what, long l1, long l2, long l3, long l4) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage;
    ev.xclient.window = to;
    ev.xclient.message_type = what;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = (long)lg__x.win;
    ev.xclient.data.l[1] = l1; ev.xclient.data.l[2] = l2; ev.xclient.data.l[3] = l3; ev.xclient.data.l[4] = l4;
    XSendEvent(lg__x.dpy, to, False, NoEventMask, &ev);
}
static int lg__x_is_text(const char *name) {        /* what other programs call plain UTF-8 text */
    return !strcmp(name, "UTF8_STRING") || !strcmp(name, "text/plain;charset=utf-8") || !strcmp(name, "text/plain;charset=UTF-8");
}
/* XDND names the drop's actions with atoms */
static int lg__x_action(Atom a) { return a == lg__x.dnd.move ? LG_DROP_MOVE : a ? LG_DROP_COPY : 0; }

/* in: another program's drag came in. Its types go to Loguia under the names Loguia's programs use. */
static void lg__x_dnd_enter(XClientMessageEvent *m) {
    Atom list[64], *types = list, type;
    unsigned char *data = 0;
    unsigned long n = 0, left, i;
    int format, k, text = -1;
    const char *names[LOGUIA_DRAG_TYPES];
    char *owned[LOGUIA_DRAG_TYPES];
    lg__x.dnd.from = (Window)m->data.l[0];
    lg__x.dnd.natoms = 0;
    if (m->data.l[1] & 1) {             /* more than three: they are in a list on its window */
        if (XGetWindowProperty(lg__x.dpy, lg__x.dnd.from, lg__x.dnd.type_list, 0, 64, False, XA_ATOM, &type, &format, &n, &left, &data) == Success && data)
            types = (Atom *)data;
        else n = 0;
    } else for (i = 0; i < 3; i++) if (m->data.l[2 + i]) list[n++] = (Atom)m->data.l[2 + i];
    for (i = 0; i < n && lg__x.dnd.natoms < LOGUIA_DRAG_TYPES; i++) {
        char *name = XGetAtomName(lg__x.dpy, types[i]);
        if (!name) continue;
        k = lg__x.dnd.natoms;
        if (lg__x_is_text(name) || !strcmp(name, "text/plain") || !strcmp(name, "STRING")) {
            if (text >= 0) {            /* one text/plain is enough: the UTF-8 one is the best */
                if (lg__x_is_text(name)) lg__x.dnd.atoms[text] = types[i];
                XFree(name);
                continue;
            }
            text = k;
            owned[k] = 0;
            names[k] = "text/plain";
            XFree(name);
        } else names[k] = owned[k] = name;
        lg__x.dnd.atoms[k] = types[i];
        lg__x.dnd.natoms++;
    }
    lg_input_drag_enter(names, lg__x.dnd.natoms);
    for (k = 0; k < lg__x.dnd.natoms; k++) if (owned[k]) XFree(owned[k]);
    if (data) XFree(data);
}
static Atom lg__x_dnd_atom_of(const char *name) {
    int k;
    for (k = 0; k < lg__x.dnd.natoms; k++) {
        char *n = XGetAtomName(lg__x.dpy, lg__x.dnd.atoms[k]);
        int same = n && (!strcmp(n, name) || (!strcmp(name, "text/plain") && (lg__x_is_text(n) || !strcmp(n, "STRING"))));
        if (n) XFree(n);
        if (same) return lg__x.dnd.atoms[k];
    }
    return None;
}
static void lg__x_dnd_position(XClientMessageEvent *m) {
    int x = 0, y = 0;
    Window child;
    if ((Window)m->data.l[0] != lg__x.dnd.from) return;
    XTranslateCoordinates(lg__x.dpy, DefaultRootWindow(lg__x.dpy), lg__x.win, (int)((unsigned long)m->data.l[2] >> 16), (int)(m->data.l[2] & 0xFFFF), &x, &y, &child);
    lg_input_mouse_pos((float)x / lg__w.scale, (float)y / lg__w.scale);
    lg__x.dnd.status_due = 1;
    lg__w.idle = 1;
}
/* after a frame: can it be let go where the pointer is? */
static void lg__x_dnd_answer(void) {
    int action = 0;
    const char *want;
    if (!lg__x.dnd.from || !lg__x.dnd.status_due) return;
    want = lg_drop_wanted(&action);
    lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.status, want ? 3 : 2, 0, 0, (long)(!want ? None : action == LG_DROP_MOVE ? lg__x.dnd.move : lg__x.dnd.copy));
    lg__x.dnd.status_due = 0;
}
static void lg__x_dnd_drop(XClientMessageEvent *m) {
    const char *want = lg_drop_wanted(0);
    Atom a = want ? lg__x_dnd_atom_of(want) : None;
    if ((Window)m->data.l[0] != lg__x.dnd.from) return;
    if (a == None) {                    /* let go where nothing takes it */
        lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.finished, 0, None, 0, 0);
        lg__x.dnd.from = 0;
        lg_input_drag_leave();
        return;
    }
    XConvertSelection(lg__x.dpy, lg__x.dnd.selection, a, lg__x.dnd.got, lg__x.win, (Time)m->data.l[2]);
}
/* the dropped data arrived */
static void lg__x_dnd_got(XSelectionEvent *e) {
    Atom type;
    int format, action = 0;
    unsigned long n = 0, left;
    unsigned char *data = 0;
    const char *want = lg_drop_wanted(&action);
    if (e->property != None &&
        XGetWindowProperty(lg__x.dpy, lg__x.win, lg__x.dnd.got, 0, 1 << 22, True, AnyPropertyType, &type, &format, &n, &left, &data) == Success && data && want)
        lg_input_drop(want, data, (int)(n * (unsigned long)(format / 8)));
    else lg_input_drag_leave();
    if (data) XFree(data);
    if (lg__x.dnd.from)
        lg__x_dnd_send(lg__x.dnd.from, lg__x.dnd.finished, want && e->property != None ? 1 : 0,
                       (long)(want && e->property != None ? (action == LG_DROP_MOVE ? lg__x.dnd.move : lg__x.dnd.copy) : None), 0, 0);
    lg__x.dnd.from = 0;
}

/* out: the window under the pointer that speaks XDND, and its version (0: none) */
static Window lg__x_dnd_target(int rx, int ry, int *version) {
    Window root = DefaultRootWindow(lg__x.dpy), w = root, child = None;
    int x, y, depth;
    *version = 0;
    for (depth = 0; depth < 16; depth++) {
        Atom type;
        int format;
        unsigned long n, left;
        unsigned char *data = 0;
        if (!XTranslateCoordinates(lg__x.dpy, root, w, rx, ry, &x, &y, &child) || child == None) return None;
        w = child;
        if (XGetWindowProperty(lg__x.dpy, w, lg__x.dnd.aware, 0, 1, False, XA_ATOM, &type, &format, &n, &left, &data) == Success && data) {
            if (n) *version = (int)*(Atom *)data;
            XFree(data);
            if (*version) return w;
        } else if (data) XFree(data);
    }
    return None;
}
/* the types a drag from here offers, as X names them (text also under the names others look for) */
static int lg__x_dnd_offer(Atom *atoms, int max) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, k = 0;
    for (i = 0; i < n && k < max; i++) {
        if (!strcmp(types[i], "text/plain") && k + 4 <= max) {
            atoms[k++] = lg__x.utf8;
            atoms[k++] = XInternAtom(lg__x.dpy, "text/plain;charset=utf-8", False);
            atoms[k++] = XInternAtom(lg__x.dpy, "text/plain", False);
            atoms[k++] = XA_STRING;
        } else atoms[k++] = XInternAtom(lg__x.dpy, types[i], False);
    }
    return k;
}
static void lg__x_dnd_motion(int rx, int ry, Time time) {
    int version = 0, inside;
    Window to;
    if (lg_drag_types(0, 0) == 0) return;
    inside = rx >= 0;
    if (inside) {                       /* over our own window? */
        int x, y;
        Window child;
        XTranslateCoordinates(lg__x.dpy, DefaultRootWindow(lg__x.dpy), lg__x.win, rx, ry, &x, &y, &child);
        inside = x >= 0 && y >= 0 && x < lg__w.w && y < lg__w.h;
    }
    if (!lg__x.dnd.out) {
        if (inside) return;
        lg__x.dnd.out = 1;              /* it left: other programs may take it now */
        lg__x.dnd.to = None;
        lg_drag_outside();
        XSetSelectionOwner(lg__x.dpy, lg__x.dnd.selection, lg__x.win, time);
        {
            Atom atoms[LOGUIA_DRAG_TYPES + 3];
            int n = lg__x_dnd_offer(atoms, LOGUIA_DRAG_TYPES + 3);
            XChangeProperty(lg__x.dpy, lg__x.win, lg__x.dnd.type_list, XA_ATOM, 32, PropModeReplace, (unsigned char *)atoms, n);
        }
    }
    to = inside ? None : lg__x_dnd_target(rx, ry, &version);
    if (to == lg__x.win) to = None;
    if (to != lg__x.dnd.to) {
        if (lg__x.dnd.to) lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.leave, 0, 0, 0, 0);
        lg__x.dnd.to = to;
        lg__x.dnd.accepted = 0;
        lg__x.dnd.action = None;
        if (to) {
            Atom atoms[LOGUIA_DRAG_TYPES + 3];
            int n = lg__x_dnd_offer(atoms, LOGUIA_DRAG_TYPES + 3);
            lg__x.dnd.to_version = version < 5 ? version : 5;
            lg__x_dnd_send(to, lg__x.dnd.enter, ((long)lg__x.dnd.to_version << 24) | (n > 3 ? 1 : 0),
                           n > 0 ? (long)atoms[0] : 0, n > 1 ? (long)atoms[1] : 0, n > 2 ? (long)atoms[2] : 0);
        }
    }
    if (inside) {                       /* back over us: our own targets have it again */
        lg__x.dnd.out = 0;
        lg_drag_returned();
        return;
    }
    if (to) lg__x_dnd_send(to, lg__x.dnd.position, 0, ((long)rx << 16) | (ry & 0xFFFF), (long)time,
                           (long)(lg_drag_allows_move() ? lg__x.dnd.move : lg__x.dnd.copy));
    lg__x.dnd.time = time;
}
static void lg__x_dnd_release(Time time) {
    if (!lg__x.dnd.out) return;
    if (lg__x.dnd.to && lg__x.dnd.accepted) {
        lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.drop, 0, (long)time, 0, 0);
        lg__x.dnd.finishing = 1;        /* it asks for the data, then says it is finished */
    } else {
        if (lg__x.dnd.to) lg__x_dnd_send(lg__x.dnd.to, lg__x.dnd.leave, 0, 0, 0, 0);
        lg_drag_outside_done(0);
        lg__x.dnd.to = None;
    }
    lg__x.dnd.out = 0;
}
/* another program asks for what we drag */
static void lg__x_dnd_give(XSelectionRequestEvent *q) {
    XEvent ev;
    char *name = XGetAtomName(lg__x.dpy, q->target);
    const void *data = 0;
    int size = 0;
    memset(&ev, 0, sizeof ev);
    ev.xselection.type = SelectionNotify;
    ev.xselection.requestor = q->requestor; ev.xselection.selection = q->selection;
    ev.xselection.target = q->target; ev.xselection.time = q->time;
    ev.xselection.property = q->property ? q->property : q->target;
    if (q->target == lg__x.targets) {
        Atom atoms[LOGUIA_DRAG_TYPES + 4];
        int n = lg__x_dnd_offer(atoms + 1, LOGUIA_DRAG_TYPES + 3);
        atoms[0] = lg__x.targets;
        XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, XA_ATOM, 32, PropModeReplace, (unsigned char *)atoms, n + 1);
    } else {
        if (name) data = lg_drag_data(name, &size);
        if (!data && name && (lg__x_is_text(name) || !strcmp(name, "STRING"))) data = lg_drag_data("text/plain", &size);
        if (data) XChangeProperty(lg__x.dpy, q->requestor, ev.xselection.property, q->target, 8, PropModeReplace, (const unsigned char *)data, size);
        else ev.xselection.property = None;
    }
    if (name) XFree(name);
    XSendEvent(lg__x.dpy, q->requestor, False, 0, &ev);
}
static int lg__x_dnd_message(XClientMessageEvent *m) {
    Atom t = m->message_type;
    if (t != lg__x.dnd.enter && t != lg__x.dnd.position && t != lg__x.dnd.leave && t != lg__x.dnd.drop && t != lg__x.dnd.status && t != lg__x.dnd.finished) return 0;
    if (m->message_type == lg__x.dnd.enter) lg__x_dnd_enter(m);
    else if (m->message_type == lg__x.dnd.position) lg__x_dnd_position(m);
    else if (m->message_type == lg__x.dnd.leave) { if ((Window)m->data.l[0] == lg__x.dnd.from) { lg__x.dnd.from = 0; lg_input_drag_leave(); } }
    else if (m->message_type == lg__x.dnd.drop) lg__x_dnd_drop(m);
    else if (m->message_type == lg__x.dnd.status) {
        if ((Window)m->data.l[0] == lg__x.dnd.to) { lg__x.dnd.accepted = (int)(m->data.l[1] & 1); lg__x.dnd.action = (Atom)m->data.l[4]; }
    } else if (m->message_type == lg__x.dnd.finished) {
        if ((Window)m->data.l[0] == lg__x.dnd.to && lg__x.dnd.finishing) {
            int ok = lg__x.dnd.to_version < 5 || (m->data.l[1] & 1);
            Atom a = lg__x.dnd.to_version >= 5 ? (Atom)m->data.l[2] : lg__x.dnd.action;
            lg_drag_outside_done(ok ? (lg__x_action(a) ? lg__x_action(a) : LG_DROP_COPY) : 0);
            lg__x.dnd.to = None;
            lg__x.dnd.finishing = 0;
        }
    }
    return 1;
}
static void lg__x_event(XEvent *ev) {
    lg__w.idle = 3;
    switch (ev->type) {
    case ClientMessage:
        if (!lg__x_dnd_message(&ev->xclient) && (Atom)ev->xclient.data.l[0] == lg__x.wm_delete) lg__w.open = 0;
        break;
    case ConfigureNotify:
        lg__x.moved = 1;
        if (ev->xconfigure.width != lg__w.w || ev->xconfigure.height != lg__w.h) lg__x_resize(ev->xconfigure.width, ev->xconfigure.height);
        break;
    case MotionNotify:
        lg_input_mouse_pos((float)ev->xmotion.x / lg__w.scale, (float)ev->xmotion.y / lg__w.scale);
        if (ev->xmotion.state & Button1Mask) lg__x_dnd_motion(ev->xmotion.x_root, ev->xmotion.y_root, ev->xmotion.time);
        break;
    case ButtonPress: case ButtonRelease: {
        int b = (int)ev->xbutton.button, down = ev->type == ButtonPress;
        lg_input_mouse_pos((float)ev->xbutton.x / lg__w.scale, (float)ev->xbutton.y / lg__w.scale);
        if (b == 4 || b == 5) { if (down) lg_input_scroll(0, b == 4 ? 1.0f : -1.0f); }      /* the wheel is buttons 4 and 5 */
        else if (b >= 1 && b <= 3) lg_input_mouse_button(b == 1 ? 0 : b == 3 ? 1 : 2, down);
        if (b == 1 && !down) lg__x_dnd_release(ev->xbutton.time);
        break;
    }
    case KeyPress: {
        char text[64];
        const char *p = text, *end;
        int n;
        KeySym sym = 0;
        Status status;
        lg_input_key(lg__x_key(XLookupKeysym(&ev->xkey, 0)), 1);
        if (lg__x.ic) n = Xutf8LookupString(lg__x.ic, &ev->xkey, text, (int)sizeof text - 1, &sym, &status);
        else n = XLookupString(&ev->xkey, text, (int)sizeof text - 1, &sym, 0);
        if (n < 0 || n >= (int)sizeof text) n = 0;
        for (end = text + n; p < end;) { unsigned int cp; p = lg__utf8(p, end, &cp); lg_input_char(cp); }
        break;
    }
    case KeyRelease: lg_input_key(lg__x_key(XLookupKeysym(&ev->xkey, 0)), 0); break;
    case MappingNotify: XRefreshKeyboardMapping(&ev->xmapping); break;      /* the keyboard layout changed */
    case DestroyNotify: lg__w.open = 0; break;
    case FocusIn: if (lg__x.ic) XSetICFocus(lg__x.ic); lg__x.focused = lg__x.moved = 1; break;
    case FocusOut:
        lg__x.focused = 0; lg__x.moved = 1;
        lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0);
        if (lg__x.ic) XUnsetICFocus(lg__x.ic);
        break;
    case SelectionRequest:
        if (ev->xselectionrequest.selection == lg__x.dnd.selection) lg__x_dnd_give(&ev->xselectionrequest);
        else lg__x_give(&ev->xselectionrequest);
        break;
    case SelectionNotify: if (ev->xselection.property == lg__x.dnd.got || (ev->xselection.selection == lg__x.dnd.selection)) lg__x_dnd_got(&ev->xselection); break;
    }
}
static void lg__x_set_clip(void *user, const char *text) {
    (void)user;
    lg__w_keep(text, strlen(text));
    XSetSelectionOwner(lg__x.dpy, lg__x.clipboard, lg__x.win, CurrentTime);
}
/* the property a selection answered with; the caller XFrees *data */
static int lg__x_take(Atom *type, unsigned char **data, unsigned long *n) {
    int format;
    unsigned long left;
    *data = 0;
    if (XGetWindowProperty(lg__x.dpy, lg__x.win, lg__x.prop, 0, 1 << 24, True, AnyPropertyType, type, &format, n, &left, data) != Success) return 0;
    if (format != 8) *n = 0;
    return 1;
}
static int lg__x_wait(int type, XEvent *ev) {
    int tries;
    for (tries = 0; tries < 100; tries++) {         /* the other program answers within a second, or we give up */
        struct pollfd fd;
        if (XCheckTypedWindowEvent(lg__x.dpy, lg__x.win, type, ev)) return 1;
        fd.fd = ConnectionNumber(lg__x.dpy); fd.events = POLLIN;
        poll(&fd, 1, 10);
    }
    return 0;
}
static int lg__x_add(unsigned char **all, size_t *size, const unsigned char *data, unsigned long n) {
    unsigned char *more;
    if (n > (64u << 20) - *size) return 0;
    more = (unsigned char *)LOGUIA_MALLOC(*size + n + 1);
    if (!more) return 0;
    if (*size) memcpy(more, *all, *size);
    memcpy(more + *size, data, n);
    LOGUIA_FREE(*all);
    *all = more; *size += n;
    more[*size] = 0;
    return 1;
}
/* What another program has on the clipboard as target, whole; large things arrive in pieces
   (INCR). *kind is the type the owner says it is. NULL when there is nothing; else LOGUIA_FREE. */
static unsigned char *lg__x_read(Atom target, Atom *kind, size_t *size) {
    Atom incr = XInternAtom(lg__x.dpy, "INCR", False), type;
    XWindowAttributes had;
    XEvent ev;
    unsigned char *data, *all = 0;
    unsigned long n;
    int whole = 0;
    *kind = None; *size = 0;
    XGetWindowAttributes(lg__x.dpy, lg__x.win, &had);
    XSelectInput(lg__x.dpy, lg__x.win, had.your_event_mask | PropertyChangeMask);
    XConvertSelection(lg__x.dpy, lg__x.clipboard, target, lg__x.prop, lg__x.win, CurrentTime);
    XFlush(lg__x.dpy);
    if (lg__x_wait(SelectionNotify, &ev) && ev.xselection.property != None) {
        while (XCheckTypedWindowEvent(lg__x.dpy, lg__x.win, PropertyNotify, &ev)) {}   /* from before the answer was taken */
        if (lg__x_take(&type, &data, &n) && data) {                                 /* taking it asks for the next piece */
            if (type != incr) { *kind = type; whole = lg__x_add(&all, size, data, n); }
            XFree(data);
            if (type == incr) {
                XFlush(lg__x.dpy);
                while (lg__x_wait(PropertyNotify, &ev)) {
                    if (ev.xproperty.atom != lg__x.prop || ev.xproperty.state != PropertyNewValue) continue;
                    if (!lg__x_take(&type, &data, &n) || !data) break;
                    XFlush(lg__x.dpy);
                    if (!n) { XFree(data); whole = 1; break; }                      /* an empty piece ends it */
                    *kind = type;
                    if (!lg__x_add(&all, size, data, n)) { XFree(data); break; }
                    XFree(data);
                }
            }
        }
    }
    XSelectInput(lg__x.dpy, lg__x.win, had.your_event_mask);
    if (whole && *size) return all;
    LOGUIA_FREE(all);
    *size = 0;
    return 0;
}
static const char *lg__x_get_clip(void *user) {
    Atom kind;
    size_t n;
    unsigned char *data;
    (void)user;
    if (XGetSelectionOwner(lg__x.dpy, lg__x.clipboard) == lg__x.win) return lg__w.clip ? lg__w.clip : "";
    data = lg__x_read(lg__x.utf8, &kind, &n);
    /* some owners answer any request with what they have, a picture too */
    if (data && (kind == lg__x.utf8 || kind == XA_STRING)) lg__w_keep((const char *)data, n); else lg__w_keep("", 0);
    LOGUIA_FREE(data);
    return lg__w.clip ? lg__w.clip : "";
}
static void lg__x_get_picture(void) {
    Atom png = XInternAtom(lg__x.dpy, "image/png", False), kind;
    size_t n;
    if (XGetSelectionOwner(lg__x.dpy, lg__x.clipboard) == lg__x.win) return;     /* Loguia only puts text there */
    lg__clip_picture = lg__x_read(png, &kind, &n);
    lg__clip_picture_size = (int)n;
}
#ifdef LOGUIA_GL3
/* GLX is loaded while running: no GL headers or libraries are needed to build, and a system
   without them still gets a window. */
static struct {
    void **(*choose)(Display *, int, const int *, int *);
    XVisualInfo *(*visual)(Display *, void *);
    int (*current)(Display *, unsigned long, void *);
    void (*swap)(Display *, unsigned long);
    void (*destroy)(Display *, void *);
    lg_gl3_proc (*address)(const unsigned char *);
    void *config;
} lg__glx;

static lg_gl3_proc lg__x_gl_load(const char *name) {
    lg_gl3_proc f = lg__glx.address((const unsigned char *)name);
    return f ? f : lg__wgpu_proc(dlsym(lg__x.gl_lib, name));
}
static int lg__x_gl_sym(void *to, const char *name) {
    void *p = dlsym(lg__x.gl_lib, name);
    memcpy(to, &p, sizeof p);
    return p != 0;
}
/* before the window exists: the picture format it has to be made with, or NULL */
static XVisualInfo *lg__x_gl_choose(Display *d, int screen) {
    static const int want[] = { 0x8012 /* X renderable */, 1, 0x8010 /* drawable */, 1 /* window */, 0x8011 /* render */, 1 /* RGBA */,
                                8, 8, 9, 8, 10, 8, 5 /* double buffer */, 1, 0 };
    XVisualInfo *found = 0;
    void **configs;
    int n = 0, i;
    if (lg__wgpu_wanted() < 0) return 0;
    lg__x.gl_lib = dlopen("libGL.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lg__x.gl_lib) lg__x.gl_lib = dlopen("libGL.so", RTLD_NOW | RTLD_LOCAL);
    if (!lg__x.gl_lib) return 0;
    if (!lg__x_gl_sym(&lg__glx.choose, "glXChooseFBConfig") || !lg__x_gl_sym(&lg__glx.visual, "glXGetVisualFromFBConfig") ||
        !lg__x_gl_sym(&lg__glx.current, "glXMakeCurrent") || !lg__x_gl_sym(&lg__glx.swap, "glXSwapBuffers") ||
        !lg__x_gl_sym(&lg__glx.destroy, "glXDestroyContext") || !lg__x_gl_sym(&lg__glx.address, "glXGetProcAddressARB")) return 0;
    configs = lg__glx.choose(d, screen, want, &n);
    for (i = 0; configs && i < n && !found; i++) {      /* 24 bits: a see-through format would show the desktop */
        XVisualInfo *v = lg__glx.visual(d, configs[i]);
        if (v && v->depth == DefaultDepth(d, screen) && v->red_mask == DefaultVisual(d, screen)->red_mask) { found = v; lg__glx.config = configs[i]; }
        else if (v) XFree(v);
    }
    if (configs) XFree(configs);
    return found;
}
static void lg__x_gl_stop(void) {
    if (lg__x.gl_context) {
        if (lg__wgpu.renderer) lg_gl3_destroy(lg__wgpu.renderer);
        lg__glx.current(lg__x.dpy, 0, 0);
        lg__glx.destroy(lg__x.dpy, lg__x.gl_context);
        lg__x.gl_context = 0;
    }
    memset(&lg__wgpu, 0, sizeof lg__wgpu);
}
static void lg__x_gl_start(void) {
    static const int version[] = { 0x2091 /* major */, 3, 0x2092 /* minor */, 3, 0x9126 /* profile */, 1 /* core */, 0 };
    void *(*create)(Display *, void *, void *, int, const int *);
    void (*interval)(Display *, unsigned long, int);
    lg_gl3_proc f = lg__glx.address((const unsigned char *)"glXCreateContextAttribsARB");
    memcpy(&create, &f, sizeof f);
    if (!create) return;
    lg__x.gl_context = create(lg__x.dpy, lg__glx.config, 0, 1, version);
    XSync(lg__x.dpy, False);                /* a refusal arrives as an error, which is ignored */
    if (!lg__x.gl_context) return;
    if (!lg__glx.current(lg__x.dpy, lg__x.win, lg__x.gl_context) || !lg__wgpu_start(lg__x_gl_load)) { lg__x_gl_stop(); return; }
    f = lg__glx.address((const unsigned char *)"glXSwapIntervalEXT");
    memcpy(&interval, &f, sizeof f);
    if (interval) interval(lg__x.dpy, lg__x.win, 1);
}
#endif
/* what window managers read for a dock: its type, its place, the strip it keeps free, every desktop.
   px, py, pw, ph are in device pixels. */
static void lg__x_panel_props(int px, int py, int pw, int ph) {
    Display *d = lg__x.dpy;
    Atom type = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), dock = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    Atom state[3] = { XInternAtom(d, "_NET_WM_STATE_STICKY", False), XInternAtom(d, "_NET_WM_STATE_SKIP_TASKBAR", False),
                      XInternAtom(d, "_NET_WM_STATE_SKIP_PAGER", False) };
    long all = (long)0xFFFFFFFF, strut[12] = { 0 };
    int res = (int)((float)lg__panel_reserve * lg__w.scale);
    XSizeHints hints;
    memset(&hints, 0, sizeof hints);
    hints.flags = PPosition | USPosition | PMinSize | PMaxSize;
    hints.x = px; hints.y = py;
    hints.min_width = hints.max_width = pw;
    hints.min_height = hints.max_height = ph;
    XSetWMNormalHints(d, lg__x.win, &hints);
    XMoveWindow(d, lg__x.win, px, py);
    XChangeProperty(d, lg__x.win, type, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dock, 1);
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_STATE", False), XA_ATOM, 32, PropModeReplace, (unsigned char *)state, 3);
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_DESKTOP", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&all, 1);
    if (res > 0) {      /* left, right, top, bottom, then each one's start and end along its edge */
        if (lg__panel_edge == LG_PANEL_LEFT) { strut[0] = res; strut[4] = py; strut[5] = py + ph - 1; }
        if (lg__panel_edge == LG_PANEL_RIGHT) { strut[1] = res; strut[6] = py; strut[7] = py + ph - 1; }
        if (lg__panel_edge == LG_PANEL_TOP) { strut[2] = res; strut[8] = px; strut[9] = px + pw - 1; }
        if (lg__panel_edge == LG_PANEL_BOTTOM) { strut[3] = res; strut[10] = px; strut[11] = px + pw - 1; }
    }
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
}
/* lg_window_set_rect: x, y, w, h in logical pixels. A panel keeps its hints and strut in step. */
static void lg__x_place(int x, int y, int w, int h) {
    int px = (int)((float)x * lg__w.scale), py = (int)((float)y * lg__w.scale);
    int pw = (int)((float)w * lg__w.scale), ph = (int)((float)h * lg__w.scale);
    if (lg__panel_edge) { lg__panel_x = x; lg__panel_y = y; lg__x_panel_props(px, py, pw, ph); }
    XMoveResizeWindow(lg__x.dpy, lg__x.win, px, py, (unsigned)pw, (unsigned)ph);
    XFlush(lg__x.dpy);
}
static void lg__x_screen_size(int *w, int *h) {
    *w = (int)((float)DisplayWidth(lg__x.dpy, DefaultScreen(lg__x.dpy)) / lg__w.scale);
    *h = (int)((float)DisplayHeight(lg__x.dpy, DefaultScreen(lg__x.dpy)) / lg__w.scale);
}
static int lg__x_open(const char *title, int width, int height) {
    Display *d;
    Visual *vis;
    const char *res, *dpi;
    int screen;
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__x, 0, sizeof lg__x);
    { const char *loc = setlocale(LC_CTYPE, 0); if (!loc || strcmp(loc, "C") == 0) setlocale(LC_CTYPE, ""); }     /* typed text in the user's language */
    d = lg__x.dpy = XOpenDisplay(0);
    if (!d) return 0;
    XSetErrorHandler(lg__x_error);
    screen = DefaultScreen(d);
    vis = DefaultVisual(d, screen);
    if (DefaultDepth(d, screen) < 24 || (vis->red_mask != 0xFF0000 && vis->red_mask != 0xFF)) { XCloseDisplay(d); return 0; }
    lg__x.bgr = vis->red_mask == 0xFF0000;
    lg__w.scale = 1;
    res = XResourceManagerString(d);            /* "Xft.dpi: 144" is how desktops announce a scaled screen */
    dpi = res ? strstr(res, "Xft.dpi:") : 0;
    if (dpi) {
        float v = 0;
        for (dpi += 8; *dpi == ' ' || *dpi == '\t'; dpi++) {}
        for (; *dpi >= '0' && *dpi <= '9'; dpi++) v = v * 10 + (float)(*dpi - '0');
        if (v >= 96 && v <= 960) lg__w.scale = v / 96;
    }
#ifdef LOGUIA_GL3
    {
        XVisualInfo *gl = lg__x_gl_choose(d, screen);
        if (gl) {
            XSetWindowAttributes a;
            memset(&a, 0, sizeof a);
            a.colormap = XCreateColormap(d, RootWindow(d, screen), gl->visual, AllocNone);
            lg__x.win = XCreateWindow(d, RootWindow(d, screen), 0, 0, (unsigned int)((float)width * lg__w.scale),
                                      (unsigned int)((float)height * lg__w.scale), 0, gl->depth, InputOutput, gl->visual,
                                      CWColormap | CWBorderPixel, &a);
            XFree(gl);
        }
    }
    if (!lg__x.win)
#endif
    lg__x.win = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, (unsigned int)((float)width * lg__w.scale),
                                    (unsigned int)((float)height * lg__w.scale), 0, 0, 0);
    XSelectInput(d, lg__x.win, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                 ButtonReleaseMask | PointerMotionMask | FocusChangeMask);
    lg__x.wm_delete = XInternAtom(d, "WM_DELETE_WINDOW", False);
    lg__x.clipboard = XInternAtom(d, "CLIPBOARD", False);
    lg__x.utf8 = XInternAtom(d, "UTF8_STRING", False);
    lg__x.targets = XInternAtom(d, "TARGETS", False);
    lg__x.prop = XInternAtom(d, "LOGUIA_PASTE", False);
    {
        static const char *const names[12] = { "XdndAware", "XdndEnter", "XdndPosition", "XdndStatus", "XdndLeave", "XdndDrop",
            "XdndFinished", "XdndSelection", "XdndTypeList", "XdndActionCopy", "XdndActionMove", "LOGUIA_DROP" };
        Atom *a = &lg__x.dnd.aware, version = 5;
        int i;
        for (i = 0; i < 12; i++) a[i] = XInternAtom(d, names[i], False);
        XChangeProperty(d, lg__x.win, lg__x.dnd.aware, XA_ATOM, 32, PropModeReplace, (unsigned char *)&version, 1);    /* things can be dropped here */
    }
    XSetWMProtocols(d, lg__x.win, &lg__x.wm_delete, 1);
    XStoreName(d, lg__x.win, title);
    if (lg__fixed_size) {               /* the same smallest and largest size: window managers then offer no resizing */
        XSizeHints hints;
        memset(&hints, 0, sizeof hints);
        hints.flags = PMinSize | PMaxSize;
        hints.min_width = hints.max_width = (int)((float)width * lg__w.scale);
        hints.min_height = hints.max_height = (int)((float)height * lg__w.scale);
        XSetWMNormalHints(d, lg__x.win, &hints);
    }
    XChangeProperty(d, lg__x.win, XInternAtom(d, "_NET_WM_NAME", False), lg__x.utf8, 8, PropModeReplace, (const unsigned char *)title, (int)strlen(title));
    lg__x.gc = XCreateGC(d, lg__x.win, 0, 0);
    XSetLocaleModifiers("");
    lg__x.im = XOpenIM(d, 0, 0, 0);
    if (lg__x.im) {
        /* Input methods (Chinese, Japanese, Korean...): best when they tell us what they are composing,
           so Loguia shows it at the caret; otherwise they show it in a little window of their own. */
        XIMStyles *styles = 0;
        int told = 0, i;
        long mask = 0;
        if (XGetIMValues(lg__x.im, XNQueryInputStyle, &styles, (char *)0) == 0 && styles) {
            for (i = 0; i < styles->count_styles; i++) if (styles->supported_styles[i] == (XIMPreeditCallbacks | XIMStatusNothing)) told = 1;
            XFree(styles);
        }
        if (told) {
            XVaNestedList pe;
            lg__x.pe_cb[0].callback = (XIMProc)(void (*)(void))lg__x_pe_start;
            lg__x.pe_cb[1].callback = (XIMProc)(void (*)(void))lg__x_pe_done;      /* they get the XIC, whatever XIMProc says */
            lg__x.pe_cb[2].callback = (XIMProc)(void (*)(void))lg__x_pe_draw;
            lg__x.pe_cb[3].callback = (XIMProc)(void (*)(void))lg__x_pe_caret;
            pe = XVaCreateNestedList(0, XNPreeditStartCallback, &lg__x.pe_cb[0], XNPreeditDoneCallback, &lg__x.pe_cb[1],
                                     XNPreeditDrawCallback, &lg__x.pe_cb[2], XNPreeditCaretCallback, &lg__x.pe_cb[3], (char *)0);
            lg__x.ic = XCreateIC(lg__x.im, XNInputStyle, XIMPreeditCallbacks | XIMStatusNothing, XNClientWindow, lg__x.win,
                                 XNFocusWindow, lg__x.win, XNPreeditAttributes, pe, (char *)0);
            XFree(pe);
        }
        if (!lg__x.ic) lg__x.ic = XCreateIC(lg__x.im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, lg__x.win, XNFocusWindow, lg__x.win, (char *)0);
        if (lg__x.ic) {             /* the input method may want to see more events than the window asked for */
            XGetICValues(lg__x.ic, XNFilterEvents, &mask, (char *)0);
            XSelectInput(d, lg__x.win, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                         ButtonReleaseMask | PointerMotionMask | FocusChangeMask | mask);
            XSetICFocus(lg__x.ic);
        }
    }
    lg_init();
    lg_set_clipboard(lg__x_get_clip, lg__x_set_clip, 0);
    lg__x_resize((int)((float)width * lg__w.scale), (int)((float)height * lg__w.scale));
    lg__borderless = 0;
    if (lg__borderless_wanted) {
        /* the Motif hint is what window managers read for "draw no frame" */
        unsigned long hints[5] = { 2 /* decorations are given */, 0, 0 /* none */, 0, 0 };
        Atom motif = XInternAtom(d, "_MOTIF_WM_HINTS", False);
        XChangeProperty(d, lg__x.win, motif, motif, 32, PropModeReplace, (unsigned char *)hints, 5);
        lg__borderless = 1;
    }
    if (lg__panel_edge) lg__x_panel_props((int)((float)lg__panel_x * lg__w.scale), (int)((float)lg__panel_y * lg__w.scale), (int)((float)width * lg__w.scale), (int)((float)height * lg__w.scale));
    XMapWindow(d, lg__x.win);
#ifdef LOGUIA_GL3
    if (lg__glx.config) lg__x_gl_start();
#endif
    clock_gettime(CLOCK_MONOTONIC, &lg__x.last);
    lg__w.open = 1;
#ifdef LOGUIA_ATSPI
    lg_atspi_open(title, title);
    lg__x.moved = 1;
#endif
    return 1;
}
static int lg__x_begin_frame(void) {
    struct timespec now;
    XEvent ev;
    if (!lg__w.open) return 0;
    for (;;) {
        struct pollfd fd[2 + LG__WATCH_MAX];
        int nfd = 1, k;
        while (XPending(lg__x.dpy)) {
            XNextEvent(lg__x.dpy, &ev);
            if (!XFilterEvent(&ev, None)) lg__x_event(&ev);
        }
        if (!lg__w.open) return 0;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_read() && lg__w.idle < 1) lg__w.idle = 1;     /* a screen reader asked for something: a frame does it */
        if (lg__x.moved) {
            int x = 0, y = 0;
            Window child;
            XTranslateCoordinates(lg__x.dpy, lg__x.win, DefaultRootWindow(lg__x.dpy), 0, 0, &x, &y, &child);
            lg_atspi_window((float)x, (float)y, lg__w.scale, lg__x.focused);
            lg__x.moved = 0;
        }
#endif
        if (lg__w.idle > 0) break;
        fd[0].fd = ConnectionNumber(lg__x.dpy); fd[0].events = POLLIN; fd[0].revents = 0;
#ifdef LOGUIA_ATSPI
        if (lg_atspi_fd() >= 0) { fd[1].fd = lg_atspi_fd(); fd[1].events = POLLIN; fd[1].revents = 0; nfd = 2; }
#endif
        for (k = 0; k < lg__watch_n; k++) { fd[nfd].fd = lg__watch_fd[k]; fd[nfd].events = POLLIN; fd[nfd].revents = 0; nfd++; }
        k = poll(fd, (nfds_t)nfd, 250);
        if (k == 0) lg__w.idle = 1;        /* nothing happened: one frame, so the caret blinks */
        else if (k > 0) for (int j = nfd - lg__watch_n; j < nfd; j++) if (fd[j].revents) lg__w.idle = 1;   /* a watched descriptor: a frame to read it */
    }
    clock_gettime(CLOCK_MONOTONIC, &now);
    lg__w_begin((float)(now.tv_sec - lg__x.last.tv_sec) + (float)(now.tv_nsec - lg__x.last.tv_nsec) / 1e9f);
    lg__x.last = now;
    return 1;
}
/* the pointer from the desktop's cursor theme, through libXcursor when it is there; the old
   shapes built into X otherwise */
static Cursor lg__x_themed(const char *name, unsigned int fallback) {
    static void *lib;
    static Cursor (*load)(Display *, const char *);
    static int looked;
    Cursor c = 0;
    if (!looked) {
        looked = 1;
        lib = dlopen("libXcursor.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!lib) lib = dlopen("libXcursor.so", RTLD_NOW | RTLD_LOCAL);
        if (lib) *(void **)&load = dlsym(lib, "XcursorLibraryLoadCursor");
    }
    if (load) c = load(lg__x.dpy, name);
    return c ? c : XCreateFontCursor(lg__x.dpy, fallback);
}
static void lg__x_pointer(void) {
    int shape = lg_mouse_cursor();
    if (shape < 0 || shape > LG_CURSOR_HAND || shape == lg__x.cursor) return;
    if (shape && !lg__x.cursors[shape]) lg__x.cursors[shape] = shape == LG_CURSOR_TEXT ? lg__x_themed("text", XC_xterm) : lg__x_themed("pointer", XC_hand2);
    if (shape) XDefineCursor(lg__x.dpy, lg__x.win, lg__x.cursors[shape]);
    else XUndefineCursor(lg__x.dpy, lg__x.win);
    lg__x.cursor = shape;
}
static void lg__x_end_frame(unsigned int background_rgba) {
    lg__x_pointer();
#ifdef LOGUIA_GL3
    if (lg__wgpu.renderer) {
        lg__wgpu_draw(background_rgba);
        lg__x_dnd_answer();
        lg__glx.swap(lg__x.dpy, lg__x.win);
        lg__x_ime();
        XFlush(lg__x.dpy);
        return;
    }
#endif
    lg__w_draw(background_rgba, lg__x.bgr);
    lg__x_dnd_answer();
    XPutImage(lg__x.dpy, lg__x.win, lg__x.gc, lg__x.img, 0, 0, 0, 0, (unsigned int)lg__w.w, (unsigned int)lg__w.h);
    lg__x_ime();
    XFlush(lg__x.dpy);
}
static void lg__x_to_manager(const char *type, long a, long b, long c, long d, long e) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage;
    ev.xclient.window = lg__x.win;
    ev.xclient.message_type = XInternAtom(lg__x.dpy, type, False);
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = a; ev.xclient.data.l[1] = b; ev.xclient.data.l[2] = c; ev.xclient.data.l[3] = d; ev.xclient.data.l[4] = e;
    XSendEvent(lg__x.dpy, DefaultRootWindow(lg__x.dpy), False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}
static void lg__x_set_icon(const unsigned char *rgba, int w, int h) {
    /* format 32 properties are arrays of long, whatever its size */
    unsigned long *data = (unsigned long *)LOGUIA_MALLOC(((size_t)w * (size_t)h + 2) * sizeof *data);
    int i;
    if (!data) return;
    data[0] = (unsigned long)w; data[1] = (unsigned long)h;
    for (i = 0; i < w * h; i++, rgba += 4)
        data[i + 2] = ((unsigned long)rgba[3] << 24) | ((unsigned long)rgba[0] << 16) | ((unsigned long)rgba[1] << 8) | rgba[2];
    XChangeProperty(lg__x.dpy, lg__x.win, XInternAtom(lg__x.dpy, "_NET_WM_ICON", False), 6 /* CARDINAL */, 32,
                    PropModeReplace, (const unsigned char *)data, w * h + 2);
    XFlush(lg__x.dpy);
    LOGUIA_FREE(data);
}
static void lg__x_command(int command, int what) {
    if (command == LG__WINDOW_MINIMIZE) XIconifyWindow(lg__x.dpy, lg__x.win, DefaultScreen(lg__x.dpy));
    else if (command == LG__WINDOW_MAXIMIZE)
        lg__x_to_manager("_NET_WM_STATE", 2 /* toggle */, (long)XInternAtom(lg__x.dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False),
                         (long)XInternAtom(lg__x.dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", False), 1, 0);
    else {
        static const long direction[9] = { 8, 0, 1, 2, 3, 4, 5, 6, 7 };    /* _NET_WM_MOVERESIZE's order */
        Window root, child;
        int rx = 0, ry = 0, x, y;
        unsigned int mask = 0;
        XQueryPointer(lg__x.dpy, lg__x.win, &root, &child, &rx, &ry, &x, &y, &mask);
        if (!(mask & Button1Mask)) return;
        XUngrabPointer(lg__x.dpy, CurrentTime);
        lg__x_to_manager("_NET_WM_MOVERESIZE", rx, ry, direction[what], 1 /* button */, 1);
        lg_input_mouse_button(0, 0);        /* the window manager takes the release */
    }
    XFlush(lg__x.dpy);
}
static void lg__x_close(void) {
    if (lg__x.dpy) {
#ifdef LOGUIA_GL3
        lg__x_gl_stop();
        memset(&lg__glx, 0, sizeof lg__glx);
#endif
        if (lg__x.img) { lg__x.img->data = 0; XDestroyImage(lg__x.img); }
        if (lg__x.ic) XDestroyIC(lg__x.ic);
        if (lg__x.im) XCloseIM(lg__x.im);
        XFreeGC(lg__x.dpy, lg__x.gc);
        XDestroyWindow(lg__x.dpy, lg__x.win);
        XCloseDisplay(lg__x.dpy);
    }
    memset(&lg__x, 0, sizeof lg__x);
}
