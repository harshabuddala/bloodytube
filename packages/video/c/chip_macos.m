#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#include "chip.h"

enum { CODEC_VP9 = 1, HELD_MOST = 32, MILLION = 1000000 };

typedef struct {
    CVPixelBufferRef picture;
    int64_t us;
} Slide;

struct BymChip {
    VTDecompressionSessionRef session;
    CMVideoFormatDescriptionRef format;
    Slide slides[HELD_MOST];
    int count;
    OSStatus trouble;
};

static void receive(void *owner, void *frame, OSStatus status, VTDecodeInfoFlags flags, CVImageBufferRef picture, CMTime at, CMTime length) {
    (void)frame, (void)flags, (void)length;
    BymChip *c = owner;
    if (status != noErr) c->trouble = status;
    if (status != noErr || !picture || c->count == HELD_MOST) return;
    c->slides[c->count++] = (Slide){CVPixelBufferRetain(picture), at.value};
}

static CMVideoFormatDescriptionRef describe(uint32_t codec, uint32_t w, uint32_t h, NSData *config) {
    int vp9 = codec == CODEC_VP9;
    NSDictionary *more = @{
        (id)kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms : @{vp9 ? @"vpcC" : @"avcC" : config},
        (id)kCMFormatDescriptionExtension_ColorPrimaries : (id)kCMFormatDescriptionColorPrimaries_ITU_R_709_2,
        (id)kCMFormatDescriptionExtension_TransferFunction : (id)kCMFormatDescriptionTransferFunction_ITU_R_709_2,
        (id)kCMFormatDescriptionExtension_YCbCrMatrix : (id)kCMFormatDescriptionYCbCrMatrix_ITU_R_709_2,
    };
    CMVideoFormatDescriptionRef out = NULL;
    CMVideoCodecType kind = vp9 ? kCMVideoCodecType_VP9 : kCMVideoCodecType_H264;
    CMVideoFormatDescriptionCreate(NULL, kind, (int32_t)w, (int32_t)h, (__bridge CFDictionaryRef)more, &out);
    return out;
}

static OSStatus start(BymChip *c, uint32_t w, uint32_t h) {
    NSDictionary *how = @{(id)kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder : @YES};
    NSDictionary *look = @{
        (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA),
        (id)kCVPixelBufferWidthKey : @(w),
        (id)kCVPixelBufferHeightKey : @(h),
        (id)kCVPixelBufferIOSurfacePropertiesKey : @{},
        (id)kCVPixelBufferMetalCompatibilityKey : @YES,
    };
    VTDecompressionOutputCallbackRecord hook = {receive, c};
    return VTDecompressionSessionCreate(NULL, c->format, (__bridge CFDictionaryRef)how, (__bridge CFDictionaryRef)look, &hook, &c->session);
}

int32_t bym_chip_ready(void) {
    VTRegisterSupplementalVideoDecoderIfAvailable(kCMVideoCodecType_VP9);
    return VTIsHardwareDecodeSupported(kCMVideoCodecType_VP9) && VTIsHardwareDecodeSupported(kCMVideoCodecType_H264);
}

BymChip *bym_chip_open(uint32_t codec, uint32_t w, uint32_t h, uint32_t out_w, uint32_t out_h, const uint8_t *config, size_t len) {
    @autoreleasepool {
        BymChip *c = calloc(1, sizeof *c);
        if (!c) return NULL;
        if (codec == CODEC_VP9) VTRegisterSupplementalVideoDecoderIfAvailable(kCMVideoCodecType_VP9);
        c->format = describe(codec, w, h, [NSData dataWithBytes:config length:len]);
        if (c->format && start(c, out_w, out_h) == noErr) return c;
        bym_chip_close(c);
        return NULL;
    }
}

static CMSampleBufferRef wrap(BymChip *c, const uint8_t *data, size_t len, int64_t us) {
    CMBlockBufferRef block = NULL;
    CMSampleBufferRef sample = NULL;
    CMSampleTimingInfo when = {kCMTimeInvalid, CMTimeMake(us, MILLION), kCMTimeInvalid};
    if (CMBlockBufferCreateWithMemoryBlock(NULL, (void *)data, len, kCFAllocatorNull, NULL, 0, len, 0, &block)) return NULL;
    CMSampleBufferCreateReady(NULL, block, c->format, 1, 1, &when, 1, &len, &sample);
    CFRelease(block);
    return sample;
}

int32_t bym_chip_feed(BymChip *c, const uint8_t *data, size_t len, int64_t us, int32_t wanted) {
    @autoreleasepool {
        CMSampleBufferRef sample = wrap(c, data, len, us);
        if (!sample) return -1;
        c->trouble = noErr;
        VTDecodeFrameFlags flags = wanted ? 0 : kVTDecodeFrame_DoNotOutputFrame;
        OSStatus status = VTDecompressionSessionDecodeFrame(c->session, sample, flags, NULL, NULL);
        CFRelease(sample);
        return status == noErr && c->trouble == noErr ? 0 : -1;
    }
}

int32_t bym_chip_finish(BymChip *c) {
    (void)c;
    return 0;
}

uint64_t bym_chip_take(BymChip *c, int64_t *us) {
    if (c->count == 0) return 0;
    Slide first = c->slides[0];
    c->count--;
    memmove(c->slides, c->slides + 1, (size_t)c->count * sizeof first);
    *us = first.us;
    return (uint64_t)(uintptr_t)first.picture;
}

void bym_chip_close(BymChip *c) {
    if (c->session) {
        VTDecompressionSessionWaitForAsynchronousFrames(c->session);
        VTDecompressionSessionInvalidate(c->session);
        CFRelease(c->session);
    }
    for (int i = 0; i < c->count; i++) CVPixelBufferRelease(c->slides[i].picture);
    if (c->format) CFRelease(c->format);
    free(c);
}

void bym_chip_drop(uint64_t picture) { CVPixelBufferRelease((CVPixelBufferRef)(uintptr_t)picture); }

int32_t bym_chip_read(uint64_t picture, uint8_t *into, size_t len) {
    CVPixelBufferRef from = (CVPixelBufferRef)(uintptr_t)picture;
    size_t wide = CVPixelBufferGetWidth(from) * 4, high = CVPixelBufferGetHeight(from);
    if (len < wide * high || CVPixelBufferLockBaseAddress(from, kCVPixelBufferLock_ReadOnly)) return -1;
    const uint8_t *rows = CVPixelBufferGetBaseAddress(from);
    size_t step = CVPixelBufferGetBytesPerRow(from);
    for (size_t y = 0; y < high; y++) memcpy(into + y * wide, rows + y * step, wide);
    CVPixelBufferUnlockBaseAddress(from, kCVPixelBufferLock_ReadOnly);
    return 0;
}
