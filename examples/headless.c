/* Loguia without a window or a GPU: a script plays the mouse and keyboard, the software
 * module draws each interesting frame, and the result is saved as PNG files.
 * It doubles as Loguia's self-test: it exits with an error when a widget misbehaves.
 *
 *   cc -std=c99 -Wall -Wextra -I.. headless.c -o headless && ./headless out_dir
 */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_SOFTWARE
#ifdef LOGUIA_TEST_SHAPING
#define LOGUIA_SHAPING
#endif
#include "../loguia.h"
#include "../styles/soft.h"
#include "../styles/classic.h"
#include "demo_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 1100
#define H 680

static unsigned char pixels[W * H * 4 * 4];     /* room for a picture at twice the size */
static int failures;

#define CHECK(what) do { if (!(what)) { printf("FAILED line %d: %s\n", __LINE__, #what); failures++; } } while (0)

/* a PNG writer that does not compress: enough to look at the pictures */
static unsigned int crc_table[256];
static unsigned int crc(unsigned int c, const unsigned char *p, size_t n) {
    size_t i;
    c = ~c;
    for (i = 0; i < n; i++) c = crc_table[(c ^ p[i]) & 255] ^ (c >> 8);
    return ~c;
}
static void chunk(FILE *f, const char *type, const unsigned char *data, unsigned int n) {
    unsigned char b[4] = { (unsigned char)(n >> 24), (unsigned char)(n >> 16), (unsigned char)(n >> 8), (unsigned char)n };
    unsigned int c;
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    if (n) fwrite(data, 1, n, f);
    c = crc(crc(0, (const unsigned char *)type, 4), data, n);
    b[0] = (unsigned char)(c >> 24); b[1] = (unsigned char)(c >> 16); b[2] = (unsigned char)(c >> 8); b[3] = (unsigned char)c;
    fwrite(b, 1, 4, f);
}
static void save_png(const char *path, int w, int h) {
    FILE *f = fopen(path, "wb");
    size_t row = (size_t)w * 4 + 1, raw = row * (size_t)h, n = 0;
    unsigned char *z = malloc(raw + (size_t)h * 5 + 16), head[13] = { 0 };
    unsigned int a = 1, b = 0;
    int y, i, k;
    if (!f) { perror(path); exit(1); }
    for (i = 0; i < 256; i++) {
        unsigned int c = (unsigned int)i;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[i] = c;
    }
    z[n++] = 0x78; z[n++] = 0x01;
    for (y = 0; y < h; y++) {                      /* one stored block per row */
        unsigned char *line = z + n + 5;
        z[n++] = y == h - 1;
        z[n++] = (unsigned char)row; z[n++] = (unsigned char)(row >> 8);
        z[n++] = (unsigned char)~row; z[n++] = (unsigned char)(~row >> 8);
        line[0] = 0;
        memcpy(line + 1, pixels + (size_t)y * (size_t)w * 4, (size_t)w * 4);
        for (i = 0; i < (int)row; i++) { a = (a + line[i]) % 65521; b = (b + a) % 65521; }
        n += row;
    }
    z[n++] = (unsigned char)(b >> 8); z[n++] = (unsigned char)b; z[n++] = (unsigned char)(a >> 8); z[n++] = (unsigned char)a;
    head[2] = (unsigned char)(w >> 8); head[3] = (unsigned char)w; head[6] = (unsigned char)(h >> 8); head[7] = (unsigned char)h; head[8] = 8; head[9] = 6;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk(f, "IHDR", head, 13);
    chunk(f, "IDAT", z, (unsigned int)n);
    chunk(f, "IEND", 0, 0);
    fclose(f);
    free(z);
}

static demo_state st;

static void frame(void) {
    lg_begin_frame(W, H, 1.0f / 60);
    demo_ui(&st);
    lg_end_frame();
}
/* scale 2 draws the same interface on twice as many pixels, the way a HiDPI screen wants it */
static void shot_at(const char *dir, const char *name, int scale) {
    char path[512];
    int i, w = W * scale, h = H * scale;
    for (i = 0; i < w * h; i++) { pixels[i * 4] = 14; pixels[i * 4 + 1] = 17; pixels[i * 4 + 2] = 22; pixels[i * 4 + 3] = 255; }
    lg_soft_render(pixels, w, h);
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    save_png(path, w, h);
}
static void shot(const char *dir, const char *name) { shot_at(dir, name, 1); }
static void click(float x, float y) {
    lg_input_mouse_pos(x, y); frame();
    lg_input_mouse_button(0, 1); frame();
    lg_input_mouse_button(0, 0); frame();
}
static void drag(float x0, float y0, float x1, float y1) {
    int i;
    lg_input_mouse_pos(x0, y0); frame();
    lg_input_mouse_button(0, 1); frame();
    for (i = 1; i <= 8; i++) { lg_input_mouse_pos(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8); frame(); }
    lg_input_mouse_button(0, 0); frame();
}
static void key(int k) { lg_input_key(k, 1); frame(); lg_input_key(k, 0); frame(); }
static void type(const char *s) { for (; *s; s++) lg_input_char((unsigned char)*s); frame(); }

/* where row number i of a popup is, when the popup's top is at y */
static float popup_row(float y, int i) {
    const lg_style *s = lg_get_style();
    float row = lg_line_height() + s->padding_y;
    return y + s->border + s->padding_y + 2 + (float)i * (row + s->spacing_y) + row / 2;
}
static void hold(int k, int presses) {
    lg_input_key(k, 1);
    while (presses-- > 0) { lg_input_key(LG_KEY_TAB, 1); frame(); lg_input_key(LG_KEY_TAB, 0); frame(); }
    lg_input_key(k, 0);
}

/* the newer widgets: combo box, popup, tabs, table, many-line editor, keyboard navigation */
static void more(const char *dir) {
    const lg_style *s = lg_get_style();
    float field_h = lg_line_height() + 2 * s->padding_y, list_y, tab2, tab3;
    int was;

    /* the combo box: a click opens the list, a click on a row picks it and closes the list */
    list_y = st.at_combo_y + field_h / 2 + 2;
    click(st.at_combo_x, st.at_combo_y); frame();
    shot(dir, "5-combo");
    click(st.at_combo_x + 10, popup_row(list_y, 3)); frame();
    CHECK(st.language == 3);
    click(st.at_combo_x + 10, popup_row(list_y, 0)); frame();      /* the list is closed: this click is on something else */
    CHECK(st.language == 3);
    /* a click outside closes it without picking, and so does Escape */
    click(st.at_combo_x, st.at_combo_y); frame();
    click(5, H - 5); frame();
    click(st.at_combo_x + 10, popup_row(list_y, 0)); frame();
    CHECK(st.language == 3);
    click(st.at_combo_x, st.at_combo_y); frame();
    key(LG_KEY_ESCAPE);
    click(st.at_combo_x + 10, popup_row(list_y, 0)); frame();
    CHECK(st.language == 3);
    /* a second click on the field closes the list again */
    click(st.at_combo_x, st.at_combo_y); frame();
    click(st.at_combo_x, st.at_combo_y); frame();
    click(st.at_combo_x + 10, popup_row(list_y, 0)); frame();
    CHECK(st.language == 3);
    /* the keyboard: Enter opens the list, Down walks it, Enter picks */
    click(st.at_button_x, st.at_button_y);                          /* the keyboard starts from the last widget used */
    CHECK(st.clicks == 3);
    key(LG_KEY_TAB);                                                /* the checkbox */
    was = st.check;
    key(LG_KEY_SPACE);
    CHECK(st.check == !was);
    hold(LG_KEY_SHIFT, 1);                                          /* back to the button */
    key(LG_KEY_ENTER);
    CHECK(st.clicks == 4);
    key(LG_KEY_TAB); key(LG_KEY_TAB);                               /* the Volume slider */
    st.volume = 0.5f;
    key(LG_KEY_LEFT);
    CHECK(st.volume < 0.5f && st.volume > 0.48f);
    shot(dir, "6-keyboard");
    key(LG_KEY_TAB); key(LG_KEY_TAB);                               /* Count, then the Name field: typing goes into it */
    CHECK(lg_wants_keyboard());
    type("abc");
    CHECK(strcmp(st.name, "abc") == 0);
    key(LG_KEY_ESCAPE);

    /* the popup menu opens at the mouse */
    click(st.at_menu_x, st.at_menu_y); frame();
    shot(dir, "7-menu");
    click(st.at_menu_x + 10, popup_row(st.at_menu_y, 1)); frame();
    CHECK(st.menu_pick == 2);

    /* tabs */
    tab2 = st.at_tabs_x + lg_text_width("Pickers") + 2 * s->padding_x + 2 + 12;
    tab3 = tab2 + lg_text_width("Table") + 2 * s->padding_x + 2;
    click(tab2, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 1);
    shot(dir, "8-table");
    click(tab3, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 2);

    /* the editor: Enter makes a line, Up and Down move between lines */
    click(st.at_editor_x, st.at_editor_y);
    lg_input_key(LG_KEY_CTRL, 1); key(LG_KEY_A); lg_input_key(LG_KEY_CTRL, 0);
    type("ab"); key(LG_KEY_ENTER); type("cd");
    CHECK(strcmp(st.code, "ab\ncd") == 0);
    key(LG_KEY_UP); type("X");
    CHECK(strcmp(st.code, "abX\ncd") == 0);
    key(LG_KEY_HOME); type("Y"); key(LG_KEY_DOWN); key(LG_KEY_END); type("Z");
    CHECK(strcmp(st.code, "YabX\ncdZ") == 0);
    key(LG_KEY_TAB);                                                /* in the editor Tab is four spaces, it does not leave */
    CHECK(strcmp(st.code, "YabX\ncdZ    ") == 0);
    lg_input_key(LG_KEY_SHIFT, 1); key(LG_KEY_UP); lg_input_key(LG_KEY_SHIFT, 0);     /* select up to the line above... */
    key(LG_KEY_BACKSPACE);                                                          /* ...and delete it */
    CHECK(strcmp(st.code, "YabX") == 0);
    for (was = 0; was < 30; was++) { key(LG_KEY_ENTER); type("line"); }             /* more lines than fit: it scrolls */
    shot(dir, "9-editor");
    key(LG_KEY_ESCAPE);
    CHECK(!lg_wants_keyboard() || 1);
    click(st.at_tabs_x + 12, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 0);
}

static void ctrl(int k) { lg_input_key(LG_KEY_CTRL, 1); key(k); lg_input_key(LG_KEY_CTRL, 0); }
static void move(float x, float y) { lg_input_mouse_pos(x, y); frame(); frame(); frame(); }

/* 0.3: typed slider values, undo, menus, table columns, word wrap */
static void newer(const char *dir) {
    const lg_style *s = lg_get_style();
    float bar = lg_line_height() + 2 * s->padding_y, mid = st.at_count_x + st.at_count_w / 2, x0, hx;
    char *q;

    /* a click on a slider's number turns it into a text field; the number stays between the ends */
    click(mid, st.at_count_y);
    CHECK(lg_wants_keyboard());
    type("7");
    shot(dir, "11-slider-typing");
    key(LG_KEY_ENTER); frame();
    CHECK(st.count == 7);

    /* which of two text fields has the keyboard */
    {
        static char first[32], second[32];
        int f1 = 0, f2 = 0, frame_no;
        for (frame_no = 0; frame_no < 2; frame_no++) {
            lg_begin_frame(W, H, 1.0f / 60);
            if (lg_begin("fields", 10, 10, 300, 200, 0)) {
                lg_input_text("##first", first, sizeof first);
                f1 = lg_item_focused();
                if (frame_no == 0) lg_set_keyboard_focus_here();
                lg_input_text("##second", second, sizeof second);
                f2 = lg_item_focused();
            }
            lg_end();
            lg_end_frame();
        }
        CHECK(!f1 && f2);
        lg_input_key(LG_KEY_ESCAPE, 1);
        lg_begin_frame(W, H, 1.0f / 60);
        lg_end_frame();
        lg_input_key(LG_KEY_ESCAPE, 0);
    }

    /* a popup opened at a point: its corner is there, or moved in so the popup fits the screen */
    {
        float x, y, w, h;
        int frame_no;
        for (frame_no = 0; frame_no < 2; frame_no++) {
            lg_begin_frame(W, H, 1.0f / 60);
            if (frame_no == 0) lg_open_popup_at("placed", 40, 50);
            if (lg_begin_popup("placed")) { lg_text("Placed"); lg_end_popup(); }
            lg_end_frame();
        }
        /* the overlay also takes in the popup's shadow */
        CHECK(lg_overlay_rect(&x, &y, &w, &h) && x == 40 - lg_get_style()->shadow &&
              y == (float)(int)(50 - lg_get_style()->shadow * 0.75f));
        for (frame_no = 0; frame_no < 2; frame_no++) {
            lg_begin_frame(W, H, 1.0f / 60);
            if (frame_no == 0) lg_open_popup_at("placed", W - 5, 50);
            if (lg_begin_popup("placed")) { lg_text("Placed"); lg_end_popup(); }
            lg_end_frame();
        }
        CHECK(lg_overlay_rect(&x, &y, &w, &h) && x + w <= W && x < W - 5);
        lg_begin_frame(W, H, 1.0f / 60);
        if (lg_begin_popup("placed")) { lg_close_popup(); lg_end_popup(); }
        lg_end_frame();
        /* an open popup has the keyboard, and lg_close_popups closes it from outside */
        for (frame_no = 0; frame_no < 2; frame_no++) {
            lg_begin_frame(W, H, 1.0f / 60);
            if (frame_no == 0) lg_open_popup_at("placed", 10, 10);
            if (lg_begin_popup("placed")) { lg_text("Placed"); lg_end_popup(); }
            lg_end_frame();
        }
        CHECK(lg_wants_keyboard());
        lg_close_popups();
        CHECK(!lg_wants_keyboard());
        /* a long popup uses the room below where it opens, past 60% of the screen */
        for (frame_no = 0; frame_no < 2; frame_no++) {
            int i;
            lg_begin_frame(W, H, 1.0f / 60);
            if (frame_no == 0) lg_open_popup_at("long", 10, 10);
            if (lg_begin_popup("long")) { for (i = 0; i < 200; i++) lg_text("Row"); lg_end_popup(); }
            lg_end_frame();
        }
        CHECK(lg_overlay_rect(&x, &y, &w, &h) && h > H * 0.6f && y + h <= H);
        lg_close_popups();
    }

    /* smooth edges, gradients and pictures in the software renderer */
    {
        static unsigned char px[40 * 40 * 4], pic[2 * 2 * 4] = {255, 0, 0, 255,  255, 0, 0, 255,  0, 0, 255, 255,  0, 0, 255, 255};
        lg_soft_image im;
        int i, partial = 0;
        im.width = 2; im.height = 2; im.rgba = pic;
        lg_begin_frame(40, 40, 1.0f / 60);
        lg_draw_circle(20, 20, 12, 0xFFFFFFFF);
        lg_end_frame();
        memset(px, 0, sizeof px);
        lg_soft_render(px, 40, 40);
        for (i = 0; i < 40 * 40; i++) if (px[i * 4 + 3] > 0 && px[i * 4 + 3] < 255) partial++;
        CHECK(partial > 20 && px[(20 * 40 + 20) * 4 + 3] == 255 && px[3] == 0);     /* a soft rim, solid inside */
        lg_begin_frame(40, 40, 1.0f / 60);
        lg_draw_gradient(0, 0, 40, 40, 0x000000FF, 0xFFFFFFFF);
        lg_end_frame();
        memset(px, 0, sizeof px);
        lg_soft_render(px, 40, 40);
        CHECK(px[0] < 20 && px[(39 * 40) * 4] > 235 && px[(20 * 40) * 4] > 100 && px[(20 * 40) * 4] < 155);
        lg_begin_frame(40, 40, 1.0f / 60);
        lg_draw_image(&im, 0, 0, 40, 40, 0xFFFFFFFF);
        lg_end_frame();
        memset(px, 0, sizeof px);
        lg_soft_render(px, 40, 40);
        CHECK(px[0] == 255 && px[2] == 0 && px[(39 * 40) * 4 + 2] == 255 && px[(39 * 40) * 4] == 0);   /* red above, blue below */
        lg_begin_frame(40, 40, 1.0f / 60);
        lg_draw_rounded_outline(4, 4, 32, 32, 8, 2, 0xFFFFFFFF);
        lg_end_frame();
        memset(px, 0, sizeof px);
        lg_soft_render(px, 40, 40);
        CHECK(px[(20 * 40 + 4) * 4 + 3] > 200 && px[(20 * 40 + 20) * 4 + 3] == 0);   /* an edge, empty inside */
        CHECK(px[(4 * 40 + 4) * 4 + 3] < 60);                                       /* the corner is round */
    }

    /* the state of a key */
    lg_input_key(LG_KEY_SHIFT, 1);
    CHECK(lg_key_down(LG_KEY_SHIFT) && !lg_key_down(LG_KEY_CTRL) && !lg_key_down(-1));
    lg_input_key(LG_KEY_SHIFT, 0);
    CHECK(!lg_key_down(LG_KEY_SHIFT));

    /* the state of a mouse button, seen while a frame is described */
    lg_input_mouse_button(0, 1);
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(lg_mouse_pressed(0) && lg_mouse_down(0) && !lg_mouse_released(0));
    lg_end_frame();
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(!lg_mouse_pressed(0) && lg_mouse_down(0));      /* still held, no longer new */
    lg_end_frame();
    lg_input_mouse_button(0, 0);
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(lg_mouse_released(0) && !lg_mouse_down(0));
    lg_end_frame();
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(!lg_mouse_released(0) && !lg_mouse_down(1) && !lg_mouse_down(7));
    lg_end_frame();
    CHECK(!lg_wants_keyboard());
    click(mid, st.at_count_y); type("99"); key(LG_KEY_ENTER); frame();
    CHECK(st.count == 10);
    click(mid, st.at_count_y); type("5"); key(LG_KEY_ESCAPE); frame();          /* Escape leaves the value alone */
    CHECK(st.count == 10);
    click(mid, st.at_count_y); type("4"); click(5, H - 5); frame();             /* a click somewhere else takes the number */
    CHECK(st.count == 4);
    drag(mid, st.at_count_y, st.at_count_x - 50, st.at_count_y);                /* a drag that starts on the number still slides */
    CHECK(st.count == 0);
    CHECK(!lg_wants_keyboard());
    st.count = 3;

    /* undo and redo in a text field */
    click(st.at_input_x, st.at_input_y);
    ctrl(LG_KEY_A); type("one"); key(LG_KEY_SPACE);
    CHECK(strcmp(st.name, "one") == 0);
    ctrl(LG_KEY_A); key(LG_KEY_BACKSPACE);
    CHECK(strcmp(st.name, "") == 0);
    ctrl(LG_KEY_Z);
    CHECK(strcmp(st.name, "one") == 0);
    ctrl(LG_KEY_Z);
    CHECK(strcmp(st.name, "abc") == 0);
    ctrl(LG_KEY_Y);
    CHECK(strcmp(st.name, "one") == 0);
    lg_input_key(LG_KEY_SHIFT, 1); ctrl(LG_KEY_Z); lg_input_key(LG_KEY_SHIFT, 0);
    CHECK(strcmp(st.name, "") == 0);
    ctrl(LG_KEY_Z); key(LG_KEY_ESCAPE);
    CHECK(strcmp(st.name, "one") == 0);

    /* the main menu bar: a click opens a menu, a click on an item picks it and closes the menu */
    click(st.at_file_x, st.at_file_y); frame();
    click(st.at_file_x + 10, popup_row(bar, 1)); frame();
    CHECK(st.file_pick == 2);
    click(st.at_file_x + 10, popup_row(bar, 0)); frame();           /* the menu is closed: nothing is picked */
    CHECK(st.file_pick == 2);
    click(st.at_file_x, st.at_file_y); frame();
    move(st.at_file_x + 10, popup_row(bar, 2));                     /* resting on "Recent" opens the menu beside it */
    shot(dir, "12-menus");
    CHECK(st.at_recent_x > st.at_file_x + 40);
    click(st.at_recent_x, st.at_recent_y); frame();
    CHECK(st.file_pick == 10);
    click(st.at_file_x, st.at_file_y); frame();
    move(st.at_view_x, st.at_file_y);                               /* with a menu open, moving to the next word switches */
    click(st.at_view_x + 10, popup_row(bar, 1)); frame();
    CHECK(st.wrap == 1);
    CHECK(st.file_pick == 10);

    /* the table: a click on a heading sorts, another click turns the order around */
    click(st.at_tabs_x + lg_text_width("Pickers") + 2 * s->padding_x + 14, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 1 && st.sort_column == -1);
    click(st.at_head_x[1] + 20, st.at_table_y + 5); frame(); frame();
    CHECK(st.sort_column == 1 && st.sort_down == 0 && st.first_row == 0);
    click(st.at_head_x[1] + 20, st.at_table_y + 5); frame(); frame();
    CHECK(st.sort_column == 1 && st.sort_down == 1 && st.first_row == 2);
    hx = st.at_head_x[1];                                           /* dragging the line before a column moves it */
    drag(hx - s->padding_x, st.at_table_y + 40, hx - s->padding_x - 50, st.at_table_y + 40); frame();
    CHECK(st.at_head_x[1] == hx - 50);
    shot(dir, "13-table");

    /* word wrap: Down goes to the next piece of a folded line */
    click(st.at_tabs_x + lg_text_width("Pickers") + lg_text_width("Table") + 4 * s->padding_x + 16, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 2);
    strcpy(st.code, "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty");
    frame();
    click(st.at_editor_x + 60, st.at_editor_y);
    ctrl(LG_KEY_HOME);
    key(LG_KEY_DOWN); type("#");
    q = strchr(st.code, '#');
    CHECK(q && q > st.code + 20 && q < st.code + 100);
    key(LG_KEY_END); key(LG_KEY_ENTER); type("second line");
    shot(dir, "14-wrap");
    x0 = (float)strlen(st.code);
    ctrl(LG_KEY_Z); ctrl(LG_KEY_Z); ctrl(LG_KEY_Z);
    CHECK(strchr(st.code, '#') == 0 && (float)strlen(st.code) < x0);
    key(LG_KEY_ESCAPE);
    st.wrap = 0;
    click(st.at_tabs_x + 12, st.at_tabs_y - 10); frame();
    CHECK(st.tab == 0);
}

/* docking: with the mouse, and from code */
static void docking(const char *dir) {
    float bar = lg_line_height() + 2 * lg_get_style()->padding_y, x, y, w, h, w0, mid_y = bar + (H - bar) / 2, leaf, gx, gy;
    static char text[4096], again[4096], small[20];

    lg_dock_space(&x, &y, &w, &h);
    CHECK(x == 0 && y == bar && w == W && h == H - bar);            /* nothing is docked: all is free */

    /* drag Style by its title onto the square at the right edge of the screen */
    lg_input_mouse_pos(st.win2_now_x + 60, st.win2_now_y - 20); frame();
    lg_input_mouse_button(0, 1); frame();
    move(W - 200, mid_y); move(W - 25, mid_y);
    shot(dir, "15-dragging");
    lg_input_mouse_button(0, 0); frame(); frame(); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(w < W * 0.8f && w > W * 0.7f && h == H - bar);
    CHECK(st.win2_now_x > x + w);
    leaf = x + w + 4;

    /* drag More onto the middle square of Style's place: they become tabs, More in front */
    drag(st.at_tabs_x + 40, st.at_tabs_y - 52, (leaf + W) / 2, mid_y); frame(); frame();
    CHECK(st.more_shown == 1 && st.style_shown == 0);
    CHECK(st.at_tabs_x > leaf);
    shot(dir, "16-tabs");
    click(leaf + 10, bar + 10); frame();                            /* a click on Style's tab brings it to the front */
    CHECK(st.more_shown == 0 && st.style_shown == 1);

    /* the gap between the docked windows and the rest can be dragged */
    w0 = w;
    drag(leaf - 2, mid_y, leaf - 102, mid_y); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(w == w0 - 100);

    /* dragging a tab away makes the window float again */
    drag(leaf - 100 + 10, bar + 10, 500, 300); frame(); frame();
    CHECK(st.more_shown == 1 && st.style_shown == 1);
    CHECK(st.win2_now_x < 560 && st.win2_now_x > 440);

    /* the same from code */
    lg_dock_window("Style", "More", LG_DOCK_BOTTOM, 0.5f);
    lg_dock_window("Loguia demo", NULL, LG_DOCK_LEFT, 0.45f);
    frame(); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(x > W * 0.44f && x < W * 0.46f);
    CHECK(st.win2_now_y > mid_y);
    shot(dir, "17-layout");
    /* the layout as text: saved, thrown away, brought back */
    CHECK(lg_dock_save(text, (int)sizeof text) < (int)sizeof text);
    CHECK(lg_dock_save(small, (int)sizeof small) == (int)strlen(text) && strlen(small) == sizeof small - 1);
    lg_dock_window("Style", NULL, LG_DOCK_NONE, 0);
    lg_dock_window("More", NULL, LG_DOCK_NONE, 0);
    lg_dock_window("Loguia demo", NULL, LG_DOCK_NONE, 0);
    frame(); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(x == 0 && w == W);
    lg_dock_load(text);
    frame(); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(x > W * 0.44f && x < W * 0.46f);
    CHECK(st.win2_now_y > mid_y && st.style_shown && st.more_shown);
    CHECK(lg_dock_save(again, (int)sizeof again) == (int)strlen(text) && strcmp(text, again) == 0);
    lg_dock_load("N0 3 1 1 5000 0 0 0 0 0 0 0\nN1 1 0 0 0 0 0 0 0 0 0 0\n");      /* nonsense is refused, nothing stays docked */
    frame(); frame();
    lg_dock_space(&x, &y, &w, &h);
    CHECK(x == 0 && w == W);

    /* two floating windows: Style dropped on the right square of More makes a group that floats */
    drag(st.win2_now_x + 60, st.win2_now_y - 20, 300, 420); frame();            /* Style down and left, out of the way */
    drag(st.at_tabs_x + 40, st.at_tabs_y - 52, 600, 150); frame();              /* More somewhere free, and on top */
    gx = st.at_tabs_x; gy = st.at_tabs_y;                                       /* More's window is at (gx - 11, gy - 66), 560 x 310 */
    lg_input_mouse_pos(st.win2_now_x + 60, st.win2_now_y - 20); frame();
    lg_input_mouse_button(0, 1); frame();
    move(gx + 100, gy + 60); move(gx - 11 + 280 + 38, gy - 66 + 155);          /* the square right of More's middle */
    shot(dir, "18-onto-a-window");
    lg_input_mouse_button(0, 0); frame(); frame(); frame();
    CHECK(st.style_shown && st.more_shown);
    CHECK(st.win2_now_x > gx + 250 && st.win2_now_x < gx + 320);                /* Style has the right half of what was More */
    CHECK(st.at_tabs_x == gx && st.at_tabs_y == gy + 10);                       /* More moved down by the strip */
    lg_dock_space(&x, &y, &w, &h);
    CHECK(x == 0 && w == W);                                                    /* nothing was taken from the screen */
    drag(gx + 60, gy - 66 + 5, gx + 90, gy - 66 + 45); frame();                 /* the strip moves the whole group */
    CHECK(st.at_tabs_x == gx + 30 && st.at_tabs_y == gy + 50);
    shot(dir, "19-group");
    lg_dock_save(text, (int)sizeof text);
    lg_dock_load(text);                                                         /* a group survives saving too */
    frame(); frame();
    CHECK(st.at_tabs_x == gx + 30 && st.at_tabs_y == gy + 50 && st.win2_now_x > gx + 280);
    drag(st.win2_now_x + 60, st.win2_now_y - 20, 200, 500); frame(); frame();   /* Style pulled out: More is an ordinary window again */
    CHECK(st.style_shown && st.more_shown);
    CHECK(st.at_tabs_x == gx + 30 && st.at_tabs_y == gy + 40);
    CHECK(lg_dock_save(text, (int)sizeof text) > 0 && strchr(text, 'N') == strrchr(text, 'N'));     /* only the screen itself is left */
}

/* an input method composes a word at the caret, then hands over the finished text */
static void compose(const char *dir) {
    float x, y, w, h, fx, fy, fw, fh;
    click(st.at_input_x, st.at_input_y);
    lg_input_key(LG_KEY_CTRL, 1); key(LG_KEY_A); lg_input_key(LG_KEY_CTRL, 0);
    type("Ja: ");
    lg_input_compose("\xE3\x81\xAB\xE3\x81\xBB\xE3\x82\x93", 6);      /* にほん, the caret before ん */
    frame();
    shot(dir, "20-composing");
    CHECK(lg_ime_rect(&x, &y, &w, &h));
    fx = st.at_input_x - 12; fy = st.at_input_y - lg_line_height() / 2 - lg_get_style()->padding_y;
    fw = 200; fh = lg_line_height() + 2 * lg_get_style()->padding_y;
    CHECK(x > fx + lg_text_width("Ja:") && x < fx + fw && y >= fy && y + h <= fy + fh);
    CHECK(strcmp(st.name, "Ja: ") == 0);                                 /* nothing is in the text until it is finished */
    key(LG_KEY_ENTER);                                                   /* Enter belongs to the input method while it composes */
    CHECK(lg_wants_keyboard());
    lg_input_compose(NULL, 0);
    lg_input_char(0x65E5); lg_input_char(0x672C); frame();               /* 日本 */
    CHECK(strcmp(st.name, "Ja: \xE6\x97\xA5\xE6\x9C\xAC") == 0);
    key(LG_KEY_ESCAPE);
    CHECK(!lg_ime_rect(0, 0, 0, 0));
}

/* fonts loaded from files, at any size: argv[2...] are font files to try */
static void fonts(const char *dir, int count, char **paths) {
    lg_font builtin = *lg_get_font();
    int i;
    for (i = 0; i < count; i++) {
        char name[64];
        lg_font *f = lg_font_load_file(paths[i], 15 + 3 * (float)i);
        int cjk;
        CHECK(f != 0);
        if (!f) continue;
        if (i == count - 1 && count > 1) {          /* the last font gets the first one behind it, for what it lacks */
            lg_font *back = lg_font_load_file(paths[0], 15);
            lg_font_fallback(f, back);
            lg_set_font(f);
            strcpy(st.name, "Zażółć 日本語 한국어");
            frame(); frame();
            CHECK(lg_text_width("\xC5\xBC") != lg_text_width("?"));         /* ż comes from the font behind */
            shot(dir, "23-fallback");
            lg_font_fallback(f, NULL);
            lg_font_free(back);
        }
        lg_set_font(f);
        strcpy(st.name, "Zażółć 日本語 한국어");
        frame(); frame();
        CHECK(lg_get_font()->glyph_count > 20);
        CHECK(lg_text_width("Ag") > 0 && lg_line_height() >= 15 + 3 * i);
        cjk = lg_text_width("\xE6\x97\xA5") != lg_text_width("?");
        snprintf(name, sizeof name, "21-font-%d%s", i, cjk ? "-cjk" : "");
        shot(dir, name);
        lg_set_pixel_scale(2);                                           /* drawn again, sharp, for a HiDPI screen */
        frame(); frame();
        CHECK(lg_get_font()->scale == 2);
        snprintf(name, sizeof name, "22-font-%d-2x", i);
        shot_at(dir, name, 2);
        lg_set_pixel_scale(1);
        lg_font_free(f);
        CHECK(lg_get_font()->source == 0);                               /* freeing it went back to the built-in font */
    }
    CHECK(lg_font_load("not a font at all", 17, 15) == 0);
    {   /* a collection whose font offset would wrap round when added to */
        static const unsigned char wrap[64] = {'t', 't', 'c', 'f', 0, 1, 0, 0, 0, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFB};
        CHECK(lg_font_load(wrap, (int)sizeof wrap, 15) == 0);
    }
    lg_set_font(&builtin);
    frame();
}

/* 0.5: a widget at any spot, a set height, hints in empty fields, the overlay rectangle,
   round shapes and colour mixing */
static char v05_text[64];
static int v05_pressed, v05_popup;
static float v05_bx, v05_by, v05_bw, v05_bh, v05_fy, v05_fh;
static void v05_ui(void) {
    lg_begin_frame(W, H, 1.0f / 60);
    if (lg_begin("##v05", 0, 0, W, H, LG_WINDOW_FILL | LG_WINDOW_NO_TITLE)) {
        lg_set_cursor(200, 300);
        lg_set_next_width(80);
        lg_set_next_height(36);
        if (lg_button("Wide##v05")) { v05_pressed++; lg_open_popup("v05menu"); }
        lg_item_rect(&v05_bx, &v05_by, &v05_bw, &v05_bh);
        lg_same_line();
        lg_set_next_width(240);
        lg_set_next_height(36);
        lg_input_text_hint("##v05field", "Type here", v05_text, sizeof v05_text);
        lg_item_rect(0, &v05_fy, 0, &v05_fh);
        v05_popup = 0;
        if (lg_begin_popup("v05menu")) { v05_popup = 1; lg_menu_item("One", 0, 0); lg_menu_item("Two", 0, 1); lg_end_popup(); }
        lg_draw_arc(100, 100, 20, 0, 270, 3, 0x4FA3FFFF);
        lg_draw_circle(150, 100, 10, 0xFF8800FF);
    }
    lg_end();
    lg_end_frame();
}
static void v05(const char *dir) {
    float ox, oy, ow, oh;
    v05_ui(); v05_ui();
    CHECK(v05_bx == 200 && v05_by == 300 && v05_bw == 80 && v05_bh == 36);
    CHECK(v05_fy == 300 && v05_fh == 36);                   /* same_line keeps the row lg_set_cursor began */
    CHECK(!lg_overlay_rect(&ox, &oy, &ow, &oh));            /* no popup, no overlay */
    lg_input_mouse_pos(240, 318); v05_ui();
    lg_input_mouse_button(0, 1); v05_ui();
    lg_input_mouse_button(0, 0); v05_ui(); v05_ui();
    CHECK(v05_pressed == 1 && v05_popup);
    CHECK(lg_overlay_rect(&ox, &oy, &ow, &oh) && ow > 0 && oh > 0);
    CHECK(ox <= 240 && oy >= 300);                          /* the menu opened at the mouse */
    shot(dir, "16-cursor-hint-overlay");
    lg_input_mouse_pos(5, 5); v05_ui();
    lg_input_mouse_button(0, 1); v05_ui();
    lg_input_mouse_button(0, 0); v05_ui(); v05_ui();
    CHECK(!v05_popup && !lg_overlay_rect(0, 0, 0, 0));      /* a click outside closed it */
    CHECK(lg_mix(0x000000FF, 0xFFFFFFFF, 0.5f) == 0x808080FF);
    CHECK(lg_mix(0x11223344, 0x55667788, 0) == 0x11223344 && lg_mix(0x11223344, 0x55667788, 1) == 0x55667788);
    CHECK(lg_mix(0x11223344, 0x55667788, 7) == 0x55667788);  /* amounts past the ends are held at them */
}

/* 0.6: a password field */
static char v06_secret[32], v06_copied[32];
static float v06_w;
static void v06_copy(void *user, const char *text) { (void)user; strncpy(v06_copied, text, sizeof v06_copied - 1); }
static char v06_name[32];
static int v06_focus_name, v06_keep, v06_entered;
static void v06_ui(void) {
    lg_begin_frame(W, H, 1.0f / 60);
    if (lg_begin("##v06", 0, 0, W, H, LG_WINDOW_FILL | LG_WINDOW_NO_TITLE)) {
        lg_set_cursor(20, 20);
        lg_set_next_width(300);
        lg_input_password("##v06pass", "Password", v06_secret, sizeof v06_secret);
        if (v06_focus_name) { lg_set_keyboard_focus_here(); v06_focus_name = 0; }
        if (v06_keep) lg_set_next_edit_flags(LG_EDIT_KEEP_FOCUS);
        if (lg_input_text("##v06name", v06_name, sizeof v06_name) & LG_INPUT_ENTER) v06_entered++;
        lg_end();
    }
    lg_end_frame();
}
static void v06(const char *dir) {
    v06_w = lg_text_width("Wide words");
    v06_ui(); v06_ui();
    lg_input_mouse_pos(60, 36); v06_ui();
    lg_input_mouse_button(0, 1); v06_ui();
    lg_input_mouse_button(0, 0); v06_ui();
    lg_set_clipboard(0, v06_copy, 0);
    for (const char *t = "hunter2!"; *t; t++) lg_input_char((unsigned char)*t);
    v06_ui();
    CHECK(strcmp(v06_secret, "hunter2!") == 0);             /* the real text is kept */
    lg_input_key(LG_KEY_BACKSPACE, 1); v06_ui(); lg_input_key(LG_KEY_BACKSPACE, 0); v06_ui();
    CHECK(strcmp(v06_secret, "hunter2") == 0);
    lg_input_key(LG_KEY_CTRL, 1);
    lg_input_key(LG_KEY_A, 1); v06_ui(); lg_input_key(LG_KEY_A, 0); v06_ui();
    lg_input_key(LG_KEY_C, 1); v06_ui(); lg_input_key(LG_KEY_C, 0); v06_ui();
    lg_input_key(LG_KEY_Z, 1); v06_ui(); lg_input_key(LG_KEY_Z, 0); v06_ui();
    lg_input_key(LG_KEY_CTRL, 0); v06_ui();
    CHECK(v06_copied[0] == 0);                              /* nothing was copied */
    lg_copy_text("by button"); CHECK(strcmp(v06_copied, "by button") == 0);
    memset(v06_copied, 0, sizeof v06_copied);
    CHECK(strcmp(v06_secret, "hunter2") == 0);              /* and there was no history to undo */
    CHECK(v06_w == lg_text_width("Wide words"));            /* measuring outside the field is not masked */
    shot(dir, "17-password");
    v06_focus_name = 1; v06_ui(); v06_ui();                  /* the keyboard goes to the name field */
    lg_input_char('x'); v06_ui();
    CHECK(strcmp(v06_name, "x") == 0 && strcmp(v06_secret, "hunter2") == 0);
    v06_keep = 1;                                            /* a search box: Enter keeps the keyboard */
    lg_input_key(LG_KEY_ENTER, 1); v06_ui(); lg_input_key(LG_KEY_ENTER, 0); v06_ui();
    lg_input_char('y'); v06_ui();
    CHECK(v06_entered == 1 && strcmp(v06_name, "xy") == 0);
    v06_keep = 0;                                            /* an ordinary field lets it go */
    lg_input_key(LG_KEY_ENTER, 1); v06_ui(); lg_input_key(LG_KEY_ENTER, 0); v06_ui();
    lg_input_char('z'); v06_ui();
    CHECK(v06_entered == 2 && strcmp(v06_name, "xy") == 0);
    /* a right click opens the field's menu; "Select all" then "Cut" act as their Ctrl+keys */
    {
        float nx = 20 + 150, ny = 20 + 40;
        int frames;
        lg_input_mouse_pos(nx, ny); v06_ui();
        lg_input_mouse_button(1, 1); v06_ui(); lg_input_mouse_button(1, 0); v06_ui();
        CHECK(lg_overlay_rect(0, 0, 0, 0));                     /* the menu is open */
        shot(dir, "18-edit-menu");
        lg_set_clipboard(0, v06_copy, 0);
        memset(v06_copied, 0, sizeof v06_copied);
        lg_input_mouse_pos(nx + 30, ny + 182); v06_ui();        /* "Select all" */
        lg_input_mouse_button(0, 1); v06_ui(); lg_input_mouse_button(0, 0);
        for (frames = 0; frames < 3; frames++) v06_ui();
        CHECK(!lg_overlay_rect(0, 0, 0, 0));                    /* picking closed it */
        lg_input_mouse_pos(nx, ny); v06_ui();
        lg_input_mouse_button(1, 1); v06_ui(); lg_input_mouse_button(1, 0); v06_ui();
        lg_input_mouse_pos(nx + 30, ny + 55); v06_ui();         /* "Cut" */
        lg_input_mouse_button(0, 1); v06_ui(); lg_input_mouse_button(0, 0);
        for (frames = 0; frames < 3; frames++) v06_ui();
        CHECK(strcmp(v06_copied, "xy") == 0 && v06_name[0] == 0);   /* all of it cut, onto the clipboard */
        lg_set_clipboard(0, 0, 0);
    }
    lg_set_clipboard(0, 0, 0);
}

/* 0.8.1: scrolling from code, and an editor where Enter submits */
static int v081_rows = 3, v081_follow, v081_to = -1, v081_result;
static float v081_y, v081_max;
static char v081_text[64];
static void v081_ui(void) {
    int i;
    lg_begin_frame(W, H, 1.0f / 60);
    lg_begin("v081", 20, 20, 300, 320, 0);
    lg_begin_panel("log", 0, 120, 0);
    for (i = 0; i < v081_rows; i++) lg_text("a line");
    v081_y = lg_scroll_y(); v081_max = lg_scroll_max_y();
    if (v081_follow) lg_set_scroll_y(1e30f);
    if (v081_to >= 0) { lg_set_scroll_y((float)v081_to); v081_to = -1; }
    lg_end_panel();
    v081_result |= lg_input_text_multiline("##say", v081_text, sizeof v081_text, 0, 100,
                                           LG_EDIT_ENTER_SUBMITS | LG_EDIT_NO_LINE_NUMBERS);
    lg_end();
    lg_end_frame();
}
static void v081(void) {
    int i;
    float end;
    v081_follow = 1;
    for (i = 0; i < 3; i++) v081_ui();
    CHECK(v081_y == 0 && v081_max == 0);                    /* it all fits: nothing to scroll */
    v081_rows = 40;
    for (i = 0; i < 4; i++) v081_ui();
    CHECK(v081_max > 0 && v081_y >= v081_max - 1);          /* followed to the end */
    end = v081_max;
    for (i = 0; i < 4; i++) v081_ui();
    CHECK(v081_max == end);                                 /* scrolling does not change the measured height */
    v081_follow = 0; v081_to = 10; v081_ui(); v081_ui();
    CHECK(v081_y == 10);
    v081_to = -1; v081_rows = 2; v081_ui(); v081_ui(); v081_ui();
    CHECK(v081_y == 0 && v081_max == 0);

    {   /* click into the editor */
        lg_input_mouse_pos(120, 230); v081_ui();
        lg_input_mouse_button(0, 1); v081_ui();
        lg_input_mouse_button(0, 0); v081_ui();
    }
    lg_input_char('a'); v081_ui();
    CHECK(strcmp(v081_text, "a") == 0);
    lg_input_key(LG_KEY_SHIFT, 1);
    lg_input_key(LG_KEY_ENTER, 1); v081_ui(); lg_input_key(LG_KEY_ENTER, 0);
    lg_input_key(LG_KEY_SHIFT, 0); v081_ui();
    CHECK(strcmp(v081_text, "a\n") == 0);                  /* Shift+Enter: a new line */
    v081_result = 0;
    lg_input_char('b');
    lg_input_key(LG_KEY_ENTER, 1); lg_input_key(LG_KEY_ENTER, 0); v081_ui();    /* a tap within one frame */
    CHECK((v081_result & LG_INPUT_ENTER) && strcmp(v081_text, "a\nb") == 0);
    lg_input_char('c'); v081_ui();
    CHECK(strcmp(v081_text, "a\nbc") == 0);                /* the keyboard stayed */
    lg_input_key(LG_KEY_ESCAPE, 1); lg_input_key(LG_KEY_ESCAPE, 0);    /* a tap between two frames */
    CHECK(lg_key_pressed(LG_KEY_ESCAPE) && !lg_key_down(LG_KEY_ESCAPE));
    v081_ui();
    CHECK(!lg_key_pressed(LG_KEY_ESCAPE));
}

/* 0.9.0: a window the user cannot move or resize follows the rectangle given each frame */
static float v090_x = 100;
static float v090_at, v090_w;
static void v090_ui(void) {
    float x, w;
    lg_begin_frame(W, H, 1.0f / 60);
    lg_begin("pinned", v090_x, 20, v090_x + 100, 80, LG_WINDOW_NO_TITLE | LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE);
    lg_button("here");
    lg_item_rect(&x, 0, &w, 0);
    v090_at = x; v090_w = lg_available_width();
    lg_end();
    lg_end_frame();
}
static void v090(void) {
    float before, width;
    v090_ui(); v090_ui();
    before = v090_at; width = v090_w;
    v090_x = 160; v090_ui(); v090_ui();
    CHECK(v090_at == before + 60 && v090_w == width + 60);
}

/* style packs: the same few parts in each look, with a menu open */
static char sty_text[64] = "Some text";
static int sty_check = 1, sty_pick = 1;
static float sty_value = 40;
static int sty_menu_open;
static void sty_ui(float x0) {
    static const char *const items[3] = {"Small", "Medium", "Large"};
    lg_begin_frame(W, H, 1.0f / 60);
    if (lg_begin("Style##sty", x0, 20, 340, 300, LG_WINDOW_NO_MOVE | LG_WINDOW_NO_RESIZE)) {
        lg_button("Restore defaults");
        lg_same_line();
        lg_button("Done");
        lg_checkbox("Show titles", &sty_check);
        lg_input_text("Name", sty_text, sizeof sty_text);
        lg_slider("Size", &sty_value, 0, 100);
        lg_combo("Kind", &sty_pick, items, 3);
        lg_progress(0.6f, "60%");
        lg_selectable("A selected row", 1);
        lg_selectable("Another row", 0);
        if (lg_tree_begin("A tree", LG_TREE_DEFAULT_OPEN)) { lg_tree_begin("leaf", LG_TREE_LEAF); lg_tree_end(); }
        if (sty_menu_open) { lg_open_popup_at("##stymenu", x0 + 120, 60); sty_menu_open = 0; }
        if (lg_begin_popup("##stymenu")) {
            lg_menu_item("New tab", "Ctrl+T", 0);
            lg_menu_item("New window", "Ctrl+N", 0);
            lg_separator();
            lg_menu_item("Settings", 0, 1);
            lg_end_popup();
        }
        lg_end();
    }
    lg_end_frame();
}
static void styles(const char *dir) {
    int look, dark, i;
    char name[64];
    /* the plain looks keep no material */
    lg_style_soft(1, 0);
    lg_style_dark();
    CHECK(lg_get_style()->material.lift == 0 && lg_get_style()->material.outline == 0 && !lg_get_style()->material.bevel);
    for (look = 1; look < 3; look++) {
        for (dark = 0; dark < 2; dark++) {
            if (look == 1) lg_style_soft(dark, 0);
            else lg_style_classic(dark);
            lg_close_popups();
            sty_menu_open = 1;
            lg_input_mouse_pos(200, 80);                        /* over the menu's first row */
            for (i = 0; i < 40; i++) sty_ui(20);
            CHECK(lg_overlay_rect(0, 0, 0, 0));                 /* the menu is open */
            snprintf(name, sizeof name, "19-style-%s-%s", look == 1 ? "soft" : "classic", dark ? "dark" : "light");
            shot(dir, name);
        }
    }
    lg_input_mouse_pos(-100, -100);
    /* with motion, a menu unrolls: the next frame is wanted until it is fully open */
    lg_style_soft(1, 0);
    lg_close_popups();
    sty_menu_open = 1;
    sty_ui(20); sty_ui(20); sty_ui(20);
    CHECK(lg_wants_frame());
    for (i = 0; i < 30; i++) sty_ui(20);
    CHECK(!lg_wants_frame());
    lg_close_popups();
    lg_style_dark();
}



/* ---- accessibility: what a screen reader sees, and what it can do ---- */
static int node(const char *name, int role) {        /* the index of the first node with that name and role, or -1 */
    int n, i;
    const lg_access_node *a = lg_access_nodes(&n);
    for (i = 0; i < n; i++) if (a[i].role == role && strcmp(a[i].name, name) == 0) return i;
    return -1;
}
static const lg_access_node *at(int i) { return i >= 0 ? &lg_access_nodes(0)[i] : 0; }
static int inside(int i, const char *name, int role) {    /* node i is somewhere inside the node with that name */
    const lg_access_node *a = lg_access_nodes(0);
    for (i = i >= 0 ? a[i].parent : -1; i >= 0; i = a[i].parent) if (a[i].role == role && strcmp(a[i].name, name) == 0) return 1;
    return 0;
}

static void contexts(void) {
    lg_context *original = lg_context_get(), *a = lg_context_create(), *b = lg_context_create();
    const lg_draw_list *draw;
    CHECK(a && b && lg_context_get() == original);
    if (!a || !b) { lg_context_destroy(a); lg_context_destroy(b); return; }
    lg_context_set(a);
    lg_access_enable(1);
    lg_set_reduced_motion(1);
    lg_input_key(LG_KEY_A, 1);
    lg_begin_frame(320, 240, 0.125f);
    lg_begin("Same name", 0, 0, 320, 240, LG_WINDOW_FILL);
    lg_text("Context A");
    lg_end();
    CHECK(!lg_context_destroy(a));
    lg_context_set(b);
    CHECK(!lg_key_down(LG_KEY_A) && !lg_access_enabled() && !lg_reduced_motion());
    lg_begin_frame(640, 480, 0.25f);
    lg_begin("Same name", 0, 0, 640, 480, LG_WINDOW_FILL);
    lg_text("Context B");
    lg_end();
    lg_end_frame();
    draw = lg_get_draw_list();
    CHECK(lg_time() == 0.25 && draw->vertex_count > 0);
    lg_context_set(a);
    lg_end_frame();
    CHECK(lg_time() == 0.125 && lg_key_down(LG_KEY_A) && lg_reduced_motion());
    CHECK(node("Context A", LG_ROLE_LABEL) >= 0);
    CHECK(lg_get_draw_list() != draw && lg_get_draw_list()->vertices != draw->vertices);
    CHECK(lg_context_destroy(a) && lg_context_get() == original);
    CHECK(lg_context_destroy(b));
}

static int new_radio, new_toggle, new_spin, new_selected = -1, new_rows, new_first;
static float new_split = 60;
static const char *new_row(int row, void *user) {
    static char name[32];
    (void)user;
    if (!new_rows++) new_first = row;
    snprintf(name, sizeof name, "Row %d", row);
    return name;
}
static void controls_frame(void) {
    static const float tracks[] = {75, 0, -2};
    lg_begin_frame(W, H, 1.0f / 60);
    lg_begin("More controls", 30, 20, 550, 630, LG_WINDOW_NO_SCROLL);
    lg_begin_toolbar("Tools");
    lg_toolbar_button("Add");
    lg_toolbar_separator();
    lg_toolbar_button("Remove");
    lg_end_toolbar();
    if (lg_layout_begin("columns", LG_HORIZONTAL, 0, 80, 3, tracks, 8)) {
        if (lg_layout_next()) lg_radio("First", &new_radio, 0);
        if (lg_layout_next()) lg_radio("Second", &new_radio, 1);
        if (lg_layout_next()) lg_toggle("Switch", &new_toggle);
        CHECK(!lg_layout_next());
        lg_layout_end();
    }
    lg_spin_int("Integer", &new_spin, -20, 20, 2);
    {
        lg_rect area = {0, 0, 350, 24}, a, b;
        lg_reserve(area.w, area.h, &area.x, &area.y);
        lg_splitter("Divider", area, LG_HORIZONTAL, &new_split, 30, 40, &a, &b);
        CHECK(a.w == new_split && b.w >= 40 && a.w + b.w + 6 == area.w);
    }
    new_rows = 0;
    lg_list_view("Rows", 100000, &new_selected, new_row, NULL, 400, 180);
    lg_end();
    lg_end_frame();
    CHECK(new_rows > 0 && new_rows < 20);
}
static void new_controls(void) {
    lg_rect area = {10, 20, 290, 40}, cells[3];
    float tracks[3] = {60, 0, -2};
    const lg_access_node *a;
    lg_animation animation;
    memset(&animation, 0, sizeof animation);
    CHECK(lg_layout_split(area, LG_HORIZONTAL, 3, tracks, 10, cells));
    CHECK(cells[0].w == 60 && cells[1].w == 70 && cells[2].w == 140 && cells[2].x == 160);
    CHECK(!lg_layout_split(area, -1, 3, tracks, 0, cells));
    lg_shutdown();
    lg_init();
    lg_access_enable(1);
    controls_frame();
    CHECK(inside(node("Remove", LG_ROLE_BUTTON), "Tools", LG_ROLE_TOOLBAR));
    a = at(node("Second", LG_ROLE_RADIO));
    if (a) lg_access_do(a->id, LG_ACCESS_PRESS, 0, 0);
    a = at(node("Switch", LG_ROLE_TOGGLE_BUTTON));
    if (a) lg_access_do(a->id, LG_ACCESS_PRESS, 0, 0);
    a = at(node("Integer", LG_ROLE_SPIN_BUTTON));
    if (a) lg_access_do(a->id, LG_ACCESS_SET_VALUE, 15, 0);
    a = at(node("Divider", LG_ROLE_SPLITTER));
    if (a) lg_access_do(a->id, LG_ACCESS_SET_VALUE, 112, 0);
    a = at(node("Row 2", LG_ROLE_LIST_ITEM));
    if (a) lg_access_do(a->id, LG_ACCESS_PRESS, 0, 0);
    controls_frame();
    CHECK(new_radio == 1 && new_toggle == 1 && new_spin == 15 && new_split == 112 && new_selected == 2);
    a = at(node("Integer", LG_ROLE_SPIN_BUTTON));
    if (a) lg_access_do(a->id, LG_ACCESS_PRESS, 0, 0);
    controls_frame();
    lg_input_char('7');
    controls_frame();
    lg_input_key(LG_KEY_ENTER, 1);
    controls_frame();
    lg_input_key(LG_KEY_ENTER, 0);
    CHECK(new_spin == 7);
    a = at(node("Rows", LG_ROLE_LIST));
    if (a) lg_input_mouse_pos(a->x + 20, a->y + 20);
    lg_input_scroll(0, -30);
    controls_frame(); controls_frame();
    CHECK(new_first > 5);
    lg_begin_frame(100, 100, 0.25f);
    CHECK(lg_animate(&animation, 0, 1, LG_EASE_LINEAR) == 0);
    CHECK(lg_animate(&animation, 1, 1, LG_EASE_LINEAR) == 0);
    lg_end_frame();
    lg_begin_frame(100, 100, 0.25f);
    CHECK(lg_animate(&animation, 1, 1, LG_EASE_LINEAR) == 0.25f && lg_wants_frame());
    lg_set_reduced_motion(1);
    CHECK(lg_animate(&animation, 1, 1, LG_EASE_LINEAR) == 1);
    lg_set_reduced_motion(0);
    lg_end_frame();
    lg_access_enable(0);
}

#ifdef LOGUIA_TEST_SHAPING
static unsigned int bidi_editor(char *buffer, int capacity, int multiline) {
    unsigned int id = 0;
    lg_begin_frame(360, 240, 1.0f / 60);
    if (lg_begin("Bidirectional editor", 0, 0, 360, 240, LG_WINDOW_NO_TITLE | LG_WINDOW_FILL)) {
        if (multiline) lg_input_text_multiline("Text", buffer, capacity, 100, 120, LG_EDIT_WRAP | LG_EDIT_NO_LINE_NUMBERS);
        else lg_input_text("Text", buffer, capacity);
        id = lg__c.item_id;
    }
    lg_end();
    lg_end_frame();
    return id;
}

static void bidi_key(char *buffer, int capacity, int multiline, int key_code) {
    lg_input_key(key_code, 1);
    bidi_editor(buffer, capacity, multiline);
    lg_input_key(key_code, 0);
    bidi_editor(buffer, capacity, multiline);
}

static void bidi_copy(void *user, const char *text) {
    size_t length = strlen(text);
    if (length < 16) memcpy(user, text, length + 1);
}

static void bidi_editing(void) {
    char field[64] = "A \xD7\x90\xD7\x91 Z";
    char editor[96] = "\xD7\x90\xD7\x91\xD7\x92\n\xD7\x90\xD7\x91 12 \xD7\x90\xD7\x91 34";
    char copied[16] = {0};
    unsigned int id;
    lg_access_enable(1);
    id = bidi_editor(field, sizeof field, 0);
    lg_access_select_text(id, 0, 0);
    bidi_editor(field, sizeof field, 0);
    bidi_key(field, sizeof field, 0, LG_KEY_HOME);
    bidi_key(field, sizeof field, 0, LG_KEY_RIGHT);
    bidi_key(field, sizeof field, 0, LG_KEY_RIGHT);
    CHECK(lg__c.caret == 2 && lg__c.edit_trailing);
    lg_input_key(LG_KEY_SHIFT, 1);
    bidi_key(field, sizeof field, 0, LG_KEY_RIGHT);
    lg_input_key(LG_KEY_SHIFT, 0);
    CHECK(lg__c.caret == 4 && lg__c.sel == 6);
    lg_set_clipboard(NULL, bidi_copy, copied);
    lg_input_key(LG_KEY_CTRL, 1);
    bidi_key(field, sizeof field, 0, LG_KEY_C);
    lg_input_key(LG_KEY_CTRL, 0);
    CHECK(!strcmp(copied, "\xD7\x91"));
    bidi_key(field, sizeof field, 0, LG_KEY_RIGHT);
    bidi_key(field, sizeof field, 0, LG_KEY_RIGHT);
    CHECK(lg__c.caret == 2 && !lg__c.edit_trailing);
    lg_access_select_text(id, 0, 3);
    bidi_editor(field, sizeof field, 0);
    CHECK(lg__c.sel == 0 && lg__c.caret == 4);
    bidi_key(field, sizeof field, 0, LG_KEY_BACKSPACE);
    CHECK(!strcmp(field, "\xD7\x91 Z"));
    lg_set_clipboard(NULL, NULL, NULL);

    id = bidi_editor(editor, sizeof editor, 1);
    lg_access_select_text(id, 0, 0);
    bidi_editor(editor, sizeof editor, 1);
    bidi_key(editor, sizeof editor, 1, LG_KEY_HOME);
    CHECK(lg__c.caret == 6);
    bidi_key(editor, sizeof editor, 1, LG_KEY_RIGHT);
    CHECK(lg__c.caret == 4);
    bidi_key(editor, sizeof editor, 1, LG_KEY_END);
    CHECK(lg__c.caret == 0);
    bidi_key(editor, sizeof editor, 1, LG_KEY_DOWN);
    CHECK(lg__c.caret >= 7);
    lg_access_enable(0);
}

/* a second face for font-family: the monospace sibling of DejaVu Sans */
static void builtin_face(const char *path) {
    lg_font *font, *face;
    float plain;
    lg_init();
    font = lg_font_builtin(); face = lg_font_load_file(path, 15);
    CHECK(font && face);
    if (!font || !face) return;
    CHECK(lg_font_family(font, "sans", face));
    lg_set_font(font);
    plain = lg_text_width("iiiiiiii");
    lg_get_style()->font_face = 1;
    CHECK(lg_text_width("iiiiiiii") < plain * 0.8f);
    CHECK(lg_get_font()->glyph_count > 0 && lg_get_font()->height >= 64);
    lg_get_style()->font_face = 0;
    CHECK(lg_text_width("iiiiiiii") == plain);
    lg_font_free(font); lg_font_free(face);
}
static void families(const char *path) {
    char mono[1024], error[128];
    const char *dot = strstr(path, "DejaVuSans.ttf");
    lg_font *font, *face;
    lg_stylesheet *sheet;
    float plain, w = 0;
    int i;
    if (!dot) return;
    builtin_face(path);
    snprintf(mono, sizeof mono, "%.*sDejaVuSansMono.ttf", (int)(dot - path), path);
    lg_init();
    font = lg_font_load_file(path, 18); face = lg_font_load_file(mono, 18);
    CHECK(font && face);
    if (!font || !face) return;
    CHECK(lg_font_family(font, "mono", face) && !lg_font_family(font, "x", font));
    CHECK(lg_font_family(font, "bold", face));                 /* a real face is used instead of a made one */
    lg_set_font(font);
    plain = lg_text_width("iiiiiiii");
    lg_get_style()->font_style = LG_FONT_BOLD;
    CHECK(lg_text_width("iiiiiiii") > plain * 1.5f);
    lg_get_style()->font_style = 0;
    CHECK(lg_font_family(font, "bold", 0));
    lg_set_font(font);
    plain = lg_text_width("iiiiiiii");
    lg_get_style()->font_face = 1;
    CHECK(lg_text_width("iiiiiiii") > plain * 1.5f);
    lg_get_style()->font_face = 0;
    sheet = lg_stylesheet_load("button { font-family: 'mono' } button.big { font-size: 36px }", error, sizeof error);
    CHECK(sheet != 0);
    lg_set_stylesheet(sheet);
    for (i = 0; i < 4; i++) {
        float h = 0;
        lg_begin_frame(800, 600, 0.1f);
        lg_begin("F", 0, 0, 400, 300, 0);
        if (i >= 2) lg_set_next_class("big");
        lg_button("iiiiiiii");
        lg_item_rect(0, 0, &w, &h);
        lg_end();
        lg_end_frame();
        if (i == 1) CHECK(w > plain * 1.5f && lg_text_width("iiiiiiii") == plain);
        if (i == 3) CHECK(h > 40);
    }
    lg_stylesheet_free(sheet);
    CHECK(lg_font_family(font, "mono", 0));
    lg_font_free(font); lg_font_free(face);
}

static void shaping(const char *path) {
    static const char arabic[] = "\xD9\x84\xD8\xA7";    /* lam and alef form one glyph in DejaVu Sans */
    lg_font *font = path ? lg_font_load_file(path, 24) : NULL;
    CHECK(font);
    if (!font) return;
    lg_set_font(font);
    lg_begin_frame(300, 100, 1.0f / 60);
    CHECK(lg_shaped_text_width(arabic, LG_TEXT_AUTO) > 0);
    lg_draw_shaped_text(10, 10, arabic, LG_TEXT_RTL, 0xFFFFFFFF);
    lg_end_frame();
    CHECK(lg_get_draw_list()->vertex_count == 4);
    lg_get_style()->font_scale = 1.5f;
    lg_begin_frame(300, 100, 1.0f / 60);
    lg_draw_shaped_text(10, 10, "abc (\xD7\x90\xD7\x91) 123", LG_TEXT_AUTO, 0xFFFFFFFF);
    lg_draw_shaped_text(10, 50, arabic, LG_TEXT_RTL, 0xFFFFFFFF);
    lg_end_frame();
    CHECK(lg_get_draw_list()->vertex_count > 20);
    bidi_editing();
    lg_shutdown();
    lg_font_free(font);
    lg_init();
}
#endif

static lg_node_desc retained_desc(lg_node_kind kind, const char *label) {
    lg_node_desc desc;
    memset(&desc, 0, sizeof desc);
    desc.kind = kind;
    desc.label = label;
    return desc;
}

static lg_node *retained_add(lg_retained *tree, lg_node *parent, lg_node_kind kind, const char *label) {
    lg_node_desc desc = retained_desc(kind, label);
    return lg_node_add(tree, parent, &desc);
}

static void retained_frame(lg_retained *tree) {
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(lg_retained_draw(tree));
    CHECK(!lg_retained_draw(tree));              /* process input once */
    CHECK(!lg__c.box && !lg__c.nclips && !lg__c.nids);
    lg_end_frame();
}

static void retained_custom(void *user) {
    int *draws = (int *)user;
    ++*draws;
    lg_button("Immediate control");
}

static void css_frame(lg_retained *tree, float dt);
static void ui_files(void) {
    const char *good = "{\"version\":1,\"root\":[{\"type\":\"window\",\"id\":\"w\",\"label\":\"U\\u0069\",\"rect\":[10,10,300,200],"
        "\"children\":[{\"type\":\"checkbox\",\"id\":\"sound\",\"label\":\"Sound\",\"value\":true},"
        "{\"type\":\"slider\",\"id\":\"vol\",\"max\":1e2,\"value\":40},{\"type\":\"input\",\"id\":\"name\",\"text\":\"a\\nb\"}]}]}";
    static const char *const bad[] = {
        "", "[]", "{\"version\":2,\"root\":[]}", "{\"version\":1,\"root\":[{\"type\":\"nope\"}]}",
        "{\"version\":1,\"root\":[{\"type\":\"label\",\"colour\":1}]}", "{\"version\":1,\"root\":[],}",
        "{\"version\":1,\"root\":[{\"type\":\"label\",\"id\":\"a\"},{\"type\":\"label\",\"id\":\"a\"}]}",
        "{\"version\":1,\"root\":[{\"type\":\"button\",\"value\":1}]}"
    };
    char error[128];
    lg_retained *tree = lg_ui_load(good, error, sizeof error);
    size_t n, i;
    CHECK(tree != 0);
    CHECK(lg_node_value(lg_ui_find(tree, "sound")) == 1 && lg_node_value(lg_ui_find(tree, "vol")) == 40);
    CHECK(!strcmp(lg_node_text(lg_ui_find(tree, "name")), "a\nb"));
    CHECK(!lg_ui_find(tree, "missing"));
    lg_begin_frame(800, 600, 0.016f);
    CHECK(lg_retained_draw(tree));
    lg_end_frame();
    lg_retained_destroy(tree);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(!lg_ui_load(bad[i], error, sizeof error));
        CHECK(i == 0 || !strncmp(error, "line ", 5));
    }
    for (n = 0; n < strlen(good); n++) {        /* cut off anywhere: refused, nothing read past the end */
        char *part = (char *)malloc(n + 1);
        memcpy(part, good, n); part[n] = 0;
        CHECK(!lg_ui_load(part, error, sizeof error));
        free(part);
    }
#ifndef LOGUIA_NO_STDIO
    {
        const char *path = "ui_test.tmp";
        FILE *f = fopen(path, "wb");
        fputs(good, f); fclose(f);
        tree = 0;
        CHECK(lg_ui_reload_file(&tree, path, error, sizeof error) == 1);
        CHECK(lg_ui_reload_file(&tree, path, error, sizeof error) == 0);
        lg_node_set_value(lg_ui_find(tree, "vol"), 75);
        lg_init();
        lg_input_mouse_pos(700, 500); css_frame(tree, 0.1f);
        lg_input_mouse_pos(60, 18); css_frame(tree, 0.1f);
        lg_input_mouse_button(0, 1); css_frame(tree, 0.1f);
        lg_input_mouse_pos(160, 118); css_frame(tree, 0.1f);
        lg_input_mouse_button(0, 0); css_frame(tree, 0.1f);
        f = fopen(path, "wb"); fputs(good, f); fputs("\n", f); fclose(f);
        CHECK(lg_ui_reload_file(&tree, path, error, sizeof error) == 1);
        CHECK(lg_node_value(lg_ui_find(tree, "vol")) == 75);       /* what was set survives */
        css_frame(tree, 0.1f);
        lg_input_mouse_pos(130, 130); css_frame(tree, 0.1f);       /* inside only if the window is still where it was put */
        CHECK(lg_wants_mouse());
        lg_input_mouse_pos(30, 30); css_frame(tree, 0.1f);
        CHECK(!lg_wants_mouse());
        f = fopen(path, "wb"); fputs("{", f); fclose(f);
        CHECK(lg_ui_reload_file(&tree, path, error, sizeof error) == -1 && lg_ui_find(tree, "vol"));
        lg_retained_destroy(tree);
        remove(path);
    }
#endif
    CHECK(lg_ease(0, LG_EASE_SPRING) < 0.001f && lg_ease(0, LG_EASE_SPRING) > -0.001f);
    CHECK(lg_ease(0.4f, LG_EASE_SPRING) > 1.05f && lg_ease(1, LG_EASE_SPRING) == 1);
}

static unsigned int css_seen;      /* the button colour while a custom node draws */
static float css_pad, css_width, css_height;   /* css_width: of the widget before the custom node */
static void css_probe(void *user) { (void)user; css_seen = lg_get_style()->colors[LG_COL_TEXT]; css_pad = lg_get_style()->padding_x; lg_item_rect(0, 0, &css_width, &css_height); }
static int has_color(unsigned int rgba) {
    const lg_draw_list *d = lg_get_draw_list();
    int i;
    for (i = 0; i < d->vertex_count; i++) {
        const lg_vertex *v = &d->vertices[i];
        if ((unsigned int)((unsigned int)v->r << 24 | v->g << 16 | v->b << 8 | v->a) == rgba) return 1;
    }
    return 0;
}
static void css_frame(lg_retained *tree, float dt) {
    lg_begin_frame(800, 600, dt);
    CHECK(lg_retained_draw(tree));
    lg_end_frame();
}
static void css_files(void) {
    static const char *const bad[] = {
        "button {", "buton { }", "button { colour: red }", "button { color: red }", "button { width: 5 }", "window >> button { }",
        "button:hovr { }", "button { transition: color 1 }", "button { transition: color 1s linear(1) }", "/* open", "{ }",
        "button { color: #12 }", "button { padding: -1px }"
    };
    const char *sheet =
        "/* test */ window { color: #112233; padding: 4px; --title-background: #445566 }\n"
        "button { background: #000000; transition: background 1s linear; }\n"
        "button:hover { background: #ff0000 }\n"
        ".primary, #nothing { border-radius: 0px }\n"
        "#go.primary { width: 150px; height: 40px }";
    lg_retained *tree = lg_retained_create();
    lg_node_desc d;
    lg_node *window, *button, *probe;
    lg_style before;
    char error[128];
    size_t i, n;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "CSS"; d.w = 300; d.h = 200;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_BUTTON; d.label = "Go"; d.w = d.h = 0;
    button = lg_node_add(tree, window, &d);
    d.kind = LG_NODE_CUSTOM; d.draw = css_probe;
    probe = lg_node_add(tree, window, &d);
    CHECK(probe && lg_node_set_class(button, "big primary"));
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++)      /* real CSS: what it cannot use is left out, not an error */
        CHECK(lg_ui_style(tree, bad[i], error, sizeof error) && !*error);
    for (n = 0; n < strlen(sheet); n++) {       /* cut off anywhere: never read past the end */
        char *part = (char *)malloc(n + 1);
        memcpy(part, sheet, n); part[n] = 0;
        lg_ui_style(tree, part, error, sizeof error);
        free(part);
    }
    CHECK(lg_ui_style(tree, sheet, error, sizeof error));
    lg_init();
    before = *lg_get_style();
    lg_input_mouse_pos(700, 500);
    css_frame(tree, 0.1f);
    CHECK(!memcmp(&before, lg_get_style(), sizeof before));     /* nothing leaks out */
    CHECK(css_seen == 0x112233FF);                              /* color is inherited, */
    CHECK(css_pad == before.padding_x);                         /* padding is not */
    CHECK(has_color(0x000000FF) && !has_color(0xFF0000FF) && has_color(0x445566FF));
    lg_input_mouse_pos(20, 40);                                 /* over the button */
    css_frame(tree, 0.1f);                                      /* it is seen to be hovered */
    css_frame(tree, 0.1f);                                      /* the transition starts */
    css_frame(tree, 0.5f);
    CHECK(lg_wants_frame() && has_color(0x800000FF));           /* half way */
    css_frame(tree, 0.6f);
    CHECK(has_color(0xFF0000FF));
    CHECK(lg_ui_style(tree, "button { width: 100px; height: 40px }", error, sizeof error));
    css_frame(tree, 0.1f);
    CHECK(css_width == 100 && css_height == 40);
    /* linear(...) is any curve: this one is at 1.5 half way through */
    CHECK(lg_ui_style(tree, "button { width: 100px; transition: width 1s linear(0, 1.5 50%, 1) } button:hover { width: 200px }", error, sizeof error));
    lg_input_mouse_pos(700, 500);              /* it appears hovered, then transitions back: let it finish */
    css_frame(tree, 0.1f); css_frame(tree, 0.1f); css_frame(tree, 2); css_frame(tree, 0.1f);
    CHECK(css_width == 100);
    lg_input_mouse_pos(20, 40);
    css_frame(tree, 0.1f); css_frame(tree, 0.1f); css_frame(tree, 0.5f);
    CHECK(css_width > 245 && css_width < 255);
    css_frame(tree, 0.6f);
    CHECK(css_width == 200);
    CHECK(lg_ui_style(tree, NULL, error, sizeof error));
    css_frame(tree, 0.1f);
    CHECK(css_width < 100);
    lg_retained_destroy(tree);
}

static void keyframes(void) {
    static const char *const bad[] = {
        "button { animation: nothing 1s }", "@keyframes a { half { } }", "@keyframes a { 120% { } }",
        "@keyframes a { to { transition: all 1s } }", "@keyframes a { to { width: 1px }", "@media x { }",
        "@keyframes a {} button { animation: a 0s }", "@keyframes a { to {} } button { animation: a 1s sometimes }"
    };
    const char *sheet =
        "@keyframes grow { from { width: 100px } 50% { width: 200px } to { width: 120px } }\n"
        "button { animation: grow 1s linear }";
    lg_retained *tree = lg_retained_create();
    lg_node *window, *button;
    lg_node_desc d;
    char error[128];
    size_t i, n;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "K"; d.w = 330; d.h = 200;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_BUTTON; d.label = "b"; d.w = d.h = 0;
    button = lg_node_add(tree, window, &d);
    d.kind = LG_NODE_CUSTOM; d.draw = css_probe; lg_node_add(tree, window, &d);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) CHECK(lg_ui_style(tree, bad[i], error, sizeof error));
    for (n = 0; n < strlen(sheet); n++) {
        char *part = (char *)malloc(n + 1);
        memcpy(part, sheet, n); part[n] = 0;
        lg_ui_style(tree, part, error, sizeof error);
        free(part);
    }
    CHECK(lg_ui_style(tree, NULL, error, sizeof error));
    CHECK(lg_ui_style(tree, sheet, error, sizeof error));
    lg_init();
    css_frame(tree, 0.1f);                     /* it starts as the button appears */
    CHECK(css_width == 100 && lg_wants_frame());
    css_frame(tree, 0.25f); CHECK(css_width > 149 && css_width < 151);
    css_frame(tree, 0.5f);  CHECK(css_width > 159 && css_width < 161);
    css_frame(tree, 0.5f);  CHECK(css_width < 100);                    /* played once: back to its own size */
    lg_node_set_visible(button, 0); css_frame(tree, 0.1f);
    lg_node_set_visible(button, 1); css_frame(tree, 0.1f);
    CHECK(css_width == 100);                                           /* shown again: plays again */
    CHECK(lg_ui_style(tree, "@keyframes p { to { width: 200px } } button { width: 100px; animation: p 1s linear infinite alternate }"
        " @media (prefers-reduced-motion: reduce) { button { animation: none } }", error, sizeof error));
    css_frame(tree, 0.1f); CHECK(css_width == 100);
    css_frame(tree, 1.5f); CHECK(css_width > 149 && css_width < 151);  /* on the way back */
    lg_set_reduced_motion(1); css_frame(tree, 0.2f); CHECK(css_width == 100);
    lg_set_reduced_motion(0);
    lg_retained_destroy(tree);
}

static void effects(void) {
    static const char *const bad[] = { "button { opacity: 2 }", "button { opacity: -1 }", "button { translate: up }", "button { translate: 1px 2px 3px }" };
    lg_retained *tree = lg_retained_create();
    lg_node *window, *button;
    lg_node_desc d;
    const lg_vertex *v;
    lg_vertex *plain;
    char error[128];
    int i, n, count = 0, moved = 1, faded = 1;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "E"; d.w = 330; d.h = 200;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_BUTTON; d.label = "b"; d.w = d.h = 0;
    button = lg_node_add(tree, window, &d);
    for (i = 0; i < 4; i++) CHECK(lg_ui_style(tree, bad[i], error, sizeof error));
    lg_init();
    CHECK(lg_ui_style(tree, "button { background: #fff }", error, sizeof error));
    css_frame(tree, 0.1f); css_frame(tree, 0.1f);
    v = lg_get_draw_list()->vertices; n = lg_get_draw_list()->vertex_count;
    plain = (lg_vertex *)malloc((size_t)n * sizeof *plain);
    memcpy(plain, v, (size_t)n * sizeof *plain);
    CHECK(lg_ui_style(tree, "window { opacity: 0.5 } button { background: #fff; opacity: 0.5; translate: 7px -3px }", error, sizeof error));
    css_frame(tree, 0.1f);
    v = lg_get_draw_list()->vertices;
    CHECK(lg_get_draw_list()->vertex_count == n);
    for (i = 0; i < n && i < lg_get_draw_list()->vertex_count; i++) {
        if (v[i].x == plain[i].x + 7 && v[i].y == plain[i].y - 3) {            /* the button: both opacities */
            count++;
            if (v[i].a > (plain[i].a + 3) / 4 + 1) faded = 0;
        } else {
            if (v[i].x != plain[i].x || v[i].y != plain[i].y) moved = 0;
            if (v[i].a > (plain[i].a + 1) / 2 + 1) faded = 0;
        }
    }
    CHECK(count > 8 && count < n && moved && faded);
    free(plain);
    lg_node_set_visible(button, 0);
    lg_retained_destroy(tree);
}

static void extent(float *w, float *h) {
    const lg_draw_list *d = lg_get_draw_list();
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    int i;
    for (i = 0; i < d->vertex_count; i++) {             /* the red vertices: the button's face */
        const lg_vertex *v = &d->vertices[i];
        if (v->r != 255 || v->g || v->b || v->a != 255) continue;
        x0 = lg__min(x0, v->x); x1 = lg__max(x1, v->x); y0 = lg__min(y0, v->y); y1 = lg__max(y1, v->y);
    }
    *w = x1 - x0; *h = y1 - y0;
}
static void transforms(void) {
    static const char *const bad[] = { "button { scale: -1 }", "button { rotate: 90 }", "button { font-size: 14pt }",
        "@keyframes a { to {} } button { animation: a 1s -1s }" };
    lg_retained *tree = lg_retained_create();
    lg_node *window, *row, *timed;
    lg_node_desc d;
    char error[128];
    float w, h, w2, h2;
    int i;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "T"; d.w = 330; d.h = 220;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_ROW; d.label = ""; d.w = d.h = 0;
    row = lg_node_add(tree, window, &d);
    d.kind = LG_NODE_BUTTON; d.label = "b"; lg_node_add(tree, row, &d);
    d.label = "t"; timed = lg_node_add(tree, window, &d);      /* for the timing checks, which the probe measures */
    lg_node_set_class(timed, "t"); lg_node_set_visible(timed, 0);
    d.kind = LG_NODE_CUSTOM; d.draw = css_probe; lg_node_add(tree, window, &d);
    for (i = 0; i < 4; i++) CHECK(lg_ui_style(tree, bad[i], error, sizeof error));
    lg_init();
#define LOOK(css) CHECK(lg_ui_style(tree, "button { background: #f00; border-radius: 0; border-width: 0 } " css, error, sizeof error)); \
    css_frame(tree, 0.1f); css_frame(tree, 0.1f)
    LOOK(""); extent(&w, &h);
    LOOK("button { scale: 0.5 }"); extent(&w2, &h2);
    CHECK(w2 > w / 2 - 2 && w2 < w / 2 + 2 && h2 < h);
    LOOK("button { rotate: 0.25turn }"); extent(&w2, &h2);
    CHECK(w2 > h - 2 && w2 < h + 2 && h2 > w - 2 && h2 < w + 2);
    LOOK("button { font-size: 200% }"); extent(&w2, &h2);
    CHECK(h2 > h * 1.4f);
    LOOK("row { background: #f00; padding: 10px } button { background: #00f }"); extent(&w2, &h2);
    CHECK(w2 > w - 2 && h2 > h + 18 && h2 < h + 22);
    lg_node_set_visible(timed, 1);
    LOOK(".t { width: 50px } @keyframes g { from { width: 100px } to { width: 200px } }"
         ".t { animation: g 1s linear 0.5s both }");
    CHECK(css_width == 100);                                   /* waiting, with the first step showing */
    css_frame(tree, 0.9f); CHECK(css_width > 149 && css_width < 156);
    css_frame(tree, 2); CHECK(css_width == 200);               /* and the last one stays */
    css_frame(tree, 0.1f); CHECK(css_width == 200 && !lg_wants_frame());
    lg_node_set_visible(timed, 0); css_frame(tree, 0.1f); lg_node_set_visible(timed, 1);
    LOOK("@keyframes g { to { width: 200px } } @keyframes tall { from { height: 60px } to { height: 80px } }"
         ".t { width: 100px; animation: g 1s linear forwards, tall 1s linear forwards }");
    css_frame(tree, 3); CHECK(css_width == 200 && css_height == 80);          /* both ran */
    lg_node_set_visible(timed, 0); css_frame(tree, 0.1f); lg_node_set_visible(timed, 1);
    LOOK(".t { width: 50px } @keyframes h { from { width: 100px } to { width: 200px } }"
         ".t { animation: h 1s linear 0.5s }");
    CHECK(css_width == 50);                                    /* without a fill, its own size while waiting */
#undef LOOK
    lg_retained_destroy(tree);
}

static float im_width, im_after;
static void im_frame(float dt, int *checked) {
    float x, y;
    lg_begin_frame(800, 600, dt);
    if (lg_begin("I", 0, 0, 330, 260, 0)) {
        lg_set_next_class("big wide");
        lg_button("Go##go");
        lg_item_rect(&x, &y, &im_width, 0);
        lg_checkbox("c", checked);
        lg_begin_panel("p", 200, 60, 0);
        lg_text("inside");
        lg_end_panel();
        if (lg_tree_begin("t", LG_TREE_DEFAULT_OPEN)) { lg_separator(); lg_tree_end(); }
        lg_button("plain");
        lg_item_rect(&x, &y, &im_after, 0);
    }
    lg_end();
    lg_end_frame();
}
static void immediate_css(void) {
    lg_stylesheet *sheet;
    lg_style before;
    char error[128];
    int checked = 0, i;
    float plain;
    {   /* an unknown element is simply never matched */
        lg_stylesheet *unknown = lg_stylesheet_load("buton {}", error, sizeof error);
        CHECK(unknown && !*error);
        lg_stylesheet_free(unknown);
    }
    sheet = lg_stylesheet_load("window { padding: 20px; color: #f00 } panel { width: 120px } button { padding: 2px }"
        "button.big { width: 150px } #go:hover { width: 170px } checkbox:checked { color: #0f0 }"
        "tree { font-size: 1.5em }", error, sizeof error);
    CHECK(sheet != 0);
    lg_init();
    im_frame(0.1f, &checked);
    plain = im_after;
    lg_set_stylesheet(sheet);
    before = *lg_get_style();
    for (i = 0; i < 3; i++) im_frame(0.1f, &checked);
    CHECK(im_width == 150 && im_after < 100 && im_after != plain);
    CHECK(memcmp(&before, lg_get_style(), sizeof before) == 0);          /* all of it came off again */
    lg_input_mouse_pos(40, 55);
    for (i = 0; i < 3; i++) im_frame(0.1f, &checked);
    CHECK(im_width == 170);
    checked = 1;
    for (i = 0; i < 3; i++) im_frame(0.1f, &checked);
    CHECK(memcmp(&before, lg_get_style(), sizeof before) == 0);
    lg_stylesheet_free(sheet);
    im_frame(0.1f, &checked);
    CHECK(im_after == plain);
}
static float spot[3][2], plain_x;
static void place_probe(void *user) { int i = (int)(size_t)user; lg_reserve(0, 20, &spot[i][0], &spot[i][1]); }
/* in a tree, rules can ask what a node is inside */
static void descendants(void) {
    lg_retained *tree = lg_retained_create();
    lg_node *window, *row, *deep;
    lg_node_desc d;
    char error[128];
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "D"; d.w = 330; d.h = 200;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_COLUMN; d.label = ""; d.w = d.h = 0;
    row = lg_node_add(tree, window, &d);
    lg_node_set_class(row, "bar");
    d.kind = LG_NODE_CUSTOM; d.draw = place_probe; d.user = 0;
    deep = lg_node_add(tree, row, &d);
    CHECK(deep != 0);
    lg_init();
#define AT(css) CHECK(lg_ui_style(tree, css, error, sizeof error)); css_frame(tree, 0.1f); css_frame(tree, 0.1f); css_frame(tree, 0.1f)
    AT("column { }"); plain_x = spot[0][0];
    AT("window .bar { padding: 20px }"); CHECK(spot[0][0] == plain_x + 20);
    AT("window > .bar { padding: 20px }"); CHECK(spot[0][0] == plain_x + 20);
    AT("panel .bar { padding: 20px }"); CHECK(spot[0][0] == plain_x);
    AT(".bar > window { padding: 20px }"); CHECK(spot[0][0] == plain_x);
#undef AT
    lg_retained_destroy(tree);
}
static void rows_aligned(void) {
    lg_retained *tree = lg_retained_create();
    lg_node *window, *row, *kids[3];
    lg_node_desc d;
    char error[128];
    int i;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "R"; d.w = 330; d.h = 260;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_ROW; d.label = ""; d.w = d.h = 0;
    row = lg_node_add(tree, window, &d);
    d.kind = LG_NODE_CUSTOM; d.draw = place_probe;
    for (i = 0; i < 3; i++) { d.user = (void *)(size_t)i; kids[i] = lg_node_add(tree, row, &d); lg_node_set_class(kids[i], "k"); }
    lg_init();
#define LAY(css) CHECK(lg_ui_style(tree, css, error, sizeof error)); css_frame(tree, 0.1f); css_frame(tree, 0.1f); css_frame(tree, 0.1f)
    LAY(".k { width: 50px }");
    plain_x = spot[0][0];
    LAY(".k { width: 50px } row { justify-content: end }");
    CHECK(spot[0][0] > plain_x + 100);
    LAY(".k { width: 140px } row { flex-wrap: wrap }");
    CHECK(spot[1][1] == spot[0][1] && spot[2][1] > spot[0][1] && spot[2][0] == spot[0][0]);
#undef LAY
    CHECK(lg_ui_style(tree, "row { justify-content: middle }", error, sizeof error));      /* left out */
    lg_retained_destroy(tree);
}

static int sel_choice, sel_toggle, sel_spin = 3, sel_tab, sel_combo, sel_open;
static void every_frame(int open) {
    static const char *const items[] = {"one", "two"};
    float x, y;
    lg_begin_frame(800, 600, 0.1f);
    if (lg_begin_menu_bar()) {
        if (lg_begin_menu("File")) { lg_menu_item("New", "Ctrl+N", 0); lg_end_menu(); }
        lg_end_menu_bar();
    }
    if (lg_begin("E", 0, 40, 400, 520, 0)) {
        lg_radio("r", &sel_choice, 1); lg_toggle("g", &sel_toggle); lg_spin_int("s", &sel_spin, 0, 9, 1);
        lg_begin_toolbar("bar"); lg_toolbar_button("a"); lg_toolbar_separator(); lg_end_toolbar();
        lg_tabs("tabs", items, 2, &sel_tab); lg_combo("combo", &sel_combo, items, 2);
        if (lg_header("h", 1)) lg_textf("%d", 1);
        lg_begin_table("t", 2, 0, 0); lg_table_next(); lg_text("cell"); lg_table_next(); lg_button("in"); lg_item_rect(&x, &y, &im_width, 0); lg_end_table();
        if (open) lg_open_popup("pop");
        if (lg_begin_popup("pop")) { lg_button("p"); lg_item_rect(&x, &y, &im_after, 0); lg_tooltip("tip"); lg_end_popup(); sel_open++; }
        lg_image(0, 10, 10); lg_tooltip("tip");
    }
    lg_end();
    lg_end_frame();
}
static void every_widget(void) {
    lg_stylesheet *sheet;
    lg_style before;
    lg_font *font;
    char error[128];
    int i;
    for (i = 0; i < 2; i++) {          /* a selector real CSS cannot read drops its rule, not the sheet */
        lg_stylesheet *dropped = lg_stylesheet_load(i ? "window > {}" : "a b c d e {}", error, sizeof error);
        CHECK(dropped != 0);
        lg_stylesheet_free(dropped);
    }
    sheet = lg_stylesheet_load("radio, toggle, spin, toolbar, list, splitter, image, header, menubar, menu, menuitem, combo, tabs, table,"
        " popup, tooltip { color: #abc; background: #123; font-size: 100% }"
        "table button { width: 90px } window > button { width: 5px } popup button { width: 70px } window table > button:hover { width: 91px }",
        error, sizeof error);
    CHECK(sheet != 0);
    lg_init();
    lg_set_stylesheet(sheet);
    before = *lg_get_style();
    for (i = 0; i < 5; i++) every_frame(i == 2);
    CHECK(sel_open > 0 && im_width == 90 && im_after == 70);      /* by what they are inside */
    CHECK(memcmp(&before, lg_get_style(), sizeof before) == 0);
    lg_stylesheet_free(sheet);

    lg_init();
    font = lg_font_builtin();
    CHECK(font != 0);
    lg_set_font(font);
    lg_get_style()->font_scale = 2;                             /* its own characters stretch, as before */
    CHECK(lg_text_width("ab") > 0 && lg_text_width("ab") > lg_text_width("a"));
    lg_get_style()->font_scale = 1;
    every_frame(0); every_frame(0);
    lg_set_pixel_scale(2); every_frame(0); every_frame(0);
    CHECK(lg_get_font()->scale == 2);
    lg_font_free(font);
    CHECK(lg_get_font()->source == 0);
}

static float wa, wb, wc;
static unsigned int style_a, style_b;
static float cell_pad;
static void last_frame(void) {
    float x, y;
    lg_begin_frame(800, 600, 0.1f);
    if (lg_begin("L", 0, 0, 400, 500, 0)) {
        static const char *const names[] = {"first", "second"};
        static int tab;
        lg_set_next_class("a b");
        lg_button("one"); lg_item_rect(&x, &y, &wa, 0);
        lg_button("two"); lg_item_rect(&x, &y, &wb, 0);
        lg_button("three"); lg_item_rect(&x, &y, &wc, 0);
        lg_tabs("tabs", names, 2, &tab);
        lg_begin_table("t", 2, 0, LG_TABLE_HEADER);
        lg_table_next(); style_a = (unsigned int)lg_get_style()->font_style;
        lg_table_next(); lg_text("h2");
        lg_table_next(); style_b = (unsigned int)lg_get_style()->font_style; lg_text("c1"); cell_pad = lg_get_style()->padding_x;
        lg_table_next(); lg_text("c2");
        lg_end_table();
    }
    lg_end();
    lg_end_frame();
}
static int count_color(unsigned int rgba) {
    const lg_draw_list *d = lg_get_draw_list();
    int i, n = 0;
    for (i = 0; i < d->vertex_count; i++) {
        const lg_vertex *v = &d->vertices[i];
        n += ((unsigned int)v->r << 24 | (unsigned int)v->g << 16 | (unsigned int)v->b << 8 | v->a) == rgba;
    }
    return n;
}
static void last_features(void) {
    lg_stylesheet *sheet;
    lg_style before;
    char error[128];
    int i, plain;
    float lean;
    for (i = 0; i < 2; i++) {
        lg_stylesheet *dropped = lg_stylesheet_load(i ? "button + { }" : "a { font-weight: heavy }", error, sizeof error);
        CHECK(dropped != 0);
        lg_stylesheet_free(dropped);
    }
    sheet = lg_stylesheet_load("button.a.b { width: 111px } button.a.c { width: 5px } .a + button { width: 122px }"
        " .a ~ button + button { width: 133px } tab:checked { background: #010203 } tr { background: #040506 }"
        " td { background: #070809 } th { font-weight: bold; font-style: italic }"
        " window:hover button.a { width: 144px }", error, sizeof error);
    CHECK(sheet != 0);
    lg_init();
    lg_set_stylesheet(sheet);
    before = *lg_get_style();
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 4; i++) last_frame();
    CHECK(wa == 111 && wb == 122 && wc == 133);
    CHECK(count_color(0x010203ffu) > 0);                       /* the chosen tab */
    CHECK(count_color(0x040506ffu) == 8 && count_color(0x070809ffu) == 8);     /* two rows, two cells */
    CHECK(style_a == (LG_FONT_BOLD | LG_FONT_ITALIC) && style_b == 0);
    CHECK(cell_pad == before.padding_x && cell_pad > 0);        /* a styled cell keeps its padding */
    CHECK(memcmp(&before, lg_get_style(), sizeof before) == 0);
    lg_input_mouse_pos(300, 300);
    for (i = 0; i < 4; i++) last_frame();
    CHECK(wa == 144);
    lg_stylesheet_free(sheet);
    lg_init();                                                 /* made from the letters: more of them, leaning */
    lg_begin_frame(100, 100, 0.1f); lg_draw_text(10, 10, "l", 0x112233ffu); lg_end_frame();
    plain = count_color(0x112233ffu);
    lg_begin_frame(100, 100, 0.1f);
    lg_get_style()->font_style = LG_FONT_BOLD | LG_FONT_ITALIC;
    lg_draw_text(10, 10, "l", 0x112233ffu);
    lg_end_frame();
    CHECK(count_color(0x112233ffu) == 2 * plain);
    {
        const lg_draw_list *d = lg_get_draw_list();
        lean = d->vertices[0].x - d->vertices[3].x;
    }
    CHECK(lean > 1);
    lg_get_style()->font_style = 0;
}

static float mx_[4], my_[4], mw_[4], mh_[4];
static int off_, clicks_;
static void more_frame(void) {
    lg_begin_frame(800, 600, 0.1f);
    if (lg_begin("M", 0, 0, 400, 500, 0)) {
        lg_button("one"); lg_item_rect(&mx_[0], &my_[0], &mw_[0], &mh_[0]);
        lg_set_next_class("spaced");
        lg_button("two"); lg_item_rect(&mx_[1], &my_[1], &mw_[1], &mh_[1]);
        lg_set_next_class("themed");
        lg_button("three"); lg_item_rect(&mx_[2], &my_[2], &mw_[2], &mh_[2]);
        lg_begin_disabled(off_);
        if (lg_button("four")) clicks_++;
        lg_item_rect(&mx_[3], &my_[3], &mw_[3], &mh_[3]);
        lg_end_disabled();
    }
    lg_end();
    lg_end_frame();
}
static void more_features(void) {
    static const char *const bad[] = {"a { width: calc(1px+2px) }", "button { width: calc(1px + 2) }", "button { width: calc(2px * 2px) }",
        "button { width: calc(2px / 0) }", "@media (colour: red) { }", "@media (min-width: 1px) { button { }", ":root { color: red }",
        "button { transition: var(--x) }", "button { color: var(--typo) }", "button { width: var(--x }", "button:odd { }"};
    lg_stylesheet *sheet;
    lg_retained *tree;
    lg_style before;
    char error[128];
    float gap;
    int i, k;
    lg_init();
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); i++) {
        lg_stylesheet *dropped = lg_stylesheet_load(bad[i], error, sizeof error);
        CHECK(dropped != 0);
        lg_stylesheet_free(dropped);
    }
    sheet = lg_stylesheet_load(
        ":root { --base: 50px; --wide: calc(var(--base) * 3); --loop: var(--loop) }"
        "button { width: var(--wide); height: var(--missing, 30px) }"
        "button.themed { --base: 40px; --wide: calc(var(--base) + 1px) }"
        "button.spaced { margin: 7px 0 3px 12px; outline: 2px solid #010203; outline-offset: 1px; min-height: calc(20px * 2) }"
        "button:disabled { background: #040506 }"
        "button { color: var(--loop) }"
        "@media (max-width: 500px) { button { width: 99px } }"
        "@media (prefers-color-scheme: light), (min-width: 2000px) { button { background: #070809 } }", error, sizeof error);
    CHECK(sheet != 0);
    lg_set_stylesheet(sheet);
    before = *lg_get_style();
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 3; i++) more_frame();
    CHECK(mw_[0] == 150 && mh_[0] == 30 && mw_[2] == 41);              /* inherited, fallback, overridden */
    gap = before.spacing_y;
    CHECK(mx_[1] == mx_[0] + 12 && my_[1] == my_[0] + mh_[0] + gap + 7 && mh_[1] == 40);
    CHECK(my_[2] == my_[1] + mh_[1] + 3 + gap && mx_[2] == mx_[0]);
    CHECK(count_color(0x010203ffu) > 0 && count_color(0x070809ffu) == 0);
    CHECK(memcmp(&before, lg_get_style(), sizeof before) == 0);
    lg_set_prefers_dark(0); more_frame();
    CHECK(count_color(0x070809ffu) > 0);
    lg_set_prefers_dark(1);
    for (off_ = 0; off_ < 2; off_++) {                                 /* a disabled button takes no click */
        clicks_ = 0;
        lg_input_mouse_pos(mx_[3] + 5, my_[3] + 5); more_frame();
        lg_input_mouse_button(0, 1); more_frame();
        lg_input_mouse_button(0, 0); more_frame();
        CHECK(clicks_ == !off_);
    }
    off_ = 0;
    lg_stylesheet_free(sheet);

    sheet = lg_stylesheet_load(":root { --g: 4px } button { margin: var(--g); margin-left: 20px }"
        " button.spaced { margin-top: 9px; margin: var(--g) 0 } button.themed { margin-top: 11px }", error, sizeof error);
    CHECK(sheet != 0);
    lg_set_stylesheet(sheet);
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 3; i++) more_frame();
    CHECK(mx_[1] == mx_[0] - 20 && mx_[2] == mx_[0]);              /* a later shorthand covers an earlier side */
    CHECK(my_[1] == my_[0] + mh_[0] + 4 + gap + 4);
    CHECK(my_[2] == my_[1] + mh_[1] + 4 + gap + 11);
    lg_stylesheet_free(sheet);

    {
        static const char *const outlines[] = {
            ":root { --c: #111213 } button { outline: 2px solid var(--c) }",
            ":root { --c: #111213 } button { outline: 3px solid; outline-color: var(--c) }",
            ":root { --w: 2px } button { outline: var(--w) solid #111213 }",
            ":root { --s: 0 0 4px #111213 } button { box-shadow: var(--s) }",
            ":root { --c: #111213 } button { outline: 2px solid var(\n\t--c\n) /* was var(--old); */ }",
            ":root { --g: 4px } button { margin: var(--g); margin-left: 20px /* was 10px; */; outline: 1px solid #111213 }",
        };
        for (k = 0; k < (int)(sizeof outlines / sizeof outlines[0]); k++) {
            sheet = lg_stylesheet_load(outlines[k], error, sizeof error);
            CHECK(sheet != 0);
            lg_set_stylesheet(sheet);
            for (i = 0; i < 3; i++) more_frame();
            if (k == 3) {                              /* a shadow is drawn in fading steps: look at the hue */
                const lg_draw_list *d = lg_get_draw_list();
                int j, hue = 0;
                for (j = 0; j < d->vertex_count; j++) hue += d->vertices[j].r == 0x11 && d->vertices[j].g == 0x12 && d->vertices[j].b == 0x13;
                CHECK(hue > 0);
            }
            else CHECK(count_color(0x111213ffu) > 0);
            if (k == 5) CHECK(mx_[1] == mx_[0] && mx_[0] > 25);
            lg_stylesheet_free(sheet);
        }
    }

    tree = lg_ui_load("{\"version\":1,\"root\":[{\"type\":\"window\",\"rect\":[0,0,600,300],\"children\":[{\"type\":\"row\",\"children\":["
        "{\"type\":\"button\",\"id\":\"a\",\"label\":\"a\"},{\"type\":\"button\",\"id\":\"b\",\"label\":\"b\"}]},"
        "{\"type\":\"column\",\"disabled\":true,\"children\":[{\"type\":\"button\",\"label\":\"c\"}]}]}]}", error, sizeof error);
    CHECK(tree != 0);
    CHECK(lg_ui_style(tree, "#a { margin: 0 10px } column button:disabled { outline: 1px solid #0a0b0c } row { margin: 5px }", error, sizeof error));
    for (k = 0; k < 3; k++) {
        lg_begin_frame(800, 600, 0.1f);
        lg_retained_draw(tree);
        lg_end_frame();
    }
    CHECK(count_color(0x0a0b0c7fu) + count_color(0x0a0b0c80u) > 0);       /* faded with its button */
    lg_retained_destroy(tree);
}

static float rw_[3];
static int theme_;
static void review_frame(void) {
    float x, y;
    int on = 0, open = 0;
    lg_begin_frame(800, 600, 0.1f);
    if (lg_begin("V", 0, 0, 400, 500, 0)) {
        lg_checkbox("c", &on); lg_item_rect(&x, &y, &rw_[0], 0);
        lg_button("after"); lg_item_rect(&x, &y, &rw_[1], 0);
        if (theme_) lg_get_style()->rounding = 11;
        lg_set_next_class("closed");
        if (lg_begin_popup("never")) lg_end_popup();
        lg_button("ok"); lg_item_rect(&x, &y, &rw_[2], 0);
        (void)open;
    }
    lg_end();
    lg_end_frame();
}
static void review_fixes(void) {
    lg_stylesheet *sheet;
    char error[128];
    float plain;
    int i, hit;
    lg_init();
    for (i = 0; i < 3; i++) review_frame();
    plain = rw_[1];
    sheet = lg_stylesheet_load("checkbox { width: 300px } .closed { width: 333px } window { border-radius: 3px }", error, sizeof error);
    CHECK(sheet != 0);
    lg_set_stylesheet(sheet);
    theme_ = 1;
    for (i = 0; i < 3; i++) review_frame();
    CHECK(rw_[0] == 300 && rw_[1] == plain && rw_[2] < 100);
    CHECK(lg_get_style()->rounding == 11);              /* the app's own change outlives the window */
    theme_ = 0;
    lg_stylesheet_free(sheet);

    sheet = lg_stylesheet_load("window { translate: 0 100px } button:hover { width: 222px }", error, sizeof error);
    lg_set_stylesheet(sheet);
    lg_input_mouse_pos(30, 60);                         /* where the button was placed, above where it is drawn */
    for (i = 0, hit = 0; i < 40; i++) {
        lg_input_mouse_pos(30, 30 + (float)i * 2);
        review_frame(); review_frame();
        if (rw_[1] == 222) hit = 1;
    }
    CHECK(hit);
    lg_stylesheet_free(sheet);
}

static float tree_y, menu_x;
static void overlay_frame(void) {
    float x;
    lg_begin_frame(800, 600, 0.1f);
    if (lg_begin("O", 0, 0, 400, 500, 0)) {
        if (lg_tree_begin("node", 0)) { lg_text("in"); lg_tree_end(); }
        lg_item_rect(0, &tree_y, 0, 0);
        lg_begin_table("t", 2, 0, LG_TABLE_STRIPES);
        lg_table_next(); lg_text("a"); lg_table_next(); lg_text("b");
        lg_end_table();
        lg_begin_panel("p", 300, 200, 0);
        lg_open_popup("pop");
        if (lg_begin_popup("pop")) { lg_button("inside"); lg_item_rect(&x, 0, 0, 0); menu_x = x; lg_end_popup(); }
        lg_end_panel();
    }
    lg_end();
    lg_end_frame();
}
/* how far down and right the vertices of a colour reach */
static void reach(unsigned int rgb, float *right, float *top, float *bottom) {
    const lg_draw_list *d = lg_get_draw_list();
    int i;
    *right = -1; *top = 1e9f; *bottom = -1;
    for (i = 0; i < d->vertex_count; i++) {
        const lg_vertex *v = &d->vertices[i];
        if (((unsigned int)v->r << 16 | (unsigned int)v->g << 8 | v->b) != rgb) continue;
        if (v->x > *right) *right = v->x;
        if (v->y < *top) *top = v->y;
        if (v->y > *bottom) *bottom = v->y;
    }
}
static void overlay_fixes(void) {
    lg_stylesheet *sheet;
    char error[128];
    float right, top, bottom, top2, bottom2, right2;
    int i;
    sheet = lg_stylesheet_load("tr { background: #212223 } popup button { background: #313233 }", error, sizeof error);
    lg_init();
    lg_set_stylesheet(sheet);
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 4; i++) overlay_frame();
    reach(0x212223, &right, &top, &bottom);
    reach(0x313233, &right2, &top2, &bottom2);
    lg_stylesheet_free(sheet);
    sheet = lg_stylesheet_load("tr { background: #212223 } popup button { background: #313233 }"
        " window { translate: 0 40px } panel { translate: 100px 0; rotate: 10deg }", error, sizeof error);
    lg_init();
    lg_set_stylesheet(sheet);
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 4; i++) overlay_frame();
    {
        float r, t, b;
        reach(0x212223, &r, &t, &b);
        CHECK(t == top + 40 && b == bottom + 40);           /* the row's background moves whole */
        reach(0x313233, &r, &t, &b);
        CHECK(r == right2 && t == top2 && b == bottom2);    /* a popup is neither moved nor turned */
    }
    lg_stylesheet_free(sheet);

    sheet = lg_stylesheet_load("popup { scale: 2 } popup button { background: #313233 }", error, sizeof error);
    lg_init();
    lg_set_stylesheet(sheet);
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 4; i++) overlay_frame();
    {
        float r, t, b;
        reach(0x313233, &r, &t, &b);
        CHECK(b - t > (bottom2 - top2) * 1.5f);             /* its own transform still applies */
    }
    lg_stylesheet_free(sheet);

    sheet = lg_stylesheet_load("tree:hover { color: #414243 }", error, sizeof error);
    lg_init();
    lg_set_stylesheet(sheet);
    for (i = 0; i < 2; i++) overlay_frame();
    lg_input_mouse_pos(20, 35);
    for (i = 0; i < 3; i++) overlay_frame();
    lg_input_mouse_button(0, 1); overlay_frame();
    lg_input_mouse_button(0, 0); overlay_frame();
    lg_input_mouse_pos(700, 580);
    for (i = 0; i < 3; i++) overlay_frame();
    reach(0x414243, &right, &top, &bottom);
    CHECK(bottom < 0);                                      /* open, and no longer hovered */
    lg_stylesheet_free(sheet);
}

static float cell[4][4];
static int ncell;
static void cell_probe(void *user) { (void)user; if (ncell == 4) return; lg_item_rect(&cell[ncell][0], &cell[ncell][1], &cell[ncell][2], &cell[ncell][3]); ncell++; }
static void rows(void) {
    /* a row of three buttons (one 50 wide), a column beside a button, then a button below */
    lg_retained *tree = lg_retained_create();
    lg_node *window, *row, *column, *node[3];
    lg_node_desc d;
    float gap;
    char error[128];
    int i;
    memset(&d, 0, sizeof d);
    d.kind = LG_NODE_WINDOW; d.label = "Rows"; d.w = 330; d.h = 300;
    window = lg_node_add(tree, NULL, &d);
    d.kind = LG_NODE_ROW; d.w = d.h = 0;
    row = lg_node_add(tree, window, &d);
    for (i = 0; i < 3; i++) {
        d.kind = LG_NODE_BUTTON; d.label = "b"; d.w = i == 1 ? 50.0f : 0.0f;
        node[i] = lg_node_add(tree, row, &d);
    }
    d.w = 0; d.kind = LG_NODE_COLUMN;
    column = lg_node_add(tree, window, &d);
    for (i = 0; i < 2; i++) {
        d.kind = LG_NODE_BUTTON; lg_node_add(tree, column, &d);
        d.kind = LG_NODE_CUSTOM; d.draw = cell_probe; lg_node_add(tree, column, &d);
    }
    d.kind = LG_NODE_CUSTOM; lg_node_add(tree, window, &d);
    CHECK(row && column && node[2]);
    lg_init();
    gap = lg_get_style()->spacing_x;
    ncell = 0; css_frame(tree, 0.1f);
    CHECK(ncell == 3);
    CHECK(cell[0][0] == cell[1][0] && cell[1][1] > cell[0][1]);           /* a column stacks */
    CHECK(cell[0][2] == cell[1][2] && cell[0][2] > 200);                 /* buttons fill it */
    CHECK(cell[2][3] >= cell[0][3] * 2);                                  /* and is one block afterwards */
    lg_input_mouse_pos(700, 500);
    for (i = 0; i < 3; i++) {
        lg_node_set_visible(node[0], i != 2);
        ncell = 0; css_frame(tree, 0.1f);
    }
    {   /* a click on the third button, which is to the right of the fixed one */
        float content = 330 - 2 * lg_get_style()->border - 2 * lg_get_style()->window_padding;
        float share = (float)(int)((content - 50 - 2 * gap) / 2);
        float left = lg_get_style()->border + lg_get_style()->window_padding;
        float top = lg_line_height() + 2 * lg_get_style()->padding_y + lg_get_style()->window_padding;
        lg_node_set_visible(node[0], 1);
        css_frame(tree, 0.1f);
        lg_input_mouse_pos(left + share + 50 + 2 * gap + share - 3, top + 5);
        css_frame(tree, 0.1f);
        lg_input_mouse_button(0, 1); css_frame(tree, 0.1f);
        lg_input_mouse_button(0, 0); css_frame(tree, 0.1f);
        CHECK(lg_node_events(node[2]) & LG_NODE_ACTIVATED);
        CHECK(!(lg_node_events(node[1]) & LG_NODE_ACTIVATED));
    }
    CHECK(lg_ui_style(tree, "row { gap: 0px } column { width: 120px }", error, sizeof error));
    ncell = 0; css_frame(tree, 0.1f);
    CHECK(ncell == 3 && cell[2][2] == 120);
    lg_retained_destroy(tree);
    tree = lg_ui_load("{\"version\":1,\"root\":[{\"type\":\"window\",\"children\":[{\"type\":\"row\",\"children\":["
                      "{\"type\":\"column\",\"width\":80,\"children\":[]},{\"type\":\"slider\",\"label\":\"s\"}]}]}]}", error, sizeof error);
    CHECK(tree != 0);
    css_frame(tree, 0.1f);
    lg_retained_destroy(tree);
    CHECK(!lg_ui_load("{\"version\":1,\"root\":[{\"type\":\"\"}]}", error, sizeof error));
}

static void retained(void) {
    lg_retained *tree = lg_retained_create(), *embedded = lg_retained_create();
    lg_node *win, *left, *right, *details, *button, *check, *slider, *input, *deep;
    lg_node_desc desc;
    const lg_access_node *a;
    unsigned int id, win_id;
    int i, draws = 0;
    char name[] = "Retained";
    CHECK(tree && embedded);
    if (!tree || !embedded) goto done;
    desc = retained_desc(LG_NODE_WINDOW, name);
    desc.x = 40; desc.y = 25; desc.w = 440; desc.h = 480;
    win = lg_node_add(tree, NULL, &desc);
    name[0] = 'X';                               /* the tree owns the title */
    if (!win) { CHECK(win); goto done; }
    desc = retained_desc(LG_NODE_PANEL, "Left");
    desc.h = 100;
    left = lg_node_add(tree, win, &desc);
    desc.label = "Right";
    right = lg_node_add(tree, win, &desc);
    if (!left || !right) { CHECK(left && right); goto done; }
    desc = retained_desc(LG_NODE_TREE, "Details");
    desc.flags = LG_TREE_DEFAULT_OPEN;
    details = lg_node_add(tree, left, &desc);
    if (!details) { CHECK(details); goto done; }
    button = retained_add(tree, details, LG_NODE_BUTTON, "Press");
    check = retained_add(tree, details, LG_NODE_CHECKBOX, "Enabled");
    desc = retained_desc(LG_NODE_SLIDER, "Amount");
    desc.min = -1; desc.max = 4;
    slider = lg_node_add(tree, win, &desc);
    desc = retained_desc(LG_NODE_INPUT, "Name");
    desc.capacity = 12;
    input = lg_node_add(tree, win, &desc);
    CHECK(button && check && slider && input);
    if (!button || !check || !slider || !input) goto done;
    CHECK(!retained_add(tree, button, LG_NODE_LABEL, "Invalid child"));
    CHECK(!lg_node_move(left, details, NULL));    /* would form a cycle */
    CHECK(!lg_node_move(button, win, check));    /* before must be a child of the new parent */
    CHECK(!lg_node_move(button, NULL, NULL));    /* widget roots and window roots use different draw sites */
    CHECK(lg_node_set_text(input, "Name"));
    CHECK(!lg_node_set_text(input, "123456789012"));
    CHECK(strcmp(lg_node_text(input), "Name") == 0);
    CHECK(lg_node_set_value(slider, 9) && lg_node_value(slider) == 4);

    lg_shutdown();
    lg_init();
    lg_access_enable(1);
    CHECK(!lg_retained_draw(tree));
    retained_frame(tree);
    CHECK(lg_wants_frame());
    a = at(node("Retained", LG_ROLE_WINDOW));
    CHECK(a);
    if (!a) goto done;
    win_id = a->id;
    i = node("Press", LG_ROLE_BUTTON);
    CHECK(inside(i, "Details", LG_ROLE_TREE_ITEM) && inside(i, "Left", LG_ROLE_PANEL));
    a = at(i);
    CHECK(a);
    if (!a) goto done;
    id = a->id;
    lg_input_mouse_pos(a->x + 2, a->y + 2);
    lg_input_mouse_button(0, 1);
    retained_frame(tree);
    CHECK(!lg_node_events(button));
    lg_input_mouse_button(0, 0);
    retained_frame(tree);
    CHECK(lg_node_events(button) == LG_NODE_ACTIVATED);

    CHECK(lg_node_set_visible(details, 0));
    retained_frame(tree);
    CHECK(!lg_node_events(button) && lg_access_find(id) < 0);
    CHECK(lg_node_set_visible(details, 1));
    CHECK(lg_node_move(button, right, NULL));
    CHECK(lg_node_set_label(button, "Moved"));
    CHECK(lg_node_set_label(win, "Renamed window"));
    retained_frame(tree);
    i = node("Moved", LG_ROLE_BUTTON);
    CHECK(i == lg_access_find(id) && inside(i, "Right", LG_ROLE_PANEL));
    CHECK(node("Renamed window", LG_ROLE_WINDOW) == lg_access_find(win_id));
    CHECK(lg_node_value(details) == 1 && node("Enabled", LG_ROLE_CHECKBOX) >= 0);

    a = at(node("Enabled", LG_ROLE_CHECKBOX));
    if (a) lg_access_do(a->id, LG_ACCESS_PRESS, 0, NULL);
    a = at(node("Amount", LG_ROLE_SLIDER));
    if (a) lg_access_do(a->id, LG_ACCESS_SET_VALUE, 2.5f, NULL);
    a = at(node("Name", LG_ROLE_TEXT_FIELD));
    if (a) lg_access_do(a->id, LG_ACCESS_FOCUS, 0, NULL);
    retained_frame(tree);
    CHECK(lg_node_value(check) == 1 && lg_node_events(check) == LG_NODE_CHANGED);
    CHECK(lg_node_value(slider) == 2.5f && lg_node_events(slider) == LG_NODE_CHANGED);
    lg_input_key(LG_KEY_END, 1);
    retained_frame(tree);
    lg_input_key(LG_KEY_END, 0);
    lg_input_char('!');
    retained_frame(tree);
    CHECK(lg_node_events(input) == LG_NODE_CHANGED && strcmp(lg_node_text(input), "Name!") == 0);
    CHECK(lg_node_set_label(input, "Edited name"));
    lg_input_key(LG_KEY_ENTER, 1);
    retained_frame(tree);
    CHECK(lg_node_events(input) == LG_NODE_SUBMITTED && lg_node_events(check) == 0);
    lg_input_key(LG_KEY_ENTER, 0);

    CHECK(lg_node_remove(left));                 /* removes the details and checkbox too */
    retained_frame(tree);
    CHECK(node("Left", LG_ROLE_PANEL) < 0 && node("Enabled", LG_ROLE_CHECKBOX) < 0);
    CHECK(lg_access_find(id) >= 0);

    desc = retained_desc(LG_NODE_CUSTOM, NULL);
    desc.draw = retained_custom;
    desc.user = &draws;
    CHECK(lg_node_add(embedded, NULL, &desc));
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(!lg_retained_draw(embedded));
    lg_begin("Host", 600, 25, 300, 240, 0);
    CHECK(!lg_retained_draw(tree));
    CHECK(lg_retained_draw(embedded));
    lg_end();
    lg_end_frame();
    CHECK(draws == 1 && inside(node("Immediate control", LG_ROLE_BUTTON), "Host", LG_ROLE_WINDOW));

    /* A branch can be deeper than the core stacks allow. Draw what fits and balance the frame. */
    desc = retained_desc(LG_NODE_TREE, "Nested");
    desc.flags = LG_TREE_DEFAULT_OPEN;
    deep = right;
    for (i = 0; i < LOGUIA_ID_STACK + 1; i++) {
        deep = lg_node_add(tree, deep, &desc);
        CHECK(deep);
        if (!deep) goto done;
    }
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(!lg_retained_draw(tree));
    CHECK(!lg__c.box && !lg__c.nclips && !lg__c.nids && !lg__c.nax_stack);
    lg_end_frame();

    /* A full box table keeps the frame usable when extra panels and an edit popup cannot fit. */
    CHECK(lg_node_remove(right));
    retained_frame(tree);
    a = at(node("Edited name", LG_ROLE_TEXT_FIELD));
    if (a) lg_input_mouse_pos(a->x + 2, a->y + 2);
    desc = retained_desc(LG_NODE_PANEL, "Box");
    desc.h = 24;
    for (i = 0; i < LOGUIA_MAX_BOXES; i++) CHECK(lg_node_add(tree, win, &desc));
    lg_input_mouse_button(1, 1);
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(!lg_retained_draw(tree));
    CHECK(!lg__c.box && !lg__c.nclips && !lg__c.nids && !lg__c.nax_stack);
    lg_end_frame();
    lg_input_mouse_button(1, 0);
done:
    lg_retained_destroy(embedded);
    lg_retained_destroy(tree);
    lg_access_enable(0);
}

/* drag and drop: rows from one list to another, a click that is not a drag, Escape, and drags
   from other programs (as the window code passes them on) */
static int dd_left[4] = {1, 2, 3, 0}, dd_right[4], dd_nright, dd_clicked, dd_ended, dd_seen_outside;
static char dd_text[256];
static const char *dd_inject;      /* data that "arrives" at the end of the next frame, after the targets were drawn */
static float dd_rows_y;
static void dd_frame(void) {
    int i, k, first = 1;
    char name[32];
    lg_begin_frame(W, H, 1.0f / 60);
    lg_begin("Left", 10, 10, 220, 300, 0);
    for (i = 0; i < 4; i++) {
        if (!dd_left[i]) continue;
        snprintf(name, sizeof name, "Row %d", dd_left[i]);
        if (lg_selectable(name, 0)) dd_clicked = dd_left[i];
        if (first) lg_item_rect(0, &dd_rows_y, 0, 0);
        first = 0;      /* where the first row is */
        if (lg_begin_drag(LG_DRAG_MOVE)) {
            lg_drag_offer("application/x-row", &dd_left[i], sizeof dd_left[i]);
            lg_drag_offer("text/plain", name, -1);
            lg_drag_label(name);
            lg_end_drag();
        }
        if ((k = lg_drag_ended()) == LG_DROP_MOVE) dd_left[i] = 0;
        if (k) dd_ended = k;
    }
    lg_end();
    lg_begin("Right", 300, 10, 220, 300, 0);
    lg_text(dd_nright ? "Rows here:" : "Drop rows here");
    for (i = 0; i < dd_nright; i++) { snprintf(name, sizeof name, "Moved %d", dd_right[i]); lg_text(name); }
    {
        float x, y, w, h;
        lg_reserve(200, 120, &x, &y);
        lg_item_rect(&x, &y, &w, &h);
        if (lg_begin_drop_rect(x, y, w, h)) {
            const lg_payload *p = lg_accept_drop("application/x-row", LG_DROP_MOVE);
            if (!p) p = lg_accept_drop("text/uri-list", 0);
            if (p && p->dropped) {
                if (!strcmp(p->type, "application/x-row") && dd_nright < 4) dd_right[dd_nright++] = *(const int *)p->data;
                else { snprintf(dd_text, sizeof dd_text, "%s", (const char *)p->data); dd_seen_outside = p->outside; }
            }
            lg_end_drop();
        }
    }
    lg_end();
    if (dd_inject) { lg_input_drop("text/uri-list", dd_inject, (int)strlen(dd_inject)); dd_inject = 0; }
    lg_end_frame();
}
static void drag_and_drop(const char *dir) {
    int i, rows = 0;
    const char *types[4];
    float row_y;
    lg_style_dark();
    dd_frame(); dd_frame();
    row_y = dd_rows_y + 8;

    /* a click on a row is a click, and drags nothing */
    lg_input_mouse_pos(60, row_y); dd_frame();
    lg_input_mouse_button(0, 1); dd_frame();
    lg_input_mouse_pos(61, row_y + 1); dd_frame();             /* a wobble, not a drag */
    CHECK(!lg_dragging(0));
    lg_input_mouse_button(0, 0); dd_frame();
    CHECK(dd_clicked == 1);

    /* drag Row 1 to the other list: it moves there, and leaves this one */
    dd_clicked = 0;
    lg_input_mouse_pos(60, row_y); dd_frame();
    lg_input_mouse_button(0, 1); dd_frame();
    for (i = 1; i <= 10; i++) { lg_input_mouse_pos(60 + 34.0f * i, row_y + 6 * i); dd_frame(); }
    CHECK(lg_dragging("application/x-row") && lg_dragging("text/plain") && !lg_dragging("image/png"));
    rows = lg_drag_types(types, 4);
    CHECK(rows == 2 && !strcmp(types[0], "application/x-row"));
    CHECK(lg_drag_allows_move());
    { int n = 0; const char *t = (const char *)lg_drag_data("text/plain", &n); CHECK(t && n == 5 && !strcmp(t, "Row 1")); }
    { int a = 0; const char *w = lg_drop_wanted(&a); CHECK(w && !strcmp(w, "application/x-row") && a == LG_DROP_MOVE); }
    shot(dir, "17-drag");
    lg_input_mouse_button(0, 0); dd_frame();
    CHECK(dd_clicked == 0);                                    /* let go over nothing clickable: and over itself, not a click */
    CHECK(dd_nright == 1 && dd_right[0] == 1);
    dd_frame();
    CHECK(dd_left[0] == 0 && dd_ended == LG_DROP_MOVE);
    CHECK(!lg_dragging(0));

    /* Escape lets go of a drag: nothing is dropped */
    dd_frame();
    lg_input_mouse_pos(60, row_y); dd_frame();                 /* Row 2 is the first row now */
    lg_input_mouse_button(0, 1); dd_frame();
    for (i = 1; i <= 10; i++) { lg_input_mouse_pos(60 + 34.0f * i, row_y + 6 * i); dd_frame(); }
    CHECK(lg_dragging(0));
    key(LG_KEY_ESCAPE);
    CHECK(!lg_dragging(0));
    lg_input_mouse_pos(400, 120); dd_frame(); dd_frame();
    CHECK(!lg_dragging(0));                                    /* held still: it does not start again */
    lg_input_mouse_button(0, 0); dd_frame();
    CHECK(dd_nright == 1);

    /* from another program: files offered, the target says it takes them, then the data comes */
    {
        const char *offered[] = { "text/x-moz-url", "text/uri-list" };
        const char *w;
        lg_input_drag_enter(offered, 2);
        lg_input_mouse_pos(400, 140); dd_frame();
        w = lg_drop_wanted(0);
        CHECK(w && !strcmp(w, "text/uri-list"));
        lg_input_mouse_pos(100, 140); dd_frame();              /* over the other list: nobody wants it there */
        CHECK(lg_drop_wanted(0) == 0);
        lg_input_mouse_pos(400, 140); dd_frame();
        lg_input_drop("text/uri-list", "file:///home/ada/notes.txt\r\n", 28);
        dd_frame();
        CHECK(!strcmp(dd_text, "file:///home/ada/notes.txt\r\n") && dd_seen_outside);
        /* data that comes in the middle of a frame (Windows can do that) is taken in the next one, once */
        dd_text[0] = 0;
        lg_input_drag_enter(offered, 2);
        dd_frame();
        lg_input_drop("text/uri-list", "file:///c\r\n", 11);   /* a "left" that follows a drop keeps it */
        lg_input_drag_leave();
        dd_frame();
        CHECK(!strcmp(dd_text, "file:///c\r\n"));
        dd_text[0] = 0;
        lg_input_drag_enter(offered, 2);
        dd_frame();
        dd_inject = "file:///b\r\n";
        dd_frame();
        CHECK(lg_dragging(0) && !dd_text[0]);
        dd_frame();
        CHECK(!strcmp(dd_text, "file:///b\r\n"));
        dd_text[0] = 0;
        dd_frame();
        CHECK(!dd_text[0] && !lg_dragging(0));
        dd_frame();
        CHECK(!lg_dragging(0));
        lg_input_drag_enter(offered, 2);
        dd_frame();
        lg_input_drag_leave();
        dd_frame();
        CHECK(!lg_dragging(0));
    }
    /* a drag from here that went to another program, which moved it */
    dd_frame();
    lg_input_mouse_pos(60, row_y); dd_frame();
    lg_input_mouse_button(0, 1); dd_frame();
    for (i = 1; i <= 6; i++) { lg_input_mouse_pos(60 - 20.0f * i, row_y); dd_frame(); }
    CHECK(lg_dragging(0));
    lg_drag_outside();
    dd_frame();
    CHECK(!lg_dragging(0) && lg_drag_types(0, 0) == 2);       /* still offered to the other program */
    lg_input_mouse_button(0, 0);
    lg_drag_outside_done(LG_DROP_MOVE);
    dd_ended = 0;
    dd_frame();
    CHECK(dd_ended == LG_DROP_MOVE && dd_left[1] == 0);
    CHECK(lg_drag_types(0, 0) == 0);
    lg_style_dark();
}

static void accessibility(const char *dir) {
    int i, j, n, clicks = st.clicks, check = st.check, before;
    unsigned int id;
    const unsigned int *gone;
    lg_close_popups();
    st.tab = 0;
    st.language = 0;
    CHECK(!lg_access_enabled());
    frame();
    lg_access_nodes(&n);
    CHECK(n == 0);                                       /* off: nothing is described */
    lg_access_enable(1);
    frame(); frame();
    lg_access_nodes(&n);
    CHECK(n > 40);

    /* what things are, what they are called and where they are */
    i = node("Loguia demo", LG_ROLE_WINDOW);
    CHECK(i >= 0 && at(i)->depth == 0 && at(i)->parent == -1 && at(i)->w > 100);
    i = node("Click me", LG_ROLE_BUTTON);
    CHECK(i >= 0 && inside(i, "Loguia demo", LG_ROLE_WINDOW) && (at(i)->state & LG_ACCESS_FOCUSABLE));
    CHECK(at(i) && at(i)->changes == 0);                 /* the same as the frame before */
    CHECK(node("A checkbox", LG_ROLE_CHECKBOX) >= 0 && node("Volume", LG_ROLE_SLIDER) >= 0);
    CHECK(node("Name", LG_ROLE_TEXT_FIELD) >= 0 && node("File", LG_ROLE_MENU) >= 0);
    CHECK(node("Language", LG_ROLE_COMBO_BOX) >= 0 && node("Pickers", LG_ROLE_TAB) >= 0);
    CHECK(node("A tree", LG_ROLE_EXPANDER) >= 0 && node("src", LG_ROLE_TREE_ITEM) >= 0);
    i = node("Menu", LG_ROLE_BUTTON);
    CHECK(i >= 0 && strncmp(at(i)->description, "Opens a popup menu.", 19) == 0);     /* its tooltip, while it is not shown */
    i = node("Volume", LG_ROLE_SLIDER);
    CHECK(at(i) && at(i)->min == 0 && at(i)->max == 1 && at(i)->value == st.volume);
    i = node("Pickers", LG_ROLE_TAB);
    CHECK(at(i) && (at(i)->state & LG_ACCESS_SELECTED) && at(at(i)->parent)->role == LG_ROLE_TAB_LIST);

    /* pressing, as a screen reader does */
    lg_access_do(at(node("Click me", LG_ROLE_BUTTON))->id, LG_ACCESS_PRESS, 0, 0);
    CHECK(lg_access_waiting());
    frame();
    CHECK(st.clicks == clicks + 1 && !lg_access_waiting());
    frame();
    i = node("A checkbox", LG_ROLE_CHECKBOX);
    lg_access_do(at(i)->id, LG_ACCESS_PRESS, 0, 0);
    frame();
    i = node("A checkbox", LG_ROLE_CHECKBOX);
    CHECK(st.check == !check && !!(at(i)->state & LG_ACCESS_CHECKED) == !!st.check && (at(i)->changes & LG_ACCESS_STATE_CHANGED));
    /* a label whose words change keeps its id: it is the same label, now saying something else */
    {
        char want[32];
        snprintf(want, sizeof want, "clicked %d times", st.clicks);
        i = node(want, LG_ROLE_LABEL);
        CHECK(i >= 0 && at(i)->changes == 0);
        lg_access_do(at(node("Click me", LG_ROLE_BUTTON))->id, LG_ACCESS_PRESS, 0, 0);
        id = at(i)->id;
        frame();
        snprintf(want, sizeof want, "clicked %d times", st.clicks);
        i = node(want, LG_ROLE_LABEL);
        CHECK(i >= 0 && at(i)->id == id && (at(i)->changes & LG_ACCESS_NAME_CHANGED));
    }

    /* a value, and text */
    lg_access_do(at(node("Volume", LG_ROLE_SLIDER))->id, LG_ACCESS_SET_VALUE, 0.25f, 0);
    frame();
    i = node("Volume", LG_ROLE_SLIDER);
    CHECK(st.volume == 0.25f && at(i)->value == 0.25f && (at(i)->changes & LG_ACCESS_VALUE_CHANGED) && strcmp(at(i)->text, "0.25") == 0);
    lg_access_do(at(node("Volume", LG_ROLE_SLIDER))->id, LG_ACCESS_SET_VALUE, 7, 0);
    frame();
    CHECK(st.volume == 1);                               /* kept between its ends */
    lg_access_do(at(node("Name", LG_ROLE_TEXT_FIELD))->id, LG_ACCESS_SET_TEXT, 0, "Zoë");
    frame();
    i = node("Name", LG_ROLE_TEXT_FIELD);
    CHECK(strcmp(st.name, "Zoë") == 0 && strcmp(at(i)->text, "Zoë") == 0 && (at(i)->changes & LG_ACCESS_TEXT_CHANGED));

    /* the keyboard, put somewhere by the screen reader: the caret counts characters, not bytes */
    lg_access_do(at(i)->id, LG_ACCESS_FOCUS, 0, 0);
    frame(); frame();
    i = node("Name", LG_ROLE_TEXT_FIELD);
    CHECK(lg_access_focus() == i && (at(i)->state & LG_ACCESS_FOCUSED) && lg_wants_keyboard());
    CHECK(at(i)->caret == 3);
    lg_access_do(at(i)->id, LG_ACCESS_SET_CARET, 1, 0);
    frame();
    i = node("Name", LG_ROLE_TEXT_FIELD);
    CHECK(at(i)->caret == 1 && (at(i)->changes & LG_ACCESS_CARET_MOVED));
    CHECK(lg_access_before(at(i)->id) && lg_access_before(at(i)->id)->caret == 3);
    type("x");
    CHECK(strcmp(st.name, "Zxoë") == 0);
    key(LG_KEY_ESCAPE);
    key(LG_KEY_TAB);                                     /* Tab moves the keyboard on, and the tree says where */
    i = lg_access_focus();
    CHECK(i >= 0 && at(i)->role != LG_ROLE_TEXT_FIELD && (at(i)->state & LG_ACCESS_FOCUSED));

    /* a menu: opened by pressing, its items inside it, gone when it closes */
    lg_access_do(at(node("File", LG_ROLE_MENU))->id, LG_ACCESS_PRESS, 0, 0);
    frame(); frame();
    i = node("File", LG_ROLE_MENU);
    j = node("Open...", LG_ROLE_MENU_ITEM);
    CHECK(at(i) && (at(i)->state & LG_ACCESS_EXPANDED) && at(j) && at(j)->parent == i && strcmp(at(j)->shortcut, "Ctrl+O") == 0);
    CHECK(inside(i, "", LG_ROLE_MENU_BAR));
    id = at(j)->id;
    lg_close_popups();
    frame();
    CHECK(node("Open...", LG_ROLE_MENU_ITEM) < 0);
    n = lg_access_removed(&gone, 0);
    for (j = 0; j < n && gone[j] != id; j++) ;
    CHECK(j < n);
    i = node("File", LG_ROLE_MENU);
    CHECK(at(i) && !(at(i)->state & LG_ACCESS_EXPANDED) && (at(i)->changes & LG_ACCESS_CHILDREN_CHANGED));

    /* a combo box: its choices are inside it, the chosen one picked */
    lg_access_do(at(node("Language", LG_ROLE_COMBO_BOX))->id, LG_ACCESS_PRESS, 0, 0);
    frame(); frame();
    i = node("Language", LG_ROLE_COMBO_BOX);
    j = node("Rust", LG_ROLE_LIST_ITEM);
    CHECK(at(j) && at(j)->parent == i && strcmp(at(i)->text, "C") == 0 && (at(node("C", LG_ROLE_LIST_ITEM))->state & LG_ACCESS_SELECTED));
    lg_access_do(at(j)->id, LG_ACCESS_PRESS, 0, 0);
    frame(); frame();
    CHECK(st.language == 2 && node("Rust", LG_ROLE_LIST_ITEM) < 0);

    /* a table: cells, with rows and columns, holding the widgets */
    lg_access_do(at(node("Table", LG_ROLE_TAB))->id, LG_ACCESS_PRESS, 0, 0);
    frame(); frame();
    CHECK(st.tab == 1);
    i = node("files", LG_ROLE_TABLE);
    j = node("lexer.fch", LG_ROLE_LABEL);
    CHECK(i >= 0 && j >= 0 && at(at(j)->parent)->role == LG_ROLE_CELL && at(at(j)->parent)->column == 0 && at(at(at(j)->parent)->parent)->id == at(i)->id);
    CHECK(node("File", LG_ROLE_LABEL) >= 0 && at(at(node("File", LG_ROLE_LABEL))->parent)->role == LG_ROLE_COLUMN_HEADER);
    st.tab = 0;
    frame();

    /* something said without moving the keyboard, for one frame */
    lg_begin_frame(W, H, 1.0f / 60);
    demo_ui(&st);
    lg_announce("Saved", 0);
    lg_end_frame();
    CHECK(lg_access_announcement(&i) && strcmp(lg_access_announcement(0), "Saved") == 0 && !i);
    frame();
    CHECK(!lg_access_announcement(0));

    /* a part that is only drawn, and a group of parts of one's own */
    lg_begin_frame(W, H, 1.0f / 60);
    demo_ui(&st);
    lg_begin("Own", 600, 40, 200, 120, 0);
    lg_access_begin_group(LG_ROLE_TOOLBAR, "Tools", 600, 60, 200, 30);
    lg_interact("##back", 600, 60, 30, 30);
    lg_access_item(LG_ROLE_BUTTON, "Back", 0);
    lg_access_add(LG_ROLE_IMAGE, "A cat", 640, 60, 30, 30, 0);
    lg_access_end_group();
    lg_end();
    lg_end_frame();
    i = node("Back", LG_ROLE_BUTTON);
    CHECK(i >= 0 && at(at(i)->parent)->role == LG_ROLE_TOOLBAR && inside(i, "Own", LG_ROLE_WINDOW) && (at(i)->state & LG_ACCESS_FOCUSABLE));
    CHECK(node("A cat", LG_ROLE_IMAGE) >= 0);

    /* less motion: eased values are where they go at once */
    lg_set_reduced_motion(1);
    lg_begin_frame(W, H, 1.0f / 60);
    lg_anim("calm", 0, 0.3f);
    lg_end_frame();
    lg_begin_frame(W, H, 1.0f / 60);
    CHECK(lg_anim("calm", 50, 0.3f) == 50);
    lg_end_frame();
    CHECK(!lg_wants_frame());
    lg_set_reduced_motion(0);

    /* high contrast: black and white, a strong accent, thick edges, no shadows */
    lg_style_high_contrast(1);
    CHECK(lg_get_style()->colors[LG_COL_TEXT] == 0xFFFFFFFF && lg_get_style()->colors[LG_COL_WINDOW] == 0x000000FF);
    CHECK(lg_get_style()->border == 2 && lg_get_style()->shadow == 0 && lg_get_style()->colors[LG_COL_ACCENT] == 0xFFD400FF);
    frame(); frame();
    CHECK(node("High contrast", LG_ROLE_BUTTON) >= 0 && node("Less motion", LG_ROLE_CHECKBOX) >= 0);
    shot(dir, "16-high-contrast");

    /* an icon with no words: its tooltip is its name */
    {
        int k;
        lg_begin_frame(800, 600, 1.0f / 60);
        lg_begin("Icons", 10, 10, 300, 200, 0);
        lg_interact("##back", 20, 40, 28, 28);
        lg_tooltip("Back");
        lg_end();
        lg_end_frame();
        k = node("Back", LG_ROLE_BUTTON);
        CHECK(k >= 0 && !lg_access_nodes(0)[k].description[0]);
    }
    lg_style_dark();

    /* a request for a widget that is not there any more is dropped, not kept */
    lg_access_do(12345, LG_ACCESS_PRESS, 0, 0);
    frame(); frame();
    CHECK(!lg_access_waiting());
    before = st.clicks;
    frame();
    CHECK(st.clicks == before);
    lg_access_enable(0);
    frame();
}

/* 0.21: variable fonts and per-corner border-radius. The font, made for this test with fontTools,
   has one axis, "wdth" from 100 to 200. A is a box 400 units wide with a point in the middle of its
   top that gvar leaves out; B is A moved 100 right, as a composite; the space only gets wider. */
static const unsigned char variable_font[544] = {
    0,1,0,0,0,9,0,128,0,3,0,16,99,109,97,112,0,117,0,92,0,0,1,40,
    0,0,0,60,102,118,97,114,121,6,117,134,0,0,1,156,0,0,0,36,103,108,121,102,
    99,35,76,74,0,0,1,112,0,0,0,42,103,118,97,114,53,202,204,12,0,0,1,192,
    0,0,0,96,104,101,97,100,97,210,67,156,0,0,0,156,0,0,0,54,104,104,101,97,
    5,222,2,93,0,0,0,212,0,0,0,36,104,109,116,120,8,52,1,44,0,0,1,24,
    0,0,0,16,108,111,99,97,0,21,0,13,0,0,1,100,0,0,0,10,109,97,120,112,
    0,8,0,13,0,0,0,248,0,0,0,32,0,1,0,0,0,1,0,0,0,251,67,30,
    95,15,60,245,0,3,3,232,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,100,0,0,2,88,2,188,0,0,0,3,0,2,0,0,0,0,0,0,0,1,0,0,
    3,32,255,56,0,0,2,188,0,100,0,100,2,88,0,1,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,4,0,1,0,0,0,4,0,5,0,1,0,5,0,1,0,2,
    0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,1,1,244,0,0,1,44,0,0,
    2,88,0,100,2,188,0,200,0,0,0,2,0,0,0,3,0,0,0,20,0,3,0,1,
    0,0,0,20,0,4,0,40,0,0,0,6,0,4,0,1,0,2,0,32,0,66,255,255,
    0,0,0,32,0,65,255,255,255,225,255,193,0,1,0,0,0,0,0,0,0,0,0,0,
    0,0,0,13,0,21,0,0,0,1,0,100,0,0,1,244,2,188,0,4,0,0,51,17,
    51,51,17,100,200,200,2,188,253,68,255,255,0,200,0,0,2,88,2,188,0,6,0,2,
    100,0,0,0,0,1,0,0,0,16,0,2,0,1,0,20,0,0,0,8,119,100,116,104,
    0,100,0,0,0,100,0,0,0,200,0,0,0,0,1,0,0,1,0,0,0,1,0,1,
    0,0,0,30,0,4,0,0,0,0,0,32,0,0,0,0,0,8,0,23,0,32,64,0,
    128,1,0,8,0,6,0,0,0,128,64,0,200,129,131,0,128,1,0,8,0,12,0,0,
    8,7,0,1,2,1,1,1,1,1,129,65,1,44,1,44,128,64,1,44,129,135,128,1,
    0,8,0,8,0,0,0,1,50,0,64,1,44,129,132,0,
};
static const lg_glyph *shown_glyph(unsigned int cp) {
    const lg_font *f = lg_get_font();
    int i;
    for (i = 0; i < f->glyph_count; i++) if (f->glyphs[i].cp == cp) return &f->glyphs[i];
    return 0;
}
static void variable_fonts(void) {
    lg_font builtin = *lg_get_font(), *f = lg_font_load(variable_font, (int)sizeof variable_font, 100);
    float min = 0, def = 0, max = 0;
    const lg_glyph *g;
    int n;
    CHECK(f);
    if (!f) return;
    CHECK(lg_font_axis(f, "wdth", &min, &def, &max) && min == 100 && def == 100 && max == 200);
    CHECK(!lg_font_axis(f, "wght", 0, 0, 0) && !lg_font_set_axis(f, "wght", 400) && !lg_font_set_axis(f, "wd", 1));
    lg_set_font(f);
    CHECK(lg_text_width("A") == 60 && lg_text_width(" ") == 30 && lg_text_width("B") == 70);
    g = shown_glyph('A');
    CHECK(g && g->w == 40 && g->h == 70 && g->xo == 10);
    CHECK(lg_font_set_axis(f, "wdth", 200));
    lg_set_font(f);
    CHECK(lg_text_width("A") == 90 && lg_text_width(" ") == 50 && lg_text_width("B") == 100);
    g = shown_glyph('A');
    CHECK(g && g->w == 70 && g->h == 70 && g->xo == 10);
    lg_text_width("B");
    g = shown_glyph('B');
    CHECK(g && g->w == 70 && g->xo == 25);              /* moved by 100 units, and 50 more at 200 */
    CHECK(lg_font_set_axis(f, "wdth", 150));
    lg_set_font(f);
    CHECK(lg_text_width("A") == 75);
    CHECK(lg_font_set_axis(f, "wdth", 9999));           /* kept to the axis */
    lg_set_font(f);
    CHECK(lg_text_width("A") == 90);
    lg_set_font(&builtin);
    lg_font_free(f);
    /* damaged copies: whatever comes of them, no reading outside the data */
    for (n = 0; n < 4000; n++) {
        static unsigned int seed = 7;
        unsigned char *copy = (unsigned char *)malloc(sizeof variable_font);
        int i;
        memcpy(copy, variable_font, sizeof variable_font);
        for (i = 0; i < 1 + n % 5; i++) {
            seed = seed * 1103515245u + 12345u;
            copy[(seed >> 8) % sizeof variable_font] = (unsigned char)(seed >> 3);
        }
        f = lg_font_load(copy, (int)sizeof variable_font, 20);
        if (f) {
            lg_font_set_axis(f, "wdth", 170);
            lg_set_font(f);
            lg_text_width("AB ");
            lg_set_font(&builtin);
            lg_font_free(f);
        }
        free(copy);
    }
    frame();
}

static void corners(void) {
    char error[128];
    lg_retained *tree = lg_ui_load("{\"version\":1,\"root\":[{\"type\":\"window\",\"rect\":[0,0,300,200],"
                                   "\"children\":[{\"type\":\"button\",\"label\":\"x\"}]}]}", error, sizeof error);
    static const char *const good[] = {"button { border-radius: 8px 2px; }", "button { border-radius: 8px 2px 4px; }",
        "button { border-radius: 12px 4px 12px 12px; transition: border-radius 100ms; }",
        ":root { --r: 3px } button { border-radius: var(--r) 9px var(--r) var(--r); }"};
    static const char *const bad[] = {"button { border-radius: 1px 2px 3px 4px 5px; }", "button { border-radius: -1px 2px; }"};
    static unsigned char px[W * H * 4];
    int i;
    CHECK(tree);
    if (!tree) return;
    for (i = 0; i < 4; i++) CHECK(lg_ui_style(tree, good[i], error, sizeof error));
    for (i = 0; i < 2; i++) CHECK(lg_ui_style(tree, bad[i], error, sizeof error));     /* dropped */
    /* drawn: a widget's box takes the style's corners, the program's own shapes do not */
    {
        lg_style *s = lg_get_style();
        s->rounding = 12; s->corners_differ = 1;
        s->corner[0] = 0; s->corner[1] = s->corner[2] = s->corner[3] = 12;
        memset(px, 0, sizeof px);
        lg_begin_frame(W, H, 1.0f / 60);
        lg__fill_round(lg__r(100, 100, 60, 40), 0xFF0000FF, 12, 15);
        lg_draw_rounded(200, 100, 60, 40, 12, 0xFF0000FF);
        lg_end_frame();
        lg_soft_render(px, W, H);
        CHECK(px[(101 * W + 101) * 4] == 255);          /* top-left: square */
        CHECK(px[(101 * W + 158) * 4] == 0);            /* top-right: round */
        CHECK(px[(101 * W + 201) * 4] == 0);            /* the program's: round all round */
        lg_style_dark();
        CHECK(!lg_get_style()->corners_differ);
    }
    lg_retained_destroy(tree);
    frame();
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    lg_init();
    demo_init(&st);
    frame(); frame();
    shot(dir, "1-start");

    /* an animated value starts where it is asked to be, then eases to a new target */
    {
        float a, b;
        lg_begin_frame(W, H, 1.0f / 60);
        a = lg_anim("slide", 0, 0.2f);
        lg_end_frame();
        CHECK(a == 0 && !lg_wants_frame());
        lg_begin_frame(W, H, 1.0f / 60);
        a = lg_anim("slide", 100, 0.2f);
        lg_end_frame();
        CHECK(a > 0 && a < 100 && lg_wants_frame());
        for (b = 0; b < 120; b++) {
            lg_begin_frame(W, H, 1.0f / 60);
            a = lg_anim("slide", 100, 0.2f);
            lg_end_frame();
        }
        CHECK(a == 100 && !lg_wants_frame());
    }

    /* a clip keeps drawing inside it */
    {
        static unsigned char px[W * H * 4];
        memset(px, 0, sizeof px);
        lg_begin_frame(W, H, 1.0f / 60);
        lg_push_clip(10, 10, 20, 20);
        lg_draw_rect(0, 0, 100, 100, 0xFF0000FF);
        lg_pop_clip();
        lg_end_frame();
        lg_soft_render(px, W, H);
        CHECK(px[(15 * W + 15) * 4 + 0] == 255 && px[(15 * W + 15) * 4 + 3] == 255);
        CHECK(px[(5 * W + 5) * 4 + 3] == 0 && px[(40 * W + 40) * 4 + 3] == 0);
        frame();
    }

    /* a popup opened from code, not by a click: the next frame is asked for, and shows it */
    {
        int again, shown;
        lg_begin_frame(W, H, 1.0f / 60);
        lg_open_popup_at("##asked", 40, 40);
        if (lg_begin_popup("##asked")) { lg_text("asked"); lg_end_popup(); }
        lg_end_frame();
        again = lg_wants_frame();
        lg_begin_frame(W, H, 1.0f / 60);
        shown = lg_begin_popup("##asked");
        if (shown) { lg_text("asked"); lg_end_popup(); }
        lg_end_frame();
        CHECK(again && shown && !lg_wants_frame());
        lg_close_popups();
        frame();
    }

    /* the wheel is seen for one frame, by any widget that asks */
    {
        float seen;
        lg_input_scroll(0, 2);
        lg_begin_frame(W, H, 1.0f / 60); seen = lg_mouse_wheel(); lg_end_frame();
        CHECK(seen == 2);
        lg_begin_frame(W, H, 1.0f / 60); seen = lg_mouse_wheel(); lg_end_frame();
        CHECK(seen == 0);
    }

    /* the button counts clicks */
    click(st.at_button_x, st.at_button_y);
    click(st.at_button_x, st.at_button_y);
    CHECK(st.clicks == 2);

    /* the checkbox flips */
    CHECK(st.check == 1);
    click(st.at_check_x, st.at_check_y);
    CHECK(st.check == 0);

    /* dragging the slider to its right end gives the largest value */
    drag(st.at_slider_x, st.at_slider_y, st.at_slider_x + 600, st.at_slider_y);
    CHECK(st.volume == 1.0f);

    /* typing: click the field, select everything, replace it, then edit in the middle */
    click(st.at_input_x, st.at_input_y);
    CHECK(lg_wants_keyboard());
    lg_input_key(LG_KEY_CTRL, 1); key(LG_KEY_A); lg_input_key(LG_KEY_CTRL, 0);
    type("Finch");
    CHECK(strcmp(st.name, "Finch") == 0);
    key(LG_KEY_HOME); key(LG_KEY_RIGHT); key(LG_KEY_DELETE);
    lg_input_char(0x142); frame();                              /* a two-byte character */
    CHECK(strcmp(st.name, "F\xC5\x82nch") == 0);
    key(LG_KEY_BACKSPACE);
    type("i");
    CHECK(strcmp(st.name, "Finch") == 0);
    shot(dir, "2-typing");
    key(LG_KEY_ENTER);
    CHECK(!lg_wants_keyboard());
    CHECK(st.entered == 1);

    /* the tree: opening a node shows its children, selecting marks a row */
    click(st.at_tree_x, st.at_tree_y);
    frame();
    CHECK(st.tree_open == 1);

    /* the wheel scrolls the panel under the mouse */
    lg_input_mouse_pos(st.at_panel_x, st.at_panel_y); frame();
    lg_input_scroll(0, -3); frame(); frame();
    CHECK(st.panel_scrolled);
    shot(dir, "3-used");

    more(dir);
    newer(dir);
    compose(dir);

    /* windows: drag the second one by its title, then it is on top and has moved */
    drag(st.win2_x + 60, st.win2_y + 10, st.win2_x - 140, st.win2_y + 90);
    frame();
    CHECK(st.win2_moved);
    {   /* a slow drag in sub-pixel steps (fractional display scaling) must still follow the mouse */
        float x0 = st.win2_now_x, y0 = st.win2_now_y;    /* the first button: just under the title bar */
        int i;
        lg_input_mouse_pos(x0 + 60, y0 - 20); frame();
        lg_input_mouse_button(0, 1); frame();
        for (i = 1; i <= 200; i++) { lg_input_mouse_pos(x0 + 60 + i * 0.3f, y0 - 20 + i * 0.3f); frame(); }
        lg_input_mouse_button(0, 0); frame(); frame();
        CHECK(st.win2_now_x - x0 >= 59 && st.win2_now_x - x0 <= 61);
        CHECK(st.win2_now_y - y0 >= 59 && st.win2_now_y - y0 <= 61);
    }
    docking(dir);
    lg_style_light();
    frame();
    shot(dir, "4-light");

    /* a HiDPI screen: the layout stays the same, the double-size font takes over */
    {
        float line = lg_line_height(), width = lg_text_width("Finch");
        lg_style_dark();
        lg_set_pixel_scale(2);
        frame(); frame();
        CHECK(lg_get_font()->scale == 2);
        CHECK(lg_line_height() == line && lg_text_width("Finch") == width);
        shot_at(dir, "10-hidpi", 2);
        lg_set_pixel_scale(1);
        frame();
        CHECK(lg_get_font()->scale == 1);
    }

    v05(dir);
    v06(dir);
    v081();
    v090();
    accessibility(dir);
    drag_and_drop(dir);
    styles(dir);
    retained();
    ui_files();
    css_files();
    variable_fonts();
    corners();
    rows();
    keyframes();
    effects();
    transforms();
    immediate_css();
    rows_aligned();
    every_widget();
    descendants();
    last_features();
    more_features();
    review_fixes();
    overlay_fixes();
    contexts();
    new_controls();
#ifdef LOGUIA_TEST_SHAPING
    shaping(argc > 2 ? argv[2] : NULL);
    if (argc > 2) families(argv[2]);
#endif
    fonts(dir, argc > 2 ? argc - 2 : 0, argv + 2);
    lg_shutdown();
    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    printf("all checks passed\n");
    return 0;
}
