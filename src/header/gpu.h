/* Native drawing API types are only needed when the corresponding module is enabled. */
#if defined(LOGUIA_VULKAN) && !defined(LOGUIA_VULKAN_DECLARED)
#define LOGUIA_VULKAN_DECLARED
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_vk lg_vk;
typedef struct lg_vk_texture lg_vk_texture;
typedef struct lg_vk_info {
    VkPhysicalDevice physical_device;
    VkDevice device;
    VkRenderPass render_pass;          /* compatible render pass, or VK_NULL_HANDLE for Vulkan 1.3 dynamic rendering */
    uint32_t subpass;
    VkFormat color_format, depth_format, stencil_format;  /* dynamic rendering only */
    VkSampleCountFlagBits samples;     /* zero means VK_SAMPLE_COUNT_1_BIT */
    unsigned int frames_in_flight;    /* at least one, each slot stays in use until its fence signals */
    unsigned int max_textures;        /* zero reserves room for 64 user images */
} lg_vk_info;
LGDEF lg_vk *lg_vk_create(const lg_vk_info *info);
/* After lg_end_frame, upload outside the pass. Draw inside that pass using the same frame slot
   and draw list. Reuse a slot only after its GPU work completes. */
LGDEF VkResult lg_vk_prepare(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer);
LGDEF void lg_vk_render(lg_vk *renderer, unsigned int slot, VkCommandBuffer command_buffer, int framebuffer_w, int framebuffer_h);
/* Call after dropping a prepared command buffer without submitting it. */
LGDEF void lg_vk_discard(lg_vk *renderer, unsigned int slot);
/* Use the returned handle as lg_image's texture. Keep the view and sampler alive and in
   the supplied layout while commands use them. A null sampler uses Loguia's linear sampler. */
LGDEF lg_vk_texture *lg_vk_texture_create(lg_vk *renderer, VkImageView view, VkSampler sampler, VkImageLayout layout);
LGDEF void lg_vk_texture_destroy(lg_vk *renderer, lg_vk_texture *texture);
LGDEF void lg_vk_destroy(lg_vk *renderer);    /* after all its GPU work completes */

#ifdef __cplusplus
}
#endif
#endif

#if defined(LOGUIA_D3D11) && !defined(LOGUIA_D3D11_DECLARED)
#define LOGUIA_D3D11_DECLARED
#include <d3d11.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_d3d11 lg_d3d11;
/* Bind the render target on context before drawing. lg_image takes an ID3D11ShaderResourceView*.
   Rebind your pipeline state before drawing more with the same context. */
LGDEF lg_d3d11 *lg_d3d11_create(ID3D11Device *device);
LGDEF int lg_d3d11_render(lg_d3d11 *renderer, ID3D11DeviceContext *context, int framebuffer_w, int framebuffer_h);
LGDEF void lg_d3d11_destroy(lg_d3d11 *renderer);

#ifdef __cplusplus
}
#endif
#endif

#if defined(LOGUIA_D3D12) && !defined(LOGUIA_D3D12_DECLARED)
#define LOGUIA_D3D12_DECLARED
#include <d3d12.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct lg_d3d12 lg_d3d12;
typedef struct lg_d3d12_texture lg_d3d12_texture;
typedef struct lg_d3d12_info {
    ID3D12Device *device;
    DXGI_FORMAT color_format, depth_format;    /* DXGI_FORMAT_UNKNOWN for an absent depth attachment */
    DXGI_SAMPLE_DESC samples;                 /* a zero count means one sample */
    unsigned int frames_in_flight;            /* reuse a slot after its fence signals */
    unsigned int max_textures;                /* zero reserves room for 64 user images */
} lg_d3d12_info;
LGDEF lg_d3d12 *lg_d3d12_create(const lg_d3d12_info *info);
/* After lg_end_frame, upload on a direct command list before beginning any render pass.
   Bind the render target and call render with the same list, slot and draw list.
   Rebind your descriptor heaps and pipeline state before drawing more with that list. */
LGDEF int lg_d3d12_prepare(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands);
LGDEF void lg_d3d12_render(lg_d3d12 *renderer, unsigned int slot, ID3D12GraphicsCommandList *commands,
                           int framebuffer_w, int framebuffer_h);
LGDEF void lg_d3d12_discard(lg_d3d12 *renderer, unsigned int slot);   /* after dropping the recording without submitting */
/* Pass the returned handle to lg_image. Keep the 2D texture in PIXEL_SHADER_RESOURCE or GENERIC_READ
   when drawing. NULL selects the default view. The handle keeps a reference to the resource. */
LGDEF lg_d3d12_texture *lg_d3d12_texture_create(lg_d3d12 *renderer, ID3D12Resource *image,
                                               const D3D12_SHADER_RESOURCE_VIEW_DESC *view);
LGDEF void lg_d3d12_texture_destroy(lg_d3d12 *renderer, lg_d3d12_texture *texture);
LGDEF void lg_d3d12_destroy(lg_d3d12 *renderer);   /* destroy the textures and renderer after the GPU finishes with them */

#ifdef __cplusplus
}
#endif
#endif
