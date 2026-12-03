/* Use the Objective-C runtime so the module can be compiled as C or C++. */
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <stddef.h>

#define LG__METAL_FN(result, ...) ((result (*)(id, SEL, __VA_ARGS__))objc_msgSend)
#define LG__METAL_FN0(result) ((result (*)(id, SEL))objc_msgSend)
#define LG__METAL_SEL(name) sel_registerName(name)

typedef struct { unsigned long x, y, z, width, height, depth; } lg__metal_region;   /* MTLRegion */
typedef struct { unsigned long x, y, width, height; } lg__metal_scissor;             /* MTLScissorRect */
typedef struct { double x, y, width, height, near_z, far_z; } lg__metal_viewport;     /* MTLViewport */

struct lg_metal {
    id device, pipeline, depth, atlas;
    const lg_context *context;
    const unsigned char *pixels;
    unsigned int version;
    int font_w, font_h;
};

static id lg__metal_class(const char *name) { return (id)objc_getClass(name); }
static id lg__metal_make(const char *name) {
    return LG__METAL_FN0(id)(lg__metal_class(name), LG__METAL_SEL("new"));
}
static void lg__metal_release(id object) { LG__METAL_FN0(void)(object, LG__METAL_SEL("release")); }
static void lg__metal_set(id object, const char *name, unsigned long value) {
    LG__METAL_FN(void, unsigned long)(object, LG__METAL_SEL(name), value);
}
static id lg__metal_string(const char *text) {
    return LG__METAL_FN(id, const char *)(lg__metal_class("NSString"), LG__METAL_SEL("stringWithUTF8String:"), text);
}

LGDEF void lg_metal_destroy(lg_metal *g) {
    if (!g) return;
    lg__metal_release(g->atlas);
    lg__metal_release(g->depth);
    lg__metal_release(g->pipeline);
    lg__metal_release(g->device);
    LOGUIA_FREE(g);
}

LGDEF lg_metal *lg_metal_create(void *device, lg_metal_target target) {
    static const char source[] =
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct Vertex { packed_float2 xy; packed_float2 uv; uchar4 color; };\n"
        "struct Varying { float4 position [[position]]; float2 uv; float4 tint; };\n"
        "vertex Varying lgVertex(uint index [[vertex_id]], const device Vertex* vertices [[buffer(0)]],\n"
        "                       constant float2& scale [[buffer(1)]]) {\n"
        "    Vertex v = vertices[index];\n"
        "    Varying out; out.position = float4(float2(v.xy) * scale * float2(1,-1) + float2(-1,1),0,1);\n"
        "    out.uv = float2(v.uv); out.tint = float4(v.color) / 255.0; return out;\n"
        "}\n"
        "fragment float4 lgFragment(Varying in [[stage_in]], texture2d<float> image [[texture(0)]],\n"
        "                           constant uint& atlas [[buffer(0)]]) {\n"
        "    constexpr sampler imageSampler(coord::normalized, address::clamp_to_edge, filter::linear);\n"
        "    float4 pixel = image.sample(imageSampler, in.uv);\n"
        "    return in.tint * (atlas ? float4(1,1,1,pixel.r) : pixel);\n"
        "}\n";
    lg_metal *g;
    id pool, descriptor, depth, colors, color, library, vertex, fragment;
    if (!device || !target.color_format) return NULL;
    g = (lg_metal *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = LG__METAL_FN0(id)((id)device, LG__METAL_SEL("retain"));
    pool = lg__metal_make("NSAutoreleasePool");
    library = LG__METAL_FN(id, id, id, id *)(g->device, LG__METAL_SEL("newLibraryWithSource:options:error:"),
                                             lg__metal_string(source), NULL, NULL);
    vertex = LG__METAL_FN(id, id)(library, LG__METAL_SEL("newFunctionWithName:"), lg__metal_string("lgVertex"));
    fragment = LG__METAL_FN(id, id)(library, LG__METAL_SEL("newFunctionWithName:"), lg__metal_string("lgFragment"));
    descriptor = lg__metal_make("MTLRenderPipelineDescriptor");
    depth = lg__metal_make("MTLDepthStencilDescriptor");
    if (descriptor && vertex && fragment && depth) {
        LG__METAL_FN(void, id)(descriptor, LG__METAL_SEL("setVertexFunction:"), vertex);
        LG__METAL_FN(void, id)(descriptor, LG__METAL_SEL("setFragmentFunction:"), fragment);
        lg__metal_set(descriptor, "setRasterSampleCount:", target.samples ? target.samples : 1);
        lg__metal_set(descriptor, "setDepthAttachmentPixelFormat:", target.depth_format);
        lg__metal_set(descriptor, "setStencilAttachmentPixelFormat:", target.stencil_format);
        colors = LG__METAL_FN0(id)(descriptor, LG__METAL_SEL("colorAttachments"));
        color = LG__METAL_FN(id, unsigned long)(colors, LG__METAL_SEL("objectAtIndexedSubscript:"), 0);
        lg__metal_set(color, "setPixelFormat:", target.color_format);
        LG__METAL_FN(void, BOOL)(color, LG__METAL_SEL("setBlendingEnabled:"), YES);
        lg__metal_set(color, "setSourceRGBBlendFactor:", 4);           /* MTLBlendFactorSourceAlpha */
        lg__metal_set(color, "setDestinationRGBBlendFactor:", 5);      /* MTLBlendFactorOneMinusSourceAlpha */
        lg__metal_set(color, "setSourceAlphaBlendFactor:", 1);          /* MTLBlendFactorOne */
        lg__metal_set(color, "setDestinationAlphaBlendFactor:", 5);
        lg__metal_set(depth, "setDepthCompareFunction:", 7);          /* MTLCompareFunctionAlways */
        g->pipeline = LG__METAL_FN(id, id, id *)(g->device, LG__METAL_SEL("newRenderPipelineStateWithDescriptor:error:"), descriptor, NULL);
        g->depth = LG__METAL_FN(id, id)(g->device, LG__METAL_SEL("newDepthStencilStateWithDescriptor:"), depth);
    }
    lg__metal_release(depth);
    lg__metal_release(descriptor);
    lg__metal_release(vertex);
    lg__metal_release(fragment);
    lg__metal_release(library);
    lg__metal_release(pool);
    if (!g->pipeline || !g->depth) { lg_metal_destroy(g); return NULL; }
    return g;
}

static int lg__metal_atlas(lg_metal *g, const lg_font *font) {
    id descriptor, atlas;
    lg__metal_region region = {0, 0, 0, (unsigned long)font->width, (unsigned long)font->height, 1};
    if (g->context == lg__current && g->pixels == font->pixels && g->version == font->version &&
        g->font_w == font->width && g->font_h == font->height) return 1;
    descriptor = LG__METAL_FN(id, unsigned long, unsigned long, unsigned long, BOOL)(
        lg__metal_class("MTLTextureDescriptor"), LG__METAL_SEL("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"),
        10 /* MTLPixelFormatR8Unorm */, region.width, region.height, NO);
    lg__metal_set(descriptor, "setUsage:", 1);                        /* MTLTextureUsageShaderRead */
    atlas = LG__METAL_FN(id, id)(g->device, LG__METAL_SEL("newTextureWithDescriptor:"), descriptor);
    if (!atlas) return 0;
    LG__METAL_FN(void, lg__metal_region, unsigned long, const void *, unsigned long)(
        atlas, LG__METAL_SEL("replaceRegion:mipmapLevel:withBytes:bytesPerRow:"), region, 0, font->pixels, region.width);
    lg__metal_release(g->atlas);
    g->atlas = atlas;
    g->context = lg__current;
    g->pixels = font->pixels;
    g->version = font->version;
    g->font_w = font->width;
    g->font_h = font->height;
    return 1;
}

LGDEF int lg_metal_render(lg_metal *g, void *render_encoder, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__metal_viewport viewport = {0, 0, (double)width, (double)height, 0, 1};
    id encoder = (id)render_encoder, pool, vertices = NULL, indices = NULL;
    float scale[2];
    int i, ok = 0;
    if (!g || !encoder || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !font->pixels || font->width < 1 || font->height < 1) return 0;
    if (!draw->cmd_count) return 1;
    pool = lg__metal_make("NSAutoreleasePool");
    if (!lg__metal_atlas(g, font)) goto done;
    vertices = LG__METAL_FN(id, const void *, unsigned long, unsigned long)(
        g->device, LG__METAL_SEL("newBufferWithBytes:length:options:"), draw->vertices,
        (unsigned long)draw->vertex_count * sizeof *draw->vertices, 0);
    indices = LG__METAL_FN(id, const void *, unsigned long, unsigned long)(
        g->device, LG__METAL_SEL("newBufferWithBytes:length:options:"), draw->indices,
        (unsigned long)draw->index_count * sizeof *draw->indices, 0);
    if (!vertices || !indices) goto done;
    scale[0] = 2.0f / lg__c.w;
    scale[1] = 2.0f / lg__c.h;
    LG__METAL_FN(void, id)(encoder, LG__METAL_SEL("setRenderPipelineState:"), g->pipeline);
    LG__METAL_FN(void, id)(encoder, LG__METAL_SEL("setDepthStencilState:"), g->depth);
    lg__metal_set(encoder, "setCullMode:", 0);                         /* MTLCullModeNone */
    lg__metal_set(encoder, "setTriangleFillMode:", 0);                 /* MTLTriangleFillModeFill */
    LG__METAL_FN(void, lg__metal_viewport)(encoder, LG__METAL_SEL("setViewport:"), viewport);
    LG__METAL_FN(void, id, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setVertexBuffer:offset:atIndex:"), vertices, 0, 0);
    LG__METAL_FN(void, const void *, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setVertexBytes:length:atIndex:"), scale, sizeof scale, 1);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        unsigned int atlas = command->texture == NULL;
        int clip[4];
        lg__metal_scissor rect;
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        rect.x = (unsigned long)clip[0]; rect.y = (unsigned long)clip[1];
        rect.width = (unsigned long)(clip[2] - clip[0]); rect.height = (unsigned long)(clip[3] - clip[1]);
        LG__METAL_FN(void, lg__metal_scissor)(encoder, LG__METAL_SEL("setScissorRect:"), rect);
        LG__METAL_FN(void, const void *, unsigned long, unsigned long)(encoder, LG__METAL_SEL("setFragmentBytes:length:atIndex:"),
                                                                       &atlas, sizeof atlas, 0);
        LG__METAL_FN(void, id, unsigned long)(encoder, LG__METAL_SEL("setFragmentTexture:atIndex:"),
                                              atlas ? g->atlas : (id)command->texture, 0);
        LG__METAL_FN(void, unsigned long, unsigned long, unsigned long, id, unsigned long)(
            encoder, LG__METAL_SEL("drawIndexedPrimitives:indexCount:indexType:indexBuffer:indexBufferOffset:"),
            3 /* MTLPrimitiveTypeTriangle */, command->index_count, 1 /* MTLIndexTypeUInt32 */, indices,
            (unsigned long)command->first_index * sizeof *draw->indices);
    }
    ok = 1;
done:
    lg__metal_release(vertices);
    lg__metal_release(indices);
    lg__metal_release(pool);
    return ok;
}
#undef LG__METAL_SEL
#undef LG__METAL_FN0
#undef LG__METAL_FN
