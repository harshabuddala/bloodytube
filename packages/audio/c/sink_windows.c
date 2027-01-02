#include "sink.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS 6
#define FRAMES 8192
#define FRAME_BYTES (2 * sizeof(float))
typedef struct { WAVEHDR hdr; float pcm[FRAMES * 2]; } Slot;
struct BymSink {
    HWAVEOUT device;
    HANDLE event;
    CRITICAL_SECTION lock;
    BymStop stop;
    Slot slots[SLOTS];
    int rate, held, next, prepared;
    uint64_t submitted;
};
static int stopped(BymSink *s) { return s->stop.callback && s->stop.callback(s->stop.opaque); }
static void error_text(MMRESULT rc, char *buf, int32_t cap) {
    if (!buf || cap <= 0) return;
    char msg[MAXERRORLENGTH] = {0};
    waveOutGetErrorTextA(rc,msg,sizeof(msg));
    snprintf(buf,(size_t)cap,"waveOut: %s (%u)",msg,(unsigned)rc);
}
BymSink *bym_sink_open(int32_t rate, BymStop stop, char *err, int32_t cap) {
    BymSink *s=(BymSink *)calloc(1,sizeof(*s));
    if (!s) return NULL;
    InitializeCriticalSection(&s->lock);
    s->rate=rate; s->stop=stop;
    s->event=CreateEventW(NULL,FALSE,FALSE,NULL);
    if (!s->event) { bym_sink_close(s); return NULL; }
    WAVEFORMATEX fmt={0};
    fmt.wFormatTag=WAVE_FORMAT_IEEE_FLOAT; fmt.nChannels=2; fmt.nSamplesPerSec=(DWORD)rate;
    fmt.wBitsPerSample=32; fmt.nBlockAlign=(WORD)FRAME_BYTES;
    fmt.nAvgBytesPerSec=fmt.nSamplesPerSec*fmt.nBlockAlign;
    MMRESULT rc=waveOutOpen(&s->device,WAVE_MAPPER,&fmt,(DWORD_PTR)s->event,0,CALLBACK_EVENT);
    if (rc != MMSYSERR_NOERROR) { error_text(rc,err,cap); bym_sink_close(s); return NULL; }
    for (int i=0;i<SLOTS;i++) {
        Slot *slot=&s->slots[i];
        slot->hdr.lpData=(LPSTR)slot->pcm;
        slot->hdr.dwBufferLength=(DWORD)sizeof(slot->pcm);
        rc=waveOutPrepareHeader(s->device,&slot->hdr,sizeof(WAVEHDR));
        if (rc != MMSYSERR_NOERROR) { error_text(rc,err,cap); bym_sink_close(s); return NULL; }
        s->prepared++;
    }
    return s;
}
void bym_sink_warm(void) {}
int32_t bym_sink_write(BymSink *s, const float *pcm, int32_t frames, char *err, int32_t cap) {
    if (!s || !pcm || frames<0 || frames>FRAMES) return -1;
    ULONGLONG until=GetTickCount64()+4000;
    for (;;) {
        if (stopped(s) || GetTickCount64()>=until) return -1;
        EnterCriticalSection(&s->lock);
        Slot *slot=&s->slots[s->next];
        if (!s->held && !(slot->hdr.dwFlags & WHDR_INQUEUE)) {
            memcpy(slot->pcm,pcm,(size_t)frames*FRAME_BYTES);
            slot->hdr.dwBufferLength=(DWORD)((size_t)frames*FRAME_BYTES);
            MMRESULT rc=waveOutWrite(s->device,&slot->hdr,sizeof(WAVEHDR));
            if (rc==MMSYSERR_NOERROR) { s->submitted+=(uint32_t)frames; s->next=(s->next+1)%SLOTS; }
            LeaveCriticalSection(&s->lock);
            if (rc!=MMSYSERR_NOERROR) { error_text(rc,err,cap); return -1; }
            return 0;
        }
        LeaveCriticalSection(&s->lock);
        WaitForSingleObject(s->event,20);
    }
}
int64_t bym_sink_latency_ms(BymSink *s) {
    if (!s || s->rate<=0) return 0;
    EnterCriticalSection(&s->lock);
    MMTIME t={0}; t.wType=TIME_SAMPLES;
    MMRESULT rc=waveOutGetPosition(s->device,&t,sizeof(t));
    uint64_t played=(rc==MMSYSERR_NOERROR && t.wType==TIME_SAMPLES) ? t.u.sample : 0;
    uint64_t left=s->submitted>played ? s->submitted-played : 0;
    LeaveCriticalSection(&s->lock);
    return (int64_t)(left*1000/(uint32_t)s->rate);
}
void bym_sink_hold(BymSink *s, int32_t on) {
    if (!s) return;
    EnterCriticalSection(&s->lock);
    if (!!on != s->held) { s->held=!!on; if (on) waveOutPause(s->device); else waveOutRestart(s->device); }
    SetEvent(s->event); LeaveCriticalSection(&s->lock);
}
void bym_sink_wake(BymSink *s) { if (s) SetEvent(s->event); }
void bym_sink_drain(BymSink *s) {
    if (!s) return;
    ULONGLONG until=GetTickCount64()+2000;
    while (!stopped(s) && GetTickCount64()<until && bym_sink_latency_ms(s)>0) WaitForSingleObject(s->event,20);
}
void bym_sink_flush(BymSink *s) {
    if (!s) return;
    EnterCriticalSection(&s->lock);
    waveOutReset(s->device); s->submitted=0; s->next=0; s->held=0;
    LeaveCriticalSection(&s->lock);
}
void bym_sink_close(BymSink *s) {
    if (!s) return;
    if (s->device) {
        waveOutReset(s->device);
        for (int i=0;i<s->prepared;i++) waveOutUnprepareHeader(s->device,&s->slots[i].hdr,sizeof(WAVEHDR));
        waveOutClose(s->device);
    }
    if (s->event) CloseHandle(s->event);
    DeleteCriticalSection(&s->lock); free(s);
}
