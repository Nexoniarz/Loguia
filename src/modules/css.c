/* .css files for retained trees: a small, fixed subset of CSS (see UI-FORMAT.md). A node's
   style is worked out each frame, laid over lg_style while the node draws, then taken off. */

enum { LG__P_COLOR, LG__P_BACKGROUND, LG__P_BORDER_COLOR, LG__P_ACCENT, LG__P_TITLE, LG__P_SHADOW_COLOR, LG__P_OUTLINE_COLOR,     /* colours first */
       LG__P_BORDER_WIDTH, LG__P_RADIUS, LG__P_PADDING, LG__P_GAP, LG__P_WIDTH, LG__P_HEIGHT, LG__P_SHADOW,
       LG__P_MARGIN, LG__P_MARGIN_RIGHT, LG__P_MARGIN_BOTTOM, LG__P_MARGIN_LEFT,    /* LG__P_MARGIN: the top one */
       LG__P_MIN_WIDTH, LG__P_MIN_HEIGHT, LG__P_OUTLINE_WIDTH, LG__P_OUTLINE_OFFSET,
       LG__P_OPACITY, LG__P_TRANSLATE,
       LG__P_SCALE, LG__P_ROTATE, LG__P_FONT, LG__P_JUSTIFY, LG__P_ALIGN, LG__P_WRAP, LG__P_COUNT };
#define LG__P_FAMILY LG__P_COUNT        /* a name, not a number: only an inherit bit */
#define LG__P_STYLE (LG__P_COUNT + 1)   /* font-weight and font-style, the same */
#define LG__CSS_ANIMATIONS 4
#define LG__COLORS (LG__P_OUTLINE_COLOR + 1)
enum { LG__FILL_BACKWARDS = 1, LG__FILL_FORWARDS = 2 };
#define LG__CSS_POINTS 32

typedef struct { int curve, n; float at[LG__CSS_POINTS], value[LG__CSS_POINTS]; } lg__css_ease;    /* curve < 0: linear(...) */
typedef struct {
    char name[48];
    int plays, alternate, ease;         /* plays: 0 for ever */
    int fill;                           /* LG__FILL_*: what shows before and after */
    float period, delay;
} lg__css_anim;
enum { LG__INSIDE, LG__CHILD, LG__NEXT, LG__AFTER };       /* "a b", "a > b", "a + b", "a ~ b" */
typedef struct {                        /* another widget in a selector: `panel > .row button` */
    char type[16], cls[96], id[48];
    int states, link;                   /* link: where it is, seen from the part after it */
} lg__css_part;
typedef struct {
    char type[16], cls[96], id[48];     /* cls: class names with spaces between, all needed */
    int states, weight;
    int nup;
    lg__css_part up[3];                 /* nearest first */
    unsigned int set;                   /* which properties it gives */
    float value[LG__P_COUNT][4];
    int has_transition;
    float seconds[LG__P_COUNT];
    int ease[LG__P_COUNT];              /* into the sheet's eases */
    int has_animation, nanimations;
    lg__css_anim animations[LG__CSS_ANIMATIONS];
    char family[32];                    /* "": not given */
    int bold, italic;                   /* 0: not given, 1: no, 2: yes */
    int media, root;                    /* the @media it is in, from 1; root: the :root rule */
    int decl, ndecl;                    /* its --variables and the values that use var() */
    unsigned int late;                  /* what those values may give */
} lg__css_rule;
typedef struct { char name[32], value[160]; int line; } lg__css_decl;
enum { LG__M_MIN_W, LG__M_MAX_W, LG__M_MIN_H, LG__M_MAX_H, LG__M_SCHEME, LG__M_MOTION };
typedef struct { int n; struct { int feature, either; float value; } is[8]; } lg__css_query;   /* either: starts a new "or" */
typedef struct {                        /* one step of an @keyframes */
    char name[48];
    float at;
    int media;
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
    lg__css_decl *decls;
    int ndecls, capdecls;
    lg__css_query *queries;
    int nqueries, capqueries;
    char *source;
};
struct lg__css_node {                   /* a node's values on their way */
    int started[LG__P_COUNT];
    float now[LG__P_COUNT][4], from[LG__P_COUNT][4], to[LG__P_COUNT][4];
    double when[LG__P_COUNT];
    char running[LG__CSS_ANIMATIONS][48];       /* the animations, since when, and the frame last seen in */
    double began[LG__CSS_ANIMATIONS];
    int frame;
};

static void lg__css_free(lg__css *css) {
    if (!css) return;
    LOGUIA_FREE(css->rules); LOGUIA_FREE(css->eases); LOGUIA_FREE(css->keys); LOGUIA_FREE(css->source);
    LOGUIA_FREE(css->decls); LOGUIA_FREE(css->queries);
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
    if (!strcmp(word, "color-mix")) {       /* color-mix(in srgb, #fff 20%, #000): the two, in that share */
        float a[4], b[4], pa = -1, pb = -1, wa, wb, alpha;
        if (!lg__css_take(c, '(')) return lg__css_fail(c, "expected '('");
        if (!lg__css_word(c, word, sizeof word) || strcmp(word, "in") || !lg__css_word(c, word, sizeof word) || strcmp(word, "srgb"))
            return lg__css_fail(c, "color-mix works in srgb: color-mix(in srgb, a 30%, b)");
        if (!lg__css_take(c, ',') || !lg__css_color(c, a)) return lg__css_fail(c, "expected a colour");
        lg__css_space(c);
        if ((*c->p >= '0' && *c->p <= '9') || *c->p == '.') { if (!lg__css_number(c, &pa) || *c->p++ != '%') return lg__css_fail(c, "a share ends in %"); }
        if (!lg__css_take(c, ',') || !lg__css_color(c, b)) return lg__css_fail(c, "expected a colour");
        lg__css_space(c);
        if ((*c->p >= '0' && *c->p <= '9') || *c->p == '.') { if (!lg__css_number(c, &pb) || *c->p++ != '%') return lg__css_fail(c, "a share ends in %"); }
        if (!lg__css_take(c, ')')) return lg__css_fail(c, "expected ')'");
        if (pa < 0 && pb < 0) pa = pb = 50;
        else if (pa < 0) pa = 100 - pb;
        else if (pb < 0) pb = 100 - pa;
        if (pa < 0 || pb < 0 || pa + pb <= 0) return lg__css_fail(c, "the shares must be 0% to 100%");
        wa = pa / (pa + pb); wb = pb / (pa + pb);
        alpha = a[3] * wa + b[3] * wb;
        for (i = 0; i < 3; i++) rgba[i] = alpha > 0 ? (a[i] * a[3] * wa + b[i] * b[3] * wb) / alpha : 0;      /* alpha-weighted, as CSS does */
        rgba[3] = alpha;
        return 1;
    }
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
    {"height", LG__P_HEIGHT}, {"box-shadow", LG__P_SHADOW}, {"margin-top", LG__P_MARGIN}, {"margin-right", LG__P_MARGIN_RIGHT},
    {"margin-bottom", LG__P_MARGIN_BOTTOM}, {"margin-left", LG__P_MARGIN_LEFT}, {"min-width", LG__P_MIN_WIDTH},
    {"min-height", LG__P_MIN_HEIGHT}, {"outline-width", LG__P_OUTLINE_WIDTH}, {"outline-color", LG__P_OUTLINE_COLOR},
    {"outline-offset", LG__P_OUTLINE_OFFSET},
    {"opacity", LG__P_OPACITY}, {"translate", LG__P_TRANSLATE},
    {"scale", LG__P_SCALE}, {"rotate", LG__P_ROTATE}, {"font-size", LG__P_FONT},
    {"justify-content", LG__P_JUSTIFY}, {"align-items", LG__P_ALIGN}, {"flex-wrap", LG__P_WRAP}
};
static int lg__css_prop(const char *name) {
    int i;
    for (i = 0; i < (int)(sizeof lg__css_names / sizeof lg__css_names[0]); i++)
        if (!strcmp(name, lg__css_names[i].name)) return lg__css_names[i].prop;
    return -1;
}
/* the properties a name gives, as bits; the shorthands give several. 0: no such property */
static unsigned int lg__css_bits(const char *name) {
    int prop;
    if (!strcmp(name, "margin")) return 15u << LG__P_MARGIN;
    if (!strcmp(name, "outline")) return 1u << LG__P_OUTLINE_WIDTH | 1u << LG__P_OUTLINE_COLOR;
    if (!strcmp(name, "box-shadow")) return 1u << LG__P_SHADOW | 1u << LG__P_SHADOW_COLOR;
    prop = lg__css_prop(name);
    return prop < 0 ? 0 : 1u << prop;
}
/* the ones it always gives: the colour of `outline` and `box-shadow` may be left out */
static unsigned int lg__css_sure(const char *name) {
    return lg__css_bits(name) & ~(!strcmp(name, "outline") ? 1u << LG__P_OUTLINE_COLOR : !strcmp(name, "box-shadow") ? 1u << LG__P_SHADOW_COLOR : 0u);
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
    r->has_animation = 1;
    r->nanimations = 0;
    do {
        lg__css_anim *a;
        lg__css_ease e;
        if (r->nanimations == LG__CSS_ANIMATIONS) return lg__css_fail(c, "at most 4 animations");
        a = &r->animations[r->nanimations];
        memset(a, 0, sizeof *a);
        a->plays = 1;
        if (!lg__css_word(c, a->name, sizeof a->name)) return lg__css_fail(c, "expected a name or none");
        if (!strcmp(a->name, "none") && !r->nanimations) return 1;
        if (!lg__css_time(c, &a->period)) return 0;
        if (!(a->period > 0)) return lg__css_fail(c, "an animation needs a time above 0");
        memset(&e, 0, sizeof e);
        e.curve = LG_EASE_IN_OUT;
        for (;;) {
            char word[32];
            lg__css_space(c);
            if (*c->p == ';' || *c->p == '}' || *c->p == ',' || !*c->p) break;
            if (*c->p >= '0' && *c->p <= '9') {
                const char *at = c->p;
                float n;
                if (!lg__css_number(c, &n)) return 0;
                if (*c->p == 's' || (c->p[0] == 'm' && c->p[1] == 's')) {      /* a second time: the delay */
                    c->p = at;
                    if (!lg__css_time(c, &a->delay)) return 0;
                    continue;
                }
                if (n < 1 || n != (float)(int)n) return lg__css_fail(c, "plays is a whole number");
                a->plays = (int)n;
            } else {
                if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "unexpected text in animation");
                if (!strcmp(word, "infinite")) a->plays = 0;
                else if (!strcmp(word, "alternate")) a->alternate = 1;
                else if (!strcmp(word, "backwards")) a->fill |= LG__FILL_BACKWARDS;
                else if (!strcmp(word, "forwards")) a->fill |= LG__FILL_FORWARDS;
                else if (!strcmp(word, "both")) a->fill |= LG__FILL_BACKWARDS | LG__FILL_FORWARDS;
                else if (!lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown word in animation");
            }
        }
        a->ease = css->neases;
        if (!lg__css_keep_ease(c, css, &e)) return 0;
        r->nanimations++;
    } while (lg__css_take(c, ','));
    return 1;
}
/* transition: background 120ms ease-out, border-radius 0.3s spring */
static int lg__css_transition(lg__cp *c, lg__css *css, lg__css_rule *r) {
    r->has_transition = 1;
    memset(r->seconds, 0, sizeof r->seconds);
    do {
        char word[32];
        float time;
        unsigned int which;
        int i;
        lg__css_ease e;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a property, all or none");
        if (!strcmp(word, "none")) return 1;
        which = !strcmp(word, "all") ? ~0u : lg__css_bits(word);
        if (!which) return lg__css_fail(c, "unknown property in transition");
        if (!lg__css_time(c, &time)) return 0;
        memset(&e, 0, sizeof e);
        e.curve = LG_EASE_IN_OUT;
        lg__css_space(c);
        if (*c->p != ',' && *c->p != ';' && *c->p != '}') {
            if (!lg__css_word(c, word, sizeof word) || !lg__css_easing(c, word, &e)) return lg__css_fail(c, "unknown easing");
        }
        for (i = 0; i < LG__P_COUNT; i++)
            if (which >> i & 1) { r->seconds[i] = time; r->ease[i] = css->neases; }
        if (!lg__css_keep_ease(c, css, &e)) return 0;
    } while (lg__css_take(c, ','));
    return 1;
}
/* ---- calc(): one unit through + and -, a plain number on one side of * and on the right of / */
typedef struct { double n; char unit[8]; } lg__css_sum;
static int lg__css_calc(lg__cp *c, lg__css_sum *out, int depth);
static int lg__css_factor(lg__cp *c, lg__css_sum *out, int depth) {
    float n;
    int i = 0;
    lg__css_space(c);
    if (*c->p == '(') { c->p++; return lg__css_calc(c, out, depth + 1); }
    if (!strncmp(c->p, "calc(", 5)) { c->p += 5; return lg__css_calc(c, out, depth + 1); }
    if (!lg__css_number(c, &n)) return 0;
    out->n = n;
    while (((*c->p >= 'a' && *c->p <= 'z') || *c->p == '%') && i < 7) out->unit[i++] = *c->p++;
    out->unit[i] = 0;
    return 1;
}
/* after the '(': the sum and its ')' */
static int lg__css_calc(lg__cp *c, lg__css_sum *out, int depth) {
    lg__css_sum total, term, next;
    int sign = 1, first = 1;
    if (depth > 32) return lg__css_fail(c, "calc() nested too deep");
    total.n = 0; total.unit[0] = 0;
    for (;;) {
        char op;
        if (!lg__css_factor(c, &term, depth)) return 0;
        for (;;) {
            lg__css_space(c);
            op = *c->p;
            if (op != '*' && op != '/') break;
            c->p++;
            if (!lg__css_factor(c, &next, depth)) return 0;
            if (op == '*') {
                if (*term.unit && *next.unit) return lg__css_fail(c, "calc() multiplies by a plain number");
                if (*next.unit) strcpy(term.unit, next.unit);
                term.n *= next.n;
            } else {
                if (*next.unit || next.n == 0) return lg__css_fail(c, "calc() divides by a plain number, not 0");
                term.n /= next.n;
            }
        }
        if (!first && strcmp(total.unit, term.unit)) return lg__css_fail(c, "calc() adds values of one unit");
        if (first) strcpy(total.unit, term.unit);
        total.n += sign * term.n;
        first = 0;
        if (*c->p == ')') { c->p++; break; }
        if ((*c->p != '+' && *c->p != '-') || (c->p[-1] != ' ' && c->p[-1] != '\n' && c->p[-1] != '\t') ||
            (c->p[1] != ' ' && c->p[1] != '\n' && c->p[1] != '\t')) return lg__css_fail(c, "calc() needs spaces around + and -");
        sign = *c->p++ == '+' ? 1 : -1;
    }
    if (!(total.n >= -100000 && total.n <= 100000)) return lg__css_fail(c, "calc() out of range");
    *out = total;
    return 1;
}
static int lg__css_add(char *out, int size, int n, char ch) {
    if (n < 0 || n >= size - 2) return -1;
    out[n] = ch;
    return n + 1;
}
/* a number as text, with four decimals at most */
static int lg__css_print(char *out, int size, int n, double v) {
    char digits[24];
    int k = 0, i;
    uint64_t t;
    if (v < 0) { n = lg__css_add(out, size, n, '-'); v = -v; }
    t = (uint64_t)(v * 10000 + 0.5);
    do { digits[k++] = (char)('0' + t % 10); t /= 10; } while (t || k < 5);
    for (i = k - 1; i >= 0; i--) {
        if (i == 3) n = lg__css_add(out, size, n, '.');
        n = lg__css_add(out, size, n, digits[i]);
    }
    return n;
}
/* text with every calc() worked out, ending in ';' as the value parsers expect */
static int lg__css_flatten(lg__cp *at, const char *text, char *out, int size) {
    lg__cp c = *at;
    int n = 0, i;
    c.p = text;
    while (*c.p && n >= 0) {
        if (!strncmp(c.p, "calc(", 5)) {
            lg__css_sum sum;
            c.p += 5;
            if (!lg__css_calc(&c, &sum, 0)) { at->failed = 1; return 0; }
            n = lg__css_print(out, size, n, sum.n);
            for (i = 0; sum.unit[i] && n >= 0; i++) n = lg__css_add(out, size, n, sum.unit[i]);
        } else n = lg__css_add(out, size, n, *c.p++);
    }
    if (n < 0) return lg__css_fail(at, "value too long");
    out[n] = ';'; out[n + 1] = 0;
    return 1;
}
static int lg__css_value(lg__cp *c, lg__css *css, lg__css_rule *r, const char *name) {
    char word[8];
    float *v;
    int prop;
    if (!strcmp(name, "transition")) return lg__css_transition(c, css, r);
    if (!strcmp(name, "animation")) return lg__css_animation(c, css, r);
    if (!strcmp(name, "font-weight") || !strcmp(name, "font-style")) {
        int weight = name[5] == 'w';
        char value[16];
        float n;
        lg__css_space(c);
        if (weight && *c->p >= '0' && *c->p <= '9') {
            if (!lg__css_number(c, &n) || n < 100 || n > 900) return lg__css_fail(c, "a weight is 100 to 900");
            r->bold = n >= 600 ? 2 : 1;
            return 1;
        }
        if (lg__css_word(c, value, sizeof value)) {
            if (!strcmp(value, "normal")) { if (weight) r->bold = 1; else r->italic = 1; return 1; }
            if (!strcmp(value, weight ? "bold" : "italic")) { if (weight) r->bold = 2; else r->italic = 2; return 1; }
        }
        return lg__css_fail(c, weight ? "expected normal, bold or a number" : "expected normal or italic");
    }
    if (!strcmp(name, "font-family")) {     /* a name given to lg_font_family, quoted or not */
        char quote;
        int n = 0;
        lg__css_space(c);
        quote = *c->p == '"' || *c->p == '\'' ? *c->p++ : 0;
        while (*c->p && *c->p != '\n' && (quote ? *c->p != quote : *c->p != ';' && *c->p != '}' && *c->p != ' ')) {
            if (n >= (int)sizeof r->family - 1) return lg__css_fail(c, "font-family name too long");
            r->family[n++] = *c->p++;
        }
        r->family[n] = 0;
        if (quote && *c->p++ != quote) return lg__css_fail(c, "unfinished name");
        return n ? 1 : lg__css_fail(c, "expected a name");
    }
    if (!strcmp(name, "outline")) {         /* none, or a width, maybe "solid", maybe a colour */
        r->set |= 1u << LG__P_OUTLINE_WIDTH;
        lg__css_space(c);
        if (*c->p == 'n') return lg__css_word(c, word, sizeof word) && !strcmp(word, "none") ? (r->value[LG__P_OUTLINE_WIDTH][0] = 0, 1) : lg__css_fail(c, "expected none or a width");
        if (!lg__css_length(c, r->value[LG__P_OUTLINE_WIDTH])) return 0;
        lg__css_space(c);
        if (!strncmp(c->p, "solid", 5)) { c->p += 5; lg__css_space(c); }
        if (*c->p == ';' || *c->p == '}') return 1;
        r->set |= 1u << LG__P_OUTLINE_COLOR;
        return lg__css_color(c, r->value[LG__P_OUTLINE_COLOR]);
    }
    if (!strcmp(name, "margin")) {          /* top, right, bottom, left, filled in as in CSS */
        float m[4];
        int n = 0, i;
        do {
            if (!lg__css_length(c, &m[n++])) return 0;
            lg__css_space(c);
        } while (n < 4 && *c->p != ';' && *c->p != '}');
        if (n < 2) m[1] = m[0];
        if (n < 3) m[2] = m[0];
        if (n < 4) m[3] = m[1];
        for (i = 0; i < 4; i++) r->value[LG__P_MARGIN + i][0] = m[i];
        r->set |= 15u << LG__P_MARGIN;
        return 1;
    }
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
    if (prop == LG__P_FONT) {               /* kept as a part of the parent's size, and pixels */
        float n;
        if (!lg__css_number(c, &n)) return 0;
        v[0] = v[1] = 0;
        if (*c->p == '%') { c->p++; v[0] = n / 100; }
        else if (c->p[0] == 'e' && c->p[1] == 'm') { c->p += 2; v[0] = n; }
        else if (c->p[0] == 'p' && c->p[1] == 'x') { c->p += 2; v[1] = n; }
        else return lg__css_fail(c, "font-size ends in px, em or %");
        return (v[1] ? n >= 4 && n <= 400 : v[0] >= 0.25f && v[0] <= 16) ? 1 : lg__css_fail(c, "font-size out of range");
    }
    if (prop == LG__P_JUSTIFY || prop == LG__P_ALIGN || prop == LG__P_WRAP) {
        static const char *const words[3][4] = {{"start", "center", "end", "space-between"},
                                                {"start", "center", "end", 0}, {"nowrap", "wrap", 0, 0}};
        char value[16];
        int i, k = prop - LG__P_JUSTIFY;
        if (lg__css_word(c, value, sizeof value))
            for (i = 0; i < 4 && words[k][i]; i++) if (!strcmp(value, words[k][i])) { v[0] = (float)i; return 1; }
        return lg__css_fail(c, "unknown value");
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
    if (prop == LG__P_OUTLINE_OFFSET) {
        if (!lg__css_number(c, v)) return 0;
        if (c->p[0] == 'p' && c->p[1] == 'x') c->p += 2;
        return 1;
    }
    if (!lg__css_length(c, v)) return 0;
    if (prop == LG__P_PADDING) {            /* one value, or up-and-down then left-and-right as in CSS */
        v[1] = v[0];
        lg__css_space(c);
        if (*c->p != ';' && *c->p != '}' && !lg__css_length(c, v)) return 0;
    }
    if (prop == LG__P_RADIUS) {             /* one to four values, from the top-left, as in CSS */
        float given[4];
        int n = 1, i;
        given[0] = v[0];
        for (; n < 4; n++) {
            lg__css_space(c);
            if (*c->p == ';' || *c->p == '}' || !*c->p) break;
            if (!lg__css_length(c, &given[n])) return 0;
        }
        for (i = 0; i < 4; i++) v[i] = given[i < n ? i : i == 3 && n > 1 ? 1 : 0];
    }
    return 1;
}
static int lg__css_keep_decl(lg__cp *c, lg__css *css, lg__css_rule *r, const char *name, const char *value) {
    lg__css_decl *d;
    size_t n = strlen(value);
    if (n >= sizeof d->value) return lg__css_fail(c, "value too long");
    if (css->ndecls == css->capdecls) {
        int cap = css->capdecls * 2 + 16;
        lg__css_decl *more = (lg__css_decl *)LOGUIA_REALLOC(css->decls, (size_t)cap * sizeof *more);
        if (!more) return lg__css_fail(c, "out of memory");
        css->decls = more; css->capdecls = cap;
    }
    if (!r->ndecl) r->decl = css->ndecls;
    d = &css->decls[css->ndecls++];
    strcpy(d->name, name);
    d->line = c->line;
    memcpy(d->value, value, n + 1);
    r->ndecl++;
    return 1;
}
/* name: value. Values with var() are kept as text until it is known which widget asks. */
static int lg__css_declaration(lg__cp *c, lg__css *css, lg__css_rule *r) {
    char name[32], text[192], flat[192];
    const char *end;
    int depth = 0, var = 0, calc = 0, i, n = 0, lines = 0, line;
    if (!lg__css_word(c, name, sizeof name)) return lg__css_fail(c, "expected a property");
    if (!lg__css_take(c, ':')) return lg__css_fail(c, "expected ':'");
    lg__css_space(c);
    /* the value as text: comments become spaces, and so do line breaks and tabs */
    for (end = c->p; *end && (depth || (*end != ';' && *end != '}')); end++) {
        char ch = *end;
        if (end[0] == '/' && end[1] == '*') {
            for (end += 2; *end && !(end[0] == '*' && end[1] == '/'); end++) lines += *end == '\n';
            if (!*end) return lg__css_fail(c, "unfinished comment");
            end++;
            ch = ' ';
        }
        if (ch != ' ' && !strncmp(end, "var(", 4)) var = 1;
        if (ch != ' ' && !strncmp(end, "calc(", 5)) calc = 1;
        if (ch == '(') depth++;
        else if (ch == ')') depth--;
        else if (ch == '\n') { lines++; ch = ' '; }
        else if (ch == '\t' || ch == '\r') ch = ' ';
        if (ch == ' ' && (!n || text[n - 1] == ' ')) continue;
        if (n < (int)sizeof text - 1) text[n] = ch;
        n++;
    }
    if (depth) return lg__css_fail(c, "unmatched '('");
    if (n >= (int)sizeof text) {                /* plain values are read from the sheet itself, at any length */
        if (var || calc) return lg__css_fail(c, "value too long");
        n = (int)sizeof text - 1;
    }
    while (n && text[n - 1] == ' ') n--;
    text[n] = 0;
    line = c->line;
    if (name[0] == '-' && name[1] == '-') {
        if (!lg__css_keep_decl(c, css, r, name, text)) return 0;
        c->p = end; c->line = line + lines;
        return 1;
    }
    /* A later value replaces what it covers. One that covers only part of an earlier var() is kept
       as text too, so that the two are read in the order written. */
    {
        unsigned int bits = lg__css_bits(name), sure = lg__css_sure(name);
        int after = 0;
        for (i = r->decl; i < r->decl + r->ndecl; i++) {
            unsigned int old = css->decls[i].name[0] == '-' ? 0 : lg__css_bits(css->decls[i].name);
            if (old && !(old & ~sure)) css->decls[i].name[0] = 0;
            else if (old & bits) after = 1;
        }
        if (var) {
            if (!bits) return lg__css_fail(c, "var() cannot be used for this property");
            r->late |= bits;
        }
        if (var || after) {
            if (!lg__css_keep_decl(c, css, r, name, text)) return 0;
            if (var) { c->p = end; c->line = line + lines; return 1; }
        }
    }
    if (calc) {
        lg__cp sub;
        if (!lg__css_flatten(c, text, flat, (int)sizeof flat)) return 0;
        sub = *c; sub.p = flat;
        if (!lg__css_value(&sub, css, r, name) || !lg__css_take(&sub, ';')) { c->failed = sub.failed; return lg__css_fail(c, "unexpected text in a value"); }
        c->p = end; c->line = line + lines;
        return 1;
    }
    return lg__css_value(c, css, r, name);
}
/* every name in `wanted` is in `list` */
static int lg__css_has_class(const char *list, const char *name);
static int lg__css_has_all(const char *list, const char *wanted) {
    while (*wanted) {
        char one[48];
        size_t n = 0;
        while (*wanted && *wanted != ' ' && n < sizeof one - 1) one[n++] = *wanted++;
        one[n] = 0;
        while (*wanted == ' ') wanted++;
        if (!lg__css_has_class(list, one)) return 0;
    }
    return 1;
}
static const char *const lg__css_extra[] = {"radio", "toggle", "spin", "toolbar", "list", "splitter", "image",
    "header", "menubar", "menu", "menuitem", "combo", "tabs", "table", "popup", "tooltip", "tab", "tr", "td", "th"};
static const char *lg__css_type(int kind) {
    if (kind >= LG_NODE_WINDOW && kind <= LG_NODE_COLUMN) return lg__ui_types[kind - LG_NODE_WINDOW];
    return kind >= LG__CSS_RADIO && kind < LG__CSS_END ? lg__css_extra[kind - LG__CSS_RADIO] : "";
}
/* one compound selector: button.primary:hover */
static int lg__css_compound(lg__cp *c, lg__css_rule *r) {
    static const char *const states[] = {"hover", "active", "focus", "checked", "disabled", "focus-visible", "selected"};
    static const int bits[] = {LG__S_HOVER, LG__S_ACTIVE, LG__S_FOCUS, LG__S_CHECKED, LG__S_DISABLED, LG__S_VISIBLE, LG__S_CHECKED};
    char word[48];
    int parts = 0, i;
    lg__css_space(c);
    if (*c->p == '*') { c->p++; parts++; }
    else if (*c->p != '.' && *c->p != '#' && *c->p != ':') {
        int kind;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a selector");
        for (kind = LG_NODE_WINDOW; kind < LG__CSS_END && strcmp(word, lg__css_type(kind)); kind++) ;
        if (kind == LG__CSS_END) return lg__css_fail(c, "unknown widget type");
        strcpy(r->type, word);
        r->weight += 1; parts++;
    }
    while (*c->p == '.' || *c->p == '#' || *c->p == ':') {
        char kind = *c->p++;
        if (!lg__css_word(c, word, sizeof word)) return lg__css_fail(c, "expected a name");
        if (kind == ':') {
            if (!strcmp(word, "root") && !parts) { r->root = 1; return 1; }
            for (i = 0; i < 7 && strcmp(word, states[i]); i++) ;
            if (i == 7) return lg__css_fail(c, "unknown state");
            r->states |= bits[i]; r->weight += 10;
        } else if (kind == '.') {
            size_t n = strlen(r->cls);
            if (n + strlen(word) + 2 > sizeof r->cls) return lg__css_fail(c, "too many classes");
            if (n) r->cls[n++] = ' ';
            strcpy(r->cls + n, word); r->weight += 10;
        } else { strcpy(r->id, word); r->weight += 100; }
        parts++;
    }
    return parts ? 1 : lg__css_fail(c, "expected a selector");
}
/* compounds separated by spaces or '>': the last is the widget, those before are around it */
static int lg__css_selector(lg__cp *c, lg__css_rule *r) {
    memset(r, 0, sizeof *r);
    if (!lg__css_compound(c, r)) return 0;
    for (;;) {
        lg__css_part above;
        int link = LG__INSIDE, i;
        lg__css_space(c);
        if (*c->p == ',' || *c->p == '{' || !*c->p) return 1;
        if (r->root) return lg__css_fail(c, ":root stands alone");
        if (*c->p == '>') { c->p++; link = LG__CHILD; }
        else if (*c->p == '+') { c->p++; link = LG__NEXT; }
        else if (*c->p == '~') { c->p++; link = LG__AFTER; }
        if (r->nup == 3) return lg__css_fail(c, "a selector has at most 4 parts");
        for (i = r->nup; i > 0; i--) r->up[i] = r->up[i - 1];
        strcpy(above.type, r->type); strcpy(above.cls, r->cls); strcpy(above.id, r->id);
        above.states = r->states; above.link = link;
        r->up[0] = above; r->nup++;
        r->type[0] = r->cls[0] = r->id[0] = 0; r->states = 0;
        if (!lg__css_compound(c, r)) return 0;
    }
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
static int lg__css_keyframes(lg__cp *c, lg__css *css, int media) {
    char word[48], name[48];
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
            css->keys[css->nkeys].media = media;
            css->keys[css->nkeys++].at = at;
        } while (lg__css_take(c, ','));
        if (!lg__css_take(c, '{')) return lg__css_fail(c, "expected '{'");
        if (!lg__css_body(c, css, &body)) return 0;
        if (body.has_transition || body.has_animation || *body.family || body.bold || body.italic || body.ndecl) return lg__css_fail(c, "a step holds plain values only");
        for (i = first; i < css->nkeys; i++) {
            css->keys[i].set = body.set;
            memcpy(css->keys[i].value, body.value, sizeof body.value);
        }
    }
    return 1;
}
/* (min-width: 600px) and (prefers-color-scheme: dark), ... up to the '{' */
static int lg__css_media(lg__cp *c, lg__css *css) {
    static const char *const features[] = {"min-width", "max-width", "min-height", "max-height", "prefers-color-scheme", "prefers-reduced-motion"};
    lg__css_query *q;
    char word[32];
    int either = 1, i;
    if (css->nqueries == css->capqueries) {
        int cap = css->capqueries * 2 + 8;
        lg__css_query *more = (lg__css_query *)LOGUIA_REALLOC(css->queries, (size_t)cap * sizeof *more);
        if (!more) return lg__css_fail(c, "out of memory");
        css->queries = more; css->capqueries = cap;
    }
    q = &css->queries[css->nqueries++];
    q->n = 0;
    for (;;) {
        float value = 0;
        if (q->n == 8) return lg__css_fail(c, "media query too long");
        if (!lg__css_take(c, '(') || !lg__css_word(c, word, sizeof word) || !lg__css_take(c, ':')) return lg__css_fail(c, "expected (feature: value)");
        for (i = 0; i < 6 && strcmp(word, features[i]); i++) ;
        if (i == 6) return lg__css_fail(c, "unknown media feature");
        if (i < LG__M_SCHEME) { if (!lg__css_length(c, &value)) return 0; }
        else {
            const char *yes = i == LG__M_SCHEME ? "dark" : "reduce", *no = i == LG__M_SCHEME ? "light" : "no-preference";
            if (!lg__css_word(c, word, sizeof word) || (strcmp(word, yes) && strcmp(word, no))) return lg__css_fail(c, "unknown media value");
            value = !strcmp(word, yes) ? 1.0f : 0.0f;
        }
        if (!lg__css_take(c, ')')) return lg__css_fail(c, "expected ')'");
        q->is[q->n].feature = i; q->is[q->n].value = value; q->is[q->n++].either = either;
        if (lg__css_take(c, '{')) return 1;
        if (lg__css_take(c, ',')) either = 1;
        else if (lg__css_word(c, word, sizeof word) && !strcmp(word, "and")) either = 0;
        else return lg__css_fail(c, "expected 'and', ',' or '{'");
    }
}
static lg__css *lg__css_parse(const char *text, char *error, int error_size) {
    lg__cp c;
    lg__css *css = (lg__css *)LOGUIA_MALLOC(sizeof *css);
    int media = 0;
    c.p = text; c.line = 1; c.failed = 0; c.error = error; c.error_size = error_size;
    if (error && error_size > 0) error[0] = 0;
    if (!css) { lg__css_fail(&c, "out of memory"); return 0; }
    memset(css, 0, sizeof *css);
    for (;;) {
        int first = css->count, i;
        lg__css_rule body;
        lg__css_space(&c);
        if (c.failed) break;
        if (!*c.p) { if (media) lg__css_fail(&c, "expected '}'"); break; }
        if (media && *c.p == '}') { c.p++; media = 0; continue; }
        if (*c.p == '@') {
            char word[16];
            c.p++;
            if (!lg__css_word(&c, word, sizeof word)) word[0] = 0;
            if (!strcmp(word, "keyframes")) { if (!lg__css_keyframes(&c, css, media)) break; }
            else if (!strcmp(word, "media") && !media) { if (!lg__css_media(&c, css)) break; media = css->nqueries; }
            else { lg__css_fail(&c, "the @ rules are @media and @keyframes"); break; }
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
        if (!lg__css_take(&c, '{')) { lg__css_fail(&c, "expected '{'"); break; }
        if (!lg__css_body(&c, css, &body)) break;
        for (i = first; i < css->count; i++) {
            lg__css_rule *r = &css->rules[i];
            r->set = body.set; r->has_transition = body.has_transition;
            memcpy(r->value, body.value, sizeof r->value);
            memcpy(r->seconds, body.seconds, sizeof r->seconds);
            memcpy(r->ease, body.ease, sizeof r->ease);
            r->has_animation = body.has_animation; r->nanimations = body.nanimations;
            memcpy(r->animations, body.animations, sizeof r->animations);
            strcpy(r->family, body.family);
            r->bold = body.bold; r->italic = body.italic;
            r->decl = body.decl; r->ndecl = body.ndecl; r->late = body.late; r->media = media;
            if (r->root) {
                int k;
                for (k = body.decl; k < body.decl + body.ndecl; k++) if (css->decls[k].name[0] != '-') lg__css_fail(&c, ":root holds --variables only");
                if (body.set || body.has_transition || body.has_animation || *body.family || body.bold || body.italic) lg__css_fail(&c, ":root holds --variables only");
            }
        }
    }
    if (!c.failed) {                    /* every animation asked for exists */
        int i, k, n;
        for (i = 0; i < css->count; i++)
            for (n = 0; n < css->rules[i].nanimations; n++) {
                for (k = 0; k < css->nkeys && strcmp(css->keys[k].name, css->rules[i].animations[n].name); k++) ;
                if (k == css->nkeys) lg__css_fail(&c, "an animation names no @keyframes");
            }
    }
    if (!c.failed) {                    /* a var() without a fallback names a variable that is set somewhere */
        int i, k;
        for (i = 0; i < css->ndecls && !c.failed; i++) {
            const char *p = css->decls[i].value;
            while ((p = strstr(p, "var(")) != 0) {
                size_t n = 0;
                for (p += 4; *p == ' '; p++) ;
                while (p[n] && p[n] != ' ' && p[n] != ',' && p[n] != ')') n++;
                if (p[n + strspn(p + n, " ")] == ',') continue;
                for (k = 0; k < css->ndecls && !(strlen(css->decls[k].name) == n && !memcmp(css->decls[k].name, p, n)); k++) ;
                if (k == css->ndecls) { c.line = css->decls[i].line; lg__css_fail(&c, "a var() names a variable that is never set"); break; }
            }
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
    if (prop == LG__P_ACCENT || prop == LG__P_OUTLINE_COLOR) return LG_COL_ACCENT;
    if (prop == LG__P_SHADOW_COLOR) return LG_COL_SHADOW;
    if (prop == LG__P_TITLE) return LG_COL_TITLE_ACTIVE;
    switch (kind) {                     /* background */
    case LG__CSS_MENUBAR: case LG__CSS_TABLE: return prop == LG__P_BACKGROUND && kind == LG__CSS_TABLE ? LG_COL_HOVER : LG_COL_TITLE;
    case LG__CSS_POPUP: case LG__CSS_TOOLTIP: return LG_COL_WINDOW;
    case LG__CSS_MENU: case LG__CSS_MENUITEM: return LG_COL_HOVER;
    case LG__CSS_HEADER: case LG__CSS_TABS: return LG_COL_BUTTON;
    case LG__CSS_TAB: return states & LG__S_CHECKED ? LG_COL_BUTTON : hover ? LG_COL_BUTTON_HOVER : LG_COL_FRAME;
    case LG__CSS_LIST: return LG_COL_PANEL;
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
    } else if (prop == LG__P_FONT) { v[0] = 1; v[1] = 0; }
    else if (prop >= LG__P_JUSTIFY) v[0] = 0;
    else if (prop == LG__P_OPACITY) v[0] = 1;
    else if (prop == LG__P_SCALE) v[0] = v[1] = 1;
    else if (prop == LG__P_ROTATE) v[0] = 0;
    else if (prop == LG__P_BORDER_WIDTH) v[0] = s->border;
    else if (prop == LG__P_RADIUS) { int i; for (i = 0; i < 4; i++) v[i] = s->corners_differ ? s->corner[i] : s->rounding; }
    else if (prop == LG__P_PADDING) { v[0] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_x;
                                      v[1] = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL ? s->window_padding : s->padding_y; }
    else if (prop == LG__P_GAP) v[0] = s->spacing_y;
    else if (prop == LG__P_SHADOW) v[0] = s->material.lift;
}
static int lg__css_active(const lg__css *css, int media);
static float lg__css_curve(const lg__css_ease *e, float t) {
    int i;
    if (e->curve >= 0) return lg_ease(t, e->curve);
    for (i = 1; i < e->n - 1 && t > e->at[i]; i++) ;
    if (e->at[i] <= e->at[i - 1]) return e->value[i];
    return e->value[i - 1] + (e->value[i] - e->value[i - 1]) * (t - e->at[i - 1]) / (e->at[i] - e->at[i - 1]);
}
/* One property `t` of the way (0 to 1) through the animation. 0: its steps do not give it.
   under: the value without the animation, standing in for a missing 0% or 100%; or NULL. */
static int lg__css_step(const lg__css *css, const lg__css_anim *anim, int prop, float t, const float *under, float *out) {
    const lg__css_key *a = 0, *b = 0, *k;
    const float *from, *to;
    float at_a, at_b, e;
    int i, given = 0;
    for (i = 0; i < css->nkeys; i++) {
        k = &css->keys[i];
        if (!(k->set >> prop & 1) || strcmp(k->name, anim->name) || !lg__css_active(css, k->media)) continue;
        given = 1;
        if (k->at <= t && (!a || k->at >= a->at)) a = k;
        if (k->at > t && (!b || k->at < b->at)) b = k;
    }
    if (!given) return 0;
    from = a ? a->value[prop] : under ? under : b->value[prop];
    to = b ? b->value[prop] : (a && a->at >= 1) || !under ? a->value[prop] : under;
    at_a = a ? a->at : 0;
    at_b = b ? b->at : 1;
    e = at_b > at_a ? lg__css_curve(&css->eases[anim->ease], (t - at_a) / (at_b - at_a)) : 1;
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
    int container = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL || kind == LG__CSS_LIST || kind == LG__CSS_POPUP;
    float n = lg__max(0, v[0]);
    unsigned int c = prop < LG__COLORS ? lg__css_pack(v) : 0;
    switch (prop) {
    case LG__P_COLOR: s->colors[LG_COL_TEXT] = s->colors[LG_COL_TITLE_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = c; break;
    case LG__P_BACKGROUND:
        if (kind == LG_NODE_WINDOW || kind == LG__CSS_POPUP || kind == LG__CSS_TOOLTIP) s->colors[LG_COL_WINDOW] = c;
        else if (kind == LG_NODE_PANEL || kind == LG__CSS_LIST) s->colors[LG_COL_PANEL] = c;
        else if (kind == LG__CSS_MENUBAR) { s->colors[LG_COL_TITLE] = c; if (s->material.bevel > 1) s->colors[LG_COL_WINDOW] = c; }
        else if (kind == LG__CSS_MENU || kind == LG__CSS_MENUITEM) s->colors[LG_COL_HOVER] = s->colors[LG_COL_SELECTED] = c;
        else if (kind == LG__CSS_TABLE) s->colors[LG_COL_HOVER] = c;
        else if (kind == LG__CSS_HEADER) s->colors[LG_COL_BUTTON] = c;
        else if (kind == LG__CSS_TABS || kind == LG__CSS_TAB) s->colors[LG_COL_BUTTON] = s->colors[LG_COL_BUTTON_HOVER] = s->colors[LG_COL_FRAME] = c;
        else if (kind == LG_NODE_BUTTON) s->colors[LG_COL_BUTTON] = s->colors[LG_COL_BUTTON_HOVER] = s->colors[LG_COL_BUTTON_ACTIVE] = c;
        else if (kind == LG_NODE_SELECTABLE || kind == LG_NODE_TREE) s->colors[LG_COL_HOVER] = s->colors[LG_COL_SELECTED] = c;
        else s->colors[LG_COL_FRAME] = s->colors[LG_COL_FRAME_HOVER] = c;
        break;
    case LG__P_BORDER_COLOR:
        s->colors[LG_COL_BORDER] = c;
        if (kind == LG_NODE_SEPARATOR || kind == LG__CSS_TABS) s->colors[LG_COL_SEPARATOR] = c;      /* their lines */
        break;
    case LG__P_ACCENT: s->colors[LG_COL_ACCENT] = c; break;
    case LG__P_SHADOW_COLOR: s->colors[LG_COL_SHADOW] = c; break;
    case LG__P_TITLE: s->colors[LG_COL_TITLE] = s->colors[LG_COL_TITLE_ACTIVE] = c; s->material.title_fade = 0; break;
    case LG__P_BORDER_WIDTH: s->border = n; break;
    case LG__P_RADIUS: {
        int i;
        for (i = 0; i < 4; i++) { s->corner[i] = lg__max(0, v[i]); n = lg__max(n, s->corner[i]); }
        s->rounding = n;
        s->corners_differ = s->corner[0] != n || s->corner[1] != n || s->corner[2] != n || s->corner[3] != n;
        s->material.pill = 0;
        break;
    }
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
/* Are the rule's other widgets there, from part i on, seen from w? states 0: in whatever state. */
static int lg__css_around(const lg__css_rule *r, int i, const lg__css_who *w, int states) {
    const lg__css_part *p;
    const lg__css_who *x;
    if (i == r->nup) return 1;
    if (!w) return 0;
    p = &r->up[i];
    for (x = p->link >= LG__NEXT ? w->prev : w->up; x; x = p->link == LG__AFTER ? x->prev : x->up) {
        if ((!*p->type || !strcmp(p->type, lg__css_type(x->kind))) && (!*p->id || (x->name && !strcmp(p->id, x->name))) &&
            lg__css_has_all(x->classes, p->cls) && (!states || (p->states & x->states) == p->states) &&
            lg__css_around(r, i + 1, x, states)) return 1;
        if (p->link == LG__CHILD || p->link == LG__NEXT) break;
    }
    return 0;
}
static int lg__css_active(const lg__css *css, int media) {
    const lg__css_query *q;
    int i, all = 0, any = 0;
    if (!media) return 1;
    q = &css->queries[media - 1];
    for (i = 0; i < q->n; i++) {
        float v = q->is[i].value;
        int yes = 0;
        switch (q->is[i].feature) {
        case LG__M_MIN_W: yes = lg__c.w >= v; break;
        case LG__M_MAX_W: yes = lg__c.w <= v; break;
        case LG__M_MIN_H: yes = lg__c.h >= v; break;
        case LG__M_MAX_H: yes = lg__c.h <= v; break;
        case LG__M_SCHEME: yes = !lg__c.prefers_light == (v != 0); break;
        case LG__M_MOTION: yes = !!lg__c.reduced_motion == (v != 0); break;
        }
        if (q->is[i].either) { any |= all; all = yes; } else all &= yes;
    }
    return any | all;
}
static int lg__css_matches(const lg__css_rule *r, const lg__css_who *w) {
    return !r->root && (!*r->type || !strcmp(r->type, lg__css_type(w->kind))) && (!*r->id || (w->name && !strcmp(r->id, w->name))) &&
           lg__css_has_all(w->classes, r->cls) && (r->states & w->states) == r->states && lg__css_around(r, 0, w, 1);
}
/* the --variable as `who` sees it: its own rules, then what is around it, then :root */
static const char *lg__css_lookup(const lg__css *css, const lg__css_who *who, const char *name, const lg__css_who **where) {
    for (;;) {
        const char *found = 0;
        int i, k, weight = -1;
        for (i = 0; i < css->count; i++) {
            const lg__css_rule *r = &css->rules[i];
            if (!r->ndecl || r->weight < weight || !lg__css_active(css, r->media)) continue;
            if (who ? !lg__css_matches(r, who) : !r->root) continue;
            for (k = r->decl; k < r->decl + r->ndecl; k++)
                if (!strcmp(css->decls[k].name, name)) { found = css->decls[k].value; weight = r->weight; }
        }
        if (found || !who) { *where = who; return found; }
        who = who->up;
    }
}
/* from..to with every var() replaced; the length so far, or -1: it comes to nothing */
static int lg__css_resolve(const lg__css *css, const lg__css_who *who, const char *p, const char *end, char *out, int size, int n, int depth) {
    if (depth > 8) return -1;           /* variables that name each other */
    while (p < end && n >= 0) {
        const char *q, *comma = 0, *found;
        const lg__css_who *where;
        char name[32];
        int open = 1, len = 0;
        if (end - p < 4 || strncmp(p, "var(", 4)) { n = lg__css_add(out, size, n, *p++); continue; }
        for (q = p + 4; q < end; q++) {
            if (*q == '(') open++;
            else if (*q == ')') { if (!--open) break; }
            else if (*q == ',' && open == 1 && !comma) comma = q;
        }
        if (q >= end) return -1;
        for (p += 4; *p == ' '; p++) ;
        while (p < (comma ? comma : q) && *p != ' ' && len < 31) name[len++] = *p++;
        name[len] = 0;
        found = lg__css_lookup(css, who, name, &where);
        if (found) n = lg__css_resolve(css, where, found, found + strlen(found), out, size, n, depth + 1);
        else if (comma) {
            for (comma++; *comma == ' '; comma++) ;
            n = lg__css_resolve(css, who, comma, q, out, size, n, depth + 1);
        } else return -1;
        p = q + 1;
    }
    return n;
}
/* the rule's values that use var(), read for this widget; one that comes to nothing is left out */
/* lost: what a failed one would have given */
static void lg__css_late(const lg__css *css, const lg__css_rule *r, const lg__css_who *self, lg__css_rule *out, unsigned int *lost) {
    int i;
    for (i = r->decl; i < r->decl + r->ndecl; i++) {
        const lg__css_decl *d = &css->decls[i];
        char text[192], flat[192];
        lg__cp c;
        int n;
        if (!d->name[0] || d->name[0] == '-') continue;
        n = lg__css_resolve(css, self, d->value, d->value + strlen(d->value), text, (int)sizeof text, 0, 0);
        if (n < 0) { *lost |= lg__css_sure(d->name); continue; }
        text[n] = 0;
        c.p = text; c.line = 1; c.failed = 0; c.error = 0; c.error_size = 0;
        if (!lg__css_flatten(&c, text, flat, (int)sizeof flat)) { *lost |= lg__css_sure(d->name); continue; }
        c.p = flat;
        {
            lg__css_rule one;
            int p;
            memset(&one, 0, sizeof one);
            if (!lg__css_value(&c, (lg__css *)css, &one, d->name) || !lg__css_take(&c, ';')) { *lost |= lg__css_sure(d->name); continue; }
            for (p = 0; p < LG__P_COUNT; p++)
                if (one.set >> p & 1) { out->set |= 1u << p; memcpy(out->value[p], one.value[p], sizeof one.value[p]); }
        }
    }
}
static unsigned int lg__css_apply(const lg__css *css, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, const lg__css_who *self, float *width, float *height, float *effect) {
    const char *type = lg__css_type(kind);
    const lg__css_rule *best[LG__P_COUNT], *moving = 0, *playing = 0;
    unsigned int ever = 0, applied = 0;
    lg_style before = lg__c.style;
    int i, p, k;
    float played[LG__CSS_ANIMATIONS];   /* how far through each animation, or -1 */
    const char *family = 0;
    int familyweight = 0, anyplays = 0;
    const lg__css_rule *bold = 0, *italic = 0;
    float value[LG__P_COUNT][4];
    memset(best, 0, sizeof best);
    for (i = 0; i < css->count; i++) {
        const lg__css_rule *r = &css->rules[i];
        if (r->root || !lg__css_active(css, r->media) || (*r->type && strcmp(r->type, type)) || (*r->id && (!id || strcmp(r->id, id))) ||
            !lg__css_has_all(classes, r->cls) || !lg__css_around(r, 0, self, 0)) continue;
        ever |= r->set | r->late;
        if ((r->states & states) != r->states || !lg__css_around(r, 0, self, 1)) continue;
        if (*r->family && (!family || r->weight >= familyweight)) { family = r->family; familyweight = r->weight; }
        if (r->bold && (!bold || r->weight >= bold->weight)) bold = r;
        if (r->italic && (!italic || r->weight >= italic->weight)) italic = r;
        {
            lg__css_rule late;
            unsigned int lost = 0;
            late.set = 0;
            if (r->ndecl) lg__css_late(css, r, self, &late, &lost);
            for (p = 0; p < LG__P_COUNT; p++) {
                int has_late = late.set >> p & 1, plain = (r->set & ~lost) >> p & 1;      /* a failed var() gives no value */
                if (!(has_late || plain) || (best[p] && r->weight < best[p]->weight)) continue;
                best[p] = r;
                memcpy(value[p], has_late ? late.value[p] : r->value[p], sizeof value[p]);
            }
        }
        if (r->has_transition && (!moving || r->weight >= moving->weight)) moving = r;
        if (r->has_animation && (!playing || r->weight >= playing->weight)) playing = r;
    }
    for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
        const lg__css_anim *a = playing && i < playing->nanimations ? &playing->animations[i] : 0;
        double since, turns;
        float end;
        played[i] = -1;
        if (!a) { fx->running[i][0] = 0; continue; }
        /* how it ends: where the last play stopped */
        end = a->alternate && a->plays && !(a->plays & 1) ? 0.0f : 1.0f;
        /* it starts when the node first gets it, and again after the node was away */
        if (strcmp(fx->running[i], a->name) || fx->frame < lg__c.frame - 1) {
            strcpy(fx->running[i], a->name);
            fx->began[i] = lg__c.time;
        }
        since = lg__c.time - fx->began[i] - a->delay;
        turns = since / a->period;
        if (lg__c.reduced_motion) {
            if (a->fill & LG__FILL_FORWARDS) played[i] = end;
        } else if (since < 0) {
            if (a->fill & LG__FILL_BACKWARDS) played[i] = 0;
            lg_request_frame();
        } else if (!a->plays || turns < a->plays) {
            double whole = (double)(uint64_t)turns;
            played[i] = (float)(turns - whole);
            if (a->alternate && ((uint64_t)turns & 1)) played[i] = 1 - played[i];
            lg_request_frame();
        } else if (a->fill & LG__FILL_FORWARDS) played[i] = end;
        if (played[i] >= 0) anyplays = 1;
    }
    fx->frame = lg__c.frame;
    *width = *height = -1;
    effect[0] = effect[3] = effect[4] = 1;              /* opacity, right, down, scale across, down, degrees */
    effect[1] = effect[2] = effect[5] = effect[6] = effect[7] = effect[8] = 0;     /* then justify, align, wrap */
    for (i = 9; i < LG__EFFECTS; i++) effect[i] = 0;    /* margin, least size, outline width, offset, colour */
    lg__css_default(&before, kind, LG__P_OUTLINE_COLOR, states, effect + 17);
    if (family) lg__c.style.font_face = lg__font_face(family);
    if (bold) lg__c.style.font_style = (lg__c.style.font_style & ~LG_FONT_BOLD) | (bold->bold == 2 ? LG_FONT_BOLD : 0);
    if (italic) lg__c.style.font_style = (lg__c.style.font_style & ~LG_FONT_ITALIC) | (italic->italic == 2 ? LG_FONT_ITALIC : 0);
    for (p = 0; p < LG__P_COUNT; p++) {
        float target[4], step[4], *now = fx->now[p], seconds = moving ? moving->seconds[p] : 0;
        const float *shown = now;
        int sized = p == LG__P_WIDTH || p == LG__P_HEIGHT;
        if (!(ever >> p & 1) || (!best[p] && sized)) {          /* no rule gives it now; an animation still may */
            int found = 0;
            memset(step, 0, sizeof step);
            fx->started[p] = 0;
            if (!anyplays) continue;
            if (!sized) lg__css_default(&before, kind, p, states, step);
            for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
                float under[4];
                memcpy(under, step, sizeof under);
                if (played[i] >= 0 && lg__css_step(css, &playing->animations[i], p, played[i], sized && !found ? 0 : under, step)) found = 1;
            }
            if (!found) continue;
            shown = step;
            goto put;
        }
        if (best[p]) memcpy(target, value[p], sizeof target);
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
        if (anyplays)                   /* over the value, not into it; a later animation over an earlier */
            for (i = 0; i < LG__CSS_ANIMATIONS; i++) {
                float under[4];
                memcpy(under, shown, sizeof under);
                if (played[i] >= 0 && lg__css_step(css, &playing->animations[i], p, played[i], under, step)) shown = step;
            }
    put:
        if (p == LG__P_WIDTH) *width = lg__max(1, shown[0]);
        else if (p == LG__P_HEIGHT) *height = lg__max(1, shown[0]);
        else if (p == LG__P_OPACITY) effect[0] = lg__clamp(shown[0], 0, 1);        /* a spring overshoots */
        else if (p == LG__P_TRANSLATE) { effect[1] = shown[0]; effect[2] = shown[1]; }
        else if (p == LG__P_SCALE) { effect[3] = lg__max(0, shown[0]); effect[4] = lg__max(0, shown[1]); }
        else if (p == LG__P_ROTATE) effect[5] = shown[0];
        else if (p == LG__P_FONT) lg__c.style.font_scale = lg__clamp(before.font_scale * shown[0] + shown[1] / lg__font_em(), 0.25f, 16);
        else if (p >= LG__P_JUSTIFY) effect[6 + p - LG__P_JUSTIFY] = shown[0];
        else if (p >= LG__P_MARGIN && p <= LG__P_MARGIN_LEFT) effect[9 + p - LG__P_MARGIN] = lg__max(0, shown[0]);
        else if (p == LG__P_MIN_WIDTH) effect[13] = shown[0];
        else if (p == LG__P_MIN_HEIGHT) effect[14] = shown[0];
        else if (p == LG__P_OUTLINE_WIDTH) effect[15] = lg__max(0, shown[0]);
        else if (p == LG__P_OUTLINE_OFFSET) effect[16] = shown[0];
        else if (p == LG__P_OUTLINE_COLOR) memcpy(effect + 17, shown, 4 * sizeof *effect);
        else lg__css_put(&lg__c.style, kind, p, shown);
        applied |= 1u << p;
    }
    if (family) applied |= 1u << LG__P_FAMILY;
    if (bold || italic) applied |= 1u << LG__P_STYLE;
    return applied & (1u << LG__P_STYLE | 1u << LG__P_FAMILY | 1u << LG__P_COLOR | 1u << LG__P_ACCENT | 1u << LG__P_GAP | 1u << LG__P_FONT);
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
    if (which >> LG__P_FAMILY & 1) s->font_face = from->font_face;
    if (which >> LG__P_STYLE & 1) s->font_style = from->font_style;
    if (which >> LG__P_FONT & 1) s->font_scale = from->font_scale;
    if (which >> LG__P_ACCENT & 1) s->colors[LG_COL_ACCENT] = from->colors[LG_COL_ACCENT];
    if (which >> LG__P_GAP & 1) { s->spacing_x = from->spacing_x; s->spacing_y = from->spacing_y; }
}

/* Hands a .css width and height to the widget about to be drawn. Returns what was set, as bits 1
   and 2, to take back afterwards in case it was not used. */
static int lg__css_size(int kind, float width, float height) {
    int set = 0;
    switch (kind) {
    case LG_NODE_BUTTON: case LG_NODE_SLIDER: case LG_NODE_INPUT: case LG_NODE_PROGRESS: case LG_NODE_SEPARATOR:
    case LG__CSS_SPIN: case LG__CSS_COMBO: case LG__CSS_IMAGE: case LG__CSS_HEADER:
        if (width > 0) { lg_set_next_width(width); set |= 1; }
        if (height > 0) { lg_set_next_height(height); set |= 2; }
        break;
    case LG_NODE_LABEL: case LG_NODE_WRAPPED_LABEL: case LG_NODE_CHECKBOX: case LG_NODE_SELECTABLE:
    case LG__CSS_RADIO: case LG__CSS_TOGGLE:              /* as wide as their words: a width can only widen them */
        if (width > lg__c.next_min[0]) lg__c.next_min[0] = width;
        if (height > 0) { lg_set_next_height(height); set |= 2; }
        break;
    case LG_NODE_TREE: case LG__CSS_MENU: case LG__CSS_MENUITEM: case LG__CSS_TAB:
        if (height > 0) { lg_set_next_height(height); set |= 2; }
        break;
    }
    return set;
}
static void lg__css_enter(lg__css_scope *s, const lg__css *css, struct lg__css_node *fx, int kind, const char *name,
                          const char *classes, int states, const lg__css_who *self, float *width, float *height) {
    lg__ctx *c = &lg__c;
    s->prior = c->style;
    s->move_x = c->move_x; s->move_y = c->move_y; s->fade = c->fade;
    if (kind == LG_NODE_ROW || kind == LG_NODE_COLUMN || (kind >= LG__CSS_TR && kind <= LG__CSS_TH)) {        /* nothing shows unless a rule asks */
        if (kind < LG__CSS_TR) c->style.padding_x = c->style.padding_y = c->style.border = 0;     /* cells keep theirs */
        c->style.colors[LG_COL_FRAME] = c->style.colors[LG_COL_FRAME_HOVER] = 0;
    }
    s->inherit = lg__css_apply(css, fx, kind, name, classes, states, self, width, height, s->effect);
    s->own = c->style;
    s->rect = lg__r(0, 0, 0, 0);
    s->overlay = kind == LG__CSS_POPUP || kind == LG__CSS_TOOLTIP;
    /* widgets, panels, rows and columns have room around them; windows and bars do not */
    if (kind != LG_NODE_WINDOW && kind != LG__CSS_MENUBAR && kind != LG__CSS_TABLE && kind != LG__CSS_TABS &&
        !(kind >= LG__CSS_TR && kind <= LG__CSS_TH) && kind != LG__CSS_POPUP && kind != LG__CSS_TOOLTIP &&
        kind != LG__CSS_TOOLBAR && kind != LG__CSS_SPLITTER) {
        memcpy(c->next_margin, s->effect + 9, sizeof c->next_margin);
        c->next_min[0] = s->effect[13]; c->next_min[1] = s->effect[14];
        c->place_rect = s->effect[15] > 0 ? &s->rect : 0;
    }
    c->fade = 1 - (1 - s->fade) * s->effect[0];
    /* whole screen pixels, so text stays sharp */
    c->move_x += lg__floor(s->effect[1] * c->pixel_scale + 0.5f) / c->pixel_scale;
    c->move_y += lg__floor(s->effect[2] * c->pixel_scale + 0.5f) / c->pixel_scale;
    s->vertex0 = c->nv; s->cmd0 = c->ncmd; s->clip0 = lg__clip();
}
/* the transform and where it moved to; putting lg_style back is the caller's part */
static void lg__css_leave(lg__css_scope *s) {
    if (lg__c.place_rect == &s->rect) lg__c.place_rect = 0;
    if (s->rect.w > 0) {                /* drawn around, taking no room */
        float grow = s->effect[15] + s->effect[16];
        lg__outline(lg__r(s->rect.x - grow, s->rect.y - grow, s->rect.w + 2 * grow, s->rect.h + 2 * grow), s->effect[15], lg__css_pack(s->effect + 17));
    }
    if (s->effect[3] != 1 || s->effect[4] != 1 || s->effect[5] != 0) {
        int overlays = lg__c.noverlays;
        if (s->overlay) lg__c.noverlays = 0;
        lg__transform(s->vertex0, s->cmd0, s->clip0, s->effect[3], s->effect[4], s->effect[5]);
        lg__c.noverlays = overlays;
    }
    lg__c.move_x = s->move_x; lg__c.move_y = s->move_y; lg__c.fade = s->fade;
}

/* ---- immediate mode: the same rules, with each widget's moving values kept by its id */
#define LG__IM_DEPTH 32
/* one widget of this frame, as selectors see it; in blocks, so they stay where they are */
typedef struct { lg__css_who who; char name[48], classes[96]; } lg__im_seen;
typedef struct lg__im_block { struct lg__im_block *next; int used; lg__im_seen seen[64]; } lg__im_block;
typedef struct {
    unsigned int key;                   /* 0: free */
    int states, frame;
    struct lg__css_node *fx;
} lg__im_item;
typedef struct {
    lg__css_scope scope;
    lg_style saved;                     /* what to put back */
    unsigned int item;
    int kind;
    const void *holds;                  /* a container: what ends it. NULL: a single widget */
    int sized;                          /* LG__SIZED_*: what to take back if the widget did not use it */
    lg__css_who *who;                   /* this one, and ... */
    const lg__css_who *last;            /* ... the latest inside it */
} lg__im_level;
struct lg_stylesheet {
    lg__css *css;
    lg__im_item *items;
    int count, cap;
    int depth, over;                    /* over: widgets nested too deep to be styled */
    unsigned int serial;                /* tells apart widgets that have no id */
    lg__im_level levels[LG__IM_DEPTH];
    lg__im_block *blocks, *block;       /* block: the one being filled */
    const lg__css_who *last;            /* the latest widget that is inside none */
};

static lg__im_item *lg__im_find(lg_stylesheet *s, unsigned int key) {
    unsigned int i;
    if (s->count * 2 >= s->cap) {       /* grow, and drop what has not been drawn for a while */
        int cap = s->cap ? s->cap * 2 : 64, k;
        lg__im_item *more = (lg__im_item *)LOGUIA_MALLOC((size_t)cap * sizeof *more);
        if (!more) return 0;
        memset(more, 0, (size_t)cap * sizeof *more);
        s->count = 0;
        for (k = 0; k < s->cap; k++) {
            lg__im_item *old = &s->items[k];
            if (!old->key) continue;
            if (old->frame < lg__c.frame - 600) { LOGUIA_FREE(old->fx); continue; }
            for (i = old->key & (unsigned int)(cap - 1); more[i].key; i = (i + 1) & (unsigned int)(cap - 1)) ;
            more[i] = *old;
            s->count++;
        }
        LOGUIA_FREE(s->items);
        s->items = more; s->cap = cap;
    }
    for (i = key & (unsigned int)(s->cap - 1); s->items[i].key; i = (i + 1) & (unsigned int)(s->cap - 1))
        if (s->items[i].key == key) return &s->items[i];
    if (!(s->items[i].fx = lg__css_node_new())) return 0;
    s->items[i].key = key; s->items[i].states = 0;
    s->count++;
    return &s->items[i];
}
/* inside a styled container, its own box styles come off a child, and what children inherit stays */
static void lg__im_strip(const lg__css_scope *parent) {
    unsigned char *now = (unsigned char *)&lg__c.style;
    const unsigned char *own = (const unsigned char *)&parent->own, *prior = (const unsigned char *)&parent->prior;
    size_t i;
    for (i = 0; i + 4 <= sizeof(lg_style); i += 4)
        if (memcmp(now + i, own + i, 4) == 0 && memcmp(own + i, prior + i, 4) != 0) memcpy(now + i, prior + i, 4);
    lg__css_inherit(&parent->own, parent->inherit);
}
static void lg__im_unsize(lg__im_level *level) {
    if (level->sized & 1) lg__c.next_w = 0;
    if (level->sized & 2) lg__c.next_h = 0;
    level->sized = 0;
}
static void lg__im_begin(int kind, unsigned int id, const char *label, float *w, float *h) {
    lg_stylesheet *s = lg__c.sheet;
    lg__im_level *level;
    lg__im_item *item;
    const char *name = label ? strstr(label, "##") : 0;
    float width, height;
    unsigned int key;
    if (!s) return;
    if (s->depth == LG__IM_DEPTH) { s->over++; return; }
    if (!id) { s->serial++; id = lg__hash(&s->serial, (int)sizeof s->serial, 2166136261u); }
    key = lg__hash(&kind, (int)sizeof kind, id);
    if (!key) key = 1;
    if (!(item = lg__im_find(s, key))) { s->over++; return; }
    item->frame = lg__c.frame;
    level = &s->levels[s->depth];
    level->saved = lg__c.style;
    level->kind = kind; level->item = key; level->holds = 0;
    if (s->depth && s->levels[s->depth - 1].holds && s->levels[s->depth - 1].kind != LG__CSS_TABS && s->levels[s->depth - 1].kind != LG__CSS_TABLE)
        lg__im_strip(&s->levels[s->depth - 1].scope);
    {
        const char *shown = name ? name + 2 : label;
        size_t n = shown ? strlen(shown) : 0;
        lg__im_level *around = 0;
        lg__im_seen *seen;
        int i, states;
        if (!s->block || s->block->used == 64) {
            lg__im_block *next = s->block ? s->block->next : s->blocks;
            if (!next) {
                if (!(next = (lg__im_block *)LOGUIA_MALLOC(sizeof *next))) { s->over++; return; }
                next->next = 0;
                if (s->block) s->block->next = next; else s->blocks = next;
            }
            next->used = 0;
            s->block = next;
        }
        seen = &s->block->seen[s->block->used++];
        if (n >= sizeof seen->name) n = sizeof seen->name - 1;
        if (n) memcpy(seen->name, shown, n);
        seen->name[n] = 0;
        strcpy(seen->classes, lg__c.next_class);
        for (i = s->depth - 1; i >= 0; i--) if (s->levels[i].holds) { around = &s->levels[i]; break; }
        states = lg__c.disabled ? (item->states & LG__S_CHECKED) | LG__S_DISABLED : item->states;
        seen->who.kind = kind; seen->who.states = states;
        seen->who.name = seen->name; seen->who.classes = seen->classes;
        seen->who.up = around ? around->who : 0;
        seen->who.prev = around ? around->last : s->last;
        if (around) around->last = &seen->who; else s->last = &seen->who;
        level->who = &seen->who; level->last = 0;
        lg__css_enter(&level->scope, s->css, item->fx, kind, shown, lg__c.next_class, states, &seen->who, &width, &height);
    }
    lg__c.next_class[0] = 0;
    s->depth++;
    level->sized = 0;
    if (kind == LG_NODE_PANEL || kind == LG_NODE_EDITOR || kind == LG__CSS_LIST) {
        if (w && width > 0) *w = width;
        if (h && height > 0) *h = height;
    } else level->sized = lg__css_size(kind, width, height);
}
/* takes the top level off; `checked` is what :checked looks at next time */
static void lg__im_pop(lg_stylesheet *s, int checked) {
    lg__im_level *level = &s->levels[--s->depth];
    lg__im_item *item = lg__im_find(s, level->item);
    if (item && !level->holds && level->kind != LG_NODE_SEPARATOR && level->kind != LG_NODE_WINDOW && level->kind != LG_NODE_PANEL) {
        lg__ctx *c = &lg__c;
        int states = 0;
        if (c->item_hovered) states |= LG__S_HOVER;
        if (c->item_id && c->active == c->item_id) states |= LG__S_ACTIVE;
        if (c->item_id && (c->focus == c->item_id || (c->nav_show && c->nav_id == c->item_id))) states |= LG__S_FOCUS;
        if (c->item_id && (c->focus == c->item_id || (c->nav_show && c->nav_id == c->item_id))) states |= c->focus == c->item_id || c->nav_show ? LG__S_VISIBLE : 0;
        if (checked) states |= LG__S_CHECKED;
        if (states != item->states) { item->states = states; lg_request_frame(); }
    }
    lg__im_unsize(level);
    lg__css_leave(&level->scope);
    lg__style_back(&level->scope.own, &level->saved);
}
static void lg__im_end(int checked) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->over) s->over--;
    else if (s->depth && !s->levels[s->depth - 1].holds) lg__im_pop(s, checked);
}
/* a tree's row has states like a widget, though it goes on to hold others */
static void lg__im_row(lg_stylesheet *s, const lg__im_level *level) {
    lg__ctx *c = &lg__c;
    lg__im_item *item = lg__im_find(s, level->item);
    int states = LG__S_CHECKED;         /* marked as a container only when open */
    if (c->item_hovered) states |= LG__S_HOVER;
    if (c->item_id && c->active == c->item_id) states |= LG__S_ACTIVE;
    if (c->item_id && c->nav_show && c->nav_id == c->item_id) states |= LG__S_FOCUS | LG__S_VISIBLE;
    if (item && states != item->states) { item->states = states; lg_request_frame(); }
}
static void lg__im_over(void) {
    lg_stylesheet *s = lg__c.sheet;
    const lg__css_scope *scope;
    if (!s || !s->depth || s->over) return;
    scope = &s->levels[s->depth - 1].scope;
    lg__c.over_x = lg__c.move_x - scope->move_x; lg__c.over_y = lg__c.move_y - scope->move_y;
    lg__c.over_fade = 1 - scope->effect[0];
}
static void lg__im_mark(const void *key) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->over) s->over--;
    else if (s->depth) {
        lg__im_level *level = &s->levels[s->depth - 1];
        lg__im_unsize(level);            /* what is inside does not take the container's size */
        level->holds = key;
        if (level->kind == LG_NODE_TREE) lg__im_row(s, level);
        if (level->kind == LG_NODE_WINDOW || level->kind == LG_NODE_PANEL || level->kind == LG__CSS_LIST || level->kind == LG__CSS_POPUP) {
            lg__im_item *item = lg__im_find(s, level->item);
            int states = lg__box_hovered() ? LG__S_HOVER : 0;
            if (item && states != item->states) { item->states = states; lg_request_frame(); }
        }
    }
}
static void lg__im_close(const void *key) {
    lg_stylesheet *s = lg__c.sheet;
    if (s && s->depth && s->levels[s->depth - 1].holds == key) lg__im_pop(s, 0);
}
/* a table row or cell is hovered when the mouse is where it ended up */
static void lg__im_hover(const void *key, lg__rect r) {
    lg_stylesheet *s = lg__c.sheet;
    lg__im_item *item;
    int states;
    if (!s || !s->depth || s->levels[s->depth - 1].holds != key) return;
    item = lg__im_find(s, s->levels[s->depth - 1].item);
    states = lg__c.win == lg__c.hover_win && lg__in(r, lg__c.mx, lg__c.my) ? LG__S_HOVER : 0;
    if (item && states != item->states) { item->states = states; lg_request_frame(); }
}
static void lg__im_frame(void) {
    lg_stylesheet *s = lg__c.sheet;
    if (!s) return;
    if (s->depth) lg__c.style = s->levels[0].saved;     /* something was left open */
    s->depth = s->over = 0;
    s->serial = 0;
    s->block = 0; s->last = 0;
}
LGDEF lg_stylesheet *lg_stylesheet_load(const char *text, char *error, int error_size) {
    lg_stylesheet *s;
    if (error && error_size > 0) error[0] = 0;
    if (!text || !(s = (lg_stylesheet *)LOGUIA_MALLOC(sizeof *s))) return 0;
    memset(s, 0, sizeof *s);
    if (!(s->css = lg__css_parse(text, error, error_size))) { LOGUIA_FREE(s); return 0; }
    return s;
}
LGDEF void lg_stylesheet_free(lg_stylesheet *s) {
    int i;
    if (!s) return;
    if (lg__c.sheet == s) lg_set_stylesheet(0);
    for (i = 0; i < s->cap; i++) if (s->items[i].key) LOGUIA_FREE(s->items[i].fx);
    LOGUIA_FREE(s->items);
    while (s->blocks) { lg__im_block *next = s->blocks->next; LOGUIA_FREE(s->blocks); s->blocks = next; }
    lg__css_free(s->css);
    LOGUIA_FREE(s);
}
LGDEF void lg_set_stylesheet(lg_stylesheet *s) {
    if (lg__c.sheet == s) return;
    lg__im_frame();                     /* the old one lets go of what it has open */
    lg__c.sheet = s;
    lg__c.next_class[0] = 0;
    if (s) { s->depth = s->over = 0; s->serial = 0; s->block = 0; s->last = 0; }
}
LGDEF void lg_set_next_class(const char *classes) {
    size_t n = classes ? strlen(classes) : 0;
    if (n >= sizeof lg__c.next_class) n = sizeof lg__c.next_class - 1;
    if (n) memcpy(lg__c.next_class, classes, n);
    lg__c.next_class[n] = 0;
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
