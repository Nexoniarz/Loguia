/* ---------------------------------------------------------------- style */

static void lg__metrics(void) {
    lg_style *s = &lg__c.style;
    s->padding_x = 8; s->padding_y = 4; s->spacing_x = 8; s->spacing_y = 6;
    s->window_padding = 10; s->indent = 18; s->scrollbar_size = 10; s->border = 1; s->rounding = 4; s->shadow = 10;
    s->corners_differ = 0;
    memset(&s->material, 0, sizeof s->material);        /* the plain look */
    if (s->font_scale <= 0) s->font_scale = 1;
}
LGDEF void lg_style_dark(void) {
    unsigned int *c = lg__c.style.colors;
    lg__metrics();
    c[LG_COL_TEXT] = 0xE6E9EFFF;          c[LG_COL_TEXT_DIM] = 0x8B93A5FF;
    c[LG_COL_WINDOW] = 0x1B1E26FF;        c[LG_COL_TITLE] = 0x252A35FF;
    c[LG_COL_TITLE_ACTIVE] = 0x2F3A52FF;  c[LG_COL_BORDER] = 0x3A4152FF;
    c[LG_COL_PANEL] = 0x15171DFF;         c[LG_COL_BUTTON] = 0x34405AFF;
    c[LG_COL_BUTTON_HOVER] = 0x43547AFF;  c[LG_COL_BUTTON_ACTIVE] = 0x5068A0FF;
    c[LG_COL_FRAME] = 0x11131AFF;         c[LG_COL_FRAME_HOVER] = 0x1C202CFF;
    c[LG_COL_ACCENT] = 0x5B9DFFFF;        c[LG_COL_SELECTED] = 0x2F4A7AFF;
    c[LG_COL_HOVER] = 0xFFFFFF14;         c[LG_COL_SEPARATOR] = 0x3A4152FF;
    c[LG_COL_SCROLLBAR] = 0x00000040;     c[LG_COL_SCROLL_THUMB] = 0x4A5266FF;
    c[LG_COL_SCROLL_THUMB_HOVER] = 0x6A7590FF; c[LG_COL_TEXT_SELECT] = 0x5B9DFF66;
    c[LG_COL_SHADOW] = 0x00000080;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = c[LG_COL_TEXT];
}
LGDEF void lg_style_light(void) {
    unsigned int *c = lg__c.style.colors;
    lg__metrics();
    c[LG_COL_TEXT] = 0x1F2430FF;          c[LG_COL_TEXT_DIM] = 0x6B7385FF;
    c[LG_COL_WINDOW] = 0xF4F5F8FF;        c[LG_COL_TITLE] = 0xDDE1EAFF;
    c[LG_COL_TITLE_ACTIVE] = 0xC3D4F5FF;  c[LG_COL_BORDER] = 0xB4BBCBFF;
    c[LG_COL_PANEL] = 0xFFFFFFFF;         c[LG_COL_BUTTON] = 0xD5DCEBFF;
    c[LG_COL_BUTTON_HOVER] = 0xC0CCE6FF;  c[LG_COL_BUTTON_ACTIVE] = 0xA5B8E0FF;
    c[LG_COL_FRAME] = 0xFFFFFFFF;         c[LG_COL_FRAME_HOVER] = 0xEDF1F9FF;
    c[LG_COL_ACCENT] = 0x2F6FE0FF;        c[LG_COL_SELECTED] = 0xBFD4FAFF;
    c[LG_COL_HOVER] = 0x00000012;         c[LG_COL_SEPARATOR] = 0xB4BBCBFF;
    c[LG_COL_SCROLLBAR] = 0x00000018;     c[LG_COL_SCROLL_THUMB] = 0xA9B1C4FF;
    c[LG_COL_SCROLL_THUMB_HOVER] = 0x8792ABFF; c[LG_COL_TEXT_SELECT] = 0x2F6FE055;
    c[LG_COL_SHADOW] = 0x1F263840;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = c[LG_COL_TEXT];
}
/* how light a colour looks, 0 to 1 (the eye's weights for red, green and blue, without the curve) */
static float lg__light(unsigned int c) { return (0.2126f * (float)(c >> 24) + 0.7152f * (float)(c >> 16 & 255) + 0.0722f * (float)(c >> 8 & 255)) / 255; }
/* text on a background of colour c: the style's text colour or its window colour, whichever stands out more */
static unsigned int lg__on(unsigned int c) {
    unsigned int t = lg__col(LG_COL_TEXT), w = lg__col(LG_COL_WINDOW);
    float b = lg__light(c), dt = lg__light(t) - b, dw = lg__light(w) - b;
    return (dt < 0 ? -dt : dt) >= (dw < 0 ? -dw : dw) ? t : w;
}
LGDEF void lg_style_high_contrast(int dark) {
    unsigned int *c = lg__c.style.colors, fg = dark ? 0xFFFFFFFF : 0x000000FF, bg = dark ? 0x000000FF : 0xFFFFFFFF;
    lg__metrics();
    lg__c.style.border = 2;
    lg__c.style.shadow = 0;
    lg__c.style.material.edge = fg;         /* every button has an edge, so it never looks like plain text */
    c[LG_COL_TEXT] = fg;                  c[LG_COL_TEXT_DIM] = dark ? 0xD8D8D8FF : 0x2A2A2AFF;
    c[LG_COL_WINDOW] = bg;                c[LG_COL_TITLE] = bg;
    c[LG_COL_TITLE_ACTIVE] = dark ? 0x26262EFF : 0xDCDCE6FF; c[LG_COL_BORDER] = fg;
    c[LG_COL_PANEL] = bg;                 c[LG_COL_BUTTON] = bg;
    c[LG_COL_BUTTON_HOVER] = dark ? 0x3A3A3AFF : 0xD6D6D6FF; c[LG_COL_BUTTON_ACTIVE] = dark ? 0x4C4C4CFF : 0xB0B0B0FF;
    c[LG_COL_FRAME] = bg;                 c[LG_COL_FRAME_HOVER] = dark ? 0x262626FF : 0xEBEBEBFF;
    c[LG_COL_ACCENT] = dark ? 0xFFD400FF : 0x0033CCFF;
    c[LG_COL_SELECTED] = dark ? 0x0B4F9CFF : 0xB9D2FFFF;
    c[LG_COL_HOVER] = dark ? 0xFFFFFF33 : 0x00000022;     c[LG_COL_SEPARATOR] = fg;
    c[LG_COL_SCROLLBAR] = dark ? 0x262626FF : 0xE6E6E6FF; c[LG_COL_SCROLL_THUMB] = dark ? 0xC8C8C8FF : 0x3C3C3CFF;
    c[LG_COL_SCROLL_THUMB_HOVER] = fg;   c[LG_COL_TEXT_SELECT] = dark ? 0xFFD40070 : 0x0033CC50;
    c[LG_COL_SHADOW] = 0;
    c[LG_COL_TITLE_TEXT] = c[LG_COL_SELECTED_TEXT] = fg;
}
LGDEF lg_style *lg_get_style(void) { return &lg__c.style; }
LGDEF void lg_set_painter(lg_painter painter, void *user) { lg__c.painter = painter; lg__c.painter_user = user; }
LGDEF void lg_set_color(int which, unsigned int rgba) {
    if (which >= 0 && which < LG_COL_COUNT) lg__c.style.colors[which] = rgba;
}
LGDEF unsigned int lg_rgba(int r, int g, int b, int a) {
    return ((unsigned int)(r & 255) << 24) | ((unsigned int)(g & 255) << 16) | ((unsigned int)(b & 255) << 8) | (unsigned int)(a & 255);
}
LGDEF unsigned int lg_mix(unsigned int a, unsigned int b, float amount) {
    unsigned int out = 0;
    int shift;
    if (amount < 0) amount = 0;
    if (amount > 1) amount = 1;
    for (shift = 0; shift < 32; shift += 8) {      /* each of the four bytes on its own */
        float x = (float)((a >> shift) & 255), y = (float)((b >> shift) & 255);
        out |= (unsigned int)(x + (y - x) * amount + 0.5f) << shift;
    }
    return out;
}
