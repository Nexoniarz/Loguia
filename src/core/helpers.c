/* ---------------------------------------------------------------- small helpers */

static float lg__min(float a, float b) { return a < b ? a : b; }
static float lg__max(float a, float b) { return a > b ? a : b; }
static float lg__clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float lg__floor(float v) { int i = (int)v; return (float)(v < (float)i ? i - 1 : i); }
static float lg__sqrt(float v) {
    float r = v > 1 ? v : 1;
    int i;
    if (v <= 0) return 0;
    for (i = 0; i < 24; i++) r = 0.5f * (r + v / r);
    return r;
}
/* Sine and cosine without <math.h>. The angle is first folded into -pi/2..pi/2, where a short
   series is accurate to about 0.00001: plenty for drawing. */
#define LG__PI 3.14159265f
static float lg__sin(float a) {
    float x2;
    a -= 2 * LG__PI * lg__floor((a + LG__PI) / (2 * LG__PI));     /* now -pi..pi */
    if (a > LG__PI / 2) a = LG__PI - a;                            /* sin(pi - a) = sin(a) */
    else if (a < -LG__PI / 2) a = -LG__PI - a;
    x2 = a * a;
    return a * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72))));
}
static float lg__cos(float a) { return lg__sin(a + LG__PI / 2); }
static lg__rect lg__r(float x, float y, float w, float h) { lg__rect r; r.x = x; r.y = y; r.w = w; r.h = h; return r; }
static int lg__in(lg__rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static unsigned int lg__col(int which) { return lg__c.style.colors[which]; }

static unsigned int lg__hash(const void *data, int len, unsigned int seed) {
    const unsigned char *p = (const unsigned char *)data;
    unsigned int h = seed;
    int i;
    for (i = 0; i < len; i++) h = (h ^ p[i]) * 16777619u;
    return h ? h : 1;
}
static unsigned int lg__seed(void) { return lg__c.nids ? lg__c.ids[lg__c.nids - 1] : 2166136261u; }
static unsigned int lg__id(const char *label) { return lg__hash(label, (int)strlen(label), lg__seed()); }
static void lg__push(unsigned int id) {
    LOGUIA_ASSERT(lg__c.nids < LOGUIA_ID_STACK);
    lg__c.ids[lg__c.nids++] = id;
}
/* where the shown part of a label stops ("Name##hidden") */
static const char *lg__label_end(const char *s) {
    const char *e = strstr(s, "##");
    return e ? e : s + strlen(s);
}

/* remembered yes/no values (open tree nodes), found by id */
static int *lg__state(unsigned int id, int initial) {
    unsigned int i = id & (LOGUIA_STATE_SLOTS - 1), n;
    for (n = 0; n < LOGUIA_STATE_SLOTS; n++, i = (i + 1) & (LOGUIA_STATE_SLOTS - 1)) {
        if (lg__c.st_key[i] == id) return &lg__c.st_val[i];
        if (lg__c.st_key[i] == 0) { lg__c.st_key[i] = id; lg__c.st_val[i] = initial; return &lg__c.st_val[i]; }
    }
    memset(lg__c.st_key, 0, sizeof lg__c.st_key);       /* full: forget everything and start again */
    return lg__state(id, initial);
}
/* is the popup `id` the one open at the depth being built now? */
static int lg__popup_is_open(unsigned int id) {
    return lg__c.npopups > lg__c.pdepth && lg__c.popups[lg__c.pdepth] == id;
}
