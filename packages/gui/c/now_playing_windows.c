// Windows' media panel, lock screen controls and media keys.
#define COBJMACROS
#include "now_playing.h"
#include "bell.h"
#include "taskbar_windows.h"

#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <shcore.h>
#include <shlwapi.h>
#include <windows.media.h>
#include <windows.storage.streams.h>
#include <systemmediatransportcontrolsinterop.h>

#define MEDIA(name) __x_ABI_CWindows_CMedia_C##name
#define STREAMS(name) __x_ABI_CWindows_CStorage_CStreams_C##name

typedef MEDIA(ISystemMediaTransportControls) Controls;
typedef MEDIA(ISystemMediaTransportControls2) Controls2;
typedef MEDIA(ISystemMediaTransportControlsDisplayUpdater) Updater;
typedef MEDIA(ISystemMediaTransportControlsTimelineProperties) Timeline;
typedef MEDIA(ISystemMediaTransportControlsButtonPressedEventArgs) Pressed;
typedef MEDIA(IPlaybackPositionChangeRequestedEventArgs) Sought;
typedef __FITypedEventHandler_2_Windows__CMedia__CSystemMediaTransportControls_Windows__CMedia__CSystemMediaTransportControlsButtonPressedEventArgs PressHandler;
typedef __FITypedEventHandler_2_Windows__CMedia__CSystemMediaTransportControls_Windows__CMedia__CPlaybackPositionChangeRequestedEventArgs SeekHandler;
typedef STREAMS(IRandomAccessStreamReference) Picture;

static const GUID ID_INTEROP = {0xddb0472d, 0xc911, 0x4a1f, {0x86, 0xd9, 0xdc, 0x3d, 0x71, 0xa9, 0x5f, 0x5a}};
static const GUID ID_CONTROLS = {0x99fa3ff4, 0x1742, 0x42a6, {0x90, 0x2e, 0x08, 0x7d, 0x41, 0xf9, 0x65, 0xec}};
static const GUID ID_CONTROLS2 = {0xea98d2f6, 0x7f3c, 0x4af2, {0xa5, 0x86, 0x72, 0x88, 0x98, 0x08, 0xef, 0xb1}};
static const GUID ID_TIMELINE = {0x5125316a, 0xc3a2, 0x475b, {0x85, 0x07, 0x93, 0x53, 0x4d, 0xc8, 0x8f, 0x15}};
static const GUID ID_MUSIC2 = {0x00368462, 0x97d3, 0x44b9, {0xb0, 0x0f, 0x00, 0x8a, 0xfc, 0xef, 0xaf, 0x18}};
static const GUID ID_PRESSED = {0x0557e996, 0x7b23, 0x5bae, {0xaa, 0x81, 0xea, 0x0d, 0x67, 0x11, 0x43, 0xa4}};
static const GUID ID_SOUGHT = {0x44e34f15, 0xbdc0, 0x50a7, {0xac, 0xe4, 0x39, 0xe9, 0x1f, 0xb7, 0x53, 0xf1}};
static const GUID ID_REFERENCES = {0x857309dc, 0x3fbf, 0x4e7d, {0x98, 0x6f, 0xef, 0x3b, 0x1a, 0x07, 0xa9, 0x64}};
static const GUID ID_STREAM = {0x905a0fe1, 0xbc53, 0x11df, {0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const GUID ID_AGILE = {0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
static const GUID ID_UNKNOWN = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};

enum { ORDERS_KEPT = 16, TICKS_PER_MS = 10000, BMP_HEAD = 54 };

// Windows calls the handlers below on its own threads.
static struct {
    SRWLOCK lock;
    BymNowOrder orders[ORDERS_KEPT];
    uint32_t count, allows;
    int open;
} desk = { .lock = SRWLOCK_INIT };

static Controls *controls;
static Controls2 *controls2;
static Updater *updater;
static Picture *picture;

void *bym_glass_main_window(void);

int bym_now_press(uint32_t kind, uint32_t needs, uint64_t pos_ms) {
    AcquireSRWLockExclusive(&desk.lock);
    int taken = desk.open && (desk.allows & needs) && desk.count < ORDERS_KEPT;
    if (taken) desk.orders[desk.count++] = (BymNowOrder){ .pos_ms = pos_ms, .kind = kind };
    ReleaseSRWLockExclusive(&desk.lock);
    if (taken) bym_bell_ring(-1);
    return taken;
}

static void reset_desk(int open) {
    AcquireSRWLockExclusive(&desk.lock);
    desk.open = open;
    desk.count = desk.allows = 0;
    ReleaseSRWLockExclusive(&desk.lock);
}

static ULONG STDMETHODCALLTYPE keep(PressHandler *self) { (void)self; return 2; }

static HRESULT offer(void *self, REFIID wanted, const GUID *own, void **out) {
    int known = IsEqualGUID(wanted, own) || IsEqualGUID(wanted, &ID_UNKNOWN) || IsEqualGUID(wanted, &ID_AGILE);
    *out = known ? self : NULL;
    return known ? S_OK : E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE offer_press(PressHandler *self, REFIID wanted, void **out) { return offer(self, wanted, &ID_PRESSED, out); }

static HRESULT STDMETHODCALLTYPE on_press(PressHandler *self, Controls *sender, Pressed *args) {
    (void)self, (void)sender;
    enum MEDIA(SystemMediaTransportControlsButton) button;
    if (FAILED(args->lpVtbl->get_Button(args, &button))) return S_OK;
    switch ((int)button) {
        case 0: bym_now_press(BYM_ORDER_PLAY, BYM_CAN_PLAY, 0); break;
        case 1: bym_now_press(BYM_ORDER_PAUSE, BYM_CAN_PLAY, 0); break;
        case 6: bym_now_press(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0); break;
        case 7: bym_now_press(BYM_ORDER_PREV, BYM_CAN_PREV, 0); break;
    }
    return S_OK;
}

static ULONG STDMETHODCALLTYPE keep_seek(SeekHandler *self) { (void)self; return 2; }

static HRESULT STDMETHODCALLTYPE offer_seek(SeekHandler *self, REFIID wanted, void **out) { return offer(self, wanted, &ID_SOUGHT, out); }

static HRESULT STDMETHODCALLTYPE on_seek(SeekHandler *self, Controls *sender, Sought *args) {
    (void)self, (void)sender;
    struct __x_ABI_CWindows_CFoundation_CTimeSpan at;
    if (SUCCEEDED(args->lpVtbl->get_RequestedPlaybackPosition(args, &at)) && at.Duration >= 0)
        bym_now_press(BYM_ORDER_SEEK, BYM_CAN_SEEK, (uint64_t)at.Duration / TICKS_PER_MS);
    return S_OK;
}

static __typeof__(*((PressHandler *)0)->lpVtbl) press_table = { offer_press, keep, keep, on_press };
static __typeof__(*((SeekHandler *)0)->lpVtbl) seek_table = { offer_seek, keep_seek, keep_seek, on_seek };
static PressHandler press_handler = { &press_table };
static SeekHandler seek_handler = { &seek_table };

static HSTRING name_of(const WCHAR *text) {
    HSTRING made = NULL;
    WindowsCreateString(text, (UINT32)lstrlenW(text), &made);
    return made;
}

static HSTRING text_of(const uint8_t *bytes, size_t len) {
    HSTRING_BUFFER room;
    WCHAR *out;
    HSTRING made = NULL;
    int wide = len && len < 1 << 20 ? MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes, (int)len, NULL, 0) : 0;
    if (wide <= 0 || FAILED(WindowsPreallocateStringBuffer((UINT32)wide, &out, &room))) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes, (int)len, out, wide);
    if (FAILED(WindowsPromoteStringBuffer(room, &made))) WindowsDeleteStringBuffer(room);
    return made;
}

static void *factory(const WCHAR *class_name, const GUID *id) {
    HSTRING name = name_of(class_name);
    void *made = NULL;
    if (FAILED(RoGetActivationFactory(name, id, &made))) made = NULL;
    WindowsDeleteString(name);
    return made;
}

static void let_go(void) {
    if (picture) IUnknown_Release((IUnknown *)picture);
    if (updater) IUnknown_Release((IUnknown *)updater);
    if (controls2) IUnknown_Release((IUnknown *)controls2);
    if (controls) IUnknown_Release((IUnknown *)controls);
    picture = NULL, updater = NULL, controls2 = NULL, controls = NULL;
}

// The panel belongs to a window, so it can only be had once the window is open.
static int attach(void) {
    if (controls) return 1;
    HWND window = bym_glass_main_window();
    if (!window) return 0;
    ISystemMediaTransportControlsInterop *interop = factory(L"Windows.Media.SystemMediaTransportControls", &ID_INTEROP);
    if (!interop) return 0;
    HRESULT got = ISystemMediaTransportControlsInterop_GetForWindow(interop, window, &ID_CONTROLS, (void **)&controls);
    ISystemMediaTransportControlsInterop_Release(interop);
    EventRegistrationToken token;
    if (FAILED(got) || FAILED(controls->lpVtbl->get_DisplayUpdater(controls, &updater)) ||
        FAILED(controls->lpVtbl->QueryInterface(controls, &ID_CONTROLS2, (void **)&controls2)) ||
        FAILED(controls->lpVtbl->add_ButtonPressed(controls, &press_handler, &token)) ||
        FAILED(controls2->lpVtbl->add_PlaybackPositionChangeRequested(controls2, &seek_handler, &token))) {
        let_go();
        return 0;
    }
    return 1;
}

int32_t bym_now_open(int32_t wake_fd) {
    (void)wake_fd;
    bym_now_close();
    HRESULT ready = RoInitialize(RO_INIT_SINGLETHREADED);
    if (FAILED(ready) && ready != RPC_E_CHANGED_MODE) return 0;
    reset_desk(1);
    return 1;
}

static void clear_panel(void) {
    if (!controls) return;
    bym_taskbar_show(bym_glass_main_window(), &(BymNowFacts){0});
    updater->lpVtbl->ClearAll(updater);
    updater->lpVtbl->Update(updater);
    controls->lpVtbl->put_PlaybackStatus(controls, MediaPlaybackStatus_Closed);
    controls->lpVtbl->put_IsEnabled(controls, FALSE);
}

void bym_now_close(void) {
    reset_desk(0);
    clear_panel();
    bym_taskbar_close();
    let_go();
}

static void set_allows(uint32_t allows) {
    AcquireSRWLockExclusive(&desk.lock);
    desk.allows = allows;
    ReleaseSRWLockExclusive(&desk.lock);
    if (!controls) return;
    controls->lpVtbl->put_IsPlayEnabled(controls, (allows & BYM_CAN_PLAY) != 0);
    controls->lpVtbl->put_IsPauseEnabled(controls, (allows & BYM_CAN_PLAY) != 0);
    controls->lpVtbl->put_IsNextEnabled(controls, (allows & BYM_CAN_NEXT) != 0);
    controls->lpVtbl->put_IsPreviousEnabled(controls, (allows & BYM_CAN_PREV) != 0);
}

static void show_words(HSTRING title, HSTRING artist, HSTRING album) {
    MEDIA(IMusicDisplayProperties) *music = NULL;
    MEDIA(IMusicDisplayProperties2) *more = NULL;
    updater->lpVtbl->put_Type(updater, MediaPlaybackType_Music);
    if (FAILED(updater->lpVtbl->get_MusicProperties(updater, &music))) return;
    music->lpVtbl->put_Title(music, title);
    music->lpVtbl->put_Artist(music, artist);
    if (SUCCEEDED(music->lpVtbl->QueryInterface(music, &ID_MUSIC2, (void **)&more))) {
        more->lpVtbl->put_AlbumTitle(more, album);
        more->lpVtbl->Release(more);
    }
    music->lpVtbl->Release(music);
}

static void show_place(const BymNowFacts *facts) {
    HSTRING name = name_of(L"Windows.Media.SystemMediaTransportControlsTimelineProperties");
    IInspectable *made = NULL;
    Timeline *line = NULL;
    if (SUCCEEDED(RoActivateInstance(name, &made))) IInspectable_QueryInterface(made, &ID_TIMELINE, (void **)&line);
    WindowsDeleteString(name);
    if (made) IInspectable_Release(made);
    if (!line) return;
    struct __x_ABI_CWindows_CFoundation_CTimeSpan zero = {0}, at = {(INT64)facts->pos_ms * TICKS_PER_MS}, end = {(INT64)facts->dur_ms * TICKS_PER_MS};
    if (facts->allows & BYM_ON_AIR) at = end = zero;
    int seeks = (facts->allows & BYM_CAN_SEEK) != 0;
    line->lpVtbl->put_StartTime(line, zero);
    line->lpVtbl->put_EndTime(line, end);
    line->lpVtbl->put_MinSeekTime(line, seeks ? zero : at);
    line->lpVtbl->put_MaxSeekTime(line, seeks ? end : at);
    line->lpVtbl->put_Position(line, at);
    controls2->lpVtbl->UpdateTimelineProperties(controls2, line);
    line->lpVtbl->Release(line);
}

void bym_now_show(const uint8_t *title, size_t title_len, const uint8_t *artist, size_t artist_len,
                  const uint8_t *album, size_t album_len, const BymNowFacts *facts) {
    if (!desk.open) return;
    if (facts->state != BYM_NOW_STOPPED && !attach()) return;
    set_allows(facts->allows);
    if (facts->state == BYM_NOW_STOPPED) return clear_panel();
    HSTRING words[] = { text_of(title, title_len), text_of(artist, artist_len), text_of(album, album_len) };
    controls->lpVtbl->put_IsEnabled(controls, TRUE);
    show_words(words[0], words[1], words[2]);
    for (int i = 0; i < 3; i++) WindowsDeleteString(words[i]);
    updater->lpVtbl->put_Thumbnail(updater, picture);
    updater->lpVtbl->Update(updater);
    controls->lpVtbl->put_PlaybackStatus(controls, facts->state == BYM_NOW_PAUSED ? MediaPlaybackStatus_Paused : MediaPlaybackStatus_Playing);
    controls2->lpVtbl->put_PlaybackRate(controls2, facts->speed / 100.0);
    show_place(facts);
    bym_taskbar_show(bym_glass_main_window(), facts);
}

static void put32(uint8_t *out, uint32_t x) { memcpy(out, &x, 4); }

static uint8_t *bitmap_of(const uint8_t *rgba, uint32_t side, UINT *size) {
    UINT pixels = side * side * 4;
    uint8_t *out = calloc(1, BMP_HEAD + pixels);
    if (!out) return NULL;
    *size = BMP_HEAD + pixels;
    out[0] = 'B', out[1] = 'M';
    put32(out + 2, *size);
    put32(out + 10, BMP_HEAD);
    put32(out + 14, 40);
    put32(out + 18, side);
    put32(out + 22, side);
    out[26] = 1, out[28] = 32;
    for (uint32_t y = 0; y < side; y++)
        for (uint32_t x = 0; x < side; x++) {
            const uint8_t *from = rgba + ((size_t)(side - 1 - y) * side + x) * 4;
            uint8_t *to = out + BMP_HEAD + ((size_t)y * side + x) * 4;
            to[0] = from[2], to[1] = from[1], to[2] = from[0], to[3] = 255;
        }
    return out;
}

static Picture *picture_of(IStream *bytes) {
    STREAMS(IRandomAccessStreamReferenceStatics) *maker = factory(L"Windows.Storage.Streams.RandomAccessStreamReference", &ID_REFERENCES);
    STREAMS(IRandomAccessStream) *stream = NULL;
    Picture *made = NULL;
    if (maker && SUCCEEDED(CreateRandomAccessStreamOverStream(bytes, BSOS_DEFAULT, &ID_STREAM, (void **)&stream))) {
        if (FAILED(maker->lpVtbl->CreateFromStream(maker, stream, &made))) made = NULL;
        stream->lpVtbl->Release(stream);
    }
    if (maker) maker->lpVtbl->Release(maker);
    return made;
}

void bym_now_art(const uint8_t *rgba, size_t len, uint32_t side) {
    if (picture) picture->lpVtbl->Release(picture);
    picture = NULL;
    if (!side || side > 4096 || len != (size_t)side * side * 4) return;
    UINT size = 0;
    uint8_t *bitmap = bitmap_of(rgba, side, &size);
    IStream *bytes = bitmap ? SHCreateMemStream(bitmap, size) : NULL;
    free(bitmap);
    if (!bytes) return;
    picture = picture_of(bytes);
    IStream_Release(bytes);
}

int32_t bym_now_take(BymNowOrder *out) {
    AcquireSRWLockExclusive(&desk.lock);
    int any = desk.count > 0;
    if (any) {
        *out = desk.orders[0];
        memmove(desk.orders, desk.orders + 1, --desk.count * sizeof(BymNowOrder));
    }
    ReleaseSRWLockExclusive(&desk.lock);
    return any;
}
