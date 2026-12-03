/* Each frame slot is owned by the CPU until submission and by the GPU until
   the host's fence completes. Only that slot's upload buffers are rewritten. */
static const GUID lg__d3d12_iid_resource = {0x696442be, 0xa72e, 0x4059, {0xbc,0x79,0x5b,0x5c,0x98,0x04,0x0f,0xad}};
static const GUID lg__d3d12_iid_heap = {0x8efb471d, 0x616c, 0x4f49, {0x90,0xf7,0x12,0x7b,0xb7,0x63,0xfa,0x51}};
static const GUID lg__d3d12_iid_root = {0xc54a6b66, 0x72df, 0x4ee8, {0x8b,0xe5,0xa9,0x46,0xa1,0x42,0x92,0x14}};
static const GUID lg__d3d12_iid_pipeline = {0x765a30f3, 0xf624, 0x4c6f, {0xa8,0x28,0xac,0xe9,0x48,0x62,0x24,0x45}};

typedef struct {
    ID3D12Resource *resource;
    unsigned char *map;
    size_t capacity;
} lg__d3d12_upload;

typedef struct {
    lg__d3d12_upload geometry, staging;
    ID3D12Resource *atlas;
    ID3D12GraphicsCommandList *commands;
    const lg_context *context, *font_context;
    const unsigned char *pixels;
    unsigned int version;
    int font_w, font_h, frame;
} lg__d3d12_frame;

struct lg_d3d12_texture {
    lg_d3d12 *owner;
    ID3D12Resource *resource;
    UINT descriptor;
};

struct lg_d3d12 {
    ID3D12Device *device;
    ID3D12RootSignature *root;
    ID3D12PipelineState *pipeline;
    ID3D12DescriptorHeap *heap;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu;
    UINT stride, slots, capacity;
    lg__d3d12_frame *frames;
    lg_d3d12_texture *textures;
};

/* Win32's C vtables pass large return values by address. The C++ methods wrap that ABI. */
static D3D12_CPU_DESCRIPTOR_HANDLE lg__d3d12_heap_cpu(ID3D12DescriptorHeap *heap) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return heap->GetCPUDescriptorHandleForHeapStart();
#else
    D3D12_CPU_DESCRIPTOR_HANDLE handle;
    heap->lpVtbl->GetCPUDescriptorHandleForHeapStart(heap, &handle);
    return handle;
#endif
}

static D3D12_GPU_DESCRIPTOR_HANDLE lg__d3d12_heap_gpu(ID3D12DescriptorHeap *heap) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return heap->GetGPUDescriptorHandleForHeapStart();
#else
    D3D12_GPU_DESCRIPTOR_HANDLE handle;
    heap->lpVtbl->GetGPUDescriptorHandleForHeapStart(heap, &handle);
    return handle;
#endif
}

static D3D12_RESOURCE_DESC lg__d3d12_resource_info(ID3D12Resource *resource) {
#if defined(__cplusplus) && !defined(CINTERFACE)
    return resource->GetDesc();
#else
    D3D12_RESOURCE_DESC info;
    resource->lpVtbl->GetDesc(resource, &info);
    return info;
#endif
}

static D3D12_CPU_DESCRIPTOR_HANDLE lg__d3d12_cpu(const lg_d3d12 *g, UINT slot) {
    D3D12_CPU_DESCRIPTOR_HANDLE handle = g->cpu;
    handle.ptr += (SIZE_T)slot * g->stride;
    return handle;
}

static D3D12_GPU_DESCRIPTOR_HANDLE lg__d3d12_gpu(const lg_d3d12 *g, UINT slot) {
    D3D12_GPU_DESCRIPTOR_HANDLE handle = g->gpu;
    handle.ptr += (UINT64)slot * g->stride;
    return handle;
}

static void lg__d3d12_free_upload(lg__d3d12_upload *buffer) {
    if (buffer->map) LG__D3D_CALL(buffer->resource, Unmap, 0, NULL);
    LG__D3D_RELEASE(buffer->resource);
    memset(buffer, 0, sizeof *buffer);
}

static HRESULT lg__d3d12_resource(ID3D12Device *device, D3D12_HEAP_TYPE type, const D3D12_RESOURCE_DESC *desc,
                                   D3D12_RESOURCE_STATES state, ID3D12Resource **out) {
    D3D12_HEAP_PROPERTIES heap;
    memset(&heap, 0, sizeof heap);
    heap.Type = type;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    return LG__D3D_CALL(device, CreateCommittedResource, &heap, D3D12_HEAP_FLAG_NONE, desc, state, NULL,
                        LG__D3D_IID(lg__d3d12_iid_resource), (void **)out);
}

static void lg__d3d12_buffer_info(D3D12_RESOURCE_DESC *desc, size_t size) {
    memset(desc, 0, sizeof *desc);
    desc->Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc->Width = size;
    desc->Height = desc->DepthOrArraySize = desc->MipLevels = desc->SampleDesc.Count = 1;
    desc->Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
}

static int lg__d3d12_resize(lg_d3d12 *g, lg__d3d12_upload *buffer, size_t size) {
    D3D12_RESOURCE_DESC desc;
    const D3D12_RANGE no_read = {0, 0};
    lg__d3d12_upload replacement;
    void *mapped = NULL;
    if (buffer->capacity >= size) return 1;
    if (size <= SIZE_MAX - size / 2) size += size / 2;
    memset(&replacement, 0, sizeof replacement);
    lg__d3d12_buffer_info(&desc, size);
    if (FAILED(lg__d3d12_resource(g->device, D3D12_HEAP_TYPE_UPLOAD, &desc, D3D12_RESOURCE_STATE_GENERIC_READ,
                                   &replacement.resource))) return 0;
    if (FAILED(LG__D3D_CALL(replacement.resource, Map, 0, &no_read, &mapped))) {
        lg__d3d12_free_upload(&replacement);
        return 0;
    }
    replacement.map = (unsigned char *)mapped;
    replacement.capacity = size;
    lg__d3d12_free_upload(buffer);
    *buffer = replacement;
    return 1;
}

static HRESULT lg__d3d12_root(lg_d3d12 *g) {
    typedef HRESULT (WINAPI *lg__serialize)(const D3D12_ROOT_SIGNATURE_DESC *, D3D_ROOT_SIGNATURE_VERSION,
                                           ID3DBlob **, ID3DBlob **);
    D3D12_ROOT_PARAMETER parameters[2];
    D3D12_DESCRIPTOR_RANGE range;
    D3D12_STATIC_SAMPLER_DESC sampler;
    D3D12_ROOT_SIGNATURE_DESC info;
    ID3DBlob *blob = NULL;
    HRESULT result = E_FAIL;
    lg__serialize serialize;
    HMODULE library = LoadLibraryW(L"d3d12.dll");
    if (!library) return E_FAIL;
    serialize = (lg__serialize)(void (*)(void))GetProcAddress(library, "D3D12SerializeRootSignature");
    memset(parameters, 0, sizeof parameters);
    memset(&range, 0, sizeof range);
    memset(&sampler, 0, sizeof sampler);
    memset(&info, 0, sizeof info);
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[0].Constants.Num32BitValues = 4;   /* position scale, font/image switch and padding */
    parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[1].DescriptorTable.NumDescriptorRanges = 1;
    parameters[1].DescriptorTable.pDescriptorRanges = &range;
    parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.MaxAnisotropy = 1;
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxLOD = FLT_MAX;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    info.NumParameters = 2;
    info.pParameters = parameters;
    info.NumStaticSamplers = 1;
    info.pStaticSamplers = &sampler;
    info.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    if (serialize) result = serialize(&info, D3D_ROOT_SIGNATURE_VERSION_1, &blob, NULL);
    if (SUCCEEDED(result))
        result = LG__D3D_CALL(g->device, CreateRootSignature, 0, LG__D3D_CALL0(blob, GetBufferPointer),
                             LG__D3D_CALL0(blob, GetBufferSize), LG__D3D_IID(lg__d3d12_iid_root), (void **)&g->root);
    LG__D3D_RELEASE(blob);
    FreeLibrary(library);
    return result;
}

static HRESULT lg__d3d12_pipeline(lg_d3d12 *g, const lg_d3d12_info *target) {
    const D3D12_INPUT_ELEMENT_DESC attributes[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(lg_vertex, u), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(lg_vertex, r), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC info;
    D3D12_RENDER_TARGET_BLEND_DESC *color = &info.BlendState.RenderTarget[0];
    lg__d3d_code code;
    HRESULT result = E_FAIL;
    if (lg__d3d_compile("vs_5_0", "ps_5_0", &code)) {
        memset(&info, 0, sizeof info);
        info.pRootSignature = g->root;
        info.VS.pShaderBytecode = LG__D3D_CALL0(code.vertex, GetBufferPointer);
        info.VS.BytecodeLength = LG__D3D_CALL0(code.vertex, GetBufferSize);
        info.PS.pShaderBytecode = LG__D3D_CALL0(code.pixel, GetBufferPointer);
        info.PS.BytecodeLength = LG__D3D_CALL0(code.pixel, GetBufferSize);
        info.InputLayout.pInputElementDescs = attributes;
        info.InputLayout.NumElements = 3;
        color->BlendEnable = TRUE;
        color->SrcBlend = D3D12_BLEND_SRC_ALPHA;
        color->DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        color->BlendOp = D3D12_BLEND_OP_ADD;
        color->SrcBlendAlpha = D3D12_BLEND_ONE;
        color->DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        color->BlendOpAlpha = D3D12_BLEND_OP_ADD;
        color->LogicOp = D3D12_LOGIC_OP_NOOP;
        color->RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        info.SampleMask = UINT_MAX;
        info.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        info.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        info.RasterizerState.DepthClipEnable = TRUE;
        info.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        info.DepthStencilState.FrontFace.StencilFailOp = info.DepthStencilState.FrontFace.StencilDepthFailOp =
            info.DepthStencilState.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        info.DepthStencilState.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        info.DepthStencilState.BackFace = info.DepthStencilState.FrontFace;
        info.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        info.NumRenderTargets = 1;
        info.RTVFormats[0] = target->color_format;
        info.DSVFormat = target->depth_format;
        info.SampleDesc = target->samples;
        if (!info.SampleDesc.Count) { info.SampleDesc.Count = 1; info.SampleDesc.Quality = 0; }
        result = LG__D3D_CALL(g->device, CreateGraphicsPipelineState, &info, LG__D3D_IID(lg__d3d12_iid_pipeline),
                              (void **)&g->pipeline);
    }
    lg__d3d_free_code(&code);
    return result;
}

LGDEF void lg_d3d12_destroy(lg_d3d12 *g) {
    UINT i;
    if (!g) return;
    if (g->frames) for (i = 0; i < g->slots; i++) {
        lg__d3d12_free_upload(&g->frames[i].geometry);
        lg__d3d12_free_upload(&g->frames[i].staging);
        LG__D3D_RELEASE(g->frames[i].atlas);
    }
    if (g->textures) for (i = 0; i < g->capacity; i++) LG__D3D_RELEASE(g->textures[i].resource);
    LG__D3D_RELEASE(g->heap);
    LG__D3D_RELEASE(g->pipeline);
    LG__D3D_RELEASE(g->root);
    LG__D3D_RELEASE(g->device);
    LOGUIA_FREE(g->frames);
    LOGUIA_FREE(g->textures);
    LOGUIA_FREE(g);
}

LGDEF lg_d3d12 *lg_d3d12_create(const lg_d3d12_info *info) {
    lg_d3d12 *g;
    UINT textures;
    D3D12_DESCRIPTOR_HEAP_DESC heap;
    if (!info || !info->device || !info->frames_in_flight || info->color_format == DXGI_FORMAT_UNKNOWN) return NULL;
    textures = info->max_textures ? info->max_textures : 64;
    if (textures > UINT_MAX - info->frames_in_flight || sizeof(lg_d3d12_texture) > SIZE_MAX / textures ||
        sizeof(lg__d3d12_frame) > SIZE_MAX / info->frames_in_flight) return NULL;
    g = (lg_d3d12 *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = info->device;
    LG__D3D_CALL0(g->device, AddRef);
    g->slots = info->frames_in_flight;
    g->capacity = textures;
    memset(&heap, 0, sizeof heap);
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap.NumDescriptors = g->slots + g->capacity;
    heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(LG__D3D_CALL(g->device, CreateDescriptorHeap, &heap, LG__D3D_IID(lg__d3d12_iid_heap), (void **)&g->heap)))
        goto fail;
    g->cpu = lg__d3d12_heap_cpu(g->heap);
    g->gpu = lg__d3d12_heap_gpu(g->heap);
    g->stride = LG__D3D_CALL(g->device, GetDescriptorHandleIncrementSize, heap.Type);
    g->frames = (lg__d3d12_frame *)LOGUIA_MALLOC(sizeof *g->frames * g->slots);
    if (!g->frames) goto fail;
    memset(g->frames, 0, sizeof *g->frames * g->slots);
    g->textures = (lg_d3d12_texture *)LOGUIA_MALLOC(sizeof *g->textures * g->capacity);
    if (!g->textures) goto fail;
    memset(g->textures, 0, sizeof *g->textures * g->capacity);
    if (FAILED(lg__d3d12_root(g)) || FAILED(lg__d3d12_pipeline(g, info))) goto fail;
    return g;
fail:
    lg_d3d12_destroy(g);
    return NULL;
}

static void lg__d3d12_transition(ID3D12GraphicsCommandList *commands, ID3D12Resource *resource,
                                D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier;
    memset(&barrier, 0, sizeof barrier);
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    LG__D3D_CALL(commands, ResourceBarrier, 1, &barrier);
}

static int lg__d3d12_atlas(lg_d3d12 *g, UINT slot, ID3D12GraphicsCommandList *commands, const lg_font *font) {
    lg__d3d12_frame *frame = &g->frames[slot];
    ID3D12Resource *atlas = NULL;
    D3D12_RESOURCE_DESC image;
    D3D12_TEXTURE_COPY_LOCATION source, destination;
    UINT row, pitch;
    if (frame->font_context == lg__current && frame->pixels == font->pixels && frame->version == font->version &&
        frame->font_w == font->width && frame->font_h == font->height) return 1;
    pitch = ((UINT)font->width + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~(UINT)(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    if (pitch > SIZE_MAX / (UINT)font->height ||
        !lg__d3d12_resize(g, &frame->staging, (size_t)pitch * (UINT)font->height)) return 0;
    memset(&image, 0, sizeof image);
    image.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    image.Width = (UINT)font->width;
    image.Height = (UINT)font->height;
    image.DepthOrArraySize = image.MipLevels = image.SampleDesc.Count = 1;
    image.Format = DXGI_FORMAT_R8_UNORM;
    if (FAILED(lg__d3d12_resource(g->device, D3D12_HEAP_TYPE_DEFAULT, &image, D3D12_RESOURCE_STATE_COPY_DEST, &atlas))) return 0;
    for (row = 0; row < image.Height; row++)
        memcpy(frame->staging.map + (size_t)row * pitch, font->pixels + (size_t)row * (UINT)font->width, (UINT)font->width);
    memset(&source, 0, sizeof source);
    memset(&destination, 0, sizeof destination);
    source.pResource = frame->staging.resource;
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint.Footprint.Format = image.Format;
    source.PlacedFootprint.Footprint.Width = (UINT)image.Width;
    source.PlacedFootprint.Footprint.Height = image.Height;
    source.PlacedFootprint.Footprint.Depth = 1;
    source.PlacedFootprint.Footprint.RowPitch = pitch;
    destination.pResource = atlas;
    destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    LG__D3D_CALL(commands, CopyTextureRegion, &destination, 0, 0, 0, &source, NULL);
    lg__d3d12_transition(commands, atlas, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    LG__D3D_CALL(g->device, CreateShaderResourceView, atlas, NULL, lg__d3d12_cpu(g, slot));
    LG__D3D_RELEASE(frame->atlas);
    frame->atlas = atlas;
    frame->font_context = lg__current;
    frame->pixels = font->pixels;
    frame->version = font->version;
    frame->font_w = font->width;
    frame->font_h = font->height;
    return 1;
}

LGDEF int lg_d3d12_prepare(lg_d3d12 *g, unsigned int slot, ID3D12GraphicsCommandList *commands) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__d3d12_frame *frame;
    size_t vertices, indices;
    if (!g || slot >= g->slots || !commands || LG__D3D_CALL0(commands, GetType) != D3D12_COMMAND_LIST_TYPE_DIRECT) return 0;
    frame = &g->frames[slot];
    frame->commands = NULL;
    if (!draw->cmd_count) return 1;
    if (!font->pixels || font->width < 1 || font->height < 1 ||
        font->width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION || font->height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        (size_t)draw->vertex_count > UINT_MAX / sizeof *draw->vertices ||
        (size_t)draw->index_count > UINT_MAX / sizeof *draw->indices) return 0;
    vertices = (size_t)draw->vertex_count * sizeof *draw->vertices;
    indices = (size_t)draw->index_count * sizeof *draw->indices;
    if (vertices > SIZE_MAX - indices ||
        !lg__d3d12_resize(g, &frame->geometry, vertices + indices) ||
        !lg__d3d12_atlas(g, slot, commands, font)) return 0;
    memcpy(frame->geometry.map, draw->vertices, vertices);
    memcpy(frame->geometry.map + vertices, draw->indices, indices);
    frame->commands = commands;
    frame->context = lg__current;
    frame->frame = lg__c.frame;
    return 1;
}

LGDEF void lg_d3d12_render(lg_d3d12 *g, unsigned int slot, ID3D12GraphicsCommandList *commands, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    lg__d3d12_frame *frame;
    D3D12_VIEWPORT viewport;
    D3D12_VERTEX_BUFFER_VIEW vertices;
    D3D12_INDEX_BUFFER_VIEW indices;
    float scale[2];
    int i;
    if (!g || slot >= g->slots || !commands || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        !(lg__c.w > 0) || !(lg__c.h > 0) || !draw->cmd_count) return;
    frame = &g->frames[slot];
    if (frame->commands != commands || frame->context != lg__current || frame->frame != lg__c.frame) return;
    memset(&viewport, 0, sizeof viewport);
    viewport.Width = (float)width;
    viewport.Height = (float)height;
    viewport.MaxDepth = 1.0f;
    vertices.BufferLocation = LG__D3D_CALL0(frame->geometry.resource, GetGPUVirtualAddress);
    vertices.SizeInBytes = (UINT)draw->vertex_count * (UINT)sizeof *draw->vertices;
    vertices.StrideInBytes = sizeof *draw->vertices;
    indices.BufferLocation = vertices.BufferLocation + vertices.SizeInBytes;
    indices.SizeInBytes = (UINT)draw->index_count * (UINT)sizeof *draw->indices;
    indices.Format = DXGI_FORMAT_R32_UINT;
    scale[0] = 2.0f / lg__c.w;
    scale[1] = 2.0f / lg__c.h;
    LG__D3D_CALL(commands, SetPipelineState, g->pipeline);
    LG__D3D_CALL(commands, SetGraphicsRootSignature, g->root);
    LG__D3D_CALL(commands, SetDescriptorHeaps, 1, &g->heap);
    LG__D3D_CALL(commands, RSSetViewports, 1, &viewport);
    LG__D3D_CALL(commands, IASetVertexBuffers, 0, 1, &vertices);
    LG__D3D_CALL(commands, IASetIndexBuffer, &indices);
    LG__D3D_CALL(commands, IASetPrimitiveTopology, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    LG__D3D_CALL(commands, SetGraphicsRoot32BitConstants, 0, 2, scale, 0);
    LG__D3D_CALL(commands, SetGraphicsRoot32BitConstant, 0, 0, 3);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        const lg_d3d12_texture *texture = (const lg_d3d12_texture *)command->texture;
        D3D12_RECT rect;
        int clip[4];
        if (!lg__gpu_clip(command, width, height, clip) || (texture && (texture->owner != g || !texture->resource))) continue;
        rect.left = clip[0]; rect.top = clip[1]; rect.right = clip[2]; rect.bottom = clip[3];
        LG__D3D_CALL(commands, RSSetScissorRects, 1, &rect);
        LG__D3D_CALL(commands, SetGraphicsRoot32BitConstant, 0, texture == NULL, 2);
        LG__D3D_CALL(commands, SetGraphicsRootDescriptorTable, 1, lg__d3d12_gpu(g, texture ? texture->descriptor : slot));
        LG__D3D_CALL(commands, DrawIndexedInstanced, command->index_count, 1, command->first_index, 0, 0);
    }
}

LGDEF void lg_d3d12_discard(lg_d3d12 *g, unsigned int slot) {
    if (!g || slot >= g->slots) return;
    g->frames[slot].commands = NULL;
    g->frames[slot].font_context = NULL;
}

LGDEF lg_d3d12_texture *lg_d3d12_texture_create(lg_d3d12 *g, ID3D12Resource *image,
                                               const D3D12_SHADER_RESOURCE_VIEW_DESC *view) {
    D3D12_RESOURCE_DESC resource;
    UINT i;
    if (!g || !image || (view && view->ViewDimension != D3D12_SRV_DIMENSION_TEXTURE2D)) return NULL;
    resource = lg__d3d12_resource_info(image);
    if (resource.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || resource.SampleDesc.Count != 1 ||
        (resource.DepthOrArraySize != 1 && !view) || (resource.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)) return NULL;
    for (i = 0; i < g->capacity; i++) {
        lg_d3d12_texture *texture = &g->textures[i];
        if (texture->resource) continue;
        texture->resource = image;
        texture->owner = g;
        texture->descriptor = g->slots + i;
        LG__D3D_CALL0(image, AddRef);
        LG__D3D_CALL(g->device, CreateShaderResourceView, image, view, lg__d3d12_cpu(g, texture->descriptor));
        return texture;
    }
    return NULL;
}

LGDEF void lg_d3d12_texture_destroy(lg_d3d12 *g, lg_d3d12_texture *texture) {
    if (!g || !texture || texture->owner != g || !texture->resource) return;
    LG__D3D_RELEASE(texture->resource);
    memset(texture, 0, sizeof *texture);
}
