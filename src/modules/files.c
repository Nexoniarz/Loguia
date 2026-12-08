/* ---- LOGUIA_FILES: a file manager for choosing files and folders -------------------------
   Places and disks on the left, the folders as columns (or one list) in the middle, facts about
   what is chosen on the right. It draws itself with the current style's colours, inside whatever
   window or popup it is shown in. */
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "shell32.lib")
#endif
#define LG__FS_SEP '\\'
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <unistd.h>
#define LG__FS_SEP '/'
#endif

#define LG__FS_PATH 1024
#define LG__FS_NAME 256
#define LG__FS_CACHE 8
#define LG__FS_PLACES 64
#define LG__FS_PICKED 256
#define LG__FS_ROW 26.0f

typedef struct {
    char name[LG__FS_NAME];
    double size, when;
    unsigned int mode;
    int dir, link, hidden;
} lg__fs_entry;

typedef struct {
    char path[LG__FS_PATH];
    lg__fs_entry *e;
    int n, cap, failed, used;
} lg__fs_list;

enum { LG__FS_FAVOURITE, LG__FS_PINNED, LG__FS_DEVICE, LG__FS_NETWORK };
typedef struct {
    char name[96], path[LG__FS_PATH];
    int kind;
    double free, total;
} lg__fs_place;

enum { LG__FS_ASK_NOTHING, LG__FS_ASK_FOLDER, LG__FS_ASK_RENAME, LG__FS_ASK_TRASH };
enum { LG__FS_SORT_NAME, LG__FS_SORT_SIZE, LG__FS_SORT_DATE };

typedef struct lg__fs_job {         /* one thing still to be copied */
    char from[LG__FS_PATH], to[LG__FS_PATH];
    struct lg__fs_job *next;
} lg__fs_job;

struct lg_files {
    int flags, result;
    char dir[LG__FS_PATH];          /* the folder of the column being worked in */
    char root[LG__FS_PATH];         /* where the columns begin: the place that was chosen */
    char picked[LG__FS_PICKED][LG__FS_NAME];
    int npicked;                    /* names in dir; the last one is the one shown on the right */
    char back[32][LG__FS_PATH], forward[32][LG__FS_PATH];
    int nback, nforward;
    lg__fs_list list[LG__FS_CACHE];
    int clock;
    lg__fs_place place[LG__FS_PLACES];
    int nplaces;
    int hidden, columns, sort, reverse;
    char search[96], typed[LG__FS_NAME], address[LG__FS_PATH], message[200];
    int ask, editing_address, typing, want_menu;
    char held[LG__FS_PICKED][LG__FS_PATH];
    int nheld, cut;
    lg__fs_job *jobs;
    FILE *in, *out;                 /* the file being copied now */
    char preview_of[LG__FS_PATH], preview[1600];
    int preview_items;
    char result_path[LG__FS_PATH];
    double click_time;
    char click_path[LG__FS_PATH];
    /* dragging items onto a folder to move them */
    char drag[LG__FS_PATH], drop[LG__FS_PATH];
    float drag_x, drag_y;
    int dragging;
    char save_name[LG__FS_NAME];
    int replace;                    /* the name exists: a second press replaces it */
};

static const char *(*lg__fs_translate)(const char *english);
static const char *lg__fs_t(const char *english) {
    const char *s = lg__fs_translate ? lg__fs_translate(english) : 0;
    return s ? s : english;
}
LGDEF void lg_files_translate(const char *(*translate)(const char *english)) { lg__fs_translate = translate; }

/* ---- paths ---- */

static void lg__fs_copy(char *to, const char *from, size_t cap) {
    size_t n = strlen(from);
    if (n >= cap) n = cap - 1;
    memmove(to, from, n);
    to[n] = 0;
}
static int lg__fs_join(char *out, const char *dir, const char *name) {
    size_t n = strlen(dir), m = strlen(name);
    int slash = n && dir[n - 1] != '/' && dir[n - 1] != LG__FS_SEP;
    if (n + (size_t)slash + m >= LG__FS_PATH) { out[0] = 0; return 0; }
    memmove(out, dir, n);
    if (slash) out[n++] = LG__FS_SEP;
    memcpy(out + n, name, m + 1);
    return 1;
}
static const char *lg__fs_base(const char *path) {
    const char *p = path, *last = path;
    for (; *p; p++) if ((*p == '/' || *p == LG__FS_SEP) && p[1]) last = p + 1;
    return last;
}
static void lg__fs_parent(char *out, const char *path) {
    const char *base = lg__fs_base(path);
    size_t n = (size_t)(base - path);
    if (!n) { lg__fs_copy(out, path, LG__FS_PATH); return; }
    if (n > 1 && !(n == 3 && path[1] == ':')) n--;      /* keep "/" and "C:\" */
    if (n >= LG__FS_PATH) n = LG__FS_PATH - 1;
    memmove(out, path, n);
    out[n] = 0;
}

/* ---- the file system ---- */

#ifdef _WIN32
static void lg__fs_wide(const char *s, WCHAR *w, int cap) {
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, cap)) w[0] = 0;
}
static void lg__fs_utf8(const WCHAR *w, char *s, int cap) {
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, s, cap, 0, 0)) s[0] = 0;
}
static double lg__fs_unix_time(FILETIME t) {
    double v = (double)t.dwHighDateTime * 4294967296.0 + (double)t.dwLowDateTime;
    return v / 10000000.0 - 11644473600.0;
}
static int lg__fs_stat(const char *path, lg__fs_entry *e) {
    WCHAR w[LG__FS_PATH];
    WIN32_FILE_ATTRIBUTE_DATA a;
    lg__fs_wide(path, w, LG__FS_PATH);
    if (!GetFileAttributesExW(w, GetFileExInfoStandard, &a)) return 0;
    memset(e, 0, sizeof *e);
    lg__fs_copy(e->name, lg__fs_base(path), sizeof e->name);
    e->dir = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    e->hidden = (a.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
    e->link = (a.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    e->size = (double)a.nFileSizeHigh * 4294967296.0 + (double)a.nFileSizeLow;
    e->when = lg__fs_unix_time(a.ftLastWriteTime);
    return 1;
}
static FILE *lg__fs_fopen(const char *path, const char *mode) {
    WCHAR w[LG__FS_PATH], m[8];
    lg__fs_wide(path, w, LG__FS_PATH);
    lg__fs_wide(mode, m, 8);
    return _wfopen(w, m);
}
static int lg__fs_mkdir(const char *path) {
    WCHAR w[LG__FS_PATH];
    lg__fs_wide(path, w, LG__FS_PATH);
    return CreateDirectoryW(w, 0) != 0;
}
static int lg__fs_move(const char *from, const char *to) {
    WCHAR a[LG__FS_PATH], b[LG__FS_PATH];
    lg__fs_wide(from, a, LG__FS_PATH);
    lg__fs_wide(to, b, LG__FS_PATH);
    return MoveFileW(a, b) != 0;
}
#else
static int lg__fs_stat(const char *path, lg__fs_entry *e) {
    struct stat st, own;
    const char *base = lg__fs_base(path);
    if (lstat(path, &own) != 0) return 0;
    st = own;
    memset(e, 0, sizeof *e);
    e->link = S_ISLNK(own.st_mode) != 0;
    if (e->link && stat(path, &st) != 0) st = own;
    lg__fs_copy(e->name, base, sizeof e->name);
    e->dir = S_ISDIR(st.st_mode) != 0;
    e->hidden = base[0] == '.';
    e->size = (double)st.st_size;
    e->when = (double)st.st_mtime;
    e->mode = (unsigned int)st.st_mode & 0777u;
    return 1;
}
static FILE *lg__fs_fopen(const char *path, const char *mode) { return fopen(path, mode); }
static int lg__fs_mkdir(const char *path) { return mkdir(path, 0777) == 0; }
static int lg__fs_move(const char *from, const char *to) {
    lg__fs_entry e;
    if (lg__fs_stat(to, &e)) return 0;          /* never over something */
    return rename(from, to) == 0;
}
#endif

static int lg__fs_exists(const char *path) {
    lg__fs_entry e;
    return lg__fs_stat(path, &e);
}
/* the folder and any missing ones above it */
static void lg__fs_mkdirs(const char *path) {
    char part[LG__FS_PATH];
    size_t i, n = strlen(path);
    if (n >= sizeof part) return;
    for (i = 1; i <= n; i++)
        if (!path[i] || path[i] == '/' || path[i] == LG__FS_SEP) {
            memcpy(part, path, i);
            part[i] = 0;
            if (!lg__fs_exists(part)) lg__fs_mkdir(part);
        }
}
static void lg__fs_escaped(FILE *io, const char *p) {
    static const char digits[] = "0123456789ABCDEF";
    for (; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= ' ' || c == '%' || c >= 127) { fputc('%', io); fputc(digits[c >> 4], io); fputc(digits[c & 15], io); }
        else fputc(c, io);
    }
}
static void lg__fs_add(lg__fs_list *l, const lg__fs_entry *e) {
    if (l->n >= l->cap) {
        int cap = l->cap ? l->cap * 2 : 64;
        lg__fs_entry *more = (lg__fs_entry *)LOGUIA_REALLOC(l->e, (size_t)cap * sizeof *more);
        if (!more) return;
        l->e = more;
        l->cap = cap;
    }
    l->e[l->n++] = *e;
}
static void lg__fs_read(lg__fs_list *l) {
    char full[LG__FS_PATH];
    lg__fs_entry e;
    l->n = 0;
    l->failed = 0;
#ifdef _WIN32
    {
        WCHAR w[LG__FS_PATH];
        WIN32_FIND_DATAW found;
        HANDLE h;
        char name[LG__FS_NAME];
        if (!lg__fs_join(full, l->path, "*")) { l->failed = 1; return; }
        lg__fs_wide(full, w, LG__FS_PATH);
        h = FindFirstFileW(w, &found);
        if (h == INVALID_HANDLE_VALUE) { l->failed = 1; return; }
        do {
            lg__fs_utf8(found.cFileName, name, sizeof name);
            if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
            if (lg__fs_join(full, l->path, name) && lg__fs_stat(full, &e)) lg__fs_add(l, &e);
        } while (FindNextFileW(h, &found));
        FindClose(h);
    }
#else
    {
        DIR *d = opendir(l->path);
        struct dirent *item;
        if (!d) { l->failed = 1; return; }
        while ((item = readdir(d)) != 0) {
            if (!strcmp(item->d_name, ".") || !strcmp(item->d_name, "..")) continue;
            if (lg__fs_join(full, l->path, item->d_name) && lg__fs_stat(full, &e)) lg__fs_add(l, &e);
        }
        closedir(d);
    }
#endif
}

/* ---- order ---- */

static int lg__fs_lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int lg__fs_compare_names(const char *a, const char *b) {
    for (;; a++, b++) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {     /* "file9" before "file10" */
            unsigned long x = 0, y = 0;
            while (*a >= '0' && *a <= '9') x = x * 10 + (unsigned long)(*a++ - '0');
            while (*b >= '0' && *b <= '9') y = y * 10 + (unsigned long)(*b++ - '0');
            if (x != y) return x < y ? -1 : 1;
            a--; b--;
            continue;
        }
        if (lg__fs_lower((unsigned char)*a) != lg__fs_lower((unsigned char)*b))
            return lg__fs_lower((unsigned char)*a) < lg__fs_lower((unsigned char)*b) ? -1 : 1;
        if (!*a) return 0;
    }
}
static int lg__fs_how, lg__fs_backwards;
static int lg__fs_compare(const void *pa, const void *pb) {
    const lg__fs_entry *a = (const lg__fs_entry *)pa, *b = (const lg__fs_entry *)pb;
    int r = 0;
    if (a->dir != b->dir) return a->dir ? -1 : 1;
    if (lg__fs_how == LG__FS_SORT_SIZE) r = a->size < b->size ? -1 : a->size > b->size;
    if (lg__fs_how == LG__FS_SORT_DATE) r = a->when < b->when ? -1 : a->when > b->when;
    if (!r) r = lg__fs_compare_names(a->name, b->name);
    return lg__fs_backwards ? -r : r;
}
static void lg__fs_sort(lg_files *f, lg__fs_list *l) {
    lg__fs_how = f->sort;
    lg__fs_backwards = f->reverse;
    if (l->n) qsort(l->e, (size_t)l->n, sizeof *l->e, lg__fs_compare);
}
static lg__fs_list *lg__fs_get(lg_files *f, const char *path) {
    int i, oldest = 0;
    lg__fs_list *l;
    for (i = 0; i < LG__FS_CACHE; i++) {
        if (f->list[i].used && !strcmp(f->list[i].path, path)) { f->list[i].used = ++f->clock; return &f->list[i]; }
        if (f->list[i].used < f->list[oldest].used) oldest = i;
    }
    l = &f->list[oldest];
    lg__fs_copy(l->path, path, sizeof l->path);
    l->used = ++f->clock;
    lg__fs_read(l);
    lg__fs_sort(f, l);
    return l;
}
static void lg__fs_forget(lg_files *f) {       /* something changed on disk: read again */
    int i;
    for (i = 0; i < LG__FS_CACHE; i++) f->list[i].used = 0;
    f->preview_of[0] = 0;
}
static int lg__fs_matches(const char *name, const char *search) {
    size_t i, j;
    if (!search[0]) return 1;
    for (i = 0; name[i]; i++) {
        for (j = 0; search[j] && name[i + j] && lg__fs_lower((unsigned char)name[i + j]) == lg__fs_lower((unsigned char)search[j]); j++) {}
        if (!search[j]) return 1;
    }
    return 0;
}
/* is it shown in the listing of `path`? The search only narrows the folder being worked in. */
static int lg__fs_visible(const lg_files *f, const char *path, const lg__fs_entry *e) {
    if (e->hidden && !f->hidden) return 0;
    if ((f->flags & LG_FILES_FOLDER) && !e->dir) return 0;
    return strcmp(path, f->dir) || lg__fs_matches(e->name, f->search);
}

/* ---- places ---- */

static void lg__fs_place_add(lg_files *f, int kind, const char *name, const char *path) {
    lg__fs_place *p;
    int i;
    if (f->nplaces >= LG__FS_PLACES) return;
    for (i = 0; i < f->nplaces; i++) if (f->place[i].kind == kind && !strcmp(f->place[i].path, path)) return;
    p = &f->place[f->nplaces++];
    memset(p, 0, sizeof *p);
    p->kind = kind;
    lg__fs_copy(p->name, name, sizeof p->name);
    lg__fs_copy(p->path, path, sizeof p->path);
}
static const char *lg__fs_home(void) {
#ifdef _WIN32
    const char *h = getenv("USERPROFILE");
    return h ? h : "C:\\";
#else
    const char *h = getenv("HOME");
    return h && h[0] ? h : "/";
#endif
}
/* where the system keeps pinned folders: the list GTK file managers share, where there is one */
static void lg__fs_pin_file(char *out) {
#if defined(_WIN32) || defined(__APPLE__)
    lg__fs_join(out, lg__fs_home(), ".loguia_pins");
#else
    lg__fs_join(out, lg__fs_home(), ".config/gtk-3.0/bookmarks");
#endif
}
static int lg__fs_hex(int c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
/* "file:///a%20b Label" -> path and label; 0 for places that are not files */
static int lg__fs_pin_line(const char *line, char *path, char *label) {
    int n = 0;
    const char *p = line;
    if (strncmp(p, "file://", 7)) return 0;
    for (p += 7; *p && *p != ' ' && *p != '\n' && *p != '\r' && n < LG__FS_PATH - 1; p++) {
        if (*p == '%' && lg__fs_hex((unsigned char)p[1]) >= 0 && lg__fs_hex((unsigned char)p[2]) >= 0) {
            path[n++] = (char)(lg__fs_hex((unsigned char)p[1]) * 16 + lg__fs_hex((unsigned char)p[2]));
            p += 2;
        } else path[n++] = *p;
    }
    path[n] = 0;
    n = 0;
    if (*p == ' ') for (p++; *p && *p != '\n' && *p != '\r' && n < 95; p++) label[n++] = *p;
    label[n] = 0;
    if (!label[0]) lg__fs_copy(label, lg__fs_base(path), 96);
    return path[0] != 0;
}
static void lg__fs_space(lg__fs_place *p) {
#ifdef _WIN32
    WCHAR w[LG__FS_PATH];
    ULARGE_INTEGER avail, total, free_bytes;
    lg__fs_wide(p->path, w, LG__FS_PATH);
    if (GetDiskFreeSpaceExW(w, &avail, &total, &free_bytes)) {
        p->free = (double)avail.QuadPart;
        p->total = (double)total.QuadPart;
    }
#else
    struct statvfs v;
    if (statvfs(p->path, &v) == 0) {
        p->free = (double)v.f_bavail * (double)v.f_frsize;
        p->total = (double)v.f_blocks * (double)v.f_frsize;
    }
#endif
}
static void lg__fs_places(lg_files *f) {
    static const char *const usual[6] = { "Desktop", "Documents", "Downloads", "Pictures", "Music", "Videos" };
    const char *home = lg__fs_home();
    char path[LG__FS_PATH], line[LG__FS_PATH], label[96], target[LG__FS_PATH];
    FILE *in;
    int i, found_usual = 0;
    f->nplaces = 0;
    lg__fs_place_add(f, LG__FS_FAVOURITE, "Home", home);
#if !defined(_WIN32) && !defined(__APPLE__)
    /* the folders the desktop made, under whatever names this language gave them */
    if (lg__fs_join(path, home, ".config/user-dirs.dirs") && (in = fopen(path, "r")) != 0) {
        while (fgets(line, sizeof line, in)) {
            char *from = strchr(line, '"'), *to = from ? strchr(from + 1, '"') : 0;
            if (line[0] == '#' || !to) continue;
            *to = 0;
            if (!strncmp(from + 1, "$HOME/", 6)) { if (!lg__fs_join(target, home, from + 7)) continue; }
            else lg__fs_copy(target, from + 1, sizeof target);
            if (strcmp(target, home) && strcmp(from + 1, "$HOME/") && lg__fs_exists(target)) {
                lg__fs_place_add(f, LG__FS_FAVOURITE, lg__fs_base(target), target);
                found_usual = 1;
            }
        }
        fclose(in);
    }
#endif
    for (i = 0; i < 6 && !found_usual; i++)
        if (lg__fs_join(path, home, usual[i]) && lg__fs_exists(path)) lg__fs_place_add(f, LG__FS_FAVOURITE, usual[i], path);

    lg__fs_pin_file(path);
    if ((in = lg__fs_fopen(path, "r")) != 0) {
        while (fgets(line, sizeof line, in))
            if (lg__fs_pin_line(line, target, label) && lg__fs_exists(target)) lg__fs_place_add(f, LG__FS_PINNED, label, target);
        fclose(in);
    }
#ifdef _WIN32
    {
        DWORD drives = GetLogicalDrives();
        for (i = 0; i < 26; i++) {
            char root[4], name[8];
            WCHAR w[8];
            UINT kind;
            if (!(drives & (1u << i))) continue;
            root[0] = (char)('A' + i); root[1] = ':'; root[2] = '\\'; root[3] = 0;
            lg__fs_wide(root, w, 8);
            kind = GetDriveTypeW(w);
            snprintf(name, sizeof name, "%c:", 'A' + i);
            lg__fs_place_add(f, kind == DRIVE_REMOTE ? LG__FS_NETWORK : LG__FS_DEVICE, name, root);
        }
    }
#else
    lg__fs_place_add(f, LG__FS_DEVICE, "Computer", "/");
#ifdef __APPLE__
    {
        lg__fs_list volumes;
        memset(&volumes, 0, sizeof volumes);
        lg__fs_copy(volumes.path, "/Volumes", sizeof volumes.path);
        lg__fs_read(&volumes);
        for (i = 0; i < volumes.n; i++)
            if (volumes.e[i].dir && !volumes.e[i].link && lg__fs_join(path, "/Volumes", volumes.e[i].name))
                lg__fs_place_add(f, LG__FS_DEVICE, volumes.e[i].name, path);
        LOGUIA_FREE(volumes.e);
    }
#else
    if ((in = fopen("/proc/mounts", "r")) != 0) {
        while (fgets(line, sizeof line, in)) {
            char *device = line, *mount, *type, *end, *r, *w;
            int network;
            if (!(mount = strchr(device, ' '))) continue;
            *mount++ = 0;
            if (!(type = strchr(mount, ' '))) continue;
            *type++ = 0;
            if (!(end = strchr(type, ' '))) continue;
            *end = 0;
            for (r = w = mount; *r; w++) {          /* spaces are written \040 */
                if (r[0] == '\\' && r[1] >= '0' && r[1] <= '3' && r[2] && r[3]) {
                    *w = (char)((r[1] - '0') * 64 + (r[2] - '0') * 8 + (r[3] - '0'));
                    r += 4;
                } else *w = *r++;
            }
            *w = 0;
            network = !strncmp(type, "nfs", 3) || !strcmp(type, "cifs") || !strcmp(type, "smb3") ||
                      !strcmp(type, "fuse.sshfs") || !strcmp(type, "fuse.rclone");
            if (network) { lg__fs_place_add(f, LG__FS_NETWORK, lg__fs_base(mount), mount); continue; }
            if (strncmp(device, "/dev/", 5) || !strncmp(device, "/dev/loop", 9) || !strcmp(mount, "/")) continue;
            if (!strncmp(mount, "/boot", 5) || !strncmp(mount, "/nix", 4) || !strncmp(mount, "/var", 4) ||
                !strncmp(mount, "/snap", 5) || !strcmp(mount, "/home")) continue;
            lg__fs_place_add(f, LG__FS_DEVICE, lg__fs_base(mount), mount);
        }
        fclose(in);
    }
    {   /* what the desktop connected to over the network (smb, sftp, ...) */
        const char *run = getenv("XDG_RUNTIME_DIR");
        if (run && lg__fs_join(path, run, "gvfs")) {
            lg__fs_list mounts;
            memset(&mounts, 0, sizeof mounts);
            lg__fs_copy(mounts.path, path, sizeof mounts.path);
            lg__fs_read(&mounts);
            for (i = 0; i < mounts.n; i++)
                if (lg__fs_join(target, path, mounts.e[i].name)) lg__fs_place_add(f, LG__FS_NETWORK, mounts.e[i].name, target);
            LOGUIA_FREE(mounts.e);
        }
    }
#endif
#endif
    for (i = 0; i < f->nplaces; i++) if (f->place[i].kind == LG__FS_DEVICE) lg__fs_space(&f->place[i]);
}
static int lg__fs_pinned(const lg_files *f, const char *path) {
    int i;
    for (i = 0; i < f->nplaces; i++) if (f->place[i].kind == LG__FS_PINNED && !strcmp(f->place[i].path, path)) return 1;
    return 0;
}
/* adds or removes one line of the pinned list, leaving the others as they are */
static void lg__fs_pin(lg_files *f, const char *path, int on) {
    char file[LG__FS_PATH], line[LG__FS_PATH], target[LG__FS_PATH], label[96], parent[LG__FS_PATH];
    char *old = 0;
    size_t n = 0, cap = 0;
    FILE *io;
    lg__fs_pin_file(file);
    if ((io = lg__fs_fopen(file, "r")) != 0) {
        while (fgets(line, sizeof line, io)) {
            size_t len = strlen(line);
            if (!on && lg__fs_pin_line(line, target, label) && !strcmp(target, path)) continue;
            if (n + len + 2 > cap) {
                char *more = (char *)LOGUIA_REALLOC(old, (cap = (n + len) * 2 + 256));
                if (!more) { fclose(io); LOGUIA_FREE(old); return; }
                old = more;
            }
            memcpy(old + n, line, len);
            n += len;
        }
        fclose(io);
    }
    lg__fs_parent(parent, file);
    lg__fs_mkdirs(parent);
    if ((io = lg__fs_fopen(file, "w")) != 0) {
        if (n) { fwrite(old, 1, n, io); if (old[n - 1] != '\n') fputc('\n', io); }
        if (on) {
            fputs("file://", io);
            lg__fs_escaped(io, path);
            fputc('\n', io);
        }
        fclose(io);
    } else lg__fs_copy(f->message, "The pinned list cannot be written.", sizeof f->message);
    LOGUIA_FREE(old);
    lg__fs_places(f);
}

/* ---- moving around ---- */

static void lg__fs_enter(lg_files *f, const char *path) {
    lg__fs_copy(f->dir, path, sizeof f->dir);
    f->npicked = 0;
    f->search[0] = 0;
    f->message[0] = 0;
    f->ask = LG__FS_ASK_NOTHING;
    f->editing_address = 0;
}
static void lg__fs_go(lg_files *f, const char *path) {
    char target[LG__FS_PATH];
    lg__fs_entry e;
    lg__fs_copy(target, path, sizeof target);
    if (!lg__fs_stat(target, &e) || !e.dir) { lg__fs_copy(f->message, "There is no such folder.", sizeof f->message); return; }
    if (!strcmp(target, f->dir)) return;
    if (f->nback == 32) { memmove(f->back[0], f->back[1], 31 * sizeof f->back[0]); f->nback--; }
    lg__fs_copy(f->back[f->nback++], f->dir, LG__FS_PATH);
    f->nforward = 0;
    lg__fs_enter(f, target);
}
static void lg__fs_history(lg_files *f, int forward) {
    if (forward ? !f->nforward : !f->nback) return;
    if (forward) { if (f->nback < 32) lg__fs_copy(f->back[f->nback++], f->dir, LG__FS_PATH); lg__fs_enter(f, f->forward[--f->nforward]); }
    else { if (f->nforward < 32) lg__fs_copy(f->forward[f->nforward++], f->dir, LG__FS_PATH); lg__fs_enter(f, f->back[--f->nback]); }
}
static void lg__fs_up(lg_files *f) {
    char parent[LG__FS_PATH], child[LG__FS_NAME];
    lg__fs_parent(parent, f->dir);
    if (!strcmp(parent, f->dir)) return;
    lg__fs_copy(child, lg__fs_base(f->dir), sizeof child);
    lg__fs_go(f, parent);
    lg__fs_copy(f->picked[0], child, LG__FS_NAME);
    f->npicked = 1;
}
static int lg__fs_is_picked(const lg_files *f, const char *name) {
    int i;
    for (i = 0; i < f->npicked; i++) if (!strcmp(f->picked[i], name)) return 1;
    return 0;
}
static void lg__fs_pick(lg_files *f, const char *name, int add) {
    if (f->flags & LG_FILES_SAVE) {          /* picking a file offers its name */
        char full[LG__FS_PATH];
        lg__fs_entry e;
        if (lg__fs_join(full, f->dir, name) && lg__fs_stat(full, &e) && !e.dir) { lg__fs_copy(f->save_name, name, sizeof f->save_name); f->replace = 0; }
    }
    int i;
    if (!add) f->npicked = 0;
    for (i = 0; i < f->npicked; i++)
        if (!strcmp(f->picked[i], name)) {          /* Ctrl click again: let go of it */
            memmove(f->picked[i], f->picked[i + 1], (size_t)(f->npicked - i - 1) * sizeof f->picked[0]);
            f->npicked--;
            return;
        }
    if (f->npicked < LG__FS_PICKED) lg__fs_copy(f->picked[f->npicked++], name, LG__FS_NAME);
}
/* the one the right panel is about: the last picked, or the folder itself */
static void lg__fs_focus_path(const lg_files *f, char *out) {
    if (f->npicked) lg__fs_join(out, f->dir, f->picked[f->npicked - 1]);
    else lg__fs_copy(out, f->dir, LG__FS_PATH);
}
static void lg__fs_save(lg_files *f) {
    char path[LG__FS_PATH];
    lg__fs_entry e;
    if (!f->save_name[0] || strchr(f->save_name, '/') || strchr(f->save_name, LG__FS_SEP) || !strcmp(f->save_name, ".") || !strcmp(f->save_name, "..")) {
        lg__fs_copy(f->message, "That is not a name.", sizeof f->message);
        return;
    }
    if (!lg__fs_join(path, f->dir, f->save_name)) return;
    if (lg__fs_stat(path, &e)) {
        if (e.dir) { lg__fs_go(f, path); return; }
        if (!f->replace) { f->replace = 1; return; }
    }
    f->result = 1;
}
static void lg__fs_choose(lg_files *f) {
    if (f->flags & LG_FILES_SAVE) {          /* Enter or a double click: a folder opens, else save */
        char path[LG__FS_PATH];
        lg__fs_entry e;
        if (f->npicked == 1 && lg__fs_join(path, f->dir, f->picked[0]) && lg__fs_stat(path, &e) && e.dir) lg__fs_go(f, path);
        else lg__fs_save(f);
        return;
    }
    char path[LG__FS_PATH];
    lg__fs_entry e;
    lg__fs_focus_path(f, path);
    if (f->flags & LG_FILES_FOLDER) { f->result = 1; return; }
    if (!f->npicked || !lg__fs_stat(path, &e)) return;
    if (e.dir) lg__fs_go(f, path);
    else f->result = 1;
}

/* ---- changing things ---- */

static void lg__fs_trash(lg_files *f, const char *path) {
#ifdef _WIN32
    WCHAR w[LG__FS_PATH + 1];
    SHFILEOPSTRUCTW op;
    int n;
    lg__fs_wide(path, w, LG__FS_PATH);
    n = (int)wcslen(w);
    w[n + 1] = 0;                                   /* a list that ends with two zeros */
    memset(&op, 0, sizeof op);
    op.wFunc = FO_DELETE;
    op.pFrom = w;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    if (SHFileOperationW(&op)) lg__fs_copy(f->message, "Could not move it to the Recycle Bin.", sizeof f->message);
#else
    char base[LG__FS_PATH], files[LG__FS_PATH], info[LG__FS_PATH], to[LG__FS_PATH], note[LG__FS_PATH], name[LG__FS_NAME];
    int i;
#ifdef __APPLE__
    if (!lg__fs_join(files, lg__fs_home(), ".Trash")) return;
    base[0] = info[0] = 0;
#else
    /* the trash every Linux and BSD desktop shows (the freedesktop.org one) */
    const char *data = getenv("XDG_DATA_HOME");
    if (data && data[0]) lg__fs_join(base, data, "Trash");
    else lg__fs_join(base, lg__fs_home(), ".local/share/Trash");
    lg__fs_join(files, base, "files");
    lg__fs_join(info, base, "info");
    lg__fs_mkdirs(info);
#endif
    lg__fs_mkdirs(files);
    lg__fs_copy(name, lg__fs_base(path), sizeof name);
    for (i = 2; i < 1000; i++) {
        if (!lg__fs_join(to, files, name)) return;
        if (!lg__fs_exists(to)) break;
        snprintf(name, sizeof name, "%.200s.%d", lg__fs_base(path), i);
    }
    if (rename(path, to) != 0) {
        lg__fs_copy(f->message, errno == EXDEV ? "It is on another disk, so it cannot go to the trash. Nothing was deleted."
                                               : "Could not move it to the trash.", sizeof f->message);
        return;
    }
#ifndef __APPLE__
    if (lg__fs_join(note, info, name) && strlen(note) + 11 < sizeof note) {
        FILE *out;
        time_t now = time(0);
        struct tm *t = localtime(&now);
        strcat(note, ".trashinfo");
        if ((out = fopen(note, "w")) != 0) {
            fputs("[Trash Info]\nPath=", out);
            lg__fs_escaped(out, path);
            fprintf(out, "\nDeletionDate=%04d-%02d-%02dT%02d:%02d:%02d\n",
                    t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
            fclose(out);
        }
    }
#else
    (void)note;
#endif
#endif
}
static void lg__fs_queue(lg_files *f, const char *from, const char *to) {
    lg__fs_job *j = (lg__fs_job *)LOGUIA_MALLOC(sizeof *j);
    if (!j) return;
    lg__fs_copy(j->from, from, sizeof j->from);
    lg__fs_copy(j->to, to, sizeof j->to);
    j->next = f->jobs;
    f->jobs = j;
}
/* a name in dir that nothing has yet: "photo.png", "photo (2).png", ... */
static int lg__fs_free_name(char *out, const char *dir, const char *name) {
    const char *dot = strrchr(name, '.');
    char other[LG__FS_NAME];
    int i, stem = dot && dot != name ? (int)(dot - name) : (int)strlen(name);
    if (!lg__fs_join(out, dir, name)) return 0;
    for (i = 2; lg__fs_exists(out) && i < 1000; i++) {
        snprintf(other, sizeof other, "%.*s (%d)%s", stem > 200 ? 200 : stem, name, i, dot && dot != name ? dot : "");
        if (!lg__fs_join(out, dir, other)) return 0;
    }
    return !lg__fs_exists(out);
}
static void lg__fs_paste(lg_files *f) {
    char to[LG__FS_PATH];
    int i;
    for (i = 0; i < f->nheld; i++) {
        size_t n = strlen(f->held[i]);
        if (!strncmp(f->dir, f->held[i], n) && (f->dir[n] == 0 || f->dir[n] == LG__FS_SEP)) {
            lg__fs_copy(f->message, "A folder cannot be put into itself.", sizeof f->message);
            continue;
        }
        if (!lg__fs_free_name(to, f->dir, lg__fs_base(f->held[i]))) continue;
        if (f->cut) {
            if (!lg__fs_move(f->held[i], to)) lg__fs_copy(f->message, "Could not move it here (another disk?).", sizeof f->message);
        } else lg__fs_queue(f, f->held[i], to);
    }
    if (f->cut) f->nheld = 0;
    lg__fs_forget(f);
}
/* a little of the copying each frame, so the program goes on answering */
static void lg__fs_work(lg_files *f) {
    static char block[65536];
    int steps;
    for (steps = 0; steps < 32; steps++) {
        if (f->in) {
            size_t n = fread(block, 1, sizeof block, f->in);
            if (n && fwrite(block, 1, n, f->out) != n) {
                lg__fs_copy(f->message, "Copying failed: the disk may be full.", sizeof f->message);
                n = 0;
            }
            if (!n) { fclose(f->in); fclose(f->out); f->in = f->out = 0; lg__fs_forget(f); }
        } else if (f->jobs) {
            lg__fs_job *j = f->jobs;
            lg__fs_entry e;
            f->jobs = j->next;
            if (!lg__fs_stat(j->from, &e) || lg__fs_exists(j->to)) {
                lg__fs_copy(f->message, "Something could not be copied.", sizeof f->message);
            } else if (e.dir && !e.link) {
                lg__fs_list inside;
                char from[LG__FS_PATH], to[LG__FS_PATH];
                int i;
                memset(&inside, 0, sizeof inside);
                lg__fs_copy(inside.path, j->from, sizeof inside.path);
                lg__fs_read(&inside);
                lg__fs_mkdir(j->to);
                for (i = 0; i < inside.n; i++)
                    if (lg__fs_join(from, j->from, inside.e[i].name) && lg__fs_join(to, j->to, inside.e[i].name)) lg__fs_queue(f, from, to);
                LOGUIA_FREE(inside.e);
                lg__fs_forget(f);
            } else if (!e.dir) {
                f->in = lg__fs_fopen(j->from, "rb");
                f->out = f->in ? lg__fs_fopen(j->to, "wb") : 0;
                if (f->in && !f->out) { fclose(f->in); f->in = 0; }
                if (!f->in) lg__fs_copy(f->message, "Something could not be copied.", sizeof f->message);
            }
            LOGUIA_FREE(j);
        } else return;
    }
    lg_request_frame();
}
static void lg__fs_hold(lg_files *f, int cut) {
    int i;
    f->nheld = 0;
    for (i = 0; i < f->npicked; i++) if (lg__fs_join(f->held[f->nheld], f->dir, f->picked[i])) f->nheld++;
    f->cut = cut;
    snprintf(f->message, sizeof f->message, "%d %s. Paste with Ctrl V.", f->nheld, cut ? "to move" : "to copy");
}

/* ---- drawing ---- */

static void lg__fs_words(float x, float y, float w, const char *s, unsigned int color) {
    char cut[LG__FS_NAME + 8];
    size_t n = strlen(s);
    if (w <= 0) return;
    if (n >= LG__FS_NAME) n = LG__FS_NAME - 1;
    memcpy(cut, s, n);
    cut[n] = 0;
    if (lg_text_width(cut) > w) {
        while (n > 0) {
            n--;
            while (n > 0 && ((unsigned char)cut[n] & 0xC0) == 0x80) n--;
            memcpy(cut + n, "...", 4);
            if (lg_text_width(cut) <= w) break;
        }
    }
    lg_draw_text(x, y, cut, color);
}
static unsigned int lg__fs_alpha(unsigned int c, float a) {
    return (c & 0xFFFFFF00u) | (unsigned int)((float)(c & 255u) * a);
}
static int lg__fs_over(float x, float y, float w, float h) {
    float mx, my;
    lg_mouse(&mx, &my);
    return mx >= x && my >= y && mx < x + w && my < y + h;
}
static const char *lg__fs_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    return dot && dot != name ? dot + 1 : "";
}
static int lg__fs_one_of(const char *ext, const char *list) {
    size_t n = strlen(ext);
    const char *p = list;
    if (!n) return 0;
    while (*p) {
        size_t m = strcspn(p, " ");
        size_t i;
        for (i = 0; i < n && i < m && lg__fs_lower((unsigned char)ext[i]) == p[i]; i++) {}
        if (i == n && n == m) return 1;
        p += m;
        while (*p == ' ') p++;
    }
    return 0;
}
static const char *lg__fs_kind(const lg__fs_entry *e, unsigned int *color) {
    const char *ext = lg__fs_ext(e->name);
    *color = 0;
    if (e->dir) return e->link ? "Link to a folder" : "Folder";
    if (lg__fs_one_of(ext, "png jpg jpeg gif webp bmp svg tif tiff ico avif heic")) { *color = 0x3fae6aff; return "Image"; }
    if (lg__fs_one_of(ext, "mp4 mkv webm mov avi m4v")) { *color = 0x9b6ad6ff; return "Video"; }
    if (lg__fs_one_of(ext, "mp3 flac ogg opus wav m4a aac")) { *color = 0xd66a9bff; return "Audio"; }
    if (lg__fs_one_of(ext, "zip tar gz xz zst bz2 7z rar")) { *color = 0xc89b3cff; return "Archive"; }
    if (lg__fs_one_of(ext, "c h cpp hpp rs go odin zig py js ts jsx tsx java kt rb php sh nix lua swift cs html css")) { *color = 0x4c8fd6ff; return "Source code"; }
    if (lg__fs_one_of(ext, "txt md log json yaml yml toml ini conf csv xml")) return "Text";
    if (lg__fs_one_of(ext, "pdf odt docx doc rtf")) { *color = 0xd65f4cff; return "Document"; }
    return e->mode & 0111u ? "Program" : "File";
}
static void lg__fs_icon(const lg__fs_entry *e, float x, float y, float s) {
    const lg_style *st = lg_get_style();
    unsigned int color, accent = st->colors[LG_COL_ACCENT];
    lg__fs_kind(e, &color);
    if (e->dir) {
        lg_draw_rounded(x, y + s * 0.1f, s * 0.45f, s * 0.3f, s * 0.08f, accent);
        lg_draw_rounded(x, y + s * 0.22f, s, s * 0.66f, s * 0.1f, accent);
        lg_draw_rect(x + s * 0.08f, y + s * 0.36f, s * 0.84f, s * 0.06f, lg__fs_alpha(0xFFFFFFFFu, 0.3f));
    } else {
        if (!color) color = st->colors[LG_COL_TEXT_DIM];
        lg_draw_rounded_outline(x + s * 0.14f, y + s * 0.04f, s * 0.72f, s * 0.92f, s * 0.1f, s > 30 ? 2.0f : 1.2f, color);
        lg_draw_rect(x + s * 0.28f, y + s * 0.38f, s * 0.44f, s * 0.07f, color);
        lg_draw_rect(x + s * 0.28f, y + s * 0.56f, s * 0.44f, s * 0.07f, color);
        lg_draw_rect(x + s * 0.28f, y + s * 0.74f, s * 0.28f, s * 0.07f, color);
    }
    if (e->link && !e->dir) lg_draw_rounded(x, y + s * 0.62f, s * 0.36f, s * 0.36f, s * 0.18f, accent);
}
static void lg__fs_size(double n, char *out, size_t cap) {
    static const char *const units[5] = { "B", "kB", "MB", "GB", "TB" };
    int u = 0;
    while (n >= 1000 && u < 4) { n /= 1000; u++; }
    snprintf(out, cap, u && n < 100 ? "%.1f %s" : "%.0f %s", n, units[u]);
}
static void lg__fs_when(double when, char *out, size_t cap) {
    time_t t = (time_t)when;
    struct tm *tm = localtime(&t);
    if (!tm || !strftime(out, cap, "%Y-%m-%d %H:%M", tm)) out[0] = 0;
}
/* a small flat button of our own; returns 1 when clicked */
static int lg__fs_button(const char *id, const char *text, float x, float y, float w, float h, int on, int enabled) {
    const lg_style *st = lg_get_style();
    int clicked = enabled ? lg_interact(id, x, y, w, h) : 0, over = enabled && lg__fs_over(x, y, w, h);
    float tw = lg_text_width(text);
    if (over) lg_set_mouse_cursor(LG_CURSOR_HAND);
    lg_draw_rounded(x, y, w, h, 8, on ? st->colors[LG_COL_SELECTED] : st->colors[over ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON]);
    lg_draw_text(x + (w - tw) / 2, y + (h - lg_line_height()) / 2, text,
                 lg__fs_alpha(st->colors[on ? LG_COL_SELECTED_TEXT : LG_COL_TEXT], enabled ? 1.0f : 0.35f));
    return clicked;
}
/* one row of a listing; handles clicking, double clicking and the menu */
static void lg__fs_row(lg_files *f, const char *path, const lg__fs_entry *e, int index, int details, int on_trail) {
    const lg_style *st = lg_get_style();
    float x, y, w = lg_available_width(), h = LG__FS_ROW, ty;
    char id[24], full[LG__FS_PATH];
    int here = !strcmp(path, f->dir), picked = here && lg__fs_is_picked(f, e->name), clicked, over;
    unsigned int text;
    lg_reserve(w, h, &x, &y);
    snprintf(id, sizeof id, "##row%d", index);
    clicked = lg_interact(id, x, y, w, h);
    over = lg__fs_over(x, y, w, h);
    if (over) lg_set_mouse_cursor(LG_CURSOR_HAND);
    if (picked) lg_draw_rounded(x, y, w, h, 6, st->colors[LG_COL_SELECTED]);
    else if (on_trail) lg_draw_rounded(x, y, w, h, 6, lg__fs_alpha(st->colors[LG_COL_SELECTED], 0.45f));
    else if (over) lg_draw_rounded(x, y, w, h, 6, st->colors[LG_COL_HOVER]);
    text = st->colors[picked ? LG_COL_SELECTED_TEXT : LG_COL_TEXT];
    if (e->hidden) text = lg__fs_alpha(text, 0.6f);
    ty = y + (h - lg_line_height()) / 2;
    if (!lg__fs_join(full, path, e->name)) return;
    if (over && lg_mouse_pressed(0)) {
        lg__fs_copy(f->drag, full, sizeof f->drag);
        lg_mouse(&f->drag_x, &f->drag_y);
        f->dragging = 0;
    }
    if (over && e->dir && f->dragging && strcmp(full, f->drag)) {
        lg__fs_copy(f->drop, full, sizeof f->drop);
        lg_draw_rounded_outline(x, y, w, h, 6, 1.5f, st->colors[LG_COL_ACCENT]);
    }
    lg__fs_icon(e, x + 6, y + 5, 16);
    if (details) {
        char size[32], when[32];
        float date_w = 130, size_w = 80;
        unsigned int dim = picked ? text : st->colors[LG_COL_TEXT_DIM];
        lg__fs_words(x + 30, ty, w - 40 - date_w - size_w, e->name, text);
        if (!e->dir) { lg__fs_size(e->size, size, sizeof size); lg__fs_words(x + w - date_w - size_w, ty, size_w - 8, size, dim); }
        lg__fs_when(e->when, when, sizeof when);
        lg__fs_words(x + w - date_w, ty, date_w - 4, when, dim);
    } else {
        lg__fs_words(x + 30, ty, w - (e->dir ? 46 : 36), e->name, text);
        if (e->dir) lg_draw_text(x + w - 12, ty, ">", lg__fs_alpha(text, 0.5f));
    }
    if (over && lg_mouse_pressed(1)) {
        if (!here) lg__fs_enter(f, path);
        if (!lg__fs_is_picked(f, e->name)) lg__fs_pick(f, e->name, 0);
        f->want_menu = 1;         /* opened outside the column, where the menu is drawn */
    }
    if (clicked) {
        int twice = !strcmp(f->click_path, full) && lg_time() - f->click_time < 0.4;
        lg__fs_copy(f->click_path, full, sizeof f->click_path);
        f->click_time = lg_time();
        f->message[0] = 0;
        if (!here) {
            if (f->nback < 32) lg__fs_copy(f->back[f->nback++], f->dir, LG__FS_PATH);
            lg__fs_enter(f, path);
        }
        lg__fs_pick(f, e->name, (f->flags & LG_FILES_MULTIPLE) && here && lg_key_down(LG_KEY_CTRL));
        if (twice) { if (e->dir) lg__fs_go(f, full); else lg__fs_choose(f); }
        lg_request_frame();
    }
}
static void lg__fs_listing(lg_files *f, const char *path, const char *trail, float w, float h, int details, int column) {
    const lg_style *st = lg_get_style();
    lg__fs_list *l = lg__fs_get(f, path);
    char name[24];
    int i, shown = 0;
    snprintf(name, sizeof name, "##column%d", column);
    lg_begin_panel(name, w, h, LG_WINDOW_NO_BACKGROUND);
    lg_push_id_str(path);
    for (i = 0; i < l->n; i++) {
        if (!lg__fs_visible(f, path, &l->e[i])) continue;
        lg__fs_row(f, path, &l->e[i], i, details, trail && !strcmp(trail, l->e[i].name));
        shown++;
        l = lg__fs_get(f, path);            /* a click may have read the disk again */
    }
    lg_pop_id();
    if (!shown) {
        float x, y;
        lg_reserve(lg_available_width(), 28, &x, &y);
        lg__fs_words(x + 8, y + 6, w - 16, lg__fs_t(l->failed ? "Cannot be opened" : f->search[0] ? "No match" : "Empty"), st->colors[LG_COL_TEXT_DIM]);
    }
    lg_end_panel();
}
static void lg__fs_sidebar(lg_files *f, float w, float h) {
    static const char *const heads[4] = { "FAVOURITES", "PINNED", "DEVICES", "NETWORK" };
    const lg_style *st = lg_get_style();
    int kind, i;
    lg_begin_panel("##places", w, h, LG_WINDOW_NO_BACKGROUND);
    for (kind = 0; kind < 4; kind++) {
        int any = 0;
        for (i = 0; i < f->nplaces; i++) {
            const lg__fs_place *p = &f->place[i];
            float x, y, rw = lg_available_width(), rh;
            int current = !strcmp(p->path, f->dir), clicked, over;
            lg__fs_entry look;
            char id[24];
            if (p->kind != kind) continue;
            if (!any) {
                lg_reserve(rw, lg_line_height() + 14, &x, &y);
                lg__fs_words(x + 6, y + 9, rw, lg__fs_t(heads[kind]), st->colors[LG_COL_TEXT_DIM]);
                any = 1;
            }
            rh = kind == LG__FS_DEVICE && p->total > 0 ? 38.0f : LG__FS_ROW;
            lg_reserve(rw, rh, &x, &y);
            snprintf(id, sizeof id, "##place%d", i);
            clicked = lg_interact(id, x, y, rw, rh);
            over = lg__fs_over(x, y, rw, rh);
            if (over) lg_set_mouse_cursor(LG_CURSOR_HAND);
            if (current) lg_draw_rounded(x, y, rw, rh, 6, st->colors[LG_COL_SELECTED]);
            else if (over) lg_draw_rounded(x, y, rw, rh, 6, st->colors[LG_COL_HOVER]);
            memset(&look, 0, sizeof look);
            look.dir = kind != LG__FS_DEVICE;
            if (kind == LG__FS_DEVICE) {
                lg_draw_rounded_outline(x + 6, y + 8, 16, 12, 3, 1.2f, st->colors[LG_COL_TEXT_DIM]);
                lg_draw_rect(x + 17, y + 14, 3, 3, st->colors[LG_COL_ACCENT]);
            } else lg__fs_icon(&look, x + 6, y + 5, 16);
            lg__fs_words(x + 28, y + (LG__FS_ROW - lg_line_height()) / 2, rw - 32, p->name,
                         st->colors[current ? LG_COL_SELECTED_TEXT : LG_COL_TEXT]);
            if (rh > LG__FS_ROW) {
                float full = rw - 36, used = (float)((p->total - p->free) / p->total);
                lg_draw_rounded(x + 28, y + 28, full, 4, 2, st->colors[LG_COL_FRAME]);
                lg_draw_rounded(x + 28, y + 28, full * (used < 0 ? 0 : used > 1 ? 1 : used), 4, 2, st->colors[LG_COL_ACCENT]);
                if (over) {
                    char a[32], b[32], tip[96];
                    lg__fs_size(p->free, a, sizeof a);
                    lg__fs_size(p->total, b, sizeof b);
                    snprintf(tip, sizeof tip, "%s free of %s", a, b);
                    lg_tooltip(tip);
                }
            }
            if (over && f->dragging) {
                lg__fs_copy(f->drop, p->path, sizeof f->drop);
                lg_draw_rounded_outline(x, y, rw, rh, 6, 1.5f, st->colors[LG_COL_ACCENT]);
            }
            if (clicked) { lg__fs_go(f, p->path); lg__fs_copy(f->root, f->dir, sizeof f->root); }
        }
    }
    lg_end_panel();
}
static void lg__fs_load_preview(lg_files *f, const char *path, const lg__fs_entry *e) {
    unsigned int color;
    const char *kind = lg__fs_kind(e, &color);
    if (!strcmp(f->preview_of, path)) return;
    lg__fs_copy(f->preview_of, path, sizeof f->preview_of);
    f->preview[0] = 0;
    f->preview_items = -1;
    if (e->dir) {
        lg__fs_list *l = lg__fs_get(f, path);
        f->preview_items = l->failed ? -1 : l->n;
    } else if (!strcmp(kind, "Text") || !strcmp(kind, "Source code") || !lg__fs_ext(e->name)[0]) {
        FILE *in = lg__fs_fopen(path, "rb");
        size_t n = in ? fread(f->preview, 1, sizeof f->preview - 1, in) : 0;
        if (in) fclose(in);
        f->preview[n] = 0;
        if (strlen(f->preview) != n) f->preview[0] = 0;             /* not text after all */
    }
}
static void lg__fs_fact(const char *label, const char *value, float w) {
    const lg_style *st = lg_get_style();
    float x, y;
    if (!value[0]) return;
    lg_reserve(w, 2 * lg_line_height() + 10, &x, &y);
    lg__fs_words(x, y, w, lg__fs_t(label), st->colors[LG_COL_TEXT_DIM]);
    lg__fs_words(x, y + lg_line_height() + 1, w, value, st->colors[LG_COL_TEXT]);
}
static void lg__fs_info(lg_files *f, float w, float h) {
    const lg_style *st = lg_get_style();
    char path[LG__FS_PATH], value[64], parent[LG__FS_PATH];
    lg__fs_entry e;
    unsigned int color;
    float x, y, inner;
    const char *kind;
    lg_begin_panel("##info", w, h, LG_WINDOW_NO_BACKGROUND);
    lg__fs_focus_path(f, path);
    inner = lg_available_width();
    if (lg__fs_stat(path, &e)) {
        lg__fs_load_preview(f, path, &e);
        kind = lg__fs_kind(&e, &color);
        lg_reserve(inner, 76, &x, &y);
        lg__fs_icon(&e, x + inner / 2 - 32, y + 6, 64);
        lg_reserve(inner, 26, &x, &y);
        {
            float tw = lg_text_width(e.name);
            lg__fs_words(x + (tw < inner ? (inner - tw) / 2 : 0), y + 4, inner, e.name, st->colors[LG_COL_TEXT]);
        }
        if (f->npicked > 1) {
            snprintf(value, sizeof value, "%d chosen", f->npicked);
            lg__fs_fact("Selection", value, inner);
        }
        lg__fs_fact("Kind", lg__fs_t(kind), inner);
        if (!e.dir) { lg__fs_size(e.size, value, sizeof value); lg__fs_fact("Size", value, inner); }
        else if (f->preview_items >= 0) { snprintf(value, sizeof value, "%d items", f->preview_items); lg__fs_fact("Contains", value, inner); }
        lg__fs_when(e.when, value, sizeof value);
        lg__fs_fact("Modified", value, inner);
#ifndef _WIN32
        snprintf(value, sizeof value, "%c%c%c %c%c%c %c%c%c",
                 e.mode & 0400u ? 'r' : '-', e.mode & 0200u ? 'w' : '-', e.mode & 0100u ? 'x' : '-',
                 e.mode & 040u ? 'r' : '-', e.mode & 020u ? 'w' : '-', e.mode & 010u ? 'x' : '-',
                 e.mode & 4u ? 'r' : '-', e.mode & 2u ? 'w' : '-', e.mode & 1u ? 'x' : '-');
        lg__fs_fact("Permissions", value, inner);
#endif
        lg__fs_parent(parent, path);
        lg__fs_fact("Where", parent, inner);
        if (f->preview[0]) {
            const char *p = f->preview;
            int line;
            lg_reserve(inner, 22, &x, &y);
            lg__fs_words(x, y + 4, inner, lg__fs_t("Preview"), st->colors[LG_COL_TEXT_DIM]);
            for (line = 0; line < 14 && *p; line++) {
                char one[96];
                size_t n = strcspn(p, "\n"), i, m = 0;
                for (i = 0; i < n && m < sizeof one - 2; i++) if ((unsigned char)p[i] >= ' ' || p[i] == '\t') one[m++] = p[i] == '\t' ? ' ' : p[i];
                one[m] = 0;
                lg_reserve(inner, lg_line_height() + 2, &x, &y);
                lg__fs_words(x, y, inner, one, st->colors[LG_COL_TEXT]);
                p += n + (p[n] == '\n');
            }
        }
    }
    lg_end_panel();
}
static void lg__fs_menu(lg_files *f) {
    char path[LG__FS_PATH];
    lg__fs_entry e;
    int one = f->npicked == 1, any = f->npicked > 0;
    if (f->want_menu) { lg_open_popup("##filemenu"); f->want_menu = 0; }
    if (!lg_begin_popup("##filemenu")) return;
    lg__fs_focus_path(f, path);
    if (!lg__fs_stat(path, &e)) memset(&e, 0, sizeof e);
    if (one && e.dir && lg_selectable(lg__fs_t("Open"), 0)) lg__fs_go(f, path);
    if (lg_selectable(lg__fs_t("New folder"), 0)) { f->ask = LG__FS_ASK_FOLDER; lg__fs_copy(f->typed, "New folder", sizeof f->typed); }
    if (one && lg_selectable(lg__fs_t("Rename"), 0)) { f->ask = LG__FS_ASK_RENAME; lg__fs_copy(f->typed, f->picked[0], sizeof f->typed); }
    if (any && lg_selectable(lg__fs_t("Copy"), 0)) lg__fs_hold(f, 0);
    if (any && lg_selectable(lg__fs_t("Cut"), 0)) lg__fs_hold(f, 1);
    if (f->nheld && lg_selectable(lg__fs_t("Paste"), 0)) lg__fs_paste(f);
    if (e.dir && lg_selectable(lg__fs_t(lg__fs_pinned(f, path) ? "Unpin" : "Pin to the sidebar"), 0)) lg__fs_pin(f, path, !lg__fs_pinned(f, path));
    if (lg_selectable(lg__fs_t("Copy path"), 0)) lg_copy_text(path);
    if (lg_selectable(lg__fs_t("Refresh"), 0)) { lg__fs_forget(f); lg__fs_places(f); }
    if (any && lg_selectable(lg__fs_t("Move to trash"), 0)) f->ask = LG__FS_ASK_TRASH;
    lg_end_popup();
}
static void lg__fs_answer(lg_files *f) {
    char from[LG__FS_PATH], to[LG__FS_PATH];
    int i;
    if (f->ask == LG__FS_ASK_TRASH) {
        for (i = 0; i < f->npicked; i++) if (lg__fs_join(from, f->dir, f->picked[i])) lg__fs_trash(f, from);
        f->npicked = 0;
    } else if (!f->typed[0] || strchr(f->typed, '/') || strchr(f->typed, LG__FS_SEP) || !strcmp(f->typed, ".") || !strcmp(f->typed, "..")) {
        lg__fs_copy(f->message, "That is not a name.", sizeof f->message);
        return;
    } else if (lg__fs_join(to, f->dir, f->typed)) {
        if (lg__fs_exists(to)) { lg__fs_copy(f->message, "Something here already has that name.", sizeof f->message); return; }
        if (f->ask == LG__FS_ASK_FOLDER) {
            if (!lg__fs_mkdir(to)) lg__fs_copy(f->message, "The folder could not be made.", sizeof f->message);
        } else if (!f->npicked || !lg__fs_join(from, f->dir, f->picked[0]) || !lg__fs_move(from, to))
            lg__fs_copy(f->message, "It could not be renamed.", sizeof f->message);
        lg__fs_pick(f, f->typed, 0);
    }
    f->ask = LG__FS_ASK_NOTHING;
    lg__fs_forget(f);
}
static void lg__fs_keys(lg_files *f) {
    lg__fs_list *l;
    char path[LG__FS_PATH];
    lg__fs_entry e;
    int step = 0, at = -1, i, first = -1, last = -1, next = -1, prev = -1;
    if (f->typing || f->ask || f->editing_address) return;
    if (lg_key_down(LG_KEY_CTRL)) {
        if (lg_key_pressed(LG_KEY_C) && f->npicked) lg__fs_hold(f, 0);
        if (lg_key_pressed(LG_KEY_X) && f->npicked) lg__fs_hold(f, 1);
        if (lg_key_pressed(LG_KEY_V) && f->nheld) lg__fs_paste(f);
        return;
    }
    if (lg_key_pressed(LG_KEY_ESCAPE)) f->result = -1;
    if (lg_key_pressed(LG_KEY_DELETE) && f->npicked) f->ask = LG__FS_ASK_TRASH;
    if (lg_key_pressed(LG_KEY_ENTER)) lg__fs_choose(f);
    if (lg_key_pressed(LG_KEY_BACKSPACE) || lg_key_pressed(LG_KEY_LEFT)) lg__fs_up(f);
    if (lg_key_pressed(LG_KEY_RIGHT) && f->npicked) {
        lg__fs_focus_path(f, path);
        if (lg__fs_stat(path, &e) && e.dir) lg__fs_go(f, path);
    }
    if (lg_key_pressed(LG_KEY_DOWN)) step = 1;
    if (lg_key_pressed(LG_KEY_UP)) step = -1;
    if (!step) return;
    l = lg__fs_get(f, f->dir);
    if (f->npicked) for (i = 0; i < l->n; i++) if (!strcmp(l->e[i].name, f->picked[f->npicked - 1])) at = i;
    for (i = 0; i < l->n; i++) {
        if (!lg__fs_visible(f, f->dir, &l->e[i])) continue;
        if (first < 0) first = i;
        last = i;
        if (i < at) prev = i;
        if (i > at && next < 0) next = i;
    }
    i = at < 0 ? (step > 0 ? first : last) : step > 0 ? (next < 0 ? at : next) : (prev < 0 ? at : prev);
    if (i >= 0) lg__fs_pick(f, l->e[i].name, 0);
}

/* Moves what was dragged (with the rest of the selection, if it is part of it) into a
   folder. Nothing is overwritten. */
static void lg__fs_move_into(lg_files *f, const char *from, const char *folder) {
    char to[LG__FS_PATH], parent[LG__FS_PATH];
    size_t n = strlen(from);
    if (!strncmp(folder, from, n) && (!folder[n] || folder[n] == LG__FS_SEP)) return;     /* into itself */
    lg__fs_parent(parent, from);
    if (!strcmp(parent, folder) || !lg__fs_join(to, folder, lg__fs_base(from))) return;
    if (lg__fs_exists(to)) lg__fs_copy(f->message, "Something there already has that name.", sizeof f->message);
    else if (!lg__fs_move(from, to)) lg__fs_copy(f->message, "It could not be moved.", sizeof f->message);
}
static void lg__fs_dragged(lg_files *f) {
    const lg_style *st = lg_get_style();
    float mx, my;
    if (!f->drag[0]) return;
    lg_mouse(&mx, &my);
    if (lg_mouse_down(0)) {
        if (!f->dragging && (mx - f->drag_x) * (mx - f->drag_x) + (my - f->drag_y) * (my - f->drag_y) > 36) f->dragging = 1;
        if (f->dragging) {
            const char *name = lg__fs_base(f->drag);
            float w = lg_text_width(name) + 20;
            lg_draw_rounded(mx + 12, my + 8, w, 26, 8, st->colors[LG_COL_SELECTED]);
            lg_draw_text(mx + 22, my + 8 + (26 - lg_line_height()) / 2, name, st->colors[LG_COL_SELECTED_TEXT]);
            lg_request_frame();
        }
    } else {
        if (f->dragging && f->drop[0]) {
            char parent[LG__FS_PATH], one[LG__FS_PATH];
            int i, together = 0;
            lg__fs_parent(parent, f->drag);
            if (!strcmp(parent, f->dir) && lg__fs_is_picked(f, lg__fs_base(f->drag))) together = 1;
            if (together) {
                for (i = 0; i < f->npicked; i++) if (lg__fs_join(one, f->dir, f->picked[i])) lg__fs_move_into(f, one, f->drop);
            } else lg__fs_move_into(f, f->drag, f->drop);
            f->npicked = 0;
            lg__fs_forget(f);
        }
        f->drag[0] = 0;
        f->dragging = 0;
    }
}

/* ---- the whole thing ---- */

LGDEF lg_files *lg_files_open(const char *folder, int flags) {
    lg_files *f = (lg_files *)LOGUIA_MALLOC(sizeof *f);
    lg__fs_entry e;
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->flags = flags;
    f->columns = 1;
    lg__fs_copy(f->dir, folder && folder[0] && lg__fs_stat(folder, &e) && e.dir ? folder : lg__fs_home(), sizeof f->dir);
    lg__fs_copy(f->root, f->dir, sizeof f->root);
    lg__fs_places(f);
    return f;
}
LGDEF void lg_files_go(lg_files *f, const char *folder) { if (f && folder) lg__fs_go(f, folder); }
LGDEF const char *lg_files_folder(const lg_files *f) { return f ? f->dir : ""; }
LGDEF int lg_files_count(const lg_files *f) {
    if (!f || f->result != 1) return 0;
    if (f->flags & LG_FILES_SAVE) return 1;
    return f->npicked ? f->npicked : (f->flags & LG_FILES_FOLDER) ? 1 : 0;
}
LGDEF const char *lg_files_path(lg_files *f, int i) {
    if (!f || i < 0 || i >= lg_files_count(f)) return "";
    if (f->flags & LG_FILES_SAVE) { lg__fs_join(f->result_path, f->dir, f->save_name); return f->result_path; }
    if (!f->npicked) return f->dir;
    lg__fs_join(f->result_path, f->dir, f->picked[i]);
    return f->result_path;
}
LGDEF void lg_files_set_name(lg_files *f, const char *name) { if (f && name) lg__fs_copy(f->save_name, name, sizeof f->save_name); }
LGDEF void lg_files_close(lg_files *f) {
    int i;
    if (!f) return;
    for (i = 0; i < LG__FS_CACHE; i++) LOGUIA_FREE(f->list[i].e);
    while (f->jobs) { lg__fs_job *j = f->jobs; f->jobs = j->next; LOGUIA_FREE(j); }
    if (f->in) fclose(f->in);
    if (f->out) fclose(f->out);
    LOGUIA_FREE(f);
}
LGDEF int lg_files_show(lg_files *f, float w, float h) {
    lg_style *st = lg_get_style();
    float x, y, side, info, main_w, top = 44, bottom, body, spacing_x, spacing_y, pad, bx, cx, cy, view_w = 150, search_w;
    float padding_y;
    int result, typing = 0;
    if (!f) return -1;
    lg_push_id_str("##lgfiles");
    spacing_x = st->spacing_x;
    spacing_y = st->spacing_y;
    pad = st->window_padding;
    st->spacing_x = 0;
    st->spacing_y = 0;
    st->window_padding = 6;
    padding_y = st->padding_y;
    if (lg_line_height() + 2 * st->padding_y > 30) st->padding_y = (30 - lg_line_height()) / 2;
    if (f->jobs || f->in) lg__fs_work(f);
    bottom = (f->flags & LG_FILES_SAVE) ? 86.0f : 46.0f;
    lg_reserve(w, h, &x, &y);
    side = w >= 560 ? 180.0f : 0;
    info = w >= 760 ? 220.0f : 0;
    main_w = w - side - info;
    body = h - top - bottom;

    /* back, forward, up, where we are, search, view */
    if (lg__fs_button("##back", "<", x, y + 6, 30, 30, 0, f->nback > 0)) lg__fs_history(f, 0);
    if (lg__fs_button("##forward", ">", x + 34, y + 6, 30, 30, 0, f->nforward > 0)) lg__fs_history(f, 1);
    if (lg__fs_button("##up", "^", x + 68, y + 6, 30, 30, 0, 1)) lg__fs_up(f);
    search_w = w > 640 ? 150.0f : 90.0f;
    bx = x + 106;
    {
        float bar = w - 106 - search_w - view_w - 16;
        if (f->editing_address) {
            lg_set_cursor(bx, y + 6 + (30 - lg_line_height() - 2 * st->padding_y) / 2);
            lg_set_next_width(bar);
            if (lg_input_text("##address", f->address, (int)sizeof f->address) & LG_INPUT_ENTER) lg__fs_go(f, f->address);
            if (lg_item_focused()) typing = 1;
            if (lg_key_pressed(LG_KEY_ESCAPE)) f->editing_address = 0;
        } else {
            /* the way here, one button a step: the last ones that fit */
            char parts[16][LG__FS_PATH];
            float widths[16], used = 0;
            int n = 0, i, from;
            lg__fs_copy(parts[0], f->dir, LG__FS_PATH);
            for (n = 1; n < 16; n++) {
                lg__fs_parent(parts[n], parts[n - 1]);
                if (!strcmp(parts[n], parts[n - 1])) break;
            }
            for (from = 0; from < n; from++) {
                float one = lg_text_width(lg__fs_base(parts[from])) + 18;
                widths[from] = one > 160 ? 160 : one < 24 ? 24 : one;
                if (used + widths[from] > bar - 34 && from) break;
                used += widths[from] + 2;
            }
            for (i = from - 1; i >= 0; i--) {
                char id[24];
                snprintf(id, sizeof id, "##crumb%d", i);
                lg_push_clip(bx, y + 6, widths[i], 30);
                if (lg__fs_button(id, lg__fs_base(parts[i]), bx, y + 6, widths[i], 30, i == 0, 1) && i) lg__fs_go(f, parts[i]);
                lg_pop_clip();
                bx += widths[i] + 2;
            }
            if (lg__fs_button("##type", "...", bx, y + 6, 28, 30, 0, 1)) {
                f->editing_address = 1;
                lg__fs_copy(f->address, f->dir, sizeof f->address);
            }
        }
    }
    lg_set_cursor(x + w - search_w - view_w - 8, y + 6 + (30 - lg_line_height() - 2 * st->padding_y) / 2);
    lg_set_next_width(search_w);
    lg_input_text_hint("##search", lg__fs_t("Search here"), f->search, (int)sizeof f->search);
    if (lg_item_focused()) typing = 1;
    if (lg__fs_button("##columns", lg__fs_t("Columns"), x + w - view_w, y + 6, 78, 30, f->columns, 1)) f->columns = 1;
    if (lg__fs_button("##list", lg__fs_t("List"), x + w - view_w + 80, y + 6, 70, 30, !f->columns, 1)) f->columns = 0;
    lg_draw_rect(x, y + top - 1, w, 1, st->colors[LG_COL_SEPARATOR]);

    if (side > 0) {
        lg_set_cursor(x, y + top);
        lg__fs_sidebar(f, side - 1, body);
        lg_draw_rect(x + side - 1, y + top, 1, body, st->colors[LG_COL_SEPARATOR]);
    }
    cx = x + side;
    cy = y + top;
    if (f->columns) {
        /* the folders on the way here, then what is inside the one that is picked */
        char chain[8][LG__FS_PATH], ahead[LG__FS_PATH];
        lg__fs_entry e;
        int most = (int)(main_w / 190), n = 1, i, has_ahead = 0;
        float cw;
        if (most < 1) most = 1;
        if (most > 6) most = 6;
        if (f->npicked == 1 && lg__fs_join(ahead, f->dir, f->picked[0]) && lg__fs_stat(ahead, &e) && e.dir) has_ahead = most > 1;
        {   /* gone above or beside the place the columns began at: begin here */
            size_t len = strlen(f->root);
            if (strncmp(f->dir, f->root, len) || (f->dir[len] && f->dir[len] != LG__FS_SEP && !(len && f->root[len - 1] == LG__FS_SEP)))
                lg__fs_copy(f->root, f->dir, sizeof f->root);
        }
        lg__fs_copy(chain[0], f->dir, LG__FS_PATH);
        while (n < most - has_ahead && strcmp(chain[n - 1], f->root)) {
            lg__fs_parent(chain[n], chain[n - 1]);
            if (!strcmp(chain[n], chain[n - 1])) break;
            n++;
        }
        cw = main_w / (float)most;
        for (i = n - 1; i >= 0; i--) {
            char column[LG__FS_PATH], trail[LG__FS_NAME];
            lg__fs_copy(column, chain[i], sizeof column);
            lg__fs_copy(trail, i ? lg__fs_base(chain[i - 1]) : "", sizeof trail);
            lg_set_cursor(cx, cy);
            lg__fs_listing(f, column, i ? trail : 0, cw - 1, body, 0, n - 1 - i);
            lg_draw_rect(cx + cw - 1, cy, 1, body, st->colors[LG_COL_SEPARATOR]);
            cx += cw;
        }
        if (has_ahead) {
            lg_set_cursor(cx, cy);
            lg__fs_listing(f, ahead, 0, cw - 1, body, 0, n);
        }
    } else {
        static const char *const heads[3] = { "Name", "Size", "Modified" };
        float widths[3], hx = cx + 6;
        int i;
        widths[1] = 80; widths[2] = 130; widths[0] = main_w - 12 - widths[1] - widths[2];
        for (i = 0; i < 3; i++) {
            char label[32], id[24];
            snprintf(label, sizeof label, "%s%s", lg__fs_t(heads[i]), f->sort == i ? (f->reverse ? "  v" : "  ^") : "");
            snprintf(id, sizeof id, "##sort%d", i);
            if (lg_interact(id, hx, cy, widths[i], 24)) {
                f->reverse = f->sort == i && !f->reverse;
                f->sort = i;
                lg__fs_forget(f);
            }
            lg__fs_words(hx + 6, cy + 5, widths[i] - 8, label, st->colors[LG_COL_TEXT_DIM]);
            hx += widths[i];
        }
        lg_set_cursor(cx, cy + 26);
        lg__fs_listing(f, f->dir, 0, main_w - 1, body - 26, 1, 7);
    }
    if (info > 0) {
        lg_draw_rect(x + w - info, y + top, 1, body, st->colors[LG_COL_SEPARATOR]);
        lg_set_cursor(x + w - info + 1, y + top);
        lg__fs_info(f, info - 1, body);
    }
    lg__fs_menu(f);

    /* the bottom row: a question, or the usual buttons */
    cy = y + h - bottom + 8;
    lg_draw_rect(x, y + h - bottom, w, 1, st->colors[LG_COL_SEPARATOR]);
    if (f->flags & LG_FILES_SAVE) {
        lg__fs_words(x + 4, cy + (30 - lg_line_height()) / 2, 90, lg__fs_t("Name"), st->colors[LG_COL_TEXT_DIM]);
        lg_set_cursor(x + 96, cy + (30 - lg_line_height() - 2 * st->padding_y) / 2);
        lg_set_next_width(w - 100);
        if (lg_input_text("##savename", f->save_name, (int)sizeof f->save_name) & LG_INPUT_CHANGED) f->replace = 0;
        if (lg_item_focused()) {
            typing = 1;
            if (lg_key_pressed(LG_KEY_ENTER)) lg__fs_save(f);
        }
        cy += 40;
    }
    if (f->ask) {
        char question[LG__FS_NAME + 64];
        const char *yes = f->ask == LG__FS_ASK_TRASH ? "Move to trash" : f->ask == LG__FS_ASK_RENAME ? "Rename" : "Create";
        if (f->ask == LG__FS_ASK_TRASH) {
            if (f->npicked == 1) snprintf(question, sizeof question, "Move \"%.200s\" to the trash?", f->picked[0]);
            else snprintf(question, sizeof question, "Move %d items to the trash?", f->npicked);
            lg__fs_words(x + 4, cy + (30 - lg_line_height()) / 2, w - 260, question, st->colors[LG_COL_TEXT]);
        } else {
            lg_set_cursor(x, cy + 2);
            lg_set_next_width(w - 270);
            if (lg_input_text("##name", f->typed, (int)sizeof f->typed) & LG_INPUT_ENTER) lg__fs_answer(f);
            if (lg_item_focused()) typing = 1;
        }
        if (lg__fs_button("##no", lg__fs_t("Cancel"), x + w - 246, cy, 100, 30, 0, 1)) f->ask = LG__FS_ASK_NOTHING;
        if (lg__fs_button("##yes", lg__fs_t(yes), x + w - 140, cy, 140, 30, 1, 1) && f->ask) lg__fs_answer(f);
    } else {
        char status[220], path[LG__FS_PATH];
        lg__fs_entry e;
        int can;
        if (lg__fs_button("##newfolder", lg__fs_t("New folder"), x, cy, 104, 30, 0, 1)) {
            f->ask = LG__FS_ASK_FOLDER;
            lg__fs_copy(f->typed, "New folder", sizeof f->typed);
        }
        if (lg__fs_button("##hidden", lg__fs_t("Hidden files"), x + 110, cy, 112, 30, f->hidden, 1)) f->hidden = !f->hidden;
        if (lg__fs_button("##more", lg__fs_t("Actions"), x + 228, cy, 80, 30, 0, 1)) lg_open_popup("##filemenu");
        if (f->jobs || f->in) lg__fs_copy(status, "Copying...", sizeof status);
        else if (f->message[0]) lg__fs_copy(status, f->message, sizeof status);
        else {
            lg__fs_list *l = lg__fs_get(f, f->dir);
            int i, shown = 0;
            for (i = 0; i < l->n; i++) shown += lg__fs_visible(f, f->dir, &l->e[i]);
            if (f->npicked > 1) snprintf(status, sizeof status, "%d of %d chosen", f->npicked, shown);
            else snprintf(status, sizeof status, "%d items", shown);
        }
        lg__fs_words(x + 318, cy + (30 - lg_line_height()) / 2, w - 318 - 240, status, st->colors[LG_COL_TEXT_DIM]);
        lg__fs_focus_path(f, path);
        can = (f->flags & LG_FILES_FOLDER) ? 1 : f->npicked && lg__fs_stat(path, &e) && !e.dir;
        if (f->flags & LG_FILES_SAVE) can = f->save_name[0] != 0;
        if (lg__fs_button("##cancel", lg__fs_t("Cancel"), x + w - 230, cy, 90, 30, 0, 1)) f->result = -1;
        if (lg__fs_button("##choose", lg__fs_t((f->flags & LG_FILES_SAVE) ? (f->replace ? "Replace?" : "Save") : (f->flags & LG_FILES_FOLDER) ? "Choose folder" : "Open"), x + w - 134, cy, 134, 30, 1, can)) {
            if (f->flags & LG_FILES_SAVE) lg__fs_save(f); else lg__fs_choose(f);
        }
    }
    lg__fs_dragged(f);
    f->drop[0] = 0;
    f->typing = typing;
    lg__fs_keys(f);
    lg_set_cursor(x, y + h);
    st->spacing_x = spacing_x;
    st->spacing_y = spacing_y;
    st->window_padding = pad;
    st->padding_y = padding_y;
    lg_pop_id();
    result = f->result;
    return result;
}
