/* Selecting and copying drawn text: a chat, a log, a document. See lg_select_begin. */
typedef struct { int line, at; } lg__sel_pos;
static struct {
    char region[64];
    lg__sel_pos from, to, aim;     /* anchor, other end, and where the pointer is this frame */
    int has, dragging, pressed, line, active, last_count, aim_set, want_menu, click_line;
    double click_time;
    char *copy;
    size_t len, cap;
} lg__sel;
static const char *lg__sel_copy_label = "Copy", *lg__sel_all_label = "Select all";
LGDEF void lg_select_labels(const char *copy, const char *select_all) {
    lg__sel_copy_label = copy ? copy : "Copy";
    lg__sel_all_label = select_all ? select_all : "Select all";
}
static int lg__sel_before(lg__sel_pos a, lg__sel_pos b) { return a.line < b.line || (a.line == b.line && a.at < b.at); }
static void lg__sel_append(const char *s, size_t n) {
    if (lg__sel.len + n + 1 > lg__sel.cap) {
        size_t cap = (lg__sel.len + n + 1) * 2;
        char *more = (char *)LOGUIA_MALLOC(cap);
        if (!more) return;
        if (lg__sel.len) memcpy(more, lg__sel.copy, lg__sel.len);
        LOGUIA_FREE(lg__sel.copy);
        lg__sel.copy = more;
        lg__sel.cap = cap;
    }
    memcpy(lg__sel.copy + lg__sel.len, s, n);
    lg__sel.len += n;
    lg__sel.copy[lg__sel.len] = 0;
}
/* the byte offset whose left edge is nearest to x pixels into the text */
static int lg__sel_offset(const char *s, float x) {
    int i = 0, n = (int)strlen(s), next;
    float before = 0, after;
    while (i < n) {
        for (next = i + 1; next < n && ((unsigned char)s[next] & 0xC0) == 0x80; next++) {}
        after = lg__text_w(s, s + next);
        if (x < (before + after) / 2) break;
        before = after;
        i = next;
    }
    return i;
}
static int lg__sel_word(unsigned char ch) { return ch >= 0x80 || ch == '_' || (ch >= '0' && ch <= '9') || ((ch | 32) >= 'a' && (ch | 32) <= 'z'); }
LGDEF void lg_select_begin(const char *id) {
    if (strncmp(lg__sel.region, id, sizeof lg__sel.region - 1)) {
        memset(lg__sel.region, 0, sizeof lg__sel.region);
        strncpy(lg__sel.region, id, sizeof lg__sel.region - 1);
        lg__sel.has = lg__sel.dragging = 0;
    }
    lg__sel.active = 1;
    lg__sel.line = 0;
    lg__sel.len = 0;
    lg__sel.pressed = 0;
    lg__sel.aim_set = 0;
}
LGDEF void lg_select_text(float x, float y, const char *text, unsigned int rgba, int join) {
    float h, w, mx, my;
    int n, line, a = 0, b = 0;
    if (!lg__sel.active) { lg_draw_text(x, y, text, rgba); return; }
    line = lg__sel.line++;
    n = (int)strlen(text);
    h = lg_line_height();
    w = lg_text_width(text);
    lg_mouse(&mx, &my);
    if (my >= y || !lg__sel.aim_set) {      /* the last line starting above the pointer */
        lg__sel.aim.line = line;
        lg__sel.aim.at = my < y ? 0 : lg__sel_offset(text, mx - x);
        lg__sel.aim_set = 1;
    }
    if (lg__hover(lg__r(x - 4, y - 2, w + 24, h + 4)) && !lg__c.disabled) {
        lg_set_mouse_cursor(LG_CURSOR_TEXT);
        if (lg_mouse_pressed(0)) {
            int twice = lg__sel.click_line == line && lg_time() - lg__sel.click_time < 0.4;
            lg__sel.click_line = line;
            lg__sel.click_time = lg_time();
            lg__sel.from.line = lg__sel.to.line = line;
            lg__sel.from.at = lg__sel.to.at = lg__sel_offset(text, mx - x);
            lg__sel.pressed = lg__sel.has = 1;
            lg__sel.dragging = !twice;
            if (twice) {
                while (lg__sel.from.at > 0 && lg__sel_word((unsigned char)text[lg__sel.from.at - 1])) lg__sel.from.at--;
                while (lg__sel.to.at < n && lg__sel_word((unsigned char)text[lg__sel.to.at])) lg__sel.to.at++;
            }
        }
        if (lg_mouse_pressed(1)) { lg__sel.want_menu = 1; lg__sel.pressed = 1; }
    }
    if (lg__sel.has) {
        lg__sel_pos lo = lg__sel.from, hi = lg__sel.to;
        if (lg__sel_before(hi, lo)) { lo = lg__sel.to; hi = lg__sel.from; }
        if (line >= lo.line && line <= hi.line) {
            a = line == lo.line ? (lo.at < n ? lo.at : n) : 0;
            b = line == hi.line ? (hi.at < n ? hi.at : n) : n;
            if (b > a) {
                float left = lg__text_w(text, text + a), right = lg__text_w(text, text + b);
                lg_draw_rect(x + left, y, right - left, h, lg_get_style()->colors[LG_COL_TEXT_SELECT]);
            }
            if (b > a || (line > lo.line && line < hi.line)) {
                if (lg__sel.len && join != 2) lg__sel_append(join > 0 ? " " : join < 0 ? "\n\n" : "\n", join < 0 ? 2 : 1);
                lg__sel_append(text + a, (size_t)(b > a ? b - a : 0));
            }
        }
    }
    lg_draw_text(x, y, text, rgba);
}
LGDEF int lg_select_end(void) {
    int some;
    if (!lg__sel.active) return 0;
    lg__sel.active = 0;
    lg__sel.last_count = lg__sel.line;
    if (lg__sel.dragging) {
        if (lg_mouse_down(0)) {
            if (lg__sel.aim_set) lg__sel.to = lg__sel.aim;
            lg_request_frame();
        } else lg__sel.dragging = 0;
    }
    /* a click on nothing, in this window, lets go of the selection */
    if (lg_mouse_pressed(0) && !lg__sel.pressed && lg__c.win == lg__c.hover_win) lg__sel.has = 0;
    some = lg__sel.has && lg__sel.len > 0;
    if (some && lg_key_down(LG_KEY_CTRL) && lg_key_pressed(LG_KEY_C)) lg_copy_text(lg__sel.copy);
    lg_push_id_str("##lgselect");
    if (lg__sel.want_menu) { lg_open_popup("##menu"); lg__sel.want_menu = 0; }
    if (lg_begin_popup("##menu")) {
        if (some && lg_selectable(lg__sel_copy_label, 0)) lg_copy_text(lg__sel.copy);
        if (lg_selectable(lg__sel_all_label, 0)) {
            lg__sel.from.line = lg__sel.from.at = 0;
            lg__sel.to.line = lg__sel.last_count - 1;
            lg__sel.to.at = 1 << 28;
            lg__sel.has = 1;
        }
        lg_end_popup();
    }
    lg_pop_id();
    return some;
}
LGDEF const char *lg_select_get(void) { return lg__sel.has && lg__sel.len ? lg__sel.copy : ""; }
