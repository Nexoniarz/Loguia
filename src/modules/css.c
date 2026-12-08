/* .css files for retained trees: a small, fixed subset of CSS (see UI-FORMAT.md). A node's
   style is worked out each frame, laid over lg_style while the node draws, then taken off. */

enum { LG__P_COLOR, LG__P_BACKGROUND, LG__P_BORDER_COLOR, LG__P_ACCENT, LG__P_TITLE, LG__P_SHADOW_COLOR,     /* colours first */
       LG__P_BORDER_WIDTH, LG__P_RADIUS, LG__P_PADDING, LG__P_GAP, LG__P_WIDTH, LG__P_HEIGHT, LG__P_SHADOW,
       LG__P_OPACITY, LG__P_TRANSLATE,
       LG__P_SCALE, LG__P_ROTATE, LG__P_FONT, LG__P_COUNT };
#define LG__COLORS (LG__P_SHADOW_COLOR + 1)
enum { LG__FILL_BACKWARDS = 1, LG__FILL_FORWARDS = 2 };
#define LG__CSS_POINTS 32

typedef struct { int curve, n; float at[LG__CSS_POINTS], value[LG__CSS_POINTS]; } lg__css_ease;    /* curve < 0: linear(...) */
typedef struct {
    char type[16], cls[48], id[48];
    int states, weight;
    unsigned int set;                   /* which properties it gives */
    float value[LG__P_COUNT][4];
    int has_transition;
    float seconds[LG__P_COUNT];
    int ease[LG__P_COUNT];              /* into the sheet's eases */
    int has_animation, plays, alternate, animation_ease;       /* plays: 0 for ever */
    int fill;                           /* LG__FILL_*: what shows before and after */
    float period, delay;
    char animation[48];                 /* "": none */
} lg__css_rule;
typedef struct {                        /* one step of an @keyframes */
    char name[48];
    float at;
    unsigned int set;
    float value[LG__P_COUNT][4];
} lg__css_key;
struct lg__css {
    lg__css_rule *rules;
    int count, cap;
    lg__css_ease *eases;
    int neases, capeases;
    lg__css_key *keys;
    int nkeys, capkeys;
    char *source;
};
struct lg__css_node {                   /* a node's values on their way */
    int started[LG__P_COUNT];
    float now[LG__P_COUNT][4], from[LG__P_COUNT][4], to[LG__P_COUNT][4];
    double when[LG__P_COUNT];
    char animation[48];                 /* the one running, since when, and the frame it was last seen in */
    double began;
    int frame;
};

static void lg__css_free(lg__css *css) {
    if (!css) return;
    LOGUIA_FREE(css->rules); LOGUIA_FREE(css->eases); LOGUIA_FREE(css->keys); LOGUIA_FREE(css->source);
    LOGUIA_FREE(css);
}

/* ---- reading */
typedef struct { const char *p; int line, failed, error_size; char *error; } lg__cp;

static int lg__css_fail(lg__cp *c, const char *what) {
    lg__jp j;
    if (c->failed) return 0;
    c->failed = 1;
    j.error = c->error; j.error_size = c->error_size;
    return lg__ui_fail(&j, c->line, what, 0);
}
static void lg__css_space(lg__cp *c) {
    for (;;) {
        if (*c->p == '\n') { c->line++; c->p++; }
        else if (*c->p == ' ' || *c->p == '\t' || *c->p == '\r') c->p++;
        else if (c->p[0] == '/' && c->p[1] == '*') {
            for (c->p += 2; *c->p && !(c->p[0] == '*' && c->p[1] == '/'); c->p++) if (*c->p == '\n') c->line++;
            if (*c->p) c->p += 2; else lg__css_fail(c, "unfinished comment");
        } else return;
    }
}
static int lg__css_take(lg__cp *c, char ch) {
    lg__css_space(c);
    if (*c->p != ch) return 0;
    c->p++;
    return 1;
}
static int lg__css_word(lg__cp *c, char *out, int size) {
    int n = 0;
    lg__css_space(c);
    while ((*c->p >= 'a' && *c->p <= 'z') || (*c->p >= 'A' && *c->p <= 'Z') || *c->p == '-' || *c->p == '_' || (n && *c->p >= '0' && *c->p <= '9')) {
        if (n >= size - 1) return lg__css_fail(c, "name too long");
        out[n++] = *c->p++;
    }
    out[n] = 0;
    return n;
}
static int lg__css_number(lg__cp *c, float *out) {
    double n = 0, f = 0.1;
    int negative, digits = 0;
    lg__css_space(c);
    negative = *c->p == '-';
    if (negative) c->p++;
    for (; *c->p >= '0' && *c->p <= '9'; c->p++, digits++) n = n * 10 + (*c->p - '0');
    if (*c->p == '.') for (c->p++; *c->p >= '0' && *c->p <= '9'; c->p++, f *= 0.1, digits++) n += (*c->p - '0') * f;
    if (!digits || !(n <= 100000)) return lg__css_fail(c, "expected a number");
    *out = (float)(negative ? -n : n);
    return 1;
}
static int lg__css_length(lg__cp *c, float *out) {      /* pixels, never below 0 */
    if (!lg__css_number(c, out)) return 0;
    if (c->p[0] == 'p' && c->p[1] == 'x') c->p += 2;
    else if (*out != 0) return lg__css_fail(c, "lengths are written in px");
    return *out >= 0 ? 1 : lg__css_fail(c, "a length cannot be negative");
}
static int lg__css_color(lg__cp *c, float *rgba) {
    char word[16];
    int i, n = 0;
    unsigned int digit[8];
    lg__css_space(c);
    if (*c->p == '#') {
        for (c->p++; n < 8; c->p++, n++) {
            int h = *c->p;
            if (h >= '0' && h <= '9') digit[n] = (unsigned int)(h - '0');
            else if (h >= 'a' && h <= 'f') digit[n] = (unsigned int)(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') digit[n] = (unsigned int)(h - 'A' + 10);
            else break;
        }
        rgba[3] = 255;
        if (n == 3 || n == 4) for (i = 0; i < n; i++) rgba[i] = (float)(digit[i] * 17);
        else if (n == 6 || n == 8) for (i = 0; i < n / 2; i++) rgba[i] = (float)(digit[2 * i] * 16 + digit[2 * i + 1]);
        else return lg__css_fail(c, "a colour is #rgb, #rgba, #rrggbb or #rrggbbaa");
        return 1;
    }
    if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a colour");
    if (!strcmp(word, "transparent")) { rgba[0] = rgba[1] = rgba[2] = rgba[3] = 0; return 1; }
    if (!strcmp(word, "white") || !strcmp(word, "black")) { rgba[0] = rgba[1] = rgba[2] = word[0] == 'w' ? 255.0f : 0.0f; rgba[3] = 255; return 1; }
    if (strcmp(word, "rgb") && strcmp(word, "rgba")) return lg__css_fail(c, "unknown colour");
    if (!lg__css_take(c, '(')) return lg__css_fail(c, "expected '('");
    rgba[3] = 255;
    for (i = 0; i < 4; i++) {
        if (i == 3 && !lg__css_take(c, ',')) break;
        if (i && i < 3 && !lg__css_take(c, ',')) return lg__css_fail(c, "expected ','");
        if (!lg__css_number(c, &rgba[i])) return 0;
        if (i == 3) rgba[i] *= 255;
        rgba[i] = lg__clamp(rgba[i], 0, 255);
    }
    return lg__css_take(c, ')') ? 1 : lg__css_fail(c, "expected ')'");
}
/* linear(0, 0.4 20%, 1.1 60%, 1): any curve at all, as points */
static int lg__css_points(lg__cp *c, lg__css_ease *e) {
    int i, j;
    e->curve = -1; e->n = 0;
    if (!lg__css_take(c, '(')) return lg__css_fail(c, "expected '('");
    do {
        float value, pct;
        int stops = 0;
        if (!lg__css_number(c, &value)) return 0;
        for (;;) {
            lg__css_space(c);
            if (stops == 2 || !((*c->p >= '0' && *c->p <= '9') || *c->p == '.' || *c->p == '-')) break;
            if (!lg__css_number(c, &pct) || *c->p++ != '%') return lg__css_fail(c, "a position ends in %");
            if (e->n >= LG__CSS_POINTS) return lg__css_fail(c, "too many points");
            e->at[e->n] = pct / 100; e->value[e->n++] = value; stops++;
        }
        if (!stops) {
            if (e->n >= LG__CSS_POINTS) return lg__css_fail(c, "too many points");
            e->at[e->n] = -1e9f; e->value[e->n++] = value;          /* its place is worked out below */
        }
    } while (lg__css_take(c, ','));
    if (!lg__css_take(c, ')')) return lg__css_fail(c, "expected ')'");
    if (e->n < 2) return lg__css_fail(c, "linear() needs at least two points");
    if (e->at[0] < -1e8f) e->at[0] = 0;
    if (e->at[e->n - 1] < -1e8f) e->at[e->n - 1] = lg__max(1, e->at[e->n - 2]);
    for (i = 1; i < e->n; i = j + 1) {          /* points without a position are spread evenly */
        for (j = i; e->at[j] < -1e8f; j++) ;
        for (; i < j; i++) e->at[i] = e->at[i - 1] + (e->at[j] - e->at[i - 1]) / (float)(j - i + 1);
        if (e->at[j] < e->at[j - 1]) e->at[j] = e->at[j - 1];
    }
    return 1;
}
static const struct { const char *name; int prop; } lg__css_names[] = {
    {"color", LG__P_COLOR}, {"background", LG__P_BACKGROUND}, {"background-color", LG__P_BACKGROUND},
    {"border-color", LG__P_BORDER_COLOR}, {"accent-color", LG__P_ACCENT}, {"title-background", LG__P_TITLE}, {"border-width", LG__P_BORDER_WIDTH},
    {"border-radius", LG__P_RADIUS}, {"padding", LG__P_PADDING}, {"gap", LG__P_GAP}, {"width", LG__P_WIDTH},
    {"height", LG__P_HEIGHT}, {"box-shadow", LG__P_SHADOW},
    {"opacity", LG__P_OPACITY}, {"translate", LG__P_TRANSLATE},
    {"scale", LG__P_SCALE}, {"rotate", LG__P_ROTATE}, {"font-size", LG__P_FONT}
};
static int lg__css_prop(const char *name) {
    int i;
    for (i = 0; i < (int)(sizeof lg__css_names / sizeof lg__css_names[0]); i++)
        if (!strcmp(name, lg__css_names[i].name)) return lg__css_names[i].prop;
    return -1;
}
static int lg__css_time(lg__cp *c, float *out) {
    if (!lg__css_number(c, out)) return 0;
    if (c->p[0] == 'm' && c->p[1] == 's') { *out /= 1000; c->p += 2; }
    else if (*c->p == 's') c->p++;
    else return lg__css_fail(c, "a time ends in s or ms");
    return *out >= 0 && *out <= 60 ? 1 : lg__css_fail(c, "time out of range");
}
/* an easing by its name, already read; 0: it is no easing */
static int lg__css_easing(lg__cp *c, const char *word, lg__css_ease *e) {
    if (!strcmp(word, "linear")) {
        lg__css_space(c);
        if (*c->p == '(') return lg__css_points(c, e);
        e->curve = LG_EASE_LINEAR;
    } else if (!strcmp(word, "ease-in")) e->curve = LG_EASE_IN;
    else if (!strcmp(word, "ease-out")) e->curve = LG_EASE_OUT;
    else if (!strcmp(word, "spring")) e->curve = LG_EASE_SPRING;
    else if (!strcmp(word, "ease") || !strcmp(word, "ease-in-out")) e->curve = LG_EASE_IN_OUT;
    else return 0;
    return 1;
}
static int lg__css_keep_ease(lg__cp *c, lg__css *css, const lg__css_ease *e) {
    if (css->neases == css->capeases) {
        int cap = css->capeases * 2 + 8;
        lg__css_ease *more = (lg__css_ease *)LOGUIA_REALLOC(css->eases, (size_t)cap * sizeof *more);
        if (!more) return lg__css_fail(c, "out of memory");
        css->eases = more; css->capeases = cap;
    }
    css->eases[css->neases++] = *e;
    return 1;
}
/* animation: pulse 1s ease-in-out infinite alternate */
static int lg__css_animation(lg__cp *c, lg__css *css, lg__css_rule *r) {
    lg__css_ease e;
    r->has_animation = 1;
    r->plays = 1; r->alternate = 0; r->period = r->delay = 0; r->fill = 0;
    if (!lg__css_word(c, r->animation, sizeof r->animation)) return lg__css_fail(c, "expected a name or none");
    if (!strcmp(r->animation, "none")) { r->animation[0] = 0; return 1; }
    if (!lg__css_time(c, &r->period)) return 0;
    if (!(r->period > 0)) return lg__css_fail(c, "an animation needs a time above 0");
    memset(&e, 0, sizeof e);
    e.curve = LG_EASE_IN_OUT;
    for (;;) {
        char word[32];
        lg__css_space(c);
        if (*c->p == ';' || *c->p == '}' || !*c->p) break;
        if (*c->p >= '0' && *c->p <= '9') {
            const char *at = c->p;
            float n;
            if (!lg__css_number(c, &n)) return 0;
            if (*c->p == 's' || (c->p[0] == 'm' && c->p[1] == 's')) {      /* a second time: the delay */
                c->p = at;
                if (!lg__css_time(c, &r->delay)) return 0;
                continue;
            }
            if (n < 1 || n != (float)(int)n) return lg__css_fail(c, "plays is a whole number");
            r->plays = (int)n;
        } else {
            if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "unexpected text in animation");
            if (!strcmp(word, "infinite")) r->plays = 0;
            else if (!strcmp(word, "alternate")) r->alternate = 1;
            else if (!strcmp(word, "backwards")) r->fill |= LG__FILL_BACKWARDS;
            else if (!strcmp(word, "forwards")) r->fill |= LG__FILL_FORWARDS;
            else if (!strcmp(word, "both")) r->fill |= LG__FILL_BACKWARDS | LG__FILL_FORWARDS;
            else if (!lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown word in animation");
        }
    }
    r->animation_ease = css->neases;
    return lg__css_keep_ease(c, css, &e);
}
/* transition: background 120ms ease-out, border-radius 0.3s spring */
static int lg__css_transition(lg__cp *c, lg__css *css, lg__css_rule *r) {
    r->has_transition = 1;
    memset(r->seconds, 0, sizeof r->seconds);
    do {
        char word[32];
        float time;
        int prop, i;
        lg__css_ease e;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a property, all or none");
        if (!strcmp(word, "none")) return 1;
        prop = !strcmp(word, "all") ? LG__P_COUNT : lg__css_prop(word);
        if (prop < 0) return lg__css_fail(c, "unknown property in transition");
        if (!lg__css_time(c, &time)) return 0;
        memset(&e, 0, sizeof e);
        e.curve = LG_EASE_IN_OUT;
        lg__css_space(c);
        if (*c->p != ',' && *c->p != ';' && *c->p != '}') {
            if (!lg__css_word(c, word, sizeof word) || !lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown easing");
        }
        for (i = 0; i < LG__P_COUNT; i++)
            if (prop == LG__P_COUNT || prop == i) { r->seconds[i] = time; r->ease[i] = css->neases; }
        if (!lg__css_keep_ease(c, css, &e)) return 0;
    } while (lg__css_take(c, ','));
    return 1;
}
static int lg__css_declaration(lg__cp *c, lg__css *css, lg__css_rule *r) {
    char name[32], word[8];
    float *v;
    int prop;
    if (!lg__css_word(c, name, sizeof name)) return lg__css_fail(c, "expected a property");
    if (!lg__css_take(c, ':')) return lg__css_fail(c, "expected ':'");
    if (!strcmp(name, "transition")) return lg__css_transition(c, css, r);
    if (!strcmp(name, "animation")) return lg__css_animation(c, css, r);
    if ((prop = lg__css_prop(name)) < 0) return lg__css_fail(c, "unknown property");
    v = r->value[prop];
    r->set |= 1u << prop;
    if (prop < LG__COLORS) return lg__css_color(c, v);
    if (prop == LG__P_OPACITY) {
        if (!lg__css_number(c, v)) return 0;
        return v[0] >= 0 && v[0] <= 1 ? 1 : lg__css_fail(c, "opacity is 0 to 1");
    }
    if (prop == LG__P_TRANSLATE) {          /* right and down, either may be negative; or none */
        int i;
        v[0] = v[1] = 0;
        lg__css_space(c);
        if (*c->p == 'n') return lg__css_word(c, word, sizeof word) && !strcmp(word, "none") ? 1 : lg__css_fail(c, "expected none or lengths");
        for (i = 0; i < 2; i++) {
            if (!lg__css_number(c, &v[i])) return 0;
            if (c->p[0] == 'p' && c->p[1] == 'x') c->p += 2;
            lg__css_space(c);
            if (*c->p == ';' || *c->p == '}') break;
        }
        return 1;
    }
    if (prop == LG__P_SCALE) {              /* one factor, or across then down */
        if (!lg__css_number(c, &v[0])) return 0;
        v[1] = v[0];
        lg__css_space(c);
        if (*c->p != ';' && *c->p != '}' && !lg__css_number(c, &v[1])) return 0;
        return v[0] >= 0 && v[1] >= 0 && v[0] <= 100 && v[1] <= 100 ? 1 : lg__css_fail(c, "scale is 0 to 100");
    }
    if (prop == LG__P_ROTATE) {             /* clockwise, kept in degrees */
        if (!lg__css_number(c, v)) return 0;
        if (!strncmp(c->p, "deg", 3)) c->p += 3;
        else if (!strncmp(c->p, "turn", 4)) { c->p += 4; v[0] *= 360; }
        else if (v[0] != 0) return lg__css_fail(c, "an angle ends in deg or turn");
        return 1;
    }
    if (prop == LG__P_FONT) {               /* relative to the parent's text */
        if (!lg__css_number(c, v)) return 0;
        if (*c->p == '%') { c->p++; v[0] /= 100; }
        else if (c->p[0] == 'e' && c->p[1] == 'm') c->p += 2;
        else return lg__css_fail(c, "font-size ends in em or %");
        return v[0] >= 0.25f && v[0] <= 16 ? 1 : lg__css_fail(c, "font-size is 25% to 1600%");
    }
    if (prop == LG__P_SHADOW) {             /* none, or a size and maybe a colour */
        lg__css_space(c);
        if (*c->p == 'n') return lg__css_word(c, word, sizeof word) && !strcmp(word, "none") ? (v[0] = 0, 1) : lg__css_fail(c, "expected none or a size");
        if (!lg__css_length(c, v)) return 0;
        lg__css_space(c);
        if (*c->p == ';' || *c->p == '}') return 1;
        r->set |= 1u << LG__P_SHADOW_COLOR;
        return lg__css_color(c, r->value[LG__P_SHADOW_COLOR]);
    }
    if (!lg__css_length(c, v)) return 0;
    if (prop == LG__P_PADDING) {            /* one value, or up-and-down then left-and-right as in CSS */
        v[1] = v[0];
        lg__css_space(c);
        if (*c->p != ';' && *c->p != '}' && !lg__css_length(c, v)) return 0;
    }
    return 1;
}
static int lg__css_selector(lg__cp *c, lg__css_rule *r) {
    static const char *const states[] = {"hover", "active", "focus", "checked"};
    char word[48];
    int parts = 0, i;
    memset(r, 0, sizeof *r);
    lg__css_space(c);
    if (*c->p == '*') { c->p++; parts++; }
    else if (*c->p != '.' && *c->p != '#' && *c->p != ':') {
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a selector");
        for (i = 0; i < (int)(sizeof lg__ui_types / sizeof lg__ui_types[0]) && strcmp(word, lg__ui_types[i]); i++) ;
        if (i == (int)(sizeof lg__ui_types / sizeof lg__ui_types[0])) return lg__css_fail(c, "unknown widget type");
        strcpy(r->type, word);
        r->weight += 1; parts++;
    }
    while (*c->p == '.' || *c->p == '#' || *c->p == ':') {
        char kind = *c->p++;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a name");
        if (kind == ':') {
            for (i = 0; i < 4 && strcmp(word, states[i]); i++) ;
            if (i == 4) return lg__css_fail(c, "the states are :hover, :active, :focus and :checked");
            r->states |= 1 << i; r->weight += 10;
        } else if (kind == '.') {
            if (*r->cls) return lg__css_fail(c, "one class per selector");
            strcpy(r->cls, word); r->weight += 10;
        } else { strcpy(r->id, word); r->weight += 100; }
        parts++;
    }
    return parts ? 1 : lg__css_fail(c, "expected a selector");
}
/* the declarations between braces, the opening one already taken */
static int lg__css_body(lg__cp *c, lg__css *css, lg__css_rule *body) {
    memset(body, 0, sizeof *body);
    while (!lg__css_take(c, '}')) {
        if (!*c->p) return lg__css_fail(c, "expected '}'");
        if (!lg__css_declaration(c, css, body)) return 0;
        if (!lg__css_take(c, ';') && *c->p != '}') return lg__css_fail(c, "expected ';'");
    }
    return !c->failed;
}
static int lg__css_keyframes(lg__cp *c, lg__css *css) {
    char word[48], name[48];
    if (!lg__css_word(c, word, sizeof word) || strcmp(word, "keyframes")) return lg__css_fail(c, "the only @ rule is @keyframes");
    if (!lg__css_word(c, name, sizeof name) || !lg__css_take(c, '{')) return lg__css_fail(c, "expected a name and '{'");
    while (!lg__css_take(c, '}')) {
        int first = css->nkeys, i;
        lg__css_rule body;
        do {                            /* from, to or 50%, maybe several */
            float at;
            lg__css_space(c);
            if (*c->p >= '0' && *c->p <= '9') {
                if (!lg__css_number(c, &at) || *c->p++ != '%' || at > 100) return lg__css_fail(c, "a step is 0% to 100%");
                at /= 100;
            } else {
                if (!lg__css_word(c, word, sizeof word) || (strcmp(word, "from") && strcmp(word, "to"))) return lg__css_fail(c, "expected from, to or a percentage");
                at = word[0] == 't' ? 1.0f : 0.0f;
            }
            if (css->nkeys == css->capkeys) {
                int cap = css->capkeys * 2 + 8;
                lg__css_key *more = (lg__css_key *)LOGUIA_REALLOC(css->keys, (size_t)cap * sizeof *more);
                if (!more) return lg__css_fail(c, "out of memory");
                css->keys = more; css->capkeys = cap;
            }
            memset(&css->keys[css->nkeys], 0, sizeof *css->keys);
            strcpy(css->keys[css->nkeys].name, name);
            css->keys[css->nkeys++].at = at;
        } while (lg__css_take(c, ','));
        if (!lg__css_take(c, '{')) return lg__css_fail(c, "expected '{'");
        if (!lg__css_body(c, css, &body)) return 0;
        if (body.has_transition || body.has_animation) return lg__css_fail(c, "a step holds values only");
        for (i = first; i < css->nkeys; i++) {
            css->keys[i].set = body.set;
            memcpy(css->keys[i].value, body.value, sizeof body.value);
        }
    }
    return 1;
}
static lg__css *lg__css_parse(const char *text, char *error, int error_size) {
    lg__cp c;
    lg__css *css = (lg__css *)LOGUIA_MALLOC(sizeof *css);
    c.p = text; c.line = 1; c.failed = 0; c.error = error; c.error_size = error_size;
    if (error && error_size > 0) error[0] = 0;
    if (!css) { lg__css_fail(&c, "out of memory"); return 0; }
    memset(css, 0, sizeof *css);
    for (;;) {
        int first = css->count, i;
        lg__css_rule body;
        lg__css_space(&c);
        if (!*c.p || c.failed) break;
        if (*c.p == '@') {
            c.p++;
            if (!lg__css_keyframes(&c, css)) break;
            continue;
        }
        do {                                /* a rule for every selector in the list */
            if (css->count == css->cap) {
                int cap = css->cap * 2 + 16;
                lg__css_rule *more = (lg__css_rule *)LOGUIA_REALLOC(css->rules, (size_t)cap * sizeof *more);
                if (!more) { lg__css_fail(&c, "out of memory"); break; }
                css->rules = more; css->cap = cap;
            }
            if (!lg__css_selector(&c, &css->rules[css->count])) break;
            css->count++;
        } while (lg__css_take(&c, ','));
        if (c.failed) break;
        if (!lg__css_take(&c, '{')) { lg__css_fail(&c, "expected '{' (descendant selectors are not supported)"); break; }
        if (!lg__css_body(&c, css, &body)) break;
        for (i = first; i < css->count; i++) {
            lg__css_rule *r = &css->rules[i];
            r->set = body.set; r->has_transition = body.has_transition;
            memcpy(r->value, body.value, sizeof r->value);
            memcpy(r->seconds, body.seconds, sizeof r->seconds);
            memcpy(r->ease, body.ease, sizeof r->ease);
            r->has_animation = body.has_animation; r->plays = body.plays; r->alternate = body.alternate;
            r->animation_ease = body.animation_ease; r->period = body.period;
            r->delay = body.delay; r->fill = body.fill;
            strcpy(r->animation, body.animation);
        }
    }
    if (!c.failed) {                    /* every animation asked for exists */
        int i, k;
        for (i = 0; i < css->count; i++) {
            if (!*css->rules[i].animation) continue;
            for (k = 0; k < css->nkeys && strcmp(css->keys[k].name, css->rules[i].animation); k++) ;
            if (k == css->nkeys) { lg__css_fail(&c, "an animation names no @keyframes"); break; }
        }
    }
    if (c.failed) { lg__css_free(css); return 0; }
    return css;
}

/* ---- applying */
static int lg__css_has_class(const char *list, const char *name) {
    size_t n = strlen(name);
    while (list && *list) {
        const char *end = strchr(list, ' ');
        size_t len = end ? (size_t)(end - list) : strlen(list);
        if (len == n && !memcmp(list, name, n)) return 1;
        list = end ? end + 1 : 0;
    }
    return 0;
}
/* where the value comes from when no rule gives one, so a :hover rule has something to move from */
static int lg__css_slot(int kind, int prop, int states) {
    int hover = states & LG__S_HOVER;
    if (prop == LG__P_COLOR) return kind == LG_NODE_WINDOW ? LG_COL_TITLE_TEXT : LG_COL_TEXT;
    if (prop == LG__P_BORDER_COLOR) return LG_COL_BORDER;
    if (prop == LG__P_ACCENT) return LG_COL_ACCENT;
    if (prop == LG__P_SHADOW_COLOR) return LG_COL_SHADOW;
    if (prop == LG__P_TITLE) return LG_COL_TITLE_ACTIVE;
    switch (kind) {                     /* background */
    case LG_NODE_WINDOW: return LG_COL_WINDOW;
    case LG_NODE_PANEL: return LG_COL_PANEL;
    case LG_NODE_BUTTON: return states & LG__S_ACTIVE ? LG_COL_BUTTON_ACTIVE : hover ? LG_COL_BUTTON_HOVER : LG_COL_BUTTON;
    case LG_NODE_SELECTABLE:
    case LG_NODE_TREE: return states & LG__S_CHECKED ? LG_COL_SELECTED : LG_COL_HOVER;
    default: return hover ? LG_COL_FRAME_HOVER : LG_COL_FRAME;
    }
}
static void lg__css_default(const lg_style *s, int kind, int prop, int states, float *v) {
    v[0] = v[1] = v[2] = v[3] = 0;
    if (prop < LG__COLORS) {
        unsigned int c = s->colors[lg__css_slot(kind, prop, states)];
        v[0] = (float)(c >> 24); v[1] = (float)(c >> 16 & 255); v[2] = (float)(c >> 8 & 255); v[3] = (float)(c & 255);
    } else if (prop == LG__P_OPACITY || prop == LG__P_FONT) v[0] = 1;
    else if (prop == LG__P_SCALE) v[0] = v[1] = 1;
    else if (prop == LG__P_ROTATE) v[0] = 0;
    else if (prop == LG__P_BORDER_WIDTH) v[0] = s->border;
    else if (prop == LG__P_RADIUS) v[0] = s->rounding;
    else if (prop == LG__P_PADDING) { v[0] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_x;
                                      v[1] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_y; }
    else if (prop == LG__P_GAP) v[0] = s->spacing_y;
    else if (prop == LG__P_SHADOW) v[0] = s->material.lift;
}
static float lg__css_curve(const lg__css_ease *e, float t) {
    int i;
    if (e->curve >= 0) return lg_ease(t, e->curve);
    for (i = 1; i < e->n - 1 && t > e->at[i]; i++) ;
    if (e->at[i] <= e->at[i - 1]) return e->value[i];
    return e->value[i - 1] + (e->value[i] - e->value[i - 1]) * (t - e->at[i - 1]) / (e->at[i] - e->at[i - 1]);
}
/* One property `t` of the way (0 to 1) through the animation. 0: its steps do not give it.
   under: the value without the animation, standing in for a missing 0% or 100%; or NULL. */
static int lg__css_step(const lg__css *css, const lg__css_rule *r, int prop, float t, const float *under, float *out) {
    const lg__css_key *a = 0, *b = 0, *k;
    const float *from, *to;
    float at_a, at_b, e;
    int i, given = 0;
    for (i = 0; i < css->nkeys; i++) {
        k = &css->keys[i];
        if (!(k->set >> prop & 1) || strcmp(k->name, r->animation)) continue;
        given = 1;
        if (k->at <= t && (!a || k->at >= a->at)) a = k;
        if (k->at > t && (!b || k->at < b->at)) b = k;
    }
    if (!given) return 0;
    from = a ? a->value[prop] : under ? under : b->value[prop];
    to = b ? b->value[prop] : (a && a->at >= 1) || !under ? a->value[prop] : under;
    at_a = a ? a->at : 0;
    at_b = b ? b->at : 1;
    e = at_b > at_a ? lg__css_curve(&css->eases[r->animation_ease], (t - at_a) / (at_b - at_a)) : 1;
    for (i = 0; i < 4; i++) out[i] = from[i] + (to[i] - from[i]) * e;
    return 1;
}
static unsigned int lg__css_pack(const float *v) {
    unsigned int c = 0;
    int i;
    for (i = 0; i < 4; i++) c = c << 8 | (unsigned int)(lg__clamp(v[i], 0, 255) + 0.5f);    /* a curve may overshoot */
    return c;
}
static void lg__css_put(lg_style *s, int kind, int prop, const float *v) {
    int container = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL;
    float n = lg__max(0, v[0]);
    unsigned int c = prop < LG__COLORS ? lg__css_pack(v) : 0;
    switch (prop) {
    case LG__P_COLOR: s->colors[LG_COL_TEXT] = s->colors[LG_COL_TITLE_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = c; break;
    case LG__P_BACKGROUND:
        if (kind == LG_NODE_WINDOW) s->colors[LG_COL_WINDOW] = c;
        else if (kind == LG_NODE_PANEL) s->colors[LG_COL_PANEL] = c;
        else if (kind == LG_NODE_BUTTON) s->colors[LG_COL_BUTTON] = s->colors[LG_COL_BUTTON_HOVER] = s->colors[LG_COL_BUTTON_ACTIVE] = c;
        else if (kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) s->colors[LG_COL_HOVER] = s->colors[LG_COL_SELECTED] = c;
        else s->colors[LG_COL_FRAME] = s->colors[LG_COL_FRAME_HOVER] = c;
        break;
    case LG__P_BORDER_COLOR: s->colors[LG_COL_BORDER] = c; break;
    case LG__P_ACCENT: s->colors[LG_COL_ACCENT] = c; break;
    case LG__P_SHADOW_COLOR: s->colors[LG_COL_SHADOW] = c; break;
    case LG__P_TITLE: s->colors[LG_COL_TITLE] = s->colors[LG_COL_TITLE_ACTIVE] = c; s->material.title_fade = 0; break;
    case LG__P_BORDER_WIDTH: s->border = n; break;
    case LG__P_RADIUS: s->rounding = n; s->material.pill = 0; break;
    case LG__P_PADDING:
        if (container) s->window_padding = n;
        else { s->padding_x = n; s->padding_y = lg__max(0, v[1]); }
        break;
    case LG__P_GAP: s->spacing_x = s->spacing_y = n; break;
    case LG__P_SHADOW: s->material.lift = n; break;
    }
}
/* Lays the node's style over lg__c.style. width, height: set when a rule gives them, else -1.
   Returns the properties that children inherit, as bits. */
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, float *width, float *height, float *effect) {
    const char *type = kind >= LG_NODE_WINDOW && kind <= LG_NODE_COLUMN ? lg__ui_types[kind - LG_NODE_WINDOW] : "";
    const lg__css_rule *best[LG__P_COUNT], *moving = 0, *playing = 0;
    unsigned int ever = 0, applied = 0;
    lg_style before = lg__c.style;
    int i, p, k;
    float played = -1;                  /* how far through the animation, or -1 */
    memset(best, 0, sizeof best);
    for (i = 0; i < css->count; i++) {
        const lg__css_rule *r = &css->rules[i];
        if ((*r->type && strcmp(r->type, type)) || (*r->id && (!id || strcmp(r->id, id))) ||
            (*r->cls && !lg__css_has_class(classes, r->cls))) continue;
        ever |= r->set;
        if ((r->states & states) != r->states) continue;
        for (p = 0; p < LG__P_COUNT; p++)
            if ((r->set >> p & 1) && (!best[p] || r->weight >= best[p]->weight)) best[p] = r;
        if (r->has_transition && (!moving || r->weight >= moving->weight)) moving = r;
        if (r->has_animation && (!playing || r->weight >= playing->weight)) playing = r;
    }
    if (playing && *playing->animation) {
        /* how it ends: where the last play stopped */
        float end = playing->alternate && playing->plays && !(playing->plays & 1) ? 0.0f : 1.0f;
        double since, turns;
        /* it starts when the node first gets it, and again after the node was away */
        if (strcmp(fx->animation, playing->animation) || fx->frame < lg__c.frame - 1) {
            strcpy(fx->animation, playing->animation);
            fx->began = lg__c.time;
        }
        since = lg__c.time - fx->began - playing->delay;
        turns = since / playing->period;
        if (lg__c.reduced_motion) {
            if (playing->fill & LG__FILL_FORWARDS) played = end;
        } else if (since < 0) {
            if (playing->fill & LG__FILL_BACKWARDS) played = 0;
            lg_request_frame();
        } else if (!playing->plays || turns < playing->plays) {
            double whole = (double)(uint64_t)turns;
            played = (float)(turns - whole);
            if (playing->alternate && ((uint64_t)turns & 1)) played = 1 - played;
            lg_request_frame();
        } else if (playing->fill & LG__FILL_FORWARDS) played = end;
    } else fx->animation[0] = 0;
    fx->frame = lg__c.frame;
    *width = *height = -1;
    effect[0] = effect[3] = effect[4] = 1;              /* opacity, right, down, scale across, down, degrees */
    effect[1] = effect[2] = effect[5] = 0;
    for (p = 0; p < LG__P_COUNT; p++) {
        float target[4], step[4], *now = fx->now[p], seconds = moving ? moving->seconds[p] : 0;
        const float *shown = now;
        if (!(ever >> p & 1)) {         /* no rule gives it; an animation still may */
            float under[4];
            int sized = p == LG__P_WIDTH || p == LG__P_HEIGHT;
            fx->started[p] = 0;
            if (played < 0) continue;
            lg__css_default(&before, kind, p, states, under);
            if (!lg__css_step(css, playing, p, played, sized ? 0 : under, step)) continue;
            shown = step;
            goto put;
        }
        if (best[p]) memcpy(target, best[p]->value[p], sizeof target);
        else if (p == LG__P_WIDTH || p == LG__P_HEIGHT) {
            fx->started[p] = 0;
            if (played < 0 || !lg__css_step(css, playing, p, played, 0, step)) continue;
            shown = step;
            goto put;
        }
        else lg__css_default(&before, kind, p, states, target);
        if (!fx->started[p] || !(seconds > 0) || lg__c.reduced_motion) {
            fx->started[p] = 1;
            memcpy(now, target, sizeof target); memcpy(fx->to[p], target, sizeof target); memcpy(fx->from[p], target, sizeof target);
            fx->when[p] = -1e9;
        } else {
            float t;
            if (memcmp(target, fx->to[p], sizeof target)) {         /* a new goal: start from what is on screen */
                memcpy(fx->from[p], now, sizeof target); memcpy(fx->to[p], target, sizeof target);
                fx->when[p] = lg__c.time;
            }
            t = (float)((lg__c.time - fx->when[p]) / seconds);
            if (t >= 1) memcpy(now, target, sizeof target);
            else {
                float e = lg__css_curve(&css->eases[moving->ease[p]], lg__max(0, t));
                for (k = 0; k < 4; k++) now[k] = fx->from[p][k] + (fx->to[p][k] - fx->from[p][k]) * e;
                lg_request_frame();
            }
        }
        if (played >= 0 && lg__css_step(css, playing, p, played, now, step)) shown = step;     /* over it, not into it */
    put:
        if (p == LG__P_WIDTH) *width = lg__max(1, shown[0]);
        else if (p == LG__P_HEIGHT) *height = lg__max(1, shown[0]);
        else if (p == LG__P_OPACITY) effect[0] = lg__clamp(shown[0], 0, 1);        /* a spring overshoots */
        else if (p == LG__P_TRANSLATE) { effect[1] = shown[0]; effect[2] = shown[1]; }
        else if (p == LG__P_SCALE) { effect[3] = lg__max(0, shown[0]); effect[4] = lg__max(0, shown[1]); }
        else if (p == LG__P_ROTATE) effect[5] = shown[0];
        else if (p == LG__P_FONT) lg__c.style.font_scale = before.font_scale * lg__clamp(shown[0], 0.25f, 16);
        else lg__css_put(&lg__c.style, kind, p, shown);
        applied |= 1u << p;
    }
    return applied & (1u << LG__P_COLOR | 1u << LG__P_ACCENT | 1u << LG__P_GAP | 1u << LG__P_FONT);
}

static struct lg__css_node *lg__css_node_new(void) {
    struct lg__css_node *fx = (struct lg__css_node *)LOGUIA_MALLOC(sizeof *fx);
    if (fx) memset(fx, 0, sizeof *fx);
    return fx;
}
static void lg__css_inherit(const lg_style *from, unsigned int which) {
    lg_style *s = &lg__c.style;
    if (which >> LG__P_COLOR & 1) {
        s->colors[LG_COL_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = from->colors[LG_COL_SELECTED_TEXT];
        s->colors[LG_COL_TITLE_TEXT] = from->colors[LG_COL_TITLE_TEXT];
    }
    if (which >> LG__P_FONT & 1) s->font_scale = from->font_scale;
    if (which >> LG__P_ACCENT & 1) s->colors[LG_COL_ACCENT] = from->colors[LG_COL_ACCENT];
    if (which >> LG__P_GAP & 1) { s->spacing_x = from->spacing_x; s->spacing_y = from->spacing_y; }
}

LGDEF int lg_ui_style(lg_retained *tree, const char *text, char *error, int error_size) {
    lg__css *css = 0;
    lg_node *n;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || tree->drawing) return 0;
    if (text) {
        if (!(css = lg__css_parse(text, error, error_size))) return 0;
        if (!(css->source = lg__node_copy(text))) { lg__css_free(css); return 0; }
    }
    lg__css_free(tree->css);
    tree->css = css;
    if (!css) for (n = tree->roots.first; n; n = lg__node_following(n)) { LOGUIA_FREE(n->fx); n->fx = 0; }
    lg__node_dirty(tree);
    return 1;
}
#ifndef LOGUIA_NO_STDIO
LGDEF int lg_ui_style_file(lg_retained *tree, const char *path, char *error, int error_size) {
    char *text;
    int result;
    if (error && error_size > 0) error[0] = 0;
    if (!tree || !(text = lg__ui_read(path))) return -1;
    if (tree->css && !strcmp(tree->css->source, text)) result = 0;
    else result = lg_ui_style(tree, text, error, error_size) ? 1 : -1;
    LOGUIA_FREE(text);
    return result;
}
#endif
