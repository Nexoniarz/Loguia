/* Loguia style pack: Classic. The desktop of the late nineties: grey faces with edges two lines
   deep (white and light grey on the top and left, grey and black on the bottom and right, the
   other way round when pressed), white sunken fields, a navy title bar fading to blue with white
   words, navy selections with white text, square corners, and everything instant.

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
    unsigned int *c = s->colors, face = dark ? 0x3C3C3CFFu : 0xC0C0C0FFu;
    if (dark) lg_style_dark(); else lg_style_light();
    s->rounding = 0; s->border = 2; s->shadow = 0;
    s->padding_x = 7; s->padding_y = 4; s->spacing_y = 6; s->window_padding = 9; s->scrollbar_size = 16;
    c[LG_COL_WINDOW] = c[LG_COL_PANEL] = face;
    c[LG_COL_BUTTON] = c[LG_COL_BUTTON_HOVER] = c[LG_COL_BUTTON_ACTIVE] = face;      /* no glow: buttons only press in */
    c[LG_COL_SCROLL_THUMB] = c[LG_COL_SCROLL_THUMB_HOVER] = face;
    c[LG_COL_TITLE_ACTIVE] = 0x000080FFu;  m->title_fade = 0x1084D0FFu;
    c[LG_COL_TITLE_TEXT] = 0xFFFFFFFFu;
    c[LG_COL_SELECTED] = 0x000080FFu;     c[LG_COL_SELECTED_TEXT] = 0xFFFFFFFFu;
    c[LG_COL_ACCENT] = dark ? 0x6F9BEAFFu : 0x000080FFu;
    c[LG_COL_SHADOW] = 0;
    if (dark) {
        c[LG_COL_TITLE] = 0x5A5A5AFFu;
        c[LG_COL_TEXT] = 0xEAEAEAFFu;     c[LG_COL_TEXT_DIM] = 0x9A9A9AFFu;
        c[LG_COL_BORDER] = 0x262626FFu;   c[LG_COL_SEPARATOR] = 0x262626FFu;
        c[LG_COL_FRAME] = 0x1E1E1EFFu;    c[LG_COL_FRAME_HOVER] = 0x1E1E1EFFu;
        c[LG_COL_HOVER] = 0xFFFFFF10u;    c[LG_COL_SCROLLBAR] = 0x2E2E2EFFu;
        c[LG_COL_TEXT_SELECT] = 0x3A6EE080u;
        m->highlight = 0x7A7A7AFFu; m->light = 0x585858FFu; m->lowlight = 0x262626FFu; m->outline = 0x000000FFu;
    } else {
        c[LG_COL_TITLE] = 0x808080FFu;
        c[LG_COL_TEXT] = 0x000000FFu;     c[LG_COL_TEXT_DIM] = 0x808080FFu;
        c[LG_COL_BORDER] = 0x808080FFu;   c[LG_COL_SEPARATOR] = 0x808080FFu;
        c[LG_COL_FRAME] = 0xFFFFFFFFu;    c[LG_COL_FRAME_HOVER] = 0xFFFFFFFFu;
        c[LG_COL_HOVER] = 0x0000000Cu;    c[LG_COL_SCROLLBAR] = 0xE0E0E0FFu;
        c[LG_COL_TEXT_SELECT] = 0x00008060u;
        m->highlight = 0xFFFFFFFFu; m->light = 0xDFDFDFFFu; m->lowlight = 0x808080FFu; m->outline = 0x000000FFu;
    }
    m->bevel = 2; m->press = 1;         /* two lines deep; instant (no motion) */
    m->menu_lit = 1;                    /* the menu row under the pointer turns navy */
}
#endif
#endif
