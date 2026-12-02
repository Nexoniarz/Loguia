/* ---------------------------------------------------------------- output */

typedef struct lg_vertex { float x, y, u, v; unsigned char r, g, b, a; } lg_vertex;

/* Draw index_count indices starting at first_index, only inside the clip rectangle.
   texture is NULL for the font picture, otherwise what you gave to lg_image. */
typedef struct lg_cmd {
    float clip_x, clip_y, clip_w, clip_h;
    void *texture;
    unsigned int first_index, index_count;
} lg_cmd;

typedef struct lg_draw_list {
    const lg_vertex *vertices;  int vertex_count;
    const unsigned int *indices; int index_count;     /* triangles */
    const lg_cmd *cmds;         int cmd_count;        /* in drawing order */
} lg_draw_list;

LGDEF const lg_draw_list *lg_get_draw_list(void);     /* valid after lg_end_frame */
