/* Dragging pasteboard. Use AppKit's text and URL types for other apps.
   Loguia's other MIME types travel under a private pasteboard type. */
#include <limits.h>

enum { LG__MAC_COPY = 1, LG__MAC_MOVE = 16, LG__MAC_MIME_SIZE = 128 };
static const char lg__mac_drag_marker[] = "org.loguia.drag";
static const char lg__mac_mime_prefix[] = "org.loguia.mime.";
static struct {
    id mouse_down;
    int active, returned, drop_pending;
    CGPoint drop;
} lg__mac_drag;

static void lg__mac_drag_mouse_down(id event) {
    id retained = event ? lg__m(event, "retain") : NULL;
    if (lg__mac_drag.mouse_down) lg__mv(lg__mac_drag.mouse_down, "release");
    lg__mac_drag.mouse_down = retained;
}

static id lg__mac_mime_type(const char *mime) {
    static const char digits[] = "0123456789abcdef";
    char name[sizeof lg__mac_mime_prefix + 2 * LG__MAC_MIME_SIZE], *p;
    size_t i, n = strlen(mime);
    if (!n || n >= LG__MAC_MIME_SIZE) return NULL;
    memcpy(name, lg__mac_mime_prefix, sizeof lg__mac_mime_prefix - 1);
    p = name + sizeof lg__mac_mime_prefix - 1;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)mime[i];
        *p++ = digits[c >> 4]; *p++ = digits[c & 15];
    }
    *p = 0;
    return lg__mac_string(name);
}
static int lg__mac_unhex(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}
static int lg__mac_mime_name(id type, char name[LG__MAC_MIME_SIZE]) {
    const char *p = lg__mac_text(type);
    size_t prefix = sizeof lg__mac_mime_prefix - 1, n, i;
    if (strncmp(p, lg__mac_mime_prefix, prefix)) return 0;
    p += prefix;
    n = strlen(p);
    if (!n || n % 2 || n / 2 >= LG__MAC_MIME_SIZE) return 0;
    for (i = 0; i < n / 2; i++) {
        int high = lg__mac_unhex(p[2 * i]), low = lg__mac_unhex(p[2 * i + 1]);
        if (high < 0 || low < 0 || !(high || low)) return 0;
        name[i] = (char)(high * 16 + low);
    }
    name[i] = 0;
    return 1;
}

static int lg__mac_drag_set(id item, const char *selector, id value, id type) {
    return value && type && ((BOOL (*)(id, SEL, id, id))objc_msgSend)(item, sel_registerName(selector), value, type);
}
static id lg__mac_drag_string(const char *bytes, size_t size) {
    id s = lg__m(lg__mac_class("NSString"), "alloc");
    s = ((id (*)(id, SEL, const void *, unsigned long, unsigned long))objc_msgSend)(
        s, sel_registerName("initWithBytes:length:encoding:"), bytes, (unsigned long)size, 4ul /* UTF-8 */);
    return s ? lg__m(s, "autorelease") : NULL;
}
static id lg__mac_drag_data(const void *bytes, int size) {
    return ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
        lg__mac_class("NSData"), sel_registerName("dataWithBytes:length:"), bytes, (unsigned long)size);
}
static id lg__mac_drag_item(void) {
    return lg__m(lg__m(lg__m(lg__mac_class("NSPasteboardItem"), "alloc"), "init"), "autorelease");
}

/* A native file drag has a pasteboard item per URL. Put the first URL and
   the other representations on the same item. */
static int lg__mac_drag_add_urls(id items, id first, const char *p, int size) {
    const char *end = p + size;
    int any = 0;
    while (p < end) {
        const char *e = p;
        while (e < end && *e != '\r' && *e != '\n') e++;
        if (e > p && *p != '#') {
            id string = lg__mac_drag_string(p, (size_t)(e - p));
            id url = string ? lg__m1(lg__mac_class("NSURL"), "URLWithString:", string) : NULL;
            if (url && lg__m(url, "scheme")) {
                id item = any ? lg__mac_drag_item() : first;
                id type = ((BOOL (*)(id, SEL))objc_msgSend)(url, sel_registerName("isFileURL")) ?
                    NSPasteboardTypeFileURL : NSPasteboardTypeURL;
                if (lg__mac_drag_set(item, "setString:forType:", lg__m(url, "absoluteString"), type)) {
                    if (any) lg__mac_add(items, item);
                    any = 1;
                }
            }
        }
        p = e;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    return any;
}
static id lg__mac_drag_writers(void) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, any = 0, custom = 0;
    id items = lg__m(lg__mac_class("NSMutableArray"), "array"), first = lg__mac_drag_item();
    lg__mac_add(items, first);
    for (i = 0; i < n; i++) {
        int size;
        const char *bytes = (const char *)lg_drag_data(types[i], &size);
        if (!strcmp(types[i], "text/plain"))
            any |= lg__mac_drag_set(first, "setString:forType:", lg__mac_drag_string(bytes, (size_t)size), NSPasteboardTypeString);
        else if (!strcmp(types[i], "text/uri-list"))
            any |= lg__mac_drag_add_urls(items, first, bytes, size);
        else
            custom |= lg__mac_drag_set(first, "setData:forType:", lg__mac_drag_data(bytes, size), lg__mac_mime_type(types[i]));
    }
    if (custom) lg__mac_drag_set(first, "setData:forType:", lg__mac_drag_data("1", 1), lg__mac_string(lg__mac_drag_marker));
    return any || custom ? items : NULL;
}

/* Copy a text/uri-list from the individual file or URL items. */
static id lg__mac_drag_urls(id board) {
    id items = lg__m(board, "pasteboardItems"), bytes = lg__m(lg__mac_class("NSMutableData"), "data");
    unsigned long i, count = lg__mac_count(items);
    for (i = 0; i < count; i++) {
        id item = lg__mac_at(items, i), s = lg__m1(item, "stringForType:", NSPasteboardTypeFileURL);
        const char *text;
        size_t size;
        if (!s) s = lg__m1(item, "stringForType:", NSPasteboardTypeURL);
        if (!s) continue;
        text = lg__mac_text(s);
        size = strlen(text);
        if (!size || strpbrk(text, "\r\n")) continue;
        ((void (*)(id, SEL, const void *, unsigned long))objc_msgSend)(bytes, sel_registerName("appendBytes:length:"), text, (unsigned long)size);
        ((void (*)(id, SEL, const void *, unsigned long))objc_msgSend)(bytes, sel_registerName("appendBytes:length:"), "\r\n", 2ul);
    }
    return ((unsigned long (*)(id, SEL))objc_msgSend)(bytes, sel_registerName("length")) ? bytes : NULL;
}

static CGPoint lg__mac_drag_point(id info) {
    return lg__mac_view_point(((CGPoint (*)(id, SEL))objc_msgSend)(info, sel_registerName("draggingLocation")));
}
static int lg__mac_drag_own(id info) { return lg__mac_drag.active && lg__m(info, "draggingSource") == lg__mac.view; }
static unsigned long lg__mac_drag_mask(id info) {
    return ((unsigned long (*)(id, SEL))objc_msgSend)(info, sel_registerName("draggingSourceOperationMask"));
}
static unsigned long lg__mac_drag_effect(id info, CGPoint at) {
    unsigned long allowed = lg__mac_drag_mask(info);
    int action;
    if (lg__mac_drag_own(info)) return allowed & LG__MAC_COPY ? LG__MAC_COPY : allowed & LG__MAC_MOVE;
    if (lg__c.drag.on != 2 || !lg_drop_wanted(&action) || !lg__in(lg__c.drag.want_rect, (float)at.x, (float)at.y)) return 0;
    if (action == LG_DROP_MOVE && (allowed & LG__MAC_MOVE)) return LG__MAC_MOVE;
    return allowed & LG__MAC_COPY;
}
static unsigned long lg__mac_drag_updated(id self, SEL cmd, id info) {
    CGPoint p;
    (void)cmd;
    if (self != lg__mac.view || !lg__w.open) return 0;
    p = lg__mac_drag_point(info);
    lg_input_mouse_pos((float)p.x, (float)p.y);
    lg__w.idle = 3;
    return lg__mac_drag_effect(info, p);
}
static unsigned long lg__mac_drag_entered(id self, SEL cmd, id info) {
    const char *types[LOGUIA_DRAG_TYPES];
    char names[LOGUIA_DRAG_TYPES][LG__MAC_MIME_SIZE];
    int n = 0;
    if (self != lg__mac.view || !lg__w.open) return 0;
    if (!lg__mac_drag_own(info)) {
        id offered = lg__m(lg__m(info, "draggingPasteboard"), "types");
        unsigned long i, count = lg__mac_count(offered);
        /* Match the type order apps advertised, or fall back to the two common types. */
        for (i = 0; i < count && n < LOGUIA_DRAG_TYPES; i++) {
            id type = lg__mac_at(offered, i);
            if (lg__mac_mime_name(type, names[n])) { types[n] = names[n]; n++; }
        }
        if (n < LOGUIA_DRAG_TYPES && (lg__mac_contains(offered, NSPasteboardTypeFileURL) || lg__mac_contains(offered, NSPasteboardTypeURL)))
            types[n++] = "text/uri-list";
        if (n < LOGUIA_DRAG_TYPES && lg__mac_contains(offered, NSPasteboardTypeString)) types[n++] = "text/plain";
        lg_input_drag_enter(types, n);
    }
    return lg__mac_drag_updated(self, cmd, info);
}
static void lg__mac_drag_exited(id self, SEL cmd, id info) {
    (void)cmd; (void)info;
    if (self != lg__mac.view) return;
    lg_input_drag_leave();
    lg__w.idle = 3;
}
static BOOL lg__mac_drag_prepare(id self, SEL cmd, id info) {
    return lg__mac_drag_updated(self, cmd, info) ? YES : NO;
}
static BOOL lg__mac_drag_perform(id self, SEL cmd, id info) {
    const char *want, *bytes = NULL;
    unsigned long size = 0, effect = lg__mac_drag_updated(self, cmd, info);
    id board, data = NULL;
    if (!effect) return NO;
    if (lg__mac_drag_own(info)) {
        lg__mac_drag.returned = 1;
        lg__mac_drag.drop = lg__mac_drag_point(info);
        return YES;
    }
    want = lg_drop_wanted(NULL);
    if (!want) return NO;
    board = lg__m(info, "draggingPasteboard");
    if (!strcmp(want, "text/plain")) {
        id text = lg__m1(board, "stringForType:", NSPasteboardTypeString);
        if (text) { bytes = lg__mac_text(text); size = (unsigned long)strlen(bytes); }
    } else if (!strcmp(want, "text/uri-list")) data = lg__mac_drag_urls(board);
    else data = lg__m1(board, "dataForType:", lg__mac_mime_type(want));
    if (data) {
        size = ((unsigned long (*)(id, SEL))objc_msgSend)(data, sel_registerName("length"));
        bytes = size ? ((const char *(*)(id, SEL))objc_msgSend)(data, sel_registerName("bytes")) : "";
    }
    if (bytes && size <= INT_MAX && lg__input_drop(want, bytes, (int)size, effect == LG__MAC_MOVE ? LG_DROP_MOVE : LG_DROP_COPY)) {
        lg__mac_drag.drop = lg__mac_drag_point(info);
        lg__mac_drag.drop_pending = 1;
        return YES;
    }
    lg__drag_clear();
    return NO;
}

static unsigned long lg__mac_drag_source_mask(id self, SEL cmd, id session, long context) {
    (void)cmd; (void)session; (void)context;
    return self == lg__mac.view ? LG__MAC_COPY | (lg_drag_allows_move() ? LG__MAC_MOVE : 0) : 0;
}
static void lg__mac_drag_ended(id self, SEL cmd, id session, CGPoint screen, unsigned long operation) {
    (void)cmd; (void)session; (void)screen;
    if (self != lg__mac.view || !lg__mac_drag.active) return;
    lg__mac_drag.active = 0;
    lg__mac_drag_mouse_down(NULL);
    lg_input_mouse_button(0, 0);
    if (lg__mac_drag.returned) {
        lg_drag_returned();
        lg_input_mouse_pos((float)lg__mac_drag.drop.x, (float)lg__mac_drag.drop.y);
        lg__mac_drag.drop_pending = 1;
    } else lg_drag_outside_done(operation & LG__MAC_MOVE ? LG_DROP_MOVE : operation & LG__MAC_COPY ? LG_DROP_COPY : 0);
    lg__w.idle = 3;
}

static void lg__mac_drag_before_frame(void) {
    if (!lg__mac_drag.drop_pending) return;
    lg_input_mouse_pos((float)lg__mac_drag.drop.x, (float)lg__mac_drag.drop.y);
    lg__mac_drag.drop_pending = 0;
}

static void lg__mac_drag_start(void) {
    id writers, items, event, icon, session;
    CGPoint down;
    unsigned long i, count;
    if (!lg__w.open || lg__mac_drag.active || !lg__mac_drag.mouse_down || !lg_mouse_down(0) ||
        !lg_drag_types(NULL, 0) || CGRectContainsPoint(lg__mac_bounds(), CGPointMake(lg__c.mx, lg__c.my))) return;
    writers = lg__mac_drag_writers();
    if (!writers) return;
    count = lg__mac_count(writers);
    items = lg__m(lg__mac_class("NSMutableArray"), "array");
    icon = lg__m1(lg__mac_class("NSImage"), "imageNamed:", lg__mac_string(count > 1 ? "NSMultipleDocuments" : "NSGenericDocument"));
    event = lg__m(lg__mac_drag.mouse_down, "retain");     /* the completion callback can release our saved event */
    down = lg__mac_view_point(((CGPoint (*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow")));
    for (i = 0; i < count; i++) {
        id item = lg__m1(lg__m(lg__mac_class("NSDraggingItem"), "alloc"), "initWithPasteboardWriter:", lg__mac_at(writers, i));
        ((void (*)(id, SEL, CGRect, id))objc_msgSend)(item, sel_registerName("setDraggingFrame:contents:"),
                                                     CGRectMake(down.x - 12, down.y - 12, 24, 24), icon);
        lg__mac_add(items, item);
        lg__mv(item, "release");
    }
    lg__mac_drag.active = 1;
    lg__mac_drag.returned = 0;
    lg_drag_outside();
    session = ((id (*)(id, SEL, id, id, id))objc_msgSend)(lg__mac.view, sel_registerName("beginDraggingSessionWithItems:event:source:"),
                                                         items, event, lg__mac.view);
    lg__mv(event, "release");
    if (!session && lg__mac_drag.active) {
        lg__mac_drag.active = 0;
        lg_drag_returned();
    }
}

static void lg__mac_drag_methods(Class view) {
    lg__mac_protocol(view, "NSDraggingDestination");
    lg__mac_protocol(view, "NSDraggingSource");
    class_addMethod(view, sel_registerName("draggingEntered:"), (IMP)lg__mac_drag_entered, "Q@:@");
    class_addMethod(view, sel_registerName("draggingUpdated:"), (IMP)lg__mac_drag_updated, "Q@:@");
    class_addMethod(view, sel_registerName("draggingExited:"), (IMP)lg__mac_drag_exited, "v@:@");
    class_addMethod(view, sel_registerName("wantsPeriodicDraggingUpdates"), (IMP)lg__mac_yes, LG__MAC_BOOL "@:");
    class_addMethod(view, sel_registerName("prepareForDragOperation:"), (IMP)lg__mac_drag_prepare, LG__MAC_BOOL "@:@");
    class_addMethod(view, sel_registerName("performDragOperation:"), (IMP)lg__mac_drag_perform, LG__MAC_BOOL "@:@");
    class_addMethod(view, sel_registerName("draggingSession:sourceOperationMaskForDraggingContext:"), (IMP)lg__mac_drag_source_mask, "Q@:@q");
    class_addMethod(view, sel_registerName("draggingSession:endedAtPoint:operation:"), (IMP)lg__mac_drag_ended, "v@:@{CGPoint=dd}Q");
}

static void lg__mac_drag_register(void) {
    id types = lg__m(lg__mac_class("NSMutableArray"), "array");
    lg__mac_add(types, NSPasteboardTypeFileURL);
    lg__mac_add(types, NSPasteboardTypeURL);
    lg__mac_add(types, NSPasteboardTypeString);
    lg__mac_add(types, lg__mac_string(lg__mac_drag_marker));
    ((void (*)(id, SEL, id))objc_msgSend)(lg__mac.view, sel_registerName("registerForDraggedTypes:"), types);
}
