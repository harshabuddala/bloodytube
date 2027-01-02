#define COBJMACROS
#include <initguid.h>
#include <d3d11.h>
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext_d3d11va.h>
#include "chip.h"

enum { CODEC_VP9 = 1, HELD_MOST = 32 };

#define DROP(x) do { if (x) IUnknown_Release((IUnknown *)(x)); } while (0)

typedef struct {
    ID3D11DeviceContext *context;
    ID3D11Texture2D *pixels;
} Picture;

typedef struct {
    Picture *picture;
    int64_t us;
} Slide;

struct BymChip {
    AVCodecContext *codec;
    AVPacket *packet;
    AVFrame *frame;
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    ID3D11VideoDevice *video;
    ID3D11VideoContext *painter;
    ID3D11VideoProcessorEnumerator *kinds;
    ID3D11VideoProcessor *processor;
    ID3D11Texture2D *canvas;
    ID3D11VideoProcessorOutputView *onto;
    uint32_t out_w, out_h;
    Slide slides[HELD_MOST];
    int count;
};

static int decodes(ID3D11VideoDevice *video, const GUID *profile, UINT w, UINT h) {
    D3D11_VIDEO_DECODER_DESC what = { *profile, w, h, DXGI_FORMAT_NV12 };
    UINT ways = 0;
    return SUCCEEDED(ID3D11VideoDevice_GetVideoDecoderConfigCount(video, &what, &ways)) && ways > 0;
}

int32_t bym_chip_ready(void) {
    ID3D11Device *device = NULL;
    ID3D11VideoDevice *video = NULL;
    if (FAILED(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_VIDEO_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &device, NULL, NULL))) return 0;
    int ready = SUCCEEDED(ID3D11Device_QueryInterface(device, &IID_ID3D11VideoDevice, (void **)&video)) &&
        decodes(video, &D3D11_DECODER_PROFILE_VP9_VLD_PROFILE0, 3840, 2160) && decodes(video, &D3D11_DECODER_PROFILE_H264_VLD_NOFGT, 1920, 1088);
    DROP(video);
    DROP(device);
    return ready;
}

// Without the card's own format FFmpeg would decode on the processor, which the app does better itself.
static enum AVPixelFormat only_the_card(AVCodecContext *codec, const enum AVPixelFormat *offers) {
    (void)codec;
    for (; *offers != AV_PIX_FMT_NONE; offers++) if (*offers == AV_PIX_FMT_D3D11) return *offers;
    return AV_PIX_FMT_NONE;
}

static int start_codec(BymChip *c, uint32_t codec, uint32_t w, uint32_t h, const uint8_t *config, size_t len) {
    const AVCodec *kind = avcodec_find_decoder_by_name(codec == CODEC_VP9 ? "vp9" : "h264");
    c->packet = av_packet_alloc();
    c->frame = av_frame_alloc();
    if (!kind || !c->packet || !c->frame || !(c->codec = avcodec_alloc_context3(kind))) return 0;
    if (av_hwdevice_ctx_create(&c->codec->hw_device_ctx, AV_HWDEVICE_TYPE_D3D11VA, NULL, NULL, 0) < 0) return 0;
    c->codec->width = (int)w, c->codec->height = (int)h;
    c->codec->thread_count = 1;
    c->codec->flags |= AV_CODEC_FLAG_COPY_OPAQUE;
    c->codec->get_format = only_the_card;
    if (codec != CODEC_VP9) {
        if (!(c->codec->extradata = av_mallocz(len + AV_INPUT_BUFFER_PADDING_SIZE))) return 0;
        memcpy(c->codec->extradata, config, len);
        c->codec->extradata_size = (int)len;
    }
    return avcodec_open2(c->codec, kind, NULL) == 0;
}

static ID3D11Texture2D *make_texture(BymChip *c, int readable) {
    D3D11_TEXTURE2D_DESC what = {
        .Width = c->out_w, .Height = c->out_h, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .SampleDesc.Count = 1,
        .Usage = readable ? D3D11_USAGE_STAGING : D3D11_USAGE_DEFAULT,
        .BindFlags = readable ? 0 : D3D11_BIND_RENDER_TARGET,
        .CPUAccessFlags = readable ? D3D11_CPU_ACCESS_READ : 0,
    };
    ID3D11Texture2D *out = NULL;
    return SUCCEEDED(ID3D11Device_CreateTexture2D(c->device, &what, NULL, &out)) ? out : NULL;
}

// The colours are those of paint.blood: BT.709 in studio range, out to full range.
static int start_painter(BymChip *c, uint32_t w, uint32_t h) {
    AVHWDeviceContext *owner = (AVHWDeviceContext *)c->codec->hw_device_ctx->data;
    AVD3D11VADeviceContext *d3d = owner->hwctx;
    c->device = d3d->device, c->context = d3d->device_context;
    c->video = d3d->video_device, c->painter = d3d->video_context;
    D3D11_VIDEO_PROCESSOR_CONTENT_DESC what = {
        .InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE, .InputFrameRate = { 30, 1 }, .OutputFrameRate = { 30, 1 },
        .InputWidth = w, .InputHeight = h, .OutputWidth = c->out_w, .OutputHeight = c->out_h, .Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL,
    };
    D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC view = { .ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D };
    if (!(c->canvas = make_texture(c, 0)) ||
        FAILED(ID3D11VideoDevice_CreateVideoProcessorEnumerator(c->video, &what, &c->kinds)) ||
        FAILED(ID3D11VideoDevice_CreateVideoProcessor(c->video, c->kinds, 0, &c->processor)) ||
        FAILED(ID3D11VideoDevice_CreateVideoProcessorOutputView(c->video, (ID3D11Resource *)c->canvas, c->kinds, &view, &c->onto))) return 0;
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE in = { .YCbCr_Matrix = 1, .Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235 };
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE out = { .RGB_Range = 0, .Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_0_255 };
    ID3D11VideoContext_VideoProcessorSetStreamColorSpace(c->painter, c->processor, 0, &in);
    ID3D11VideoContext_VideoProcessorSetOutputColorSpace(c->painter, c->processor, &out);
    ID3D11VideoContext_VideoProcessorSetStreamAutoProcessingMode(c->painter, c->processor, 0, FALSE);
    return 1;
}

BymChip *bym_chip_open(uint32_t codec, uint32_t w, uint32_t h, uint32_t out_w, uint32_t out_h, const uint8_t *config, size_t len) {
    BymChip *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->out_w = out_w, c->out_h = out_h;
    if (start_codec(c, codec, w, h, config, len) && start_painter(c, w, h)) return c;
    bym_chip_close(c);
    return NULL;
}

static int paint(BymChip *c) {
    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC what = { .ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D, .Texture2D.ArraySlice = (UINT)(intptr_t)c->frame->data[1] };
    D3D11_VIDEO_PROCESSOR_STREAM stream = { .Enable = TRUE };
    if (FAILED(ID3D11VideoDevice_CreateVideoProcessorInputView(c->video, (ID3D11Resource *)c->frame->data[0], c->kinds, &what, &stream.pInputSurface))) return 0;
    RECT shown = { 0, 0, c->frame->width, c->frame->height };
    ID3D11VideoContext_VideoProcessorSetStreamSourceRect(c->painter, c->processor, 0, TRUE, &shown);
    HRESULT done = ID3D11VideoContext_VideoProcessorBlt(c->painter, c->processor, c->onto, 0, 1, &stream);
    DROP(stream.pInputSurface);
    return SUCCEEDED(done);
}

static int keep(BymChip *c) {
    if (!c->frame->opaque || c->count == HELD_MOST) return 1;
    Picture *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->context = c->context;
    ID3D11DeviceContext_AddRef(p->context);
    if (!(p->pixels = make_texture(c, 1)) || !paint(c)) {
        bym_chip_drop((uint64_t)(uintptr_t)p);
        return 0;
    }
    ID3D11DeviceContext_CopyResource(c->context, (ID3D11Resource *)p->pixels, (ID3D11Resource *)c->canvas);
    ID3D11DeviceContext_Flush(c->context);
    c->slides[c->count++] = (Slide){ p, c->frame->pts };
    return 1;
}

static int32_t receive(BymChip *c) {
    int got, kept = 1;
    while (kept && (got = avcodec_receive_frame(c->codec, c->frame)) == 0) {
        kept = keep(c);
        av_frame_unref(c->frame);
    }
    return kept && (got == AVERROR(EAGAIN) || got == AVERROR_EOF) ? 0 : -1;
}

int32_t bym_chip_feed(BymChip *c, const uint8_t *data, size_t len, int64_t us, int32_t wanted) {
    if (len > INT_MAX - AV_INPUT_BUFFER_PADDING_SIZE || av_new_packet(c->packet, (int)len) < 0) return -1;
    memcpy(c->packet->data, data, len);
    c->packet->pts = us;
    c->packet->opaque = (void *)(intptr_t)wanted;
    int sent = avcodec_send_packet(c->codec, c->packet);
    av_packet_unref(c->packet);
    return sent == 0 ? receive(c) : -1;
}

int32_t bym_chip_finish(BymChip *c) {
    int32_t done = avcodec_send_packet(c->codec, NULL) == 0 ? receive(c) : -1;
    avcodec_flush_buffers(c->codec);
    return done;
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
    for (int i = 0; i < c->count; i++) bym_chip_drop((uint64_t)(uintptr_t)c->slides[i].picture);
    DROP(c->onto);
    DROP(c->processor);
    DROP(c->kinds);
    DROP(c->canvas);
    av_frame_free(&c->frame);
    av_packet_free(&c->packet);
    avcodec_free_context(&c->codec);
    free(c);
}

void bym_chip_drop(uint64_t picture) {
    Picture *p = (Picture *)(uintptr_t)picture;
    DROP(p->pixels);
    DROP(p->context);
    free(p);
}

int32_t bym_chip_read(uint64_t picture, uint8_t *into, size_t len) {
    Picture *p = (Picture *)(uintptr_t)picture;
    D3D11_TEXTURE2D_DESC what;
    D3D11_MAPPED_SUBRESOURCE from;
    ID3D11Texture2D_GetDesc(p->pixels, &what);
    size_t wide = (size_t)what.Width * 4;
    if (len < wide * what.Height || FAILED(ID3D11DeviceContext_Map(p->context, (ID3D11Resource *)p->pixels, 0, D3D11_MAP_READ, 0, &from))) return -1;
    for (size_t y = 0; y < what.Height; y++) memcpy(into + y * wide, (const uint8_t *)from.pData + y * from.RowPitch, wide);
    ID3D11DeviceContext_Unmap(p->context, (ID3D11Resource *)p->pixels, 0);
    return 0;
}
