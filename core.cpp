#define API extern "C" __attribute__((visibility("default"),used))
using U=unsigned;
struct Pad { U frame, buttons; };
struct Picture { U frame, pixels[960*540]; };
static Pad pad;
static Picture image;
static short silence[1600];
API void _start(){}
#include "notice.h"
static void notice(const unsigned char *bits){
    for(U i=0;i<960*540;i++) image.pixels[i]=0xff10141c;
    for(U i=0;i<960*240;i++)
        if(bits[i/8] & (128u>>(i%8)))
            image.pixels[150*960+i]=i<60*960 ? 0xffffad49 : 0xfff2f4fa;
}
API int Init(){notice(launch); return 1;}
API const char *GetLoadError(){return "";}
API void SetButton(int index,int down){
    if(U(index)>=26) return;
    U mask=1u<<index;
    pad.buttons=down ? pad.buttons|mask : pad.buttons&~mask;
}
API void SetAxis(int,int){}
API void FrameAdvance(unsigned long long){
    if(!++pad.frame) ++pad.frame;
    if(!image.frame && pad.frame==1) notice(launch);
    if(image.frame==0xffffffffu){notice(loading);image.frame=0;}
}
API U *GetVideoBgra(){return image.pixels;}
API int GetVideoWidth(){return 960;}
API int GetVideoHeight(){return 540;}
API short *GetAudio(){return silence;}
API int GetAudioSampleCount(){return 800;}
API int GetMemoryDomainCount(){return 2;}
API const char *GetMemoryDomainName(int i){return i?"Video":"Pad";}
API void *GetMemoryDomainPtr(int i){return i?(void*)&image:(void*)&pad;}
API long GetMemoryDomainSize(int i){return i?sizeof image:sizeof pad;}
API int GetMemoryDomainWritable(int i){return i==1;}
