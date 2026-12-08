/* Renders the pictures in the README: a still of each theme and the frames of a short animation.
   cc -std=c99 -O2 showcase.c -o showcase && ./showcase font.ttf outdir   (run it in examples/) */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_SOFTWARE
#include "../loguia.h"
#include <stdio.h>
#include <stdlib.h>

#define W 420
#define H 440
static char name[64] = "Ada Lovelace";
static float volume = 0.62f;
static int notify = 1, vsync = 1, tab = 0;
static float spot[2][2];

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    char *t;
    size_t n;
    if (!f) { perror(path); exit(1); }
    t = calloc(1, 1 << 16);
    n = fread(t, 1, (1 << 16) - 1, f);
    t[n] = 0;
    fclose(f);
    return t;
}
static void frame(void) {
    static const char *const tabs[] = {"General", "Audio", "Network"};
    float x, y, w, h;
    lg_begin_frame(W, H, 1.0f / 25);
    if (lg_begin("Settings", 20, 20, 380, 400, 0)) {
        lg_set_next_class("heading"); lg_text("Preferences");
        lg_set_next_class("muted"); lg_text("Styled with one .css file");
        lg_tabs("tabs", tabs, 3, &tab);
        lg_input_text("Name", name, sizeof name);
        lg_slider("Volume", &volume, 0, 1);
        lg_progress(volume, 0);
        lg_toggle("Notifications", &notify);
        lg_checkbox("Vertical sync", &vsync);
        lg_separator();
        lg_set_next_class("primary"); lg_button("Save changes");
        lg_item_rect(&x, &y, &w, &h); spot[0][0] = x + w / 2; spot[0][1] = y + h / 2;
        lg_same_line();
        lg_button("Cancel");
        lg_item_rect(&x, &y, &w, &h); spot[1][0] = x + w / 2; spot[1][1] = y + h / 2;
    }
    lg_end();
    lg_end_frame();
}
static void save(const char *dir, const char *file) {
    static unsigned char px[W * 2 * H * 2 * 4];
    char path[512];
    FILE *f;
    int i;
    for (i = 0; i < W * H * 4; i++) { px[4 * i] = 46; px[4 * i + 1] = 49; px[4 * i + 2] = 58; px[4 * i + 3] = 255; }
    lg_soft_render(px, W * 2, H * 2);
    sprintf(path, "%s/%s.ppm", dir, file);
    f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", W * 2, H * 2);
    for (i = 0; i < W * H * 4; i++) fwrite(px + 4 * i, 1, 3, f);
    fclose(f);
}
int main(int argc, char **argv) {
    static const char *const themes[] = {"midnight", "paper", "neon"};
    char path[128], error[200], file[32];
    lg_font *font;
    int t, i, shot = 0;
    float mx = 400, my = 430;
    if (argc < 3) return 2;
    lg_init();
    lg_set_pixel_scale(2);
    if (!(font = lg_font_load_file(argv[1], 15))) return 1;
    lg_set_font(font);
    for (t = 0; t < 3; t++) {
        lg_stylesheet *sheet;
        sprintf(path, "themes/%s.css", themes[t]);
        if (!(sheet = lg_stylesheet_load(slurp(path), error, sizeof error))) { puts(error); return 1; }
        lg_set_stylesheet(sheet);
        lg_input_mouse_pos(mx = 400, my = 430);
        for (i = 0; i < 20; i++) frame();
        save(argv[2], themes[t]);
        volume = 0.25f; notify = 0;
        /* the animation: to Save, then Cancel, switching things on the way */
        for (i = 0; i < 45; i++) {
            const float *to = spot[i < 24 ? 0 : 1];
            mx += (to[0] - mx) * 0.18f; my += (to[1] - my) * 0.18f;
            lg_input_mouse_pos(mx, my);
            if (i == 10) notify = 1;
            if (i > 6 && volume < 0.85f) volume += 0.02f;
            if (i == 34) tab = (tab + 1) % 3;
            frame();
            sprintf(file, "frame%04d", shot++);
            save(argv[2], file);
        }
        tab = 0; volume = 0.62f; notify = 1;
        lg_set_stylesheet(0);
        lg_stylesheet_free(sheet);
    }
    return 0;
}
