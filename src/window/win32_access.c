/* Windows UI Automation. COM clients read the last completed frame, even when the
   window thread is drawing. Actions go back to that thread before the next frame. */
#include <windows.h>
#include <uiautomationcore.h>
#include <uiautomationclient.h>
#include <limits.h>

#define LG__UIA_ROOT_ID (-25)
#define LG__UIA_WAKE (WM_APP + 0x4C7)
#define LG__UIA_UNAVAILABLE ((HRESULT)0x80040201L)
#define LG__UIA_DISABLED ((HRESULT)0x80040200L)
#define LG__UIA_INVALID_OPERATION ((HRESULT)0x80131509L)

enum {
    LG__UIA_SIMPLE, LG__UIA_FRAGMENT, LG__UIA_ROOT, LG__UIA_INVOKE, LG__UIA_TOGGLE,
    LG__UIA_RANGE, LG__UIA_VALUE, LG__UIA_EXPAND, LG__UIA_SELECTION, LG__UIA_SELECT_ITEM,
    LG__UIA_SCROLL_ITEM, LG__UIA_TEXT, LG__UIA_INTERFACE_COUNT
};

/* The first pointer in each interface is its COM vtable in both C and C++. */
typedef struct lg__uia_provider lg__uia_provider;
typedef struct { const void *vtbl; lg__uia_provider *owner; } lg__uia_interface;
struct lg__uia_provider {
    lg__uia_interface iface[LG__UIA_INTERFACE_COUNT];
    LONG refs;
    unsigned int id;                 /* zero is the native window itself */
};

typedef struct { int layer; lg__rect clip; } lg__uia_node_geometry;

typedef struct {
    lg__uia_provider *provider;
    int parent, first, last, next, previous;
    int text_first, text_count;
    lg__uia_node_geometry geometry;
} lg__uia_row;

typedef struct {
    unsigned int id;
    int start, end, next, positions;   /* UTF-8 byte offsets, and where this line's x coordinates start */
    int span_first, span_count;
    float trailing;
    lg__rect clip;
} lg__uia_line;

typedef struct {
    lg__uia_line *lines;
    float *positions;
    lg__text_span *spans;
    int count, line_capacity, used, position_capacity;
    int span_used, span_capacity;
} lg__uia_layout;

typedef struct {
    HWND hwnd;
    POINT origin;
    RECT window;
    double scale_x, scale_y;
    int count, focus, active, offscreen;
    lg_access_node *nodes;
    lg__uia_row *rows;                /* row 0 is the root, row i + 1 wraps nodes[i] */
    char *text;
    int *map, map_cap;
    lg__uia_layout layout;
} lg__uia_tree;

typedef struct {
    lg__uia_provider *provider;
    int action, start, end;
    float value;
    char *text;
} lg__uia_request;

static SRWLOCK lg__uia_lock = SRWLOCK_INIT;
static lg__uia_tree *lg__uia_current;
static lg__uia_request lg__uia_requests[8];
static int lg__uia_pending;
static int lg__uia_allowed, lg__uia_started;       /* only the window thread changes these */
static lg__uia_layout lg__uia_edit_layout;
static lg__uia_node_geometry *lg__uia_node_positions;
static int lg__uia_position_count, lg__uia_position_capacity;

static LRESULT (WINAPI *lg__uia_return)(HWND, WPARAM, LPARAM, IRawElementProviderSimple *);
static HRESULT (WINAPI *lg__uia_host)(HWND, IRawElementProviderSimple **);
static HRESULT (WINAPI *lg__uia_disconnect)(IRawElementProviderSimple *);
static BOOL (WINAPI *lg__uia_listening)(void);
static HRESULT (WINAPI *lg__uia_event)(IRawElementProviderSimple *, EVENTID);
static HRESULT (WINAPI *lg__uia_property_event)(IRawElementProviderSimple *, PROPERTYID, VARIANT, VARIANT);
static HRESULT (WINAPI *lg__uia_structure_event)(IRawElementProviderSimple *, enum StructureChangeType, int *, int);
static HRESULT (WINAPI *lg__uia_notification)(IRawElementProviderSimple *, enum NotificationKind, enum NotificationProcessing, BSTR, BSTR);
static HRESULT (WINAPI *lg__uia_unsupported_value)(IUnknown **);
static BOOL (WINAPI *lg__uia_physical)(HWND, LPPOINT);
static BSTR (WINAPI *lg__uia_alloc_string)(const OLECHAR *, UINT);
static void (WINAPI *lg__uia_free_string)(BSTR);
static UINT (WINAPI *lg__uia_string_length)(BSTR);
static SAFEARRAY *(WINAPI *lg__uia_array)(VARTYPE, LONG, ULONG);
static HRESULT (WINAPI *lg__uia_array_put)(SAFEARRAY *, LONG *, void *);
static HRESULT (WINAPI *lg__uia_array_free)(SAFEARRAY *);

static int lg__uia_load(void) {
    static int loaded;
    HMODULE uia, ole;
    if (loaded) return lg__uia_return != NULL;
    loaded = 1;
    /* COM clients can hold providers after the window has closed. Keep these functions loaded. */
    uia = LoadLibraryW(L"uiautomationcore.dll");
    ole = LoadLibraryW(L"oleaut32.dll");
    if (!uia || !ole) return 0;
#define LG__UIA_LOAD(out, dll, name, type) out = (type)(void (*)(void))GetProcAddress(dll, name)
    LG__UIA_LOAD(lg__uia_return, uia, "UiaReturnRawElementProvider", LRESULT (WINAPI *)(HWND, WPARAM, LPARAM, IRawElementProviderSimple *));
    LG__UIA_LOAD(lg__uia_host, uia, "UiaHostProviderFromHwnd", HRESULT (WINAPI *)(HWND, IRawElementProviderSimple **));
    LG__UIA_LOAD(lg__uia_disconnect, uia, "UiaDisconnectProvider", HRESULT (WINAPI *)(IRawElementProviderSimple *));
    LG__UIA_LOAD(lg__uia_listening, uia, "UiaClientsAreListening", BOOL (WINAPI *)(void));
    LG__UIA_LOAD(lg__uia_event, uia, "UiaRaiseAutomationEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, EVENTID));
    LG__UIA_LOAD(lg__uia_property_event, uia, "UiaRaiseAutomationPropertyChangedEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, PROPERTYID, VARIANT, VARIANT));
    LG__UIA_LOAD(lg__uia_structure_event, uia, "UiaRaiseStructureChangedEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, enum StructureChangeType, int *, int));
    LG__UIA_LOAD(lg__uia_notification, uia, "UiaRaiseNotificationEvent", HRESULT (WINAPI *)(IRawElementProviderSimple *, enum NotificationKind, enum NotificationProcessing, BSTR, BSTR));
    LG__UIA_LOAD(lg__uia_unsupported_value, uia, "UiaGetReservedNotSupportedValue", HRESULT (WINAPI *)(IUnknown **));
    LG__UIA_LOAD(lg__uia_physical, GetModuleHandleW(L"user32.dll"), "LogicalToPhysicalPointForPerMonitorDPI", BOOL (WINAPI *)(HWND, LPPOINT));
    LG__UIA_LOAD(lg__uia_alloc_string, ole, "SysAllocStringLen", BSTR (WINAPI *)(const OLECHAR *, UINT));
    LG__UIA_LOAD(lg__uia_free_string, ole, "SysFreeString", void (WINAPI *)(BSTR));
    LG__UIA_LOAD(lg__uia_string_length, ole, "SysStringLen", UINT (WINAPI *)(BSTR));
    LG__UIA_LOAD(lg__uia_array, ole, "SafeArrayCreateVector", SAFEARRAY *(WINAPI *)(VARTYPE, LONG, ULONG));
    LG__UIA_LOAD(lg__uia_array_put, ole, "SafeArrayPutElement", HRESULT (WINAPI *)(SAFEARRAY *, LONG *, void *));
    LG__UIA_LOAD(lg__uia_array_free, ole, "SafeArrayDestroy", HRESULT (WINAPI *)(SAFEARRAY *));
#undef LG__UIA_LOAD
    if (!lg__uia_host || !lg__uia_alloc_string || !lg__uia_free_string || !lg__uia_string_length ||
        !lg__uia_array || !lg__uia_array_put || !lg__uia_array_free) lg__uia_return = NULL;
    return lg__uia_return != NULL;
}

static BSTR lg__uia_wide(const char *text) {
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    BSTR wide = length ? lg__uia_alloc_string(NULL, (UINT)(length - 1)) : NULL;
    if (wide) MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, length);
    return wide;
}

static void lg__uia_unref(lg__uia_provider *provider) {
    if (InterlockedDecrement(&provider->refs) == 0) HeapFree(GetProcessHeap(), 0, provider);
}

static lg__uia_interface *lg__uia_ref(lg__uia_provider *provider, int iface) {
    InterlockedIncrement(&provider->refs);
    return &provider->iface[iface];
}

static IRawElementProviderSimple *lg__uia_simple(lg__uia_provider *provider) {
    return (IRawElementProviderSimple *)&provider->iface[LG__UIA_SIMPLE];
}

static ULONG STDMETHODCALLTYPE lg__uia_add_ref(lg__uia_interface *self) {
    return (ULONG)InterlockedIncrement(&self->owner->refs);
}

static ULONG STDMETHODCALLTYPE lg__uia_release(lg__uia_interface *self) {
    lg__uia_provider *provider = self->owner;
    LONG count = InterlockedDecrement(&provider->refs);
    if (!count) HeapFree(GetProcessHeap(), 0, provider);
    return (ULONG)count;
}

static int lg__uia_row_for_id(const lg__uia_tree *tree, unsigned int id) {
    int index;
    if (!tree) return -1;
    if (!id) return 0;
    index = lg__ax_lookup(tree->nodes, tree->map, tree->map_cap, id);
    return index < 0 ? -1 : index + 1;
}

static int lg__uia_find(const lg__uia_tree *tree, const lg__uia_provider *provider) {
    int row = lg__uia_row_for_id(tree, provider->id);
    return row >= 0 && tree->rows[row].provider == provider ? row : -1;
}

static const lg_access_node *lg__uia_node(const lg__uia_tree *tree, int row) {
    return row > 0 ? &tree->nodes[row - 1] : NULL;
}

static int lg__uia_selected(const lg_access_node *node) {
    return (node->state & (node->role == LG_ROLE_RADIO ? LG_ACCESS_CHECKED : LG_ACCESS_SELECTED)) != 0;
}

static int lg__uia_read_only(const lg_access_node *node) {
    return !(node->state & LG_ACCESS_EDITABLE) || (node->state & LG_ACCESS_READ_ONLY);
}

static unsigned int lg__uia_patterns(const lg_access_node *node) {
    unsigned int patterns = 0;
    if (!node) return 0;
    if (node->state & LG_ACCESS_EXPANDABLE) patterns |= 1U << LG__UIA_EXPAND;
    if ((node->state & LG_ACCESS_CHECKABLE) && node->role != LG_ROLE_RADIO) patterns |= 1U << LG__UIA_TOGGLE;
    if ((node->state & LG_ACCESS_SELECTABLE) || node->role == LG_ROLE_RADIO) patterns |= 1U << LG__UIA_SELECT_ITEM;
    if (node->state & LG_ACCESS_FOCUSABLE) patterns |= 1U << LG__UIA_SCROLL_ITEM;
    switch (node->role) {
    case LG_ROLE_BUTTON: case LG_ROLE_LINK: case LG_ROLE_MENU_ITEM:
        if (!(node->state & LG_ACCESS_EXPANDABLE)) patterns |= 1U << LG__UIA_INVOKE;
        break;
    case LG_ROLE_SLIDER: case LG_ROLE_PROGRESS: case LG_ROLE_SPIN_BUTTON: case LG_ROLE_SPLITTER:
        patterns |= 1U << LG__UIA_RANGE;
        break;
    case LG_ROLE_TEXT_FIELD: case LG_ROLE_TEXT_EDITOR:
        patterns |= 1U << LG__UIA_TEXT;
        /* fall through */
    case LG_ROLE_COMBO_BOX:
        patterns |= 1U << LG__UIA_VALUE;
        break;
    case LG_ROLE_LIST: case LG_ROLE_TAB_LIST: case LG_ROLE_TREE:
        patterns |= 1U << LG__UIA_SELECTION;
        break;
    }
    return patterns;
}

static const GUID lg__uia_iids[] = {
    {0xd6dd68d1, 0x86fd, 0x4332, {0x86,0x66,0x9a,0xbe,0xde,0xa2,0xd2,0x4c}},
    {0xf7063da8, 0x8359, 0x439c, {0x92,0x97,0xbb,0xc5,0x29,0x9a,0x7d,0x87}},
    {0x620ce2a5, 0xab8f, 0x40a9, {0x86,0xcb,0xde,0x3c,0x75,0x59,0x9b,0x58}},
    {0x54fcb24b, 0xe18e, 0x47a2, {0xb4,0xd3,0xec,0xcb,0xe7,0x75,0x99,0xa2}},
    {0x56d00bd0, 0xc4f4, 0x433c, {0xa8,0x36,0x1a,0x52,0xa5,0x7e,0x08,0x92}},
    {0x36dc7aef, 0x33e6, 0x4691, {0xaf,0xe1,0x2b,0xe7,0x27,0x4b,0x3d,0x33}},
    {0xc7935180, 0x6fb3, 0x4201, {0xb1,0x74,0x7d,0xf7,0x3a,0xdb,0xf6,0x4a}},
    {0xd847d3a5, 0xcab0, 0x4a98, {0x8c,0x32,0xec,0xb4,0x5c,0x59,0xad,0x24}},
    {0xfb8b03af, 0x3bdf, 0x48d4, {0xbd,0x36,0x1a,0x65,0x79,0x3b,0xe1,0x68}},
    {0x2acad808, 0xb2d4, 0x452d, {0xa4,0x07,0x91,0xff,0x1a,0xd1,0x67,0xb2}},
    {0x2360c714, 0x4bf1, 0x4b26, {0xba,0x65,0x9b,0x21,0x31,0x61,0x27,0xeb}},
    {0x3589c92c, 0x63f3, 0x4367, {0x99,0xbb,0xad,0xa6,0x53,0xb7,0x7c,0xf2}}
};
static const GUID lg__uia_unknown = {0, 0, 0, {0xc0,0,0,0,0,0,0,0x46}};

#ifdef __cplusplus
#define LG__UIA_IID(iid) (&(iid))
#else
#define LG__UIA_IID(iid) (iid)
#endif

static HRESULT STDMETHODCALLTYPE lg__uia_query(lg__uia_interface *self, REFIID iid, void **out) {
    lg__uia_provider *provider = self->owner;
    int i;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!memcmp(LG__UIA_IID(iid), &lg__uia_unknown, sizeof(GUID))) i = LG__UIA_SIMPLE;
    else {
        for (i = 0; i < LG__UIA_INTERFACE_COUNT; i++)
            if (!memcmp(LG__UIA_IID(iid), &lg__uia_iids[i], sizeof(GUID))) break;
    }
    if (i == LG__UIA_INTERFACE_COUNT || !provider->iface[i].vtbl) return E_NOINTERFACE;
    *out = lg__uia_ref(provider, i);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_options(lg__uia_interface *self, enum ProviderOptions *out) {
    (void)self;
    *out = ProviderOptions_ServerSideProvider;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_pattern(lg__uia_interface *self, PATTERNID id, IUnknown **out) {
    const PATTERNID patterns[] = {
        UIA_InvokePatternId, UIA_TogglePatternId, UIA_RangeValuePatternId, UIA_ValuePatternId,
        UIA_ExpandCollapsePatternId, UIA_SelectionPatternId, UIA_SelectionItemPatternId, UIA_ScrollItemPatternId,
        UIA_TextPatternId
    };
    int i, row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) {
        unsigned int available = lg__uia_patterns(lg__uia_node(lg__uia_current, row));
        for (i = 0; i < (int)(sizeof patterns / sizeof *patterns); i++) {
            int iface = LG__UIA_INVOKE + i;
            if (id == patterns[i] && (available & (1U << iface))) {
                *out = (IUnknown *)lg__uia_ref(self->owner, iface);
                break;
            }
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static int lg__uia_control_type(int role) {
    switch (role) {
    case LG_ROLE_WINDOW: case LG_ROLE_DIALOG: case LG_ROLE_PANEL: case LG_ROLE_POPUP: return UIA_PaneControlTypeId;
    case LG_ROLE_TOOLBAR: return UIA_ToolBarControlTypeId;
    case LG_ROLE_STATUS: return UIA_StatusBarControlTypeId;
    case LG_ROLE_LABEL: case LG_ROLE_HEADING: return UIA_TextControlTypeId;
    case LG_ROLE_LINK: return UIA_HyperlinkControlTypeId;
    case LG_ROLE_IMAGE: return UIA_ImageControlTypeId;
    case LG_ROLE_SEPARATOR: return UIA_SeparatorControlTypeId;
    case LG_ROLE_BUTTON: case LG_ROLE_TOGGLE_BUTTON: case LG_ROLE_EXPANDER: return UIA_ButtonControlTypeId;
    case LG_ROLE_CHECKBOX: return UIA_CheckBoxControlTypeId;
    case LG_ROLE_RADIO: return UIA_RadioButtonControlTypeId;
    case LG_ROLE_SLIDER: return UIA_SliderControlTypeId;
    case LG_ROLE_PROGRESS: return UIA_ProgressBarControlTypeId;
    case LG_ROLE_TEXT_FIELD: case LG_ROLE_TEXT_EDITOR: case LG_ROLE_PASSWORD_FIELD: return UIA_EditControlTypeId;
    case LG_ROLE_COMBO_BOX: return UIA_ComboBoxControlTypeId;
    case LG_ROLE_LIST: return UIA_ListControlTypeId;
    case LG_ROLE_LIST_ITEM: return UIA_ListItemControlTypeId;
    case LG_ROLE_MENU_BAR: return UIA_MenuBarControlTypeId;
    case LG_ROLE_MENU: return UIA_MenuControlTypeId;
    case LG_ROLE_MENU_ITEM: case LG_ROLE_CHECK_MENU_ITEM: return UIA_MenuItemControlTypeId;
    case LG_ROLE_TOOLTIP: return UIA_ToolTipControlTypeId;
    case LG_ROLE_TAB_LIST: return UIA_TabControlTypeId;
    case LG_ROLE_TAB: return UIA_TabItemControlTypeId;
    case LG_ROLE_TABLE: return UIA_TableControlTypeId;
    case LG_ROLE_CELL: return UIA_DataItemControlTypeId;
    case LG_ROLE_COLUMN_HEADER: return UIA_HeaderItemControlTypeId;
    case LG_ROLE_TREE: return UIA_TreeControlTypeId;
    case LG_ROLE_TREE_ITEM: return UIA_TreeItemControlTypeId;
    case LG_ROLE_DOCUMENT: return UIA_DocumentControlTypeId;
    case LG_ROLE_SPIN_BUTTON: return UIA_SpinnerControlTypeId;
    case LG_ROLE_SPLITTER: return UIA_ThumbControlTypeId;
    default: return UIA_GroupControlTypeId;
    }
}

static void lg__uia_bool(VARIANT *out, int value) {
    V_VT(out) = VT_BOOL; V_BOOL(out) = value ? VARIANT_TRUE : VARIANT_FALSE;
}

static void lg__uia_int(VARIANT *out, int value) {
    V_VT(out) = VT_I4; V_I4(out) = value;
}

static void lg__uia_number(VARIANT *out, double value) {
    V_VT(out) = VT_R8; V_R8(out) = value;
}

static HRESULT lg__uia_string(VARIANT *out, const char *text) {
    BSTR value = lg__uia_wide(text);
    if (!value) return E_OUTOFMEMORY;
    V_VT(out) = VT_BSTR; V_BSTR(out) = value;
    return S_OK;
}

static HRESULT lg__uia_get_property(const lg__uia_tree *tree, int row, PROPERTYID id, VARIANT *out) {
    const lg_access_node *node = lg__uia_node(tree, row);
    int flags = node ? node->state : LG_ACCESS_FOCUSABLE;
    memset(out, 0, sizeof *out);
    /* Microsoft's C headers declare the IDs as const long. */
    if (id == UIA_ControlTypePropertyId)
        lg__uia_int(out, node ? lg__uia_control_type(node->role) : UIA_WindowControlTypeId);
    else if (id == UIA_FrameworkIdPropertyId) return lg__uia_string(out, "Loguia");
    else if (id == UIA_NamePropertyId && node) return lg__uia_string(out, node->name); /* the HWND supplies its own title */
    else if (id == UIA_HelpTextPropertyId && node) return lg__uia_string(out, node->description);
    else if (id == UIA_AcceleratorKeyPropertyId && node) return lg__uia_string(out, node->shortcut);
    else if (id == UIA_HasKeyboardFocusPropertyId) lg__uia_bool(out, tree->active && tree->focus == row);
    else if (id == UIA_IsKeyboardFocusablePropertyId) lg__uia_bool(out, flags & LG_ACCESS_FOCUSABLE);
    else if (id == UIA_IsEnabledPropertyId) lg__uia_bool(out, !(flags & LG_ACCESS_DISABLED));
    else if (id == UIA_IsOffscreenPropertyId)
        lg__uia_bool(out, (flags & LG_ACCESS_OFFSCREEN) || tree->offscreen);
    else if (id == UIA_IsPasswordPropertyId) lg__uia_bool(out, node && node->role == LG_ROLE_PASSWORD_FIELD);
    else if (id == UIA_IsControlElementPropertyId) lg__uia_bool(out, 1);
    else if (id == UIA_IsContentElementPropertyId) lg__uia_bool(out, !node || node->role != LG_ROLE_SEPARATOR);
    else if (id == UIA_IsRequiredForFormPropertyId) lg__uia_bool(out, flags & LG_ACCESS_REQUIRED);
    else if (id == UIA_IsDataValidForFormPropertyId) lg__uia_bool(out, !(flags & LG_ACCESS_INVALID));
    else if (node) {
        if (id == UIA_ValueValuePropertyId && (lg__uia_patterns(node) & (1U << LG__UIA_VALUE)))
            return lg__uia_string(out, node->text);
        else if (id == UIA_ValueIsReadOnlyPropertyId) lg__uia_bool(out, lg__uia_read_only(node));
        else if (id == UIA_RangeValueValuePropertyId) lg__uia_number(out, node->value);
        else if (id == UIA_RangeValueMinimumPropertyId) lg__uia_number(out, node->min);
        else if (id == UIA_RangeValueMaximumPropertyId) lg__uia_number(out, node->max);
        else if (id == UIA_ToggleToggleStatePropertyId)
            lg__uia_int(out, (flags & LG_ACCESS_CHECKED) ? ToggleState_On : ToggleState_Off);
        else if (id == UIA_ExpandCollapseExpandCollapseStatePropertyId)
            lg__uia_int(out, (flags & LG_ACCESS_EXPANDED) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed);
        else if (id == UIA_SelectionItemIsSelectedPropertyId) lg__uia_bool(out, lg__uia_selected(node));
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_property(lg__uia_interface *self, PROPERTYID id, VARIANT *out) {
    int row;
    HRESULT result = LG__UIA_UNAVAILABLE;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row >= 0) result = lg__uia_get_property(lg__uia_current, row, id, out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_host_provider(lg__uia_interface *self, IRawElementProviderSimple **out) {
    int row;
    HWND hwnd = NULL;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (!row) hwnd = lg__uia_current->hwnd;
    ReleaseSRWLockShared(&lg__uia_lock);
    if (hwnd) return lg__uia_host(hwnd, out);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_navigate(lg__uia_interface *self, enum NavigateDirection direction,
                                                    IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int row, target = -1;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row >= 0) {
        const lg__uia_row *entry = &tree->rows[row];
        switch (direction) {
        case NavigateDirection_Parent: target = entry->parent; break;
        case NavigateDirection_FirstChild: target = entry->first; break;
        case NavigateDirection_LastChild: target = entry->last; break;
        case NavigateDirection_NextSibling: target = entry->next; break;
        case NavigateDirection_PreviousSibling: target = entry->previous; break;
        }
        if (target >= 0) *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[target].provider, LG__UIA_FRAGMENT);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_runtime_id(lg__uia_interface *self, SAFEARRAY **out) {
    int row;
    LONG first = 0, second = 1, append = 3;    /* UiaAppendRuntimeId */
    LONG id = (LONG)self->owner->id;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    if (row < 0) return LG__UIA_UNAVAILABLE;
    if (!row) return S_OK;                    /* UI Automation already has an ID for this HWND */
    *out = lg__uia_array(VT_I4, 0, 2);
    if (!*out) return E_OUTOFMEMORY;
    if (FAILED(lg__uia_array_put(*out, &first, &append)) || FAILED(lg__uia_array_put(*out, &second, &id))) {
        lg__uia_array_free(*out);
        *out = NULL;
        return E_FAIL;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_bounds(lg__uia_interface *self, struct UiaRect *out) {
    const lg__uia_tree *tree;
    int row;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        const lg_access_node *node = lg__uia_node(tree, row);
        out->left = tree->origin.x + node->x * tree->scale_x;
        out->top = tree->origin.y + node->y * tree->scale_y;
        out->width = node->w * tree->scale_x;
        out->height = node->h * tree->scale_y;
    } else if (!row) {
        out->left = tree->window.left; out->top = tree->window.top;
        out->width = tree->window.right - tree->window.left;
        out->height = tree->window.bottom - tree->window.top;
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_embedded(lg__uia_interface *self, SAFEARRAY **out) {
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_fragment_root(lg__uia_interface *self, IRawElementProviderFragmentRoot **out) {
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row >= 0) *out = (IRawElementProviderFragmentRoot *)lg__uia_ref(lg__uia_current->rows[0].provider, LG__UIA_ROOT);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_from_point(lg__uia_interface *self, double x, double y, IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int i, row, hit = -1;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (!row && !tree->offscreen) {
        RECT rect = tree->window;
        if (x >= rect.left && y >= rect.top && x < rect.right && y < rect.bottom) {
            hit = 0;
            x = (x - tree->origin.x) / tree->scale_x;
            y = (y - tree->origin.y) / tree->scale_y;
            for (i = tree->count; i > 0; i--) {
                const lg_access_node *node = lg__uia_node(tree, i);
                const lg__uia_node_geometry *geometry = &tree->rows[i].geometry;
                lg__rect clip = geometry->clip;
                if (tree->rows[i].provider && !(node->state & LG_ACCESS_OFFSCREEN) &&
                    (!hit || geometry->layer > tree->rows[hit].geometry.layer) &&
                    x >= clip.x && y >= clip.y && x < clip.x + clip.w && y < clip.y + clip.h &&
                    x >= node->x && y >= node->y && x < node->x + node->w && y < node->y + node->h)
                    hit = i;
            }
        }
        if (hit >= 0) *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[hit].provider, LG__UIA_FRAGMENT);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_focus(lg__uia_interface *self, IRawElementProviderFragment **out) {
    const lg__uia_tree *tree;
    int row;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (!row && tree->active)
        *out = (IRawElementProviderFragment *)lg__uia_ref(tree->rows[tree->focus].provider, LG__UIA_FRAGMENT);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row < 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

/* Requires the exclusive lock. Ownership of text passes to the queue on success. */
static HRESULT lg__uia_enqueue(lg__uia_provider *provider, int action, float value, char *text, int start, int end) {
    int i;
    for (i = 0; i < lg__uia_pending; i++)
        if (lg__uia_requests[i].provider == provider && lg__uia_requests[i].action == action) break;
    if (i == (int)(sizeof lg__uia_requests / sizeof *lg__uia_requests)) return E_FAIL;
    if (!PostMessageW(lg__uia_current->hwnd, LG__UIA_WAKE, 0, 0)) return E_FAIL;
    if (i == lg__uia_pending) {
        lg__uia_ref(provider, LG__UIA_SIMPLE);
        lg__uia_pending++;
    } else if (lg__uia_requests[i].text) {
        HeapFree(GetProcessHeap(), 0, lg__uia_requests[i].text);
    }
    lg__uia_requests[i].provider = provider;
    lg__uia_requests[i].action = action;
    lg__uia_requests[i].value = value;
    lg__uia_requests[i].text = text;
    lg__uia_requests[i].start = start;
    lg__uia_requests[i].end = end;
    return S_OK;
}

static HRESULT lg__uia_action(lg__uia_interface *self, int iface, int action, double value, char *text) {
    const lg_access_node *node;
    int row;
    HRESULT result = LG__UIA_UNAVAILABLE;
    AcquireSRWLockExclusive(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    node = lg__uia_node(lg__uia_current, row);
    if (row >= 0) {
        if (node && (node->state & LG_ACCESS_DISABLED)) result = LG__UIA_DISABLED;
        else if (iface && !(lg__uia_patterns(node) & (1U << iface))) result = LG__UIA_INVALID_OPERATION;
        else if (action == LG_ACCESS_FOCUS && node && !(node->state & LG_ACCESS_FOCUSABLE)) result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_RANGE && (node->role == LG_ROLE_PROGRESS || (node->state & LG_ACCESS_READ_ONLY)))
            result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_RANGE && !(value >= node->min && value <= node->max)) result = E_INVALIDARG;
        else if (iface == LG__UIA_VALUE && lg__uia_read_only(node)) result = LG__UIA_INVALID_OPERATION;
        else if (iface == LG__UIA_SELECT_ITEM && lg__uia_selected(node)) result = S_OK;
        else {
            result = lg__uia_enqueue(self->owner, action, (float)value, text, 0, 0);
            if (SUCCEEDED(result)) text = NULL;
        }
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    if (text) HeapFree(GetProcessHeap(), 0, text);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_set_focus(lg__uia_interface *self) {
    return lg__uia_action(self, 0, LG_ACCESS_FOCUS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_invoke(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_INVOKE, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_toggle(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_TOGGLE, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_toggle_state(lg__uia_interface *self, enum ToggleState *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ToggleToggleStatePropertyId, &value);
    *out = V_VT(&value) == VT_I4 ? (enum ToggleState)V_I4(&value) : ToggleState_Off;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_set_number(lg__uia_interface *self, double value) {
    return lg__uia_action(self, LG__UIA_RANGE, LG_ACCESS_SET_VALUE, value, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_range_read_only(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = TRUE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) {
        const lg_access_node *node = lg__uia_node(lg__uia_current, row);
        *out = node->role == LG_ROLE_PROGRESS || (node->state & LG_ACCESS_READ_ONLY);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

#define LG__UIA_RANGE_GET(fn, field) \
    static HRESULT STDMETHODCALLTYPE fn(lg__uia_interface *self, double *out) { \
        int row; \
        *out = 0; \
        AcquireSRWLockShared(&lg__uia_lock); \
        row = lg__uia_find(lg__uia_current, self->owner); \
        if (row > 0) { \
            const lg_access_node *node = lg__uia_node(lg__uia_current, row); \
            *out = (field); \
        } \
        ReleaseSRWLockShared(&lg__uia_lock); \
        return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK; \
    }
LG__UIA_RANGE_GET(lg__uia_range_value, node->value)
LG__UIA_RANGE_GET(lg__uia_range_minimum, node->min)
LG__UIA_RANGE_GET(lg__uia_range_maximum, node->max)
LG__UIA_RANGE_GET(lg__uia_range_small_change, node->step)
LG__UIA_RANGE_GET(lg__uia_range_large_change, node->step > 0 ? lg__min(node->step * 10, node->max - node->min) : 0)
#undef LG__UIA_RANGE_GET

static HRESULT STDMETHODCALLTYPE lg__uia_set_text(lg__uia_interface *self, LPCWSTR value) {
    int length;
    char *utf8;
    if (!value) return E_INVALIDARG;
    length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, NULL, 0, NULL, NULL);
    if (!length) return E_INVALIDARG;
    utf8 = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)length);
    if (!utf8) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, utf8, length, NULL, NULL);
    return lg__uia_action(self, LG__UIA_VALUE, LG_ACCESS_SET_TEXT, 0, utf8);
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_value(lg__uia_interface *self, BSTR *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ValueValuePropertyId, &value);
    *out = V_VT(&value) == VT_BSTR ? V_BSTR(&value) : NULL;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_value_read_only(lg__uia_interface *self, BOOL *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ValueIsReadOnlyPropertyId, &value);
    *out = V_VT(&value) != VT_BOOL || V_BOOL(&value) == VARIANT_TRUE;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_expand(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_EXPAND, LG_ACCESS_SET_EXPANDED, 1, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_collapse(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_EXPAND, LG_ACCESS_SET_EXPANDED, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_expand_state(lg__uia_interface *self, enum ExpandCollapseState *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_ExpandCollapseExpandCollapseStatePropertyId, &value);
    *out = V_VT(&value) == VT_I4 ? (enum ExpandCollapseState)V_I4(&value) : ExpandCollapseState_LeafNode;
    return result;
}

static int lg__uia_selection_parent(const lg__uia_tree *tree, int row) {
    int parent;
    for (parent = tree->rows[row].parent; parent > 0; parent = tree->rows[parent].parent) {
        if (lg__uia_patterns(lg__uia_node(tree, parent)) & (1U << LG__UIA_SELECTION)) return parent;
    }
    return -1;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_selection(lg__uia_interface *self, SAFEARRAY **out) {
    const lg__uia_tree *tree;
    int row, child, count = 0;
    LONG index = 0;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        for (child = tree->rows[row].first; child > 0; child = tree->rows[child].next)
            count += lg__uia_selected(lg__uia_node(tree, child));
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)count);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (child = tree->rows[row].first; SUCCEEDED(result) && child > 0; child = tree->rows[child].next) {
            if (lg__uia_selected(lg__uia_node(tree, child))) {
                result = lg__uia_array_put(*out, &index, lg__uia_simple(tree->rows[child].provider));
                index++;
            }
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_multiple_selection(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = FALSE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_required_selection(lg__uia_interface *self, BOOL *out) {
    int row;
    *out = FALSE;
    AcquireSRWLockShared(&lg__uia_lock);
    row = lg__uia_find(lg__uia_current, self->owner);
    if (row > 0) *out = lg__uia_node(lg__uia_current, row)->role == LG_ROLE_TAB_LIST;
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_select(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_SELECT_ITEM, LG_ACCESS_PRESS, 0, NULL);
}

static HRESULT STDMETHODCALLTYPE lg__uia_is_selected(lg__uia_interface *self, BOOL *out) {
    VARIANT value;
    HRESULT result = lg__uia_property(self, UIA_SelectionItemIsSelectedPropertyId, &value);
    *out = V_VT(&value) == VT_BOOL && V_BOOL(&value) == VARIANT_TRUE;
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_remove_selection(lg__uia_interface *self) {
    BOOL selected;
    HRESULT result = lg__uia_is_selected(self, &selected);
    return SUCCEEDED(result) && selected ? LG__UIA_INVALID_OPERATION : result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_get_selection_parent(lg__uia_interface *self, IRawElementProviderSimple **out) {
    const lg__uia_tree *tree;
    int row, parent;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    tree = lg__uia_current;
    row = lg__uia_find(tree, self->owner);
    if (row > 0) {
        parent = lg__uia_selection_parent(tree, row);
        if (parent > 0) *out = (IRawElementProviderSimple *)lg__uia_ref(tree->rows[parent].provider, LG__UIA_SIMPLE);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return row <= 0 ? LG__UIA_UNAVAILABLE : S_OK;
}

static HRESULT STDMETHODCALLTYPE lg__uia_scroll_item(lg__uia_interface *self) {
    return lg__uia_action(self, LG__UIA_SCROLL_ITEM, LG_ACCESS_SHOW, 0, NULL);
}

#include "window/win32_access_text.c"

#define LG__UIA_METHOD(name, ...) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_interface *, __VA_ARGS__)
#define LG__UIA_NOARG(name) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_interface *)
#define LG__UIA_IUNKNOWN \
    LG__UIA_METHOD(query, REFIID, void **); \
    ULONG (STDMETHODCALLTYPE *add_ref)(lg__uia_interface *); \
    ULONG (STDMETHODCALLTYPE *release)(lg__uia_interface *)
#define LG__UIA_COM lg__uia_query, lg__uia_add_ref, lg__uia_release

/* Method order and signatures follow the UI Automation provider interfaces. */
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(options, enum ProviderOptions *);
    LG__UIA_METHOD(pattern, PATTERNID, IUnknown **);
    LG__UIA_METHOD(property, PROPERTYID, VARIANT *);
    LG__UIA_METHOD(host, IRawElementProviderSimple **);
} lg__uia_simple_vtbl = {
    LG__UIA_COM, lg__uia_options, lg__uia_pattern, lg__uia_property, lg__uia_host_provider
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(navigate, enum NavigateDirection, IRawElementProviderFragment **);
    LG__UIA_METHOD(runtime_id, SAFEARRAY **);
    LG__UIA_METHOD(bounds, struct UiaRect *);
    LG__UIA_METHOD(embedded, SAFEARRAY **);
    LG__UIA_NOARG(set_focus);
    LG__UIA_METHOD(root, IRawElementProviderFragmentRoot **);
} lg__uia_fragment_vtbl = {
    LG__UIA_COM, lg__uia_navigate, lg__uia_runtime_id, lg__uia_bounds, lg__uia_embedded,
    lg__uia_set_focus, lg__uia_fragment_root
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(from_point, double, double, IRawElementProviderFragment **);
    LG__UIA_METHOD(get_focus, IRawElementProviderFragment **);
} lg__uia_root_vtbl = {LG__UIA_COM, lg__uia_from_point, lg__uia_get_focus};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(invoke);
} lg__uia_invoke_vtbl = {LG__UIA_COM, lg__uia_invoke};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(toggle);
    LG__UIA_METHOD(state, enum ToggleState *);
} lg__uia_toggle_vtbl = {LG__UIA_COM, lg__uia_toggle, lg__uia_toggle_state};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(set, double);
    LG__UIA_METHOD(value, double *);
    LG__UIA_METHOD(read_only, BOOL *);
    LG__UIA_METHOD(maximum, double *);
    LG__UIA_METHOD(minimum, double *);
    LG__UIA_METHOD(large_change, double *);
    LG__UIA_METHOD(small_change, double *);
} lg__uia_range_vtbl = {
    LG__UIA_COM, lg__uia_set_number, lg__uia_range_value, lg__uia_range_read_only,
    lg__uia_range_maximum, lg__uia_range_minimum, lg__uia_range_large_change, lg__uia_range_small_change
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(set, LPCWSTR);
    LG__UIA_METHOD(value, BSTR *);
    LG__UIA_METHOD(read_only, BOOL *);
} lg__uia_value_vtbl = {LG__UIA_COM, lg__uia_set_text, lg__uia_get_value, lg__uia_value_read_only};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(expand);
    LG__UIA_NOARG(collapse);
    LG__UIA_METHOD(state, enum ExpandCollapseState *);
} lg__uia_expand_vtbl = {LG__UIA_COM, lg__uia_expand, lg__uia_collapse, lg__uia_expand_state};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(get_selection, SAFEARRAY **);
    LG__UIA_METHOD(multiple, BOOL *);
    LG__UIA_METHOD(required, BOOL *);
} lg__uia_selection_vtbl = {LG__UIA_COM, lg__uia_get_selection, lg__uia_multiple_selection, lg__uia_required_selection};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(select);
    LG__UIA_NOARG(add);
    LG__UIA_NOARG(remove);
    LG__UIA_METHOD(is_selected, BOOL *);
    LG__UIA_METHOD(parent, IRawElementProviderSimple **);
} lg__uia_select_item_vtbl = {
    LG__UIA_COM, lg__uia_select, lg__uia_select, lg__uia_remove_selection,
    lg__uia_is_selected, lg__uia_get_selection_parent
};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_NOARG(scroll_item);
} lg__uia_scroll_item_vtbl = {LG__UIA_COM, lg__uia_scroll_item};
static const struct {
    LG__UIA_IUNKNOWN;
    LG__UIA_METHOD(selection, SAFEARRAY **);
    LG__UIA_METHOD(visible, SAFEARRAY **);
    LG__UIA_METHOD(from_child, IRawElementProviderSimple *, ITextRangeProvider **);
    LG__UIA_METHOD(from_point, struct UiaPoint, ITextRangeProvider **);
    LG__UIA_METHOD(document, ITextRangeProvider **);
    LG__UIA_METHOD(selection_support, enum SupportedTextSelection *);
} lg__uia_text_vtbl = {
    LG__UIA_COM, lg__uia_text_selection, lg__uia_text_visible, lg__uia_text_from_child,
    lg__uia_text_from_point, lg__uia_text_document, lg__uia_text_selection_support
};
#undef LG__UIA_COM
#undef LG__UIA_IUNKNOWN
#undef LG__UIA_NOARG
#undef LG__UIA_METHOD
#undef LG__UIA_IID

static lg__uia_provider *lg__uia_new_provider(unsigned int id) {
    static const void *const tables[] = {
        &lg__uia_simple_vtbl, &lg__uia_fragment_vtbl, &lg__uia_root_vtbl, &lg__uia_invoke_vtbl,
        &lg__uia_toggle_vtbl, &lg__uia_range_vtbl, &lg__uia_value_vtbl, &lg__uia_expand_vtbl,
        &lg__uia_selection_vtbl, &lg__uia_select_item_vtbl, &lg__uia_scroll_item_vtbl, &lg__uia_text_vtbl
    };
    lg__uia_provider *provider = (lg__uia_provider *)HeapAlloc(GetProcessHeap(), 0, sizeof *provider);
    int i;
    if (!provider) return NULL;
    provider->refs = 1;
    provider->id = id;
    for (i = 0; i < LG__UIA_INTERFACE_COUNT; i++) {
        provider->iface[i].owner = provider;
        provider->iface[i].vtbl = (i == LG__UIA_ROOT && id) ? NULL : tables[i];
    }
    return provider;
}

static void lg__uia_free_tree(lg__uia_tree *tree) {
    int i;
    if (!tree) return;
    if (tree->rows) {
        for (i = 0; i <= tree->count; i++)
            if (tree->rows[i].provider) lg__uia_unref(tree->rows[i].provider);
    }
    LOGUIA_FREE(tree->rows);
    LOGUIA_FREE(tree->nodes);
    LOGUIA_FREE(tree->text);
    LOGUIA_FREE(tree->map);
    LOGUIA_FREE(tree->layout.lines);
    LOGUIA_FREE(tree->layout.positions);
    LOGUIA_FREE(tree->layout.spans);
    LOGUIA_FREE(tree);
}

static void lg__uia_geometry(lg__uia_tree *tree) {
    RECT rect;
    POINT origin = {0, 0};
    POINT corner = {lg__w.w, lg__w.h};
    HWND hwnd = tree->hwnd;
    tree->offscreen = IsIconic(hwnd) || !IsWindowVisible(hwnd);
    tree->scale_x = tree->scale_y = lg__w.scale;
    if (GetWindowRect(hwnd, &rect)) {
        POINT first = {rect.left, rect.top}, last = {rect.right, rect.bottom};
        if (lg__uia_physical && lg__uia_physical(hwnd, &first) && lg__uia_physical(hwnd, &last))
            SetRect(&rect, first.x, first.y, last.x, last.y);
        tree->window = rect;
    }
    if (ClientToScreen(hwnd, &origin)) {
        POINT first = origin;
        tree->origin = origin;
        if (lg__w.w > 0 && lg__w.h > 0 && ClientToScreen(hwnd, &corner) && lg__uia_physical &&
            lg__uia_physical(hwnd, &first) && lg__uia_physical(hwnd, &corner) && corner.x > first.x && corner.y > first.y) {
            tree->origin = first;
            tree->scale_x *= (double)(corner.x - first.x) / lg__w.w;
            tree->scale_y *= (double)(corner.y - first.y) / lg__w.h;
        }
    }
}

static void lg__uia_record_node(int index, int layer, lg__rect clip) {
    if (!lg__uia_started || lg__current != lg__native_context || index != lg__uia_position_count) return;
    if (!lg__ax_grow((void **)&lg__uia_node_positions, &lg__uia_position_capacity, index + 1,
                     (int)sizeof *lg__uia_node_positions)) return;
    lg__uia_node_positions[index].layer = layer;
    lg__uia_node_positions[index].clip = clip;
    lg__uia_position_count++;
}

static void lg__uia_attach_text(lg__uia_tree *tree) {
    int i, next;
    tree->layout = lg__uia_edit_layout;
    memset(&lg__uia_edit_layout, 0, sizeof lg__uia_edit_layout);
    for (i = 0; i < tree->layout.count; i = next) {
        unsigned int id = tree->layout.lines[i].id;
        int row = lg__uia_row_for_id(tree, id);
        for (next = i + 1; next < tree->layout.count && tree->layout.lines[next].id == id &&
             tree->layout.lines[next].start != 0; next++) {}
        if (row > 0 && tree->rows[row].provider && !tree->rows[row].text_count) {
            tree->rows[row].text_first = i;
            tree->rows[row].text_count = next - i;
        }
    }
}

static lg__uia_tree *lg__uia_make_tree(HWND hwnd, const lg__uia_tree *old) {
    lg__uia_tree *tree = (lg__uia_tree *)LOGUIA_MALLOC(sizeof *tree);
    int i, count = old ? lg__c.nax : 0;
    if (!tree) return NULL;
    memset(tree, 0, sizeof *tree);
    tree->hwnd = hwnd;
    lg__uia_geometry(tree);
    tree->count = count;
    tree->active = GetFocus() == hwnd;
    tree->rows = (lg__uia_row *)LOGUIA_MALLOC(((size_t)count + 1) * sizeof *tree->rows);
    if (!tree->rows) goto fail;
    memset(tree->rows, 0, ((size_t)count + 1) * sizeof *tree->rows);
    if (count) {
        tree->nodes = (lg_access_node *)LOGUIA_MALLOC((size_t)count * sizeof *tree->nodes);
        tree->text = (char *)LOGUIA_MALLOC((size_t)lg__c.ntxt);
        if (!tree->nodes || !tree->text) goto fail;
        memcpy(tree->nodes, lg__c.ax, (size_t)count * sizeof *tree->nodes);
        memcpy(tree->text, lg__c.ax_txt, (size_t)lg__c.ntxt);
        lg__ax_index(tree->nodes, count, &tree->map, &tree->map_cap);
        if (!tree->map_cap) goto fail;
    }
    for (i = 0; i <= count; i++) {
        lg__uia_row *row = &tree->rows[i];
        lg_access_node *node = i ? &tree->nodes[i - 1] : NULL;
        unsigned int id = node ? node->id : 0;
        int previous = lg__uia_row_for_id(old, id);
        row->first = row->last = row->next = row->previous = -1;
        row->parent = node ? node->parent + 1 : -1;
        if (node) {
            const int *offset = &lg__c.ax_soff[(i - 1) * 4];
            node->name = tree->text + offset[0];
            node->description = tree->text + offset[1];
            node->text = tree->text + offset[2];
            node->shortcut = tree->text + offset[3];
            if (i <= lg__uia_position_count) row->geometry = lg__uia_node_positions[i - 1];
            else row->geometry.clip = lg__r(0, 0, lg__c.w, lg__c.h);
            if ((node->state & LG_ACCESS_HIDDEN) || !tree->rows[row->parent].provider ||
                lg__uia_row_for_id(tree, id) != i) continue;
        }
        row->provider = previous >= 0 ? old->rows[previous].provider : NULL;
        if (row->provider) lg__uia_ref(row->provider, LG__UIA_SIMPLE);
        else row->provider = lg__uia_new_provider(id);
        if (!row->provider) goto fail;
        if (row->parent >= 0) {
            lg__uia_row *parent = &tree->rows[row->parent];
            row->previous = parent->last;
            if (parent->last >= 0) tree->rows[parent->last].next = i;
            else parent->first = i;
            parent->last = i;
        }
        if (node && lg__c.ax_focus == i - 1) tree->focus = i;
    }
    if (old) lg__uia_attach_text(tree);
    return tree;
fail:
    lg__uia_free_tree(tree);
    return NULL;
}

static int lg__uia_children_changed(const lg__uia_tree *tree, int row, const lg__uia_tree *old, int previous) {
    int child = tree->rows[row].first, old_child = old->rows[previous].first;
    while (child >= 0 && old_child >= 0) {
        if (tree->rows[child].provider != old->rows[old_child].provider) return 1;
        child = tree->rows[child].next;
        old_child = old->rows[old_child].next;
    }
    return child != old_child;
}

static int lg__uia_same_property(const VARIANT *a, const VARIANT *b) {
    if (V_VT(a) != V_VT(b)) return 0;
    switch (V_VT(a)) {
    case VT_BSTR: return !wcscmp(V_BSTR(a), V_BSTR(b));
    case VT_BOOL: return V_BOOL(a) == V_BOOL(b);
    case VT_I4: return V_I4(a) == V_I4(b);
    case VT_R8: return V_R8(a) == V_R8(b);
    default: return 1;
    }
}

static void lg__uia_emit_property(const lg__uia_tree *tree, int row, const lg__uia_tree *old, int previous, PROPERTYID id) {
    VARIANT a, b;
    HRESULT before = lg__uia_get_property(old, previous, id, &a);
    HRESULT after = lg__uia_get_property(tree, row, id, &b);
    if (SUCCEEDED(before) && SUCCEEDED(after) && !lg__uia_same_property(&a, &b))
        lg__uia_property_event(lg__uia_simple(tree->rows[row].provider), id, a, b);
    if (V_VT(&a) == VT_BSTR) lg__uia_free_string(V_BSTR(&a));
    if (V_VT(&b) == VT_BSTR) lg__uia_free_string(V_BSTR(&b));
}

static void lg__uia_events(const lg__uia_tree *tree, const lg__uia_tree *old) {
    const struct { int changes; PROPERTYID id; } properties[] = {
        {LG_ACCESS_NAME_CHANGED, UIA_NamePropertyId},
        {LG_ACCESS_DESCRIPTION_CHANGED, UIA_HelpTextPropertyId},
        {LG_ACCESS_TEXT_CHANGED, UIA_ValueValuePropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueValuePropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueMinimumPropertyId},
        {LG_ACCESS_VALUE_CHANGED, UIA_RangeValueMaximumPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_IsEnabledPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_IsOffscreenPropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_ToggleToggleStatePropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_ExpandCollapseExpandCollapseStatePropertyId},
        {LG_ACCESS_STATE_CHANGED, UIA_SelectionItemIsSelectedPropertyId}
    };
    int i, urgent;
    const char *announcement;
    IRawElementProviderSimple *root = lg__uia_simple(tree->rows[0].provider);
    if (!lg__uia_listening || !lg__uia_listening()) return;
    for (i = 0; i <= tree->count; i++) {
        const lg_access_node *node = lg__uia_node(tree, i);
        lg__uia_provider *provider = tree->rows[i].provider;
        int previous, j;
        if (!provider) continue;
        previous = lg__uia_find(old, provider);
        if (previous < 0) continue;
        if (lg__uia_structure_event && lg__uia_children_changed(tree, i, old, previous))
            lg__uia_structure_event(lg__uia_simple(provider), StructureChangeType_ChildrenInvalidated, NULL, 0);
        if (!node) continue;
        if (lg__uia_property_event) {
            for (j = 0; j < (int)(sizeof properties / sizeof *properties); j++)
                if (properties[j].changes & node->changes)
                    lg__uia_emit_property(tree, i, old, previous, properties[j].id);
        }
        if (lg__uia_event && (node->state & LG_ACCESS_SELECTABLE || node->role == LG_ROLE_RADIO) &&
            lg__uia_selected(node) && !lg__uia_selected(lg__uia_node(old, previous)))
            lg__uia_event(lg__uia_simple(provider), UIA_SelectionItem_ElementSelectedEventId);
        if (lg__uia_event && (lg__uia_patterns(node) & (1U << LG__UIA_TEXT))) {
            if (node->changes & LG_ACCESS_TEXT_CHANGED)
                lg__uia_event(lg__uia_simple(provider), UIA_Text_TextChangedEventId);
            if (node->changes & LG_ACCESS_CARET_MOVED)
                lg__uia_event(lg__uia_simple(provider), UIA_Text_TextSelectionChangedEventId);
        }
    }
    if (lg__uia_event && tree->active &&
        (!old->active || tree->rows[tree->focus].provider != old->rows[old->focus].provider))
        lg__uia_event(lg__uia_simple(tree->rows[tree->focus].provider), UIA_AutomationFocusChangedEventId);
    announcement = lg_access_announcement(&urgent);
    if (announcement && lg__uia_notification) {
        BSTR message = lg__uia_wide(announcement);
        BSTR activity = lg__uia_alloc_string(L"Loguia", 6);
        if (message && activity) lg__uia_notification(root, NotificationKind_Other,
            urgent ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_All, message, activity);
        lg__uia_free_string(message);
        lg__uia_free_string(activity);
    }
}

static void lg__uia_drop_request(lg__uia_request *request) {
    if (request->text) HeapFree(GetProcessHeap(), 0, request->text);
    lg__uia_unref(request->provider);
}

static void lg__uia_start(HWND hwnd) {
    lg__uia_tree *tree;
    if (!lg__uia_allowed || lg__uia_started || !lg__uia_load()) return;
    tree = lg__uia_make_tree(hwnd, NULL);
    if (!tree) return;
    AcquireSRWLockExclusive(&lg__uia_lock);
    lg__uia_current = tree;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_started = 1;
}

static LRESULT lg__uia_get_object(HWND hwnd, WPARAM wparam, LPARAM lparam) {
    lg__uia_start(hwnd);
    if (!lg__uia_started) return 0;
    return lg__uia_return(hwnd, wparam, lparam, lg__uia_simple(lg__uia_current->rows[0].provider));
}

static void lg__uia_open(HWND hwnd) {
    wchar_t setting[2];
    DWORD length = GetEnvironmentVariableW(L"LOGUIA_ACCESSIBILITY", setting, 2);
    lg__uia_allowed = length != 1 || setting[0] != L'0';
    if (length == 1 && setting[0] == L'1') lg__uia_start(hwnd);
}

static void lg__uia_prepare(void) {
    lg__uia_request pending[sizeof lg__uia_requests / sizeof *lg__uia_requests];
    int i, count;
    HWND hwnd;
    if (!lg__uia_started) return;
    if (!lg_access_enabled()) lg_access_enable(1);
    lg__uia_edit_layout.count = lg__uia_edit_layout.used = lg__uia_edit_layout.span_used = 0;
    lg__uia_position_count = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    count = lg__uia_pending;
    hwnd = lg__uia_current->hwnd;
    memcpy(pending, lg__uia_requests, (size_t)count * sizeof *pending);
    lg__uia_pending = 0;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    for (i = 0; i < count; i++) {
        lg__uia_request *request = &pending[i];
        if (lg__uia_find(lg__uia_current, request->provider) >= 0) {
            if (request->action == LG_ACCESS_FOCUS && GetFocus() != hwnd) SetFocus(hwnd);
            if (request->action == LG__AX_SELECT_TEXT) {
                if (GetFocus() != hwnd) SetFocus(hwnd);
                lg_access_select_text(request->provider->id, request->start, request->end);
            } else if (request->action == LG__AX_SCROLL_TEXT) {
                lg__ax_request *scroll = lg__ax_queue(request->provider->id, LG__AX_SCROLL_TEXT);
                if (scroll) {
                    scroll->start = request->start;
                    scroll->end = request->end;
                    scroll->value = request->value;
                }
            } else if (request->provider->id) {
                lg_access_do(request->provider->id, request->action, request->value, request->text);
            }
        }
        lg__uia_drop_request(request);
    }
}

static void lg__uia_frame(void) {
    lg__uia_tree *old = lg__uia_current, *tree;
    if (!old) return;
    tree = lg__uia_make_tree(old->hwnd, old);
    if (!tree) return;
    AcquireSRWLockExclusive(&lg__uia_lock);
    lg__uia_current = tree;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_events(tree, old);
    lg__uia_edit_layout = old->layout;
    memset(&old->layout, 0, sizeof old->layout);
    lg__uia_free_tree(old);
}

static void lg__uia_close(void) {
    lg__uia_tree *old;
    int i;
    AcquireSRWLockExclusive(&lg__uia_lock);
    old = lg__uia_current;
    lg__uia_current = NULL;
    for (i = 0; i < lg__uia_pending; i++) lg__uia_drop_request(&lg__uia_requests[i]);
    lg__uia_pending = 0;
    ReleaseSRWLockExclusive(&lg__uia_lock);
    lg__uia_started = 0;
    lg__uia_allowed = 0;
    if (old && lg__uia_disconnect) lg__uia_disconnect(lg__uia_simple(old->rows[0].provider));
    lg__uia_free_tree(old);
    LOGUIA_FREE(lg__uia_edit_layout.lines);
    LOGUIA_FREE(lg__uia_edit_layout.positions);
    LOGUIA_FREE(lg__uia_edit_layout.spans);
    memset(&lg__uia_edit_layout, 0, sizeof lg__uia_edit_layout);
    LOGUIA_FREE(lg__uia_node_positions);
    lg__uia_node_positions = NULL;
    lg__uia_position_count = lg__uia_position_capacity = 0;
}
