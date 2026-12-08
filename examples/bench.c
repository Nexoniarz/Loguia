/* How long a frame takes. cc -std=c99 -O2 bench.c -o bench && ./bench
   Each figure is the median of 600 frames of one window holding the given number of widgets. */
#define _POSIX_C_SOURCE 199309L
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_SOFTWARE
#include "../loguia.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}
static int order(const void *a, const void *b) { double d = *(const double *)a - *(const double *)b; return d < 0 ? -1 : d > 0; }

static void widgets(int n) {
    static int on[1000];
    static float v[1000];
    int i;
    lg_begin_frame(1280, 720, 1.0f / 60);
    if (lg_begin("Bench", 0, 0, 1280, 720, 0)) {
        for (i = 0; i < n; i++) {
            lg_push_id(i);
            switch (i % 4) {
            case 0: lg_button("Button"); break;
            case 1: lg_checkbox("Checkbox", &on[i]); break;
            case 2: lg_slider("Slider", &v[i], 0, 1); break;
            default: lg_text("A line of text"); break;
            }
            lg_pop_id();
            if (i % 8 != 7) lg_same_line();         /* a grid, so more of them are on screen */
        }
    }
    lg_end();
    lg_end_frame();
}
static void run(const char *what, int n, lg_stylesheet *sheet, int draw) {
    static unsigned char px[1280 * 720 * 4];
    static double ms[600];
    int i;
    lg_set_stylesheet(sheet);
    for (i = 0; i < 20; i++) widgets(n);
    for (i = 0; i < 600; i++) {
        double t = now();
        widgets(n);
        if (draw) lg_soft_render(px, 1280, 720);
        ms[i] = now() - t;
    }
    qsort(ms, 600, sizeof *ms, order);
    printf("| %s | %d | %.3f ms |\n", what, n, ms[300]);
    lg_set_stylesheet(0);
}
int main(void) {
    char error[200];
    lg_stylesheet *sheet = lg_stylesheet_load(
        "window { padding: 12px } button { background: #3a2d63; border-radius: 8px; transition: background 150ms }"
        " button:hover { background: #4d3b85 } slider, checkbox { background: #222 }", error, sizeof error);
    int n;
    if (!sheet) { puts(error); return 1; }
    lg_init();
    puts("| Frame | Widgets | Time |\n|---|---|---|");
    for (n = 100; n <= 1000; n *= 10) {
        run("Build the interface", n, 0, 0);
        run("Build it, styled with .css", n, sheet, 0);
        run("Build and draw 1280x720 in software", n, 0, 1);
    }
    lg_stylesheet_free(sheet);
    lg_shutdown();
    return 0;
}
