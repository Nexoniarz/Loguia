/* Test Vulkan offscreen, with dynamic rendering and a traditional render pass. */
#define LOGUIA_IMPLEMENTATION
#define LOGUIA_VULKAN
#include "../loguia.h"
#include "gpu_test.h"

#define INIT(type, value, tag) type value; memset(&value, 0, sizeof value); value.sType = VK_STRUCTURE_TYPE_##tag
#define VK_OK(call) do { VkResult result = (call); if (result != VK_SUCCESS) { \
    fprintf(stderr, "line %d, %s returned %d\n", __LINE__, #call, (int)result); goto done; } } while (0)
#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); goto done; } } while (0)

typedef struct {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
} test_image;

static VkResult make_image(lg_vk *g, test_image *target, uint32_t size, VkImageUsageFlags use) {
    VkMemoryRequirements need;
    VkResult result;
    INIT(VkImageCreateInfo, image, IMAGE_CREATE_INFO);
    INIT(VkMemoryAllocateInfo, memory, MEMORY_ALLOCATE_INFO);
    INIT(VkImageViewCreateInfo, view, IMAGE_VIEW_CREATE_INFO);
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = VK_FORMAT_R8G8B8A8_UNORM;
    image.extent.width = image.extent.height = size;
    image.extent.depth = image.arrayLayers = image.mipLevels = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.usage = use;
    result = vkCreateImage(g->device, &image, NULL, &target->image);
    if (result != VK_SUCCESS) return result;
    vkGetImageMemoryRequirements(g->device, target->image, &need);
    memory.memoryTypeIndex = lg__vk_memory_type(g, need.memoryTypeBits, 0);
    memory.allocationSize = need.size;
    result = vkAllocateMemory(g->device, &memory, NULL, &target->memory);
    if (result != VK_SUCCESS) return result;
    result = vkBindImageMemory(g->device, target->image, target->memory, 0);
    if (result != VK_SUCCESS) return result;
    view.image = target->image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = image.format;
    view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view.subresourceRange.levelCount = view.subresourceRange.layerCount = 1;
    return vkCreateImageView(g->device, &view, NULL, &target->view);
}

static void free_image(VkDevice device, test_image *target) {
    if (target->view) vkDestroyImageView(device, target->view, NULL);
    if (target->image) vkDestroyImage(device, target->image, NULL);
    if (target->memory) vkFreeMemory(device, target->memory, NULL);
}

static void barrier(VkCommandBuffer cb, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                    VkPipelineStageFlags src, VkAccessFlags read, VkPipelineStageFlags dst, VkAccessFlags write) {
    INIT(VkImageMemoryBarrier, change, IMAGE_MEMORY_BARRIER);
    change.srcQueueFamilyIndex = change.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    change.image = image;
    change.oldLayout = old_layout;
    change.newLayout = new_layout;
    change.srcAccessMask = read;
    change.dstAccessMask = write;
    change.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    change.subresourceRange.levelCount = change.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(cb, src, dst, 0, 0, NULL, 0, NULL, 1, &change);
}

static VkResult make_pass(VkDevice device, VkRenderPass *out) {
    VkAttachmentDescription color;
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass;
    INIT(VkRenderPassCreateInfo, info, RENDER_PASS_CREATE_INFO);
    memset(&color, 0, sizeof color);
    color.format = VK_FORMAT_R8G8B8A8_UNORM;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = color.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    memset(&subpass, 0, sizeof subpass);
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &ref;
    info.attachmentCount = 1;
    info.pAttachments = &color;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    return vkCreateRenderPass(device, &info, NULL, out);
}

static int render(VkPhysicalDevice physical, VkDevice device, VkQueue queue, uint32_t family, int dynamic) {
    const VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    const VkClearColorValue blue = {{0, 0, 1, 1}};
    VkClearValue black;
    VkBufferImageCopy copy;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    VkRenderPass pass = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    lg_vk *gui = NULL;
    lg_vk_texture *image = NULL;
    lg_vk_info gui_info;
    lg__vk_buffer readback;
    test_image target, source;
    int ok = 0, frame;
    INIT(VkCommandPoolCreateInfo, pool_info, COMMAND_POOL_CREATE_INFO);
    INIT(VkCommandBufferAllocateInfo, cb_info, COMMAND_BUFFER_ALLOCATE_INFO);
    INIT(VkCommandBufferBeginInfo, start, COMMAND_BUFFER_BEGIN_INFO);
    INIT(VkFramebufferCreateInfo, target_info, FRAMEBUFFER_CREATE_INFO);
    INIT(VkRenderingAttachmentInfo, color, RENDERING_ATTACHMENT_INFO);
    INIT(VkRenderingInfo, drawing, RENDERING_INFO);
    INIT(VkRenderPassBeginInfo, pass_info, RENDER_PASS_BEGIN_INFO);
    INIT(VkSubmitInfo, submit, SUBMIT_INFO);
    memset(&target, 0, sizeof target);
    memset(&source, 0, sizeof source);
    memset(&readback, 0, sizeof readback);
    memset(&black, 0, sizeof black);
    black.color.float32[3] = 1;
    if (!dynamic) VK_OK(make_pass(device, &pass));
    memset(&gui_info, 0, sizeof gui_info);
    gui_info.physical_device = physical;
    gui_info.device = device;
    gui_info.render_pass = pass;
    gui_info.color_format = VK_FORMAT_R8G8B8A8_UNORM;
    gui_info.frames_in_flight = 2;
    gui_info.max_textures = 1;
    gui = lg_vk_create(&gui_info);
    CHECK(gui);
    VK_OK(make_image(gui, &target, 64, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT));
    VK_OK(make_image(gui, &source, 1, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT));
    image = lg_vk_texture_create(gui, source.view, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    CHECK(image);
    VK_OK(lg__vk_resize(gui, &readback, 64 * 64 * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT));
    if (!dynamic) {
        target_info.renderPass = pass;
        target_info.attachmentCount = 1;
        target_info.pAttachments = &target.view;
        target_info.width = target_info.height = 64;
        target_info.layers = 1;
        VK_OK(vkCreateFramebuffer(device, &target_info, NULL, &framebuffer));
    }
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = family;
    VK_OK(vkCreateCommandPool(device, &pool_info, NULL, &pool));
    cb_info.commandPool = pool;
    cb_info.commandBufferCount = 1;
    VK_OK(vkAllocateCommandBuffers(device, &cb_info, &cb));
    start.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cb;
    memset(&copy, 0, sizeof copy);
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent.width = copy.imageExtent.height = 64;
    copy.imageExtent.depth = 1;
    for (frame = 0; frame < 3; frame++) {
        unsigned int slot = (unsigned int)frame % 2;
        gpu_scene(image);
        VK_OK(vkBeginCommandBuffer(cb, &start));
        if (frame == 0) {
            /* Dropping the first recording must leave the atlas ready to upload again. */
            VK_OK(lg_vk_prepare(gui, slot, cb));
            VK_OK(vkEndCommandBuffer(cb));
            VK_OK(vkResetCommandBuffer(cb, 0));
            lg_vk_discard(gui, slot);
            VK_OK(vkBeginCommandBuffer(cb, &start));
            barrier(cb, source.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
            vkCmdClearColorImage(cb, source.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &blue, 1, &range);
            barrier(cb, source.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        }
        VK_OK(lg_vk_prepare(gui, slot, cb));
        barrier(cb, target.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
        if (dynamic) {
            color.imageView = target.view;
            color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            color.clearValue = black;
            drawing.renderArea.extent.width = drawing.renderArea.extent.height = 64;
            drawing.layerCount = drawing.colorAttachmentCount = 1;
            drawing.pColorAttachments = &color;
            vkCmdBeginRendering(cb, &drawing);
        } else {
            pass_info.renderPass = pass;
            pass_info.framebuffer = framebuffer;
            pass_info.renderArea.extent.width = pass_info.renderArea.extent.height = 64;
            pass_info.clearValueCount = 1;
            pass_info.pClearValues = &black;
            vkCmdBeginRenderPass(cb, &pass_info, VK_SUBPASS_CONTENTS_INLINE);
        }
        lg_vk_render(gui, slot, cb, 64, 64);
        if (dynamic) vkCmdEndRendering(cb);
        else vkCmdEndRenderPass(cb);
        barrier(cb, target.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        vkCmdCopyImageToBuffer(cb, target.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &copy);
        VK_OK(vkEndCommandBuffer(cb));
        VK_OK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
        VK_OK(vkQueueWaitIdle(queue));
        CHECK(gpu_pixels((const unsigned char *)readback.mapped, 64 * 4));
        VK_OK(vkResetCommandBuffer(cb, 0));
    }
    ok = 1;
done:
    vkDeviceWaitIdle(device);
    if (pool) vkDestroyCommandPool(device, pool, NULL);
    if (framebuffer) vkDestroyFramebuffer(device, framebuffer, NULL);
    if (gui) {
        lg_vk_texture_destroy(gui, image);
        lg__vk_free_buffer(gui, &readback);
        lg_vk_destroy(gui);
    }
    free_image(device, &target);
    free_image(device, &source);
    if (pass) vkDestroyRenderPass(device, pass, NULL);
    return ok;
}

int main(void) {
    VkInstance instance = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkPhysicalDevice physical;
    VkQueue queue;
    VkQueueFamilyProperties *families = NULL;
    uint32_t count = 1, family;
    float priority = 1;
    int ok = 0;
    INIT(VkApplicationInfo, app, APPLICATION_INFO);
    INIT(VkInstanceCreateInfo, instance_info, INSTANCE_CREATE_INFO);
    INIT(VkDeviceCreateInfo, device_info, DEVICE_CREATE_INFO);
    INIT(VkDeviceQueueCreateInfo, queue_info, DEVICE_QUEUE_CREATE_INFO);
    INIT(VkPhysicalDeviceDynamicRenderingFeatures, dynamic, PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES);
    app.apiVersion = VK_API_VERSION_1_3;
    instance_info.pApplicationInfo = &app;
    VK_OK(vkCreateInstance(&instance_info, NULL, &instance));
    {
        VkResult result = vkEnumeratePhysicalDevices(instance, &count, &physical);
        CHECK((result == VK_SUCCESS || result == VK_INCOMPLETE) && count == 1);
    }
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, NULL);
    families = (VkQueueFamilyProperties *)malloc(count * sizeof *families);
    CHECK(families);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
    for (family = 0; family < count && !(families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT); family++) {}
    CHECK(family < count);
    queue_info.queueFamilyIndex = family;
    queue_info.queueCount = 1;
    queue_info.pQueuePriorities = &priority;
    dynamic.dynamicRendering = VK_TRUE;
    device_info.pNext = &dynamic;
    device_info.queueCreateInfoCount = 1;
    device_info.pQueueCreateInfos = &queue_info;
    VK_OK(vkCreateDevice(physical, &device_info, NULL, &device));
    vkGetDeviceQueue(device, family, 0, &queue);
    lg_init();
    ok = render(physical, device, queue, family, 1) && render(physical, device, queue, family, 0);
    lg_shutdown();
done:
    free(families);
    if (device) vkDestroyDevice(device, NULL);
    if (instance) vkDestroyInstance(instance, NULL);
    if (!ok) return 1;
    puts("Vulkan drawing checks passed");
    return 0;
}
