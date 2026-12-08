/* Exercise the Cocoa bridge through AppKit without an external drag source or VoiceOver. */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_WINDOW
#include "../loguia.h"

static int failures, show_button = 1, clicks, checked, ended, drop_count, drop_action;
static float slider;
static char name[64], dropped[256];
static const char *target_type;
static id test_board;
static CGPoint test_point;
static unsigned long test_mask = LG__MAC_COPY;

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); failures++; } } while (0)

static void frame(void) {
    lg__mac_drag_before_frame();
    lg_begin_frame(420, 300, 1.0f / 60);
    if (lg_begin("Cocoa checks", 0, 0, 420, 300, LG_WINDOW_NO_TITLE | LG_WINDOW_FILL)) {
        static const char urls[] = "# Files\r\nfile:///tmp/one%20file\r\nfile:///tmp/two\r\n";
        static const unsigned char bytes[] = {7, 0, 42};
        if (show_button && lg_button("Action")) clicks++;
        lg_checkbox("Enabled", &checked);
        lg_slider("Level", &slider, 0, 10);
        lg_input_text("Name", name, sizeof name);
        lg_button("Drag source");
        if (lg_begin_drag(LG_DRAG_MOVE | LG_DRAG_AT_ONCE)) {
            lg_drag_offer("text/plain", "caf\xC3\xA9", -1);
            lg_drag_offer("text/uri-list", urls, -1);
            lg_drag_offer("application/x-loguia-test", bytes, sizeof bytes);
            lg_end_drag();
        }
        {
            int action = lg_drag_ended();
            if (action) ended = action;
        }
        if (target_type && lg_begin_drop_rect(250, 190, 130, 80)) {
            const lg_payload *p = lg_accept_drop(target_type, LG_DROP_MOVE);
            if (p && p->dropped && p->size < (int)sizeof dropped) {
                memcpy(dropped, p->data, (size_t)p->size);
                dropped[p->size] = 0;
                CHECK(p->outside);
                drop_count++;
                drop_action = p->action;
            }
            lg_end_drop();
        }
    }
    lg_end();
    lg_window_end_frame(0x171C20FF);
}
static const lg_access_node *find_node(const char *label) {
    int i, count;
    const lg_access_node *nodes = lg_access_nodes(&count);
    for (i = 0; i < count; i++) if (!strcmp(nodes[i].name, label)) return &nodes[i];
    return NULL;
}
static id child(id parent, const char *label) {
    id children = lg__m(parent, "accessibilityChildren");
    unsigned long i, count = lg__mac_count(children);
    for (i = 0; i < count; i++) {
        id element = lg__mac_at(children, i);
        if (!strcmp(lg__mac_text(lg__m(element, "accessibilityLabel")), label)) return element;
    }
    return NULL;
}
static void accessibility(void) {
    id root = child(lg__mac.view, "Cocoa checks");
    id button = child(root, "Action"), check = child(root, "Enabled");
    id field = child(root, "Name"), level = child(root, "Level");
    const lg_access_node *n = find_node("Action");
    CHECK(root && button && check && field && level && n);
    if (!root || !button || !check || !field || !level || !n) return;
    CHECK(lg__m(button, "accessibilityParent") == root);
    CHECK(!strcmp(lg__mac_text(lg__m(check, "accessibilityRole")), "AXCheckBox"));
    {
        CGRect rect = lg__mac_screen_rect(CGRectMake(n->x, n->y, n->w, n->h));
        id found = ((id (*)(id, SEL, CGPoint))objc_msgSend)(lg__mac.view, sel_registerName("accessibilityHitTest:"),
                                                          CGPointMake(CGRectGetMidX(rect), CGRectGetMidY(rect)));
        CHECK(found == button);
    }
    CHECK(lg__mb(button, "accessibilityPerformPress"));
    CHECK(lg__mb(check, "accessibilityPerformPress"));
    lg__mv1(level, "setAccessibilityValue:", lg__mac_ax_number(4.5f));
    lg__mv1(field, "setAccessibilityValue:", lg__mac_string("Caf\xC3\xA9 \xF0\x9F\x8C\x8D"));
    ((void (*)(id, SEL, BOOL))objc_msgSend)(field, sel_registerName("setAccessibilityFocused:"), YES);
    frame();
    CHECK(clicks == 1 && checked && slider == 4.5f && !strcmp(name, "Caf\xC3\xA9 \xF0\x9F\x8C\x8D"));
    CHECK(lg__m(lg__mac.view, "accessibilityFocusedUIElement") == field);
    CHECK(((long (*)(id, SEL))objc_msgSend)(field, sel_registerName("accessibilityNumberOfCharacters")) == 7);
    CHECK(child(root, "Action") == button);
    lg__m(button, "retain");
    show_button = 0;
    frame();
    CHECK(!lg__mb(button, "accessibilityPerformPress") && !child(root, "Action"));
    lg__mv(button, "release");
}

static id drag_board(id self, SEL cmd) { (void)self; (void)cmd; return test_board; }
static id drag_source(id self, SEL cmd) { (void)self; (void)cmd; return NULL; }
static unsigned long drag_mask(id self, SEL cmd) { (void)self; (void)cmd; return test_mask; }
static CGPoint drag_point(id self, SEL cmd) { (void)self; (void)cmd; return test_point; }
static id drag_info(void) {
    Class cls = objc_allocateClassPair(objc_getClass("NSObject"), "LoguiaTestDraggingInfo", 0);
    class_addMethod(cls, sel_registerName("draggingPasteboard"), (IMP)drag_board, "@@:");
    class_addMethod(cls, sel_registerName("draggingSource"), (IMP)drag_source, "@@:");
    class_addMethod(cls, sel_registerName("draggingSourceOperationMask"), (IMP)drag_mask, "Q@:");
    class_addMethod(cls, sel_registerName("draggingLocation"), (IMP)drag_point, "{CGPoint=dd}@:");
    objc_registerClassPair(cls);
    return lg__m(lg__m(lg__m((id)cls, "alloc"), "init"), "autorelease");
}
static unsigned long drag_operation(const char *selector, id info) {
    return ((unsigned long (*)(id, SEL, id))objc_msgSend)(lg__mac.view, sel_registerName(selector), info);
}
static BOOL drag_perform(id info) {
    return ((BOOL (*)(id, SEL, id))objc_msgSend)(lg__mac.view, sel_registerName("performDragOperation:"), info);
}
static void drag_at(float x, float y) {
    test_point = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(lg__mac.view, sel_registerName("convertPoint:toView:"),
                                                                  CGPointMake(x, y), NULL);
}
static void dragging(void) {
    const lg_access_node *source = find_node("Drag source");
    id info = drag_info(), writers;
    CHECK(source && info);
    if (!source || !info) return;
    lg_input_mouse_pos(source->x + 3, source->y + 3);
    lg_input_mouse_button(0, 1);
    frame();
    writers = lg__mac_drag_writers();
    CHECK(lg__mac_count(writers) == 2);
    CHECK(lg__mac_contains(lg__m(lg__mac.view, "registeredDraggedTypes"), NSPasteboardTypeFileURL));
    if (!writers) return;
    test_board = lg__m(lg__mac_class("NSPasteboard"), "pasteboardWithUniqueName");
    CHECK(((BOOL (*)(id, SEL, id))objc_msgSend)(test_board, sel_registerName("writeObjects:"), writers));
    lg_drag_outside();
    lg__mac_drag.active = 1;
    lg__mac_drag_ended(lg__mac.view, NULL, NULL, CGPointMake(0, 0), LG__MAC_MOVE);
    frame();
    CHECK(ended == LG_DROP_MOVE && !lg_mouse_down(0));

    target_type = "text/uri-list";
    drag_at(300, 225);
    CHECK(!drag_operation("draggingEntered:", info));
    frame();
    CHECK(drag_operation("draggingUpdated:", info) == LG__MAC_COPY);
    drag_at(200, 225);
    CHECK(!drag_operation("draggingUpdated:", info) && !drag_perform(info));
    drag_at(300, 225);
    CHECK(drag_perform(info));
    lg_input_mouse_pos(200, 225);          /* a later mouse event does not move the drop */
    frame();
    CHECK(drop_count == 1 && drop_action == LG_DROP_COPY);
    CHECK(!strcmp(dropped, "file:///tmp/one%20file\r\nfile:///tmp/two\r\n"));

    target_type = "application/x-loguia-test";
    test_mask = LG__MAC_COPY | LG__MAC_MOVE;
    CHECK(!drag_operation("draggingEntered:", info));
    frame();
    CHECK(drag_operation("draggingUpdated:", info) == LG__MAC_MOVE && drag_perform(info));
    frame();
    CHECK(drop_count == 2 && drop_action == LG_DROP_MOVE && dropped[0] == 7 && dropped[1] == 0 && dropped[2] == 42);

    target_type = "text/plain";
    CHECK(!drag_operation("draggingEntered:", info));
    frame();
    CHECK(drag_perform(info));
    frame();
    CHECK(drop_count == 3 && !strcmp(dropped, "caf\xC3\xA9"));
    lg__mv(test_board, "releaseGlobally");
}

static void picture(void) {
    static const unsigned char png[] = { 137, 80, 78, 71, 13, 10, 26, 10, 1, 2, 3, 4 };    /* only the bytes are carried */
    id board = lg__m(lg__mac_class("NSPasteboard"), "generalPasteboard");
    id data = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(lg__mac_class("NSData"), sel_registerName("dataWithBytes:length:"), png, sizeof png);
    const void *got;
    int size = 0;
    lg__m(board, "clearContents");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(board, sel_registerName("setData:forType:"), data, lg__mac_string("public.png"));
    got = lg_window_clipboard_picture(&size);
    CHECK(got && size == (int)sizeof png && !memcmp(got, png, sizeof png));
    lg__m(board, "clearContents");
    CHECK(!lg_window_clipboard_picture(&size) && !size);
}
int main(void) {
    lg_context *other;
    if (!lg_window_open("Loguia Cocoa checks", 420, 300)) return 1;
    lg__mac_ax.force = 1;
    lg__mac_ax_prepare();
    frame();
    other = lg_context_create();
    CHECK(other);
    if (other) {
        lg_context *previous = lg_context_set(other);
        id button = child(child(lg__mac.view, "Cocoa checks"), "Action");
        CHECK(button && lg__mb(button, "accessibilityPerformPress"));
        CHECK(!lg_access_waiting());
        lg_context_set(previous);
        frame();
        CHECK(clicks == 1);
        clicks = 0;
        CHECK(lg_context_destroy(other));
    }
    accessibility();
    dragging();
    picture();
    lg_window_close();
    if (failures) return 1;
    puts("all Cocoa checks passed");
    return 0;
}
