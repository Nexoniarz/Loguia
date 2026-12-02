/* ---------------------------------------------------------------- macOS (Cocoa, called through the Objective-C runtime, so this stays C) */
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <CoreGraphics/CoreGraphics.h>

#if OBJC_BOOL_IS_BOOL
#define LG__MAC_BOOL "B"
#else
#define LG__MAC_BOOL "c"
#endif

#ifdef __cplusplus
extern "C" {
#endif
extern id NSDefaultRunLoopMode, NSPasteboardTypeString, NSPasteboardTypeFileURL, NSPasteboardTypeURL;
#ifdef __cplusplus
}
#endif

static struct { id app, window, view, delegate, pool; double last; } lg__mac;

/* [object message] with nothing, one object or one number as the argument */
static id lg__m(id o, const char *sel) { return ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static id lg__m1(id o, const char *sel, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, sel_registerName(sel), a); }
static void lg__mi(id o, const char *sel, long a) { ((void (*)(id, SEL, long))objc_msgSend)(o, sel_registerName(sel), a); }
static void lg__mv(id o, const char *sel) { ((void (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static void lg__mv1(id o, const char *sel, id a) { ((void (*)(id, SEL, id))objc_msgSend)(o, sel_registerName(sel), a); }
static BOOL lg__mb(id o, const char *sel) { return ((BOOL (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)); }
static BOOL lg__mac_yes(id self, SEL cmd) { (void)self; (void)cmd; return YES; }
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
static CGRect lg__mac_rect_call(id o, const char *sel, CGRect r, id arg, int with_arg) {
#if defined(__x86_64__)
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend_stret)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend_stret)(o, sel_registerName(sel), r);
#else
    if (with_arg) return ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend)(o, sel_registerName(sel), r, arg);
    return ((CGRect (*)(id, SEL, CGRect))objc_msgSend)(o, sel_registerName(sel), r);
#endif
}
static CGPoint lg__mac_view_point(CGPoint p) {
    return ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(lg__mac.view, sel_registerName("convertPoint:fromView:"), p, NULL);
}
static CGRect lg__mac_screen_rect(CGRect r) {
    r = lg__mac_rect_call(lg__mac.view, "convertRect:toView:", r, NULL, 1);
    return lg__mac_rect_call(lg__mac.window, "convertRectToScreen:", r, NULL, 0);
}
static id lg__mac_at(id array, unsigned long index) {
    return ((id (*)(id, SEL, unsigned long))objc_msgSend)(array, sel_registerName("objectAtIndex:"), index);
}
static unsigned long lg__mac_count(id array) {
    return ((unsigned long (*)(id, SEL))objc_msgSend)(array, sel_registerName("count"));
}
static int lg__mac_contains(id array, id object) {
    return ((BOOL (*)(id, SEL, id))objc_msgSend)(array, sel_registerName("containsObject:"), object) != NO;
}
static void lg__mac_add(id array, id object) {
    ((void (*)(id, SEL, id))objc_msgSend)(array, sel_registerName("addObject:"), object);
}
static void lg__mac_protocol(Class cls, const char *name) {
    Protocol *protocol = objc_getProtocol(name);
    if (protocol) class_addProtocol(cls, protocol);
}
