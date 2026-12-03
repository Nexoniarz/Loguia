/* ---------------------------------------------------------------- font */

#ifndef LOGUIA_NO_DEFAULT_FONT
static unsigned char *lg__unpack_font(const char *const *rle, int total) {
    /* printable ASCII without  "  \  ?   (the same list is in tools/bake_font.c) */
    static const char alphabet[] =
        "!#$%&'()*+,-./0123456789:;<=>@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz";
    static const int zero_run[] = { 10, 20, 40, 80, 160 };
    unsigned char code[128];
    int p = 0, i;
    const char *s;
    unsigned char *px = (unsigned char *)LOGUIA_MALLOC((size_t)total);
    if (!px) return NULL;
    memset(px, 0, (size_t)total);
    memset(code, 0, sizeof code);
    for (i = 0; alphabet[i]; i++) code[(int)alphabet[i]] = (unsigned char)i;
    for (i = 0; rle[i]; i++)
        for (s = rle[i]; *s; s++) {
            int k = code[*s & 127];
            if (k >= 80) p += zero_run[k - 80];
            else {
                int run = k % 5 + 1;
                if (p + run <= total) memset(px + p, (k / 5) * 17, (size_t)run);
                p += run;
            }
        }
    return px;
}
/* the built-in font: the normal one, or the double-size one for HiDPI screens */
static void lg__default_font(int big) {
    lg__ctx *c = &lg__c;
    c->font.source = 0;
#ifdef LG__FONT2_GLYPHS
    if (big) {
        if (!c->own_pixels2) c->own_pixels2 = lg__unpack_font(lg__font2_rle, LG__ATLAS2_W * LG__ATLAS2_H);
        c->font.pixels = c->own_pixels2;
        c->font.width = LG__ATLAS2_W; c->font.height = LG__ATLAS2_H;
        c->font.glyphs = lg__glyphs2; c->font.glyph_count = LG__FONT2_GLYPHS;
        c->font.line_height = LG__FONT2_LINE; c->font.scale = 2;
        return;
    }
#endif
    (void)big;
    if (!c->own_pixels) c->own_pixels = lg__unpack_font(lg__font_rle, LG__ATLAS_W * LG__ATLAS_H);
    c->font.pixels = c->own_pixels;
    c->font.width = LG__ATLAS_W; c->font.height = LG__ATLAS_H;
    c->font.glyphs = lg__glyphs; c->font.glyph_count = LG__FONT_GLYPHS;
    c->font.line_height = LG__FONT_LINE; c->font.scale = 1;
}
#endif
