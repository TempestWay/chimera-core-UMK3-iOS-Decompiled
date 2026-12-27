// Decode only tracks requested by the port from the mounted IPA.
// PCM, cursor and resampling phase all live in the miniBox snapshot.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "platform/platform.h"
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

static short *decode(const char *path,int *frames,int *rate){
    FILE *f=fopen(path,"rb");
    if(!f)return NULL;
    fseek(f,0,SEEK_END);
    long bytes=ftell(f);
    rewind(f);
    unsigned char *raw=bytes>0&&bytes<64*1024*1024?malloc(bytes):NULL;
    int ok=raw&&fread(raw,1,bytes,f)==bytes;
    fclose(f);
    if(!ok){free(raw);return NULL;}
    mp3dec_t decoder={0};
    mp3dec_init(&decoder);
    int used=0,capacity=0;
    short *pcm=NULL;
    for(int offset=0;offset<bytes;){
        short block[MINIMP3_MAX_SAMPLES_PER_FRAME];
        mp3dec_frame_info_t info={0};
        int n=mp3dec_decode_frame(&decoder,raw+offset,bytes-offset,block,&info);
        if(info.frame_bytes<=0)break;
        offset+=info.frame_bytes;
        if(!n)continue;
        if(used+n>capacity){
            capacity=capacity?capacity*2:65536;
            short *next=capacity<=33554432?realloc(pcm,capacity*4):NULL;
            if(!next){free(pcm);free(raw);return NULL;}
            pcm=next;
        }
        *rate=info.hz;
        for(int i=0;i<n;i++){
            pcm[2*used]=block[i*info.channels];
            pcm[2*used+1]=block[i*info.channels+info.channels-1];
            used++;
        }
    }
    free(raw);
    *frames=used;
    return pcm;
}

static short *track;
static int length,hz,start,end,cursor,phase,repeat;
static float gain=1;
void plat_music_stop(void){free(track);track=NULL;}
void plat_music_volume(float v){gain=v;}
int plat_music_playing(void){return track!=NULL;}
void plat_music_play(const char *path,int loop){
    plat_music_stop();
    track=decode(path,&length,&hz);
    cursor=start=phase=0;
    end=length;
    repeat=loop;
}
void plat_music_section(double a,double b,int loop){
    if(!track)return;
    int x=(int)(a*hz)+(a<0?length:0);
    int y=(int)(b*hz)+(b<0?length:0);
    cursor=start=x<0?0:x>=length?length-1:x;
    end=y>start&&y<=length?y:length;
    phase=0;
    repeat=loop;
}
void music_sample(int *left,int *right){
    if(!track)return;
    *left+=(int)(gain*track[2*cursor]);
    *right+=(int)(gain*track[2*cursor+1]);
    phase+=hz;
    cursor+=phase/48000;
    phase%=48000;
    if(cursor>=end){
        if(repeat)cursor=start;
        else plat_music_stop();
    }
}
int plat_mp3_load_u8(const char *path,unsigned char **out,int *frames,int *rate){
    short *pcm=decode(path,frames,rate);
    if(!pcm)return 0;
    unsigned char *mono=malloc(*frames);
    if(mono)for(int i=0;i<*frames;i++)mono[i]=128+((pcm[2*i]+pcm[2*i+1])>>9);
    free(pcm);
    *out=mono;
    return mono!=NULL;
}
