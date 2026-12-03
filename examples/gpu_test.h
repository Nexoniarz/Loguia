/* A tiny shared scene for pixel readback on the native drawing backends. */
static void gpu_scene(void *image) {
    lg_begin_frame(32, 32, 1.0f / 60);
    lg_push_clip(4, 6, 12, 8);
    lg_draw_rect(0, 0, 32, 32, 0xFF000080);
    lg_pop_clip();
    lg_draw_image(image, 20, 4, 8, 8, 0xFFFFFFFF);
    lg_draw_text(5, 15, "A", 0x00FF00FF);
    lg_end_frame();
}

static int gpu_pixels(const unsigned char *pixels, size_t pitch) {
    const unsigned char *red = pixels + 14 * pitch + 10 * 4;
    const unsigned char *clear = pixels + 4 * pitch + 10 * 4;
    const unsigned char *blue = pixels + 10 * pitch + 46 * 4;
    int x, y;
    if (red[0] < 126 || red[0] > 129 || red[1] || red[2] ||
        clear[0] || clear[1] || clear[2] || blue[0] || blue[1] || blue[2] != 255) return 0;
    for (y = 30; y < 60; y++) for (x = 10; x < 36; x++)
        if (pixels[(size_t)y * pitch + (size_t)x * 4 + 1] > 100) return 1;
    return 0;
}
