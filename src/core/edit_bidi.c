/* A caret is still a byte offset in the original UTF-8. At a direction change the
   preceding and following characters can put that offset at two different x positions. */
static int lg__edit_shape(const char *text, int len, float wrap, int start, int end, lg__shape_row *row,
                          float x, float y, int draw) {
    int a, b, i;
    if (lg__c.mask_cp || start == end) return 0;
    a = wrap < 0 ? 0 : lg__line_start(text, start);
    b = wrap < 0 ? len : lg__line_end(text, end, len);
    for (i = a; i < b && (unsigned char)text[i] < 128; i++) {}
    if (i == b) return 0;                       /* the usual plain ASCII editor */
    lg__shape_part(text + start, text + end, text + a, text + b, LG_TEXT_AUTO, x, y,
                   draw ? lg__col(LG_COL_TEXT) : 0, draw, row);
    return row->count > 0;
}

static float lg__edit_visual_x(const lg__shape_row *row, int at, int trailing) {
    float alternate = 0;
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (at == part->start) {
            alternate = part->rtl ? part->right : part->left;
            if (!trailing) return alternate;
        } else if (at == part->end) {
            alternate = part->rtl ? part->left : part->right;
            if (trailing) return alternate;
        } else if (at > part->start && at < part->end) {
            return part->rtl == trailing ? part->left : part->right;
        }
    }
    return alternate;
}

static int lg__edit_visual_edge(const lg__text_span *part, int right, int *trailing) {
    *trailing = right != part->rtl;
    return *trailing ? part->end : part->start;
}

static int lg__edit_visual_hit(const lg__shape_row *row, float x, int *trailing) {
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (part->right <= part->left) continue;
        if (x < (part->left + part->right) / 2) return lg__edit_visual_edge(part, 0, trailing);
        if (x <= part->right) return lg__edit_visual_edge(part, 1, trailing);
    }
    return lg__edit_visual_edge(&row->clusters[row->count - 1], 1, trailing);
}

static const lg__text_span *lg__edit_visual_step(const lg__shape_row *row, float x, int direction) {
    int i = direction > 0 ? 0 : row->count - 1;
    for (; i >= 0 && i < row->count; i += direction) {
        const lg__text_span *part = &row->clusters[i];
        if (direction > 0 ? part->right > x + 0.0001f : part->left < x - 0.0001f)
            return part;
    }
    return NULL;
}

static void lg__edit_visual_selection(const lg__shape_row *row, int start, int end, int length, int next,
                                      float x, float y, float height, float end_width) {
    int i;
    for (i = 0; i < row->count; i++) {
        const lg__text_span *part = &row->clusters[i];
        if (part->start < end && part->end > start && part->right > part->left)
            lg__fill(lg__r(x + part->left, y, part->right - part->left, height), lg__col(LG_COL_TEXT_SELECT));
    }
    if (end > length && start <= length && next > length) {
        float edge = lg__edit_visual_x(row, length, 1);
        for (i = 0; i < row->count; i++) if (row->clusters[i].end == length) {
            if (row->clusters[i].rtl) edge -= end_width;
            break;
        }
        lg__fill(lg__r(x + edge, y, end_width, height), lg__col(LG_COL_TEXT_SELECT));
    }
}
