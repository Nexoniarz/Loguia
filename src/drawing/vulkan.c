/* The host records and submits the pass and waits on its own frame fences. */
#include <stddef.h>
#include "drawing/shaders/vulkan_spv.h"

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkDeviceSize capacity;
    void *mapped;
} lg__vk_buffer;

typedef struct {
    lg__vk_buffer vertices, staging;
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkDescriptorSet set;
    VkCommandBuffer command_buffer;
    const lg_context *context, *font_context;
    const unsigned char *font_pixels;
    unsigned int font_version;
    int font_w, font_h, frame;
} lg__vk_frame;

struct lg_vk_texture {
    VkDescriptorSet set;
    lg_vk_texture *next;
};

struct lg_vk {
    VkDevice device;
    VkPhysicalDeviceMemoryProperties memory;
    VkDescriptorSetLayout sets;
    VkDescriptorPool pool;
    VkPipelineLayout layout;
    VkPipeline pipeline;
    VkSampler sampler;
    unsigned int count;
    lg__vk_frame *frames;
    lg_vk_texture *textures;
};

typedef struct { float scale[2]; int atlas; } lg__vk_push;

#define LG__VK_STRUCT(type, name, tag) type name; memset(&name, 0, sizeof name); name.sType = VK_STRUCTURE_TYPE_##tag

static uint32_t lg__vk_memory_type(const lg_vk *g, uint32_t mask, VkMemoryPropertyFlags flags) {
    uint32_t i;
    for (i = 0; i < g->memory.memoryTypeCount; i++)
        if ((mask & (1U << i)) && (g->memory.memoryTypes[i].propertyFlags & flags) == flags) return i;
    return UINT32_MAX;
}

static void lg__vk_free_buffer(lg_vk *g, lg__vk_buffer *b) {
    if (b->mapped) vkUnmapMemory(g->device, b->memory);
    if (b->buffer) vkDestroyBuffer(g->device, b->buffer, NULL);
    if (b->memory) vkFreeMemory(g->device, b->memory, NULL);
    memset(b, 0, sizeof *b);
}

static VkResult lg__vk_resize(lg_vk *g, lg__vk_buffer *b, VkDeviceSize capacity, VkBufferUsageFlags usage) {
    lg__vk_buffer replacement;
    VkMemoryRequirements need;
    VkResult result;
    LG__VK_STRUCT(VkBufferCreateInfo, buffer, BUFFER_CREATE_INFO);
    LG__VK_STRUCT(VkMemoryAllocateInfo, memory, MEMORY_ALLOCATE_INFO);
    if (b->capacity >= capacity) return VK_SUCCESS;
    memset(&replacement, 0, sizeof replacement);
    replacement.capacity = capacity;
    if (capacity <= UINT64_MAX - capacity / 2) replacement.capacity += capacity / 2;
    buffer.size = replacement.capacity;
    buffer.usage = usage;
    buffer.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    result = vkCreateBuffer(g->device, &buffer, NULL, &replacement.buffer);
    if (result != VK_SUCCESS) goto done;
    vkGetBufferMemoryRequirements(g->device, replacement.buffer, &need);
    memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    memory.allocationSize = need.size;
    if (memory.memoryTypeIndex == UINT32_MAX) { result = VK_ERROR_FEATURE_NOT_PRESENT; goto done; }
    result = vkAllocateMemory(g->device, &memory, NULL, &replacement.memory);
    if (result != VK_SUCCESS) goto done;
    result = vkBindBufferMemory(g->device, replacement.buffer, replacement.memory, 0);
    if (result == VK_SUCCESS)
        result = vkMapMemory(g->device, replacement.memory, 0, VK_WHOLE_SIZE, 0, &replacement.mapped);
done:
    if (result == VK_SUCCESS) {
        lg__vk_free_buffer(g, b);
        *b = replacement;
    } else lg__vk_free_buffer(g, &replacement);
    return result;
}

static VkResult lg__vk_new_set(lg_vk *g, VkDescriptorSet *set) {
    LG__VK_STRUCT(VkDescriptorSetAllocateInfo, info, DESCRIPTOR_SET_ALLOCATE_INFO);
    info.descriptorPool = g->pool;
    info.descriptorSetCount = 1;
    info.pSetLayouts = &g->sets;
    return vkAllocateDescriptorSets(g->device, &info, set);
}

static void lg__vk_bind_image(lg_vk *g, VkDescriptorSet set, VkImageView view, VkSampler sampler, VkImageLayout layout) {
    VkDescriptorImageInfo image;
    LG__VK_STRUCT(VkWriteDescriptorSet, write, WRITE_DESCRIPTOR_SET);
    image.sampler = sampler ? sampler : g->sampler;
    image.imageView = view;
    image.imageLayout = layout;
    write.dstSet = set;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(g->device, 1, &write, 0, NULL);
}

static VkShaderModule lg__vk_shader(lg_vk *g, const uint32_t *code, size_t size) {
    VkShaderModule module = VK_NULL_HANDLE;
    LG__VK_STRUCT(VkShaderModuleCreateInfo, info, SHADER_MODULE_CREATE_INFO);
    info.pCode = code;
    info.codeSize = size;
    if (vkCreateShaderModule(g->device, &info, NULL, &module) != VK_SUCCESS) return VK_NULL_HANDLE;
    return module;
}

static VkResult lg__vk_make_pipeline(lg_vk *g, const lg_vk_info *info) {
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkVertexInputBindingDescription binding = {0, sizeof(lg_vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(lg_vertex, x)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(lg_vertex, u)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(lg_vertex, r)}
    };
    VkPipelineShaderStageCreateInfo shaders[2];
    VkPipelineColorBlendAttachmentState color;
    VkResult result = VK_ERROR_INITIALIZATION_FAILED;
    LG__VK_STRUCT(VkGraphicsPipelineCreateInfo, pipeline, GRAPHICS_PIPELINE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineRenderingCreateInfo, rendering, PIPELINE_RENDERING_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineVertexInputStateCreateInfo, vertices, PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineInputAssemblyStateCreateInfo, assembly, PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineViewportStateCreateInfo, viewport, PIPELINE_VIEWPORT_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineRasterizationStateCreateInfo, raster, PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineMultisampleStateCreateInfo, multisample, PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineDepthStencilStateCreateInfo, depth, PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineColorBlendStateCreateInfo, blend, PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineDynamicStateCreateInfo, dynamic, PIPELINE_DYNAMIC_STATE_CREATE_INFO);
    memset(shaders, 0, sizeof shaders);
    shaders[0].sType = shaders[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaders[0].pName = shaders[1].pName = "main";
    shaders[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaders[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaders[0].module = lg__vk_shader(g, lg__vk_vert, sizeof lg__vk_vert);
    shaders[1].module = lg__vk_shader(g, lg__vk_frag, sizeof lg__vk_frag);
    if (shaders[0].module && shaders[1].module) {
        vertices.vertexBindingDescriptionCount = 1;
        vertices.pVertexBindingDescriptions = &binding;
        vertices.vertexAttributeDescriptionCount = 3;
        vertices.pVertexAttributeDescriptions = attributes;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        viewport.viewportCount = viewport.scissorCount = 1;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.lineWidth = 1.0f;
        multisample.rasterizationSamples = info->samples ? info->samples : VK_SAMPLE_COUNT_1_BIT;
        memset(&color, 0, sizeof color);
        color.blendEnable = VK_TRUE;
        color.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        color.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        color.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        color.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        color.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                               VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        blend.attachmentCount = 1;
        blend.pAttachments = &color;
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = states;
        pipeline.stageCount = 2;
        pipeline.pStages = shaders;
        pipeline.pVertexInputState = &vertices;
        pipeline.pInputAssemblyState = &assembly;
        pipeline.pViewportState = &viewport;
        pipeline.pRasterizationState = &raster;
        pipeline.pMultisampleState = &multisample;
        pipeline.pDepthStencilState = &depth;
        pipeline.pColorBlendState = &blend;
        pipeline.pDynamicState = &dynamic;
        pipeline.layout = g->layout;
        pipeline.renderPass = info->render_pass;
        pipeline.subpass = info->subpass;
        if (!info->render_pass) {
            rendering.colorAttachmentCount = 1;
            rendering.pColorAttachmentFormats = &info->color_format;
            rendering.depthAttachmentFormat = info->depth_format;
            rendering.stencilAttachmentFormat = info->stencil_format;
            pipeline.pNext = &rendering;
        }
        result = vkCreateGraphicsPipelines(g->device, VK_NULL_HANDLE, 1, &pipeline, NULL, &g->pipeline);
    }
    if (shaders[0].module) vkDestroyShaderModule(g->device, shaders[0].module, NULL);
    if (shaders[1].module) vkDestroyShaderModule(g->device, shaders[1].module, NULL);
    return result;
}

static void lg__vk_free_atlas(lg_vk *g, lg__vk_frame *frame) {
    if (frame->view) vkDestroyImageView(g->device, frame->view, NULL);
    if (frame->image) vkDestroyImage(g->device, frame->image, NULL);
    if (frame->memory) vkFreeMemory(g->device, frame->memory, NULL);
    frame->view = VK_NULL_HANDLE;
    frame->image = VK_NULL_HANDLE;
    frame->memory = VK_NULL_HANDLE;
    frame->font_context = NULL;
}

LGDEF void lg_vk_destroy(lg_vk *g) {
    unsigned int i;
    if (!g) return;
    if (g->pool) vkDestroyDescriptorPool(g->device, g->pool, NULL);
    for (i = 0; i < g->count; i++) {
        lg__vk_free_buffer(g, &g->frames[i].vertices);
        lg__vk_free_buffer(g, &g->frames[i].staging);
        lg__vk_free_atlas(g, &g->frames[i]);
    }
    while (g->textures) {
        lg_vk_texture *texture = g->textures;
        g->textures = texture->next;
        LOGUIA_FREE(texture);
    }
    if (g->pipeline) vkDestroyPipeline(g->device, g->pipeline, NULL);
    if (g->layout) vkDestroyPipelineLayout(g->device, g->layout, NULL);
    if (g->sets) vkDestroyDescriptorSetLayout(g->device, g->sets, NULL);
    if (g->sampler) vkDestroySampler(g->device, g->sampler, NULL);
    LOGUIA_FREE(g->frames);
    LOGUIA_FREE(g);
}

LGDEF lg_vk *lg_vk_create(const lg_vk_info *info) {
    lg_vk *g;
    unsigned int textures, i;
    VkDescriptorSetLayoutBinding binding;
    VkDescriptorPoolSize size;
    VkPushConstantRange range;
    LG__VK_STRUCT(VkDescriptorSetLayoutCreateInfo, sets, DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
    LG__VK_STRUCT(VkDescriptorPoolCreateInfo, pool, DESCRIPTOR_POOL_CREATE_INFO);
    LG__VK_STRUCT(VkPipelineLayoutCreateInfo, layout, PIPELINE_LAYOUT_CREATE_INFO);
    LG__VK_STRUCT(VkSamplerCreateInfo, sampler, SAMPLER_CREATE_INFO);
    if (!info || !info->device || !info->physical_device || !info->frames_in_flight ||
        (!info->render_pass && info->color_format == VK_FORMAT_UNDEFINED)) return NULL;
    textures = info->max_textures ? info->max_textures : 64;
    if (textures > UINT32_MAX - info->frames_in_flight ||
        sizeof(lg__vk_frame) > SIZE_MAX / info->frames_in_flight) return NULL;
    g = (lg_vk *)LOGUIA_MALLOC(sizeof *g);
    if (!g) return NULL;
    memset(g, 0, sizeof *g);
    g->device = info->device;
    g->frames = (lg__vk_frame *)LOGUIA_MALLOC(sizeof *g->frames * info->frames_in_flight);
    if (!g->frames) goto fail;
    g->count = info->frames_in_flight;
    memset(g->frames, 0, sizeof *g->frames * g->count);
    vkGetPhysicalDeviceMemoryProperties(info->physical_device, &g->memory);
    memset(&binding, 0, sizeof binding);
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    sets.bindingCount = 1;
    sets.pBindings = &binding;
    if (vkCreateDescriptorSetLayout(g->device, &sets, NULL, &g->sets) != VK_SUCCESS) goto fail;
    size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    size.descriptorCount = g->count + textures;
    pool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool.maxSets = size.descriptorCount;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &size;
    if (vkCreateDescriptorPool(g->device, &pool, NULL, &g->pool) != VK_SUCCESS) goto fail;
    for (i = 0; i < g->count; i++)
        if (lg__vk_new_set(g, &g->frames[i].set) != VK_SUCCESS) goto fail;
    range.offset = 0;
    range.size = sizeof(lg__vk_push);
    range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &g->sets;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &range;
    if (vkCreatePipelineLayout(g->device, &layout, NULL, &g->layout) != VK_SUCCESS) goto fail;
    sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
    sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler.maxLod = VK_LOD_CLAMP_NONE;
    if (vkCreateSampler(g->device, &sampler, NULL, &g->sampler) != VK_SUCCESS ||
        lg__vk_make_pipeline(g, info) != VK_SUCCESS) goto fail;
    return g;
fail:
    lg_vk_destroy(g);
    return NULL;
}

static VkResult lg__vk_atlas_image(lg_vk *g, lg__vk_frame *frame, const lg_font *font) {
    VkMemoryRequirements need;
    VkResult result;
    LG__VK_STRUCT(VkImageCreateInfo, image, IMAGE_CREATE_INFO);
    LG__VK_STRUCT(VkMemoryAllocateInfo, memory, MEMORY_ALLOCATE_INFO);
    LG__VK_STRUCT(VkImageViewCreateInfo, view, IMAGE_VIEW_CREATE_INFO);
    lg__vk_free_atlas(g, frame);
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = VK_FORMAT_R8_UNORM;
    image.extent.width = (uint32_t)font->width;
    image.extent.height = (uint32_t)font->height;
    image.extent.depth = 1;
    image.mipLevels = image.arrayLayers = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.tiling = VK_IMAGE_TILING_OPTIMAL;
    image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    result = vkCreateImage(g->device, &image, NULL, &frame->image);
    if (result != VK_SUCCESS) goto fail;
    vkGetImageMemoryRequirements(g->device, frame->image, &need);
    memory.allocationSize = need.size;
    memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (memory.memoryTypeIndex == UINT32_MAX) memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits, 0);
    if (memory.memoryTypeIndex == UINT32_MAX) { result = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    result = vkAllocateMemory(g->device, &memory, NULL, &frame->memory);
    if (result != VK_SUCCESS) goto fail;
    result = vkBindImageMemory(g->device, frame->image, frame->memory, 0);
    if (result != VK_SUCCESS) goto fail;
    view.image = frame->image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = image.format;
    view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view.subresourceRange.levelCount = view.subresourceRange.layerCount = 1;
    result = vkCreateImageView(g->device, &view, NULL, &frame->view);
    if (result != VK_SUCCESS) goto fail;
    lg__vk_bind_image(g, frame->set, frame->view, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    return VK_SUCCESS;
fail:
    lg__vk_free_atlas(g, frame);
    return result;
}

static VkResult lg__vk_upload(lg_vk *g, lg__vk_frame *frame, VkCommandBuffer cb, const lg_font *font) {
    VkBufferImageCopy copy;
    VkResult result;
    size_t bytes = (size_t)font->width * (size_t)font->height;
    LG__VK_STRUCT(VkImageMemoryBarrier, barrier, IMAGE_MEMORY_BARRIER);
    if (frame->font_context == lg__current && frame->font_pixels == font->pixels && frame->font_version == font->version &&
        frame->font_w == font->width && frame->font_h == font->height) return VK_SUCCESS;
    result = lg__vk_resize(g, &frame->staging, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (result != VK_SUCCESS) return result;
    if (!frame->view || frame->font_w != font->width || frame->font_h != font->height) {
        result = lg__vk_atlas_image(g, frame, font);
        if (result != VK_SUCCESS) return result;
    }
    memcpy(frame->staging.mapped, font->pixels, bytes);
    barrier.image = frame->image;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;   /* the slot fence has completed, and we replace all pixels */
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = barrier.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    memset(&copy, 0, sizeof copy);
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent.width = (uint32_t)font->width;
    copy.imageExtent.height = (uint32_t)font->height;
    copy.imageExtent.depth = 1;
    vkCmdCopyBufferToImage(cb, frame->staging.buffer, frame->image, barrier.newLayout, 1, &copy);
    barrier.oldLayout = barrier.newLayout;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    frame->font_context = lg__current;
    frame->font_pixels = font->pixels;
    frame->font_version = font->version;
    frame->font_w = font->width;
    frame->font_h = font->height;
    return VK_SUCCESS;
}

LGDEF VkResult lg_vk_prepare(lg_vk *g, unsigned int slot, VkCommandBuffer cb) {
    const lg_draw_list *draw = lg_get_draw_list();
    const lg_font *font = lg_get_font();
    lg__vk_frame *frame;
    size_t vertices, indices;
    VkResult result;
    if (!g || slot >= g->count || !cb) return VK_ERROR_INITIALIZATION_FAILED;
    frame = &g->frames[slot];
    frame->command_buffer = VK_NULL_HANDLE;
    if (!draw->cmd_count) return VK_SUCCESS;
    if (!font->pixels || font->width < 1 || font->height < 1 ||
        (size_t)font->width > SIZE_MAX / (size_t)font->height ||
        (size_t)draw->vertex_count > SIZE_MAX / sizeof *draw->vertices ||
        (size_t)draw->index_count > SIZE_MAX / sizeof *draw->indices) return VK_ERROR_INITIALIZATION_FAILED;
    vertices = (size_t)draw->vertex_count * sizeof *draw->vertices;
    indices = (size_t)draw->index_count * sizeof *draw->indices;
    if (vertices > SIZE_MAX - indices) return VK_ERROR_OUT_OF_HOST_MEMORY;
    result = lg__vk_resize(g, &frame->vertices, vertices + indices, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    if (result != VK_SUCCESS) return result;
    result = lg__vk_upload(g, frame, cb, font);
    if (result != VK_SUCCESS) return result;
    memcpy(frame->vertices.mapped, draw->vertices, vertices);
    memcpy((unsigned char *)frame->vertices.mapped + vertices, draw->indices, indices);
    frame->command_buffer = cb;
    frame->context = lg__current;
    frame->frame = lg__c.frame;
    return VK_SUCCESS;
}

LGDEF void lg_vk_render(lg_vk *g, unsigned int slot, VkCommandBuffer cb, int width, int height) {
    const lg_draw_list *draw = lg_get_draw_list();
    lg__vk_frame *frame;
    VkViewport viewport;
    VkDeviceSize offset = 0;
    lg__vk_push push;
    int i;
    if (!g || slot >= g->count || !cb || width < 1 || height < 1 || width > 1000000 || height > 1000000 ||
        lg__c.w <= 0 || lg__c.h <= 0 || !draw->cmd_count) return;
    frame = &g->frames[slot];
    if (frame->command_buffer != cb || frame->context != lg__current || frame->frame != lg__c.frame) return;
    memset(&viewport, 0, sizeof viewport);
    viewport.width = (float)width;
    viewport.height = (float)height;
    viewport.maxDepth = 1.0f;
    push.scale[0] = 2.0f / lg__c.w;
    push.scale[1] = 2.0f / lg__c.h;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g->pipeline);
    vkCmdSetViewport(cb, 0, 1, &viewport);
    vkCmdBindVertexBuffers(cb, 0, 1, &frame->vertices.buffer, &offset);
    vkCmdBindIndexBuffer(cb, frame->vertices.buffer, (VkDeviceSize)draw->vertex_count * sizeof *draw->vertices, VK_INDEX_TYPE_UINT32);
    for (i = 0; i < draw->cmd_count; i++) {
        const lg_cmd *command = &draw->cmds[i];
        const lg_vk_texture *texture = (const lg_vk_texture *)command->texture;
        VkRect2D rect;
        int clip[4];
        if (!lg__gpu_clip(command, width, height, clip)) continue;
        rect.offset.x = clip[0]; rect.offset.y = clip[1];
        rect.extent.width = (uint32_t)(clip[2] - clip[0]); rect.extent.height = (uint32_t)(clip[3] - clip[1]);
        vkCmdSetScissor(cb, 0, 1, &rect);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g->layout, 0, 1,
                                texture ? &texture->set : &frame->set, 0, NULL);
        push.atlas = texture == NULL;
        vkCmdPushConstants(cb, g->layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        vkCmdDrawIndexed(cb, command->index_count, 1, command->first_index, 0, 0);
    }
}

LGDEF void lg_vk_discard(lg_vk *g, unsigned int slot) {
    if (!g || slot >= g->count) return;
    g->frames[slot].command_buffer = VK_NULL_HANDLE;
    g->frames[slot].font_context = NULL;
}

LGDEF lg_vk_texture *lg_vk_texture_create(lg_vk *g, VkImageView view, VkSampler sampler, VkImageLayout layout) {
    lg_vk_texture *texture;
    if (!g || !view || layout == VK_IMAGE_LAYOUT_UNDEFINED) return NULL;
    texture = (lg_vk_texture *)LOGUIA_MALLOC(sizeof *texture);
    if (!texture) return NULL;
    if (lg__vk_new_set(g, &texture->set) != VK_SUCCESS) { LOGUIA_FREE(texture); return NULL; }
    lg__vk_bind_image(g, texture->set, view, sampler, layout);
    texture->next = g->textures;
    g->textures = texture;
    return texture;
}

LGDEF void lg_vk_texture_destroy(lg_vk *g, lg_vk_texture *texture) {
    lg_vk_texture **link;
    if (!g || !texture) return;
    for (link = &g->textures; *link && *link != texture; link = &(*link)->next) {}
    if (*link) {
        *link = texture->next;
        vkFreeDescriptorSets(g->device, g->pool, 1, &texture->set);
        LOGUIA_FREE(texture);
    }
}
#undef LG__VK_STRUCT
