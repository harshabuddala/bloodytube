#include "sink.h"
#include <stdio.h>
int main(void) {
    char error[256]={0};
    BymStop stop={0};
    BymSink *sink=bym_sink_open(48000,stop,error,sizeof(error));
    if (!sink) { fprintf(stderr,"Audio device: %s\n",error); return 1; }
    float silence[960*2]={0};
    for (int i=0;i<10;i++) {
        if (bym_sink_write(sink,silence,960,error,sizeof(error)) != 0) {
            fprintf(stderr,"Audio write: %s\n",error); bym_sink_close(sink); return 2;
        }
    }
    bym_sink_hold(sink,1); bym_sink_hold(sink,0);
    bym_sink_drain(sink); bym_sink_flush(sink); bym_sink_close(sink);
    puts("Windows audio output OK"); return 0;
}
