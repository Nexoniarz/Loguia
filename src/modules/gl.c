/* ======================================================================================
   LOGUIA_GL: draw with OpenGL 1.1
   ====================================================================================== */
#if defined(LOGUIA_GL_HEADER)
#include LOGUIA_GL_HEADER
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#else
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#endif

static GLuint lg__gl_font;
static const unsigned char *lg__gl_pixels;      /* the font picture that is in the texture */
static unsigned int lg__gl_version;

LGDEF void lg_gl_init(void) {
    const lg_font *f = lg_get_font();
    if (!lg__gl_font) glGenTextures(1, &lg__gl_font);
    glBindTexture(GL_TEXTURE_2D, lg__gl_font);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, f->width, f->height, 0, GL_ALPHA, GL_UNSIGNED_BYTE, f->pixels);
    lg__gl_pixels = f->pixels;
    lg__gl_version = f->version;
}
LGDEF void lg_gl_shutdown(void) {
    if (lg__gl_font) glDeleteTextures(1, &lg__gl_font);
    lg__gl_font = 0;
}
LGDEF void lg_gl_render(int fb_w, int fb_h) {
    const lg_draw_list *d = lg_get_draw_list();
    float sx, sy;
    int i;
    if (lg__c.w <= 0 || lg__c.h <= 0 || fb_w <= 0 || fb_h <= 0 || !d->cmd_count) return;
    if (lg__gl_pixels != lg__c.font.pixels || lg__gl_version != lg__c.font.version) lg_gl_init();     /* another font, or new characters in it */
    sx = (float)fb_w / lg__c.w; sy = (float)fb_h / lg__c.h;      /* screens where a point is several pixels */
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TRANSFORM_BIT | GL_SCISSOR_BIT | GL_VIEWPORT_BIT | GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glViewport(0, 0, fb_w, fb_h);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, lg__c.w, lg__c.h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING);
    glEnable(GL_BLEND); glEnable(GL_SCISSOR_TEST); glEnable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, sizeof(lg_vertex), &d->vertices->x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(lg_vertex), &d->vertices->u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(lg_vertex), &d->vertices->r);
    for (i = 0; i < d->cmd_count; i++) {
        const lg_cmd *c = &d->cmds[i];
        glScissor((GLint)(c->clip_x * sx), (GLint)((float)fb_h - (c->clip_y + c->clip_h) * sy), (GLsizei)(c->clip_w * sx + 0.5f), (GLsizei)(c->clip_h * sy + 0.5f));
        glBindTexture(GL_TEXTURE_2D, c->texture ? (GLuint)(size_t)c->texture : lg__gl_font);
        glDrawElements(GL_TRIANGLES, (GLsizei)c->index_count, GL_UNSIGNED_INT, d->indices + c->first_index);
    }
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glPopClientAttrib();
    glPopAttrib();
}
