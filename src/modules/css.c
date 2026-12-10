/* .css for retained trees and immediate-mode widgets, through LibVeyra (a CSS engine linked as a library;
   see UI-FORMAT.md). Every styled widget is an element of a mirror tree the engine matches selectors against
   and runs the cascade, transitions and animations on; its computed values are laid over lg_style while the
   widget draws, then taken off. Properties no rule declares keep the theme's values. */
#include <veyra/veyra_c.h>
#include <stdio.h>
#include <stdlib.h>

/* the properties children take from their parent's lg_style (see lg__css_inherit), as bits */
enum { LG__P_COLOR, LG__P_ACCENT, LG__P_GAP, LG__P_FONT, LG__P_FAMILY, LG__P_STYLE };

/* one styled widget, as the engine sees it: kept from frame to frame, linked into this frame's tree as it
   draws */
/* what a widget's computed style gives Loguia: read from the engine when it changes, kept between frames */
enum {
    LG__V_COLOR = 1 << 0, LG__V_BACKGROUND = 1 << 1, LG__V_BORDER_COLOR = 1 << 2, LG__V_ACCENT = 1 << 3, LG__V_TITLE = 1 << 4,
    LG__V_OUTLINE_COLOR = 1 << 5, LG__V_BORDER = 1 << 6, LG__V_RADIUS = 1 << 7, LG__V_PAD_X = 1 << 8, LG__V_PAD_Y = 1 << 9,
    LG__V_GAP_X = 1 << 10, LG__V_GAP_Y = 1 << 11, LG__V_LIFT = 1 << 12, LG__V_SHADOW_COLOR = 1 << 13, LG__V_FONT = 1 << 14,
    LG__V_FAMILY = 1 << 15, LG__V_STYLE = 1 << 16
};
typedef struct {
    unsigned int has;                   /* LG__V_*: what lg_style takes */
    unsigned int color, background, border_color, accent, title, shadow_color;
    float border, radius[4], pad_x, pad_y, gap_x, gap_y, lift, font;
    int font_face, font_style;
    float width, height;
    float effect[LG__EFFECTS];          /* as lg__css_apply hands them out; the outline colour is NaN for the accent */
} lg__vx_values;
struct lg__css_node {
    struct lg__css_node *parent, *prev, *next, *first, *last;
    int linked, kids;                   /* the frame it was put in its parent, and the frame its children were */
    int kind, states;
    char id[48], classes[96];
    const struct lg__css *css;          /* the sheet that styles it */
    /* the last styling, and what it was for */
    int seen, restyled;                 /* the last frame it was styled in, and the last it was restyled in (0: never) */
    unsigned int generation;            /* the sheet's, then */
    const struct lg__css_node *was_parent, *was_prev;
    lg__vx_values values;
};
struct lg__css {
    veyra_engine *engine;
    char *source;
    struct lg__css_node root;           /* above every window */
    int frame;                          /* the last frame it styled */
    float w, h;
    int light, motion;                  /* -1: not told yet */
    float em;                           /* the theme font's size: what font-size: medium is */
    unsigned int generation;            /* goes up when the media or the clock's meaning change: restyle everything */
};

static const char *lg__css_type(int kind);
static const void *lg__vx_parent(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->parent; }
static const void *lg__vx_prev(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->prev; }
static const void *lg__vx_next(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->next; }
static const void *lg__vx_first(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->first; }
static const char *lg__vx_tag(void *u, const void *e) {
    const struct lg__css_node *n = (const struct lg__css_node *)e;
    (void)u;
    return n->parent ? lg__css_type(n->kind) : "loguia";
}
static const char *lg__vx_id(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->id; }
static const char *lg__vx_classes(void *u, const void *e) { (void)u; return ((const struct lg__css_node *)e)->classes; }
static uint32_t lg__vx_states(void *u, const void *e) {
    int s = ((const struct lg__css_node *)e)->states;
    uint32_t v = s & LG__S_DISABLED ? VEYRA_DISABLED : VEYRA_ENABLED;
    (void)u;
    if (s & LG__S_HOVER) v |= VEYRA_HOVER;
    if (s & LG__S_ACTIVE) v |= VEYRA_ACTIVE;
    if (s & LG__S_FOCUS) v |= VEYRA_FOCUS | VEYRA_FOCUS_WITHIN;
    if (s & LG__S_VISIBLE) v |= VEYRA_FOCUS_VISIBLE;
    if (s & LG__S_CHECKED) v |= VEYRA_CHECKED;
    return v;
}

static void lg__css_free(lg__css *css) {
    if (!css) return;
    veyra_free(css->engine);
    LOGUIA_FREE(css->source);
    LOGUIA_FREE(css);
}

/* what the sheet knows besides the author's rules: the Loguia-only property, typed so it transitions */
static const char lg__css_prelude[] =
    "@property --title-background { syntax: '<color>'; inherits: false; initial-value: transparent }";

static lg__css *lg__css_parse(const char *text, char *error, int error_size) {
    lg__css *css = (lg__css *)LOGUIA_MALLOC(sizeof *css);
    veyra_dom dom;
    if (error && error_size > 0) error[0] = 0;
    if (!css) return 0;
    memset(css, 0, sizeof *css);
    memset(&dom, 0, sizeof dom);
    dom.parent = lg__vx_parent; dom.prev_sibling = lg__vx_prev; dom.next_sibling = lg__vx_next; dom.first_child = lg__vx_first;
    dom.tag = lg__vx_tag; dom.id = lg__vx_id; dom.classes = lg__vx_classes; dom.states = lg__vx_states;
    if (!(css->engine = veyra_new(&dom))) { LOGUIA_FREE(css); return 0; }
    veyra_set_user_agent_sheet(css->engine, 0);          /* the theme is the look, not a browser's */
    veyra_add_stylesheet(css->engine, lg__css_prelude, 0);
    if (!veyra_add_stylesheet(css->engine, text, 0)) {
        if (error && error_size > 0) snprintf(error, (size_t)error_size, "the style sheet could not be read");
        lg__css_free(css);
        return 0;
    }
    css->root.css = css;
    css->frame = -1;
    css->w = css->h = -1;
    css->light = css->motion = -1;
    return css;
}

static unsigned int lg__css_pack(const float *v) {
    unsigned int c = 0;
    int i;
    for (i = 0; i < 4; i++) c = c << 8 | (unsigned int)(lg__clamp(v[i], 0, 255) + 0.5f);
    return c;
}

/* the engine forgets a widget that goes away */
static void lg__css_node_free(struct lg__css_node *fx) {
    if (!fx) return;
    if (fx->css) veyra_forget(fx->css->engine, fx);
    LOGUIA_FREE(fx);
}

/* a new frame: the engine's clock and what @media asks; the tree starts again from the root */
static void lg__vx_frame(lg__css *css) {
    veyra_engine *v = css->engine;
    int light = !!lg__c.prefers_light, motion = !!lg__c.reduced_motion;
    if (css->frame == lg__c.frame) return;
    css->frame = lg__c.frame;
    if (lg__c.w != css->w || lg__c.h != css->h) { css->w = lg__c.w; css->h = lg__c.h; veyra_set_viewport(v, css->w, css->h); css->generation++; }
    if (light != css->light) { css->light = light; veyra_set_dark_mode(v, !light); css->generation++; }
    if (motion != css->motion) { css->motion = motion; veyra_set_reduced_motion(v, motion); css->generation++; }
    if (lg__font_em() != css->em) { css->em = lg__font_em(); veyra_set_default_font_size(v, css->em); css->generation++; }
    veyra_set_time(v, lg__c.time * 1000.0);
    css->root.first = css->root.last = 0;
    css->root.kids = lg__c.frame;
    if (css->root.generation != css->generation || !css->root.restyled) {
        veyra_restyle_subtree(v, &css->root);
        css->root.restyled = lg__c.frame;
        css->root.generation = css->generation;
    }
}

/* puts the widget in this frame's tree under its parent (once a frame), and restyles it */
/* Returns 1 when it was restyled (read its values again), 2 when last frame's style holds, 0 when it was
   already styled this frame. */
static int lg__vx_place(lg__css *css, struct lg__css_node *fx, struct lg__css_node *parent, int kind, const char *id,
                        const char *classes, int states) {
    int f = lg__c.frame;
    size_t n;
    if (parent->kids != f) { parent->kids = f; parent->first = parent->last = 0; }
    /* away for a frame or more (hidden, closed): it comes back new, so its animations play again */
    if (fx->css == css && fx->linked && fx->linked < f - 1) veyra_forget(css->engine, fx);
    if (fx->linked != f || fx->parent != parent) {
        fx->linked = f;
        fx->parent = parent; fx->prev = parent->last; fx->next = 0;
        if (parent->last) parent->last->next = fx; else parent->first = fx;
        parent->last = fx;
    }
    if (fx->kids != f) { fx->kids = f; fx->first = fx->last = 0; }
    {
        /* the same widget in the same place as last frame, nothing moving: last frame's style still holds */
        char idc[48], cls[96];
        int same;
        n = id ? strlen(id) : 0;
        if (n >= sizeof idc) n = sizeof idc - 1;
        memcpy(idc, id ? id : "", n); idc[n] = 0;
        n = classes ? strlen(classes) : 0;
        if (n >= sizeof cls) n = sizeof cls - 1;
        memcpy(cls, classes ? classes : "", n); cls[n] = 0;
        if (fx->seen == f) return 0;                    /* measured, then drawn: once a frame */
        same = fx->css == css && fx->seen == f - 1 && fx->generation == css->generation && fx->kind == kind &&
               fx->states == states && fx->was_parent == parent && fx->was_prev == fx->prev && parent->restyled != f &&
               (!fx->prev || fx->prev->restyled != f) && !strcmp(fx->id, idc) && !strcmp(fx->classes, cls) &&
               !veyra_element_animating(css->engine, fx);
        fx->seen = f;
        fx->css = css;
        fx->kind = kind; fx->states = states;
        memcpy(fx->id, idc, sizeof idc); memcpy(fx->classes, cls, sizeof cls);
        fx->was_parent = parent; fx->was_prev = fx->prev;
        fx->generation = css->generation;
        if (same) return 2;
        veyra_restyle_subtree(css->engine, fx);
        fx->restyled = f;
        if (veyra_element_animating(css->engine, fx)) lg_request_frame();
        return 1;
    }
}

static int lg__vx_set(lg__css *css, struct lg__css_node *fx, const char *property) {
    return veyra_is_declared(css->engine, fx, property);
}
static int lg__vx_color(lg__css *css, struct lg__css_node *fx, const char *property, float *rgba) {
    uint32_t c;
    if (!lg__vx_set(css, fx, property) || !veyra_get_color(css->engine, fx, property, &c)) return 0;
    rgba[0] = (float)(c >> 24); rgba[1] = (float)(c >> 16 & 255); rgba[2] = (float)(c >> 8 & 255); rgba[3] = (float)(c & 255);
    return 1;
}
static int lg__vx_number(lg__css *css, struct lg__css_node *fx, const char *property, float *out) {
    double d;
    if (!lg__vx_set(css, fx, property) || !veyra_get_number(css->engine, fx, property, &d)) return 0;
    *out = (float)d;
    return 1;
}
/* numbers in a computed value's text ("10px 4px", "1.5 2", "45deg"); how many */
static int lg__vx_numbers(lg__css *css, struct lg__css_node *fx, const char *property, float *out, int most) {
    char text[160];
    const char *p = text;
    int n = 0;
    if (!lg__vx_set(css, fx, property)) return 0;
    veyra_get_text(css->engine, fx, property, text, sizeof text);
    while (*p && n < most) {
        char *end;
        double d;
        if (!((*p >= '0' && *p <= '9') || *p == '-' || *p == '.' || *p == '+')) { p++; continue; }
        d = strtod(p, &end);
        if (end == p) { p++; continue; }
        out[n++] = (float)d;
        while (*end && *end != ' ' && *end != ',') end++;      /* the unit */
        p = end;
    }
    return n;
}
/* a keyword's place in words, or -1 */
static int lg__vx_word(lg__css *css, struct lg__css_node *fx, const char *property, const char *const *words, int n) {
    int i;
    if (!lg__vx_set(css, fx, property)) return -1;
    for (i = 0; i < n; i++)
        if (words[i] && veyra_is_keyword(css->engine, fx, property, words[i])) return i;
    return -1;
}
/* rgb(...) / rgba(...) text, for a typed custom property */
static int lg__vx_custom_color(lg__css *css, struct lg__css_node *fx, const char *property, float *rgba) {
    char text[96];
    float v[4] = {0, 0, 0, 1};
    if (!veyra_get_text(css->engine, fx, property, text, sizeof text) || strncmp(text, "rgb", 3)) return 0;
    if (sscanf(text, "rgba(%f, %f, %f, %f)", &v[0], &v[1], &v[2], &v[3]) < 3 && sscanf(text, "rgb(%f, %f, %f)", &v[0], &v[1], &v[2]) < 3)
        return 0;
    if (v[3] <= 0) return 0;            /* transparent: not given */
    rgba[0] = v[0]; rgba[1] = v[1]; rgba[2] = v[2]; rgba[3] = v[3] * 255;
    return 1;
}

/* a colour into the lg_style slots this kind of widget draws with */
static void lg__vx_background(lg_style *s, int kind, unsigned int c) {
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
}

/* reads what the computed style gives Loguia (only declared properties count) */
static void lg__vx_read(lg__css *css, struct lg__css_node *fx, int container, lg__vx_values *out) {
    float v[4], n;
    int i;
    memset(out, 0, sizeof *out);
    out->width = out->height = -1;
    out->effect[0] = out->effect[3] = out->effect[4] = 1;
    out->effect[17] = -1;               /* the outline colour: the accent, unless given */

    /* colours */
    if (lg__vx_color(css, fx, "color", v)) { out->color = lg__css_pack(v); out->has |= LG__V_COLOR; }
    if (lg__vx_color(css, fx, "background-color", v)) { out->background = lg__css_pack(v); out->has |= LG__V_BACKGROUND; }
    if (lg__vx_color(css, fx, "border-top-color", v)) { out->border_color = lg__css_pack(v); out->has |= LG__V_BORDER_COLOR; }
    if (lg__vx_color(css, fx, "accent-color", v)) { out->accent = lg__css_pack(v); out->has |= LG__V_ACCENT; }
    if (lg__vx_custom_color(css, fx, "--title-background", v)) { out->title = lg__css_pack(v); out->has |= LG__V_TITLE; }
    if (lg__vx_color(css, fx, "outline-color", v)) { memcpy(out->effect + 17, v, sizeof v); out->has |= LG__V_OUTLINE_COLOR; }

    /* box */
    if (lg__vx_number(css, fx, "border-top-width", &n)) { out->border = lg__max(0, n); out->has |= LG__V_BORDER; }
    if (lg__vx_set(css, fx, "border-top-left-radius") || lg__vx_set(css, fx, "border-top-right-radius") ||
        lg__vx_set(css, fx, "border-bottom-right-radius") || lg__vx_set(css, fx, "border-bottom-left-radius")) {
        static const char *const corners[4] = {"border-top-left-radius", "border-top-right-radius",
                                               "border-bottom-right-radius", "border-bottom-left-radius"};
        for (i = 0; i < 4; i++) {
            double d = 0;
            veyra_get_number(css->engine, fx, corners[i], &d);
            out->radius[i] = lg__max(0, (float)d);
        }
        out->has |= LG__V_RADIUS;
    }
    if (lg__vx_number(css, fx, "padding-left", &n)) { out->pad_x = lg__max(0, n); out->has |= LG__V_PAD_X; }
    if (!container && lg__vx_number(css, fx, "padding-top", &n)) { out->pad_y = lg__max(0, n); out->has |= LG__V_PAD_Y; }
    if (lg__vx_number(css, fx, "column-gap", &n)) { out->gap_x = lg__max(0, n); out->has |= LG__V_GAP_X; }
    if (lg__vx_number(css, fx, "row-gap", &n)) { out->gap_y = lg__max(0, n); out->has |= LG__V_GAP_Y; }
    if (lg__vx_set(css, fx, "box-shadow")) {
        /* the first shadow: its colour, and its blur (or its offset down) for how high the widget is lifted */
        char text[160];
        veyra_get_text(css->engine, fx, "box-shadow", text, sizeof text);
        out->has |= LG__V_LIFT;
        if (strcmp(text, "none")) {
            float c[4] = {0, 0, 0, 1}, l[4] = {0, 0, 0, 0};
            const char *p = strchr(text, ')');
            int m = 0;
            if (sscanf(text, "rgba(%f, %f, %f, %f)", &c[0], &c[1], &c[2], &c[3]) >= 3 || sscanf(text, "rgb(%f, %f, %f)", &c[0], &c[1], &c[2]) >= 3) {
                float rgba[4];
                rgba[0] = c[0]; rgba[1] = c[1]; rgba[2] = c[2]; rgba[3] = c[3] * 255;
                out->shadow_color = lg__css_pack(rgba);
                out->has |= LG__V_SHADOW_COLOR;
            }
            for (p = p ? p + 1 : text; *p && m < 4;) {
                char *end;
                double d = strtod(p, &end);
                if (end == p) { p++; continue; }
                l[m++] = (float)d;
                while (*end && *end != ' ') end++;
                p = end;
            }
            out->lift = lg__max(0, l[2] > 0 ? l[2] : l[1]);
        }
    }
    if (lg__vx_number(css, fx, "width", &n)) out->width = lg__max(1, n);
    if (lg__vx_number(css, fx, "height", &n)) out->height = lg__max(1, n);
    if (lg__vx_number(css, fx, "min-width", &n)) out->effect[13] = n;
    if (lg__vx_number(css, fx, "min-height", &n)) out->effect[14] = n;
    {
        static const char *const margins[4] = {"margin-top", "margin-right", "margin-bottom", "margin-left"};
        for (i = 0; i < 4; i++) if (lg__vx_number(css, fx, margins[i], &n)) out->effect[9 + i] = lg__max(0, n);
    }
    if (lg__vx_number(css, fx, "outline-width", &n)) out->effect[15] = lg__max(0, n);
    if (lg__vx_number(css, fx, "outline-offset", &n)) out->effect[16] = n;

    /* effects */
    if (lg__vx_number(css, fx, "opacity", &n)) out->effect[0] = lg__clamp(n, 0, 1);
    {
        float t[2];
        int k = lg__vx_numbers(css, fx, "translate", t, 2);
        if (k >= 1) out->effect[1] = t[0];
        if (k >= 2) out->effect[2] = t[1];
        k = lg__vx_numbers(css, fx, "scale", t, 2);
        if (k >= 1) { out->effect[3] = lg__max(0, t[0]); out->effect[4] = lg__max(0, k >= 2 ? t[1] : t[0]); }
        if (lg__vx_set(css, fx, "rotate")) {            /* an angle in deg, turn, rad or grad */
            char text[64], *end;
            double a;
            veyra_get_text(css->engine, fx, "rotate", text, sizeof text);
            a = strtod(text, &end);
            if (end != text) {
                if (!strncmp(end, "turn", 4)) a *= 360;
                else if (!strncmp(end, "rad", 3)) a *= 57.29577951308232;
                else if (!strncmp(end, "grad", 4)) a *= 0.9;
                out->effect[5] = (float)a;
            }
        }
    }

    /* text */
    if (lg__vx_number(css, fx, "font-size", &n)) { out->font = n; out->has |= LG__V_FONT; }
    if (lg__vx_set(css, fx, "font-family")) {
        char text[96], name[48];
        const char *p = text;
        int k = 0;
        veyra_get_text(css->engine, fx, "font-family", text, sizeof text);
        while (*p == ' ' || *p == '"' || *p == '\'') p++;
        while (*p && *p != ',' && *p != '"' && *p != '\'' && k < (int)sizeof name - 1) name[k++] = *p++;
        while (k && name[k - 1] == ' ') k--;
        name[k] = 0;
        if (k) { out->font_face = lg__font_face(name); out->has |= LG__V_FAMILY; }
    }
    if (lg__vx_set(css, fx, "font-weight") || lg__vx_set(css, fx, "font-style")) {
        double w = 400;
        int italic = veyra_is_keyword(css->engine, fx, "font-style", "italic") || veyra_is_keyword(css->engine, fx, "font-style", "oblique");
        veyra_get_number(css->engine, fx, "font-weight", &w);
        out->font_style = (w >= 600 ? LG_FONT_BOLD : 0) | (italic ? LG_FONT_ITALIC : 0);
        out->has |= LG__V_STYLE;
    }

    /* how a row or column lays its children out */
    {
        static const char *const justify[] = {"start", "center", "end", "space-between", "flex-start", "left", "flex-end", "right", "normal"};
        static const char *const align[] = {"start", "center", "end", 0, "flex-start", "self-start", "flex-end", "self-end", "normal"};
        static const char *const wrap[] = {"nowrap", "wrap"};
        static const int jmap[] = {0, 1, 2, 3, 0, 0, 2, 2, 0}, amap[] = {0, 1, 2, 0, 0, 0, 2, 2, 0};
        int k = lg__vx_word(css, fx, "justify-content", justify, 9);
        if (k >= 0) out->effect[6] = (float)jmap[k];
        k = lg__vx_word(css, fx, "align-items", align, 9);
        if (k >= 0) out->effect[7] = (float)amap[k];
        k = lg__vx_word(css, fx, "flex-wrap", wrap, 2);
        if (k >= 0) out->effect[8] = (float)k;
    }
}

/* Styles the widget and lays its declared values over lg__c.style. width, height: set when a rule gives
   them, else -1. effect: opacity, translate x and y, scale x and y, degrees, justify, align, wrap, margins
   (top, right, bottom, left), least width and height, outline width, offset and colour (4). Returns the
   properties that children inherit, as bits. */
static unsigned int lg__css_apply(const lg__css *css_in, struct lg__css_node *fx, int kind, const char *id, const char *classes,
                                  int states, const lg__css_who *self, float *width, float *height, float *effect) {
    lg__css *css = (lg__css *)css_in;
    lg_style *s = &lg__c.style;
    struct lg__css_node *parent = self && self->up && self->up->fx ? self->up->fx : &css->root;
    int container = kind == LG_NODE_WINDOW || kind == LG_NODE_PANEL || kind == LG__CSS_LIST || kind == LG__CSS_POPUP;
    const lg__vx_values *v = &fx->values;
    unsigned int applied = 0;
    int i;
    lg__vx_frame(css);
    if (self) ((lg__css_who *)self)->fx = fx;
    if (parent != &css->root && parent->linked != lg__c.frame) parent = &css->root;   /* not drawn this frame */
    if (lg__vx_place(css, fx, parent, kind, id, classes, states) == 1) lg__vx_read(css, fx, container, &fx->values);

    *width = v->width; *height = v->height;
    memcpy(effect, v->effect, sizeof v->effect);
    if (effect[17] < 0) {               /* the outline's colour starts as the accent */
        unsigned int a = s->colors[LG_COL_ACCENT];
        effect[17] = (float)(a >> 24); effect[18] = (float)(a >> 16 & 255); effect[19] = (float)(a >> 8 & 255); effect[20] = (float)(a & 255);
    }
    if (v->has & LG__V_COLOR) {
        s->colors[LG_COL_TEXT] = s->colors[LG_COL_TITLE_TEXT] = s->colors[LG_COL_SELECTED_TEXT] = v->color;
        applied |= 1u << LG__P_COLOR;
    }
    if (v->has & LG__V_BACKGROUND) lg__vx_background(s, kind, v->background);
    if (v->has & LG__V_BORDER_COLOR) {
        s->colors[LG_COL_BORDER] = v->border_color;
        if (kind == LG_NODE_SEPARATOR || kind == LG__CSS_TABS) s->colors[LG_COL_SEPARATOR] = v->border_color;
    }
    if (v->has & LG__V_ACCENT) { s->colors[LG_COL_ACCENT] = v->accent; applied |= 1u << LG__P_ACCENT; }
    if (v->has & LG__V_TITLE) { s->colors[LG_COL_TITLE] = s->colors[LG_COL_TITLE_ACTIVE] = v->title; s->material.title_fade = 0; }
    if (v->has & LG__V_BORDER) s->border = v->border;
    if (v->has & LG__V_RADIUS) {
        float most = 0;
        for (i = 0; i < 4; i++) { s->corner[i] = v->radius[i]; most = lg__max(most, v->radius[i]); }
        s->rounding = most;
        s->corners_differ = s->corner[0] != most || s->corner[1] != most || s->corner[2] != most || s->corner[3] != most;
        s->material.pill = 0;
    }
    if (container) { if (v->has & LG__V_PAD_X) s->window_padding = v->pad_x; }
    else {
        if (v->has & LG__V_PAD_X) s->padding_x = v->pad_x;
        if (v->has & LG__V_PAD_Y) s->padding_y = v->pad_y;
    }
    if (v->has & LG__V_GAP_X) s->spacing_x = v->gap_x;
    if (v->has & LG__V_GAP_Y) s->spacing_y = v->gap_y;
    if (v->has & (LG__V_GAP_X | LG__V_GAP_Y)) applied |= 1u << LG__P_GAP;
    if (v->has & LG__V_LIFT) s->material.lift = v->lift;
    if (v->has & LG__V_SHADOW_COLOR) s->colors[LG_COL_SHADOW] = v->shadow_color;
    if (v->has & LG__V_FONT) {          /* in pixels; medium (1em at the root) is the theme font's size */
        s->font_scale = lg__clamp(v->font / lg__font_em(), 0.25f, 16);
        applied |= 1u << LG__P_FONT;
    }
    if (v->has & LG__V_FAMILY) { s->font_face = v->font_face; applied |= 1u << LG__P_FAMILY; }
    if (v->has & LG__V_STYLE) {
        s->font_style = (s->font_style & ~(LG_FONT_BOLD | LG_FONT_ITALIC)) | v->font_style;
        applied |= 1u << LG__P_STYLE;
    }
    return applied;
}

static const char *const lg__css_extra[] = {"radio", "toggle", "spin", "toolbar", "list", "splitter", "image",
    "header", "menubar", "menu", "menuitem", "combo", "tabs", "table", "popup", "tooltip", "tab", "tr", "td", "th"};
static const char *lg__css_type(int kind) {
    if (kind >= LG_NODE_WINDOW && kind <= LG_NODE_COLUMN) return lg__ui_types[kind - LG_NODE_WINDOW];
    return kind >= LG__CSS_RADIO && kind < LG__CSS_END ? lg__css_extra[kind - LG__CSS_RADIO] : "";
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
            if (old->frame < lg__c.frame - 600) { lg__css_node_free(old->fx); continue; }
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
    for (i = 0; i < s->cap; i++) if (s->items[i].key) lg__css_node_free(s->items[i].fx);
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
    /* every widget starts again with the new sheet (the old one's engine is going) */
    for (n = tree->roots.first; n; n = lg__node_following(n)) { lg__css_node_free(n->fx); n->fx = 0; }
    lg__css_free(tree->css);
    tree->css = css;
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
