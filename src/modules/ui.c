/* .ui files: JSON that says what is on screen, built into a retained tree. */

enum { LG__J_NULL, LG__J_BOOL, LG__J_NUMBER, LG__J_STRING, LG__J_ARRAY, LG__J_OBJECT };
typedef struct lg__js {             /* one JSON value */
    int type, line;
    char *key, *str;
    double num;
    struct lg__js *first, *next;
} lg__js;
typedef struct { const char *p; int line, depth, error_size; char *error; } lg__jp;

static int lg__ui_fail(lg__jp *j, int line, const char *what, const char *name) {
    char text[200], number[12];
    int n = 0, i;
    const char *parts[5];
    if (!j->error || j->error_size < 1 || j->error[0]) return 0;      /* the first error is the useful one */
    lg__itoa((unsigned int)line, number);
    parts[0] = "line "; parts[1] = number; parts[2] = ": "; parts[3] = what; parts[4] = name ? name : "";
    for (i = 0; i < 5; i++) { const char *s = parts[i]; while (*s && n < (int)sizeof text - 1) text[n++] = *s++; }
    if (n >= j->error_size) n = j->error_size - 1;
    memcpy(j->error, text, (size_t)n);
    j->error[n] = 0;
    return 0;
}
static void lg__js_free(lg__js *v) {
    while (v) {
        lg__js *next = v->next;
        lg__js_free(v->first);          /* no deeper than the parser allows */
        LOGUIA_FREE(v->key); LOGUIA_FREE(v->str); LOGUIA_FREE(v);
        v = next;
    }
}
static void lg__js_space(lg__jp *j) {
    while (*j->p == ' ' || *j->p == '\t' || *j->p == '\r' || *j->p == '\n') if (*j->p++ == '\n') j->line++;
}
static int lg__js_hex(const char *p, unsigned int *out) {
    int i;
    *out = 0;
    for (i = 0; i < 4; i++) {
        int c = p[i], d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        *out = *out * 16 + (unsigned int)d;
    }
    return 1;
}
static char *lg__js_string(lg__jp *j) {
    const char *end;
    char *out;
    int n = 0;
    if (*j->p != '"') { lg__ui_fail(j, j->line, "expected a string", 0); return 0; }
    for (end = ++j->p; *end && *end != '"'; end++) if (*end == '\\' && end[1]) end++;
    if (!*end) { lg__ui_fail(j, j->line, "unfinished string", 0); return 0; }
    out = (char *)LOGUIA_MALLOC((size_t)(end - j->p) + 1);      /* escapes only get shorter */
    if (!out) { lg__ui_fail(j, j->line, "out of memory", 0); return 0; }
    while (j->p < end) {
        unsigned int c = (unsigned char)*j->p++, low;
        if (c < 32) goto bad;
        if (c != '\\') { out[n++] = (char)c; continue; }
        c = (unsigned char)*j->p++;
        if (c == 'n') out[n++] = '\n';
        else if (c == 't') out[n++] = '\t';
        else if (c == 'r') out[n++] = '\r';
        else if (c == 'b') out[n++] = '\b';
        else if (c == 'f') out[n++] = '\f';
        else if (c == '"' || c == '\\' || c == '/') out[n++] = (char)c;
        else if (c == 'u' && lg__js_hex(j->p, &c)) {
            j->p += 4;
            if (c >= 0xD800 && c < 0xDC00) {
                if (j->p[0] != '\\' || j->p[1] != 'u' || !lg__js_hex(j->p + 2, &low) || low < 0xDC00 || low >= 0xE000) goto bad;
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                j->p += 6;
            } else if (!c || (c >= 0xDC00 && c < 0xE000)) goto bad;
            n += lg__utf8_put(c, out + n);
        } else goto bad;
    }
    j->p++;
    out[n] = 0;
    return out;
bad:
    LOGUIA_FREE(out);
    lg__ui_fail(j, j->line, "bad character or escape in a string", 0);
    return 0;
}
static lg__js *lg__js_value(lg__jp *j) {
    lg__js *v, **tail;
    lg__js_space(j);
    v = (lg__js *)LOGUIA_MALLOC(sizeof *v);
    if (!v) { lg__ui_fail(j, j->line, "out of memory", 0); return 0; }
    memset(v, 0, sizeof *v);
    v->line = j->line;
    if (*j->p == '{' || *j->p == '[') {
        char close = *j->p == '{' ? '}' : ']';
        v->type = close == '}' ? LG__J_OBJECT : LG__J_ARRAY;
        if (++j->depth > 64) { lg__ui_fail(j, j->line, "nested too deeply", 0); goto bad; }
        j->p++;
        lg__js_space(j);
        tail = &v->first;
        while (*j->p != close) {
            char *key = 0;
            if (v->type == LG__J_OBJECT) {
                lg__js_space(j);
                if (!(key = lg__js_string(j))) goto bad;
                lg__js_space(j);
                if (*j->p != ':') { LOGUIA_FREE(key); lg__ui_fail(j, j->line, "expected ':'", 0); goto bad; }
                j->p++;
            }
            if (!(*tail = lg__js_value(j))) { LOGUIA_FREE(key); goto bad; }
            (*tail)->key = key;
            tail = &(*tail)->next;
            lg__js_space(j);
            if (*j->p == ',') {
                j->p++;
                lg__js_space(j);
                if (*j->p == close) { lg__ui_fail(j, j->line, "trailing comma", 0); goto bad; }
            } else if (*j->p != close) { lg__ui_fail(j, j->line, "expected ',' or the end", 0); goto bad; }
        }
        j->p++;
        j->depth--;
    } else if (*j->p == '"') {
        v->type = LG__J_STRING;
        if (!(v->str = lg__js_string(j))) goto bad;
    } else if (!strncmp(j->p, "true", 4)) { v->type = LG__J_BOOL; v->num = 1; j->p += 4; }
    else if (!strncmp(j->p, "false", 5)) { v->type = LG__J_BOOL; j->p += 5; }
    else if (!strncmp(j->p, "null", 4)) { j->p += 4; }
    else {                              /* a number; read by hand, as strtod follows the locale */
        double n = 0, f = 0.1;
        int negative = *j->p == '-', digits = 0, e = 0, down = 0;
        if (negative) j->p++;
        for (; *j->p >= '0' && *j->p <= '9'; j->p++, digits++) n = n * 10 + (*j->p - '0');
        if (*j->p == '.') for (j->p++; *j->p >= '0' && *j->p <= '9'; j->p++, f *= 0.1) n += (*j->p - '0') * f;
        if (digits && (*j->p == 'e' || *j->p == 'E')) {
            j->p++;
            if (*j->p == '-' || *j->p == '+') down = *j->p++ == '-';
            for (; *j->p >= '0' && *j->p <= '9'; j->p++) if (e < 100) e = e * 10 + (*j->p - '0');
            while (e-- > 0) n = down ? n / 10 : n * 10;
        }
        if (!digits || !(n <= 1e30)) { lg__ui_fail(j, j->line, "expected a value", 0); goto bad; }
        v->type = LG__J_NUMBER;
        v->num = negative ? -n : n;
    }
    return v;
bad:
    lg__js_free(v);
    return 0;
}

/* ---- from JSON to nodes */
static const char *const lg__ui_types[] = {      /* in LG_NODE_ order */
    "window", "panel", "tree", "label", "wrapped_label", "button", "checkbox",
    "slider", "input", "editor", "selectable", "progress", "separator",
    "", "row", "column"                           /* "": custom nodes are made in C */
};
static const lg__js *lg__js_get(const lg__js *object, const char *key) {
    const lg__js *v;
    for (v = object->first; v; v = v->next) if (!strcmp(v->key, key)) return v;
    return 0;
}
static int lg__ui_node(lg__jp *j, lg_retained *tree, lg_node *parent, const lg__js *o) {
    static const struct { const char *key; int type; } keys[] = {
        {"type", LG__J_STRING}, {"id", LG__J_STRING}, {"class", LG__J_STRING}, {"label", LG__J_STRING},
        {"text", LG__J_STRING}, {"rect", LG__J_ARRAY}, {"width", LG__J_NUMBER}, {"height", LG__J_NUMBER},
        {"min", LG__J_NUMBER}, {"max", LG__J_NUMBER}, {"capacity", LG__J_NUMBER}, {"value", LG__J_NUMBER},
        {"same_line", LG__J_BOOL}, {"visible", LG__J_BOOL}, {"disabled", LG__J_BOOL}, {"children", LG__J_ARRAY}
    };
    lg_node_desc d;
    lg_node *node;
    const lg__js *v, *child;
    int i, count = (int)(sizeof keys / sizeof keys[0]);
    if (o->type != LG__J_OBJECT) return lg__ui_fail(j, o->line, "a node must be an object", 0);
    memset(&d, 0, sizeof d);
    d.max = 1;
    for (v = o->first; v; v = v->next) {
        for (i = 0; i < count && strcmp(v->key, keys[i].key); i++) ;
        if (i == count) return lg__ui_fail(j, v->line, "unknown key: ", v->key);
        if (v->type != keys[i].type && !(v->type == LG__J_BOOL && !strcmp(v->key, "value")))
            return lg__ui_fail(j, v->line, "wrong kind of value for ", v->key);
        if (lg__js_get(o, v->key) != v) return lg__ui_fail(j, v->line, "given twice: ", v->key);
    }
    if (!(v = lg__js_get(o, "type"))) return lg__ui_fail(j, o->line, "a node needs a type", 0);
    count = (int)(sizeof lg__ui_types / sizeof lg__ui_types[0]);
    for (i = 0; i < count && strcmp(v->str, lg__ui_types[i]); i++) ;
    if (i == count || !*v->str) return lg__ui_fail(j, v->line, "unknown type: ", v->str);
    d.kind = (lg_node_kind)(LG_NODE_WINDOW + i);
    if ((v = lg__js_get(o, "label"))) d.label = v->str;
    if ((v = lg__js_get(o, "min"))) d.min = (float)v->num;
    if ((v = lg__js_get(o, "max"))) d.max = (float)v->num;
    if ((v = lg__js_get(o, "width"))) d.w = (float)v->num;
    if ((v = lg__js_get(o, "height"))) d.h = (float)v->num;
    if ((v = lg__js_get(o, "same_line"))) d.same_line = v->num != 0;
    if ((v = lg__js_get(o, "capacity"))) {
        if (!(v->num >= 0 && v->num <= 1 << 24)) return lg__ui_fail(j, v->line, "capacity out of range", 0);
        d.capacity = (int)v->num;
    }
    if (d.kind == LG_NODE_WINDOW) { d.x = d.y = 20; if (!d.w) d.w = 320; if (!d.h) d.h = 240; }
    if ((v = lg__js_get(o, "rect"))) {
        float r[4];
        for (child = v->first, i = 0; child && i < 4 && child->type == LG__J_NUMBER; child = child->next, i++) r[i] = (float)child->num;
        if (i != 4 || child) return lg__ui_fail(j, v->line, "rect needs four numbers: x, y, width, height", 0);
        d.x = r[0]; d.y = r[1]; d.w = r[2]; d.h = r[3];
    }
    if (!(node = lg_node_add(tree, parent, &d)))
        return lg__ui_fail(j, o->line, "this node cannot go here, or has a bad size or range", 0);
    if ((v = lg__js_get(o, "id"))) {
        if (!*v->str || lg_ui_find(tree, v->str)) return lg__ui_fail(j, v->line, "ids must be unique and not empty: ", v->str);
        if (!(node->name = lg__node_copy(v->str))) return lg__ui_fail(j, v->line, "out of memory", 0);
    }
    if ((v = lg__js_get(o, "class")) && !lg_node_set_class(node, v->str))
        return lg__ui_fail(j, v->line, "out of memory", 0);
    if ((v = lg__js_get(o, "value")) && !lg_node_set_value(node, (float)v->num))
        return lg__ui_fail(j, v->line, "this node takes no value", 0);
    if ((v = lg__js_get(o, "text")) && !lg_node_set_text(node, v->str))
        return lg__ui_fail(j, v->line, "this node takes no text, or the text is too long", 0);
    if ((v = lg__js_get(o, "visible"))) lg_node_set_visible(node, v->num != 0);
    if ((v = lg__js_get(o, "disabled"))) lg_node_set_disabled(node, v->num != 0);
    if ((v = lg__js_get(o, "children")))
        for (child = v->first; child; child = child->next)
            if (!lg__ui_node(j, tree, node, child)) return 0;
    return 1;
}

LGDEF lg_retained *lg_ui_load(const char *json, char *error, int error_size) {
    lg__jp j;
    lg__js *top;
    const lg__js *version, *root, *v;
    lg_retained *tree = 0;
    int ok = 0;
    j.p = json; j.line = 1; j.depth = 0; j.error = error; j.error_size = error_size;
    if (error && error_size > 0) error[0] = 0;
    if (!json || !(top = lg__js_value(&j))) return 0;
    lg__js_space(&j);
    version = top->type == LG__J_OBJECT ? lg__js_get(top, "version") : 0;
    root = top->type == LG__J_OBJECT ? lg__js_get(top, "root") : 0;
    if (*j.p) lg__ui_fail(&j, j.line, "text after the end", 0);
    else if (!version || version->type != LG__J_NUMBER || version->num != 1) lg__ui_fail(&j, top->line, "expected \"version\": 1", 0);
    else if (!root || root->type != LG__J_ARRAY) lg__ui_fail(&j, top->line, "expected a \"root\" array", 0);
    else if (!(tree = lg_retained_create())) lg__ui_fail(&j, 1, "out of memory", 0);
    else {
        ok = 1;
        for (v = root->first; v && ok; v = v->next) ok = lg__ui_node(&j, tree, 0, v);
        if (ok && !(tree->source = lg__node_copy(json))) ok = lg__ui_fail(&j, 1, "out of memory", 0);
    }
    lg__js_free(top);
    if (!ok) { lg_retained_destroy(tree); return 0; }
    return tree;
}

/* the node after n, walking the whole tree without recursion */
static lg_node *lg__node_following(const lg_node *n) {
    if (n->children.first) return n->children.first;
    while (n && !n->next) n = n->parent;
    return n ? n->next : 0;
}
LGDEF lg_node *lg_ui_find(const lg_retained *tree, const char *id) {
    lg_node *n;
    if (!tree || !id) return 0;
    for (n = tree->roots.first; n; n = lg__node_following(n)) if (n->name && !strcmp(n->name, id)) return n;
    return 0;
}

#ifndef LOGUIA_NO_STDIO
static char *lg__ui_read(const char *path) {
    FILE *f = fopen(path, "rb");
    char *text = 0;
    long n;
    if (!f) return 0;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) >= 0 && n < (1 << 24) && !fseek(f, 0, SEEK_SET) &&
        (text = (char *)LOGUIA_MALLOC((size_t)n + 1))) {
        if (fread(text, 1, (size_t)n, f) == (size_t)n) text[n] = 0;
        else { LOGUIA_FREE(text); text = 0; }
    }
    fclose(f);
    return text;
}
LGDEF lg_retained *lg_ui_load_file(const char *path, char *error, int error_size) {
    char *text = lg__ui_read(path);
    lg_retained *tree;
    if (!text) {
        lg__jp j;
        j.error = error; j.error_size = error_size;
        if (error && error_size > 0) error[0] = 0;
        lg__ui_fail(&j, 0, "cannot read ", path);
        return 0;
    }
    tree = lg_ui_load(text, error, error_size);
    LOGUIA_FREE(text);
    return tree;
}
LGDEF int lg_ui_reload_file(lg_retained **tree, const char *path, char *error, int error_size) {
    lg_retained *fresh;
    lg_node *n, *old;
    char *text;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || (*tree && (*tree)->drawing) || !(text = lg__ui_read(path))) return -1;   /* e.g. an editor is saving it */
    if (*tree && (*tree)->source && !strcmp((*tree)->source, text)) { LOGUIA_FREE(text); return 0; }
    fresh = lg_ui_load(text, error, error_size);
    LOGUIA_FREE(text);
    if (!fresh) return -1;
    /* what the user has set or typed stays, in nodes with the same id and type */
    for (n = fresh->roots.first; n; n = lg__node_following(n)) {
        if (!n->name || !(old = lg_ui_find(*tree, n->name)) || old->desc.kind != n->desc.kind) continue;
        n->id = old->id;        /* so a moved window, scrolling and focus stay too */
        if (n->text) lg_node_set_text(n, old->text);
        else if (n->desc.kind != LG_NODE_PROGRESS) lg_node_set_value(n, old->value);
    }
    if (*tree) { fresh->css = (*tree)->css; (*tree)->css = 0; }     /* the style sheet stays */
    lg_retained_destroy(*tree);
    *tree = fresh;
    return 1;
}
#endif
