/* Render without a window using the software D3D11 device on Windows. */
#define COBJMACROS
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_D3D11
#include "../loguia.h"
#include "gpu_test.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); goto done; } } while (0)
#define RELEASE(o) do { if (o) (o)->lpVtbl->Release(o); } while (0)

int main(int argc, char **argv) {
    const unsigned char blue[] = {0, 0, 255, 255};
    const FLOAT black[] = {0, 0, 0, 1};
    D3D_DRIVER_TYPE driver = argc == 2 && !strcmp(argv[1], "--hardware") ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
    ID3D11Device *device = NULL;
    ID3D11DeviceContext *context = NULL;
    ID3D11Texture2D *target = NULL, *source = NULL, *readback = NULL;
    ID3D11RenderTargetView *output = NULL;
    ID3D11ShaderResourceView *image = NULL;
    lg_d3d11 *gui = NULL;
    D3D11_TEXTURE2D_DESC desc;
    D3D11_SUBRESOURCE_DATA data;
    D3D11_MAPPED_SUBRESOURCE mapped;
    int i, good, ok = 0;
    lg_init();
    CHECK(SUCCEEDED(D3D11CreateDevice(NULL, driver, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, &context)));
    gui = lg_d3d11_create(device);
    CHECK(gui);
    memset(&desc, 0, sizeof desc);
    desc.Width = desc.Height = 64;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    CHECK(SUCCEEDED(ID3D11Device_CreateTexture2D(device, &desc, NULL, &target)));
    CHECK(SUCCEEDED(ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)target, NULL, &output)));
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    CHECK(SUCCEEDED(ID3D11Device_CreateTexture2D(device, &desc, NULL, &readback)));
    desc.Width = desc.Height = 1;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.CPUAccessFlags = 0;
    memset(&data, 0, sizeof data);
    data.pSysMem = blue;
    data.SysMemPitch = 4;
    CHECK(SUCCEEDED(ID3D11Device_CreateTexture2D(device, &desc, &data, &source)));
    CHECK(SUCCEEDED(ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)source, NULL, &image)));
    for (i = 0; i < 2; i++) {
        gpu_scene(image);
        ID3D11DeviceContext_OMSetRenderTargets(context, 1, &output, NULL);
        ID3D11DeviceContext_ClearRenderTargetView(context, output, black);
        CHECK(lg_d3d11_render(gui, context, 64, 64));
        ID3D11DeviceContext_OMSetRenderTargets(context, 0, NULL, NULL);
        ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)readback, (ID3D11Resource *)target);
        CHECK(SUCCEEDED(ID3D11DeviceContext_Map(context, (ID3D11Resource *)readback, 0, D3D11_MAP_READ, 0, &mapped)));
        good = gpu_pixels((const unsigned char *)mapped.pData, mapped.RowPitch);
        ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)readback, 0);
        CHECK(good);
    }
    ok = 1;
done:
    if (context) ID3D11DeviceContext_ClearState(context);
    lg_d3d11_destroy(gui);
    RELEASE(image);
    RELEASE(output);
    RELEASE(source);
    RELEASE(readback);
    RELEASE(target);
    RELEASE(context);
    RELEASE(device);
    lg_shutdown();
    if (!ok) return 1;
    puts("Direct3D 11 drawing checks passed");
    return 0;
}
