#define COBJMACROS
#define INITGUID
#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>

static ULONGLONG fake_ticks(void);
static DWORD fake_wait(HANDLE ready, DWORD ms);
static HRESULT fake_create(REFCLSID kind, LPUNKNOWN outer, DWORD context, REFIID wanted, LPVOID *out);

#define GetTickCount64 fake_ticks
#define WaitForSingleObject fake_wait
#define CoCreateInstance fake_create
#include "sink_windows.c"
#undef NDEBUG
#include <assert.h>

#define FAKE_CAPACITY 9600u
#define FAKE_RATE 48000u

static struct {
    ULONGLONG now;
    UINT32 queued;
    UINT64 played;
    UINT32 plays_per_wait;
    IMMNotificationClient *watcher;
    int waits, running, resets, living, stopping, no_device, lost;
} fake;

static BYTE fake_room[FAKE_CAPACITY * BYM_FRAME_BYTES];

static ULONGLONG fake_ticks(void) { return fake.now; }

static DWORD fake_wait(HANDLE ready, DWORD ms) {
    (void)ready;
    fake.waits++;
    fake.now += ms;
    UINT32 heard = !fake.running ? 0 : fake.queued < fake.plays_per_wait ? fake.queued : fake.plays_per_wait;
    fake.queued -= heard;
    fake.played += heard;
    return WAIT_TIMEOUT;
}

static HRESULT lend(void *object, void **out) {
    fake.living++;
    *out = object;
    return S_OK;
}

static ULONG give_back(void) { return (ULONG)--fake.living; }

static ULONG STDMETHODCALLTYPE release_clock(IAudioClock *c) { (void)c; return give_back(); }
static ULONG STDMETHODCALLTYPE release_render(IAudioRenderClient *r) { (void)r; return give_back(); }
static ULONG STDMETHODCALLTYPE release_client(IAudioClient *c) { (void)c; return give_back(); }
static ULONG STDMETHODCALLTYPE release_device(IMMDevice *d) { (void)d; return give_back(); }
static ULONG STDMETHODCALLTYPE release_devices(IMMDeviceEnumerator *e) { (void)e; return give_back(); }

static HRESULT STDMETHODCALLTYPE clock_rate(IAudioClock *c, UINT64 *rate) {
    (void)c;
    *rate = FAKE_RATE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE clock_position(IAudioClock *c, UINT64 *at, UINT64 *when) {
    (void)c, (void)when;
    *at = fake.played;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE lend_room(IAudioRenderClient *r, UINT32 frames, BYTE **room) {
    (void)r;
    assert(fake.queued + frames <= FAKE_CAPACITY);
    *room = fake_room;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE take_room(IAudioRenderClient *r, UINT32 frames, DWORD flags) {
    (void)r, (void)flags;
    fake.queued += frames;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE set_up(IAudioClient *c, AUDCLNT_SHAREMODE mode, DWORD flags, REFERENCE_TIME length, REFERENCE_TIME period, const WAVEFORMATEX *format, LPCGUID session) {
    (void)c, (void)length, (void)period, (void)session;
    assert(mode == AUDCLNT_SHAREMODE_SHARED && (flags & AUDCLNT_STREAMFLAGS_EVENTCALLBACK));
    assert(format->nSamplesPerSec == FAKE_RATE && format->nChannels == 2);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE tell_capacity(IAudioClient *c, UINT32 *frames) {
    (void)c;
    *frames = FAKE_CAPACITY;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE tell_queued(IAudioClient *c, UINT32 *frames) {
    (void)c;
    *frames = fake.queued;
    return fake.lost ? AUDCLNT_E_DEVICE_INVALIDATED : S_OK;
}

static HRESULT STDMETHODCALLTYPE run(IAudioClient *c) {
    (void)c;
    fake.running = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE rest(IAudioClient *c) {
    (void)c;
    fake.running = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE empty(IAudioClient *c) {
    (void)c;
    assert(!fake.running);
    fake.queued = 0;
    fake.played = 0;
    fake.resets++;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE take_event(IAudioClient *c, HANDLE ready) {
    (void)c;
    return ready ? S_OK : E_INVALIDARG;
}

static IAudioClockVtbl clock_calls = { .Release = release_clock, .GetFrequency = clock_rate, .GetPosition = clock_position };
static IAudioClock fake_clock = { &clock_calls };
static IAudioRenderClientVtbl render_calls = { .Release = release_render, .GetBuffer = lend_room, .ReleaseBuffer = take_room };
static IAudioRenderClient fake_render = { &render_calls };

static HRESULT STDMETHODCALLTYPE lend_service(IAudioClient *c, REFIID wanted, void **out) {
    (void)c;
    return lend(IsEqualIID(wanted, &IID_IAudioClock) ? (void *)&fake_clock : (void *)&fake_render, out);
}

static IAudioClientVtbl client_calls = {
    .Release = release_client,
    .Initialize = set_up,
    .GetBufferSize = tell_capacity,
    .GetCurrentPadding = tell_queued,
    .Start = run,
    .Stop = rest,
    .Reset = empty,
    .SetEventHandle = take_event,
    .GetService = lend_service,
};
static IAudioClient fake_client = { &client_calls };

static HRESULT STDMETHODCALLTYPE lend_client(IMMDevice *d, REFIID wanted, DWORD context, PROPVARIANT *how, void **out) {
    (void)d, (void)wanted, (void)context, (void)how;
    return lend(&fake_client, out);
}

static IMMDeviceVtbl device_calls = { .Release = release_device, .Activate = lend_client };
static IMMDevice fake_device = { &device_calls };

static HRESULT STDMETHODCALLTYPE lend_device(IMMDeviceEnumerator *e, EDataFlow flow, ERole role, IMMDevice **out) {
    (void)e, (void)flow, (void)role;
    return fake.no_device ? HRESULT_FROM_WIN32(ERROR_NOT_FOUND) : lend(&fake_device, (void **)out);
}

static HRESULT STDMETHODCALLTYPE take_watcher(IMMDeviceEnumerator *e, IMMNotificationClient *watcher) {
    (void)e;
    fake.watcher = watcher;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE drop_watcher(IMMDeviceEnumerator *e, IMMNotificationClient *watcher) {
    (void)e;
    assert(fake.watcher == watcher);
    fake.watcher = NULL;
    return S_OK;
}

static IMMDeviceEnumeratorVtbl devices_calls = {
    .Release = release_devices,
    .GetDefaultAudioEndpoint = lend_device,
    .RegisterEndpointNotificationCallback = take_watcher,
    .UnregisterEndpointNotificationCallback = drop_watcher,
};
static IMMDeviceEnumerator fake_devices = { &devices_calls };

static HRESULT fake_create(REFCLSID kind, LPUNKNOWN outer, DWORD context, REFIID wanted, LPVOID *out) {
    (void)outer, (void)context, (void)wanted;
    assert(IsEqualCLSID(kind, &CLSID_MMDeviceEnumerator));
    return lend(&fake_devices, out);
}

static int stop_now(void *opaque) {
    (void)opaque;
    return fake.stopping;
}

static BymSink *try_sink(char *err, int32_t cap) {
    return bym_sink_open((int32_t)FAKE_RATE, (BymStop){ stop_now, NULL }, err, cap);
}

static BymSink *fresh_sink(UINT32 plays_per_wait) {
    memset(&fake, 0, sizeof(fake));
    fake.plays_per_wait = plays_per_wait;
    BymSink *s = try_sink(NULL, 0);
    assert(s);
    return s;
}

static void close_sink(BymSink *s) {
    bym_sink_close(s);
    assert(fake.living == 0 && !fake.watcher && !fake.running);
}

static const float pcm[FAKE_CAPACITY * 2 * 2];

static void writes_wait_for_room_and_latency_follows_the_clock(void) {
    BymSink *s = fresh_sink(2400);
    assert(bym_sink_write(s, pcm, FAKE_CAPACITY, NULL, 0) == 0);
    assert(fake.running && fake.waits == 0 && bym_sink_latency_ms(s) == 200);
    assert(bym_sink_write(s, pcm, 2400, NULL, 0) == 0);
    assert(fake.waits == 1 && bym_sink_latency_ms(s) == 200);
    bym_sink_drain(s);
    assert(fake.queued == 0 && fake.waits == 5 && bym_sink_latency_ms(s) == 0);
    close_sink(s);
}

static void pause_rests_the_device_and_flush_releases_it(void) {
    BymSink *s = fresh_sink(0);
    bym_sink_hold(s, 1);
    assert(bym_sink_write(s, pcm, 480, NULL, 0) == 0);
    assert(!fake.running);
    bym_sink_hold(s, 0);
    assert(fake.running);
    bym_sink_hold(s, 1);
    assert(!fake.running);
    bym_sink_flush(s);
    assert(fake.resets == 1 && bym_sink_latency_ms(s) == 0);
    assert(bym_sink_write(s, pcm, 480, NULL, 0) == 0);
    assert(fake.running);
    close_sink(s);
}

static void a_silent_device_ends_write_and_drain(void) {
    BymSink *s = fresh_sink(0);
    char err[64];
    assert(bym_sink_write(s, pcm, FAKE_CAPACITY + 1, err, 64) < 0);
    assert(strcmp(err, "audio output stalled") == 0 && fake.now == BYM_STALL_MS);
    bym_sink_drain(s);
    assert(fake.now == BYM_STALL_MS + BYM_DRAIN_MS);
    close_sink(s);
}

static void stop_does_not_wait(void) {
    BymSink *s = fresh_sink(0);
    fake.stopping = 1;
    assert(bym_sink_write(s, pcm, 480, NULL, 0) < 0);
    assert(fake.waits == 0);
    close_sink(s);
}

static void a_lost_device_fails_the_write(void) {
    BymSink *s = fresh_sink(0);
    char err[64];
    fake.lost = 1;
    assert(bym_sink_write(s, pcm, 480, err, 64) < 0);
    assert(strcmp(err, "WASAPI error 0x88890004") == 0 && fake.waits == 0);
    close_sink(s);
}

static void a_new_default_device_fails_the_write(void) {
    BymSink *s = fresh_sink(0);
    fake.watcher->lpVtbl->OnDefaultDeviceChanged(fake.watcher, eCapture, eMultimedia, NULL);
    fake.watcher->lpVtbl->OnDefaultDeviceChanged(fake.watcher, eRender, eCommunications, NULL);
    assert(bym_sink_write(s, pcm, 480, NULL, 0) == 0);
    fake.watcher->lpVtbl->OnDefaultDeviceChanged(fake.watcher, eRender, eMultimedia, NULL);
    assert(bym_sink_write(s, pcm, 480, NULL, 0) < 0);
    close_sink(s);
}

static void no_device_is_told_and_leaves_nothing_open(void) {
    memset(&fake, 0, sizeof(fake));
    fake.no_device = 1;
    char err[64] = "";
    assert(!try_sink(err, 64));
    assert(strcmp(err, "WASAPI error 0x80070490") == 0);
    assert(fake.living == 0 && !fake.watcher);
}

int main(void) {
    writes_wait_for_room_and_latency_follows_the_clock();
    pause_rests_the_device_and_flush_releases_it();
    a_silent_device_ends_write_and_drain();
    stop_does_not_wait();
    a_lost_device_fails_the_write();
    a_new_default_device_fails_the_write();
    no_device_is_told_and_leaves_nothing_open();
    return 0;
}
