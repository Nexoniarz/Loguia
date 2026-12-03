/* The host supplies the device, context and render target. */
#include <d3dcompiler.h>
#include <float.h>
#include <limits.h>
#include <stddef.h>

#if defined(__cplusplus) && !defined(CINTERFACE)
#define LG__D3D_CALL(o, method, ...) (o)->method(__VA_ARGS__)
#define LG__D3D_CALL0(o, method) (o)->method()
#else
#define LG__D3D_CALL(o, method, ...) (o)->lpVtbl->method(o, __VA_ARGS__)
#define LG__D3D_CALL0(o, method) (o)->lpVtbl->method(o)
#endif
#define LG__D3D_RELEASE(o) do { if (o) LG__D3D_CALL0(o, Release); } while (0)

struct lg_d3d11 {
    ID3D11Device *device;
    ID3D11VertexShader *vertex;
    ID3D11PixelShader *pixel;
    ID3D11InputLayout *layout;
    ID3D11Buffer *vertices, *indices, *constants;
    ID3D11ShaderResourceView *atlas;
    ID3D11SamplerState *sampler;
    ID3D11BlendState *blend;
    ID3D11DepthStencilState *depth;
    ID3D11RasterizerState *raster;
    UINT vertex_capacity, index_capacity;
    unsigned int version;
    const unsigned char *pixels;
    const lg_context *context;
    int font_w, font_h;
};

typedef struct { float scale[2]; UINT atlas, padding; } lg__d3d_constants;

LGDEF void lg_d3d11_destroy(lg_d3d11 *g) {
    if (!g) return;
    LG__D3D_RELEASE(g->raster);
    LG__D3D_RELEASE(g->depth);
    LG__D3D_RELEASE(g->blend);
    LG__D3D_RELEASE(g->sampler);
    LG__D3D_RELEASE(g->atlas);
    LG__D3D_RELEASE(g->constants);
    LG__D3D_RELEASE(g->indices);
    LG__D3D_RELEASE(g->vertices);
    LG__D3D_RELEASE(g->layout);
    LG__D3D_RELEASE(g->pixel);
    LG__D3D_RELEASE(g->vertex);
    LG__D3D_RELEASE(g->device);
    LOGUIA_FREE(g);
}

static int lg__d3d_shaders(lg_d3d11 *g) {
    static const char source[] =
        "cbuffer Draw : register(b0) { float2 scale; uint atlas; uint padding; };\n"
        "struct Vertex { float2 xy : POSITION; float2 uv : TEXCOORD; float4 tint : COLOR; };\n"
        "struct Varying { float4 position : SV_Position; float2 uv : TEXCOORD; float4 tint : COLOR; };\n"
        "Varying lgVertex(Vertex v) {\n"
        "    Varying o; o.position = float4(v.xy * scale * float2(1,-1) + float2(-1,1),0,1);\n"
        "    o.uv = v.uv; o.tint = v.tint; return o;\n"
        "}\n"
        "Texture2D image : register(t0); SamplerState imageSampler : register(s0);\n"
        "float4 lgPixel(Varying i) : SV_Target {\n"
        "    float4 pixel = image.Sample(imageSampler, i.uv);\n"
        "    return i.tint * (atlas ? float4(1,1,1,pixel.r) : pixel);\n"
        "}\n";
    const D3D11_INPUT_ELEMENT_DESC attributes[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, u), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(lg_vertex, r), D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    typedef HRESULT (WINAPI *lg__compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *,
                                           LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);
    HMODULE library = LoadLibraryW(L"d3dcompiler_47.dll");
    lg__compile compile;
    ID3DBlob *vertex = NULL, *pixel = NULL;
    int ok = 0;
    if (!library) return 0;
    compile = (lg__compile)(void (*)(void))GetProcAddress(library, "D3DCompile");
    if (compile &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgVertex", "vs_4_0", 0, 0, &vertex, NULL)) &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgPixel", "ps_4_0", 0, 0, &pixel, NULL))) {
        const void *code = LG__D3D_CALL0(vertex, GetBufferPointer);
        SIZE_T size = LG__D3D_CALL0(vertex, GetBufferSize);
        ok = SUCCEEDED(LG__D3D_CALL(g->device, CreateVertexShader, code, size, NULL, &g->vertex)) &&
             SUCCEEDED(LG__D3D_CALL(g->device, CreatePixelShader, LG__D3D_CALL0(pixel, GetBufferPointer),
                                     LG__D3D_CALL0(pixel, GetBufferSize), NULL, &g->pixel)) &&
             SUCCEEDED(LG__D3D_CALL(g->device, CreateInputLayout, attributes, 3, code, size, &g->layout));
    }
    LG__D3D_RELEASE(vertex);
    LG__D3D_RELEASE(pixel);
    FreeLibrary(library);
    return ok;
}

static int lg__d3d_buffer(lg_d3d11 *g, UINT capacity, UINT bind, ID3D11Buffer **buffer) {
    D3D11_BUFFER_DESC info;
    memset(&info, 0, sizeof info);
    info.ByteWidth = capacity;
    info.Usage = D3D11_USAGE_DYNAMIC;
    info.BindFlags = bind;
    info.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return SUCCEEDED(LG__D3D_CALL(g->device, CreateBuffer, &info, NULL, buffer));
}

LGDEF lg_d3d11 *lg_d3d11_create(ID3D11Device *device) {
    lg_d3d11 *g;
    D3D11_SAMPLER_DESC sampler;
    D3D11_BLEND_DESC blend;
    D3D11_DEPTH_STENCIL_DESC depth;
    D3D11_RASTERIZER_DESC raster;
    if (!device) return NULL;
    g = (lg_d3d11 *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = device;
    LG__D3D_CALL0(device, AddRef);
    memset(&sampler, 0, sizeof sampler);
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampler.MaxAnisotropy = 1;
    sampler.MaxLOD = FLT_MAX;
    memset(&blend, 0, sizeof blend);
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    memset(&depth, 0, sizeof depth);
    depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
    depth.FrontFace.StencilFailOp = depth.FrontFace.StencilDepthFailOp = depth.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
    depth.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
    depth.BackFace = depth.FrontFace;
    memset(&raster, 0, sizeof raster);
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = raster.ScissorEnable = raster.MultisampleEnable = TRUE;
    if (!lg__d3d_shaders(g) ||
        !lg__d3d_buffer(g, sizeof(lg__d3d_constants), D3D11_BIND_CONSTANT_BUFFER, &g->constants) ||
        FAILED(LG__D3D_CALL(device, CreateSamplerState, &sampler, &g->sampler)) ||
        FAILED(LG__D3D_CALL(device, CreateBlendState, &blend, &g->blend)) ||
        FAILED(LG__D3D_CALL(device, CreateDepthStencilState, &depth, &g->depth)) ||
        FAILED(LG__D3D_CALL(device, CreateRasterizerState, &raster, &g->raster))) {
        lg_d3d11_destroy(g);
        return NULL;
    }
    return g;
}

static int lg__d3d_atlas(lg_d3d11 *g, const lg_font *font) {
    D3D11_TEXTURE2D_DESC info;
    D3D11_SUBRESOURCE_DATA data;
    ID3D11Texture2D *image = NULL;
    ID3D11ShaderResourceView *view = NULL;
    HRESULT result;
    if (g->context == lg__current && g->pixels == font->pixels && g->version == font->version &&
        g->font_w == font->width && g->font_h == font->height) return 1;
    memset(&info, 0, sizeof info);
    info.Width = (UINT)font->width;
    info.Height = (UINT)font->height;
    info.MipLevels = info.ArraySize = info.SampleDesc.Count = 1;
    info.Format = DXGI_FORMAT_R8_UNORM;
    info.Usage = D3D11_USAGE_IMMUTABLE;
    info.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    memset(&data, 0, sizeof data);
    data.pSysMem = font->pixels;
    data.SysMemPitch = (UINT)font->width;
    if (FAILED(LG__D3D_CALL(g->device, CreateTexture2D, &info, &data, &image))) return 0;
    result = LG__D3D_CALL(g->device, CreateShaderResourceView, (ID3D11Resource *)image, NULL, &view);
    LG__D3D_RELEASE(image);
    if (FAILED(result)) return 0;
    LG__D3D_RELEASE(g->atlas);
    g->atlas = view;
    g->context = lg__current;
    g->pixels = font->pixels;
    g->version = font->version;
    g->font_w = font->width;
    g->font_h = font->height;
    return 1;
}

static int lg__d3d_resize(lg_d3d11 *g, UINT size, UINT bind, UINT *capacity, ID3D11Buffer **buffer) {
    ID3D11Buffer *replacement = NULL;
    if (size <= *capacity) return 1;
    if (size <= UINT_MAX - size / 2) size += size / 2;
    if (!lg__d3d_buffer(g, size, bind, &replacement)) return 0;
    LG__D3D_RELEASE(*buffer);
    *buffer = replacement;
    *capacity = size;
    return 1;
}

static int lg__d3d_upload(ID3D11DeviceContext *context, ID3D11Buffer *buffer, const void *bytes, size_t size) {
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(LG__D3D_CALL(context, Map, (ID3D11Resource *)buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return 0;
    memcpy(mapped.pData, bytes, size);
    LG__D3D_CALL(context, Unmap, (ID3D11Resource *)buffer, 0);
    return 1;
}

LGDEF int lg_d3d11_render(lg_d3d11 *g, ID3D11DeviceContext *context, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    D3D11_VIEWPORT viewport;
    lg__d3d_constants constants;
    ID3D11ShaderResourceView *unbound = NULL;
    UINT stride = sizeof(lg_vertex), offset = 0, vertices, indices;
    int i, mode = -1;
    if (!g || !context || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !font->pixels || font->width < 1 || font->height < 1) return 0;
    if (!draw->cmd_count) return 1;
    if ((UINT)draw->vertex_count > UINT_MAX / sizeof *draw->vertices ||
        (UINT)draw->index_count > UINT_MAX / sizeof *draw->indices) return 0;
    vertices = (UINT)draw->vertex_count * (UINT)sizeof *draw->vertices;
    indices = (UINT)draw->index_count * (UINT)sizeof *draw->indices;
    if (!lg__d3d_atlas(g, font) ||
        !lg__d3d_resize(g, vertices, D3D11_BIND_VERTEX_BUFFER, &g->vertex_capacity, &g->vertices) ||
        !lg__d3d_resize(g, indices, D3D11_BIND_INDEX_BUFFER, &g->index_capacity, &g->indices) ||
        !lg__d3d_upload(context, g->vertices, draw->vertices, vertices) ||
        !lg__d3d_upload(context, g->indices, draw->indices, indices)) return 0;
    memset(&viewport, 0, sizeof viewport);
    viewport.Width = (float)width;
    viewport.Height = (float)height;
    viewport.MaxDepth = 1;
    constants.scale[0] = 2.0f / lg__c.w;
    constants.scale[1] = 2.0f / lg__c.h;
    constants.padding = 0;
    LG__D3D_CALL(context, RSSetViewports, 1, &viewport);
    LG__D3D_CALL(context, RSSetState, g->raster);
    LG__D3D_CALL(context, OMSetBlendState, g->blend, NULL, UINT_MAX);
    LG__D3D_CALL(context, OMSetDepthStencilState, g->depth, 0);
    LG__D3D_CALL(context, IASetInputLayout, g->layout);
    LG__D3D_CALL(context, IASetVertexBuffers, 0, 1, &g->vertices, &stride, &offset);
    LG__D3D_CALL(context, IASetIndexBuffer, g->indices, DXGI_FORMAT_R32_UINT, 0);
    LG__D3D_CALL(context, IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    LG__D3D_CALL(context, VSSetShader, g->vertex, NULL, 0);
    LG__D3D_CALL(context, PSSetShader, g->pixel, NULL, 0);
    LG__D3D_CALL(context, GSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, HSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, DSSetShader, NULL, NULL, 0);
    LG__D3D_CALL(context, VSSetConstantBuffers, 0, 1, &g->constants);
    LG__D3D_CALL(context, PSSetConstantBuffers, 0, 1, &g->constants);
    LG__D3D_CALL(context, PSSetSamplers, 0, 1, &g->sampler);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        ID3D11ShaderResourceView *image = command->texture ? (ID3D11ShaderResourceView *)command->texture : g->atlas;
        int atlas = command->texture == NULL, clip[4];
        D3D11_RECT rect;
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        if (mode != atlas) {
            constants.atlas = (UINT)atlas;
            if (!lg__d3d_upload(context, g->constants, &constants, sizeof constants)) break;
            mode = atlas;
        }
        rect.left = clip[0]; rect.top = clip[1]; rect.right = clip[2]; rect.bottom = clip[3];
        LG__D3D_CALL(context, RSSetScissorRects, 1, &rect);
        LG__D3D_CALL(context, PSSetShaderResources, 0, 1, &image);
        LG__D3D_CALL(context, DrawIndexed, command->index_count, command->first_index, 0);
    }
    LG__D3D_CALL(context, PSSetShaderResources, 0, 1, &unbound);
    return i == draw->cmd_count;
}
#undef LG__D3D_RELEASE
#undef LG__D3D_CALL0
#undef LG__D3D_CALL
