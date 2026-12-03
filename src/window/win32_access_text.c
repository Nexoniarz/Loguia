/* Included by the Win32 UI Automation bridge after its shared provider code. */

/* Keep line breaks and visible text positions from the actual editor draw pass. */
static void lg__uia_record_text(unsigned int id, const char *text, int start, int end, int next,
                               float x, float y, float height, lg__rect clip, const lg__text_span *spans, int count) {
    lg__uia_layout *layout = &lg__uia_edit_layout;
    lg__uia_line *line;
    int i, j;
    float scale;
    if (!lg__uia_started || !lg__c.ax_on || lg__current != lg__native_context) return;
    if (!lg__ax_grow((void **)&layout->lines, &layout->line_capacity, layout->count + 1, (int)sizeof *line)) return;
    line = &layout->lines[layout->count++];
    memset(line, 0, sizeof *line);
    line->id = id;
    line->start = start;
    line->end = end;
    line->next = next;
    line->positions = -1;
    if (y + height <= clip.y || y >= clip.y + clip.h || clip.w <= 0) return;
    line->clip = lg__r(clip.x, lg__max(clip.y, y), clip.w,
                     lg__min(y + height, clip.y + clip.h) - lg__max(clip.y, y));
    scale = lg__c.pixel_scale;
    x = lg__floor(x * scale) / scale;
    if (next > end) line->trailing = lg__text_w(" ", &" "[1]) / 2;
    if (count > 0 && count <= INT_MAX - layout->span_used &&
        lg__ax_grow((void **)&layout->spans, &layout->span_capacity, layout->span_used + count, (int)sizeof *spans)) {
        line->span_first = layout->span_used;
        line->span_count = count;
        for (i = 0; i < count; i++) {
            lg__text_span *part = &layout->spans[layout->span_used++];
            *part = spans[i];
            part->start += start; part->end += start;
            part->left += x; part->right += x;
        }
        return;
    }
    if (end - start >= INT_MAX - layout->used) return;
    if (!lg__ax_grow((void **)&layout->positions, &layout->position_capacity, layout->used + end - start + 1,
                     (int)sizeof *layout->positions)) return;
    line->positions = layout->used;
    layout->used += end - start + 1;
    for (i = start; i < end; i = j) {
        unsigned int cp;
        const char *after = lg__utf8(text + i, text + end, &cp);
        for (j = i; text + j < after; j++)
            layout->positions[line->positions + j - start] = x;
        x += lg__adv(lg__glyph(cp), cp) * lg__fs();
    }
    layout->positions[line->positions + end - start] = x;
}

typedef struct {
    const void *vtbl;
    lg__uia_provider *provider;
    LONG refs;
    int start, end;                   /* UTF-8 byte offsets, clamped to the current text */
} lg__uia_text_range;

typedef struct {
    const lg__uia_tree *tree;
    const lg__uia_row *row;
    const lg_access_node *node;
    const char *text;
    int length;
} lg__uia_document;

static int lg__uia_document_for(lg__uia_provider *provider, lg__uia_document *doc) {
    int row = lg__uia_find(lg__uia_current, provider);
    const lg_access_node *node = lg__uia_node(lg__uia_current, row);
    if (!node || !(lg__uia_patterns(node) & (1U << LG__UIA_TEXT))) return 0;
    doc->tree = lg__uia_current;
    doc->row = &doc->tree->rows[row];
    doc->node = node;
    doc->text = node->text;
    doc->length = (int)strlen(node->text);
    return 1;
}

static int lg__uia_text_offset(const lg__uia_document *doc, int offset) {
    if (offset >= doc->length) return doc->length;
    if (offset < 0) return 0;
    while (offset > 0 && ((unsigned char)doc->text[offset] & 0xC0) == 0x80) offset--;
    return offset;
}

static const lg__uia_line *lg__uia_text_lines(const lg__uia_document *doc) {
    return doc->row->text_count ? doc->tree->layout.lines + doc->row->text_first : NULL;
}

static float lg__uia_text_x(const lg__uia_document *doc, const lg__uia_line *line, int offset) {
    if (offset > line->end)
        return doc->tree->layout.positions[line->positions + line->end - line->start] + line->trailing;
    return doc->tree->layout.positions[line->positions + offset - line->start];
}

static int lg__uia_offset_at(const lg__uia_document *doc, const lg__uia_line *line, double x) {
    int at, next;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        for (at = 0; at < line->span_count; at++) {
            const lg__text_span *part = &spans[at];
            if (x < (part->left + part->right) / 2) return part->rtl ? part->end : part->start;
            if (x <= part->right || at + 1 == line->span_count) return part->rtl ? part->start : part->end;
        }
    }
    for (at = line->start; at < line->end; at = next) {
        next = lg__next_char(doc->text, at, line->end);
        if (x < (lg__uia_text_x(doc, line, at) + lg__uia_text_x(doc, line, next)) / 2) break;
    }
    return at;
}

static int lg__uia_line_range(const lg__uia_document *doc, const lg__uia_line *line, int *start, int *end) {
    int i;
    const float *positions;
    float left = line->clip.x, right = left + line->clip.w;
    if (doc->tree->offscreen) return 0;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        *start = line->next; *end = line->start;
        for (i = 0; i < line->span_count; i++) {
            const lg__text_span *part = &spans[i];
            if (part->right <= left || part->left >= right) continue;
            if (part->start < *start) *start = part->start;
            if (part->end > *end) *end = part->end;
        }
        if (*end == line->end) *end = line->next;
        return *start < *end;
    }
    if (line->positions < 0) return 0;
    positions = doc->tree->layout.positions + line->positions;
    if (positions[0] > right || positions[line->end - line->start] + line->trailing < left) return 0;
    for (i = line->start; i < line->end;) {
        int next = lg__next_char(doc->text, i, line->end);
        if (positions[next - line->start] >= left) break;
        i = next;
    }
    *start = i;
    while (i < line->end && positions[i - line->start] < right)
        i = lg__next_char(doc->text, i, line->end);
    *end = i == line->end && positions[i - line->start] < right ? line->next : i;
    return 1;
}

static ULONG STDMETHODCALLTYPE lg__uia_text_range_ref(lg__uia_text_range *self) {
    return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG STDMETHODCALLTYPE lg__uia_text_range_unref(lg__uia_text_range *self) {
    LONG remaining = InterlockedDecrement(&self->refs);
    if (!remaining) {
        lg__uia_unref(self->provider);
        HeapFree(GetProcessHeap(), 0, self);
    }
    return (ULONG)remaining;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_range_query(lg__uia_text_range *self, REFIID iid, void **out) {
    static const GUID range = {0x5347ad7b, 0xc355, 0x46f8, {0xaf,0xf5,0x90,0x90,0x33,0x58,0x2f,0x63}};
    if (!out) return E_POINTER;
    *out = NULL;
    if (memcmp(LG__UIA_IID(iid), &range, sizeof(GUID)) && memcmp(LG__UIA_IID(iid), &lg__uia_unknown, sizeof(GUID)))
        return E_NOINTERFACE;
    lg__uia_text_range_ref(self);
    *out = self;
    return S_OK;
}

static HRESULT lg__uia_new_text_range(lg__uia_provider *provider, int start, int end, ITextRangeProvider **out);

static HRESULT STDMETHODCALLTYPE lg__uia_text_clone(lg__uia_text_range *self, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc))
        result = lg__uia_new_text_range(self->provider, lg__uia_text_offset(&doc, self->start),
                                        lg__uia_text_offset(&doc, self->end), out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static const lg__uia_text_range *lg__uia_other_range(const lg__uia_text_range *self, ITextRangeProvider *range) {
    const lg__uia_text_range *other = (const lg__uia_text_range *)range;
    return other && other->vtbl == self->vtbl && other->provider == self->provider ? other : NULL;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_compare(lg__uia_text_range *self, ITextRangeProvider *range, BOOL *out) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    *out = FALSE;
    if (!other) return S_OK;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = lg__uia_text_offset(&doc, self->start) == lg__uia_text_offset(&doc, other->start) &&
                     lg__uia_text_offset(&doc, self->end) == lg__uia_text_offset(&doc, other->end);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static int lg__uia_endpoint(const lg__uia_document *doc, const lg__uia_text_range *range, enum TextPatternRangeEndpoint which) {
    return lg__uia_text_offset(doc, which == TextPatternRangeEndpoint_Start ? range->start : range->end);
}

static void lg__uia_set_endpoint(lg__uia_text_range *range, enum TextPatternRangeEndpoint which, int at) {
    if (which == TextPatternRangeEndpoint_Start) {
        range->start = at;
        if (range->end < at) range->end = at;
    } else {
        range->end = at;
        if (range->start > at) range->start = at;
    }
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_compare_endpoints(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    ITextRangeProvider *range, enum TextPatternRangeEndpoint target, int *out) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    *out = 0;
    if (!other) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = lg__uia_endpoint(&doc, self, which) - lg__uia_endpoint(&doc, other, target);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static int lg__uia_word_class(const lg__uia_document *doc, int at) {
    wchar_t text[2];
    WORD type[2] = {0, 0};
    int end = lg__next_char(doc->text, at, doc->length);
    int count = MultiByteToWideChar(CP_UTF8, 0, doc->text + at, end - at, text, 2);
    if (count) GetStringTypeW(CT_CTYPE1, text, count, type);
    if (type[0] & C1_SPACE) return 0;
    return (type[0] & (C1_ALPHA | C1_DIGIT)) || doc->text[at] == '_' || count == 2 ? 1 : 2;
}

static int lg__uia_unit_boundary(const lg__uia_document *doc, enum TextUnit unit, int at) {
    if (!at || at == doc->length) return 1;
    switch (unit) {
    case TextUnit_Character: return 1;
    case TextUnit_Format: case TextUnit_Word: {
        int group = lg__uia_word_class(doc, at);
        return group && lg__uia_word_class(doc, lg__prev_char(doc->text, at)) != group;
    }
    case TextUnit_Line: {
        const lg__uia_line *lines = lg__uia_text_lines(doc);
        int a = 0, b = doc->row->text_count;
        if (!b) return doc->text[at - 1] == '\n';
        while (a < b) {
            int middle = a + (b - a) / 2;
            if (lines[middle].start == at) return 1;
            if (lines[middle].start < at) a = middle + 1;
            else b = middle;
        }
        return 0;
    }
    case TextUnit_Paragraph: return doc->text[at - 1] == '\n';
    default: return 0;                /* page and document are the whole field */
    }
}

static int lg__uia_step_unit(const lg__uia_document *doc, enum TextUnit unit, int at, int direction) {
    if (unit == TextUnit_Page || unit == TextUnit_Document) return direction < 0 ? 0 : doc->length;
    do {
        at = direction < 0 ? lg__prev_char(doc->text, at) : lg__next_char(doc->text, at, doc->length);
    } while (!lg__uia_unit_boundary(doc, unit, at));
    return at;
}

static int lg__uia_unit_start(const lg__uia_document *doc, enum TextUnit unit, int at) {
    if (at == doc->length && at) at = lg__prev_char(doc->text, at);
    return lg__uia_unit_boundary(doc, unit, at) ? at : lg__uia_step_unit(doc, unit, at, -1);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_expand_unit(lg__uia_text_range *self, enum TextUnit unit) {
    lg__uia_document doc;
    int live;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) {
        self->start = lg__uia_unit_start(&doc, unit, lg__uia_text_offset(&doc, self->start));
        self->end = lg__uia_step_unit(&doc, unit, self->start, 1);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_find_attribute(lg__uia_text_range *self, TEXTATTRIBUTEID id, VARIANT value,
                                                              BOOL backward, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    (void)backward;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        result = S_OK;
        if (id == UIA_IsReadOnlyAttributeId && V_VT(&value) == VT_BOOL &&
            lg__uia_read_only(doc.node) == (V_BOOL(&value) != VARIANT_FALSE))
            result = lg__uia_new_text_range(self->provider, lg__uia_text_offset(&doc, self->start),
                                            lg__uia_text_offset(&doc, self->end), out);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static BSTR lg__uia_text_slice(const char *text, int bytes) {
    int size = bytes ? MultiByteToWideChar(CP_UTF8, 0, text, bytes, NULL, 0) : 0;
    BSTR result = lg__uia_alloc_string(NULL, (UINT)size);
    if (result && size) MultiByteToWideChar(CP_UTF8, 0, text, bytes, result, size);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_find_text(lg__uia_text_range *self, BSTR text, BOOL backward,
                                                         BOOL ignore_case, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    int size = (int)lg__uia_string_length(text);
    *out = NULL;
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        BSTR haystack = lg__uia_text_slice(doc.text + start, end - start);
        result = haystack ? S_OK : E_OUTOFMEMORY;
        if (haystack) {
            int last = (int)lg__uia_string_length(haystack) - size;
            int at = backward ? last : 0, step = backward ? -1 : 1;
            for (; at >= 0 && at <= last; at += step) {
                if ((haystack[at] >= 0xDC00 && haystack[at] < 0xE000) ||
                    (haystack[at + size] >= 0xDC00 && haystack[at + size] < 0xE000)) continue;
                if (CompareStringOrdinal(haystack + at, size, text, size, ignore_case) == CSTR_EQUAL) {
                    int first_byte = WideCharToMultiByte(CP_UTF8, 0, haystack, at, NULL, 0, NULL, NULL);
                    int last_byte = WideCharToMultiByte(CP_UTF8, 0, haystack, at + size, NULL, 0, NULL, NULL);
                    if (at && !first_byte) continue;
                    result = lg__uia_new_text_range(self->provider, start + first_byte, start + last_byte, out);
                    break;
                }
            }
            lg__uia_free_string(haystack);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_attribute(lg__uia_text_range *self, TEXTATTRIBUTEID id, VARIANT *out) {
    lg__uia_document doc;
    int live;
    memset(out, 0, sizeof *out);
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live && id == UIA_IsReadOnlyAttributeId) lg__uia_bool(out, lg__uia_read_only(doc.node));
    ReleaseSRWLockShared(&lg__uia_lock);
    if (!live) return LG__UIA_UNAVAILABLE;
    if (V_VT(out) == VT_EMPTY && lg__uia_unsupported_value) {
        HRESULT result = lg__uia_unsupported_value(&V_UNKNOWN(out));
        if (SUCCEEDED(result)) V_VT(out) = VT_UNKNOWN;
        return result;
    }
    return S_OK;
}

static int lg__uia_range_rect(const lg__uia_document *doc, const lg__uia_line *line, int start, int end, double rect[4]) {
    int a = start > line->start ? start : line->start;
    int b = end < line->next ? end : line->next;
    float left, right;
    if (a >= b || doc->tree->offscreen) return 0;
    if (line->span_count) {
        const lg__text_span *spans = doc->tree->layout.spans + line->span_first;
        int i;
        left = line->clip.x + line->clip.w; right = line->clip.x;
        for (i = 0; i < line->span_count; i++) {
            const lg__text_span *part = &spans[i];
            if (part->end > a && part->start < b) {
                left = lg__min(left, part->left);
                right = lg__max(right, part->right);
            }
            if (b > line->end && part->end == line->end) {
                left = lg__min(left, part->rtl ? part->left - line->trailing : part->right);
                right = lg__max(right, part->rtl ? part->left : part->right + line->trailing);
            }
        }
    } else {
        if (line->positions < 0) return 0;
        left = lg__uia_text_x(doc, line, a);
        right = lg__uia_text_x(doc, line, b);
    }
    left = lg__max(left, line->clip.x);
    right = lg__min(right, line->clip.x + line->clip.w);
    if (right <= left) return 0;
    rect[0] = doc->tree->origin.x + left * doc->tree->scale_x;
    rect[1] = doc->tree->origin.y + line->clip.y * doc->tree->scale_y;
    rect[2] = (right - left) * doc->tree->scale_x;
    rect[3] = line->clip.h * doc->tree->scale_y;
    return 1;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_rects(lg__uia_text_range *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        double rect[4];
        int i, j, count = 0;
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        LONG index = 0;
        for (i = 0; i < doc.row->text_count; i++)
            count += lg__uia_range_rect(&doc, &lines[i], start, end, rect);
        *out = lg__uia_array(VT_R8, 0, (ULONG)count * 4);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (i = 0; SUCCEEDED(result) && index < count * 4 && i < doc.row->text_count; i++) {
            if (!lg__uia_range_rect(&doc, &lines[i], start, end, rect)) continue;
            for (j = 0; j < 4 && SUCCEEDED(result); j++, index++)
                result = lg__uia_array_put(*out, &index, &rect[j]);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_enclosing(lg__uia_text_range *self, IRawElementProviderSimple **out) {
    lg__uia_document doc;
    int live;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) *out = (IRawElementProviderSimple *)lg__uia_ref(self->provider, LG__UIA_SIMPLE);
    ReleaseSRWLockShared(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_get(lg__uia_text_range *self, int maximum, BSTR *out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    if (maximum < -1) return E_INVALIDARG;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        int start = lg__uia_text_offset(&doc, self->start), end = lg__uia_text_offset(&doc, self->end);
        if (maximum >= 0) {
            int at = start;
            while (at < end && maximum) {
                unsigned int cp;
                const char *next = lg__utf8(doc.text + at, doc.text + end, &cp);
                maximum -= cp > 0xFFFF ? 2 : 1;
                if (maximum < 0) break;
                at = (int)(next - doc.text);
            }
            end = at;
        }
        *out = lg__uia_text_slice(doc.text + start, end - start);
        result = *out ? S_OK : E_OUTOFMEMORY;
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move(lg__uia_text_range *self, enum TextUnit unit, int count, int *out) {
    lg__uia_document doc;
    int live;
    *out = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live && count) {
        int at = lg__uia_text_offset(&doc, self->start);
        int empty = at == lg__uia_text_offset(&doc, self->end);
        int step = count < 0 ? -1 : 1;
        if (!empty) at = lg__uia_unit_start(&doc, unit, at);
        while (*out != count) {
            int next = lg__uia_step_unit(&doc, unit, at, step);
            if (next == at || (!empty && next == doc.length)) break;
            at = next;
            *out += step;
        }
        self->start = at;
        self->end = empty ? at : lg__uia_step_unit(&doc, unit, at, 1);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move_endpoint(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    enum TextUnit unit, int count, int *out) {
    lg__uia_document doc;
    int live;
    *out = 0;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) {
        int at = lg__uia_endpoint(&doc, self, which), step = count < 0 ? -1 : 1;
        while (*out != count) {
            int next = lg__uia_step_unit(&doc, unit, at, step);
            if (next == at) break;
            at = next;
            *out += step;
        }
        lg__uia_set_endpoint(self, which, at);
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_move_to_range(lg__uia_text_range *self, enum TextPatternRangeEndpoint which,
    ITextRangeProvider *range, enum TextPatternRangeEndpoint target) {
    const lg__uia_text_range *other = lg__uia_other_range(self, range);
    lg__uia_document doc;
    int live;
    if (!other) return E_INVALIDARG;
    AcquireSRWLockExclusive(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    if (live) lg__uia_set_endpoint(self, which, lg__uia_endpoint(&doc, other, target));
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}

static HRESULT lg__uia_text_request(lg__uia_text_range *self, int action, BOOL top) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    AcquireSRWLockExclusive(&lg__uia_lock);
    if (lg__uia_document_for(self->provider, &doc)) {
        if (doc.node->state & LG_ACCESS_DISABLED) result = LG__UIA_DISABLED;
        else result = lg__uia_enqueue(self->provider, action, top != FALSE, NULL,
                                      lg__ax_chars(doc.text, lg__uia_text_offset(&doc, self->start)),
                                      lg__ax_chars(doc.text, lg__uia_text_offset(&doc, self->end)));
    }
    ReleaseSRWLockExclusive(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_select(lg__uia_text_range *self) {
    return lg__uia_text_request(self, LG__AX_SELECT_TEXT, FALSE);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_multiselect(lg__uia_text_range *self) {
    (void)self;
    return LG__UIA_INVALID_OPERATION;       /* The editor has a single selection. */
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_scroll(lg__uia_text_range *self, BOOL top) {
    return lg__uia_text_request(self, LG__AX_SCROLL_TEXT, top);
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_children(lg__uia_text_range *self, SAFEARRAY **out) {
    lg__uia_document doc;
    int live;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->provider, &doc);
    ReleaseSRWLockShared(&lg__uia_lock);
    if (!live) return LG__UIA_UNAVAILABLE;
    *out = lg__uia_array(VT_UNKNOWN, 0, 0);
    return *out ? S_OK : E_OUTOFMEMORY;
}

#define LG__UIA_TEXT_METHOD(name, ...) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_text_range *, __VA_ARGS__)
#define LG__UIA_TEXT_NOARG(name) HRESULT (STDMETHODCALLTYPE *name)(lg__uia_text_range *)
static const struct {
    LG__UIA_TEXT_METHOD(query, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *ref)(lg__uia_text_range *);
    ULONG (STDMETHODCALLTYPE *unref)(lg__uia_text_range *);
    LG__UIA_TEXT_METHOD(clone, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(compare, ITextRangeProvider *, BOOL *);
    LG__UIA_TEXT_METHOD(compare_endpoints, enum TextPatternRangeEndpoint, ITextRangeProvider *, enum TextPatternRangeEndpoint, int *);
    LG__UIA_TEXT_METHOD(expand_unit, enum TextUnit);
    LG__UIA_TEXT_METHOD(find_attribute, TEXTATTRIBUTEID, VARIANT, BOOL, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(find_text, BSTR, BOOL, BOOL, ITextRangeProvider **);
    LG__UIA_TEXT_METHOD(attribute, TEXTATTRIBUTEID, VARIANT *);
    LG__UIA_TEXT_METHOD(rects, SAFEARRAY **);
    LG__UIA_TEXT_METHOD(enclosing, IRawElementProviderSimple **);
    LG__UIA_TEXT_METHOD(text, int, BSTR *);
    LG__UIA_TEXT_METHOD(move, enum TextUnit, int, int *);
    LG__UIA_TEXT_METHOD(move_endpoint, enum TextPatternRangeEndpoint, enum TextUnit, int, int *);
    LG__UIA_TEXT_METHOD(move_to_range, enum TextPatternRangeEndpoint, ITextRangeProvider *, enum TextPatternRangeEndpoint);
    LG__UIA_TEXT_NOARG(select);
    LG__UIA_TEXT_NOARG(add_to_selection);
    LG__UIA_TEXT_NOARG(remove_from_selection);
    LG__UIA_TEXT_METHOD(scroll, BOOL);
    LG__UIA_TEXT_METHOD(children, SAFEARRAY **);
} lg__uia_text_range_vtbl = {
    lg__uia_text_range_query, lg__uia_text_range_ref, lg__uia_text_range_unref,
    lg__uia_text_clone, lg__uia_text_compare, lg__uia_text_compare_endpoints, lg__uia_text_expand_unit,
    lg__uia_text_find_attribute, lg__uia_text_find_text, lg__uia_text_attribute, lg__uia_text_rects,
    lg__uia_text_enclosing, lg__uia_text_get, lg__uia_text_move, lg__uia_text_move_endpoint, lg__uia_text_move_to_range,
    lg__uia_text_select, lg__uia_text_multiselect, lg__uia_text_multiselect, lg__uia_text_scroll, lg__uia_text_children
};
#undef LG__UIA_TEXT_NOARG
#undef LG__UIA_TEXT_METHOD

static HRESULT lg__uia_new_text_range(lg__uia_provider *provider, int start, int end, ITextRangeProvider **out) {
    lg__uia_text_range *range = (lg__uia_text_range *)HeapAlloc(GetProcessHeap(), 0, sizeof *range);
    *out = NULL;
    if (!range) return E_OUTOFMEMORY;
    lg__uia_ref(provider, LG__UIA_SIMPLE);
    range->vtbl = &lg__uia_text_range_vtbl;
    range->provider = provider;
    range->refs = 1;
    range->start = start;
    range->end = end;
    *out = (ITextRangeProvider *)range;
    return S_OK;
}

static HRESULT lg__uia_put_text_range(SAFEARRAY *array, LONG index, lg__uia_provider *provider, int start, int end) {
    ITextRangeProvider *range;
    HRESULT result = lg__uia_new_text_range(provider, start, end, &range);
    if (SUCCEEDED(result)) {
        result = lg__uia_array_put(array, &index, range);
        lg__uia_text_range_unref((lg__uia_text_range *)range);
    }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_selection(lg__uia_interface *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        int focused = (doc.node->state & LG_ACCESS_FOCUSED) != 0;
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)focused);
        result = *out ? S_OK : E_OUTOFMEMORY;
        if (SUCCEEDED(result) && focused) {
            int a = lg__ax_bytes(doc.text, doc.node->caret), b = lg__ax_bytes(doc.text, doc.node->selection);
            result = lg__uia_put_text_range(*out, 0, self->owner, a < b ? a : b, a < b ? b : a);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_visible(lg__uia_interface *self, SAFEARRAY **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        int start, end, i, count = 0;
        LONG index = 0;
        for (i = 0; i < doc.row->text_count; i++)
            count += lg__uia_line_range(&doc, &lines[i], &start, &end);
        *out = lg__uia_array(VT_UNKNOWN, 0, (ULONG)count);
        result = *out ? S_OK : E_OUTOFMEMORY;
        for (i = 0; SUCCEEDED(result) && index < count && i < doc.row->text_count; i++) {
            if (lg__uia_line_range(&doc, &lines[i], &start, &end))
                result = lg__uia_put_text_range(*out, index++, self->owner, start, end);
        }
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    if (FAILED(result) && *out) { lg__uia_array_free(*out); *out = NULL; }
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_from_child(lg__uia_interface *self, IRawElementProviderSimple *child,
                                                         ITextRangeProvider **out) {
    (void)self; (void)child;
    *out = NULL;
    return E_INVALIDARG;              /* Plain text has no embedded elements. */
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_from_point(lg__uia_interface *self, struct UiaPoint point, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) {
        const lg__uia_line *lines = lg__uia_text_lines(&doc);
        double x = (point.x - doc.tree->origin.x) / doc.tree->scale_x;
        double y = (point.y - doc.tree->origin.y) / doc.tree->scale_y;
        const lg__uia_line *nearest = NULL;
        int i, at = 0;
        for (i = 0; i < doc.row->text_count; i++) {
            if (lines[i].positions < 0 && !lines[i].span_count) continue;
            nearest = &lines[i];
            if (y < nearest->clip.y + nearest->clip.h) break;
        }
        if (nearest) {
            if (x < nearest->clip.x) x = nearest->clip.x;
            if (x > nearest->clip.x + nearest->clip.w) x = nearest->clip.x + nearest->clip.w;
            at = lg__uia_offset_at(&doc, nearest, x);
        }
        result = lg__uia_new_text_range(self->owner, at, at, out);
    }
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_document(lg__uia_interface *self, ITextRangeProvider **out) {
    lg__uia_document doc;
    HRESULT result = LG__UIA_UNAVAILABLE;
    *out = NULL;
    AcquireSRWLockShared(&lg__uia_lock);
    if (lg__uia_document_for(self->owner, &doc)) result = lg__uia_new_text_range(self->owner, 0, doc.length, out);
    ReleaseSRWLockShared(&lg__uia_lock);
    return result;
}

static HRESULT STDMETHODCALLTYPE lg__uia_text_selection_support(lg__uia_interface *self, enum SupportedTextSelection *out) {
    lg__uia_document doc;
    int live;
    AcquireSRWLockShared(&lg__uia_lock);
    live = lg__uia_document_for(self->owner, &doc);
    ReleaseSRWLockShared(&lg__uia_lock);
    *out = live ? SupportedTextSelection_Single : SupportedTextSelection_None;
    return live ? S_OK : LG__UIA_UNAVAILABLE;
}
