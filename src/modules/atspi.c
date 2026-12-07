/* ======================================================================================
   LOGUIA_ATSPI: screen readers on Linux and BSD
   AT-SPI is how programs there tell screen readers (Orca and others) what they show and let
   them work it. It is spoken over D-Bus, a message bus; below is a small D-Bus client of its
   own, over a Unix socket, so nothing more has to be linked. It only joins the accessibility
   bus once the desktop says assistive technology is on (as other toolkits do): until then it
   costs nothing but one quiet socket.
   ====================================================================================== */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- D-Bus messages, written */
/* Every value is aligned to its own size from the start of the message; numbers are written
   little-endian, which the message's first byte ('l') says. */
typedef struct { unsigned char *p; int n, cap, bad, body; } lg__dw;

static void lg__dw_need(lg__dw *w, int k) {
    int cap;
    unsigned char *q;
    if (w->bad || w->n + k <= w->cap) return;
    for (cap = w->cap ? w->cap : 1024; cap < w->n + k; cap *= 2) ;
    q = (unsigned char *)LOGUIA_REALLOC(w->p, (size_t)cap);
    if (!q) { w->bad = 1; return; }
    w->p = q; w->cap = cap;
}
static void lg__dw_raw(lg__dw *w, const void *d, int k) {
    lg__dw_need(w, k);
    if (w->bad) return;
    memcpy(w->p + w->n, d, (size_t)k);
    w->n += k;
}
static void lg__dw_pad(lg__dw *w, int a) { static const unsigned char zero[8] = {0}; if (w->n % a) lg__dw_raw(w, zero, a - w->n % a); }
static void lg__dw_y(lg__dw *w, int v) { unsigned char b = (unsigned char)v; lg__dw_raw(w, &b, 1); }
static void lg__dw_u(lg__dw *w, unsigned int v) {
    unsigned char b[4];
    b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); b[2] = (unsigned char)(v >> 16); b[3] = (unsigned char)(v >> 24);
    lg__dw_pad(w, 4);
    lg__dw_raw(w, b, 4);
}
static void lg__dw_i(lg__dw *w, int v) { lg__dw_u(w, (unsigned int)v); }
static void lg__dw_n(lg__dw *w, int v) { unsigned char b[2]; b[0] = (unsigned char)v; b[1] = (unsigned char)((unsigned int)v >> 8); lg__dw_pad(w, 2); lg__dw_raw(w, b, 2); }
static void lg__dw_d(lg__dw *w, double v) {
    unsigned char b[8], raw[8];
    int i, little = 1;
    memcpy(raw, &v, 8);
    if (*(unsigned char *)&little) memcpy(b, raw, 8); else for (i = 0; i < 8; i++) b[i] = raw[7 - i];
    lg__dw_pad(w, 8);
    lg__dw_raw(w, b, 8);
}
/* the length of the valid UTF-8 character at s (D-Bus refuses anything else), 0 when it is not one */
static int lg__u8_len(const unsigned char *s) {
    unsigned char a = s[0], b = a ? s[1] : 0;
    if (a < 0x80) return 1;
    if (a >= 0xC2 && a <= 0xDF) return (b & 0xC0) == 0x80 ? 2 : 0;
    if (a >= 0xE0 && a <= 0xEF) {
        if ((a == 0xE0 && b < 0xA0) || (a == 0xED && b > 0x9F) || (b & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return 0;
        return 3;
    }
    if (a >= 0xF0 && a <= 0xF4) {
        if ((a == 0xF0 && b < 0x90) || (a == 0xF4 && b > 0x8F) || (b & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80) return 0;
        return 4;
    }
    return 0;
}
/* a string: its length, its bytes (anything that is not UTF-8 becomes '?') and a zero */
static void lg__dw_sn(lg__dw *w, const char *s, int len) {
    const unsigned char *p = (const unsigned char *)(s ? s : ""), *end;
    int at;
    if (len < 0) len = (int)strlen((const char *)p);
    end = p + len;
    lg__dw_u(w, 0);
    at = w->n;
    while (p < end && *p) {
        int k = lg__u8_len(p);
        if (k == 0 || p + k > end) { lg__dw_y(w, '?'); p++; }
        else { lg__dw_raw(w, p, k); p += k; }
    }
    if (!w->bad) { unsigned int n = (unsigned int)(w->n - at); w->p[at - 4] = (unsigned char)n; w->p[at - 3] = (unsigned char)(n >> 8); w->p[at - 2] = (unsigned char)(n >> 16); w->p[at - 1] = (unsigned char)(n >> 24); }
    lg__dw_y(w, 0);
}
static void lg__dw_s(lg__dw *w, const char *s) { lg__dw_sn(w, s, -1); }
static void lg__dw_g(lg__dw *w, const char *sig) { int n = (int)strlen(sig); lg__dw_y(w, n); lg__dw_raw(w, sig, n + 1); }
/* an array: its length is known only at its end */
static int lg__dw_array(lg__dw *w, int align, int *start) { int at; lg__dw_u(w, 0); at = w->n; lg__dw_pad(w, align); *start = w->n; return at; }
static void lg__dw_array_end(lg__dw *w, int at, int start) {
    unsigned int n = (unsigned int)(w->n - start);
    if (w->bad) return;
    w->p[at - 4] = (unsigned char)n; w->p[at - 3] = (unsigned char)(n >> 8); w->p[at - 2] = (unsigned char)(n >> 16); w->p[at - 1] = (unsigned char)(n >> 24);
}
static void lg__dw_field(lg__dw *w, int code, const char *type, const char *s, unsigned int u) {
    lg__dw_pad(w, 8);
    lg__dw_y(w, code);
    lg__dw_g(w, type);
    if (*type == 'u') lg__dw_u(w, u); else if (*type == 'g') lg__dw_g(w, s); else lg__dw_s(w, s);
}
enum { LG__DB_CALL = 1, LG__DB_RETURN, LG__DB_ERROR, LG__DB_SIGNAL };
/* the message's header; the body follows, then lg__dw_done */
static void lg__dw_begin(lg__dw *w, int type, int flags, unsigned int serial, const char *path, const char *iface,
                         const char *member, const char *error, unsigned int reply, const char *dest, const char *sig) {
    int at, start;
    w->n = 0; w->bad = 0;
    lg__dw_y(w, 'l'); lg__dw_y(w, type); lg__dw_y(w, flags); lg__dw_y(w, 1);
    lg__dw_u(w, 0);                                 /* the body's length, filled in at the end */
    lg__dw_u(w, serial);
    at = lg__dw_array(w, 8, &start);
    if (path) lg__dw_field(w, 1, "o", path, 0);
    if (iface) lg__dw_field(w, 2, "s", iface, 0);
    if (member) lg__dw_field(w, 3, "s", member, 0);
    if (error) lg__dw_field(w, 4, "s", error, 0);
    if (reply) lg__dw_field(w, 5, "u", 0, reply);
    if (dest) lg__dw_field(w, 6, "s", dest, 0);
    if (sig && *sig) lg__dw_field(w, 8, "g", sig, 0);
    lg__dw_array_end(w, at, start);
    lg__dw_pad(w, 8);
    w->body = w->n;
}
static void lg__dw_done(lg__dw *w) {
    unsigned int n = (unsigned int)(w->n - w->body);
    if (w->bad) return;
    w->p[4] = (unsigned char)n; w->p[5] = (unsigned char)(n >> 8); w->p[6] = (unsigned char)(n >> 16); w->p[7] = (unsigned char)(n >> 24);
}

/* ---------------------------------------------------------------- D-Bus messages, read */
typedef struct { const unsigned char *p; int n, at, bad, big; } lg__dr;

static void lg__dr_pad(lg__dr *r, int a) { while (r->at % a) r->at++; if (r->at > r->n) r->bad = 1; }
static int lg__dr_y(lg__dr *r) { if (r->at >= r->n) { r->bad = 1; return 0; } return r->p[r->at++]; }
static unsigned int lg__dr_u(lg__dr *r) {
    const unsigned char *b;
    lg__dr_pad(r, 4);
    if (r->bad || r->at + 4 > r->n) { r->bad = 1; return 0; }
    b = r->p + r->at; r->at += 4;
    return r->big ? (unsigned int)b[0] << 24 | (unsigned int)b[1] << 16 | (unsigned int)b[2] << 8 | b[3]
                  : (unsigned int)b[3] << 24 | (unsigned int)b[2] << 16 | (unsigned int)b[1] << 8 | b[0];
}
static int lg__dr_i(lg__dr *r) { return (int)lg__dr_u(r); }
static double lg__dr_d(lg__dr *r) {
    unsigned char b[8];
    double v;
    int i, little = 1, swap;
    lg__dr_pad(r, 8);
    if (r->bad || r->at + 8 > r->n) { r->bad = 1; return 0; }
    swap = r->big == !!*(unsigned char *)&little;
    for (i = 0; i < 8; i++) b[i] = r->p[r->at + (swap ? 7 - i : i)];
    r->at += 8;
    memcpy(&v, b, 8);
    return v;
}
static const char *lg__dr_s(lg__dr *r) {        /* strings arrive with their zero: they are used where they are */
    unsigned int n = lg__dr_u(r);
    const char *s;
    if (r->bad || r->at >= r->n || n > (unsigned int)(r->n - r->at - 1) || r->p[r->at + n]) { r->bad = 1; return ""; }
    s = (const char *)r->p + r->at;
    r->at += (int)n + 1;
    return s;
}
static const char *lg__dr_g(lg__dr *r) {
    int n = lg__dr_y(r);
    const char *s;
    if (r->bad || r->at + n + 1 > r->n || r->p[r->at + n]) { r->bad = 1; return ""; }
    s = (const char *)r->p + r->at;
    r->at += n + 1;
    return s;
}
/* past one whole type of a signature: "a{sv}" -> "" */
static const char *lg__sig_next(const char *s) {
    int depth = 0;
    do {
        if (!*s) return s;
        if (*s == '(' || *s == '{') depth++;
        else if (*s == ')' || *s == '}') depth--;
        else if (*s == 'a') { s++; continue; }
        s++;
    } while (depth > 0);
    return s;
}
static int lg__sig_align(char t) {
    switch (t) { case 'y': case 'g': case 'v': return 1; case 'n': case 'q': return 2;
                 case 'x': case 't': case 'd': case '(': case '{': return 8; default: return 4; }
}
static void lg__dr_skip(lg__dr *r, const char **sig, int depth) {
    char t = **sig;
    if (r->bad || depth > 32) { r->bad = 1; return; }
    (*sig)++;
    switch (t) {
    case 'y': lg__dr_y(r); break;
    case 'b': case 'u': case 'i': case 'h': lg__dr_u(r); break;
    case 'n': case 'q': lg__dr_pad(r, 2); r->at += 2; break;
    case 'x': case 't': case 'd': lg__dr_pad(r, 8); r->at += 8; break;
    case 's': case 'o': lg__dr_s(r); break;
    case 'g': lg__dr_g(r); break;
    case 'v': { const char *vs = lg__dr_g(r); lg__dr_skip(r, &vs, depth + 1); break; }
    case 'a': {
        unsigned int n = lg__dr_u(r);
        lg__dr_pad(r, lg__sig_align(**sig));
        if (n > (unsigned int)(r->n - r->at)) r->bad = 1; else r->at += (int)n;
        *sig = lg__sig_next(*sig);
        break;
    }
    case '(': case '{':
        lg__dr_pad(r, 8);
        while (**sig && **sig != ')' && **sig != '}' && !r->bad) lg__dr_skip(r, sig, depth + 1);
        if (**sig) (*sig)++;
        break;
    default: r->bad = 1;
    }
    if (r->at > r->n) r->bad = 1;
}
typedef struct {
    int type, flags;
    unsigned int serial, reply;
    const char *path, *iface, *member, *error, *sender, *sig;
    lg__dr body;
} lg__dmsg;
/* how long the message at p is, once its first 16 bytes are there: 0 when they are not yet */
static int lg__dmsg_len(const unsigned char *p, int n) {
    unsigned int body, fields;
    int big;
    if (n < 16) return 0;
    big = p[0] == 'B';
    body = big ? (unsigned int)p[4] << 24 | (unsigned int)p[5] << 16 | (unsigned int)p[6] << 8 | p[7] : (unsigned int)p[7] << 24 | (unsigned int)p[6] << 16 | (unsigned int)p[5] << 8 | p[4];
    fields = big ? (unsigned int)p[12] << 24 | (unsigned int)p[13] << 16 | (unsigned int)p[14] << 8 | p[15] : (unsigned int)p[15] << 24 | (unsigned int)p[14] << 16 | (unsigned int)p[13] << 8 | p[12];
    if (body > (1u << 27) || fields > (1u << 26)) return -1;            /* D-Bus's own limit is 128 MiB */
    return (int)(16 + ((fields + 7) & ~7u) + body);
}
static int lg__dmsg_parse(const unsigned char *p, int n, lg__dmsg *m) {
    lg__dr r;
    unsigned int body, fields;
    int end;
    memset(m, 0, sizeof *m);
    if (n < 16 || (p[0] != 'l' && p[0] != 'B')) return 0;
    r.p = p; r.n = n; r.at = 4; r.bad = 0; r.big = p[0] == 'B';
    m->type = p[1]; m->flags = p[2];
    body = lg__dr_u(&r);
    m->serial = lg__dr_u(&r);
    fields = lg__dr_u(&r);
    end = r.at + (int)fields;
    if (end > n) return 0;
    while (r.at < end && !r.bad) {
        int code;
        const char *t;
        lg__dr_pad(&r, 8);
        code = lg__dr_y(&r);
        t = lg__dr_g(&r);
        if (code == 1 && !strcmp(t, "o")) m->path = lg__dr_s(&r);
        else if (code == 2 && !strcmp(t, "s")) m->iface = lg__dr_s(&r);
        else if (code == 3 && !strcmp(t, "s")) m->member = lg__dr_s(&r);
        else if (code == 4 && !strcmp(t, "s")) m->error = lg__dr_s(&r);
        else if (code == 5 && !strcmp(t, "u")) m->reply = lg__dr_u(&r);
        else if (code == 7 && !strcmp(t, "s")) m->sender = lg__dr_s(&r);
        else if (code == 8 && !strcmp(t, "g")) m->sig = lg__dr_g(&r);
        else lg__dr_skip(&r, &t, 0);
    }
    lg__dr_pad(&r, 8);
    if (r.bad || r.at + (int)body > n) return 0;
    m->body = r;
    m->body.n = r.at + (int)body;
    if (!m->sig) m->sig = "";
    return 1;
}

/* ---------------------------------------------------------------- a connection to a bus */
typedef struct {
    int fd;
    unsigned int serial;
    unsigned char *in;
    int nin, capin;
    char name[128];                 /* the name the bus gave us */
} lg__dconn;

static int lg__dc_socket(const char *addr) {
    /* "unix:path=/run/user/1000/bus" or "unix:abstract=/tmp/dbus-x,guid=...", several split by ';' */
    while (addr && *addr) {
        const char *end = strchr(addr, ';');
        int len = end ? (int)(end - addr) : (int)strlen(addr);
        if (len > 5 && !strncmp(addr, "unix:", 5)) {
            struct sockaddr_un sa;
            const char *p = addr + 5, *stop = addr + len;
            int abstract = -1, n = 0, fd;
            memset(&sa, 0, sizeof sa);
            sa.sun_family = AF_UNIX;
            while (p < stop) {
                const char *e = p;
                while (e < stop && *e != ',') e++;
                if (e - p > 5 && !strncmp(p, "path=", 5)) { abstract = 0; p += 5; }
                else if (e - p > 9 && !strncmp(p, "abstract=", 9)) { abstract = 1; p += 9; }
                else { p = e + 1; continue; }
                n = abstract;
                while (p < e && n < (int)sizeof sa.sun_path - 1) {        /* %2f and the like are escaped bytes */
                    int c = *p++;
                    if (c == '%' && e - p >= 2) {
                        int hi = p[0], lo = p[1], v = 0, k;
                        for (k = 0; k < 2; k++) {
                            int ch = k ? lo : hi;
                            v = v * 16 + (ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : 0);
                        }
                        c = v; p += 2;
                    }
                    sa.sun_path[n++] = (char)c;
                }
                p = e + 1;
            }
            if (abstract >= 0) {
                fd = socket(AF_UNIX, SOCK_STREAM, 0);
                if (fd >= 0) {
                    fcntl(fd, F_SETFD, FD_CLOEXEC);
                    if (connect(fd, (struct sockaddr *)&sa, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + (size_t)n + (abstract ? 0 : 1))) == 0) return fd;
                    close(fd);
                }
            }
        }
        addr = end ? end + 1 : 0;
    }
    return -1;
}
static int lg__dc_write(int fd, const void *data, int n) {
    const char *p = (const char *)data;
    while (n > 0) {
        ssize_t k = send(fd, p, (size_t)n, MSG_NOSIGNAL);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0 && errno == EAGAIN) { struct pollfd pf; pf.fd = fd; pf.events = POLLOUT; if (poll(&pf, 1, 1000) <= 0) return 0; continue; }
        if (k <= 0) return 0;
        p += k; n -= (int)k;
    }
    return 1;
}
/* reads what is there; wait_ms: how long to wait for something. -1 when the bus went away */
static int lg__dc_fill(lg__dconn *c, int wait_ms) {
    struct pollfd pf;
    ssize_t k;
    if (c->fd < 0) return -1;
    pf.fd = c->fd; pf.events = POLLIN;
    if (poll(&pf, 1, wait_ms) <= 0) return 0;
    if (c->nin + 65536 > c->capin) {
        int cap = c->capin ? c->capin : 65536;
        unsigned char *q;
        while (cap < c->nin + 65536) cap *= 2;
        q = (unsigned char *)LOGUIA_REALLOC(c->in, (size_t)cap);
        if (!q) return -1;
        c->in = q; c->capin = cap;
    }
    k = recv(c->fd, c->in + c->nin, 65536, MSG_DONTWAIT);
    if (k == 0 || (k < 0 && errno != EAGAIN && errno != EINTR)) return -1;
    if (k > 0) c->nin += (int)k;
    return 1;
}
/* the first whole message waiting, or 0; *len: how many bytes to drop once it is dealt with */
static int lg__dc_next(lg__dconn *c, lg__dmsg *m, int *len) {
    int n = lg__dmsg_len(c->in, c->nin);
    if (n < 0) { c->nin = 0; return 0; }
    if (n == 0 || n > c->nin) return 0;
    *len = n;
    if (!lg__dmsg_parse(c->in, n, m)) { memset(m, 0, sizeof *m); m->type = 0; }
    return 1;
}
static void lg__dc_drop(lg__dconn *c, int len) {
    if (len >= c->nin) c->nin = 0;
    else { memmove(c->in, c->in + len, (size_t)(c->nin - len)); c->nin -= len; }
}
static void lg__dc_close(lg__dconn *c) {
    if (c->fd >= 0) close(c->fd);
    LOGUIA_FREE(c->in);
    memset(c, 0, sizeof *c);
    c->fd = -1;
}
static int lg__dc_send(lg__dconn *c, lg__dw *w) {
    lg__dw_done(w);
    if (w->bad || c->fd < 0) return 0;
    if (!lg__dc_write(c->fd, w->p, w->n)) { lg__dc_close(c); return 0; }
    return 1;
}
/* waits (at most two seconds) for the reply to `serial`: 1 with it in m, to be dropped with *len after */
static int lg__dc_wait(lg__dconn *c, unsigned int serial, lg__dmsg *m, int *len) {
    int rounds;
    for (rounds = 0; rounds < 40; rounds++) {
        while (lg__dc_next(c, m, len)) {
            if ((m->type == LG__DB_RETURN || m->type == LG__DB_ERROR) && m->reply == serial) return m->type == LG__DB_RETURN ? 1 : (lg__dc_drop(c, *len), 0);
            lg__dc_drop(c, *len);
        }
        if (lg__dc_fill(c, 50) < 0) return 0;
    }
    return 0;
}
/* connects and signs in: "AUTH EXTERNAL" says who we are by our user id, which the bus checks */
static int lg__dc_open(lg__dconn *c, const char *address) {
    char line[160], uid[24], hex[48];
    int n = 0, i, len, k;
    unsigned int u = (unsigned int)getuid();
    lg__dw w;
    lg__dmsg m;
    memset(c, 0, sizeof *c);
    c->fd = lg__dc_socket(address);
    if (c->fd < 0) return 0;
    k = 0; do { uid[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 20);
    for (i = 0; i < k; i++) { static const char digits[] = "0123456789abcdef"; char ch = uid[k - 1 - i]; hex[2 * i] = digits[(ch >> 4) & 15]; hex[2 * i + 1] = digits[ch & 15]; }
    hex[2 * k] = 0;
    memcpy(line, "\0AUTH EXTERNAL ", 15); len = 15;
    memcpy(line + len, hex, (size_t)(2 * k)); len += 2 * k;
    line[len++] = '\r'; line[len++] = '\n';
    if (!lg__dc_write(c->fd, line, len)) { lg__dc_close(c); return 0; }
    while (n < (int)sizeof line - 1) {          /* "OK <the bus's id>\r\n", one byte at a time: nothing more may be read yet */
        struct pollfd pf;
        ssize_t got;
        pf.fd = c->fd; pf.events = POLLIN;
        if (poll(&pf, 1, 2000) <= 0) { lg__dc_close(c); return 0; }
        got = recv(c->fd, line + n, 1, 0);
        if (got <= 0) { lg__dc_close(c); return 0; }
        if (line[n++] == '\n') break;
    }
    if (n < 3 || strncmp(line, "OK", 2) || !lg__dc_write(c->fd, "BEGIN\r\n", 7)) { lg__dc_close(c); return 0; }
    memset(&w, 0, sizeof w);
    lg__dw_begin(&w, LG__DB_CALL, 0, ++c->serial, "/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", 0, 0, "org.freedesktop.DBus", "");
    if (!lg__dc_send(c, &w) || !lg__dc_wait(c, c->serial, &m, &len)) { LOGUIA_FREE(w.p); lg__dc_close(c); return 0; }
    if (!strcmp(m.sig, "s")) { const char *name = lg__dr_s(&m.body); size_t l = strlen(name); if (l < sizeof c->name) memcpy(c->name, name, l + 1); }
    lg__dc_drop(c, len);
    LOGUIA_FREE(w.p);
    return c->name[0] != 0;
}

/* ---------------------------------------------------------------- the bridge */
#define LG__AT_PATH "/org/a11y/atspi/accessible/"
#define LG__AT_ROOT LG__AT_PATH "root"
#define LG__AT_WINDOW LG__AT_PATH "window"
enum { LG__AT_NONE = -5, LG__AT_GONE = -3, LG__AT_APP = -2, LG__AT_FRAME = -1 };      /* objects that are not nodes; NONE: no such child */

static struct {
    lg__dconn session, bus;
    int on;                         /* on the accessibility bus */
    unsigned int status_serial, embed_serial;
    char desktop[128], desktop_path[128];
    char app[128], title[256];
    int app_id;
    float x, y, scale;              /* the window on the screen */
    int active, told_active;
    lg__dw w;
    int *first, *next, *index, cap; /* the children of each node: first[i + 1] (the window's at first[0]), then next[] */
    int nodes;
} lg__at;

static void lg__at_children(void) {
    int n, i, *last;
    const lg_access_node *a = lg_access_nodes(&n);
    if (n + 1 > lg__at.cap) {
        int cap = (n + 1) * 2;
        int *f = (int *)LOGUIA_REALLOC(lg__at.first, (size_t)cap * sizeof(int) * 4);
        if (!f) { lg__at.nodes = 0; return; }
        lg__at.first = f; lg__at.next = f + cap; lg__at.index = f + 2 * cap; lg__at.cap = cap;
    }
    last = lg__at.index + lg__at.cap;           /* the last child found so far, per parent */
    for (i = 0; i <= n; i++) { lg__at.first[i] = -1; last[i] = -1; }
    for (i = 0; i < n; i++) {
        int p = a[i].parent + 1, before = last[p];
        lg__at.next[i] = -1;
        lg__at.index[i] = before >= 0 ? lg__at.index[before] + 1 : 0;
        if (before >= 0) lg__at.next[before] = i; else lg__at.first[p] = i;
        last[p] = i;
    }
    lg__at.nodes = n;
}
static const lg_access_node *lg__at_node(int obj) { return obj >= 0 && obj < lg__at.nodes ? &lg_access_nodes(0)[obj] : 0; }
static void lg__at_path(int obj, char *buf) {
    static const char hex[] = "0123456789abcdef";
    const lg_access_node *a = lg__at_node(obj);
    unsigned int id;
    int i;
    if (!a) { strcpy(buf, obj == LG__AT_APP ? LG__AT_ROOT : LG__AT_WINDOW); return; }
    id = a->id;
    memcpy(buf, LG__AT_PATH "n", sizeof LG__AT_PATH);
    for (i = 0; i < 8; i++) buf[sizeof LG__AT_PATH + i] = hex[(id >> (28 - 4 * i)) & 15];
    buf[sizeof LG__AT_PATH + 8] = 0;
}
static void lg__at_id_path(unsigned int id, char *buf) {
    static const char hex[] = "0123456789abcdef";
    int i;
    memcpy(buf, LG__AT_PATH "n", sizeof LG__AT_PATH);
    for (i = 0; i < 8; i++) buf[sizeof LG__AT_PATH + i] = hex[(id >> (28 - 4 * i)) & 15];
    buf[sizeof LG__AT_PATH + 8] = 0;
}
static int lg__at_obj(const char *path) {
    unsigned int id = 0;
    int i;
    if (!path) return LG__AT_GONE;
    if (!strcmp(path, LG__AT_ROOT)) return LG__AT_APP;
    if (!strcmp(path, LG__AT_WINDOW)) return LG__AT_FRAME;
    if (strncmp(path, LG__AT_PATH "n", sizeof LG__AT_PATH) || strlen(path) != sizeof LG__AT_PATH + 8) return LG__AT_GONE;
    for (i = 0; i < 8; i++) {
        char ch = path[sizeof LG__AT_PATH + i];
        id = id * 16 + (unsigned int)(ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0);
    }
    i = lg_access_find(id);
    return i >= 0 && i < lg__at.nodes ? i : LG__AT_GONE;
}
static void lg__at_ref(lg__dw *w, int obj) {          /* (so): who holds the object, and its path */
    char path[96];
    lg__dw_pad(w, 8);
    if (obj == LG__AT_GONE) { lg__dw_s(w, ""); lg__dw_s(w, "/org/a11y/atspi/null"); return; }
    if (obj < LG__AT_APP) { lg__dw_s(w, lg__at.desktop); lg__dw_s(w, lg__at.desktop_path); return; }      /* the desktop, above us */
    lg__at_path(obj, path);
    lg__dw_s(w, lg__at.bus.name);
    lg__dw_s(w, path);
}
#define LG__AT_DESKTOP (-4)
static int lg__at_parent(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return LG__AT_DESKTOP;
    if (obj == LG__AT_FRAME) return LG__AT_APP;
    return a && a->parent >= 0 ? a->parent : LG__AT_FRAME;
}
static int lg__at_first_child(int obj) {
    int f = -1;
    if (obj == LG__AT_APP) return LG__AT_FRAME;
    if (obj == LG__AT_FRAME && lg__at.nodes) f = lg__at.first[0];
    else if (obj >= 0 && obj < lg__at.nodes) f = lg__at.first[obj + 1];
    return f >= 0 ? f : LG__AT_NONE;
}
static int lg__at_next_child(int obj, int child) { return obj == LG__AT_APP || child < 0 || lg__at.next[child] < 0 ? LG__AT_NONE : lg__at.next[child]; }
static int lg__at_count(int obj) { int n = 0, k; for (k = lg__at_first_child(obj); k != LG__AT_NONE; k = lg__at_next_child(obj, k)) n++; return n; }

/* AT-SPI's numbers for what things are */
static unsigned int lg__at_role(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return 75;           /* application */
    if (!a) return 23;                          /* frame */
    switch (a->role) {
    case LG_ROLE_WINDOW: return a->name[0] ? 28 : 39;     /* internal frame; panel for a window without a title */
    case LG_ROLE_DIALOG: return 16;          case LG_ROLE_PANEL: return 49;       case LG_ROLE_GROUP: return 39;
    case LG_ROLE_TOOLBAR: return 63;         case LG_ROLE_STATUS: return 54;      case LG_ROLE_LABEL: return 29;
    case LG_ROLE_HEADING: return 83;         case LG_ROLE_LINK: return 88;        case LG_ROLE_IMAGE: return 27;
    case LG_ROLE_SEPARATOR: return 50;       case LG_ROLE_BUTTON: return 43;      case LG_ROLE_TOGGLE_BUTTON: return 62;
    case LG_ROLE_CHECKBOX: return 7;         case LG_ROLE_RADIO: return 44;       case LG_ROLE_SLIDER: return 51;
    case LG_ROLE_PROGRESS: return 42;        case LG_ROLE_TEXT_FIELD: return 79;  case LG_ROLE_PASSWORD_FIELD: return 40;
    case LG_ROLE_TEXT_EDITOR: return 61;     case LG_ROLE_COMBO_BOX: return 11;   case LG_ROLE_LIST: return 31;
    case LG_ROLE_LIST_ITEM: return 32;       case LG_ROLE_MENU_BAR: return 34;    case LG_ROLE_MENU: return 33;
    case LG_ROLE_MENU_ITEM: return 35;       case LG_ROLE_CHECK_MENU_ITEM: return 8; case LG_ROLE_POPUP: return 41;
    case LG_ROLE_TOOLTIP: return 64;         case LG_ROLE_TAB_LIST: return 38;    case LG_ROLE_TAB: return 37;
    case LG_ROLE_TABLE: return 55;           case LG_ROLE_CELL: return 56;        case LG_ROLE_COLUMN_HEADER: return 57;
    case LG_ROLE_TREE: return 65;            case LG_ROLE_TREE_ITEM: return 91;   case LG_ROLE_EXPANDER: return 62;
    case LG_ROLE_DOCUMENT: return 82;        case LG_ROLE_SPIN_BUTTON: return 52; case LG_ROLE_SPLITTER: return 53;
    default: return 39;
    }
}
static const char *lg__at_role_name(unsigned int role) {
    switch (role) {
    case 7: return "check box";       case 8: return "check menu item";   case 11: return "combo box";     case 16: return "dialog";
    case 23: return "frame";          case 27: return "image";            case 28: return "internal frame"; case 29: return "label";
    case 31: return "list";           case 32: return "list item";        case 33: return "menu";          case 34: return "menu bar";
    case 35: return "menu item";      case 37: return "page tab";         case 38: return "page tab list"; case 39: return "panel";
    case 40: return "password text";  case 41: return "popup menu";       case 42: return "progress bar";  case 43: return "push button";
    case 44: return "radio button";   case 49: return "scroll pane";      case 50: return "separator";     case 51: return "slider";
    case 52: return "spin button";    case 53: return "split pane";
    case 54: return "status bar";     case 55: return "table";            case 56: return "table cell";    case 57: return "table column header";
    case 61: return "text";           case 62: return "toggle button";    case 63: return "tool bar";      case 64: return "tool tip";
    case 65: return "tree";           case 75: return "application";      case 79: return "entry";         case 82: return "document frame";
    case 83: return "heading";        case 88: return "link";             case 91: return "tree item";
    default: return "unknown";
    }
}
static int lg__at_is_text(const lg_access_node *a) {
    return a && (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR ||
                 a->role == LG_ROLE_LABEL || a->role == LG_ROLE_HEADING || a->role == LG_ROLE_LINK || a->role == LG_ROLE_STATUS);
}
static int lg__at_has_value(const lg_access_node *a) {
    return a && (a->role == LG_ROLE_SLIDER || a->role == LG_ROLE_PROGRESS ||
                 a->role == LG_ROLE_SPIN_BUTTON || a->role == LG_ROLE_SPLITTER);
}
static const char *lg__at_text(const lg_access_node *a) {      /* what the Text interface reads */
    if (!a) return "";
    return a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR ? a->text : a->name;
}
static int lg__at_acts(const lg_access_node *a) {
    return a && (a->state & LG_ACCESS_FOCUSABLE) && !(a->state & LG_ACCESS_DISABLED);
}
static const char *lg__at_name(int obj) {
    const lg_access_node *a = lg__at_node(obj);
    if (obj == LG__AT_APP) return lg__at.app;
    if (!a) return lg__at.title;
    if (!a->name[0] && a->role == LG_ROLE_COMBO_BOX) return a->text;
    return a->name;
}
/* the states, as AT-SPI numbers them: two words of bits */
static void lg__at_states(int obj, unsigned int bits[2]) {
    const lg_access_node *a = lg__at_node(obj);
    int s, k;
    static const int map[][2] = {
        { LG_ACCESS_FOCUSABLE, 11 }, { LG_ACCESS_FOCUSED, 12 }, { LG_ACCESS_CHECKABLE, 41 }, { LG_ACCESS_CHECKED, 4 },
        { LG_ACCESS_SELECTABLE, 22 }, { LG_ACCESS_SELECTED, 23 }, { LG_ACCESS_EXPANDABLE, 9 }, { LG_ACCESS_EXPANDED, 10 },
        { LG_ACCESS_EDITABLE, 7 }, { LG_ACCESS_MULTILINE, 17 }, { LG_ACCESS_READ_ONLY, 43 }, { LG_ACCESS_HAS_POPUP, 42 },
        { LG_ACCESS_ACTIVE, 1 }, { LG_ACCESS_PRESSED, 20 }, { LG_ACCESS_MODAL, 16 }, { LG_ACCESS_REQUIRED, 33 },
        { LG_ACCESS_INVALID, 36 }, { LG_ACCESS_BUSY, 3 }
    };
    bits[0] = bits[1] = 0;
#define LG__AT_SET(n) (bits[(n) / 32] |= 1u << ((n) % 32))
    if (obj == LG__AT_APP) return;
    if (!a) {
        LG__AT_SET(8); LG__AT_SET(24); LG__AT_SET(25); LG__AT_SET(30); LG__AT_SET(21);
        if (lg__at.active) LG__AT_SET(1);
        return;
    }
    s = a->state;
    for (k = 0; k < (int)(sizeof map / sizeof map[0]); k++) if (s & map[k][0]) LG__AT_SET(map[k][1]);
    if (!(s & LG_ACCESS_DISABLED)) { LG__AT_SET(8); LG__AT_SET(24); }          /* enabled, sensitive */
    if (!(s & LG_ACCESS_HIDDEN)) { LG__AT_SET(30); if (!(s & LG_ACCESS_OFFSCREEN)) LG__AT_SET(25); }   /* visible, showing */
    if ((s & LG_ACCESS_EXPANDABLE) && !(s & LG_ACCESS_EXPANDED)) LG__AT_SET(5);       /* collapsed */
    if (lg__at_is_text(a) && a->role != LG_ROLE_PASSWORD_FIELD) LG__AT_SET(38);       /* its text can be selected */
    if (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD) LG__AT_SET(26);   /* one line */
    if (a->role == LG_ROLE_SLIDER || a->role == LG_ROLE_PROGRESS || a->role == LG_ROLE_TAB_LIST || a->role == LG_ROLE_MENU_BAR) LG__AT_SET(14);
    if (a->role == LG_ROLE_WINDOW || a->role == LG_ROLE_DIALOG) LG__AT_SET(21);       /* resizable */
#undef LG__AT_SET
}
/* where an object is, in screen pixels (coords 0), in the window's (1), or in its parent's (2) */
static void lg__at_extents(int obj, unsigned int coords, int *x, int *y, int *w, int *h) {
    const lg_access_node *a = lg__at_node(obj);
    float s = lg__at.scale > 0 ? lg__at.scale : 1, fx, fy, fw, fh;
    if (!a) { fx = 0; fy = 0; fw = lg__c.w; fh = lg__c.h; }
    else { fx = a->x; fy = a->y; fw = a->w; fh = a->h; }
    *x = (int)(fx * s); *y = (int)(fy * s); *w = (int)(fw * s + 0.5f); *h = (int)(fh * s + 0.5f);
    if (obj == LG__AT_APP) { *x = *y = 0; *w = *h = 0; return; }
    if (coords == 0) { *x += (int)lg__at.x; *y += (int)lg__at.y; }
    else if (coords == 2 && a && a->parent >= 0) {
        const lg_access_node *p = lg__at_node(a->parent);
        if (p) { *x -= (int)(p->x * s); *y -= (int)(p->y * s); }
    }
}

static void lg__at_reply(const lg__dmsg *m, const char *sig) {
    lg__dw_begin(&lg__at.w, LG__DB_RETURN, 1, ++lg__at.bus.serial, 0, 0, 0, 0, m->serial, m->sender, sig);
}
static void lg__at_send(void) { lg__dc_send(&lg__at.bus, &lg__at.w); }
static void lg__at_fail(const lg__dmsg *m, const char *error, const char *text) {
    lg__dw_begin(&lg__at.w, LG__DB_ERROR, 1, ++lg__at.bus.serial, 0, 0, 0, error, m->serial, m->sender, "s");
    lg__dw_s(&lg__at.w, text);
    lg__at_send();
}
static void lg__at_bool(const lg__dmsg *m, int v) { lg__at_reply(m, "b"); lg__dw_u(&lg__at.w, v != 0); lg__at_send(); }
static void lg__at_int(const lg__dmsg *m, int v) { lg__at_reply(m, "i"); lg__dw_i(&lg__at.w, v); lg__at_send(); }
static void lg__at_str(const lg__dmsg *m, const char *s) { lg__at_reply(m, "s"); lg__dw_s(&lg__at.w, s); lg__at_send(); }

/* a property's value as a variant; 0 when there is no such property */
static int lg__at_prop(int obj, const char *iface, const char *name) {
    lg__dw *w = &lg__at.w;
    const lg_access_node *a = lg__at_node(obj);
    if (!strcmp(iface, "org.a11y.atspi.Accessible")) {
        if (!strcmp(name, "Name")) { lg__dw_g(w, "s"); lg__dw_s(w, lg__at_name(obj)); }
        else if (!strcmp(name, "Description")) { lg__dw_g(w, "s"); lg__dw_s(w, a ? a->description : ""); }
        else if (!strcmp(name, "Parent")) { lg__dw_g(w, "(so)"); lg__at_ref(w, lg__at_parent(obj)); }
        else if (!strcmp(name, "ChildCount")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__at_count(obj)); }
        else if (!strcmp(name, "Locale")) { const char *l = getenv("LANG"); lg__dw_g(w, "s"); lg__dw_s(w, l ? l : ""); }
        else if (!strcmp(name, "AccessibleId")) { char p[96]; lg__at_path(obj, p); lg__dw_g(w, "s"); lg__dw_s(w, p + sizeof LG__AT_PATH - 1); }
        else if (!strcmp(name, "HelpText")) { lg__dw_g(w, "s"); lg__dw_s(w, ""); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Application") && obj == LG__AT_APP) {
        if (!strcmp(name, "ToolkitName")) { lg__dw_g(w, "s"); lg__dw_s(w, "Loguia"); }
        else if (!strcmp(name, "Version") || !strcmp(name, "ToolkitVersion")) { lg__dw_g(w, "s"); lg__dw_s(w, LOGUIA_VERSION); }
        else if (!strcmp(name, "AtspiVersion")) { lg__dw_g(w, "s"); lg__dw_s(w, "2.1"); }
        else if (!strcmp(name, "Id")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__at.app_id); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Value") && a) {
        double v = !strcmp(name, "MinimumValue") ? a->min : !strcmp(name, "MaximumValue") ? a->max :
                   !strcmp(name, "MinimumIncrement") ? a->step : a->value;
        if (!strcmp(name, "Text")) { lg__dw_g(w, "s"); lg__dw_s(w, a->text); return 1; }
        if (strcmp(name, "MinimumValue") && strcmp(name, "MaximumValue") && strcmp(name, "MinimumIncrement") && strcmp(name, "CurrentValue")) return 0;
        lg__dw_g(w, "d"); lg__dw_d(w, v);
    } else if (!strcmp(iface, "org.a11y.atspi.Text") && lg__at_is_text(a)) {
        const char *t = lg__at_text(a);
        if (!strcmp(name, "CharacterCount")) { lg__dw_g(w, "i"); lg__dw_i(w, lg__ax_chars(t, (int)strlen(t))); }
        else if (!strcmp(name, "CaretOffset")) { lg__dw_g(w, "i"); lg__dw_i(w, (a->state & LG_ACCESS_FOCUSED) ? a->caret : 0); }
        else return 0;
    } else if (!strcmp(iface, "org.a11y.atspi.Action") && !strcmp(name, "NActions")) {
        lg__dw_g(w, "i"); lg__dw_i(w, lg__at_acts(a));
    } else return 0;
    return 1;
}
static void lg__at_props(const lg__dmsg *m, int obj, const char *iface) {      /* Properties.GetAll */
    static const char *const accessible[] = { "Name", "Description", "Parent", "ChildCount", "Locale", "AccessibleId", "HelpText", 0 };
    static const char *const application[] = { "ToolkitName", "Version", "ToolkitVersion", "AtspiVersion", "Id", 0 };
    static const char *const value[] = { "MinimumValue", "MaximumValue", "MinimumIncrement", "CurrentValue", "Text", 0 };
    static const char *const text[] = { "CharacterCount", "CaretOffset", 0 };
    static const char *const action[] = { "NActions", 0 };
    const char *const *names = !strcmp(iface, "org.a11y.atspi.Accessible") ? accessible : !strcmp(iface, "org.a11y.atspi.Application") ? application :
                               !strcmp(iface, "org.a11y.atspi.Value") ? value : !strcmp(iface, "org.a11y.atspi.Text") ? text :
                               !strcmp(iface, "org.a11y.atspi.Action") ? action : 0;
    int at, start, k;
    lg__at_reply(m, "a{sv}");
    at = lg__dw_array(&lg__at.w, 8, &start);
    for (k = 0; names && names[k]; k++) {
        int before = lg__at.w.n;
        lg__dw_pad(&lg__at.w, 8);
        lg__dw_s(&lg__at.w, names[k]);
        if (!lg__at_prop(obj, iface, names[k])) lg__at.w.n = before;       /* not for this object: left out */
    }
    lg__dw_array_end(&lg__at.w, at, start);
    lg__at_send();
}

/* ---- text: units of it around an offset, for reading by character, word, sentence or line */
static void lg__at_unit(const char *t, int at, int kind, int *a, int *b) {
    int len = (int)strlen(t), i;
    if (at > len) at = len;
    if (kind == 0) { *a = at; *b = at < len ? lg__next_char(t, at, len) : at; return; }
    if (kind == 3) {                                    /* a line, with its line break */
        *a = lg__line_start(t, at); *b = lg__line_end(t, at, len);
        if (*b < len) (*b)++;
        return;
    }
    if (kind == 1) {                                    /* a word, with the spaces after it */
        i = at;
        while (i > 0 && t[i - 1] != ' ' && t[i - 1] != '\n' && t[i - 1] != '\t') i--;
        *a = i;
        i = at;
        while (i < len && t[i] != ' ' && t[i] != '\n' && t[i] != '\t') i++;
        while (i < len && (t[i] == ' ' || t[i] == '\t')) i++;
        *b = i;
        return;
    }
    i = at;                                             /* a sentence: up to . ! or ? and the spaces after */
    while (i > 0 && !((t[i - 1] == ' ' || t[i - 1] == '\n') && i > 1 && (t[i - 2] == '.' || t[i - 2] == '!' || t[i - 2] == '?'))) i--;
    *a = i;
    i = at;
    while (i < len && t[i] != '.' && t[i] != '!' && t[i] != '?') i++;
    if (i < len) i++;
    while (i < len && (t[i] == ' ' || t[i] == '\n')) i++;
    *b = i;
}
/* GetTextAtOffset and its kind: before (-1), at (0) or after (1) the offset */
static void lg__at_text_at(const lg__dmsg *m, const char *t, int offset, int kind, int which) {
    int at = lg__ax_bytes(t, offset < 0 ? 0 : offset), a, b, len = (int)strlen(t);
    lg__at_unit(t, at, kind, &a, &b);
    if (which < 0 && a > 0) lg__at_unit(t, lg__prev_char(t, a), kind, &a, &b);
    else if (which < 0) b = a;
    if (which > 0) { if (b < len) lg__at_unit(t, b, kind, &a, &b); else a = b; }
    lg__at_reply(m, "sii");
    lg__dw_sn(&lg__at.w, t + a, b - a);
    lg__dw_i(&lg__at.w, lg__ax_chars(t, a));
    lg__dw_i(&lg__at.w, lg__ax_chars(t, b));
    lg__at_send();
}
static void lg__at_edit(const lg_access_node *a, int from, int to, const char *insert) {    /* EditableText: the new text, asked for */
    const char *t = a->text;
    int len = (int)strlen(t), x = lg__ax_bytes(t, from), y = to < 0 ? len : lg__ax_bytes(t, to), n = (int)strlen(insert);
    char *s;
    if (y < x) { int k = x; x = y; y = k; }
    s = (char *)LOGUIA_MALLOC((size_t)(len - (y - x) + n + 1));
    if (!s) return;
    memcpy(s, t, (size_t)x);
    memcpy(s + x, insert, (size_t)n);
    memcpy(s + x + n, t + y, (size_t)(len - y + 1));
    lg_access_do(a->id, LG_ACCESS_SET_TEXT, 0, s);
    LOGUIA_FREE(s);
}

/* a method called on one of our objects: the answer */
static void lg__at_method(const lg__dmsg *m) {
    int obj = lg__at_obj(m->path);
    const lg_access_node *a = lg__at_node(obj);
    const char *iface = m->iface ? m->iface : "", *name = m->member ? m->member : "";
    lg__dr r = m->body;
    lg__dw *w = &lg__at.w;
    if (!strcmp(iface, "org.freedesktop.DBus.Peer") && !strcmp(name, "Ping")) { lg__at_reply(m, ""); lg__at_send(); return; }
    if (!strcmp(iface, "org.freedesktop.DBus.Introspectable")) { lg__at_str(m, "<node/>"); return; }
    if (!strcmp(iface, "org.a11y.atspi.Cache") && !strcmp(name, "GetItems")) {     /* no cache: everything is asked for as it is needed */
        int at, start;
        lg__at_reply(m, "a((so)(so)(so)iiassusau)"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        return;
    }
    if (obj == LG__AT_GONE) { lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownObject", "That part is not shown any more"); return; }

    if (!strcmp(iface, "org.freedesktop.DBus.Properties")) {
        const char *in = lg__dr_s(&r);
        if (!strcmp(name, "Get")) {
            const char *prop = lg__dr_s(&r);
            lg__at_reply(m, "v");
            if (lg__at_prop(obj, in, prop)) { lg__at_send(); return; }
        } else if (!strcmp(name, "GetAll")) { lg__at_props(m, obj, in); return; }
        else if (!strcmp(name, "Set")) {
            const char *prop = lg__dr_s(&r), *vs = lg__dr_g(&r);
            if (!strcmp(in, "org.a11y.atspi.Application") && !strcmp(prop, "Id") && !strcmp(vs, "i")) lg__at.app_id = lg__dr_i(&r);
            else if (!strcmp(in, "org.a11y.atspi.Value") && !strcmp(prop, "CurrentValue") && !strcmp(vs, "d") && a)
                lg_access_do(a->id, LG_ACCESS_SET_VALUE, (float)lg__dr_d(&r), 0);
            lg__at_reply(m, ""); lg__at_send();
            return;
        }
        lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownProperty", "No such property");
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Accessible")) {
        if (!strcmp(name, "GetChildAtIndex")) {
            int i = lg__dr_i(&r), c = lg__at_first_child(obj);
            while (c != LG__AT_NONE && i-- > 0) c = lg__at_next_child(obj, c);
            lg__at_reply(m, "(so)"); lg__at_ref(w, c == LG__AT_NONE ? LG__AT_GONE : c); lg__at_send();
        } else if (!strcmp(name, "GetChildren")) {
            int at, start, c;
            lg__at_reply(m, "a(so)");
            at = lg__dw_array(w, 8, &start);
            for (c = lg__at_first_child(obj); c != LG__AT_NONE; c = lg__at_next_child(obj, c)) lg__at_ref(w, c);
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetIndexInParent")) {
            lg__at_int(m, obj == LG__AT_APP ? -1 : obj == LG__AT_FRAME ? 0 : lg__at.index[obj]);
        } else if (!strcmp(name, "GetRelationSet")) {
            int at, start;
            lg__at_reply(m, "a(ua(so))"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetRole")) {
            lg__at_reply(m, "u"); lg__dw_u(w, lg__at_role(obj)); lg__at_send();
        } else if (!strcmp(name, "GetRoleName") || !strcmp(name, "GetLocalizedRoleName")) {
            lg__at_str(m, lg__at_role_name(lg__at_role(obj)));
        } else if (!strcmp(name, "GetState")) {
            unsigned int bits[2];
            int at, start;
            lg__at_states(obj, bits);
            lg__at_reply(m, "au"); at = lg__dw_array(w, 4, &start); lg__dw_u(w, bits[0]); lg__dw_u(w, bits[1]); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetAttributes")) {
            int at, start;
            lg__at_reply(m, "a{ss}");
            at = lg__dw_array(w, 8, &start);
            lg__dw_pad(w, 8); lg__dw_s(w, "toolkit"); lg__dw_s(w, "Loguia");
            if (a && a->level > 0) { char lv[12]; int n = lg__itoa((unsigned int)a->level, lv); lv[n] = 0; lg__dw_pad(w, 8); lg__dw_s(w, "level"); lg__dw_s(w, lv); }
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetApplication")) {
            lg__at_reply(m, "(so)"); lg__at_ref(w, LG__AT_APP); lg__at_send();
        } else if (!strcmp(name, "GetInterfaces")) {
            int at, start;
            lg__at_reply(m, "as");
            at = lg__dw_array(w, 4, &start);
            lg__dw_s(w, "org.a11y.atspi.Accessible");
            if (obj == LG__AT_APP) lg__dw_s(w, "org.a11y.atspi.Application");
            else lg__dw_s(w, "org.a11y.atspi.Component");
            if (lg__at_acts(a)) lg__dw_s(w, "org.a11y.atspi.Action");
            if (lg__at_has_value(a)) lg__dw_s(w, "org.a11y.atspi.Value");
            if (lg__at_is_text(a)) lg__dw_s(w, "org.a11y.atspi.Text");
            if (a && (a->state & LG_ACCESS_EDITABLE)) lg__dw_s(w, "org.a11y.atspi.EditableText");
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Component")) {
        int x, y, cw, ch;
        if (!strcmp(name, "GetExtents")) {
            lg__at_extents(obj, lg__dr_u(&r), &x, &y, &cw, &ch);
            lg__at_reply(m, "(iiii)"); lg__dw_pad(w, 8); lg__dw_i(w, x); lg__dw_i(w, y); lg__dw_i(w, cw); lg__dw_i(w, ch); lg__at_send();
        } else if (!strcmp(name, "GetPosition") || !strcmp(name, "GetSize")) {
            int size = !strcmp(name, "GetSize");
            lg__at_extents(obj, size ? 1 : lg__dr_u(&r), &x, &y, &cw, &ch);
            lg__at_reply(m, "ii"); lg__dw_i(w, size ? cw : x); lg__dw_i(w, size ? ch : y); lg__at_send();
        } else if (!strcmp(name, "Contains") || !strcmp(name, "GetAccessibleAtPoint")) {
            int px = lg__dr_i(&r), py = lg__dr_i(&r);
            unsigned int coords = lg__dr_u(&r);
            if (!strcmp(name, "Contains")) {
                lg__at_extents(obj, coords, &x, &y, &cw, &ch);
                lg__at_bool(m, px >= x && py >= y && px < x + cw && py < y + ch);
            } else {
                int c, found = LG__AT_GONE;
                for (c = lg__at_first_child(obj); c != LG__AT_NONE; c = lg__at_next_child(obj, c)) {
                    const lg_access_node *k2 = lg__at_node(c);
                    lg__at_extents(c, coords, &x, &y, &cw, &ch);
                    if ((!k2 || !(k2->state & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN))) && px >= x && py >= y && px < x + cw && py < y + ch) found = c;
                }
                lg__at_reply(m, "(so)"); lg__at_ref(w, found); lg__at_send();
            }
        } else if (!strcmp(name, "GetLayer")) {
            lg__at_reply(m, "u"); lg__dw_u(w, obj < 0 ? 7 : a && (a->role == LG_ROLE_POPUP || a->role == LG_ROLE_MENU) ? 5 : 3); lg__at_send();
        } else if (!strcmp(name, "GetMDIZOrder")) {
            lg__at_reply(m, "n"); lg__dw_n(w, 0); lg__at_send();
        } else if (!strcmp(name, "GetAlpha")) {
            lg__at_reply(m, "d"); lg__dw_d(w, 1.0); lg__at_send();
        } else if (!strcmp(name, "GrabFocus")) {
            if (a && (a->state & LG_ACCESS_FOCUSABLE)) lg_access_do(a->id, LG_ACCESS_FOCUS, 0, 0);
            lg__at_bool(m, a && (a->state & LG_ACCESS_FOCUSABLE));
        } else if (!strcmp(name, "ScrollTo") || !strcmp(name, "ScrollToPoint")) {
            if (a) lg_access_do(a->id, LG_ACCESS_SHOW, 0, 0);
            lg__at_bool(m, a != 0);
        } else lg__at_bool(m, 0);       /* SetExtents and the like: the user places windows, not a screen reader */
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Action")) {
        const char *word = a && (a->role == LG_ROLE_TEXT_FIELD || a->role == LG_ROLE_PASSWORD_FIELD || a->role == LG_ROLE_TEXT_EDITOR) ? "activate" : "click";
        if (!strcmp(name, "GetActions")) {
            int at, start;
            lg__at_reply(m, "a(sss)");
            at = lg__dw_array(w, 8, &start);
            if (lg__at_acts(a)) { lg__dw_pad(w, 8); lg__dw_s(w, word); lg__dw_s(w, ""); lg__dw_s(w, a->shortcut); }
            lg__dw_array_end(w, at, start);
            lg__at_send();
        } else if (!strcmp(name, "GetName") || !strcmp(name, "GetLocalizedName")) lg__at_str(m, lg__at_acts(a) ? word : "");
        else if (!strcmp(name, "GetDescription")) lg__at_str(m, "");
        else if (!strcmp(name, "GetKeyBinding")) lg__at_str(m, a ? a->shortcut : "");
        else if (!strcmp(name, "DoAction")) {
            if (lg__at_acts(a)) lg_access_do(a->id, word[0] == 'a' ? LG_ACCESS_FOCUS : LG_ACCESS_PRESS, 0, 0);
            lg__at_bool(m, lg__at_acts(a));
        } else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Value") && a && !strcmp(name, "SetCurrentValue")) {
        lg_access_do(a->id, LG_ACCESS_SET_VALUE, (float)lg__dr_d(&r), 0);
        lg__at_reply(m, ""); lg__at_send();
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.Text") && lg__at_is_text(a)) {
        const char *t = lg__at_text(a);
        int chars = lg__ax_chars(t, (int)strlen(t)), x, y, cw, ch;
        if (!strcmp(name, "GetText")) {
            int from = lg__dr_i(&r), to = lg__dr_i(&r), b0, b1;
            if (to < 0 || to > chars) to = chars;
            if (from < 0) from = 0;
            if (from > to) from = to;
            b0 = lg__ax_bytes(t, from); b1 = lg__ax_bytes(t, to);
            lg__at_reply(m, "s"); lg__dw_sn(w, t + b0, b1 - b0); lg__at_send();
        } else if (!strcmp(name, "GetCharacterAtOffset")) {
            int at = lg__ax_bytes(t, lg__dr_i(&r));
            unsigned int cp = 0;
            if (t[at]) lg__utf8(t + at, t + strlen(t), &cp);
            lg__at_int(m, (int)cp);
        } else if (!strcmp(name, "GetStringAtOffset")) {
            int off = lg__dr_i(&r);
            unsigned int g = lg__dr_u(&r);
            lg__at_text_at(m, t, off, g >= 4 ? 3 : (int)g, 0);         /* a paragraph is a line here */
        } else if (!strcmp(name, "GetTextAtOffset") || !strcmp(name, "GetTextBeforeOffset") || !strcmp(name, "GetTextAfterOffset")) {
            int off = lg__dr_i(&r);
            unsigned int b = lg__dr_u(&r);                             /* char, word start/end, sentence start/end, line start/end */
            lg__at_text_at(m, t, off, b == 0 ? 0 : b <= 2 ? 1 : b <= 4 ? 2 : 3,
                           !strcmp(name, "GetTextBeforeOffset") ? -1 : !strcmp(name, "GetTextAfterOffset") ? 1 : 0);
        } else if (!strcmp(name, "GetNSelections")) {
            lg__at_int(m, (a->state & LG_ACCESS_FOCUSED) && a->caret != a->selection);
        } else if (!strcmp(name, "GetSelection")) {
            int lo = a->caret < a->selection ? a->caret : a->selection, hi = a->caret < a->selection ? a->selection : a->caret;
            lg__at_reply(m, "ii"); lg__dw_i(w, lo); lg__dw_i(w, hi); lg__at_send();
        } else if (!strcmp(name, "SetCaretOffset") || !strcmp(name, "SetSelection") || !strcmp(name, "AddSelection")) {
            int v = lg__dr_i(&r);
            if (!strcmp(name, "SetSelection")) v = lg__dr_i(&r), v = lg__dr_i(&r);       /* selection number, start, end: the caret goes to the end */
            else if (!strcmp(name, "AddSelection")) v = lg__dr_i(&r);
            lg_access_do(a->id, LG_ACCESS_SET_CARET, (float)v, 0);
            lg__at_bool(m, 1);
        } else if (!strcmp(name, "RemoveSelection")) lg__at_bool(m, 1);
        else if (!strcmp(name, "GetAttributes") || !strcmp(name, "GetAttributeRun")) {
            int at, start;
            lg__at_reply(m, "a{ss}ii"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__dw_i(w, 0); lg__dw_i(w, chars); lg__at_send();
        } else if (!strcmp(name, "GetDefaultAttributes") || !strcmp(name, "GetDefaultAttributeSet")) {
            int at, start;
            lg__at_reply(m, "a{ss}"); at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start); lg__at_send();
        } else if (!strcmp(name, "GetAttributeValue")) lg__at_str(m, "");
        else if (!strcmp(name, "GetCharacterExtents") || !strcmp(name, "GetRangeExtents")) {
            unsigned int coords;
            lg__dr_i(&r); if (name[3] == 'R') lg__dr_i(&r);
            coords = lg__dr_u(&r);
            lg__at_extents(obj, coords, &x, &y, &cw, &ch);
            lg__at_reply(m, "iiii"); lg__dw_i(w, x); lg__dw_i(w, y); lg__dw_i(w, cw); lg__dw_i(w, ch); lg__at_send();
        } else if (!strcmp(name, "GetOffsetAtPoint")) lg__at_int(m, 0);
        else lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
        return;
    }
    if (!strcmp(iface, "org.a11y.atspi.EditableText") && a && (a->state & LG_ACCESS_EDITABLE)) {
        if (!strcmp(name, "SetTextContents")) { lg_access_do(a->id, LG_ACCESS_SET_TEXT, 0, lg__dr_s(&r)); lg__at_bool(m, 1); }
        else if (!strcmp(name, "InsertText")) { int at = lg__dr_i(&r); const char *s = lg__dr_s(&r); lg__at_edit(a, at, at, s); lg__at_bool(m, 1); }
        else if (!strcmp(name, "DeleteText")) { int from = lg__dr_i(&r), to = lg__dr_i(&r); lg__at_edit(a, from, to, ""); lg__at_bool(m, 1); }
        else lg__at_bool(m, 0);
        return;
    }
    lg__at_fail(m, "org.freedesktop.DBus.Error.UnknownMethod", name);
}

/* ---- events: what changed, told to whoever listens */
enum { LG__AT_V_INT, LG__AT_V_STR, LG__AT_V_DOUBLE, LG__AT_V_REF };
static void lg__at_event(const char *path, const char *iface, const char *member, const char *detail, int d1, int d2,
                         int kind, int vi, const char *vs, double vd) {
    lg__dw *w = &lg__at.w;
    int at, start;
    lg__dw_begin(w, LG__DB_SIGNAL, 1, ++lg__at.bus.serial, path, iface, member, 0, 0, 0, "siiva{sv}");
    lg__dw_s(w, detail);
    lg__dw_i(w, d1);
    lg__dw_i(w, d2);
    if (kind == LG__AT_V_STR) { lg__dw_g(w, "s"); lg__dw_s(w, vs); }
    else if (kind == LG__AT_V_DOUBLE) { lg__dw_g(w, "d"); lg__dw_d(w, vd); }
    else if (kind == LG__AT_V_REF) { lg__dw_g(w, "(so)"); lg__at_ref(w, vi); }
    else { lg__dw_g(w, "i"); lg__dw_i(w, vi); }
    at = lg__dw_array(w, 8, &start);
    lg__dw_array_end(w, at, start);
    lg__at_send();
}
static void lg__at_object(int obj, const char *member, const char *detail, int d1, int d2, int kind, int vi, const char *vs, double vd) {
    char path[96];
    lg__at_path(obj, path);
    lg__at_event(path, "org.a11y.atspi.Event.Object", member, detail, d1, d2, kind, vi, vs, vd);
}
static void lg__at_state_events(int i, int before, int now) {
    static const struct { int bit; const char *name; } map[] = {
        { LG_ACCESS_FOCUSED, "focused" }, { LG_ACCESS_CHECKED, "checked" }, { LG_ACCESS_SELECTED, "selected" },
        { LG_ACCESS_EXPANDED, "expanded" }, { LG_ACCESS_PRESSED, "pressed" }, { LG_ACCESS_ACTIVE, "active" },
        { LG_ACCESS_BUSY, "busy" }, { LG_ACCESS_INVALID, "invalid-entry" }, { LG_ACCESS_READ_ONLY, "read-only" },
        { LG_ACCESS_EDITABLE, "editable" }, { LG_ACCESS_REQUIRED, "required" }
    };
    int k, changed = before ^ now;
    for (k = 0; k < (int)(sizeof map / sizeof map[0]); k++)
        if (changed & map[k].bit) lg__at_object(i, "StateChanged", map[k].name, (now & map[k].bit) != 0, 0, LG__AT_V_INT, 0, 0, 0);
    if (changed & LG_ACCESS_DISABLED) {
        lg__at_object(i, "StateChanged", "enabled", !(now & LG_ACCESS_DISABLED), 0, LG__AT_V_INT, 0, 0, 0);
        lg__at_object(i, "StateChanged", "sensitive", !(now & LG_ACCESS_DISABLED), 0, LG__AT_V_INT, 0, 0, 0);
    }
    if (changed & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN))
        lg__at_object(i, "StateChanged", "showing", !(now & (LG_ACCESS_HIDDEN | LG_ACCESS_OFFSCREEN)), 0, LG__AT_V_INT, 0, 0, 0);
    if ((changed & LG_ACCESS_FOCUSED) && (now & LG_ACCESS_FOCUSED)) {
        char path[96];
        lg__at_path(i, path);
        lg__at_event(path, "org.a11y.atspi.Event.Focus", "Focus", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
    }
}
/* the text that changed: what went and what came, found by what stayed the same at both ends */
static void lg__at_text_events(int i, const char *was, const char *now) {
    int la = (int)strlen(was), lb = (int)strlen(now), head = 0, tail = 0;
    while (head < la && head < lb && was[head] == now[head]) head++;
    while (head > 0 && ((unsigned char)now[head] & 0xC0) == 0x80) head--;        /* whole characters only */
    while (tail < la - head && tail < lb - head && was[la - 1 - tail] == now[lb - 1 - tail]) tail++;
    while (tail > 0 && ((unsigned char)now[lb - tail] & 0xC0) == 0x80) tail--;
    if (la - head - tail > 0) {
        char *gone = (char *)LOGUIA_MALLOC((size_t)(la - head - tail + 1));
        if (gone) {
            memcpy(gone, was + head, (size_t)(la - head - tail)); gone[la - head - tail] = 0;
            lg__at_object(i, "TextChanged", "delete", lg__ax_chars(was, head), lg__ax_chars(gone, la - head - tail), LG__AT_V_STR, 0, gone, 0);
            LOGUIA_FREE(gone);
        }
    }
    if (lb - head - tail > 0) {
        char *came = (char *)LOGUIA_MALLOC((size_t)(lb - head - tail + 1));
        if (came) {
            memcpy(came, now + head, (size_t)(lb - head - tail)); came[lb - head - tail] = 0;
            lg__at_object(i, "TextChanged", "insert", lg__ax_chars(now, head), lg__ax_chars(came, lb - head - tail), LG__AT_V_STR, 0, came, 0);
            LOGUIA_FREE(came);
        }
    }
}

static int lg__at_connect(void);
/* the session bus said whether assistive technology is on */
static int lg__at_status(lg__dmsg *m) {
    lg__dr r = m->body;
    if (m->type == LG__DB_RETURN && m->reply == lg__at.status_serial && !strcmp(m->sig, "v")) {
        const char *vs = lg__dr_g(&r);
        return !strcmp(vs, "b") && lg__dr_u(&r);
    }
    if (m->type == LG__DB_SIGNAL && m->member && !strcmp(m->member, "PropertiesChanged") && !strncmp(m->sig, "sa{sv}", 6)) {
        int at, end, on = 0;
        lg__dr_s(&r);
        at = (int)lg__dr_u(&r);
        lg__dr_pad(&r, 8);
        end = r.at + at;
        while (r.at < end && !r.bad) {
            const char *key, *vs;
            lg__dr_pad(&r, 8);
            key = lg__dr_s(&r);
            vs = lg__dr_g(&r);
            if (!strcmp(vs, "b")) { unsigned int v = lg__dr_u(&r); if ((!strcmp(key, "IsEnabled") || !strcmp(key, "ScreenReaderEnabled")) && v) on = 1; }
            else lg__dr_skip(&r, &vs, 0);
        }
        return on;
    }
    return 0;
}

LGDEF int lg_atspi_open(const char *app_name, const char *window_title) {
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS"), *force = getenv("LOGUIA_ACCESSIBILITY");
    char fallback[256];
    lg__dw *w = &lg__at.w;
    lg__dmsg m;
    int len, on = 0;
    size_t n;
    lg_atspi_close();
    lg__at.session.fd = lg__at.bus.fd = -1;
    n = strlen(app_name ? app_name : ""); if (n >= sizeof lg__at.app) n = sizeof lg__at.app - 1;
    memcpy(lg__at.app, app_name ? app_name : "", n); lg__at.app[n] = 0;
    lg_atspi_title(window_title);
    lg__at.scale = 1;
    lg__at.active = 1;
    if (force && force[0] == '0') return 0;                 /* switched off on purpose */
    if (!address) {
        const char *run = getenv("XDG_RUNTIME_DIR");
        if (!run || strlen(run) > sizeof fallback - 20) return 0;
        memcpy(fallback, "unix:path=", 10);
        strcpy(fallback + 10, run);
        strcat(fallback, "/bus");
        address = fallback;
    }
    if (!lg__dc_open(&lg__at.session, address)) return 0;
    /* is assistive technology on? and tell us when it comes on */
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/freedesktop/DBus", "org.freedesktop.DBus", "AddMatch", 0, 0, "org.freedesktop.DBus", "s");
    lg__dw_s(w, "type='signal',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',path='/org/a11y/bus'");
    lg__dc_send(&lg__at.session, w);
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/a11y/bus", "org.freedesktop.DBus.Properties", "Get", 0, 0, "org.a11y.Bus", "ss");
    lg__dw_s(w, "org.a11y.Status"); lg__dw_s(w, "IsEnabled");
    lg__at.status_serial = lg__at.session.serial;
    if (lg__dc_send(&lg__at.session, w) && lg__dc_wait(&lg__at.session, lg__at.status_serial, &m, &len)) {
        on = lg__at_status(&m);
        lg__dc_drop(&lg__at.session, len);
    }
    if (on || (force && force[0] == '1')) return lg__at_connect();
    return 1;
}
/* onto the accessibility bus: our objects are there from now on */
static int lg__at_connect(void) {
    lg__dw *w = &lg__at.w;
    lg__dmsg m;
    int len, ok = 0;
    const char *direct = getenv("AT_SPI_BUS_ADDRESS");
    if (lg__at.on) return 1;
    if (direct && *direct) ok = lg__dc_open(&lg__at.bus, direct);
    if (!ok) {
        lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.session.serial, "/org/a11y/bus", "org.a11y.Bus", "GetAddress", 0, 0, "org.a11y.Bus", "");
        if (!lg__dc_send(&lg__at.session, w) || !lg__dc_wait(&lg__at.session, lg__at.session.serial, &m, &len)) return 0;
        if (!strcmp(m.sig, "s")) { lg__dr r = m.body; ok = lg__dc_open(&lg__at.bus, lg__dr_s(&r)); }
        lg__dc_drop(&lg__at.session, len);
    }
    if (!ok) return 0;
    strcpy(lg__at.desktop, "org.a11y.atspi.Registry");
    strcpy(lg__at.desktop_path, LG__AT_ROOT);
    /* "here we are": the registry puts our application under the desktop */
    lg__dw_begin(w, LG__DB_CALL, 0, ++lg__at.bus.serial, LG__AT_ROOT, "org.a11y.atspi.Socket", "Embed", 0, 0, "org.a11y.atspi.Registry", "(so)");
    lg__dw_pad(w, 8); lg__dw_s(w, lg__at.bus.name); lg__dw_s(w, LG__AT_ROOT);
    lg__at.embed_serial = lg__at.bus.serial;
    if (!lg__dc_send(&lg__at.bus, w)) return 0;
    lg__at.on = 1;
    lg__at.told_active = -1;
    lg__dc_close(&lg__at.session);         /* nothing more to hear from it */
    lg_access_enable(1);
    return 1;
}
LGDEF void lg_atspi_title(const char *title) {
    size_t n = strlen(title ? title : "");
    if (n >= sizeof lg__at.title) n = sizeof lg__at.title - 1;
    while (n > 0 && ((unsigned char)title[n] & 0xC0) == 0x80) n--;
    memcpy(lg__at.title, title ? title : "", n);
    lg__at.title[n] = 0;
}
LGDEF int lg_atspi_fd(void) { return lg__at.on ? lg__at.bus.fd : lg__at.session.fd > 0 ? lg__at.session.fd : -1; }
LGDEF int lg_atspi_read(void) {
    lg__dmsg m;
    int len, got;
    if (lg__at.session.fd > 0 && !lg__at.on) {          /* waiting for a screen reader to be switched on */
        if (lg__dc_fill(&lg__at.session, 0) < 0) { lg__dc_close(&lg__at.session); return 0; }
        while (lg__dc_next(&lg__at.session, &m, &len)) {
            int on = lg__at_status(&m);
            lg__dc_drop(&lg__at.session, len);
            if (on) { lg__at_connect(); return 1; }
        }
        return 0;
    }
    if (!lg__at.on) return 0;
    for (got = 0; got < 64; got++) {                    /* what is there now; a flood is answered over the next frames */
        int more = lg__dc_fill(&lg__at.bus, 0);
        if (more < 0) { lg__at.on = 0; lg__dc_close(&lg__at.bus); lg_access_enable(0); return 1; }
        if (!lg__dc_next(&lg__at.bus, &m, &len)) break;
        if (m.type == LG__DB_CALL) lg__at_method(&m);
        else if (m.type == LG__DB_RETURN && m.reply == lg__at.embed_serial && !strcmp(m.sig, "(so)")) {
            lg__dr r = m.body;
            const char *who, *path;
            size_t a, b;
            lg__dr_pad(&r, 8);
            who = lg__dr_s(&r); path = lg__dr_s(&r);
            a = strlen(who); b = strlen(path);
            if (!r.bad && a < sizeof lg__at.desktop && b < sizeof lg__at.desktop_path) { memcpy(lg__at.desktop, who, a + 1); memcpy(lg__at.desktop_path, path, b + 1); }
        }
        lg__dc_drop(&lg__at.bus, len);
    }
    return lg_access_waiting();
}
LGDEF void lg_atspi_window(float x, float y, float scale, int active) {
    lg__at.x = x; lg__at.y = y; lg__at.scale = scale > 0 ? scale : 1;
    lg__at.active = active != 0;
}
LGDEF void lg_atspi_frame(void) {
    int n, i, k, urgent;
    const lg_access_node *a;
    const unsigned int *gone, *gone_in;
    const char *say;
    if (!lg__at.on) return;
    lg__at_children();
    a = lg_access_nodes(&n);
    if (lg__at.told_active != lg__at.active) {           /* the window got or lost the keyboard */
        if (lg__at.told_active >= 0 || lg__at.active) {
            lg__at_event(LG__AT_WINDOW, "org.a11y.atspi.Event.Window", lg__at.active ? "Activate" : "Deactivate", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
            lg__at_object(LG__AT_FRAME, "StateChanged", "active", lg__at.active, 0, LG__AT_V_INT, 0, 0, 0);
        }
        lg__at.told_active = lg__at.active;
    }
    for (i = 0; i < n; i++) {
        const lg_access_node *b;
        int ch = a[i].changes;
        if (!ch) continue;
        if (ch & LG_ACCESS_NEW) {
            if (a[i].parent < 0 || !(a[a[i].parent].changes & LG_ACCESS_NEW))     /* the top of what came: its children come with it */
                lg__at_object(a[i].parent >= 0 ? a[i].parent : LG__AT_FRAME, "ChildrenChanged", "add", lg__at.index[i], 0, LG__AT_V_REF, i, 0, 0);
            if (a[i].state & LG_ACCESS_FOCUSED) lg__at_state_events(i, 0, LG_ACCESS_FOCUSED);
            continue;
        }
        b = lg_access_before(a[i].id);
        if (!b) continue;
        if (ch & LG_ACCESS_NAME_CHANGED) lg__at_object(i, "PropertyChange", "accessible-name", 0, 0, LG__AT_V_STR, 0, lg__at_name(i), 0);
        if (ch & LG_ACCESS_DESCRIPTION_CHANGED) lg__at_object(i, "PropertyChange", "accessible-description", 0, 0, LG__AT_V_STR, 0, a[i].description, 0);
        if ((ch & LG_ACCESS_VALUE_CHANGED) && lg__at_has_value(&a[i]))
            lg__at_object(i, "PropertyChange", "accessible-value", 0, 0, LG__AT_V_DOUBLE, 0, 0, a[i].value);
        if (lg__at_is_text(&a[i]) && ((ch & LG_ACCESS_TEXT_CHANGED) || ((ch & LG_ACCESS_NAME_CHANGED) && lg__at_text(&a[i]) == a[i].name)))
            lg__at_text_events(i, lg__at_text(b), lg__at_text(&a[i]));
        if (ch & LG_ACCESS_STATE_CHANGED) lg__at_state_events(i, b->state, a[i].state);
        if ((ch & LG_ACCESS_CARET_MOVED) && (a[i].state & LG_ACCESS_FOCUSED)) {
            lg__at_object(i, "TextCaretMoved", "", a[i].caret, 0, LG__AT_V_INT, 0, 0, 0);
            if (a[i].selection != b->selection || (a[i].caret != a[i].selection) != (b->caret != b->selection))
                lg__at_object(i, "TextSelectionChanged", "", 0, 0, LG__AT_V_INT, 0, 0, 0);
        }
    }
    k = lg_access_removed(&gone, &gone_in);
    for (i = 0; i < k; i++) {
        int parent = gone_in[i] ? lg_access_find(gone_in[i]) : LG__AT_FRAME;
        char path[96], from[96];
        if (gone_in[i] && parent < 0) continue;            /* its parent went too: that one is told */
        lg__at_id_path(gone[i], path);
        lg__at_path(parent, from);
        {   /* ChildrenChanged "remove", with the child that went */
            lg__dw *w = &lg__at.w;
            int at, start;
            lg__dw_begin(w, LG__DB_SIGNAL, 1, ++lg__at.bus.serial, from, "org.a11y.atspi.Event.Object", "ChildrenChanged", 0, 0, 0, "siiva{sv}");
            lg__dw_s(w, "remove"); lg__dw_i(w, -1); lg__dw_i(w, 0);
            lg__dw_g(w, "(so)"); lg__dw_pad(w, 8); lg__dw_s(w, lg__at.bus.name); lg__dw_s(w, path);
            at = lg__dw_array(w, 8, &start); lg__dw_array_end(w, at, start);
            lg__at_send();
        }
        lg__at_event(path, "org.a11y.atspi.Event.Object", "StateChanged", "defunct", 1, 0, LG__AT_V_INT, 0, 0, 0);
    }
    say = lg_access_announcement(&urgent);
    if (say) lg__at_object(LG__AT_FRAME, "Announcement", "", urgent ? 2 : 1, 0, LG__AT_V_STR, 0, say, 0);
}
LGDEF int lg_atspi_listening(void) { return lg__at.on; }
LGDEF void lg_atspi_close(void) {
    if (lg__at.on) lg_access_enable(0);
    if (lg__at.session.in || lg__at.session.fd > 0) lg__dc_close(&lg__at.session);
    if (lg__at.bus.in || lg__at.bus.fd > 0) lg__dc_close(&lg__at.bus);
    LOGUIA_FREE(lg__at.w.p);
    LOGUIA_FREE(lg__at.first);
    memset(&lg__at, 0, sizeof lg__at);
    lg__at.session.fd = lg__at.bus.fd = -1;
}
