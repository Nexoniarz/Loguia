/* Loguia style pack: Classic. The desktop of the late nineties: grey faces with hard 3D edges
   (light on the top and left, dark on the bottom and right, the other way round when pressed),
   white sunken fields, square corners, navy highlights, and everything instant.

   Include it after loguia.h (with LOGUIA_IMPLEMENTATION in one file, as for loguia.h), then:

       lg_style_classic(0);                the grey of old; 1 for a dark grey one

   It sets the metrics, the colours and the material; change any of them after. C89. */
#ifndef LOGUIA_STYLE_CLASSIC_H
#define LOGUIA_STYLE_CLASSIC_H

LGDEF void lg_style_classic(int dark);

#ifdef LOGUIA_IMPLEMENTATION
LGDEF void lg_style_classic(int dark) {
    lg_style *s = lg_get_style();
    lg_material *m = &s->material;
    unsigned int *c = s->colors;
    if (dark) lg_style_dark(); else lg_style_light();
    s->rounding = 0; s->border = 1; s->shadow = 0;
    if (dark) {
        c[LG_COL_WINDOW] = 0x3A3A3AFFu;   c[LG_COL_PANEL] = 0x333333FFu;
        c[LG_COL_TITLE] = 0x2A2A2AFFu;    c[LG_COL_TITLE_ACTIVE] = 0x1F3A6EFFu;
        c[LG_COL_TEXT] = 0xE8E8E8FFu;     c[LG_COL_TEXT_DIM] = 0x9A9A9AFFu;
        c[LG_COL_BORDER] = 0x1A1A1AFFu;   c[LG_COL_SEPARATOR] = 0x262626FFu;
        c[LG_COL_BUTTON] = 0x3A3A3AFFu;   c[LG_COL_BUTTON_HOVER] = 0x444444FFu; c[LG_COL_BUTTON_ACTIVE] = 0x353535FFu;
        c[LG_COL_FRAME] = 0x1E1E1EFFu;    c[LG_COL_FRAME_HOVER] = 0x242424FFu;
        c[LG_COL_ACCENT] = 0x5C8FE0FFu;   c[LG_COL_SELECTED] = 0x1F3A6EFFu;
        c[LG_COL_HOVER] = 0x1F3A6EFFu;    c[LG_COL_SHADOW] = 0x00000000u;
        c[LG_COL_SCROLLBAR] = 0x2A2A2AFFu; c[LG_COL_SCROLL_THUMB] = 0x4A4A4AFFu; c[LG_COL_SCROLL_THUMB_HOVER] = 0x555555FFu;
        c[LG_COL_TEXT_SELECT] = 0x1F3A6EFFu;
        m->highlight = 0x6A6A6AFFu; m->lowlight = 0x262626FFu; m->outline = 0x0A0A0AFFu;
    } else {
        c[LG_COL_WINDOW] = 0xC0C0C0FFu;   c[LG_COL_PANEL] = 0xC0C0C0FFu;
        c[LG_COL_TITLE] = 0xA0A0A0FFu;    c[LG_COL_TITLE_ACTIVE] = 0x8EB4E6FFu;   /* light: the black text stays readable */
        c[LG_COL_TEXT] = 0x000000FFu;     c[LG_COL_TEXT_DIM] = 0x505050FFu;
        c[LG_COL_BORDER] = 0x808080FFu;   c[LG_COL_SEPARATOR] = 0x808080FFu;
        c[LG_COL_BUTTON] = 0xC0C0C0FFu;   c[LG_COL_BUTTON_HOVER] = 0xC8C8C8FFu; c[LG_COL_BUTTON_ACTIVE] = 0xB8B8B8FFu;
        c[LG_COL_FRAME] = 0xFFFFFFFFu;    c[LG_COL_FRAME_HOVER] = 0xFFFFFFFFu;
        c[LG_COL_ACCENT] = 0x2D62C0FFu;   c[LG_COL_SELECTED] = 0xA6CAF0FFu;
        c[LG_COL_HOVER] = 0xA6CAF0FFu;    c[LG_COL_SHADOW] = 0x00000000u;
        c[LG_COL_SCROLLBAR] = 0xDCDCDCFFu; c[LG_COL_SCROLL_THUMB] = 0xC0C0C0FFu; c[LG_COL_SCROLL_THUMB_HOVER] = 0xCCCCCCFFu;
        c[LG_COL_TEXT_SELECT] = 0xA6CAF0FFu;
        m->highlight = 0xFFFFFFFFu; m->lowlight = 0x808080FFu; m->outline = 0x000000FFu;
    }
    m->bevel = 1; m->press = 1;         /* hard edges; instant (no motion) */
}
#endif
#endif
