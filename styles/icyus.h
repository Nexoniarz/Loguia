/* Loguia style pack: Icyus. A cool, glassy look: crisp corners, a dark outline around raised
   parts, a light bevel along their top, a faint sheen of the brand colour, fields sunk into the
   surface, soft shadows, and popups that unroll as they open.

   Include it after loguia.h; in the one file that has LOGUIA_IMPLEMENTATION, it brings its code
   too. Then, after lg_init:

       lg_style_icyus(1, 0x80C0DFFF);      dark, with this brand colour (0 for Icyus's own)

   It sets the metrics, the colours and the material (see lg_material); change any of them after.
   C89, no other headers. */
#ifndef LOGUIA_STYLE_ICYUS_H
#define LOGUIA_STYLE_ICYUS_H

LGDEF void lg_style_icyus(int dark, unsigned int brand);

#ifdef LOGUIA_IMPLEMENTATION
/* the brand colour with alpha a (0 to 1) */
static unsigned int lg__icyus_alpha(unsigned int rgba, float a) {
    return (rgba & 0xFFFFFF00u) | (unsigned int)(a * 255.0f + 0.5f);
}
LGDEF void lg_style_icyus(int dark, unsigned int brand) {
    lg_style *s = lg_get_style();
    lg_material *m = &s->material;
    unsigned int *c = s->colors, ink, base;
    const unsigned int black = 0x000000FFu, white = 0xFFFFFFFFu;
    if (!brand) brand = 0x80C0DFFFu;
    brand |= 255;
    if (dark) lg_style_dark(); else lg_style_light();     /* metrics, and the material cleared */
    s->rounding = 2; s->border = 1; s->shadow = 12;
    if (dark) {
        base = lg_mix(brand, 0x0B0F12FFu, 0.86f);             /* a deep blue-grey of the brand */
        c[LG_COL_WINDOW] = lg_mix(base, white, 0.035f);    c[LG_COL_PANEL] = base;
        c[LG_COL_TITLE] = lg_mix(base, white, 0.06f);      c[LG_COL_TITLE_ACTIVE] = lg_mix(base, brand, 0.25f);
        c[LG_COL_TEXT] = lg_mix(brand, white, 0.92f);      c[LG_COL_TEXT_DIM] = lg_mix(brand, white, 0.55f);
        c[LG_COL_BORDER] = lg_mix(c[LG_COL_WINDOW], lg_mix(brand, white, 0.6f), 0.26f);
        c[LG_COL_BUTTON] = lg_mix(base, white, 0.09f);     c[LG_COL_BUTTON_HOVER] = lg_mix(base, brand, 0.2f);
        c[LG_COL_BUTTON_ACTIVE] = lg_mix(base, brand, 0.32f);
        c[LG_COL_FRAME] = lg_mix(base, black, 0.25f);      c[LG_COL_FRAME_HOVER] = lg_mix(base, black, 0.12f);
        c[LG_COL_ACCENT] = brand;                          c[LG_COL_SELECTED] = lg_mix(base, brand, 0.35f);
        c[LG_COL_HOVER] = lg__icyus_alpha(brand, 0.10f);   c[LG_COL_SEPARATOR] = c[LG_COL_BORDER];
        c[LG_COL_SCROLL_THUMB] = lg_mix(base, white, 0.2f); c[LG_COL_SCROLL_THUMB_HOVER] = lg_mix(base, brand, 0.5f);
        c[LG_COL_TEXT_SELECT] = lg__icyus_alpha(brand, 0.4f); c[LG_COL_SHADOW] = 0x000000A0u;
        m->outline = lg__icyus_alpha(black, 0.72f);        m->edge = c[LG_COL_BORDER];
        m->highlight = lg__icyus_alpha(white, 0.15f);      m->lowlight = lg__icyus_alpha(black, 0.5f);
        m->sheen_top = lg__icyus_alpha(lg_mix(brand, white, 0.6f), 0.08f);
        m->sheen_bottom = lg__icyus_alpha(black, 0.18f);
        m->inset = lg__icyus_alpha(black, 0.65f);          m->ledge = lg__icyus_alpha(white, 0.07f);
    } else {
        ink = lg_mix(brand, black, 0.75f);                    /* the brand's darkest shade */
        base = lg_mix(brand, white, 0.9f);
        c[LG_COL_WINDOW] = lg_mix(base, white, 0.55f);     c[LG_COL_PANEL] = lg_mix(base, white, 0.8f);
        c[LG_COL_TITLE] = base;                            c[LG_COL_TITLE_ACTIVE] = lg_mix(base, brand, 0.3f);
        c[LG_COL_TEXT] = ink;                              c[LG_COL_TEXT_DIM] = lg_mix(ink, white, 0.4f);
        c[LG_COL_BORDER] = lg_mix(c[LG_COL_WINDOW], ink, 0.28f);
        c[LG_COL_BUTTON] = lg_mix(base, white, 0.7f);      c[LG_COL_BUTTON_HOVER] = lg_mix(base, brand, 0.15f);
        c[LG_COL_BUTTON_ACTIVE] = lg_mix(base, brand, 0.3f);
        c[LG_COL_FRAME] = lg_mix(base, ink, 0.04f);        c[LG_COL_FRAME_HOVER] = lg_mix(base, white, 0.4f);
        c[LG_COL_ACCENT] = lg_mix(brand, ink, 0.35f);      c[LG_COL_SELECTED] = lg_mix(base, brand, 0.4f);
        c[LG_COL_HOVER] = lg__icyus_alpha(brand, 0.14f);   c[LG_COL_SEPARATOR] = c[LG_COL_BORDER];
        c[LG_COL_SCROLL_THUMB] = lg_mix(base, ink, 0.25f); c[LG_COL_SCROLL_THUMB_HOVER] = lg_mix(base, ink, 0.45f);
        c[LG_COL_TEXT_SELECT] = lg__icyus_alpha(brand, 0.45f); c[LG_COL_SHADOW] = lg__icyus_alpha(ink, 0.22f);
        m->outline = lg__icyus_alpha(ink, 0.08f);          m->edge = c[LG_COL_BORDER];
        m->highlight = lg__icyus_alpha(white, 0.7f);       m->lowlight = lg__icyus_alpha(ink, 0.14f);
        m->sheen_top = lg__icyus_alpha(white, 0.33f);      m->sheen_bottom = lg__icyus_alpha(ink, 0.11f);
        m->inset = lg__icyus_alpha(ink, 0.2f);             m->ledge = lg__icyus_alpha(white, 0.8f);
    }
    m->lift = 7; m->press = 1; m->motion = 0.14f;
}
#endif
#endif
