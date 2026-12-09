/* FriBidi puts runs into visual order. HarfBuzz turns each run into positioned glyphs
   from the font file, and Loguia draws those glyphs into its usual atlas. */
#include <hb-ot.h>
#include <fribidi.h>
#include <limits.h>

static hb_font_t *lg__shape_font(lg__tt *font) {
    if (!font->data) return NULL;
    if (!font->shaper) {
        hb_blob_t *blob = hb_blob_create((const char *)font->data, (unsigned int)font->size, HB_MEMORY_MODE_READONLY, NULL, NULL);
        hb_face_t *face = hb_face_create(blob, 0);
        font->shaper = hb_font_create(face);
        hb_ot_font_set_funcs(font->shaper);
        hb_font_set_scale(font->shaper, font->units, font->units);
        if (font->varied) {
            int at[LG__AXES], a;
            for (a = 0; a < font->naxes; a++) at[a] = (int)(font->axes[a].at * 16384);
            hb_font_set_var_coords_normalized(font->shaper, at, (unsigned int)font->naxes);
        }
        hb_face_destroy(face);
        hb_blob_destroy(blob);
    }
    return font->shaper;
}

typedef struct {
    lg__text_span *clusters;
    int count, capacity;
    float width;
} lg__shape_row;

static int lg__shape_mark(FriBidiChar cp) {
    hb_unicode_general_category_t c = hb_unicode_general_category(hb_unicode_funcs_get_default(), cp);
    return c == HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK || c == HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK ||
           c == HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK || cp == 0x200D;
}

static void lg__shape_span(lg__shape_row *row, const FriBidiChar *chars, const int *offsets,
                           int a, int b, int rtl, float x, float right) {
    int i, pieces = 1, start = a, k;
    float width = right - x;
    if (!row) return;
    for (i = a + 1; i < b; i++) pieces += !lg__shape_mark(chars[i]) && chars[i - 1] != 0x200D;
    if (!lg__ax_grow((void **)&row->clusters, &row->capacity, row->count + pieces, (int)sizeof *row->clusters)) return;
    k = 0;
    for (i = a + 1; i <= b; i++) {
        lg__text_span *part;
        int visual;
        if (i < b && (lg__shape_mark(chars[i]) || chars[i - 1] == 0x200D)) continue;
        visual = rtl ? pieces - 1 - k : k;
        part = &row->clusters[row->count + visual];
        part->start = offsets[start]; part->end = offsets[i]; part->rtl = rtl;
        part->left = x + width * (float)visual / (float)pieces;
        part->right = x + width * (float)(visual + 1) / (float)pieces;
        start = i;
        k++;
    }
    row->count += pieces;
}

/* Reorder a display row using the embedding levels of its whole paragraph. */
static float lg__shape_part(const char *text, const char *end, const char *paragraph, const char *paragraph_end,
                            int direction, float x, float y, unsigned int rgba, int draw, lg__shape_row *row) {
    size_t bytes = (size_t)(paragraph_end - paragraph);
    FriBidiChar *chars = NULL;
    FriBidiCharType *types = NULL;
    FriBidiBracketType *brackets = NULL;
    FriBidiLevel *levels = NULL;
    FriBidiStrIndex *map = NULL;
    int *offsets = NULL;
    hb_script_t *scripts = NULL, script;
    hb_buffer_t *buffer = NULL;
    lg__tt *font = lg__c.font.source && !((lg__tt *)lg__c.font.source)->builtin ? (lg__tt *)lg__c.font.source : NULL;
    FriBidiParType base = direction == LG_TEXT_RTL ? FRIBIDI_PAR_RTL : direction == LG_TEXT_LTR ? FRIBIDI_PAR_LTR : FRIBIDI_PAR_ON;
    const char *p;
    int n = 0, first = 0, last = 0, i, shaped = 0;
    float width = 0, k = font ? font->pixels * lg__c.style.font_scale / (float)font->units : 0;
    if (row) row->count = 0;
    if (text == end) return 0;
    if (bytes > INT_MAX / 4) goto done;
    chars = (FriBidiChar *)LOGUIA_MALLOC(bytes * sizeof *chars);
    types = (FriBidiCharType *)LOGUIA_MALLOC(bytes * sizeof *types);
    brackets = (FriBidiBracketType *)LOGUIA_MALLOC(bytes * sizeof *brackets);
    levels = (FriBidiLevel *)LOGUIA_MALLOC(bytes * sizeof *levels);
    map = (FriBidiStrIndex *)LOGUIA_MALLOC(bytes * sizeof *map);
    offsets = (int *)LOGUIA_MALLOC((bytes + 1) * sizeof *offsets);
    scripts = (hb_script_t *)LOGUIA_MALLOC(bytes * sizeof *scripts);
    if (!chars || !types || !brackets || !levels || !map || !offsets || !scripts) goto done;
    for (p = paragraph; p < paragraph_end; n++) {
        unsigned int cp;
        if (p < text) first++;
        if (p < end) last++;
        offsets[n] = (int)(p - text);
        p = lg__utf8(p, paragraph_end, &cp);
        chars[n] = (FriBidiChar)cp;
        map[n] = n;
    }
    offsets[n] = (int)(paragraph_end - text);
    fribidi_get_bidi_types(chars, n, types);
    fribidi_get_bracket_types(chars, n, types, brackets);
    if (!fribidi_get_par_embedding_levels_ex(types, brackets, n, &base, levels) ||
        !fribidi_reorder_line(0, types, last - first, first, base, levels, NULL, map)) goto done;

    script = HB_SCRIPT_UNKNOWN;
    for (i = first; i < last; i++) {
        hb_script_t s = hb_unicode_script(hb_unicode_funcs_get_default(), chars[i]);
        if (i == first || levels[i] != levels[i - 1]) script = HB_SCRIPT_UNKNOWN;
        if (s != HB_SCRIPT_COMMON && s != HB_SCRIPT_INHERITED && s != HB_SCRIPT_UNKNOWN) script = s;
        scripts[i] = script;
    }
    script = HB_SCRIPT_UNKNOWN;
    for (i = last - 1; i >= first; i--) {
        if (i == last - 1 || levels[i] != levels[i + 1]) script = HB_SCRIPT_UNKNOWN;
        if (scripts[i] == HB_SCRIPT_UNKNOWN) scripts[i] = script;
        else script = scripts[i];
    }
    if (font) buffer = hb_buffer_create();
    if (buffer && !hb_buffer_allocation_successful(buffer)) goto done;
    for (i = first; i < last;) {
        int j = i + 1, start = map[i], rtl = levels[start] & 1, delta = rtl ? -1 : 1;
        unsigned int count, g;
        hb_glyph_info_t *info;
        hb_glyph_position_t *pos;
        if (!buffer || chars[start] == '\t') {
            FriBidiChar cp = chars[start];
            const lg_glyph *glyph;
            float left = width;
            if (rtl) fribidi_get_mirror_char(cp, &cp);
            glyph = lg__glyph(cp);
            if (draw && glyph && cp != '\t') lg__glyph_quad(glyph, x + width, y, rgba);
            width += lg__adv(glyph, cp) * lg__fs();
            lg__shape_span(row, chars, offsets, start, start + 1, rtl, left, width);
            i++;
            continue;
        }
        while (j < last && map[j] == map[j - 1] + delta && levels[map[j]] == levels[start] &&
               scripts[map[j]] == scripts[start] && chars[map[j]] != '\t') j++;
        if (rtl) start = map[j - 1];
        hb_buffer_clear_contents(buffer);
        hb_buffer_add_codepoints(buffer, chars + first, last - first, (unsigned int)(start - first), j - i);
        hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
        hb_buffer_set_script(buffer, scripts[start]);
        hb_buffer_set_language(buffer, hb_language_get_default());
        hb_buffer_set_flags(buffer, HB_BUFFER_FLAG_REMOVE_DEFAULT_IGNORABLES);
        hb_shape(lg__shape_font(font), buffer, NULL, 0);
        info = hb_buffer_get_glyph_infos(buffer, &count);
        pos = hb_buffer_get_glyph_positions(buffer, NULL);
        {
            int logical_end = start + j - i;
            for (g = 0; g < count;) {
                unsigned int q = g + 1;
                int a = (int)info[g].cluster + first;
                float left = width;
                while (q < count && info[q].cluster == info[g].cluster) q++;
                for (; g < q; g++) {
                    if (info[g].codepoint) {
                        if (draw) {
                            const lg_glyph *glyph = lg__find_glyph(LG__GLYPH_ID | info[g].codepoint);
                            if (glyph) lg__glyph_quad(glyph, x + width + (float)pos[g].x_offset * k,
                                                     y - (float)pos[g].y_offset * k, rgba);
                        }
                        width += (float)pos[g].x_advance * k;
                    } else {
                        FriBidiChar cp = chars[a];
                        const lg_glyph *glyph;
                        if (rtl) fribidi_get_mirror_char(cp, &cp);
                        glyph = lg__glyph(cp);
                        if (draw && glyph) lg__glyph_quad(glyph, x + width, y, rgba);
                        width += lg__adv(glyph, cp) * lg__fs();
                    }
                }
                if (rtl) {
                    lg__shape_span(row, chars, offsets, a, logical_end, 1, left, width);
                    logical_end = a;
                } else {
                    int b = q < count ? (int)info[q].cluster + first : logical_end;
                    lg__shape_span(row, chars, offsets, a, b, 0, left, width);
                }
            }
        }
        i = j;
    }
    shaped = 1;
done:
    if (buffer) hb_buffer_destroy(buffer);
    LOGUIA_FREE(chars); LOGUIA_FREE(types); LOGUIA_FREE(brackets);
    LOGUIA_FREE(levels); LOGUIA_FREE(map); LOGUIA_FREE(offsets); LOGUIA_FREE(scripts);
    if (shaped) {
        if (row) row->width = width;
        return width;
    }
    if (row) row->count = 0;
    if (draw) lg__text(x, y, text, end, rgba);
    return lg__text_w(text, end);
}
static float lg__shape_line(const char *text, const char *end, int direction, float x, float y, unsigned int rgba, int draw) {
    return lg__shape_part(text, end, text, end, direction, x, y, rgba, draw, NULL);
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
