#define COBJMACROS
#define INITGUID

#include "sink.h"

#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYM_FRAME_BYTES 8u
#define BYM_TICK_MS 50u
#define BYM_STALL_MS 4000u
#define BYM_DRAIN_MS 2000u
#define BYM_BUFFER_100NS 2000000

DEFINE_GUID(CLSID_MMDeviceEnumerator, 0xbcde0395, 0xe52f, 0x467c, 0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e);
DEFINE_GUID(IID_IMMDeviceEnumerator, 0xa95664d2, 0x9614, 0x4f35, 0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6);
DEFINE_GUID(IID_IMMNotificationClient, 0x7991eec9, 0x7e89, 0x4d85, 0x83, 0x90, 0x6c, 0x70, 0x3c, 0xec, 0x60, 0xc0);
DEFINE_GUID(IID_IAudioClient, 0x1cb9ad4c, 0xdbfa, 0x4c32, 0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2);
DEFINE_GUID(IID_IAudioRenderClient, 0xf294acfc, 0x3146, 0x4483, 0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2);
DEFINE_GUID(IID_IAudioClock, 0xcd63314f, 0x3fba, 0x4a1b, 0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7);

typedef struct {
    IMMNotificationClient base;
    atomic_int moved;
} Watcher;

struct BymSink {
    IMMDeviceEnumerator *devices;
    IAudioClient *client;
    IAudioRenderClient *render;
    IAudioClock *clock;
    HANDLE ready;
    SRWLOCK mu;
    Watcher watcher;
    BymStop stop;
    int64_t written;
    UINT64 clock_rate;
    UINT32 capacity;
    int32_t rate;
    int32_t com;
    int32_t watching;
    int32_t started;
    int32_t held;
};

typedef int32_t (*Ready)(BymSink *s, UINT32 queued);

static HRESULT STDMETHODCALLTYPE watcher_query(IMMNotificationClient *self, REFIID wanted, void **out) {
    int known = IsEqualIID(wanted, &IID_IUnknown) || IsEqualIID(wanted, &IID_IMMNotificationClient);
    *out = known ? self : NULL;
    return known ? S_OK : E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE watcher_ref(IMMNotificationClient *self) {
    (void)self;
    return 1;
}

static HRESULT STDMETHODCALLTYPE on_state(IMMNotificationClient *self, LPCWSTR id, DWORD state) {
    (void)self, (void)id, (void)state;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_device(IMMNotificationClient *self, LPCWSTR id) {
    (void)self, (void)id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_default(IMMNotificationClient *self, EDataFlow flow, ERole role, LPCWSTR id) {
    (void)id;
    if (flow == eRender && role == eMultimedia) atomic_store(&((Watcher *)self)->moved, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_property(IMMNotificationClient *self, LPCWSTR id, const PROPERTYKEY key) {
    (void)self, (void)id, (void)key;
    return S_OK;
}

static IMMNotificationClientVtbl watcher_calls = {
    watcher_query, watcher_ref, watcher_ref, on_state, on_device, on_device, on_default, on_property,
};

static void put_err(char *buf, int32_t cap, HRESULT hr) {
    if (!buf || cap <= 0) return;
    if (SUCCEEDED(hr)) snprintf(buf, (size_t)cap, "audio output stalled");
    else snprintf(buf, (size_t)cap, "WASAPI error 0x%08lx", (unsigned long)hr);
}

static int32_t is_stopped(BymSink *s) {
    return s->stop.callback && s->stop.callback(s->stop.opaque);
}

static HRESULT watch_default(BymSink *s) {
    s->watcher.base.lpVtbl = &watcher_calls;
    HRESULT hr = IMMDeviceEnumerator_RegisterEndpointNotificationCallback(s->devices, &s->watcher.base);
    s->watching = SUCCEEDED(hr);
    return hr;
}

static HRESULT open_client(BymSink *s) {
    IMMDevice *device = NULL;
    HRESULT hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(s->devices, eRender, eMultimedia, &device);
    if (FAILED(hr)) return hr;
    hr = IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&s->client);
    IMMDevice_Release(device);
    return hr;
}

static HRESULT start_client(BymSink *s) {
    WAVEFORMATEX format = {
        .wFormatTag = WAVE_FORMAT_IEEE_FLOAT,
        .nChannels = 2,
        .nSamplesPerSec = (DWORD)s->rate,
        .nAvgBytesPerSec = (DWORD)s->rate * BYM_FRAME_BYTES,
        .nBlockAlign = BYM_FRAME_BYTES,
        .wBitsPerSample = 32,
    };
    DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    HRESULT hr = IAudioClient_Initialize(s->client, AUDCLNT_SHAREMODE_SHARED, flags, BYM_BUFFER_100NS, 0, &format, NULL);
    if (SUCCEEDED(hr)) hr = IAudioClient_SetEventHandle(s->client, s->ready);
    if (SUCCEEDED(hr)) hr = IAudioClient_GetBufferSize(s->client, &s->capacity);
    return hr;
}

static HRESULT open_services(BymSink *s) {
    HRESULT hr = IAudioClient_GetService(s->client, &IID_IAudioRenderClient, (void **)&s->render);
    if (SUCCEEDED(hr)) hr = IAudioClient_GetService(s->client, &IID_IAudioClock, (void **)&s->clock);
    if (SUCCEEDED(hr)) hr = IAudioClock_GetFrequency(s->clock, &s->clock_rate);
    return hr;
}

static HRESULT connect_output(BymSink *s) {
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    s->com = SUCCEEDED(hr);
    s->ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!s->ready) return E_OUTOFMEMORY;
    hr = CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&s->devices);
    if (SUCCEEDED(hr)) hr = watch_default(s);
    if (SUCCEEDED(hr)) hr = open_client(s);
    if (SUCCEEDED(hr)) hr = start_client(s);
    return SUCCEEDED(hr) ? open_services(s) : hr;
}

BymSink *bym_sink_open(int32_t sample_rate, BymStop stop, char *err_buf, int32_t err_cap) {
    BymSink *s = (BymSink *)calloc(1, sizeof(BymSink));
    if (!s) return NULL;
    InitializeSRWLock(&s->mu);
    s->rate = sample_rate;
    s->stop = stop;
    HRESULT hr = connect_output(s);
    if (SUCCEEDED(hr)) return s;
    put_err(err_buf, err_cap, hr);
    bym_sink_close(s);
    return NULL;
}

static HRESULT count_queued(BymSink *s, UINT32 *queued) {
    if (atomic_load(&s->watcher.moved)) return AUDCLNT_E_DEVICE_INVALIDATED;
    return IAudioClient_GetCurrentPadding(s->client, queued);
}

static int32_t is_held(BymSink *s) {
    AcquireSRWLockShared(&s->mu);
    int32_t held = s->held;
    ReleaseSRWLockShared(&s->mu);
    return held;
}

static HRESULT await(BymSink *s, Ready ready, DWORD limit_ms) {
    ULONGLONG since = GetTickCount64();
    while (!is_stopped(s)) {
        UINT32 queued = 0;
        HRESULT hr = count_queued(s, &queued);
        if (FAILED(hr)) return hr;
        if (ready(s, queued)) return S_OK;
        if (is_held(s)) since = GetTickCount64();
        else if (GetTickCount64() - since >= limit_ms) return S_FALSE;
        WaitForSingleObject(s->ready, BYM_TICK_MS);
    }
    return S_FALSE;
}

static int32_t has_room(BymSink *s, UINT32 queued) {
    return queued < s->capacity;
}

static int32_t is_drained(BymSink *s, UINT32 queued) {
    return queued == 0 && bym_sink_latency_ms(s) == 0;
}

static HRESULT start_if_due(BymSink *s) {
    if (s->started || s->held) return S_OK;
    HRESULT hr = IAudioClient_Start(s->client);
    s->started = SUCCEEDED(hr);
    return hr;
}

static HRESULT put_frames(BymSink *s, const float *pcm, UINT32 frames) {
    BYTE *room = NULL;
    HRESULT hr = IAudioRenderClient_GetBuffer(s->render, frames, &room);
    if (FAILED(hr)) return hr;
    memcpy(room, pcm, (size_t)frames * BYM_FRAME_BYTES);
    hr = IAudioRenderClient_ReleaseBuffer(s->render, frames, 0);
    if (FAILED(hr)) return hr;
    s->written += frames;
    return start_if_due(s);
}

static HRESULT write_some(BymSink *s, const float *pcm, UINT32 left, UINT32 *taken) {
    HRESULT hr = await(s, has_room, BYM_STALL_MS);
    if (hr != S_OK) return hr;
    AcquireSRWLockExclusive(&s->mu);
    UINT32 queued = 0;
    hr = count_queued(s, &queued);
    UINT32 room = s->capacity - queued;
    *taken = left < room ? left : room;
    if (SUCCEEDED(hr)) hr = put_frames(s, pcm, *taken);
    ReleaseSRWLockExclusive(&s->mu);
    return hr;
}

int32_t bym_sink_write(BymSink *s, const float *pcm, int32_t frames, char *err_buf, int32_t err_cap) {
    if (!s || frames <= 0) return 0;
    UINT32 left = (UINT32)frames;
    while (left > 0) {
        UINT32 taken = 0;
        HRESULT hr = write_some(s, pcm, left, &taken);
        if (hr != S_OK) {
            put_err(err_buf, err_cap, hr);
            return -1;
        }
        pcm += (size_t)taken * 2;
        left -= taken;
    }
    return 0;
}

int64_t bym_sink_latency_ms(BymSink *s) {
    if (!s) return 0;
    UINT64 at = 0;
    AcquireSRWLockShared(&s->mu);
    HRESULT hr = IAudioClock_GetPosition(s->clock, &at, NULL);
    int64_t written_ms = s->written * 1000 / s->rate;
    ReleaseSRWLockShared(&s->mu);
    int64_t played_ms = SUCCEEDED(hr) ? (int64_t)(at * 1000 / s->clock_rate) : 0;
    return played_ms < written_ms ? written_ms - played_ms : 0;
}

void bym_sink_warm(void) {}

void bym_sink_hold(BymSink *s, int32_t on) {
    if (!s) return;
    AcquireSRWLockExclusive(&s->mu);
    s->held = on != 0;
    if (s->held && s->started) {
        IAudioClient_Stop(s->client);
        s->started = 0;
    } else if (s->written > 0) {
        start_if_due(s);
    }
    ReleaseSRWLockExclusive(&s->mu);
    bym_sink_wake(s);
}

void bym_sink_wake(BymSink *s) {
    if (s) SetEvent(s->ready);
}

void bym_sink_flush(BymSink *s) {
    if (!s) return;
    AcquireSRWLockExclusive(&s->mu);
    IAudioClient_Stop(s->client);
    IAudioClient_Reset(s->client);
    s->started = 0;
    s->held = 0;
    s->written = 0;
    ReleaseSRWLockExclusive(&s->mu);
    bym_sink_wake(s);
}

void bym_sink_drain(BymSink *s) {
    if (!s) return;
    await(s, is_drained, BYM_DRAIN_MS);
    bym_sink_flush(s);
}

static void drop_client(BymSink *s) {
    if (s->clock) IAudioClock_Release(s->clock);
    if (s->render) IAudioRenderClient_Release(s->render);
    if (!s->client) return;
    IAudioClient_Stop(s->client);
    IAudioClient_Release(s->client);
}

static void drop_devices(BymSink *s) {
    if (!s->devices) return;
    if (s->watching) IMMDeviceEnumerator_UnregisterEndpointNotificationCallback(s->devices, &s->watcher.base);
    IMMDeviceEnumerator_Release(s->devices);
}

void bym_sink_close(BymSink *s) {
    if (!s) return;
    drop_client(s);
    drop_devices(s);
    if (s->ready) CloseHandle(s->ready);
    if (s->com) CoUninitialize();
    free(s);
}
