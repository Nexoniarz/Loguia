/* Compile the Loguia implementation as C and this host as Objective-C. */
#import <Metal/Metal.h>
#include <stdio.h>
#define LOGUIA_METAL
#include "../loguia.h"
#include "gpu_test.h"

int main(void) {
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        id<MTLCommandQueue> queue;
        id<MTLTexture> target, source;
        id<MTLBuffer> readback;
        MTLTextureDescriptor *desc;
        lg_metal_target format = {MTLPixelFormatRGBA8Unorm, 0, 0, 1};
        lg_metal *gui;
        int i, ok = 0;
        const unsigned char blue[] = {0, 0, 255, 255};
        if (!device) {
            puts("Metal drawing checks skipped: this host has no Metal device");
            return 0;
        }
        queue = [device newCommandQueue];
        desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format.color_format width:64 height:64 mipmapped:NO];
        desc.usage = MTLTextureUsageRenderTarget;
        desc.storageMode = MTLStorageModePrivate;
        target = [device newTextureWithDescriptor:desc];
        desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format.color_format width:1 height:1 mipmapped:NO];
        desc.usage = MTLTextureUsageShaderRead;
        source = [device newTextureWithDescriptor:desc];
        readback = [device newBufferWithLength:64 * 64 * 4 options:MTLResourceStorageModeShared];
        if (!queue || !target || !source || !readback) return 1;
        [source replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:blue bytesPerRow:4];
        gui = lg_metal_create((__bridge void *)device, format);
        if (!gui) return 1;
        lg_init();
        for (i = 0; i < 2; i++) {
            id<MTLCommandBuffer> commands = [queue commandBuffer];
            MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
            id<MTLRenderCommandEncoder> encoder;
            id<MTLBlitCommandEncoder> copy;
            pass.colorAttachments[0].texture = target;
            pass.colorAttachments[0].loadAction = MTLLoadActionClear;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
            encoder = [commands renderCommandEncoderWithDescriptor:pass];
            gpu_scene((__bridge void *)source);
            ok = lg_metal_render(gui, (__bridge void *)encoder, 64, 64);
            [encoder endEncoding];
            if (!ok) break;
            copy = [commands blitCommandEncoder];
            [copy copyFromTexture:target sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                       sourceSize:MTLSizeMake(64, 64, 1) toBuffer:readback destinationOffset:0
                       destinationBytesPerRow:64 * 4 destinationBytesPerImage:64 * 64 * 4];
            [copy endEncoding];
            [commands commit];
            [commands waitUntilCompleted];
            ok = commands.status == MTLCommandBufferStatusCompleted && gpu_pixels(readback.contents, 64 * 4);
            if (!ok) break;
        }
        lg_shutdown();
        lg_metal_destroy(gui);
        if (!ok) { fputs("Metal pixel check failed\n", stderr); return 1; }
        puts("Metal drawing checks passed");
        return 0;
    }
}
