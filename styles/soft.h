/* Loguia style pack: Soft. A flat, friendly look: round pill buttons in a tint of the brand
   colour, rounded fields and popups, no outlines or bevels, a gentle shadow only under
   popups, and smooth fades as the mouse moves.

   Include it after loguia.h (with LOGUIA_IMPLEMENTATION in one file, as for loguia.h), then:

       lg_style_soft(0, 0x6750A4FF);       light, with this brand colour (0 for Soft's own)

   It sets the metrics, the colours and the material; change any of them after. C89. */
#ifndef LOGUIA_STYLE_SOFT_H
#define LOGUIA_STYLE_SOFT_H

LGDEF void lg_style_soft(int dark, unsigned int brand);

#ifdef LOGUIA_IMPLEMENTATION
LGDEF void lg_style_soft(int dark, unsigned int brand) {
    lg_style *s = lg_get_style();
    lg_material *m = &s->material;
    unsigned int *c = s->colors, base;
    const unsigned int black = 0x000000FFu, white = 0xFFFFFFFFu;
    if (!brand) brand = 0x6E5BAAFFu;
    brand |= 255;
    if (dark) lg_style_dark(); else lg_style_light();
    s->rounding = 12; s->border = 1; s->shadow = 16;
    s->padding_x = 14; s->padding_y = 6; s->spacing_y = 8;
    if (dark) {
        base = lg_mix(brand, 0x141218FFu, 0.88f);
        c[LG_COL_WINDOW] = base;                           c[LG_COL_PANEL] = lg_mix(base, black, 0.2f);
        c[LG_COL_TITLE] = lg_mix(base, white, 0.05f);      c[LG_COL_TITLE_ACTIVE] = lg_mix(base, brand, 0.2f);
        c[LG_COL_TEXT] = lg_mix(brand, white, 0.9f);       c[LG_COL_TEXT_DIM] = lg_mix(brand, white, 0.6f);
        c[LG_COL_BORDER] = lg_mix(base, white, 0.16f);     c[LG_COL_SEPARATOR] = lg_mix(base, white, 0.1f);
        c[LG_COL_BUTTON] = lg_mix(base, brand, 0.35f);     c[LG_COL_BUTTON_HOVER] = lg_mix(base, brand, 0.5f);
        c[LG_COL_BUTTON_ACTIVE] = lg_mix(base, brand, 0.65f);
        c[LG_COL_FRAME] = lg_mix(base, white, 0.06f);      c[LG_COL_FRAME_HOVER] = lg_mix(base, white, 0.1f);
        c[LG_COL_ACCENT] = lg_mix(brand, white, 0.35f);    c[LG_COL_SELECTED] = lg_mix(base, brand, 0.4f);
        c[LG_COL_HOVER] = 0xFFFFFF14u;                     c[LG_COL_SHADOW] = 0x00000090u;
        c[LG_COL_SCROLL_THUMB] = lg_mix(base, white, 0.25f); c[LG_COL_SCROLL_THUMB_HOVER] = lg_mix(base, white, 0.4f);
        c[LG_COL_SCROLLBAR] = 0x00000000u;                 c[LG_COL_TEXT_SELECT] = (brand & 0xFFFFFF00u) | 0x66;
    } else {
        base = lg_mix(brand, white, 0.95f);
        c[LG_COL_WINDOW] = base;                           c[LG_COL_PANEL] = white;
        c[LG_COL_TITLE] = lg_mix(base, brand, 0.06f);      c[LG_COL_TITLE_ACTIVE] = lg_mix(base, brand, 0.16f);
        c[LG_COL_TEXT] = lg_mix(brand, black, 0.85f);      c[LG_COL_TEXT_DIM] = lg_mix(brand, black, 0.5f);
        c[LG_COL_BORDER] = lg_mix(base, black, 0.16f);     c[LG_COL_SEPARATOR] = lg_mix(base, black, 0.08f);
        c[LG_COL_BUTTON] = lg_mix(brand, white, 0.78f);    c[LG_COL_BUTTON_HOVER] = lg_mix(brand, white, 0.68f);
        c[LG_COL_BUTTON_ACTIVE] = lg_mix(brand, white, 0.55f);
        c[LG_COL_FRAME] = lg_mix(base, brand, 0.05f);      c[LG_COL_FRAME_HOVER] = lg_mix(base, brand, 0.1f);
        c[LG_COL_ACCENT] = brand;                          c[LG_COL_SELECTED] = lg_mix(brand, white, 0.75f);
        c[LG_COL_HOVER] = 0x0000000Fu;                     c[LG_COL_SHADOW] = 0x1A103040u;
        c[LG_COL_SCROLL_THUMB] = lg_mix(base, black, 0.25f); c[LG_COL_SCROLL_THUMB_HOVER] = lg_mix(base, black, 0.4f);
        c[LG_COL_SCROLLBAR] = 0x00000000u;                 c[LG_COL_TEXT_SELECT] = (brand & 0xFFFFFF00u) | 0x44;
    }
    m->pill = 1; m->motion = 0.16f;     /* flat: no outline, bevel, sheen or lift */
}
#endif
#endif
