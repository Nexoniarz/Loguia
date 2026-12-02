/* ---------------------------------------------------------------- macOS (Cocoa, called through the Objective-C runtime, so this stays C) */
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <CoreGraphics/CoreGraphics.h>

extern id NSDefaultRunLoopMode, NSPasteboardTypeString;

static struct { id app, window, view, pool; double last; } lg__mac;

/* [object message] with nothing, one object or one number as the argument */
static id lg__m(id o, const char *sel) { return ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static id lg__m1(id o, const char *sel, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, sel_registerName(sel), a); }
static void lg__mi(id o, const char *sel, long a) { ((void (*)(id, SEL, long))objc_msgSend)(o, sel_registerName(sel), a); }
static id lg__mac_class(const char *name) { return (id)objc_getClass(name); }
static id lg__mac_string(const char *text) {
    return ((id (*)(id, SEL, const char *))objc_msgSend)(lg__mac_class("NSString"), sel_registerName("stringWithUTF8String:"), text);
}
static CGRect lg__mac_bounds(void) {
#if defined(__x86_64__)
    return ((CGRect (*)(id, SEL))objc_msgSend_stret)(lg__mac.view, sel_registerName("bounds"));
#else
    return ((CGRect (*)(id, SEL))objc_msgSend)(lg__mac.view, sel_registerName("bounds"));
#endif
}
static int lg__mac_key(unsigned int code) {
    switch (code) {
    case 123: return LG_KEY_LEFT;       case 124: return LG_KEY_RIGHT;
    case 126: return LG_KEY_UP;         case 125: return LG_KEY_DOWN;
    case 115: return LG_KEY_HOME;       case 119: return LG_KEY_END;
    case 51: return LG_KEY_BACKSPACE;   case 117: return LG_KEY_DELETE;
    case 36: case 76: return LG_KEY_ENTER;
    case 48: return LG_KEY_TAB;         case 53: return LG_KEY_ESCAPE;
    case 49: return LG_KEY_SPACE;
    case 116: return LG_KEY_PAGE_UP;    case 121: return LG_KEY_PAGE_DOWN;
    case 0: return LG_KEY_A;            case 8: return LG_KEY_C;
    case 9: return LG_KEY_V;            case 7: return LG_KEY_X;
    case 6: return LG_KEY_Z;            case 16: return LG_KEY_Y;
    }
    return LG_KEY_NONE;
}
/* the view draws the picture that the software module made */
static void lg__mac_draw(id self, SEL cmd, CGRect dirty) {
    CGRect b = lg__mac_bounds();
    CGContextRef ctx = (CGContextRef)lg__m(lg__m(lg__mac_class("NSGraphicsContext"), "currentContext"), "CGContext");
    CGColorSpaceRef space;
    CGDataProviderRef data;
    CGImageRef image;
    (void)self; (void)cmd; (void)dirty;
    if (!ctx || !lg__w.px) return;
    space = CGColorSpaceCreateDeviceRGB();
    data = CGDataProviderCreateWithData(0, lg__w.px, (size_t)lg__w.w * (size_t)lg__w.h * 4, 0);
    image = CGImageCreate((size_t)lg__w.w, (size_t)lg__w.h, 8, 32, (size_t)lg__w.w * 4, space, (CGBitmapInfo)kCGImageAlphaNoneSkipLast, data, 0, 0, kCGRenderingIntentDefault);
    CGContextTranslateCTM(ctx, 0, b.size.height);       /* the view counts from the top, pictures from the bottom */
    CGContextScaleCTM(ctx, 1, -1);
    CGContextDrawImage(ctx, CGRectMake(0, 0, b.size.width, b.size.height), image);
    CGImageRelease(image);
    CGDataProviderRelease(data);
    CGColorSpaceRelease(space);
}
static BOOL lg__mac_yes(id self, SEL cmd) { (void)self; (void)cmd; return YES; }

/* Input methods: the view takes part in the system's text input, so the composing word comes here */
typedef struct { unsigned long location, length; } lg__mac_range;      /* NSRange */
static const char *lg__mac_text(id s) {             /* an NSString or an NSAttributedString, as UTF-8 */
    const char *t;
    if (!s) return "";
    if (((BOOL (*)(id, SEL, id))objc_msgSend)(s, sel_registerName("isKindOfClass:"), lg__mac_class("NSAttributedString"))) s = lg__m(s, "string");
    t = s ? ((const char *(*)(id, SEL))objc_msgSend)(s, sel_registerName("UTF8String")) : 0;
    return t ? t : "";
}
static int lg__mac_byte(const char *t, unsigned long u16) {   /* a place counted in UTF-16 units, as a byte offset */
    const char *p = t, *e = t + strlen(t);
    unsigned long n = 0;
    while (p < e && n < u16) { unsigned int cp; p = lg__utf8(p, e, &cp); n += cp >= 0x10000 ? 2 : 1; }
    return (int)(p - t);
}
static void lg__mac_insert(id self, SEL cmd, id text, lg__mac_range r) {
    const char *t = lg__mac_text(text), *e = t + strlen(t);
    (void)self; (void)cmd; (void)r;
    while (t < e) { unsigned int cp; t = lg__utf8(t, e, &cp); if (cp < 0xF700 || cp > 0xF8FF) lg_input_char(cp); }
    lg_input_compose(0, 0);
    lg__w.idle = 3;
}
static void lg__mac_set_marked(id self, SEL cmd, id text, lg__mac_range sel, lg__mac_range rep) {
    const char *t = lg__mac_text(text);
    (void)self; (void)cmd; (void)rep;
    lg_input_compose(t, lg__mac_byte(t, sel.location));
    lg__w.idle = 3;
}
static void lg__mac_unmark(id self, SEL cmd) { (void)self; (void)cmd; lg_input_compose(0, 0); lg__w.idle = 3; }
static BOOL lg__mac_has_marked(id self, SEL cmd) { (void)self; (void)cmd; return lg__c.compose[0] ? YES : NO; }
static lg__mac_range lg__mac_marked_range(id self, SEL cmd) {
    lg__mac_range r;
    const char *p = lg__c.compose, *e = p + strlen(p);
    (void)self; (void)cmd;
    r.location = lg__c.compose[0] ? 0 : ~0ul >> 1; r.length = 0;        /* nothing marked: NSNotFound */
    while (p < e) { unsigned int cp; p = lg__utf8(p, e, &cp); r.length += cp >= 0x10000 ? 2 : 1; }
    return r;
}
static lg__mac_range lg__mac_selected_range(id self, SEL cmd) { lg__mac_range r; (void)self; (void)cmd; r.location = r.length = 0; return r; }
static id lg__mac_no_attrs(id self, SEL cmd) { (void)self; (void)cmd; return lg__m(lg__mac_class("NSArray"), "array"); }
static id lg__mac_substring(id self, SEL cmd, lg__mac_range r, lg__mac_range *actual) { (void)self; (void)cmd; (void)r; (void)actual; return 0; }
static unsigned long lg__mac_char_at(id self, SEL cmd, CGPoint p) { (void)self; (void)cmd; (void)p; return 0; }
static void lg__mac_command(id self, SEL cmd, SEL what) { (void)self; (void)cmd; (void)what; }   /* keys reach Loguia on their own */
static CGRect lg__mac_rect_call(id o, const char *sel, CGRect r, id arg, int with_arg) {
#if defined(__x86_64__)
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend_stret)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend_stret)(o, sel_registerName(sel), r);
#else
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend)(o, sel_registerName(sel), r);
#endif
}
/* where on the screen the caret is: the list of candidates opens there */
static CGRect lg__mac_first_rect(id self, SEL cmd, lg__mac_range r, lg__mac_range *actual) {
    float x = 0, y = 0, w = 0, h = 0;
    CGRect v;
    (void)self; (void)cmd; (void)r; (void)actual;
    lg_ime_rect(&x, &y, &w, &h);
    v = lg__mac_rect_call(lg__mac.view, "convertRect:toView:", CGRectMake(x, y, w, h), 0, 1);
    return lg__mac_rect_call(lg__mac.window, "convertRectToScreen:", v, 0, 0);
}
static BOOL lg__mac_should_close(id self, SEL cmd, id sender) { (void)self; (void)cmd; (void)sender; lg__w.open = 0; return NO; }

static const char *lg__mac_get_clip(void *user) {
    id text = lg__m1(lg__m(lg__mac_class("NSPasteboard"), "generalPasteboard"), "stringForType:", NSPasteboardTypeString);
    const char *utf8 = text ? ((const char *(*)(id, SEL))objc_msgSend)(text, sel_registerName("UTF8String")) : 0;
    (void)user;
    if (!utf8) return "";
    LOGUIA_FREE(lg__w.clip);            /* the system's own copy lives only until the end of the frame */
    lg__w.clip = (char *)LOGUIA_MALLOC(strlen(utf8) + 1);
    strcpy(lg__w.clip, utf8);
    return lg__w.clip;
}
static void lg__mac_set_clip(void *user, const char *text) {
    id board = lg__m(lg__mac_class("NSPasteboard"), "generalPasteboard");
    (void)user;
    lg__m(board, "clearContents");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(board, sel_registerName("setString:forType:"), lg__mac_string(text), NSPasteboardTypeString);
}
/* the size of the view in points, and how many pixels a point is */
static void lg__mac_measure(void) {
    CGRect b = lg__mac_bounds();
    float scale = (float)((CGFloat (*)(id, SEL))objc_msgSend)(lg__mac.window, sel_registerName("backingScaleFactor"));
    int w, h;
    if (scale < 1) scale = 1;
    w = (int)((float)b.size.width * scale + 0.5f); h = (int)((float)b.size.height * scale + 0.5f);
    lg__w.scale = scale;
    if (w != lg__w.w || h != lg__w.h || !lg__w.px) lg__w_size(w, h);
}
static void lg__mac_event(id ev) {
    unsigned long type = ((unsigned long (*)(id, SEL))objc_msgSend)(ev, sel_registerName("type"));
    unsigned long mods = ((unsigned long (*)(id, SEL))objc_msgSend)(ev, sel_registerName("modifierFlags"));
    int key = type == 10 || type == 11, mouse = (type >= 1 && type <= 7) || (type >= 25 && type <= 27);
    lg__w.idle = 3;
    if (mouse) {
        CGPoint at = ((CGPoint (*)(id, SEL))objc_msgSend)(ev, sel_registerName("locationInWindow"));
        float y = (float)(lg__mac_bounds().size.height - at.y);
        lg_input_mouse_pos((float)at.x, y);
        if (y >= 0 || type == 2 || type == 4 || type == 26) {       /* a press on the title bar is not ours, a release always is */
            if (type == 1 || type == 2) lg_input_mouse_button(0, type == 1);
            if (type == 3 || type == 4) lg_input_mouse_button(1, type == 3);
            if (type == 25 || type == 26) lg_input_mouse_button(2, type == 25);
        }
    } else if (type == 22) {
        lg_input_scroll(0, (float)((CGFloat (*)(id, SEL))objc_msgSend)(ev, sel_registerName("scrollingDeltaY")) *
                           (((BOOL (*)(id, SEL))objc_msgSend)(ev, sel_registerName("hasPreciseScrollingDeltas")) ? 0.1f : 1.0f));
    } else if (key || type == 12) {
        /* the Command key does what Ctrl does elsewhere */
        lg_input_key(LG_KEY_CTRL, (mods & ((1ul << 18) | (1ul << 20))) != 0);
        lg_input_key(LG_KEY_SHIFT, (mods & (1ul << 17)) != 0);
        if (key) {
            unsigned int code = ((unsigned short (*)(id, SEL))objc_msgSend)(ev, sel_registerName("keyCode"));
            id ctx = lg__m(lg__mac.view, "inputContext");
            if (type != 10 || !lg__c.compose[0]) lg_input_key(lg__mac_key(code), type == 10);     /* while composing, keys belong to the input method */
            if (type == 10 && (mods & (1ul << 20)) && code == 12) lg__w.open = 0;      /* Command+Q */
            if (type == 10 && !(mods & ((1ul << 18) | (1ul << 20))) && ctx) {
                ((BOOL (*)(id, SEL, id))objc_msgSend)(ctx, sel_registerName("handleEvent:"), ev);     /* text arrives in insertText */
            } else if (type == 10 && !(mods & ((1ul << 18) | (1ul << 20)))) {
                id chars = lg__m(ev, "characters");
                const char *p = chars ? ((const char *(*)(id, SEL))objc_msgSend)(chars, sel_registerName("UTF8String")) : 0, *end;
                for (end = p ? p + strlen(p) : p; p && p < end;) {
                    unsigned int cp;
                    p = lg__utf8(p, end, &cp);
                    if (cp < 0xF700 || cp > 0xF8FF) lg_input_char(cp);     /* arrows and function keys arrive as private characters */
                }
            }
            return;                     /* not passed on: the system would beep at every key */
        }
    }
    lg__m1(lg__mac.app, "sendEvent:", ev);
}
LGDEF int lg_window_open(const char *title, int width, int height) {
    Class view_class, delegate_class;
    id delegate;
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__mac, 0, sizeof lg__mac);
    lg__mac.pool = lg__m(lg__m(lg__mac_class("NSAutoreleasePool"), "alloc"), "init");
    lg__mac.app = lg__m(lg__mac_class("NSApplication"), "sharedApplication");
    if (!lg__mac.app) return 0;
    lg__mi(lg__mac.app, "setActivationPolicy:", 0);         /* an ordinary program with a Dock icon */
    view_class = objc_getClass("LoguiaView");
    if (!view_class) {
        view_class = objc_allocateClassPair(objc_getClass("NSView"), "LoguiaView", 0);
        class_addMethod(view_class, sel_registerName("drawRect:"), (IMP)lg__mac_draw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(view_class, sel_registerName("isFlipped"), (IMP)lg__mac_yes, "c@:");
        class_addMethod(view_class, sel_registerName("acceptsFirstResponder"), (IMP)lg__mac_yes, "c@:");
        class_addMethod(view_class, sel_registerName("insertText:replacementRange:"), (IMP)lg__mac_insert, "v@:@{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("setMarkedText:selectedRange:replacementRange:"), (IMP)lg__mac_set_marked, "v@:@{_NSRange=QQ}{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("unmarkText"), (IMP)lg__mac_unmark, "v@:");
        class_addMethod(view_class, sel_registerName("hasMarkedText"), (IMP)lg__mac_has_marked, "c@:");
        class_addMethod(view_class, sel_registerName("markedRange"), (IMP)lg__mac_marked_range, "{_NSRange=QQ}@:");
        class_addMethod(view_class, sel_registerName("selectedRange"), (IMP)lg__mac_selected_range, "{_NSRange=QQ}@:");
        class_addMethod(view_class, sel_registerName("validAttributesForMarkedText"), (IMP)lg__mac_no_attrs, "@@:");
        class_addMethod(view_class, sel_registerName("attributedSubstringForProposedRange:actualRange:"), (IMP)lg__mac_substring, "@@:{_NSRange=QQ}^{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("characterIndexForPoint:"), (IMP)lg__mac_char_at, "Q@:{CGPoint=dd}");
        class_addMethod(view_class, sel_registerName("firstRectForCharacterRange:actualRange:"), (IMP)lg__mac_first_rect, "{CGRect={CGPoint=dd}{CGSize=dd}}@:{_NSRange=QQ}^{_NSRange=QQ}");
        class_addMethod(view_class, sel_registerName("doCommandBySelector:"), (IMP)lg__mac_command, "v@::");
        {
            Protocol *text_input = objc_getProtocol("NSTextInputClient");
            if (text_input) class_addProtocol(view_class, text_input);
        }
        objc_registerClassPair(view_class);
        delegate_class = objc_allocateClassPair(objc_getClass("NSObject"), "LoguiaDelegate", 0);
        class_addMethod(delegate_class, sel_registerName("windowShouldClose:"), (IMP)lg__mac_should_close, "c@:@");
        objc_registerClassPair(delegate_class);
    }
    lg__mac.window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        lg__m(lg__mac_class("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0, 0, width, height), lg__fixed_size ? 7ul : 15ul /* title, close, minimise, resize */, 2ul, NO);
    if (!lg__mac.window) return 0;
    lg__mac.view = lg__m(lg__m((id)view_class, "alloc"), "init");
    delegate = lg__m(lg__m(lg__mac_class("LoguiaDelegate"), "alloc"), "init");
    lg__m1(lg__mac.window, "setTitle:", lg__mac_string(title));
    lg__m1(lg__mac.window, "setContentView:", lg__mac.view);
    lg__m1(lg__mac.window, "setDelegate:", delegate);
    lg__mi(lg__mac.window, "setAcceptsMouseMovedEvents:", 1);
    lg__mi(lg__mac.window, "setReleasedWhenClosed:", 0);
    lg__m(lg__mac.window, "center");
    lg__m1(lg__mac.window, "makeFirstResponder:", lg__mac.view);
    lg__m(lg__mac.app, "finishLaunching");
    lg__m1(lg__mac.window, "makeKeyAndOrderFront:", (id)0);
    lg__mi(lg__mac.app, "activateIgnoringOtherApps:", 1);
    lg_init();
    lg_set_clipboard(lg__mac_get_clip, lg__mac_set_clip, 0);
    lg__mac_measure();
    lg__mac.last = CFAbsoluteTimeGetCurrent();
    lg__w.open = 1;
    return 1;
}
LGDEF int lg_window_begin_frame(void) {
    double now;
    if (!lg__w.open) return 0;
    for (;;) {
        id until, ev;
        lg__m(lg__mac.pool, "drain");           /* what the system lent us during the last frame goes back */
        lg__mac.pool = lg__m(lg__m(lg__mac_class("NSAutoreleasePool"), "alloc"), "init");
        until = lg__w.idle > 0 ? lg__m(lg__mac_class("NSDate"), "distantPast")
                               : ((id (*)(id, SEL, double))objc_msgSend)(lg__mac_class("NSDate"), sel_registerName("dateWithTimeIntervalSinceNow:"), 0.25);
        ev = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(lg__mac.app, sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:"),
                                                                       ~0ul, until, NSDefaultRunLoopMode, YES);
        if (ev) {
            lg__mac_event(ev);
            /* take whatever else is waiting, without sleeping */
            while ((ev = ((id (*)(id, SEL, unsigned long, id, id, BOOL))objc_msgSend)(lg__mac.app, sel_registerName("nextEventMatchingMask:untilDate:inMode:dequeue:"),
                                                                                   ~0ul, lg__m(lg__mac_class("NSDate"), "distantPast"), NSDefaultRunLoopMode, YES)) != 0)
                lg__mac_event(ev);
        } else if (lg__w.idle <= 0) lg__w.idle = 1;     /* nothing happened: one frame, so the caret blinks */
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
    }
    lg__mac_measure();
    now = CFAbsoluteTimeGetCurrent();
    lg__w_begin((float)(now - lg__mac.last));
    lg__mac.last = now;
    return 1;
}
LGDEF void lg_window_end_frame(unsigned int background_rgba) {
    lg__w_draw(background_rgba, 0);
    lg__m(lg__mac.view, "display");
}
LGDEF void lg_window_close(void) {
    if (lg__mac.window) lg__m(lg__mac.window, "close");
    if (lg__mac.pool) lg__m(lg__mac.pool, "drain");
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__mac, 0, sizeof lg__mac);
    lg_shutdown();
}
