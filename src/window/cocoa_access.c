/* Keep one NSAccessibilityElement per exposed widget. Its methods read the
   last completed Loguia frame, including while the next frame is being made. */
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
extern void NSAccessibilityPostNotification(id element, id notification);
extern void NSAccessibilityPostNotificationWithUserInfo(id element, id notification, id user_info);
extern id NSAccessibilityLayoutChangedNotification, NSAccessibilityValueChangedNotification;
extern id NSAccessibilityFocusedUIElementChangedNotification, NSAccessibilitySelectedTextChangedNotification;
extern id NSAccessibilityAnnouncementRequestedNotification, NSAccessibilityAnnouncementKey, NSAccessibilityPriorityKey;
#ifdef __cplusplus
}
#endif

typedef struct {
    id element;
    int parent, child, next;
} lg__mac_ax_row;
static struct {
    id elements;
    lg__mac_ax_row *rows;
    int count, capacity, first, focus;
    int force, requested;
} lg__mac_ax;
static char lg__mac_ax_key;

static id lg__mac_ax_key_for(unsigned int id_number) {
    return ((id (*)(id, SEL, unsigned int))objc_msgSend)(
        lg__mac_class("NSNumber"), sel_registerName("numberWithUnsignedInt:"), id_number);
}
static id lg__mac_ax_number(float value) {
    return ((id (*)(id, SEL, float))objc_msgSend)(lg__mac_class("NSNumber"), sel_registerName("numberWithFloat:"), value);
}
static void lg__mac_ax_put(id dict, id key, id value) {
    ((void (*)(id, SEL, id, id))objc_msgSend)(dict, sel_registerName("setObject:forKey:"), value, key);
}
static lg__ctx *lg__mac_ax_context(void) {
    return lg__native_context ? &lg__native_context->state : &lg__c;
}
static const lg_access_node *lg__mac_ax_snapshot(int *count) {
    lg__ctx *c = lg__mac_ax_context();
    if (c->frame_open) { *count = c->nax_old; return c->ax_old; }
    *count = c->nax;
    return c->ax;
}
static int lg__mac_ax_index(id self) {
    id key = objc_getAssociatedObject(self, &lg__mac_ax_key);
    int count, i;
    unsigned int id_number;
    const lg_access_node *nodes;
    lg__ctx *c = lg__mac_ax_context();
    if (!key || !lg__mac_ax.count || !c->ax_on) return -1;
    id_number = ((unsigned int (*)(id, SEL))objc_msgSend)(key, sel_registerName("unsignedIntValue"));
    nodes = lg__mac_ax_snapshot(&count);
    if (!count) return -1;
    i = lg__ax_lookup(nodes, c->ax_map, c->capmap, id_number);
    return i >= 0 && i < count && i < lg__mac_ax.count && lg__mac_ax.rows[i].element == self ? i : -1;
}
static const lg_access_node *lg__mac_ax_node(id self) {
    int i = lg__mac_ax_index(self), count;
    const lg_access_node *nodes = lg__mac_ax_snapshot(&count);
    return i < 0 ? NULL : &nodes[i];
}
static int lg__mac_ax_is(id value, const char *cls) {
    return value && ((BOOL (*)(id, SEL, id))objc_msgSend)(value, sel_registerName("isKindOfClass:"), lg__mac_class(cls));
}
static BOOL lg__mac_ax_element(id self, SEL cmd) { (void)cmd; return lg__mac_ax_index(self) >= 0 ? YES : NO; }
static BOOL lg__mac_ax_view_element(id self, SEL cmd) { (void)cmd; return self == lg__mac.view && lg__mac_ax.force != 0 ? YES : NO; }

static id lg__mac_ax_role(id self, SEL cmd) {
    static const char *const roles[LG_ROLE_COUNT] = {
        "AXGroup", "AXGroup", "AXGroup", "AXGroup", "AXGroup", "AXToolbar", "AXStaticText",
        "AXStaticText", "AXHeading", "AXLink", "AXImage", "AXSplitter",
        "AXButton", "AXCheckBox", "AXCheckBox", "AXRadioButton", "AXSlider", "AXProgressIndicator",
        "AXTextField", "AXTextField", "AXTextArea", "AXComboBox",
        "AXList", "AXRow", "AXMenuBar", "AXMenu", "AXMenuItem", "AXMenuItem",
        "AXMenu", "AXHelpTag", "AXTabGroup", "AXRadioButton", "AXTable", "AXCell", "AXColumn",
        "AXOutline", "AXRow", "AXDisclosureTriangle", "AXGroup", "AXIncrementor", "AXSplitter"
    };
    const lg_access_node *n = self == lg__mac.view ? NULL : lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_string(n && n->role > LG_ROLE_NONE && n->role < LG_ROLE_COUNT ? roles[n->role] : "AXGroup");
}
static id lg__mac_ax_subrole(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!n) return NULL;
    if (n->role == LG_ROLE_PASSWORD_FIELD) return lg__mac_string("AXSecureTextField");
    if (n->role == LG_ROLE_TREE_ITEM) return lg__mac_string("AXOutlineRow");
    return NULL;
}
static id lg__mac_ax_label(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && *n->name ? lg__mac_string(n->name) : NULL;
}
static id lg__mac_ax_help(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && *n->description ? lg__mac_string(n->description) : NULL;
}
static int lg__mac_ax_text_node(const lg_access_node *n) {
    return n && (n->role == LG_ROLE_TEXT_FIELD || n->role == LG_ROLE_TEXT_EDITOR || n->role == LG_ROLE_PASSWORD_FIELD);
}
static int lg__mac_ax_adjustable(const lg_access_node *n) {
    return n && (n->role == LG_ROLE_SLIDER || n->role == LG_ROLE_SPIN_BUTTON || n->role == LG_ROLE_SPLITTER);
}
static int lg__mac_ax_number_node(const lg_access_node *n) {
    return lg__mac_ax_adjustable(n) || (n && n->role == LG_ROLE_PROGRESS);
}
static id lg__mac_ax_value(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!n) return NULL;
    if (lg__mac_ax_number_node(n)) return lg__mac_ax_number(n->value);
    if (n->state & LG_ACCESS_CHECKABLE) return lg__mac_ax_number((n->state & LG_ACCESS_CHECKED) != 0);
    if (n->role == LG_ROLE_TAB || n->role == LG_ROLE_RADIO) return lg__mac_ax_number((n->state & LG_ACCESS_SELECTED) != 0);
    if (n->role == LG_ROLE_EXPANDER) return lg__mac_ax_number((n->state & LG_ACCESS_EXPANDED) != 0);
    if (lg__mac_ax_text_node(n) || *n->text) return lg__mac_string(n->text);
    if (n->role == LG_ROLE_LABEL || n->role == LG_ROLE_STATUS || n->role == LG_ROLE_HEADING) return lg__mac_string(n->name);
    return NULL;
}
static id lg__mac_ax_min(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_number_node(n) ? lg__mac_ax_number(n->min) : NULL;
}
static id lg__mac_ax_max(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_number_node(n) ? lg__mac_ax_number(n->max) : NULL;
}
static CGRect lg__mac_ax_frame_rect(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n ? lg__mac_screen_rect(CGRectMake(n->x, n->y, n->w, n->h)) : CGRectMake(0, 0, 0, 0);
}
static id lg__mac_ax_parent(id self, SEL cmd) {
    int i = lg__mac_ax_index(self), p;
    (void)cmd;
    if (i < 0) return NULL;
    p = lg__mac_ax.rows[i].parent;
    return p < 0 ? lg__mac.view : lg__mac_ax.rows[p].element;
}
static void lg__mac_ax_wake(void) {
    if (lg__mac_ax.force == 0) return;
    lg__mac_ax.requested = 1;
    if (lg__w.idle < 1) lg__w.idle = 1;
}
static id lg__mac_ax_children(id self, SEL cmd) {
    int i;
    id children = lg__m(lg__mac_class("NSMutableArray"), "array");
    (void)cmd;
    if (self == lg__mac.view) {
        if (!lg__mac_ax_context()->ax_on) { lg__mac_ax_wake(); return children; }
        i = lg__mac_ax.count ? lg__mac_ax.first : -1;
    } else {
        i = lg__mac_ax_index(self);
        i = i >= 0 ? lg__mac_ax.rows[i].child : -1;
    }
    for (; i >= 0; i = lg__mac_ax.rows[i].next) lg__mac_add(children, lg__mac_ax.rows[i].element);
    return children;
}
static id lg__mac_ax_focused_element(id self, SEL cmd) {
    (void)cmd;
    if (self != lg__mac.view || lg__mac_ax.force == 0) return NULL;
    if (!lg__mac_ax_context()->ax_on) { lg__mac_ax_wake(); return self; }
    return lg__mac_ax.focus >= 0 ? lg__mac_ax.rows[lg__mac_ax.focus].element : self;
}
static id lg__mac_ax_hit(id self, SEL cmd, CGPoint screen) {
    int count, i;
    CGPoint p;
    const lg_access_node *nodes;
    (void)cmd;
    if (self != lg__mac.view || lg__mac_ax.force == 0) return NULL;
    if (!lg__mac_ax_context()->ax_on) lg__mac_ax_wake();
    nodes = lg__mac_ax_snapshot(&count);
    p = ((CGPoint (*)(id, SEL, CGPoint))objc_msgSend)(lg__mac.window, sel_registerName("convertPointFromScreen:"), screen);
    p = lg__mac_view_point(p);
    i = count < lg__mac_ax.count ? count : lg__mac_ax.count;
    while (i-- > 0) {
        const lg_access_node *n = &nodes[i];
        if (lg__mac_ax.rows[i].element && !(n->state & LG_ACCESS_OFFSCREEN) &&
            lg__in(lg__r(n->x, n->y, n->w, n->h), (float)p.x, (float)p.y)) return lg__mac_ax.rows[i].element;
    }
    return self;
}

static BOOL lg__mac_ax_enabled(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && !(n->state & LG_ACCESS_DISABLED) ? YES : NO;
}
static BOOL lg__mac_ax_focused(id self, SEL cmd) { (void)cmd; return self == lg__mac_ax_focused_element(lg__mac.view, NULL) ? YES : NO; }
static BOOL lg__mac_ax_selected(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && (n->state & LG_ACCESS_SELECTED) ? YES : NO;
}
static BOOL lg__mac_ax_expanded(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return n && (n->state & LG_ACCESS_EXPANDED) ? YES : NO;
}
static void lg__mac_ax_do(const lg_access_node *n, int action, float value, const char *text) {
    lg_context *previous = lg_context_get();
    if (lg__native_context) lg_context_set(lg__native_context);
    lg_access_do(n->id, action, value, text);
    lg_context_set(previous);
    lg__mac_ax_wake();
}
static int lg__mac_ax_actionable(const lg_access_node *n) {
    return n && (n->state & LG_ACCESS_FOCUSABLE) && !(n->state & LG_ACCESS_DISABLED);
}
static int lg__mac_ax_can_press(const lg_access_node *n) {
    if (!lg__mac_ax_actionable(n)) return 0;
    switch (n->role) {
    case LG_ROLE_BUTTON: case LG_ROLE_TOGGLE_BUTTON: case LG_ROLE_CHECKBOX: case LG_ROLE_RADIO: case LG_ROLE_LINK:
    case LG_ROLE_COMBO_BOX: case LG_ROLE_LIST_ITEM: case LG_ROLE_MENU: case LG_ROLE_MENU_ITEM: case LG_ROLE_CHECK_MENU_ITEM:
    case LG_ROLE_TAB: case LG_ROLE_TREE_ITEM: case LG_ROLE_EXPANDER: case LG_ROLE_COLUMN_HEADER: case LG_ROLE_SPIN_BUTTON:
        return 1;
    }
    return 0;
}
static int lg__mac_ax_can_set_value(const lg_access_node *n) {
    return lg__mac_ax_actionable(n) && (lg__mac_ax_adjustable(n) ||
        (lg__mac_ax_text_node(n) && (n->state & LG_ACCESS_EDITABLE) && !(n->state & LG_ACCESS_READ_ONLY)));
}
static void lg__mac_ax_set_focus(id self, SEL cmd, BOOL focus) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (focus && lg__mac_ax_actionable(n)) lg__mac_ax_do(n, LG_ACCESS_FOCUS, 0, NULL);
}
static BOOL lg__mac_ax_press(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_can_press(n)) return NO;
    lg__mac_ax_do(n, LG_ACCESS_PRESS, 0, NULL);
    return YES;
}
static BOOL lg__mac_ax_step(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    float step;
    if (!lg__mac_ax_actionable(n) || !lg__mac_ax_adjustable(n)) return NO;
    step = n->step > 0 ? n->step : (n->max - n->min) / 100;
    if (cmd == sel_registerName("accessibilityPerformDecrement")) step = -step;
    lg__mac_ax_do(n, LG_ACCESS_SET_VALUE, lg__clamp(n->value + step, n->min, n->max), NULL);
    return YES;
}
static void lg__mac_ax_set_value(id self, SEL cmd, id value) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_can_set_value(n)) return;
    if (lg__mac_ax_adjustable(n)) {
        float v;
        if (!lg__mac_ax_is(value, "NSNumber")) return;
        v = ((float (*)(id, SEL))objc_msgSend)(value, sel_registerName("floatValue"));
        if (v == v) lg__mac_ax_do(n, LG_ACCESS_SET_VALUE, lg__clamp(v, n->min, n->max), NULL);
    } else if (lg__mac_ax_is(value, "NSString")) lg__mac_ax_do(n, LG_ACCESS_SET_TEXT, 0, lg__mac_text(value));
}

static unsigned long lg__mac_ax_utf16(const char *text, int chars) {
    const char *p = text, *end = p + strlen(p);
    unsigned long units = 0;
    while (p < end && chars-- > 0) {
        unsigned int cp;
        p = lg__utf8(p, end, &cp);
        units += cp >= 0x10000 ? 2 : 1;
    }
    return units;
}
static long lg__mac_ax_text_length(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    return lg__mac_ax_text_node(n) ? (long)lg__mac_ax_utf16(n->text, INT_MAX) : 0;
}
static lg__mac_range lg__mac_ax_selection(id self, SEL cmd) {
    const lg_access_node *n = lg__mac_ax_node(self);
    lg__mac_range r = {0, 0};
    (void)cmd;
    if (lg__mac_ax_text_node(n)) {
        unsigned long a = lg__mac_ax_utf16(n->text, n->caret), b = lg__mac_ax_utf16(n->text, n->selection);
        r.location = a < b ? a : b;
        r.length = a > b ? a - b : b - a;
    }
    return r;
}
static id lg__mac_ax_string_range(id self, SEL cmd, lg__mac_range r) {
    const lg_access_node *n = lg__mac_ax_node(self);
    unsigned long count;
    (void)cmd;
    if (!lg__mac_ax_text_node(n)) return NULL;
    count = lg__mac_ax_utf16(n->text, INT_MAX);
    if (r.location > count || r.length > count - r.location) return NULL;
    return ((id (*)(id, SEL, lg__mac_range))objc_msgSend)(lg__mac_string(n->text), sel_registerName("substringWithRange:"), r);
}
static id lg__mac_ax_selected_text(id self, SEL cmd) {
    (void)cmd;
    return lg__mac_ax_string_range(self, NULL, lg__mac_ax_selection(self, NULL));
}
static void lg__mac_ax_set_selection(id self, SEL cmd, lg__mac_range r) {
    const lg_access_node *n = lg__mac_ax_node(self);
    (void)cmd;
    if (!lg__mac_ax_actionable(n) || !lg__mac_ax_text_node(n) || r.length) return;
    if (!(n->state & LG_ACCESS_FOCUSED)) lg__mac_ax_do(n, LG_ACCESS_FOCUS, 0, NULL);
    lg__mac_ax_do(n, LG_ACCESS_SET_CARET, (float)lg__ax_chars(n->text, lg__mac_byte(n->text, r.location)), NULL);
}
static BOOL lg__mac_ax_allowed(id self, SEL cmd, SEL selector) {
    const lg_access_node *n = lg__mac_ax_node(self);
    struct objc_super base;
    if (selector == sel_registerName("accessibilityPerformPress")) return lg__mac_ax_can_press(n) ? YES : NO;
    if (selector == sel_registerName("accessibilityPerformIncrement") || selector == sel_registerName("accessibilityPerformDecrement"))
        return lg__mac_ax_actionable(n) && lg__mac_ax_adjustable(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilityValue:")) return lg__mac_ax_can_set_value(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilityFocused:")) return lg__mac_ax_actionable(n) ? YES : NO;
    if (selector == sel_registerName("setAccessibilitySelectedTextRange:"))
        return lg__mac_ax_actionable(n) && lg__mac_ax_text_node(n) ? YES : NO;
    base.receiver = self;
    base.super_class = objc_getClass("NSAccessibilityElement");
    return ((BOOL (*)(struct objc_super *, SEL, SEL))objc_msgSendSuper)(&base, cmd, selector);
}

static void lg__mac_ax_methods(Class view) {
    Class cls = objc_getClass("LoguiaAccessibilityElement");
    if (!cls) {
        cls = objc_allocateClassPair(objc_getClass("NSAccessibilityElement"), "LoguiaAccessibilityElement", 0);
        class_addMethod(cls, sel_registerName("isAccessibilityElement"), (IMP)lg__mac_ax_element, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityRole"), (IMP)lg__mac_ax_role, "@@:");
        class_addMethod(cls, sel_registerName("accessibilitySubrole"), (IMP)lg__mac_ax_subrole, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityLabel"), (IMP)lg__mac_ax_label, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityHelp"), (IMP)lg__mac_ax_help, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityValue"), (IMP)lg__mac_ax_value, "@@:");
        class_addMethod(cls, sel_registerName("setAccessibilityValue:"), (IMP)lg__mac_ax_set_value, "v@:@");
        class_addMethod(cls, sel_registerName("accessibilityMinValue"), (IMP)lg__mac_ax_min, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityMaxValue"), (IMP)lg__mac_ax_max, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityFrame"), (IMP)lg__mac_ax_frame_rect, "{CGRect={CGPoint=dd}{CGSize=dd}}@:");
        class_addMethod(cls, sel_registerName("accessibilityParent"), (IMP)lg__mac_ax_parent, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityChildren"), (IMP)lg__mac_ax_children, "@@:");
        class_addMethod(cls, sel_registerName("isAccessibilityEnabled"), (IMP)lg__mac_ax_enabled, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("isAccessibilityFocused"), (IMP)lg__mac_ax_focused, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("setAccessibilityFocused:"), (IMP)lg__mac_ax_set_focus, "v@:" LG__MAC_BOOL);
        class_addMethod(cls, sel_registerName("isAccessibilitySelected"), (IMP)lg__mac_ax_selected, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("isAccessibilityExpanded"), (IMP)lg__mac_ax_expanded, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformPress"), (IMP)lg__mac_ax_press, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformIncrement"), (IMP)lg__mac_ax_step, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformDecrement"), (IMP)lg__mac_ax_step, LG__MAC_BOOL "@:");
        class_addMethod(cls, sel_registerName("accessibilityNumberOfCharacters"), (IMP)lg__mac_ax_text_length, "q@:");
        class_addMethod(cls, sel_registerName("accessibilitySelectedTextRange"), (IMP)lg__mac_ax_selection, "{_NSRange=QQ}@:");
        class_addMethod(cls, sel_registerName("setAccessibilitySelectedTextRange:"), (IMP)lg__mac_ax_set_selection, "v@:{_NSRange=QQ}");
        class_addMethod(cls, sel_registerName("accessibilitySelectedText"), (IMP)lg__mac_ax_selected_text, "@@:");
        class_addMethod(cls, sel_registerName("accessibilityStringForRange:"), (IMP)lg__mac_ax_string_range, "@@:{_NSRange=QQ}");
        class_addMethod(cls, sel_registerName("isAccessibilitySelectorAllowed:"), (IMP)lg__mac_ax_allowed, LG__MAC_BOOL "@::");
        objc_registerClassPair(cls);
    }
    class_addMethod(view, sel_registerName("isAccessibilityElement"), (IMP)lg__mac_ax_view_element, LG__MAC_BOOL "@:");
    class_addMethod(view, sel_registerName("accessibilityRole"), (IMP)lg__mac_ax_role, "@@:");
    class_addMethod(view, sel_registerName("accessibilityChildren"), (IMP)lg__mac_ax_children, "@@:");
    class_addMethod(view, sel_registerName("accessibilityFocusedUIElement"), (IMP)lg__mac_ax_focused_element, "@@:");
    class_addMethod(view, sel_registerName("accessibilityHitTest:"), (IMP)lg__mac_ax_hit, "@@:{CGPoint=dd}");
}

static void lg__mac_ax_open(void) {
    const char *force = getenv("LOGUIA_ACCESSIBILITY");
    memset(&lg__mac_ax, 0, sizeof lg__mac_ax);
    lg__mac_ax.force = force && !strcmp(force, "0") ? 0 : force && !strcmp(force, "1") ? 1 : -1;
    lg__mac_ax.first = lg__mac_ax.focus = -1;
}
static int lg__mac_ax_workspace(id workspace, const char *selector) {
    SEL sel = sel_registerName(selector);
    return ((BOOL (*)(id, SEL, SEL))objc_msgSend)(workspace, sel_registerName("respondsToSelector:"), sel) &&
           ((BOOL (*)(id, SEL))objc_msgSend)(workspace, sel);
}
static void lg__mac_ax_prepare(void) {
    id workspace;
    if (lg__mac_ax.force == 0 || lg_access_enabled()) return;
    workspace = lg__m(lg__mac_class("NSWorkspace"), "sharedWorkspace");
    if (lg__mac_ax.force == 1 || lg__mac_ax.requested ||
        lg__mac_ax_workspace(workspace, "isVoiceOverEnabled") || lg__mac_ax_workspace(workspace, "isSwitchControlEnabled"))
        lg_access_enable(1);
}
static void lg__mac_ax_close(void) {
    lg__mv(lg__mac_ax.elements, "release");
    LOGUIA_FREE(lg__mac_ax.rows);
    memset(&lg__mac_ax, 0, sizeof lg__mac_ax);
    lg__mac_ax.first = lg__mac_ax.focus = -1;
}

static void lg__mac_ax_announce(void) {
    int urgent;
    const char *say = lg_access_announcement(&urgent);
    id info, message = say ? lg__mac_string(say) : NULL;
    if (!message) return;
    info = lg__m(lg__mac_class("NSMutableDictionary"), "dictionary");
    lg__mac_ax_put(info, NSAccessibilityAnnouncementKey, message);
    lg__mac_ax_put(info, NSAccessibilityPriorityKey, lg__mac_ax_number(urgent ? 90 : 50));
    NSAccessibilityPostNotificationWithUserInfo(lg__mac.window, NSAccessibilityAnnouncementRequestedNotification, info);
}
static void lg__mac_ax_frame(void) {
    int count, i, layout, focus;
    const lg_access_node *nodes;
    id next, old, cls, before, after;
    if (lg__mac_ax.force == 0) return;
    if (!lg_access_enabled()) {
        if (lg__mac_ax.elements) {
            lg__mv(lg__mac_ax.elements, "release");
            lg__mac_ax.elements = NULL;
            lg__mac_ax.count = 0;
            lg__mac_ax.first = lg__mac_ax.focus = -1;
            NSAccessibilityPostNotification(lg__mac.view, NSAccessibilityLayoutChangedNotification);
        }
        lg__mac_ax_announce();
        return;
    }
    nodes = lg_access_nodes(&count);
    old = lg__mac_ax.elements;
    before = lg__mac_ax.focus >= 0 ? lg__mac_ax.rows[lg__mac_ax.focus].element : NULL;
    layout = count != lg__mac_ax.count || !old;
    if (!lg__ax_grow((void **)&lg__mac_ax.rows, &lg__mac_ax.capacity, count, (int)sizeof *lg__mac_ax.rows)) return;
    next = lg__m(lg__m(lg__mac_class("NSMutableDictionary"), "alloc"), "init");
    cls = lg__mac_class("LoguiaAccessibilityElement");
    for (i = 0; i < count; i++) {
        lg__mac_ax_row *row = &lg__mac_ax.rows[i];
        int parent = nodes[i].parent;
        row->child = row->next = -1;
        row->parent = parent;
        row->element = NULL;
        if (nodes[i].state & LG_ACCESS_HIDDEN || (parent >= 0 && !lg__mac_ax.rows[parent].element)) continue;
        {
            id key = lg__mac_ax_key_for(nodes[i].id), element = lg__m1(old, "objectForKey:", key);
            if (lg__m1(next, "objectForKey:", key)) continue;   /* the first of two identical widget IDs wins */
            if (!element) {
                element = lg__m(lg__m(cls, "alloc"), "init");
                if (!element) continue;
                objc_setAssociatedObject(element, &lg__mac_ax_key, key, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                lg__mv(element, "autorelease");
                layout = 1;
            }
            row->element = element;
            lg__mac_ax_put(next, key, element);
        }
    }
    lg__mac_ax.first = -1;
    for (i = count - 1; i >= 0; i--) {
        lg__mac_ax_row *row = &lg__mac_ax.rows[i];
        int *head;
        if (!row->element) continue;
        head = row->parent < 0 ? &lg__mac_ax.first : &lg__mac_ax.rows[row->parent].child;
        row->next = *head;
        *head = i;
    }
    layout |= lg__mac_count(old) != lg__mac_count(next);
    lg__mac_ax.count = count;
    lg__mac_ax.elements = next;
    focus = lg_access_focus();
    after = focus >= 0 && focus < count ? lg__mac_ax.rows[focus].element : NULL;
    lg__mac_ax.focus = after ? focus : -1;
    for (i = 0; i < count; i++) {
        const lg_access_node *n = &nodes[i];
        id element = lg__mac_ax.rows[i].element;
        if (!element || (n->changes & LG_ACCESS_NEW)) continue;
        if (n->changes & (LG_ACCESS_CHILDREN_CHANGED | LG_ACCESS_NAME_CHANGED | LG_ACCESS_DESCRIPTION_CHANGED)) layout = 1;
        if (n->changes & (LG_ACCESS_VALUE_CHANGED | LG_ACCESS_TEXT_CHANGED | LG_ACCESS_STATE_CHANGED))
            NSAccessibilityPostNotification(element, NSAccessibilityValueChangedNotification);
        if (n->changes & LG_ACCESS_CARET_MOVED)
            NSAccessibilityPostNotification(element, NSAccessibilitySelectedTextChangedNotification);
    }
    if (layout) NSAccessibilityPostNotification(lg__mac.view, NSAccessibilityLayoutChangedNotification);
    if (before != after) NSAccessibilityPostNotification(after ? after : lg__mac.view, NSAccessibilityFocusedUIElementChangedNotification);
    lg__mv(old, "release");
    lg__mac_ax_announce();
}
