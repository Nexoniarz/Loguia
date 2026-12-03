/* Render a clipped rectangle on a small EGL surface, once with each shader version. */
#include <EGL/egl.h>
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_GL3
#include "../loguia.h"

static lg_gl3_proc load(const char *name) { return (lg_gl3_proc)eglGetProcAddress(name); }

static int render(EGLDisplay display, int es) {
    const EGLint config_attrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, es ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    const EGLint surface_attrs[] = {EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE};
    const EGLint core_attrs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
        EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
    const EGLint es_attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLConfig config;
    EGLint count;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    lg_gl3 *ui = NULL;
    unsigned char red[4], black[4];
    int ok = 0, viewport[4];
    void (*clear_color)(float, float, float, float) = (void (*)(float, float, float, float))load("glClearColor");
    void (*clear)(unsigned int) = (void (*)(unsigned int))load("glClear");
    void (*read)(int, int, int, int, unsigned int, unsigned int, void *) =
        (void (*)(int, int, int, int, unsigned int, unsigned int, void *))load("glReadPixels");
    if (!eglBindAPI(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API) ||
        !eglChooseConfig(display, config_attrs, &config, 1, &count) || !count) goto done;
    surface = eglCreatePbufferSurface(display, config, surface_attrs);
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, es ? es_attrs : core_attrs);
    if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT || !eglMakeCurrent(display, surface, surface, context)) goto done;
    ui = lg_gl3_create(load, es);
    if (!ui || !clear_color || !clear || !read) goto done;

    lg_begin_frame(64, 64, 0.016f);
    lg_push_clip(16, 16, 32, 32);
    lg_draw_rect(0, 0, 64, 64, 0xFF0000FF);
    lg_pop_clip();
    lg_end_frame();
    clear_color(0, 0, 0, 1);
    clear(0x00004000 /* color buffer */);
    ui->Viewport(4, 5, 50, 51);
    ui->Enable(LG__GL_DEPTH);
    lg_gl3_render(ui, 64, 64);
    ui->GetIntegerv(0x0BA2 /* viewport */, viewport);
    read(20, 43, 1, 1, 0x1908 /* RGBA */, LG__GL_UNSIGNED_BYTE, red);
    read(5, 5, 1, 1, 0x1908, LG__GL_UNSIGNED_BYTE, black);
    ok = red[0] == 255 && !red[1] && !red[2] && !black[0] && !black[1] && !black[2] &&
        viewport[0] == 4 && viewport[1] == 5 && viewport[2] == 50 && viewport[3] == 51 &&
        ui->IsEnabled(LG__GL_DEPTH) && !ui->IsEnabled(LG__GL_SCISSOR);
done:
    lg_gl3_destroy(ui);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
    if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
    if (!ok) fprintf(stderr, "%s render check failed\n", es ? "OpenGL ES" : "OpenGL core");
    return ok;
}

int main(void) {
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    int ok, es;
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, NULL, NULL)) return 1;
    lg_init();
    ok = render(display, 0);
    es = render(display, 1);
    lg_shutdown();
    eglTerminate(display);
    if (!ok || !es) return 1;
    puts("all GPU checks passed");
    return 0;
}
