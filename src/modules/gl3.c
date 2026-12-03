/* OpenGL core and OpenGL ES share the same draw path. Names are loaded by the
   host so this module works with any window system and needs no GL headers. */
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define LG__GL3_CALL __stdcall
#else
#define LG__GL3_CALL
#endif
#define LG__GL3_FUNCTIONS(F) \
    F(void, GetIntegerv, (unsigned int, int *)) \
    F(unsigned char, IsEnabled, (unsigned int)) \
    F(void, Enable, (unsigned int)) \
    F(void, Disable, (unsigned int)) \
    F(void, Viewport, (int, int, int, int)) \
    F(void, Scissor, (int, int, int, int)) \
    F(void, BlendFuncSeparate, (unsigned int, unsigned int, unsigned int, unsigned int)) \
    F(void, BlendEquationSeparate, (unsigned int, unsigned int)) \
    F(void, BindBuffer, (unsigned int, unsigned int)) \
    F(void, BufferData, (unsigned int, ptrdiff_t, const void *, unsigned int)) \
    F(void, GenBuffers, (int, unsigned int *)) \
    F(void, DeleteBuffers, (int, const unsigned int *)) \
    F(void, BindVertexArray, (unsigned int)) \
    F(void, GenVertexArrays, (int, unsigned int *)) \
    F(void, DeleteVertexArrays, (int, const unsigned int *)) \
    F(void, EnableVertexAttribArray, (unsigned int)) \
    F(void, VertexAttribPointer, (unsigned int, int, unsigned int, unsigned char, int, const void *)) \
    F(unsigned int, CreateShader, (unsigned int)) \
    F(void, ShaderSource, (unsigned int, int, const char *const *, const int *)) \
    F(void, CompileShader, (unsigned int)) \
    F(void, GetShaderiv, (unsigned int, unsigned int, int *)) \
    F(void, DeleteShader, (unsigned int)) \
    F(unsigned int, CreateProgram, (void)) \
    F(void, AttachShader, (unsigned int, unsigned int)) \
    F(void, LinkProgram, (unsigned int)) \
    F(void, GetProgramiv, (unsigned int, unsigned int, int *)) \
    F(void, DeleteProgram, (unsigned int)) \
    F(void, UseProgram, (unsigned int)) \
    F(int, GetUniformLocation, (unsigned int, const char *)) \
    F(void, Uniform2f, (int, float, float)) \
    F(void, Uniform1i, (int, int)) \
    F(void, ActiveTexture, (unsigned int)) \
    F(void, BindSampler, (unsigned int, unsigned int)) \
    F(void, BindTexture, (unsigned int, unsigned int)) \
    F(void, GenTextures, (int, unsigned int *)) \
    F(void, DeleteTextures, (int, const unsigned int *)) \
    F(void, TexParameteri, (unsigned int, unsigned int, int)) \
    F(void, TexImage2D, (unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void *)) \
    F(void, PixelStorei, (unsigned int, int)) \
    F(void, DrawElements, (unsigned int, int, unsigned int, const void *))

#define LG__GL3_TYPE(ret, name, args) typedef ret (LG__GL3_CALL *lg__gl3_##name) args;
LG__GL3_FUNCTIONS(LG__GL3_TYPE)
#undef LG__GL3_TYPE

struct lg_gl3 {
#define LG__GL3_MEMBER(ret, name, args) lg__gl3_##name name;
    LG__GL3_FUNCTIONS(LG__GL3_MEMBER)
#undef LG__GL3_MEMBER
    unsigned int program, vao, vbo, ebo, atlas, version;
    int transform, sampler, is_atlas, font_w, font_h;
    const unsigned char *pixels;
    lg_context *context;
};

enum {
    LG__GL_ARRAY = 0x8892, LG__GL_ELEMENTS = 0x8893, LG__GL_STREAM = 0x88E0,
    LG__GL_FLOAT = 0x1406, LG__GL_UNSIGNED_BYTE = 0x1401, LG__GL_UNSIGNED_INT = 0x1405,
    LG__GL_TEXTURE = 0x0DE1, LG__GL_TEXTURE0 = 0x84C0, LG__GL_RED = 0x1903, LG__GL_R8 = 0x8229,
    LG__GL_BLEND = 0x0BE2, LG__GL_SCISSOR = 0x0C11, LG__GL_DEPTH = 0x0B71, LG__GL_CULL = 0x0B44,
    LG__GL_STENCIL = 0x0B90, LG__GL_RASTER_DISCARD = 0x8C89,
    LG__GL_SRC_ALPHA = 0x0302, LG__GL_ONE_MINUS_SRC_ALPHA = 0x0303, LG__GL_ADD = 0x8006,
    LG__GL_UNPACK = 0x88EC
};

static unsigned int lg__gl3_shader(lg_gl3 *g, unsigned int type, const char *version, const char *body) {
    const char *sources[2];
    unsigned int shader = g->CreateShader(type);
    int ok = 0;
    if (!shader) return 0;
    sources[0] = version; sources[1] = body;
    g->ShaderSource(shader, 2, sources, NULL);
    g->CompileShader(shader);
    g->GetShaderiv(shader, 0x8B81 /* compile status */, &ok);
    if (!ok) { g->DeleteShader(shader); return 0; }
    return shader;
}

LGDEF void lg_gl3_destroy(lg_gl3 *g) {
    if (!g) return;
    if (g->program) g->DeleteProgram(g->program);
    if (g->vao) g->DeleteVertexArrays(1, &g->vao);
    if (g->vbo) g->DeleteBuffers(1, &g->vbo);
    if (g->ebo) g->DeleteBuffers(1, &g->ebo);
    if (g->atlas) g->DeleteTextures(1, &g->atlas);
    LOGUIA_FREE(g);
}
LGDEF lg_gl3 *lg_gl3_create(lg_gl3_load load, int embedded_gl) {
    static const char vert[] =
        "layout(location=0) in vec2 pos; layout(location=1) in vec2 uv; layout(location=2) in vec4 color;\n"
        "uniform vec2 size; out vec2 texcoord; out vec4 tint;\n"
        "void main() { texcoord=uv; tint=color; gl_Position=vec4(pos/size*vec2(2.,-2.)+vec2(-1.,1.),0.,1.); }\n";
    static const char frag[] =
        "in vec2 texcoord; in vec4 tint; out vec4 pixel; uniform sampler2D image; uniform bool atlas;\n"
        "void main() { vec4 texel=texture(image,texcoord); pixel=tint*(atlas ? vec4(1.,1.,1.,texel.r) : texel); }\n";
    const char *version = embedded_gl ? "#version 300 es\nprecision highp float;\n" : "#version 330 core\n";
    unsigned int v, f;
    int ok = 0;
    lg_gl3 *g;
    if (!load || !(g = (lg_gl3 *)LOGUIA_MALLOC(sizeof *g))) return NULL;
    memset(g, 0, sizeof *g);
#define LG__GL3_LOAD(ret, name, args) \
    g->name = (lg__gl3_##name)load("gl" #name); \
    if (!g->name) { LOGUIA_FREE(g); return NULL; }
    LG__GL3_FUNCTIONS(LG__GL3_LOAD)
#undef LG__GL3_LOAD
    v = lg__gl3_shader(g, 0x8B31, version, vert);
    f = lg__gl3_shader(g, 0x8B30, version, frag);
    if (v && f) {
        g->program = g->CreateProgram();
        if (g->program) {
            g->AttachShader(g->program, v);
            g->AttachShader(g->program, f);
            g->LinkProgram(g->program);
            g->GetProgramiv(g->program, 0x8B82 /* link status */, &ok);
        }
    }
    if (v) g->DeleteShader(v);
    if (f) g->DeleteShader(f);
    if (!ok) { lg_gl3_destroy(g); return NULL; }
    g->transform = g->GetUniformLocation(g->program, "size");
    g->sampler = g->GetUniformLocation(g->program, "image");
    g->is_atlas = g->GetUniformLocation(g->program, "atlas");
    g->GenVertexArrays(1, &g->vao);
    g->GenBuffers(1, &g->vbo);
    g->GenBuffers(1, &g->ebo);
    g->GenTextures(1, &g->atlas);
    if (!g->vao || !g->vbo || !g->ebo || !g->atlas) { lg_gl3_destroy(g); return NULL; }
    return g;
}

static void lg__gl3_atlas(lg_gl3 *g, const lg_font *f) {
    static const unsigned int unpack[] = {0x0CF5, 0x0CF2, 0x0CF3, 0x0CF4};   /* alignment, row length, skipped rows and pixels */
    int i, old[4], pbo;
    if (g->context == lg__current && f->pixels == g->pixels && f->version == g->version &&
        f->width == g->font_w && f->height == g->font_h) return;
    g->GetIntegerv(0x88EF /* unpack buffer binding */, &pbo);
    g->BindBuffer(LG__GL_UNPACK, 0);
    for (i = 0; i < 4; i++) { g->GetIntegerv(unpack[i], &old[i]); g->PixelStorei(unpack[i], i == 0 ? 1 : 0); }
    g->BindTexture(LG__GL_TEXTURE, g->atlas);
    g->TexParameteri(LG__GL_TEXTURE, 0x2801 /* min filter */, 0x2601 /* linear */);
    g->TexParameteri(LG__GL_TEXTURE, 0x2800 /* mag filter */, 0x2601);
    g->TexImage2D(LG__GL_TEXTURE, 0, LG__GL_R8, f->width, f->height, 0, LG__GL_RED, LG__GL_UNSIGNED_BYTE, f->pixels);
    for (i = 0; i < 4; i++) g->PixelStorei(unpack[i], old[i]);
    g->BindBuffer(LG__GL_UNPACK, (unsigned int)pbo);
    g->pixels = f->pixels; g->version = f->version; g->context = lg__current;
    g->font_w = f->width; g->font_h = f->height;
}

LGDEF void lg_gl3_render(lg_gl3 *g, int fw, int fh) {
    static const unsigned int caps[] = {LG__GL_BLEND, LG__GL_SCISSOR, LG__GL_DEPTH, LG__GL_CULL, LG__GL_STENCIL, LG__GL_RASTER_DISCARD};
    static const unsigned int queries[] = {0x8B8D, 0x85B5, 0x8894, 0x84E0, 0x0BA2, 0x0C10,
                                           0x80C9, 0x80C8, 0x80CB, 0x80CA, 0x8009, 0x883D};
    int state[12][4], enabled[6], texture, sampler, i;
    const lg_draw_list *d = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    float sx, sy;
    if (!g || fw < 1 || fh < 1 || fw > 1000000 || fh > 1000000 || !d->cmd_count ||
        !font->pixels || lg__c.w <= 0 || lg__c.h <= 0) return;
    sx = (float)fw / lg__c.w; sy = (float)fh / lg__c.h;
    for (i = 0; i < 12; i++) g->GetIntegerv(queries[i], state[i]);
    for (i = 0; i < 6; i++) {
        enabled[i] = g->IsEnabled(caps[i]);
        if (i < 2) g->Enable(caps[i]); else g->Disable(caps[i]);
    }
    g->ActiveTexture(LG__GL_TEXTURE0);
    g->GetIntegerv(0x8069 /* 2D texture binding */, &texture);
    g->GetIntegerv(0x8919 /* sampler binding */, &sampler);
    g->BindSampler(0, 0);
    lg__gl3_atlas(g, font);
    g->Viewport(0, 0, fw, fh);
    g->BlendEquationSeparate(LG__GL_ADD, LG__GL_ADD);
    g->BlendFuncSeparate(LG__GL_SRC_ALPHA, LG__GL_ONE_MINUS_SRC_ALPHA, 1, LG__GL_ONE_MINUS_SRC_ALPHA);
    g->UseProgram(g->program);
    g->Uniform2f(g->transform, lg__c.w, lg__c.h);
    g->Uniform1i(g->sampler, 0);
    g->BindVertexArray(g->vao);
    g->BindBuffer(LG__GL_ARRAY, g->vbo);
    g->BufferData(LG__GL_ARRAY, (ptrdiff_t)d->vertex_count * (ptrdiff_t)sizeof *d->vertices, d->vertices, LG__GL_STREAM);
    g->BindBuffer(LG__GL_ELEMENTS, g->ebo);
    g->BufferData(LG__GL_ELEMENTS, (ptrdiff_t)d->index_count * (ptrdiff_t)sizeof *d->indices, d->indices, LG__GL_STREAM);
    g->EnableVertexAttribArray(0); g->EnableVertexAttribArray(1); g->EnableVertexAttribArray(2);
    g->VertexAttribPointer(0, 2, LG__GL_FLOAT, 0, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, x));
    g->VertexAttribPointer(1, 2, LG__GL_FLOAT, 0, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, u));
    g->VertexAttribPointer(2, 4, LG__GL_UNSIGNED_BYTE, 1, sizeof(lg_vertex), (const void *)(uintptr_t)offsetof(lg_vertex, r));
    for (i = 0; i < d->cmd_count; i++) {
        const lg_cmd *c = &d->cmds[i];
        int x = (int)lg__clamp(c->clip_x * sx, 0, (float)fw), y = (int)lg__clamp(c->clip_y * sy, 0, (float)fh);
        int right = (int)lg__clamp((c->clip_x + c->clip_w) * sx + 0.999f, (float)x, (float)fw);
        int bottom = (int)lg__clamp((c->clip_y + c->clip_h) * sy + 0.999f, (float)y, (float)fh);
        if (right == x || bottom == y) continue;
        g->Scissor(x, fh - bottom, right - x, bottom - y);
        g->BindTexture(LG__GL_TEXTURE, c->texture ? (unsigned int)(uintptr_t)c->texture : g->atlas);
        g->Uniform1i(g->is_atlas, c->texture == NULL);
        g->DrawElements(4 /* triangles */, (int)c->index_count, LG__GL_UNSIGNED_INT, (const void *)((uintptr_t)c->first_index * sizeof *d->indices));
    }
    g->BindTexture(LG__GL_TEXTURE, (unsigned int)texture);
    g->BindSampler(0, (unsigned int)sampler);
    g->ActiveTexture((unsigned int)state[3][0]);
    g->BindVertexArray((unsigned int)state[1][0]);
    g->BindBuffer(LG__GL_ARRAY, (unsigned int)state[2][0]);
    g->UseProgram((unsigned int)state[0][0]);
    g->Viewport(state[4][0], state[4][1], state[4][2], state[4][3]);
    g->Scissor(state[5][0], state[5][1], state[5][2], state[5][3]);
    g->BlendFuncSeparate((unsigned int)state[6][0], (unsigned int)state[7][0], (unsigned int)state[8][0], (unsigned int)state[9][0]);
    g->BlendEquationSeparate((unsigned int)state[10][0], (unsigned int)state[11][0]);
    for (i = 0; i < 6; i++) if (enabled[i]) g->Enable(caps[i]); else g->Disable(caps[i]);
}
#undef LG__GL3_FUNCTIONS
#undef LG__GL3_CALL
