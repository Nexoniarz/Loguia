/* FriBidi puts runs into visual order. HarfBuzz turns each run into positioned glyphs
   from the font file, and Loguia draws those glyphs into its usual atlas. */
#include <hb-ot.h>
#include <fribidi.h>
#include <limits.h>

static hb_font_t *lg__shape_font(lg__tt *font) {
    if (!font->shaper) {
        hb_blob_t *blob = hb_blob_create((const char *)font->data, (unsigned int)font->size, HB_MEMORY_MODE_READONLY, NULL, NULL);
        hb_face_t *face = hb_face_create(blob, 0);
        font->shaper = hb_font_create(face);
        hb_ot_font_set_funcs(font->shaper);
        hb_font_set_scale(font->shaper, font->units, font->units);
        hb_face_destroy(face);
        hb_blob_destroy(blob);
    }
    return font->shaper;
}

static float lg__shape_line(const char *text, const char *end, int direction, float x, float y, unsigned int rgba, int draw) {
    size_t bytes = (size_t)(end - text);
    FriBidiChar *chars = NULL;
    FriBidiCharType *types = NULL;
    FriBidiBracketType *brackets = NULL;
    FriBidiLevel *levels = NULL;
    FriBidiStrIndex *map = NULL;
    hb_script_t *scripts = NULL, script;
    hb_buffer_t *buffer = NULL;
    lg__tt *font = (lg__tt *)lg__c.font.source;
    FriBidiParType base = direction == LG_TEXT_RTL ? FRIBIDI_PAR_RTL : direction == LG_TEXT_LTR ? FRIBIDI_PAR_LTR : FRIBIDI_PAR_ON;
    const char *p;
    int n = 0, i, shaped = 0;
    float width = 0, k = font ? font->pixels * lg__c.style.font_scale / (float)font->units : 0;
    if (!bytes) return 0;
    if (!font || bytes > INT_MAX / 4) goto done;
    chars = (FriBidiChar *)LOGUIA_MALLOC(bytes * sizeof *chars);
    types = (FriBidiCharType *)LOGUIA_MALLOC(bytes * sizeof *types);
    brackets = (FriBidiBracketType *)LOGUIA_MALLOC(bytes * sizeof *brackets);
    levels = (FriBidiLevel *)LOGUIA_MALLOC(bytes * sizeof *levels);
    map = (FriBidiStrIndex *)LOGUIA_MALLOC(bytes * sizeof *map);
    scripts = (hb_script_t *)LOGUIA_MALLOC(bytes * sizeof *scripts);
    if (!chars || !types || !brackets || !levels || !map || !scripts) goto done;
    for (p = text; p < end; n++) {
        unsigned int cp;
        p = lg__utf8(p, end, &cp);
        chars[n] = (FriBidiChar)(cp == '\t' ? ' ' : cp);
        map[n] = n;
    }
    fribidi_get_bidi_types(chars, n, types);
    fribidi_get_bracket_types(chars, n, types, brackets);
    if (!fribidi_get_par_embedding_levels_ex(types, brackets, n, &base, levels) ||
        !fribidi_reorder_line(0, types, n, 0, base, levels, NULL, map)) goto done;

    script = HB_SCRIPT_UNKNOWN;
    for (i = 0; i < n; i++) {
        hb_script_t s = hb_unicode_script(hb_unicode_funcs_get_default(), chars[i]);
        if (!i || levels[i] != levels[i - 1]) script = HB_SCRIPT_UNKNOWN;
        if (s != HB_SCRIPT_COMMON && s != HB_SCRIPT_INHERITED && s != HB_SCRIPT_UNKNOWN) script = s;
        scripts[i] = script;
    }
    script = HB_SCRIPT_UNKNOWN;
    for (i = n - 1; i >= 0; i--) {
        if (i == n - 1 || levels[i] != levels[i + 1]) script = HB_SCRIPT_UNKNOWN;
        if (scripts[i] == HB_SCRIPT_UNKNOWN) scripts[i] = script;
        else script = scripts[i];
    }
    buffer = hb_buffer_create();
    if (!hb_buffer_allocation_successful(buffer)) goto done;
    for (i = 0; i < n;) {
        int j = i + 1, start = map[i], rtl = levels[start] & 1, delta = rtl ? -1 : 1;
        unsigned int count, g;
        hb_glyph_info_t *info;
        hb_glyph_position_t *pos;
        while (j < n && map[j] == map[j - 1] + delta && levels[map[j]] == levels[start] && scripts[map[j]] == scripts[start]) j++;
        if (rtl) start = map[j - 1];
        hb_buffer_clear_contents(buffer);
        hb_buffer_add_codepoints(buffer, chars, n, (unsigned int)start, j - i);
        hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
        hb_buffer_set_script(buffer, scripts[start]);
        hb_buffer_set_language(buffer, hb_language_get_default());
        hb_buffer_set_flags(buffer, HB_BUFFER_FLAG_REMOVE_DEFAULT_IGNORABLES);
        hb_shape(lg__shape_font(font), buffer, NULL, 0);
        info = hb_buffer_get_glyph_infos(buffer, &count);
        pos = hb_buffer_get_glyph_positions(buffer, NULL);
        for (g = 0; g < count; g++) {
            if (draw) {
                const lg_glyph *glyph = lg__find_glyph(LG__GLYPH_ID | info[g].codepoint);
                if (glyph) lg__glyph_quad(glyph, x + width + (float)pos[g].x_offset * k, y - (float)pos[g].y_offset * k, rgba);
            }
            width += (float)pos[g].x_advance * k;
        }
        i = j;
    }
    shaped = 1;
done:
    if (buffer) hb_buffer_destroy(buffer);
    LOGUIA_FREE(chars); LOGUIA_FREE(types); LOGUIA_FREE(brackets);
    LOGUIA_FREE(levels); LOGUIA_FREE(map); LOGUIA_FREE(scripts);
    if (shaped) return width;
    if (draw) lg__text(x, y, text, end, rgba);
    return lg__text_w(text, end);
}
LGDEF float lg_shaped_text_width(const char *text, int direction) {
    return text ? lg__shape_line(text, text + strcspn(text, "\n"), direction, 0, 0, 0, 0) : 0;
}
LGDEF void lg_draw_shaped_text(float x, float y, const char *text, int direction, unsigned int rgba) {
    if (text) lg__shape_line(text, text + strcspn(text, "\n"), direction, x, y, rgba, 1);
}
LGDEF void lg_shaped_label(const char *text, int direction) {
    const char *end;
    lg__rect r;
    if (!text) return;
    end = text + strcspn(text, "\n");
    r = lg__place(lg__shape_line(text, end, direction, 0, 0, 0, 0), lg__line_h());
    lg__shape_line(text, end, direction, r.x, r.y, lg__col(LG_COL_TEXT), 1);
    lg__ax_add(LG_ROLE_LABEL, 0, r, text, end, 0);
}
