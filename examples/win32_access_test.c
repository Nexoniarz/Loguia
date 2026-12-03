/* Exercise the provider directly and through a UI Automation client on another thread. */
#define COBJMACROS
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_WINDOW
#include "../loguia.h"

static LONG failures;
static int show_button = 1, clicks, checked, expanded;
static float slider;
static char name[64], password[32] = "private";
static char notes[128] = "One\nTwo\nThree";
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); InterlockedIncrement(&failures); } } while (0)

static void frame(void) {
    if (!lg_window_begin_frame()) return;
    if (lg_begin("Controls", 0, 0, 450, 320, LG_WINDOW_NO_TITLE | LG_WINDOW_FILL)) {
        if (show_button && lg_button("Action")) clicks++;
        lg_checkbox("Enabled", &checked);
        lg_slider("Level", &slider, 0, 10);
        lg_input_text("Name", name, sizeof name);
        lg_input_password("Password", NULL, password, sizeof password);
        lg_input_text_multiline("Notes", notes, sizeof notes, 200, 80, 0);
        expanded = lg_header("Details", 0);
        if (expanded) lg_text("More information");
    }
    lg_end();
    lg_window_end_frame(0x171C20FF);
}

static IRawElementProviderSimple *child(IRawElementProviderFragment *parent, const wchar_t *label) {
    IRawElementProviderFragment *fragment = NULL, *next;
    HRESULT result = IRawElementProviderFragment_Navigate(parent, NavigateDirection_FirstChild, &fragment);
    if (FAILED(result)) return NULL;
    while (fragment) {
        IRawElementProviderSimple *simple = NULL;
        if (SUCCEEDED(IRawElementProviderFragment_QueryInterface(fragment, &lg__uia_iids[LG__UIA_SIMPLE], (void **)&simple))) {
            VARIANT value;
            result = IRawElementProviderSimple_GetPropertyValue(simple, UIA_NamePropertyId, &value);
            if (SUCCEEDED(result) && V_VT(&value) == VT_BSTR) {
                int match = !wcscmp(label, V_BSTR(&value));
                lg__uia_free_string(V_BSTR(&value));
                if (match) { IRawElementProviderFragment_Release(fragment); return simple; }
            }
            IRawElementProviderSimple_Release(simple);
        }
        next = NULL;
        IRawElementProviderFragment_Navigate(fragment, NavigateDirection_NextSibling, &next);
        IRawElementProviderFragment_Release(fragment);
        fragment = next;
    }
    return NULL;
}

static IUnknown *pattern(IRawElementProviderSimple *element, PATTERNID id) {
    IUnknown *value = NULL;
    CHECK(element && SUCCEEDED(IRawElementProviderSimple_GetPatternProvider(element, id, &value)));
    return value;
}

static void check_text(ITextRangeProvider *range, const wchar_t *expected) {
    BSTR text = NULL;
    CHECK(range && SUCCEEDED(ITextRangeProvider_GetText(range, -1, &text)) && text && !wcscmp(text, expected));
    if (text) lg__uia_free_string(text);
}

static void test_text(IRawElementProviderSimple *field, IRawElementProviderSimple *editor) {
    ITextProvider *text = (ITextProvider *)pattern(field, UIA_TextPatternId);
    ITextProvider *multiline = (ITextProvider *)pattern(editor, UIA_TextPatternId);
    ITextRangeProvider *document = NULL, *word = NULL, *line = NULL, *point = NULL;
    SAFEARRAY *rects = NULL, *selection = NULL;
    BSTR search = lg__uia_alloc_string(L"CAF\xC9", 4);
    int moved;
    CHECK(text && multiline && search);
    if (!text || !multiline || !search) goto done;
    CHECK(SUCCEEDED(ITextProvider_get_DocumentRange(text, &document)) && document);
    if (!document) goto done;
    check_text(document, L"Caf\xE9 \xD83C\xDF0D");
    CHECK(SUCCEEDED(ITextRangeProvider_FindText(document, search, FALSE, TRUE, &word)) && word);
    if (!word) goto done;
    check_text(word, L"Caf\xE9");
    CHECK(SUCCEEDED(ITextRangeProvider_GetBoundingRectangles(word, &rects)) && rects &&
          rects->rgsabound[0].cElements == 4);
    if (rects && rects->rgsabound[0].cElements == 4) {
        double *bounds = (double *)rects->pvData;
        struct UiaPoint where = {bounds[0] + 1, bounds[1] + bounds[3] / 2};
        CHECK(SUCCEEDED(ITextProvider_RangeFromPoint(text, where, &point)) && point);
        if (point) {
            CHECK(SUCCEEDED(ITextRangeProvider_ExpandToEnclosingUnit(point, TextUnit_Word)));
            check_text(point, L"Caf\xE9 ");
        }
    }
    CHECK(SUCCEEDED(ITextRangeProvider_Select(word)));
    frame();
    CHECK(SUCCEEDED(ITextProvider_GetSelection(text, &selection)) && selection && selection->rgsabound[0].cElements == 1);
    if (selection && selection->rgsabound[0].cElements == 1)
        check_text(*(ITextRangeProvider **)selection->pvData, L"Caf\xE9");
    CHECK(SUCCEEDED(ITextRangeProvider_Move(word, TextUnit_Word, 1, &moved)) && moved == 1);
    check_text(word, L"\xD83C\xDF0D");
    CHECK(SUCCEEDED(ITextProvider_get_DocumentRange(multiline, &line)) && line);
    if (line) {
        CHECK(SUCCEEDED(ITextRangeProvider_ExpandToEnclosingUnit(line, TextUnit_Line)));
        check_text(line, L"One\n");
        CHECK(SUCCEEDED(ITextRangeProvider_Move(line, TextUnit_Line, 1, &moved)) && moved == 1);
        check_text(line, L"Two\n");
    }
done:
    if (selection) lg__uia_array_free(selection);
    if (rects) lg__uia_array_free(rects);
    if (search) lg__uia_free_string(search);
    if (point) ITextRangeProvider_Release(point);
    if (line) ITextRangeProvider_Release(line);
    if (word) ITextRangeProvider_Release(word);
    if (document) ITextRangeProvider_Release(document);
    if (text) ITextProvider_Release(text);
    if (multiline) ITextProvider_Release(multiline);
}

static void test_provider(void) {
    IRawElementProviderSimple *root = lg__uia_simple(lg__uia_current->rows[0].provider);
    IRawElementProviderSimple *window = NULL, *button = NULL, *check = NULL, *level = NULL, *field = NULL, *secret = NULL, *header = NULL;
    IRawElementProviderSimple *editor = NULL;
    IRawElementProviderFragment *root_fragment = NULL, *group = NULL, *button_fragment = NULL, *field_fragment = NULL, *found = NULL;
    IRawElementProviderFragmentRoot *hit_test = NULL;
    IUnknown *invoke = NULL, *toggle = NULL, *range = NULL, *value = NULL, *expand = NULL, *missing;
    SAFEARRAY *id = NULL;
    struct UiaRect bounds;
    VARIANT prop;
    CHECK(SUCCEEDED(IRawElementProviderSimple_QueryInterface(root, &lg__uia_iids[LG__UIA_FRAGMENT], (void **)&root_fragment)));
    if (!root_fragment) goto done;
    window = child(root_fragment, L"Controls");
    CHECK(window && SUCCEEDED(IRawElementProviderSimple_QueryInterface(window, &lg__uia_iids[LG__UIA_FRAGMENT], (void **)&group)));
    if (!group) goto done;
    button = child(group, L"Action");
    check = child(group, L"Enabled");
    level = child(group, L"Level");
    field = child(group, L"Name");
    secret = child(group, L"Password");
    header = child(group, L"Details");
    editor = child(group, L"Notes");
    CHECK(button && check && level && field && secret && header && editor);
    if (!button || !check || !level || !field || !secret || !header || !editor) goto done;
    CHECK(SUCCEEDED(IRawElementProviderSimple_QueryInterface(button, &lg__uia_iids[LG__UIA_FRAGMENT], (void **)&button_fragment)));
    CHECK(SUCCEEDED(IRawElementProviderSimple_QueryInterface(field, &lg__uia_iids[LG__UIA_FRAGMENT], (void **)&field_fragment)));
    CHECK(SUCCEEDED(IRawElementProviderSimple_QueryInterface(root, &lg__uia_iids[LG__UIA_ROOT], (void **)&hit_test)));
    if (!button_fragment || !field_fragment || !hit_test) goto done;
    CHECK(SUCCEEDED(IRawElementProviderFragment_GetRuntimeId(button_fragment, &id)) && id);
    if (id) lg__uia_array_free(id);
    CHECK(SUCCEEDED(IRawElementProviderFragment_get_BoundingRectangle(button_fragment, &bounds)));
    CHECK(bounds.width > 0 && bounds.height > 0);
    CHECK(SUCCEEDED(IRawElementProviderFragmentRoot_ElementProviderFromPoint(hit_test,
        bounds.left + bounds.width / 2, bounds.top + bounds.height / 2, &found)) && found == button_fragment);
    if (found) IRawElementProviderFragment_Release(found);

    CHECK(SUCCEEDED(IRawElementProviderSimple_GetPropertyValue(secret, UIA_IsPasswordPropertyId, &prop)) &&
        V_VT(&prop) == VT_BOOL && V_BOOL(&prop) == VARIANT_TRUE);
    missing = pattern(secret, UIA_ValuePatternId);
    CHECK(!missing);
    if (missing) IUnknown_Release(missing);
    missing = pattern(secret, UIA_TextPatternId);
    CHECK(!missing);
    if (missing) IUnknown_Release(missing);
    CHECK(SUCCEEDED(IRawElementProviderSimple_GetPropertyValue(check, UIA_ControlTypePropertyId, &prop)) &&
        V_VT(&prop) == VT_I4 && V_I4(&prop) == UIA_CheckBoxControlTypeId);

    invoke = pattern(button, UIA_InvokePatternId);
    toggle = pattern(check, UIA_TogglePatternId);
    range = pattern(level, UIA_RangeValuePatternId);
    value = pattern(field, UIA_ValuePatternId);
    expand = pattern(header, UIA_ExpandCollapsePatternId);
    CHECK(invoke && toggle && range && value && expand);
    if (!invoke || !toggle || !range || !value || !expand) goto done;
    CHECK(SUCCEEDED(IInvokeProvider_Invoke((IInvokeProvider *)invoke)));
    CHECK(SUCCEEDED(IToggleProvider_Toggle((IToggleProvider *)toggle)));
    CHECK(IRangeValueProvider_SetValue((IRangeValueProvider *)range, 11) == E_INVALIDARG);
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue((IRangeValueProvider *)range, 4.5)));
    CHECK(SUCCEEDED(IValueProvider_SetValue((IValueProvider *)value, L"Caf\xE9 \xD83C\xDF0D")));
    CHECK(SUCCEEDED(IRawElementProviderFragment_SetFocus(field_fragment)));
    CHECK(SUCCEEDED(IExpandCollapseProvider_Expand((IExpandCollapseProvider *)expand)));
    frame();
    CHECK(clicks == 1 && checked && slider == 4.5f && expanded);
    CHECK(!strcmp(name, "Caf\xC3\xA9 \xF0\x9F\x8C\x8D"));
    CHECK(lg_access_focus() >= 0 && !strcmp(lg_access_nodes(NULL)[lg_access_focus()].name, "Name"));
    test_text(field, editor);
    CHECK(SUCCEEDED(IExpandCollapseProvider_Expand((IExpandCollapseProvider *)expand)));
    frame();
    CHECK(expanded);
    CHECK(SUCCEEDED(IExpandCollapseProvider_Collapse((IExpandCollapseProvider *)expand)));
    frame();
    CHECK(!expanded);
    {
        IRawElementProviderSimple *same = child(group, L"Action");
        CHECK(same == button);
        if (same) IRawElementProviderSimple_Release(same);
    }
    show_button = 0;
    frame();
    CHECK(IInvokeProvider_Invoke((IInvokeProvider *)invoke) == LG__UIA_UNAVAILABLE);
    show_button = 1;
    frame();
    {
        IRawElementProviderSimple *replacement = child(group, L"Action");
        CHECK(replacement && replacement != button);
        if (replacement) IRawElementProviderSimple_Release(replacement);
    }

done:
    if (invoke) IUnknown_Release(invoke);
    if (toggle) IUnknown_Release(toggle);
    if (range) IUnknown_Release(range);
    if (value) IUnknown_Release(value);
    if (expand) IUnknown_Release(expand);
    if (hit_test) IRawElementProviderFragmentRoot_Release(hit_test);
    if (button_fragment) IRawElementProviderFragment_Release(button_fragment);
    if (field_fragment) IRawElementProviderFragment_Release(field_fragment);
    if (button) IRawElementProviderSimple_Release(button);
    if (check) IRawElementProviderSimple_Release(check);
    if (level) IRawElementProviderSimple_Release(level);
    if (field) IRawElementProviderSimple_Release(field);
    if (secret) IRawElementProviderSimple_Release(secret);
    if (editor) IRawElementProviderSimple_Release(editor);
    if (header) IRawElementProviderSimple_Release(header);
    if (window) IRawElementProviderSimple_Release(window);
    if (group) IRawElementProviderFragment_Release(group);
    if (root_fragment) IRawElementProviderFragment_Release(root_fragment);
}

static IUIAutomationElement *client_child(IUIAutomation *client, IUIAutomationElement *window, const wchar_t *name) {
    IUIAutomationElement *child = NULL;
    IUIAutomationCondition *condition = NULL;
    VARIANT label;
    HRESULT result;
    memset(&label, 0, sizeof label);
    V_VT(&label) = VT_BSTR;
    V_BSTR(&label) = lg__uia_alloc_string(name, (UINT)wcslen(name));
    result = IUIAutomation_CreatePropertyCondition(client, UIA_NamePropertyId, label, &condition);
    lg__uia_free_string(V_BSTR(&label));
    CHECK(SUCCEEDED(result) && condition);
    if (condition) {
        result = IUIAutomationElement_FindFirst(window, TreeScope_Descendants, condition, &child);
        CHECK(SUCCEEDED(result) && child);
        IUIAutomationCondition_Release(condition);
    }
    return child;
}

static DWORD WINAPI test_client(LPVOID hwnd) {
    static const GUID clsid = {0xff48dba4, 0x60ef, 0x4201, {0xaa,0x87,0x54,0x10,0x3e,0xef,0x59,0x4e}};
    static const GUID iid = {0x30cbe57d, 0xd9d0, 0x452a, {0xab,0x13,0x7a,0xc5,0xac,0x48,0x25,0xee}};
    IUIAutomation *client = NULL;
    IUIAutomationElement *window = NULL, *button = NULL, *field = NULL;
    IUnknown *invoke = NULL;
    HRESULT initialized = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    HRESULT result;
    CHECK(SUCCEEDED(initialized));
    if (FAILED(initialized)) return 0;
    result = CoCreateInstance(&clsid, NULL, CLSCTX_INPROC_SERVER, &iid, (void **)&client);
    CHECK(SUCCEEDED(result) && client);
    if (!client) goto done;
    result = IUIAutomation_ElementFromHandle(client, (HWND)hwnd, &window);
    CHECK(SUCCEEDED(result) && window);
    if (!window) goto done;
    field = client_child(client, window, L"Name");
    if (field) {
        IUnknown *pattern = NULL;
        IUIAutomationTextRange *document = NULL;
        BSTR text = NULL;
        CHECK(SUCCEEDED(IUIAutomationElement_GetCurrentPattern(field, UIA_TextPatternId, &pattern)) && pattern);
        if (pattern) {
            CHECK(SUCCEEDED(IUIAutomationTextPattern_get_DocumentRange((IUIAutomationTextPattern *)pattern, &document)) && document);
            if (document) {
                CHECK(SUCCEEDED(IUIAutomationTextRange_GetText(document, -1, &text)) &&
                    text && !wcscmp(text, L"Caf\xE9 \xD83C\xDF0D"));
                if (text) lg__uia_free_string(text);
                IUIAutomationTextRange_Release(document);
            }
            IUnknown_Release(pattern);
        }
    }
    button = client_child(client, window, L"Action");
    if (!button) goto done;
    result = IUIAutomationElement_GetCurrentPattern(button, UIA_InvokePatternId, &invoke);
    CHECK(SUCCEEDED(result) && invoke);
    if (invoke) CHECK(SUCCEEDED(IUIAutomationInvokePattern_Invoke((IUIAutomationInvokePattern *)invoke)));
done:
    if (invoke) IUnknown_Release(invoke);
    if (button) IUIAutomationElement_Release(button);
    if (field) IUIAutomationElement_Release(field);
    if (window) IUIAutomationElement_Release(window);
    if (client) IUIAutomation_Release(client);
    CoUninitialize();
    return 0;
}

int main(int argc, char **argv) {
    int standalone = argc == 2 && !strcmp(argv[1], "--provider-only");
    HWND hwnd;
    SetEnvironmentVariableW(L"LOGUIA_ACCESSIBILITY", L"1");
    if (!lg_window_open("Loguia UI Automation test", 450, 320)) return 1;
    hwnd = lg__w32.hwnd;
    frame();
    CHECK(lg__uia_current && lg_access_enabled());
    if (lg__uia_current) test_provider();
    if (!standalone && lg__uia_current) {
        HANDLE worker = CreateThread(NULL, 0, test_client, hwnd, 0, NULL);
        DWORD start = GetTickCount(), status = WAIT_TIMEOUT;
        CHECK(worker);
        if (worker) {
            do {
                frame();
                status = WaitForSingleObject(worker, 0);
            } while (status == WAIT_TIMEOUT && GetTickCount() - start < 15000);
            CHECK(status == WAIT_OBJECT_0);
            CloseHandle(worker);
            if (status != WAIT_OBJECT_0) return 1;
            frame();
            CHECK(clicks == 2);
        }
    }
    lg_window_close();
    CHECK(!lg__uia_current);
    SetEnvironmentVariableW(L"LOGUIA_ACCESSIBILITY", L"0");
    if (!lg_window_open("Loguia UI Automation disabled", 450, 320)) return 1;
    SendMessageW(lg__w32.hwnd, WM_GETOBJECT, 0, LG__UIA_ROOT_ID);
    frame();
    CHECK(!lg__uia_current && !lg_access_enabled());
    lg_window_close();
    SetEnvironmentVariableW(L"LOGUIA_ACCESSIBILITY", NULL);
    if (!lg_window_open("Loguia UI Automation on request", 450, 320)) return 1;
    frame();
    SendMessageW(lg__w32.hwnd, WM_GETOBJECT, 0, LG__UIA_ROOT_ID);
    frame();
    CHECK(lg__uia_current && lg_access_enabled());
    lg_window_close();
    if (failures) return 1;
    puts("Windows accessibility checks passed");
    return 0;
}
