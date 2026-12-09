/* ---------------------------------------------------------------- Win32 */
#include <windows.h>
#include <imm.h>
#include <ole2.h>

/* the input method functions come from imm32.dll, loaded when the window opens: nothing more to link */
typedef HIMC (WINAPI *lg__imm_get)(HWND);
typedef BOOL (WINAPI *lg__imm_release)(HWND, HIMC);
typedef BOOL (WINAPI *lg__imm_comp)(HIMC, LPCOMPOSITIONFORM);
typedef BOOL (WINAPI *lg__imm_cand)(HIMC, LPCANDIDATEFORM);

/* drag and drop is OLE's, from ole32.dll and shell32.dll, loaded when the window opens */
typedef HRESULT (WINAPI *lg__ole_init)(LPVOID);
typedef void (WINAPI *lg__ole_uninit)(void);
typedef HRESULT (WINAPI *lg__ole_register)(HWND, IDropTarget *);
typedef HRESULT (WINAPI *lg__ole_revoke)(HWND);
typedef HRESULT (WINAPI *lg__ole_dodrag)(IDataObject *, IDropSource *, DWORD, DWORD *);
typedef void (WINAPI *lg__ole_release)(STGMEDIUM *);
typedef void (WINAPI *lg__ole_free)(LPVOID);
typedef UINT (WINAPI *lg__shell_files)(HDROP, UINT, LPWSTR, UINT);
typedef HRESULT (WINAPI *lg__shell_enum)(UINT, const FORMATETC *, IEnumFORMATETC **);

static struct {
    HWND hwnd; DWORD last; unsigned int high;
    HMODULE imm; lg__imm_get get; lg__imm_release release; lg__imm_comp comp; lg__imm_cand cand;
    POINT spot;
    /* drag and drop */
    HMODULE ole, shell;
    int ole_on;
    lg__ole_uninit uninit; lg__ole_revoke revoke; lg__ole_dodrag dodrag; lg__ole_release release_medium; lg__ole_free task_free;
    lg__shell_files files; lg__shell_enum enum_formats;
    IDataObject *in;                /* another program's drag over us */
    CLIPFORMAT in_cf[LOGUIA_DRAG_TYPES];        /* the format each type we told Loguia about is in ... */
    char in_name[LOGUIA_DRAG_TYPES][64];        /* ... and the type's name */
    int nin, self, self_drop;       /* self: our own drag, back over us; self_drop: let go there */
    POINT self_at;
    int dragging;                   /* our drag is out (DoDragDrop runs) */
    void *own_data;                 /* its data object: when it comes back over us, it is ours */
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


/* ---- drag and drop (OLE). Loguia's own COM objects are plain structs with a table of
   functions first, laid out as COM lays them out, so this stays C (and compiles as C++). */
static const GUID lg__iid_unknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_drop_target = {0x00000122, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_drop_source = {0x00000121, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID lg__iid_data_object = {0x0000010E, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
/* calling other programs' objects: in C through their table, in C++ as methods */
#ifdef __cplusplus
#define LG__CALL(o, f) (o)->f(
#define LG__CALL0(o, f) (o)->f(
#else
#define LG__CALL(o, f) (o)->lpVtbl->f(o,
#define LG__CALL0(o, f) (o)->lpVtbl->f(o
#endif

typedef struct lg__unk { const void *vtbl; } lg__unk;
static ULONG STDMETHODCALLTYPE lg__com_ref(lg__unk *self) { (void)self; return 1; }     /* they live as long as the window */
#ifdef __cplusplus
#define LG__IID(r) (&(r))               /* REFIID is a reference in C++, a pointer in C */
#else
#define LG__IID(r) (r)
#endif
static int lg__com_is(REFIID riid, const GUID *own) {
    return !memcmp(LG__IID(riid), &lg__iid_unknown, sizeof(GUID)) || !memcmp(LG__IID(riid), own, sizeof(GUID));
}

/* text: UTF-8 <-> UTF-16 */
static char *lg__w32_utf8(const wchar_t *w, int *size) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, 0, 0, 0, 0);
    char *p = n > 0 ? (char *)LOGUIA_MALLOC((size_t)n) : 0;
    if (!p) { if (size) *size = 0; return 0; }
    WideCharToMultiByte(CP_UTF8, 0, w, -1, p, n, 0, 0);
    if (size) *size = n - 1;
    return p;
}
static HGLOBAL lg__w32_wide(const char *s, int size) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, size, 0, 0);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, ((SIZE_T)n + 1) * sizeof(wchar_t));
    if (h) { MultiByteToWideChar(CP_UTF8, 0, s, size, (wchar_t *)GlobalLock(h), n); GlobalUnlock(h); }
    return h;
}
/* files: Windows hands them over as a list of paths (CF_HDROP), Loguia's programs as
   file:// addresses, one per line (text/uri-list) */
static char *lg__w32_paths_to_uris(HDROP drop, int *size) {
    UINT i, n = lg__w32.files ? lg__w32.files(drop, 0xFFFFFFFF, 0, 0) : 0;
    char *out = 0;
    size_t len = 0, cap = 0;
    for (i = 0; i < n; i++) {
        wchar_t path[1024];
        char *u8;
        const unsigned char *p;
        int k;
        if (!lg__w32.files(drop, i, path, 1024)) continue;
        u8 = lg__w32_utf8(path, &k);
        if (!u8) continue;
        if (len + (size_t)k * 3 + 16 > cap) {
            char *more = (char *)LOGUIA_REALLOC(out, cap = (len + (size_t)k * 3 + 16) * 2);
            if (!more) { LOGUIA_FREE(u8); break; }
            out = more;
        }
        memcpy(out + len, "file:///", 8); len += 8;
        for (p = (const unsigned char *)u8; *p; p++) {
            unsigned char c = *p == '\\' ? '/' : *p;
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/:-._~", c)) out[len++] = (char)c;
            else { out[len++] = '%'; out[len++] = "0123456789ABCDEF"[c >> 4]; out[len++] = "0123456789ABCDEF"[c & 15]; }
        }
        out[len++] = '\r'; out[len++] = '\n';
        LOGUIA_FREE(u8);
    }
    if (out) out[len] = 0;
    *size = (int)len;
    return out;
}
static int lg__w32_hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static HGLOBAL lg__w32_uris_to_paths(const char *uris, int size) {
    /* DROPFILES: where the names start, a point, two flags; then the names, wide, each ended by 0, and a last 0 */
    struct { DWORD files; POINT pt; BOOL nc, wide; } head;
    char *paths = (char *)LOGUIA_MALLOC((size_t)size + 2), *q = paths;
    const char *p = uris, *end = uris + size;
    HGLOBAL h;
    int n;
    if (!paths) return 0;
    while (p < end) {
        const char *e = p;
        while (e < end && *e != '\r' && *e != '\n') e++;
        if (e - p > 8 && !strncmp(p, "file:///", 8)) {
            for (p += 8; p < e; p++) {
                int a, b;
                if (*p == '%' && e - p >= 3 && (a = lg__w32_hex(p[1])) >= 0 && (b = lg__w32_hex(p[2])) >= 0) { *q++ = (char)(a * 16 + b); p += 2; }
                else *q++ = *p == '/' ? '\\' : *p;
            }
            *q++ = 0;
        }
        p = e;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    *q++ = 0;
    n = MultiByteToWideChar(CP_UTF8, 0, paths, (int)(q - paths), 0, 0);
    h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof head + ((SIZE_T)n + 1) * sizeof(wchar_t));
    if (h) {
        char *dst = (char *)GlobalLock(h);
        memset(&head, 0, sizeof head);
        head.files = sizeof head;
        head.wide = TRUE;
        memcpy(dst, &head, sizeof head);
        MultiByteToWideChar(CP_UTF8, 0, paths, (int)(q - paths), (wchar_t *)(dst + sizeof head), n);
        GlobalUnlock(h);
    }
    LOGUIA_FREE(paths);
    return h;
}
/* the clipboard format a Loguia type travels as on Windows */
static CLIPFORMAT lg__w32_format(const char *type) {
    if (!strcmp(type, "text/plain")) return CF_UNICODETEXT;
    if (!strcmp(type, "text/uri-list")) return CF_HDROP;
    return (CLIPFORMAT)RegisterClipboardFormatA(type);
}

/* ---- in: another program's drag */
static void lg__w32_at(POINTL pt) {
    POINT p;
    p.x = pt.x; p.y = pt.y;
    ScreenToClient(lg__w32.hwnd, &p);
    lg_input_mouse_pos((float)p.x / lg__w.scale, (float)p.y / lg__w.scale);
    lg__w.idle = 3;
}
static DWORD lg__w32_effect(DWORD allowed) {
    int action = 0;
    if (!lg_drop_wanted(&action)) return DROPEFFECT_NONE;
    if (action == LG_DROP_MOVE && (allowed & DROPEFFECT_MOVE)) return DROPEFFECT_MOVE;
    return allowed & DROPEFFECT_COPY ? DROPEFFECT_COPY : allowed & DROPEFFECT_MOVE;
}
static void lg__w32_add_type(CLIPFORMAT cf) {
    char name[64];
    int i;
    if (lg__w32.nin >= LOGUIA_DRAG_TYPES) return;
    if (cf == CF_HDROP) strcpy(name, "text/uri-list");
    else if (cf == CF_UNICODETEXT || cf == CF_TEXT) strcpy(name, "text/plain");
    else if (cf < 0xC000 || GetClipboardFormatNameA(cf, name, (int)sizeof name) <= 0 || !strchr(name, '/')) return;    /* only MIME types someone registered */
    for (i = 0; i < lg__w32.nin; i++)
        if (!strcmp(lg__w32.in_name[i], name)) { if (cf == CF_UNICODETEXT || cf == CF_HDROP) lg__w32.in_cf[i] = cf; return; }   /* the better of two */
    memcpy(lg__w32.in_name[lg__w32.nin], name, sizeof name);
    lg__w32.in_cf[lg__w32.nin++] = cf;
}
static HRESULT STDMETHODCALLTYPE lg__dt_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_drop_target)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_enter(lg__unk *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect) {
    const char *names[LOGUIA_DRAG_TYPES];
    IEnumFORMATETC *e = 0;
    FORMATETC f;
    int i;
    (void)self; (void)keys;
    lg__w32.nin = 0;
    lg__w32.self = lg__w32.own_data && (void *)data == lg__w32.own_data;
    lg__w32_at(pt);
    if (lg__w32.self) {                 /* our own drag, back over the window */
        *effect = lg_drag_allows_move() ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
        return S_OK;
    }
    if (LG__CALL(data, EnumFormatEtc) DATADIR_GET, &e) == S_OK && e) {
        ULONG got = 0;
        while (LG__CALL(e, Next) 1, &f, &got) == S_OK && got == 1) {
            if (f.ptd && lg__w32.task_free) lg__w32.task_free(f.ptd);
            if (f.tymed & TYMED_HGLOBAL) lg__w32_add_type(f.cfFormat);
        }
        LG__CALL0(e, Release));
    } else {                            /* it does not list them: ask for the usual two */
        static const CLIPFORMAT usual[2] = { CF_HDROP, CF_UNICODETEXT };
        for (i = 0; i < 2; i++) {
            memset(&f, 0, sizeof f);
            f.cfFormat = usual[i]; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
            if (LG__CALL(data, QueryGetData) &f) == S_OK) lg__w32_add_type(usual[i]);
        }
    }
    LG__CALL0(data, AddRef));
    lg__w32.in = data;
    for (i = 0; i < lg__w32.nin; i++) names[i] = lg__w32.in_name[i];
    lg_input_drag_enter(names, lg__w32.nin);
    *effect = DROPEFFECT_NONE;          /* the next frame says where it may go */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_over(lg__unk *self, DWORD keys, POINTL pt, DWORD *effect) {
    (void)self; (void)keys;
    lg__w32_at(pt);
    if (lg__w32.self) { *effect = lg_drag_allows_move() ? DROPEFFECT_MOVE : DROPEFFECT_COPY; return S_OK; }
    *effect = lg__w32_effect(*effect);
    return S_OK;
}
static void lg__w32_in_forget(void) {
    if (lg__w32.in) LG__CALL0(lg__w32.in, Release));
    lg__w32.in = 0;
    lg__w32.nin = 0;
}
static HRESULT STDMETHODCALLTYPE lg__dt_leave(lg__unk *self) {
    (void)self;
    if (!lg__w32.self) lg_input_drag_leave();
    lg__w32.self = 0;
    lg__w32_in_forget();
    lg__w.idle = 3;                     /* draw it without the drag */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__dt_drop(lg__unk *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect) {
    int action = 0, i, size = 0;
    const char *want;
    char *bytes = 0;
    FORMATETC f;
    STGMEDIUM m;
    (void)self; (void)keys; (void)data;
    lg__w32_at(pt);
    if (lg__w32.self) {                 /* our own drag: Loguia's targets take it once DoDragDrop is over */
        lg__w32.self_drop = 1;
        lg__w32.self_at.x = pt.x; lg__w32.self_at.y = pt.y;
        lg__w32.self = 0;
        *effect = DROPEFFECT_COPY;
        return S_OK;
    }
    want = lg_drop_wanted(&action);
    *effect = lg__w32_effect(*effect);
    for (i = 0; want && i < lg__w32.nin; i++) {
        if (strcmp(want, lg__w32.in_name[i])) continue;
        memset(&f, 0, sizeof f);
        f.cfFormat = lg__w32.in_cf[i]; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
        memset(&m, 0, sizeof m);
        if (!lg__w32.in || LG__CALL(lg__w32.in, GetData) &f, &m) != S_OK) break;
        if (m.tymed == TYMED_HGLOBAL && m.hGlobal) {
            void *p = GlobalLock(m.hGlobal);
            if (p) {
                if (f.cfFormat == CF_HDROP) bytes = lg__w32_paths_to_uris((HDROP)m.hGlobal, &size);
                else if (f.cfFormat == CF_UNICODETEXT) bytes = lg__w32_utf8((const wchar_t *)p, &size);
                else {
                    size = (int)GlobalSize(m.hGlobal);
                    if (f.cfFormat == CF_TEXT) size = (int)strlen((const char *)p);
                    bytes = (char *)LOGUIA_MALLOC((size_t)size + 1);
                    if (bytes) memcpy(bytes, p, (size_t)size);
                }
                GlobalUnlock(m.hGlobal);
            }
        }
        if (lg__w32.release_medium) lg__w32.release_medium(&m);
        break;
    }
    if (bytes) lg_input_drop(want, bytes, size);
    else { lg_input_drag_leave(); *effect = DROPEFFECT_NONE; }
    LOGUIA_FREE(bytes);
    lg__w32_in_forget();
    return S_OK;
}
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *enter)(lg__unk *, IDataObject *, DWORD, POINTL, DWORD *);
    HRESULT (STDMETHODCALLTYPE *over)(lg__unk *, DWORD, POINTL, DWORD *);
    HRESULT (STDMETHODCALLTYPE *leave)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *drop)(lg__unk *, IDataObject *, DWORD, POINTL, DWORD *);
} lg__w32_target_vtbl = { lg__dt_query, lg__com_ref, lg__com_ref, lg__dt_enter, lg__dt_over, lg__dt_leave, lg__dt_drop };
static lg__unk lg__w32_target = { &lg__w32_target_vtbl };

/* ---- out: our drag, to other programs. The data object answers with what Loguia offers. */
static int lg__w32_offers(FORMATETC *out, int max) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i, k = 0;
    for (i = 0; i < n && k < max; i++) {
        memset(&out[k], 0, sizeof out[k]);
        out[k].cfFormat = lg__w32_format(types[i]); out[k].dwAspect = DVASPECT_CONTENT; out[k].lindex = -1; out[k].tymed = TYMED_HGLOBAL;
        k++;
        if (!strcmp(types[i], "text/uri-list") && k < max) {        /* also under its own name, for programs that look for that */
            out[k] = out[k - 1];
            out[k].cfFormat = (CLIPFORMAT)RegisterClipboardFormatA("text/uri-list");
            k++;
        }
    }
    return k;
}
static const char *lg__w32_type_of(CLIPFORMAT cf) {
    const char *types[LOGUIA_DRAG_TYPES];
    int n = lg_drag_types(types, LOGUIA_DRAG_TYPES), i;
    for (i = 0; i < n; i++) if (lg__w32_format(types[i]) == cf) return types[i];
    if (cf == (CLIPFORMAT)RegisterClipboardFormatA("text/uri-list")) return "text/uri-list";
    return 0;
}
static HRESULT STDMETHODCALLTYPE lg__do_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_data_object)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__do_get(lg__unk *self, FORMATETC *f, STGMEDIUM *m) {
    const char *type = lg__w32_type_of(f->cfFormat);
    const void *data;
    int size = 0;
    HGLOBAL h = 0;
    (void)self;
    if (!type || !(f->tymed & TYMED_HGLOBAL)) return DV_E_FORMATETC;
    data = lg_drag_data(type, &size);
    if (!data) return DV_E_FORMATETC;
    if (f->cfFormat == CF_UNICODETEXT) h = lg__w32_wide((const char *)data, size);
    else if (f->cfFormat == CF_HDROP) h = lg__w32_uris_to_paths((const char *)data, size);
    else if ((h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)size + 1)) != 0) {
        char *p = (char *)GlobalLock(h);
        memcpy(p, data, (size_t)size);
        p[size] = 0;
        GlobalUnlock(h);
    }
    if (!h) return E_OUTOFMEMORY;
    m->tymed = TYMED_HGLOBAL;
    m->hGlobal = h;
    m->pUnkForRelease = 0;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__do_get_here(lg__unk *self, FORMATETC *f, STGMEDIUM *m) { (void)self; (void)f; (void)m; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE lg__do_has(lg__unk *self, FORMATETC *f) {
    (void)self;
    return lg__w32_type_of(f->cfFormat) && (f->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC;
}
static HRESULT STDMETHODCALLTYPE lg__do_canon(lg__unk *self, FORMATETC *in, FORMATETC *out) { (void)self; (void)in; out->ptd = 0; return DATA_S_SAMEFORMATETC; }
static HRESULT STDMETHODCALLTYPE lg__do_set(lg__unk *self, FORMATETC *f, STGMEDIUM *m, BOOL release) { (void)self; (void)f; (void)m; (void)release; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE lg__do_enum(lg__unk *self, DWORD dir, IEnumFORMATETC **out) {
    FORMATETC f[LOGUIA_DRAG_TYPES * 2];
    (void)self;
    *out = 0;
    if (dir != DATADIR_GET || !lg__w32.enum_formats) return E_NOTIMPL;
    return lg__w32.enum_formats((UINT)lg__w32_offers(f, LOGUIA_DRAG_TYPES * 2), f, out);
}
static HRESULT STDMETHODCALLTYPE lg__do_advise(lg__unk *self, FORMATETC *f, DWORD a, IAdviseSink *s, DWORD *c) { (void)self; (void)f; (void)a; (void)s; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE lg__do_unadvise(lg__unk *self, DWORD c) { (void)self; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE lg__do_enum_advise(lg__unk *self, IEnumSTATDATA **out) { (void)self; *out = 0; return OLE_E_ADVISENOTSUPPORTED; }
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *get)(lg__unk *, FORMATETC *, STGMEDIUM *);
    HRESULT (STDMETHODCALLTYPE *get_here)(lg__unk *, FORMATETC *, STGMEDIUM *);
    HRESULT (STDMETHODCALLTYPE *has)(lg__unk *, FORMATETC *);
    HRESULT (STDMETHODCALLTYPE *canon)(lg__unk *, FORMATETC *, FORMATETC *);
    HRESULT (STDMETHODCALLTYPE *set)(lg__unk *, FORMATETC *, STGMEDIUM *, BOOL);
    HRESULT (STDMETHODCALLTYPE *enumerate)(lg__unk *, DWORD, IEnumFORMATETC **);
    HRESULT (STDMETHODCALLTYPE *advise)(lg__unk *, FORMATETC *, DWORD, IAdviseSink *, DWORD *);
    HRESULT (STDMETHODCALLTYPE *unadvise)(lg__unk *, DWORD);
    HRESULT (STDMETHODCALLTYPE *enum_advise)(lg__unk *, IEnumSTATDATA **);
} lg__w32_data_vtbl = { lg__do_query, lg__com_ref, lg__com_ref, lg__do_get, lg__do_get_here, lg__do_has, lg__do_canon, lg__do_set,
                        lg__do_enum, lg__do_advise, lg__do_unadvise, lg__do_enum_advise };
static lg__unk lg__w32_data_obj = { &lg__w32_data_vtbl };

static HRESULT STDMETHODCALLTYPE lg__ds_query(lg__unk *self, REFIID riid, void **out) {
    if (!lg__com_is(riid, &lg__iid_drop_source)) { *out = 0; return E_NOINTERFACE; }
    *out = self;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE lg__ds_continue(lg__unk *self, BOOL escape, DWORD keys) {
    (void)self;
    if (escape) return DRAGDROP_S_CANCEL;
    return keys & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP;
}
static HRESULT STDMETHODCALLTYPE lg__ds_feedback(lg__unk *self, DWORD effect) { (void)self; (void)effect; return DRAGDROP_S_USEDEFAULTCURSORS; }
static const struct {
    HRESULT (STDMETHODCALLTYPE *query)(lg__unk *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__unk *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__unk *);
    HRESULT (STDMETHODCALLTYPE *keep_going)(lg__unk *, BOOL, DWORD);
    HRESULT (STDMETHODCALLTYPE *feedback)(lg__unk *, DWORD);
} lg__w32_source_vtbl = { lg__ds_query, lg__com_ref, lg__com_ref, lg__ds_continue, lg__ds_feedback };
static lg__unk lg__w32_source = { &lg__w32_source_vtbl };

/* our drag left the window: Windows carries it from here (DoDragDrop returns once it is let go) */
static void lg__w32_drag_out(void) {
    DWORD effect = DROPEFFECT_NONE, allowed = DROPEFFECT_COPY | (lg_drag_allows_move() ? DROPEFFECT_MOVE : 0);
    HRESULT r;
    if (!lg__w32.ole_on || lg__w32.dragging || lg_drag_types(0, 0) == 0) return;
    lg__w32.dragging = 1;
    lg__w32.self_drop = 0;
    lg__w32.own_data = &lg__w32_data_obj;
    lg_drag_outside();
    r = lg__w32.dodrag((IDataObject *)(void *)&lg__w32_data_obj, (IDropSource *)(void *)&lg__w32_source, allowed, &effect);
    lg__w32.dragging = 0;
    lg__w32.own_data = 0;
    ReleaseCapture();
    if (lg__w32.self_drop) {            /* let go over our own window: as if it never left */
        POINT p = lg__w32.self_at;
        ScreenToClient(lg__w32.hwnd, &p);
        lg_drag_returned();
        lg_input_mouse_pos((float)p.x / lg__w.scale, (float)p.y / lg__w.scale);
        lg_input_mouse_button(0, 0);
    } else {
        lg_input_mouse_button(0, 0);
        lg_drag_outside_done(r == DRAGDROP_S_DROP ? (effect & DROPEFFECT_MOVE ? LG_DROP_MOVE : effect & DROPEFFECT_COPY ? LG_DROP_COPY : 0) : 0);
    }
    lg__w.idle = 3;
}
static void lg__w32_dnd_open(void) {
    lg__ole_init init;
    lg__ole_register reg;
    lg__w32.ole = LoadLibraryA("ole32.dll");
    lg__w32.shell = LoadLibraryA("shell32.dll");
    if (!lg__w32.ole || !lg__w32.shell) return;
    init = (lg__ole_init)(void (*)(void))GetProcAddress(lg__w32.ole, "OleInitialize");
    reg = (lg__ole_register)(void (*)(void))GetProcAddress(lg__w32.ole, "RegisterDragDrop");
    lg__w32.uninit = (lg__ole_uninit)(void (*)(void))GetProcAddress(lg__w32.ole, "OleUninitialize");
    lg__w32.revoke = (lg__ole_revoke)(void (*)(void))GetProcAddress(lg__w32.ole, "RevokeDragDrop");
    lg__w32.dodrag = (lg__ole_dodrag)(void (*)(void))GetProcAddress(lg__w32.ole, "DoDragDrop");
    lg__w32.release_medium = (lg__ole_release)(void (*)(void))GetProcAddress(lg__w32.ole, "ReleaseStgMedium");
    lg__w32.task_free = (lg__ole_free)(void (*)(void))GetProcAddress(lg__w32.ole, "CoTaskMemFree");
    lg__w32.files = (lg__shell_files)(void (*)(void))GetProcAddress(lg__w32.shell, "DragQueryFileW");
    lg__w32.enum_formats = (lg__shell_enum)(void (*)(void))GetProcAddress(lg__w32.shell, "SHCreateStdEnumFmtEtc");
    if (!init || !reg || !lg__w32.uninit || !lg__w32.revoke || !lg__w32.dodrag || !lg__w32.files) return;
    if (FAILED(init(0))) return;        /* the program set COM up another way: no drag and drop with other programs */
    lg__w32.ole_on = 1;
    reg(lg__w32.hwnd, (IDropTarget *)(void *)&lg__w32_target);
}
static void lg__w32_dnd_close(void) {
    lg__w32_in_forget();
    if (lg__w32.ole_on) { lg__w32.revoke(lg__w32.hwnd); lg__w32.uninit(); }
    if (lg__w32.ole) FreeLibrary(lg__w32.ole);
    if (lg__w32.shell) FreeLibrary(lg__w32.shell);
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
    case 'N': return LG_KEY_N;              case 'P': return LG_KEY_P;
    case 0xBC /* VK_OEM_COMMA */: return LG_KEY_COMMA;
    case 'S': return LG_KEY_S;
    }
    return LG_KEY_NONE;
}
static void lg__w32_button(HWND hwnd, int button, int down) {
    if (down) SetCapture(hwnd); else ReleaseCapture();       /* a drag goes on outside the window */
    lg_input_mouse_button(button, down);
}
static LRESULT lg__w32_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
#ifndef LOGUIA_NO_UIA
    if (msg == WM_GETOBJECT && (LONG)lp == LG__UIA_ROOT_ID && hwnd == lg__w32.hwnd) {
        if (!lg__uia_started && lg__uia_allowed) lg__w.idle = 3;
        return lg__uia_get_object(hwnd, wp, lp);
    }
#endif
    lg__w.idle = 3;
    switch (msg) {
#ifndef LOGUIA_NO_UIA
    case LG__UIA_WAKE: return 0;
#endif
    case WM_CLOSE: lg__w.open = 0; return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            int shape = lg_mouse_cursor();
            SetCursor(LoadCursor(0, shape == LG_CURSOR_TEXT ? IDC_IBEAM : shape == LG_CURSOR_HAND ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_NCCALCSIZE:
        if (lg__borderless && wp) {         /* the whole window is the program's; the frame style stays for snapping and shadows */
            if (IsZoomed(hwnd)) {           /* a maximized window hangs over the screen by its frame */
                RECT *r = &((NCCALCSIZE_PARAMS *)lp)->rgrc[0];
                int x = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(92 /* SM_CXPADDEDBORDER */);
                int y = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(92);
                r->left += x; r->right -= x; r->top += y; r->bottom -= y;
            }
            return 0;
        }
        break;
    case WM_SIZE: if (wp != SIZE_MINIMIZED) lg__w_size(LOWORD(lp), HIWORD(lp)); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(hwnd, 0); return 0;
    case WM_MOUSEMOVE: {
        RECT r;
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        lg_input_mouse_pos((float)x / lg__w.scale, (float)y / lg__w.scale);
        GetClientRect(hwnd, &r);
        if ((wp & MK_LBUTTON) && (x < r.left || y < r.top || x >= r.right || y >= r.bottom)) lg__w32_drag_out();     /* a drag from here left the window */
        return 0;
    }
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
static LRESULT CALLBACK lg__w32_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    lg_context *previous = lg_context_get();
    LRESULT result;
    if (lg__native_context) lg_context_set(lg__native_context);
    result = lg__w32_message(hwnd, msg, wp, lp);
    lg_context_set(previous);
    return result;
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
static void lg__window_get_picture(void) {
    UINT png = RegisterClipboardFormatA("PNG");
    HANDLE h;
    const unsigned char *p;
    SIZE_T n;
    DWORD head, skip = 0, colours = 0;
    if (!OpenClipboard(lg__w32.hwnd)) return;
    if ((h = GetClipboardData(png)) != 0 && (p = (const unsigned char *)GlobalLock(h)) != 0) {
        n = GlobalSize(h);
        if (n && n <= (64u << 20) && (lg__clip_picture = (unsigned char *)LOGUIA_MALLOC(n)) != 0) {
            memcpy(lg__clip_picture, p, n); lg__clip_picture_size = (int)n;
        }
        GlobalUnlock(h);
    } else if ((h = GetClipboardData(CF_DIB)) != 0 && (p = (const unsigned char *)GlobalLock(h)) != 0) {
        n = GlobalSize(h);
        if (n >= sizeof(BITMAPINFOHEADER) && n <= (64u << 20) && (lg__clip_picture = (unsigned char *)LOGUIA_MALLOC(n + 14)) != 0) {
            const BITMAPINFOHEADER *b = (const BITMAPINFOHEADER *)p;
            DWORD offset, total = (DWORD)n + 14;
            head = b->biSize;
            if (b->biCompression == BI_BITFIELDS && head == sizeof *b) skip = 12;
            if (b->biBitCount <= 8) colours = (b->biClrUsed ? b->biClrUsed : 1u << b->biBitCount) * 4;
            offset = 14 + head + skip + colours;
            memset(lg__clip_picture, 0, 14);
            lg__clip_picture[0] = 'B'; lg__clip_picture[1] = 'M';
            memcpy(lg__clip_picture + 2, &total, 4); memcpy(lg__clip_picture + 10, &offset, 4);
            memcpy(lg__clip_picture + 14, p, n);
            lg__clip_picture_size = (int)total;
        }
        GlobalUnlock(h);
    }
    CloseClipboard();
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
#ifdef LOGUIA_GL3
/* WGL is loaded while running, so opengl32.lib is not needed */
static struct {
    HMODULE lib;
    HDC dc;
    HGLRC context;
    HGLRC (WINAPI *create)(HDC);
    BOOL (WINAPI *current)(HDC, HGLRC);
    BOOL (WINAPI *destroy)(HGLRC);
    PROC (WINAPI *address)(LPCSTR);
} lg__wgl;

static lg_gl3_proc lg__w32_gl_load(const char *name) {
    PROC p = lg__wgl.address(name);
    if ((INT_PTR)p >= -1 && (INT_PTR)p <= 3) p = (PROC)GetProcAddress(lg__wgl.lib, name);     /* the old functions live in the DLL */
    return (lg_gl3_proc)p;
}
static void lg__w32_gl_stop(void) {
    if (lg__wgl.context) {
        if (lg__wgpu.renderer) lg_gl3_destroy(lg__wgpu.renderer);
        lg__wgl.current(0, 0);
        lg__wgl.destroy(lg__wgl.context);
    }
    if (lg__wgl.dc) ReleaseDC(lg__w32.hwnd, lg__wgl.dc);
    if (lg__wgl.lib) FreeLibrary(lg__wgl.lib);
    memset(&lg__wgl, 0, sizeof lg__wgl);
    memset(&lg__wgpu, 0, sizeof lg__wgpu);
}
static void lg__w32_gl_start(void) {
    static const int version[] = { 0x2091 /* major */, 3, 0x2092 /* minor */, 3, 0x9126 /* profile */, 1 /* core */, 0 };
    HGLRC (WINAPI *create)(HDC, HGLRC, const int *);
    BOOL (WINAPI *interval)(int);
    PIXELFORMATDESCRIPTOR pf;
    HGLRC old;
    int format;
    if (lg__wgpu_wanted() < 0) return;
    lg__wgl.lib = LoadLibraryW(L"opengl32.dll");
    if (!lg__wgl.lib) return;
    lg__wgl.create = (HGLRC (WINAPI *)(HDC))GetProcAddress(lg__wgl.lib, "wglCreateContext");
    lg__wgl.current = (BOOL (WINAPI *)(HDC, HGLRC))GetProcAddress(lg__wgl.lib, "wglMakeCurrent");
    lg__wgl.destroy = (BOOL (WINAPI *)(HGLRC))GetProcAddress(lg__wgl.lib, "wglDeleteContext");
    lg__wgl.address = (PROC (WINAPI *)(LPCSTR))GetProcAddress(lg__wgl.lib, "wglGetProcAddress");
    if (!lg__wgl.create || !lg__wgl.current || !lg__wgl.destroy || !lg__wgl.address) { lg__w32_gl_stop(); return; }
    lg__wgl.dc = GetDC(lg__w32.hwnd);
    memset(&pf, 0, sizeof pf);
    pf.nSize = sizeof pf; pf.nVersion = 1;
    pf.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pf.iPixelType = PFD_TYPE_RGBA; pf.cColorBits = 32;
    format = ChoosePixelFormat(lg__wgl.dc, &pf);
    if (!format || !SetPixelFormat(lg__wgl.dc, format, &pf)) { lg__w32_gl_stop(); return; }
    /* an old context first: it is what gives the function that makes a 3.3 one */
    old = lg__wgl.create(lg__wgl.dc);
    if (!old || !lg__wgl.current(lg__wgl.dc, old)) { if (old) lg__wgl.destroy(old); lg__w32_gl_stop(); return; }
    create = (HGLRC (WINAPI *)(HDC, HGLRC, const int *))lg__wgl.address("wglCreateContextAttribsARB");
    lg__wgl.context = create ? create(lg__wgl.dc, 0, version) : 0;
    lg__wgl.current(0, 0);
    lg__wgl.destroy(old);
    if (!lg__wgl.context || !lg__wgl.current(lg__wgl.dc, lg__wgl.context) || !lg__wgpu_start(lg__w32_gl_load)) { lg__w32_gl_stop(); return; }
    interval = (BOOL (WINAPI *)(int))lg__wgl.address("wglSwapIntervalEXT");
    if (interval) interval(1);
}
#endif
static int lg__window_open(const char *title, int width, int height) {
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
#ifdef LOGUIA_GL3
    wc.style = CS_OWNDC;                /* OpenGL keeps one drawing context for the window */
#endif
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
    lg__borderless = lg__borderless_wanted;
    lg__w32.hwnd = CreateWindowExW(0, L"Loguia", wide, style, CW_USEDEFAULT, CW_USEDEFAULT,
                                   r.right - r.left, r.bottom - r.top, 0, 0, wc.hInstance, 0);
    if (lg__w32.hwnd && lg__borderless)
        SetWindowPos(lg__w32.hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
#ifdef LOGUIA_GL3
    if (lg__w32.hwnd) lg__w32_gl_start();
#endif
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
    lg__w32_dnd_open();
#ifndef LOGUIA_NO_UIA
    lg__uia_open(lg__w32.hwnd);
#endif
    ShowWindow(lg__w32.hwnd, SW_SHOW);
    lg__w32.last = GetTickCount();
    return 1;
}
static int lg__window_begin_frame(void) {
    MSG m;
    DWORD now;
    for (;;) {
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (!lg__w.open) return 0;
        if (lg__w.idle > 0) break;
        if (MsgWaitForMultipleObjects(0, 0, FALSE, 250, QS_ALLINPUT) == WAIT_TIMEOUT) lg__w.idle = 1;     /* the caret blinks */
    }
    now = GetTickCount();
#ifndef LOGUIA_NO_UIA
    lg__uia_prepare();
#endif
    lg__w_begin((float)(now - lg__w32.last) / 1000.0f);
    lg__w32.last = now;
    return 1;
}
static void lg__window_end_frame(unsigned int background_rgba) {
    BITMAPINFO bi;
    HDC dc;
#ifdef LOGUIA_GL3
    if (lg__wgpu.renderer) {
        lg__wgpu_draw(background_rgba);
        SwapBuffers(lg__wgl.dc);
#ifndef LOGUIA_NO_UIA
        lg__uia_frame();
#endif
        lg__w32_ime();
        return;
    }
#endif
    dc = GetDC(lg__w32.hwnd);
    lg__w_draw(background_rgba, 1);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = lg__w.w; bi.bmiHeader.biHeight = -lg__w.h;      /* minus: the first row is the top one */
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, (DWORD)lg__w.w, (DWORD)lg__w.h, 0, 0, 0, (UINT)lg__w.h, lg__w.px, &bi, DIB_RGB_COLORS);
    ReleaseDC(lg__w32.hwnd, dc);
#ifndef LOGUIA_NO_UIA
    lg__uia_frame();
#endif
    lg__w32_ime();
}
static HICON lg__w32_icon;
static void lg__window_set_icon(const unsigned char *rgba, int w, int h) {
    BITMAPV5HEADER header;
    ICONINFO info;
    unsigned char *bits = 0;
    HDC dc = GetDC(0);
    HBITMAP color, mask;
    HICON icon = 0;
    int i;
    memset(&header, 0, sizeof header);
    header.bV5Size = sizeof header;
    header.bV5Width = w; header.bV5Height = -h;
    header.bV5Planes = 1; header.bV5BitCount = 32; header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000; header.bV5GreenMask = 0x0000FF00; header.bV5BlueMask = 0x000000FF; header.bV5AlphaMask = 0xFF000000;
    color = CreateDIBSection(dc, (BITMAPINFO *)&header, DIB_RGB_COLORS, (void **)&bits, 0, 0);
    ReleaseDC(0, dc);
    mask = CreateBitmap(w, h, 1, 1, 0);
    if (color && mask && bits) {
        for (i = 0; i < w * h; i++) {
            bits[i * 4] = rgba[i * 4 + 2]; bits[i * 4 + 1] = rgba[i * 4 + 1]; bits[i * 4 + 2] = rgba[i * 4]; bits[i * 4 + 3] = rgba[i * 4 + 3];
        }
        memset(&info, 0, sizeof info);
        info.fIcon = TRUE; info.hbmColor = color; info.hbmMask = mask;
        icon = CreateIconIndirect(&info);
    }
    if (color) DeleteObject(color);
    if (mask) DeleteObject(mask);
    if (!icon) return;
    SendMessageW(lg__w32.hwnd, WM_SETICON, ICON_BIG, (LPARAM)icon);
    SendMessageW(lg__w32.hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    if (lg__w32_icon) DestroyIcon(lg__w32_icon);
    lg__w32_icon = icon;
}
static void lg__window_place(int x, int y, int w, int h) {
    SetWindowPos(lg__w32.hwnd, 0, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}
static int lg__window_focus(void) { return GetForegroundWindow() == lg__w32.hwnd; }
static int lg__window_screen(int *w, int *h) {
    *w = GetSystemMetrics(SM_CXSCREEN); *h = GetSystemMetrics(SM_CYSCREEN);
    return 1;
}
static void lg__window_command(int command, int what) {
    static const WPARAM hit[9] = { HTCAPTION, HTTOPLEFT, HTTOP, HTTOPRIGHT, HTRIGHT, HTBOTTOMRIGHT, HTBOTTOM, HTBOTTOMLEFT, HTLEFT };
    if (command == LG__WINDOW_MINIMIZE) ShowWindow(lg__w32.hwnd, SW_MINIMIZE);
    else if (command == LG__WINDOW_MAXIMIZE) ShowWindow(lg__w32.hwnd, IsZoomed(lg__w32.hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    else if (GetKeyState(VK_LBUTTON) < 0) {
        ReleaseCapture();
        lg_input_mouse_button(0, 0);        /* the system's move loop takes the release */
        PostMessageW(lg__w32.hwnd, WM_NCLBUTTONDOWN, hit[what], 0);
    }
}
static void lg__window_close(void) {
#ifndef LOGUIA_NO_UIA
    int uia_started = lg__uia_started;
    lg__uia_close();
#endif
    lg__w32_dnd_close();
#ifdef LOGUIA_GL3
    lg__w32_gl_stop();
#endif
    if (lg__w32.hwnd) DestroyWindow(lg__w32.hwnd);
#ifndef LOGUIA_NO_UIA
    if (uia_started) lg__uia_return(lg__w32.hwnd, 0, 0, NULL);
#endif
    if (lg__w32.imm) FreeLibrary(lg__w32.imm);
    LOGUIA_FREE(lg__w.px); LOGUIA_FREE(lg__w.clip);
    memset(&lg__w, 0, sizeof lg__w);
    memset(&lg__w32, 0, sizeof lg__w32);
    lg_shutdown();
}
