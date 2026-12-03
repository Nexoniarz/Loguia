/* Offscreen Direct3D 12 pixel checks with two frame slots and a host-owned queue. */
#define COBJMACROS
#include <initguid.h>
#include <dxgi1_4.h>
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_D3D12
#include "../loguia.h"
#include "gpu_test.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); goto done; } } while (0)
#define CHECK_HR(call) do { HRESULT hr = (call); if (FAILED(hr)) { \
    fprintf(stderr, "line %d: %s returned 0x%08lx\n", __LINE__, #call, (unsigned long)hr); goto done; } } while (0)
#define RELEASE(o) do { if (o) (o)->lpVtbl->Release(o); } while (0)

typedef struct {
    ID3D12CommandAllocator *allocator;
    ID3D12Resource *readback;
    UINT64 fence;
} test_frame;

static HRESULT test_resource(ID3D12Device *device, D3D12_HEAP_TYPE type, UINT width, UINT height,
                             D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ID3D12Resource **out) {
    D3D12_HEAP_PROPERTIES heap;
    D3D12_RESOURCE_DESC desc;
    memset(&heap, 0, sizeof heap);
    heap.Type = type;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    memset(&desc, 0, sizeof desc);
    desc.Width = width;
    desc.Height = height ? height : 1;
    desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Flags = flags;
    desc.Dimension = height ? D3D12_RESOURCE_DIMENSION_TEXTURE2D : D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Format = height ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_UNKNOWN;
    desc.Layout = height ? D3D12_TEXTURE_LAYOUT_UNKNOWN : D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return ID3D12Device_CreateCommittedResource(device, &heap, D3D12_HEAP_FLAG_NONE, &desc, state, NULL,
                                                &IID_ID3D12Resource, (void **)out);
}

static void test_transition(ID3D12GraphicsCommandList *list, ID3D12Resource *resource,
                            D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER barrier;
    memset(&barrier, 0, sizeof barrier);
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = from;
    barrier.Transition.StateAfter = to;
    ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &barrier);
}

static void test_copy(ID3D12GraphicsCommandList *list, ID3D12Resource *image, ID3D12Resource *buffer,
                      UINT size, int upload) {
    D3D12_TEXTURE_COPY_LOCATION texture, placed;
    memset(&texture, 0, sizeof texture);
    memset(&placed, 0, sizeof placed);
    texture.pResource = image;
    texture.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    placed.pResource = buffer;
    placed.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    placed.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    placed.PlacedFootprint.Footprint.Width = placed.PlacedFootprint.Footprint.Height = size;
    placed.PlacedFootprint.Footprint.Depth = 1;
    placed.PlacedFootprint.Footprint.RowPitch = 256;
    ID3D12GraphicsCommandList_CopyTextureRegion(list, upload ? &texture : &placed, 0, 0, 0,
                                               upload ? &placed : &texture, NULL);
}

static int test_wait(ID3D12Fence *fence, HANDLE event, UINT64 value) {
    if (ID3D12Fence_GetCompletedValue(fence) >= value) return 1;
    return SUCCEEDED(ID3D12Fence_SetEventOnCompletion(fence, value, event)) && WaitForSingleObject(event, 15000) == WAIT_OBJECT_0;
}

static int test_pixels(const test_frame *frame) {
    const D3D12_RANGE read = {0, 64 * 64 * 4}, no_write = {0, 0};
    void *pixels = NULL;
    int ok;
    if (FAILED(ID3D12Resource_Map(frame->readback, 0, &read, &pixels))) return 0;
    ok = gpu_pixels((const unsigned char *)pixels, 256);
    ID3D12Resource_Unmap(frame->readback, 0, &no_write);
    return ok;
}

int main(int argc, char **argv) {
    const FLOAT black[] = {0, 0, 0, 1};
    const unsigned char blue[] = {0, 0, 255, 255};
    const D3D12_RANGE no_read = {0, 0}, written = {0, sizeof blue};
    IDXGIFactory4 *factory = NULL;
    IDXGIAdapter1 *adapter = NULL;
    ID3D12Device *device = NULL;
    ID3D12CommandQueue *queue = NULL;
    ID3D12GraphicsCommandList *list = NULL;
    ID3D12CommandList *execute;
    ID3D12Fence *fence = NULL;
    ID3D12DescriptorHeap *targets = NULL;
    ID3D12Resource *target = NULL, *source = NULL, *upload = NULL;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv;
    D3D12_DESCRIPTOR_HEAP_DESC heap;
    D3D12_COMMAND_QUEUE_DESC queue_info;
    lg_d3d12_info info;
    lg_d3d12 *gui = NULL;
    lg_d3d12_texture *image = NULL;
    test_frame frames[2];
    HANDLE event = NULL;
    UINT64 submitted = 0;
    unsigned int i;
    int ok = 0, hardware = argc == 2 && !strcmp(argv[1], "--hardware");
    void *pixels = NULL;
    memset(frames, 0, sizeof frames);
    lg_init();
    if (!hardware) {
        CHECK_HR(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&factory));
        CHECK_HR(IDXGIFactory4_EnumWarpAdapter(factory, &IID_IDXGIAdapter1, (void **)&adapter));
    }
    CHECK_HR(D3D12CreateDevice((IUnknown *)adapter, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&device));
    memset(&queue_info, 0, sizeof queue_info);
    queue_info.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    CHECK_HR(ID3D12Device_CreateCommandQueue(device, &queue_info, &IID_ID3D12CommandQueue, (void **)&queue));
    CHECK_HR(ID3D12Device_CreateFence(device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&fence));
    event = CreateEventW(NULL, FALSE, FALSE, NULL);
    CHECK(event);
    for (i = 0; i < 2; i++) {
        CHECK_HR(ID3D12Device_CreateCommandAllocator(device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                      &IID_ID3D12CommandAllocator, (void **)&frames[i].allocator));
        CHECK_HR(test_resource(device, D3D12_HEAP_TYPE_READBACK, 64 * 64 * 4, 0, D3D12_RESOURCE_FLAG_NONE,
                               D3D12_RESOURCE_STATE_COPY_DEST, &frames[i].readback));
    }
    CHECK_HR(ID3D12Device_CreateCommandList(device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[0].allocator,
                                           NULL, &IID_ID3D12GraphicsCommandList, (void **)&list));
    execute = (ID3D12CommandList *)list;
    memset(&heap, 0, sizeof heap);
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heap.NumDescriptors = 1;
    CHECK_HR(ID3D12Device_CreateDescriptorHeap(device, &heap, &IID_ID3D12DescriptorHeap, (void **)&targets));
    targets->lpVtbl->GetCPUDescriptorHandleForHeapStart(targets, &rtv);
    CHECK_HR(test_resource(device, D3D12_HEAP_TYPE_DEFAULT, 64, 64, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                           D3D12_RESOURCE_STATE_RENDER_TARGET, &target));
    ID3D12Device_CreateRenderTargetView(device, target, NULL, rtv);
    CHECK_HR(test_resource(device, D3D12_HEAP_TYPE_DEFAULT, 1, 1, D3D12_RESOURCE_FLAG_NONE,
                           D3D12_RESOURCE_STATE_COPY_DEST, &source));
    CHECK_HR(test_resource(device, D3D12_HEAP_TYPE_UPLOAD, 256, 0, D3D12_RESOURCE_FLAG_NONE,
                           D3D12_RESOURCE_STATE_GENERIC_READ, &upload));
    CHECK_HR(ID3D12Resource_Map(upload, 0, &no_read, &pixels));
    memcpy(pixels, blue, sizeof blue);
    ID3D12Resource_Unmap(upload, 0, &written);
    memset(&info, 0, sizeof info);
    info.device = device;
    info.color_format = DXGI_FORMAT_R8G8B8A8_UNORM;
    info.frames_in_flight = 2;
    info.max_textures = 1;
    gui = lg_d3d12_create(&info);
    CHECK(gui);
    image = lg_d3d12_texture_create(gui, source, NULL);
    CHECK(image && !lg_d3d12_texture_create(gui, source, NULL));

    gpu_scene(image);
    CHECK(lg_d3d12_prepare(gui, 0, list));
    CHECK_HR(ID3D12GraphicsCommandList_Close(list));
    CHECK_HR(ID3D12CommandAllocator_Reset(frames[0].allocator));
    lg_d3d12_discard(gui, 0);
    for (i = 0; i < 4; i++) {
        unsigned int slot = i % 2;
        test_frame *frame = &frames[slot];
        if (frame->fence) {
            CHECK(test_wait(fence, event, frame->fence));
            CHECK(test_pixels(frame));
            CHECK_HR(ID3D12CommandAllocator_Reset(frame->allocator));
        }
        CHECK_HR(ID3D12GraphicsCommandList_Reset(list, frame->allocator, NULL));
        if (!i) {
            test_copy(list, source, upload, 1, 1);
            test_transition(list, source, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        } else test_transition(list, target, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        gpu_scene(image);
        CHECK(lg_d3d12_prepare(gui, slot, list));
        ID3D12GraphicsCommandList_OMSetRenderTargets(list, 1, &rtv, FALSE, NULL);
        ID3D12GraphicsCommandList_ClearRenderTargetView(list, rtv, black, 0, NULL);
        lg_d3d12_render(gui, slot, list, 64, 64);
        test_transition(list, target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        test_copy(list, target, frame->readback, 64, 0);
        CHECK_HR(ID3D12GraphicsCommandList_Close(list));
        ID3D12CommandQueue_ExecuteCommandLists(queue, 1, &execute);
        CHECK_HR(ID3D12CommandQueue_Signal(queue, fence, submitted + 1));
        frame->fence = ++submitted;
    }
    for (i = 0; i < 2; i++) {
        CHECK(test_wait(fence, event, frames[i].fence));
        CHECK(test_pixels(&frames[i]));
    }
    lg_d3d12_texture_destroy(gui, image);
    image = lg_d3d12_texture_create(gui, source, NULL);
    CHECK(image);
    ok = 1;
done:
    if (submitted) test_wait(fence, event, submitted);
    lg_d3d12_texture_destroy(gui, image);
    lg_d3d12_destroy(gui);
    RELEASE(list);
    RELEASE(upload);
    RELEASE(source);
    RELEASE(target);
    RELEASE(targets);
    for (i = 0; i < 2; i++) {
        RELEASE(frames[i].readback);
        RELEASE(frames[i].allocator);
    }
    if (event) CloseHandle(event);
    RELEASE(fence);
    RELEASE(queue);
    RELEASE(device);
    RELEASE(adapter);
    RELEASE(factory);
    lg_shutdown();
    if (!ok) return 1;
    puts("Direct3D 12 drawing checks passed");
    return 0;
}
