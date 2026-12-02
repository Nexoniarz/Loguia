/* ---------------------------------------------------------------- X11 (Linux, BSD; under Wayland through XWayland) */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <locale.h>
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
    int focused, moved;             /* for screen readers: has the keyboard; moved or focus changed since they were told */
    struct timespec last;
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
static void lg__x_event(XEvent *ev) {
    lg__w.idle = 3;
    switch (ev->type) {
    case ClientMessage: if ((Atom)ev->xclient.data.l[0] == lg__x.wm_delete) lg__w.open = 0; break;
    case ConfigureNotify:
        lg__x.moved = 1;
        if (ev->xconfigure.width != lg__w.w || ev->xconfigure.height != lg__w.h) lg__x_resize(ev->xconfigure.width, ev->xconfigure.height);
        break;
    case MotionNotify: lg_input_mouse_pos((float)ev->xmotion.x / lg__w.scale, (float)ev->xmotion.y / lg__w.scale); break;
    case ButtonPress: case ButtonRelease: {
        int b = (int)ev->xbutton.button, down = ev->type == ButtonPress;
        lg_input_mouse_pos((float)ev->xbutton.x / lg__w.scale, (float)ev->xbutton.y / lg__w.scale);
        if (b == 4 || b == 5) { if (down) lg_input_scroll(0, b == 4 ? 1.0f : -1.0f); }      /* the wheel is buttons 4 and 5 */
        else if (b >= 1 && b <= 3) lg_input_mouse_button(b == 1 ? 0 : b == 3 ? 1 : 2, down);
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
    case SelectionRequest: lg__x_give(&ev->xselectionrequest); break;
    }
}
static void lg__x_set_clip(void *user, const char *text) {
    (void)user;
    lg__w_keep(text, strlen(text));
    XSetSelectionOwner(lg__x.dpy, lg__x.clipboard, lg__x.win, CurrentTime);
}
static const char *lg__x_get_clip(void *user) {
    XEvent ev;
    int tries;
    (void)user;
    if (XGetSelectionOwner(lg__x.dpy, lg__x.clipboard) == lg__x.win) return lg__w.clip ? lg__w.clip : "";
    XConvertSelection(lg__x.dpy, lg__x.clipboard, lg__x.utf8, lg__x.prop, lg__x.win, CurrentTime);
    XFlush(lg__x.dpy);
    for (tries = 0; tries < 50; tries++) {          /* the other program answers within half a second, or we give up */
        struct pollfd fd;
        if (XCheckTypedWindowEvent(lg__x.dpy, lg__x.win, SelectionNotify, &ev)) {
            Atom type;
            int format;
            unsigned long n, left;
            unsigned char *data = 0;
            if (ev.xselection.property == None) return "";
            if (XGetWindowProperty(lg__x.dpy, lg__x.win, lg__x.prop, 0, 1 << 20, True, AnyPropertyType, &type, &format, &n, &left, &data) != Success || !data) return "";
            if (format == 8) lg__w_keep((const char *)data, n); else lg__w_keep("", 0);
            XFree(data);
            return lg__w.clip;
        }
        fd.fd = ConnectionNumber(lg__x.dpy); fd.events = POLLIN;
        poll(&fd, 1, 10);
    }
    return "";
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
    lg__x.win = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, (unsigned int)((float)width * lg__w.scale),
                                    (unsigned int)((float)height * lg__w.scale), 0, 0, 0);
    XSelectInput(d, lg__x.win, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                 ButtonReleaseMask | PointerMotionMask | FocusChangeMask);
    lg__x.wm_delete = XInternAtom(d, "WM_DELETE_WINDOW", False);
    lg__x.clipboard = XInternAtom(d, "CLIPBOARD", False);
    lg__x.utf8 = XInternAtom(d, "UTF8_STRING", False);
    lg__x.targets = XInternAtom(d, "TARGETS", False);
    lg__x.prop = XInternAtom(d, "LOGUIA_PASTE", False);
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
    XMapWindow(d, lg__x.win);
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
        struct pollfd fd[2];
        int nfd = 1;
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
        if (poll(fd, (nfds_t)nfd, 250) == 0) lg__w.idle = 1;        /* nothing happened: one frame, so the caret blinks */
    }
    clock_gettime(CLOCK_MONOTONIC, &now);
    lg__w_begin((float)(now.tv_sec - lg__x.last.tv_sec) + (float)(now.tv_nsec - lg__x.last.tv_nsec) / 1e9f);
    lg__x.last = now;
    return 1;
}
static void lg__x_end_frame(unsigned int background_rgba) {
    lg__w_draw(background_rgba, lg__x.bgr);
    XPutImage(lg__x.dpy, lg__x.win, lg__x.gc, lg__x.img, 0, 0, 0, 0, (unsigned int)lg__w.w, (unsigned int)lg__w.h);
    lg__x_ime();
    XFlush(lg__x.dpy);
}
static void lg__x_close(void) {
    if (lg__x.dpy) {
        if (lg__x.img) { lg__x.img->data = 0; XDestroyImage(lg__x.img); }
        if (lg__x.ic) XDestroyIC(lg__x.ic);
        if (lg__x.im) XCloseIM(lg__x.im);
        XFreeGC(lg__x.dpy, lg__x.gc);
        XDestroyWindow(lg__x.dpy, lg__x.win);
        XCloseDisplay(lg__x.dpy);
    }
    memset(&lg__x, 0, sizeof lg__x);
}
