/* Shader source and COM calls shared by Direct3D 11 and 12. */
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

#ifdef __cplusplus
#define LG__D3D_IID(iid) (iid)
#else
#define LG__D3D_IID(iid) (&(iid))
#endif

typedef struct {
    HMODULE library;
    ID3DBlob *vertex, *pixel;
} lg__d3d_code;

static void lg__d3d_free_code(lg__d3d_code *code) {
    LG__D3D_RELEASE(code->vertex);
    LG__D3D_RELEASE(code->pixel);
    if (code->library) FreeLibrary(code->library);
}

static int lg__d3d_compile(const char *vs, const char *ps, lg__d3d_code *out) {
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
    typedef HRESULT (WINAPI *lg__compile_fn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *,
                                              LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);
    lg__compile_fn compile;
    memset(out, 0, sizeof *out);
    out->library = LoadLibraryW(L"d3dcompiler_47.dll");
    if (!out->library) return 0;
    compile = (lg__compile_fn)(void (*)(void))GetProcAddress(out->library, "D3DCompile");
    return compile &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgVertex", vs, 0, 0, &out->vertex, NULL)) &&
        SUCCEEDED(compile(source, sizeof source - 1, NULL, NULL, NULL, "lgPixel", ps, 0, 0, &out->pixel, NULL));
}
