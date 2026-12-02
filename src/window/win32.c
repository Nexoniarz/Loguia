/* ---------------------------------------------------------------- Win32 */
#include <windows.h>
#include <imm.h>

/* the input method functions come from imm32.dll, loaded when the window opens: nothing more to link */
typedef HIMC (WINAPI *lg__imm_get)(HWND);
typedef BOOL (WINAPI *lg__imm_release)(HWND, HIMC);
typedef BOOL (WINAPI *lg__imm_comp)(HIMC, LPCOMPOSITIONFORM);
typedef BOOL (WINAPI *lg__imm_cand)(HIMC, LPCANDIDATEFORM);

static struct {
    HWND hwnd; DWORD last; unsigned int high;
    HMODULE imm; lg__imm_get get; lg__imm_release release; lg__imm_comp comp; lg__imm_cand cand;
    POINT spot;
} lg__w32;

/* the input method's window and its list of candidates go where the caret is */
static void lg__w32_ime(void) {
    float x, y, w, h;
    HIMC ctx;
    COMPOSITIONFORM cf;
    CANDIDATEFORM cand;
    POINT at;
    if (!lg__w32.get || !lg_ime_rect(&x, &y, &w, &h)) return;
    at.x = (LONG)(x * lg__w.scale); at.y = (LONG)(y * lg__w.scale);
    if (at.x == lg__w32.spot.x && at.y == lg__w32.spot.y) return;
    if ((ctx = lg__w32.get(lg__w32.hwnd)) == 0) return;
    lg__w32.spot = at;
    memset(&cf, 0, sizeof cf);
    cf.dwStyle = CFS_POINT; cf.ptCurrentPos = at;
    lg__w32.comp(ctx, &cf);
    memset(&cand, 0, sizeof cand);
    cand.dwStyle = CFS_EXCLUDE; cand.ptCurrentPos = at;
    cand.rcArea.left = at.x; cand.rcArea.top = at.y;
    cand.rcArea.right = at.x + (LONG)(w * lg__w.scale) + 1; cand.rcArea.bottom = at.y + (LONG)(h * lg__w.scale);
    lg__w32.cand(ctx, &cand);
    lg__w32.release(lg__w32.hwnd, ctx);
}

static int lg__w32_key(WPARAM vk) {
    switch (vk) {
    case VK_LEFT: return LG_KEY_LEFT;       case VK_RIGHT: return LG_KEY_RIGHT;
    case VK_UP: return LG_KEY_UP;           case VK_DOWN: return LG_KEY_DOWN;
    case VK_HOME: return LG_KEY_HOME;       case VK_END: return LG_KEY_END;
    case VK_BACK: return LG_KEY_BACKSPACE;  case VK_DELETE: return LG_KEY_DELETE;
    case VK_RETURN: return LG_KEY_ENTER;    case VK_TAB: return LG_KEY_TAB;
    case VK_ESCAPE: return LG_KEY_ESCAPE;   case VK_SPACE: return LG_KEY_SPACE;
    case VK_PRIOR: return LG_KEY_PAGE_UP;   case VK_NEXT: return LG_KEY_PAGE_DOWN;
    case VK_CONTROL: return LG_KEY_CTRL;    case VK_SHIFT: return LG_KEY_SHIFT;
    case 'A': return LG_KEY_A;              case 'C': return LG_KEY_C;
    case 'V': return LG_KEY_V;              case 'X': return LG_KEY_X;
    case 'Z': return LG_KEY_Z;              case 'Y': return LG_KEY_Y;
    }
    return LG_KEY_NONE;
}
static void lg__w32_button(HWND hwnd, int button, int down) {
    if (down) SetCapture(hwnd); else ReleaseCapture();       /* a drag goes on outside the window */
    lg_input_mouse_button(button, down);
}
static LRESULT CALLBACK lg__w32_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    lg__w.idle = 3;
    switch (msg) {
    case WM_CLOSE: lg__w.open = 0; return 0;
    case WM_SIZE: if (wp != SIZE_MINIMIZED) lg__w_size(LOWORD(lp), HIWORD(lp)); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(hwnd, 0); return 0;
    case WM_MOUSEMOVE: lg_input_mouse_pos((float)(short)LOWORD(lp) / lg__w.scale, (float)(short)HIWORD(lp) / lg__w.scale); return 0;
    case WM_LBUTTONDOWN: lg__w32_button(hwnd, 0, 1); return 0;
    case WM_LBUTTONUP: lg__w32_button(hwnd, 0, 0); return 0;
    case WM_RBUTTONDOWN: lg__w32_button(hwnd, 1, 1); return 0;
    case WM_RBUTTONUP: lg__w32_button(hwnd, 1, 0); return 0;
    case WM_MBUTTONDOWN: lg__w32_button(hwnd, 2, 1); return 0;
    case WM_MBUTTONUP: lg__w32_button(hwnd, 2, 0); return 0;
    case WM_MOUSEWHEEL: lg_input_scroll(0, (float)(short)HIWORD(wp) / 120.0f); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: lg_input_key(lg__w32_key(wp), 1); break;
    case WM_KEYUP: case WM_SYSKEYUP: lg_input_key(lg__w32_key(wp), 0); break;
    case WM_KILLFOCUS: lg_input_key(LG_KEY_CTRL, 0); lg_input_key(LG_KEY_SHIFT, 0); break;
    case WM_CHAR:           /* UTF-16: characters outside the basic plane come in two halves */
        if (wp >= 0xD800 && wp < 0xDC00) lg__w32.high = (unsigned int)wp;
        else if (wp >= 0xDC00 && wp < 0xE000) lg_input_char(0x10000 + ((lg__w32.high - 0xD800) << 10) + ((unsigned int)wp - 0xDC00));
        else lg_input_char((unsigned int)wp);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
static const char *lg__w32_get_clip(void *user) {
    HANDLE h;
    (void)user;
    if (!OpenClipboard(lg__w32.hwnd)) return "";
    h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t *wide = (const wchar_t *)GlobalLock(h);
        if (wide) {
            int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, 0, 0, 0, 0);
            LOGUIA_FREE(lg__w.clip);
            lg__w.clip = (char *)LOGUIA_MALLOC((size_t)n + 1);
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, lg__w.clip, n, 0, 0);
            lg__w.clip[n] = 0;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return h && lg__w.clip ? lg__w.clip : "";
}
static void lg__w32_set_clip(void *user, const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, 0, 0);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)n * sizeof(wchar_t));
    (void)user;
    if (!h) return;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, (wchar_t *)GlobalLock(h), n);
    GlobalUnlock(h);
    if (OpenClipboard(lg__w32.hwnd)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
        CloseClipboard();
    } else GlobalFree(h);
}
LGDEF int lg_window_open(const char *title, int width, int height) {
    WNDCLASSW wc;
    RECT r;
    DWORD style;
    wchar_t wide[256];
    HDC dc = GetDC(0);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__w32, 0, sizeof lg__w32);
    lg__w.scale = (float)GetDeviceCaps(dc, LOGPIXELSX) / 96.0f;
    ReleaseDC(0, dc);
    if (lg__w.scale < 1) lg__w.scale = 1;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = lg__w32_proc;
    wc.hInstance = GetModuleHandleW(0);
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    wc.lpszClassName = L"Loguia";
    RegisterClassW(&wc);
    r.left = r.top = 0; r.right = (LONG)((float)width * lg__w.scale); r.bottom = (LONG)((float)height * lg__w.scale);
    style = lg__fixed_size ? (WS_OVERLAPPEDWINDOW & ~(DWORD)(WS_THICKFRAME | WS_MAXIMIZEBOX)) : WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&r, style, FALSE);
    wide[MultiByteToWideChar(CP_UTF8, 0, title, -1, wide, 255) > 0 ? 255 : 0] = 0;
    lg_init();
    lg__w.open = 1;
    lg__w32.hwnd = CreateWindowExW(0, L"Loguia", wide, style, CW_USEDEFAULT, CW_USEDEFAULT,
                                   r.right - r.left, r.bottom - r.top, 0, 0, wc.hInstance, 0);
    if (!lg__w32.hwnd) { lg__w.open = 0; lg_shutdown(); return 0; }
    lg_set_clipboard(lg__w32_get_clip, lg__w32_set_clip, 0);
    lg__w32.imm = LoadLibraryA("imm32.dll");
    if (lg__w32.imm) {
        lg__w32.get = (lg__imm_get)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmGetContext");
        lg__w32.release = (lg__imm_release)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmReleaseContext");
        lg__w32.comp = (lg__imm_comp)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmSetCompositionWindow");
        lg__w32.cand = (lg__imm_cand)(void (*)(void))GetProcAddress(lg__w32.imm, "ImmSetCandidateWindow");
        if (!lg__w32.release || !lg__w32.comp || !lg__w32.cand) lg__w32.get = 0;
    }
    lg__w32.spot.x = lg__w32.spot.y = -1;
    ShowWindow(lg__w32.hwnd, SW_SHOW);
    lg__w32.last = GetTickCount();
    return 1;
}
LGDEF int lg_window_begin_frame(void) {
    MSG m;
    DWORD now;
    for (;;) {
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
        if (MsgWaitForMultipleObjects(0, 0, FALSE, 250, QS_ALLINPUT) == WAIT_TIMEOUT) lg__w.idle = 1;     /* the caret blinks */
    }
    now = GetTickCount();
    lg__w_begin((float)(now - lg__w32.last) / 1000.0f);
    lg__w32.last = now;
    return 1;
}
LGDEF void lg_window_end_frame(unsigned int background_rgba) {
    BITMAPINFO bi;
    HDC dc = GetDC(lg__w32.hwnd);
    lg__w_draw(background_rgba, 1);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = lg__w.w; bi.bmiHeader.biHeight = -lg__w.h;      /* minus: the first row is the top one */
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, (DWORD)lg__w.w, (DWORD)lg__w.h, 0, 0, 0, (UINT)lg__w.h, lg__w.px, &bi, DIB_RGB_COLORS);
    ReleaseDC(lg__w32.hwnd, dc);
    lg__w32_ime();
}
LGDEF void lg_window_close(void) {
    if (lg__w32.hwnd) DestroyWindow(lg__w32.hwnd);
    if (lg__w32.imm) FreeLibrary(lg__w32.imm);
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__w32, 0, sizeof lg__w32);
    lg_shutdown();
}
