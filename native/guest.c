#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "miniz.h"
#include "platform/platform.h"
#include "render/rgl.h"
#include "waterbox_settings.h"
int video_w=1280,video_h=720,hide_controls,skip_intro,tablet,linear,music_level,sfx_level;
char aspect[8]="16:9",player_name[256];
static int portraits;
int achievements_enabled;
extern void gpu_begin_frame(void);
extern int want_gpu;
static mz_zip_archive extra;
__asm__(".pushsection .rodata\nimages:\n.incbin \"work/n/portraits.zip\"\nimages_end:\n.popsection");
extern const unsigned char images[],images_end[];
static int option(const char *name,const char *value){
    char buf[64];
    return wbx_setting_str(name,buf,sizeof buf)>0&&!strcmp(buf,value);
}
static int volume(const char *name){
    long n=wbx_setting_long(name,100);
    return n>=0&&n<=100?n:100;
}
static void configure(void){
    char json[4096]={0};
    int settings=open("settings",O_RDONLY);
    if(settings>=0){read(settings,json,sizeof json-1);close(settings);}
    wbx_settings_use_buffer(json,strlen(json));
    wbx_setting_str("username",player_name,sizeof player_name);
    if(option("resolution","640x360"))video_w=640;
    if(option("resolution","960x540"))video_w=960;
    if(option("resolution","1600x900"))video_w=1600;
    if(option("resolution","1920x1080"))video_w=1920;
    video_h=video_w*9/16;
    const char *ratios[]={"3:2","4:3","21:9"};
    for(int i=0;i<3;i++)if(option("aspect",ratios[i]))strcpy(aspect,ratios[i]);
    achievements_enabled=wbx_setting_bool("achievements",0);
    want_gpu=option("renderer","opengl-hw");
    portraits=!option("portraits","Original");
    linear=!option("filter","Nearest");
    tablet=wbx_setting_bool("ipad",0);
    hide_controls=!wbx_setting_bool("controls",0);
    skip_intro=wbx_setting_bool("intro",1);
    music_level=volume("music");sfx_level=volume("sfx");
    wbx_settings_use_file();
}
static int fd;
static mz_zip_archive zip;
static char error[256];
static size_t zipread(void *ctx,mz_uint64 pos,void *p,size_t n){
    if(lseek(fd,pos,SEEK_SET)<0)return 0;
    ssize_t got=read(fd,p,n);
    return got<0?0:got;
}
static int mount(void){
    char buf[1024]={0};
    int slots=open("slots",O_RDONLY);
    if(slots>=0){read(slots,buf,sizeof buf-1);close(slots);}
    char *p=strchr(buf,'[');
    if(p)p=strchr(p,'"');
    if(p){char *end=strchr(++p,'"');if(end)*end=0;}
    fd=open(p?p:"umk3.ipa",O_RDONLY);
    if(fd<0){snprintf(error,sizeof error,"IPA missing: %.180s",p?p:buf);return 0;}
    off_t size=lseek(fd,0,SEEK_END);
    zip.m_pRead=zipread;
    if(size!=260154357 || !mz_zip_reader_init(&zip,size,0) ||
       mz_zip_reader_locate_file(&zip,"Payload/UMK3.app/Info.plist",NULL,0)<0){
        strcpy(error,"Select UMK3 1.2.59 iPhone IPA");return 0;
    }
    return 1;
}
static struct {FILE *fp;void *data;} opened[64];
static int lookup(const char *path,mz_zip_archive **archive){
    *archive=&zip;
    const char *pic=strstr(path,"aditional textures/");
    if(pic){
        *archive=&extra;
        return portraits?mz_zip_reader_locate_file(&extra,pic+strlen("aditional textures/"),NULL,0):-1;
    }
    while(!strncmp(path,"./",2))path+=2;
    if(strncmp(path,"res/",4))return -1;
    char s[512];
    if(!strcasecmp(path,"res/Info.plist"))path="Info.plist";
    snprintf(s,sizeof s,"Payload/UMK3.app/%s",path);
    for(char *p=s;*p;p++)if(*p=='\\')*p='/';
    return mz_zip_reader_locate_file(&zip,s,NULL,0);
}
FILE *__wrap_fopen(const char *path,const char *mode){
    if(!path||*mode!='r')return NULL;
    mz_zip_archive *archive;int k=lookup(path,&archive);
    if(k<0)return NULL;
    for(int i=0;i<64;i++)if(!opened[i].fp){
        size_t len;
        void *data=mz_zip_reader_extract_to_heap(archive,k,&len,0);
        if(!data)return NULL;
        FILE *f=fmemopen(data,len,"rb");
        if(!f){free(data);return NULL;}
        opened[i].fp=f; opened[i].data=data; return f;
    }
    return NULL;
}
int __real_fclose(FILE*);
int __wrap_fclose(FILE *f){
    for(int i=0;i<64;i++)if(opened[i].fp==f){
        int ret=__real_fclose(f);free(opened[i].data);opened[i].fp=NULL;opened[i].data=NULL;return ret;
    }
    return __real_fclose(f);
}
int __wrap_stat(const char *path,struct stat *st){
    mz_zip_archive *archive;int id=lookup(path,&archive);if(id<0)return -1;
    mz_zip_archive_file_stat s;
    if(!mz_zip_reader_file_stat(archive,id,&s))return -1;
    memset(st,0,sizeof *st);st->st_mode=S_IFREG|0444;st->st_size=s.m_uncomp_size;return 0;
}
static unsigned buttons,frame;
static short pcm[1600];
extern unsigned screen[];
extern int game_main(int,char**);
int Init(void){configure();return mount()&&mz_zip_reader_init_mem(&extra,images,(uintptr_t)images_end-(uintptr_t)images,0);}
const char *GetLoadError(void){return error;}
void SetButton(unsigned i,int on){if(i<28)buttons=(buttons&~(1u<<i))|((!!on)<<i);}
static int touch[2];
void SetAxis(int i,int v){if((unsigned)i<2)touch[i]=v< -10000?-10000:v>10000?10000:v;}
static void mix(void);
void FrameAdvance(unsigned long long ticks){char *args[]={"umk3","res",NULL};frame++;gpu_begin_frame();game_main(2,args);mix();}
unsigned *GetVideoBgra(void){return screen;}
int GetVideoWidth(void){return video_w;}
int GetVideoHeight(void){return video_h;}
short *GetAudio(void){return pcm;}
int GetAudioSampleCount(void){return 800;}
int GetMemoryDomainCount(void){return 1;}
const char *GetMemoryDomainName(int i){return "Frame";}
void *GetMemoryDomainPtr(int i){return &frame;}
long GetMemoryDomainSize(int i){return 4;}
int GetMemoryDomainWritable(int i){return 0;}
bool plat_swap(void){rgl_present();return true;}
int plat_open_borderless;
void (*plat_ask_hook)(int);
bool plat_open(const char*t,int w,int h){rgl_renderer=RGL_VULKAN;return rgl_open(NULL,video_w,video_h);}
void *plat_gl_proc(const char *s){return rgl_proc(s);}
void plat_size(int*w,int*h){if(w)*w=video_w;if(h)*h=video_h;}
int plat_mouse(int*x,int*y){if(buttons&(1u<<26)){*x=video_w*290/640;*y=video_h*260/360;return 1;}
    *x=(touch[0]+10000)*(video_w-1)/20000;*y=(touch[1]+10000)*(video_h-1)/20000;
    return buttons>>27&1;}
double plat_time(void){return frame/60.0;}
int plat_refresh_hz(void){return 60;}
bool plat_poll(void){return true;}
bool plat_focused(void){return true;}
void plat_language(char*s,int n){snprintf(s,n,"EN");}
int plat_key(int k){
    static int keys[]={PK_UP,PK_DOWN,PK_LEFT,PK_RIGHT,PK_HP,PK_LP,PK_BL,PK_HK,PK_LK,PK_RUN,PK_SPECIAL,PK_PAUSE,PK_MOVES,PK_OK,PK_BACK,PK_P2_UP,PK_P2_DOWN,PK_P2_LEFT,PK_P2_RIGHT,PK_P2_HP,PK_P2_LP,PK_P2_BL,PK_P2_HK,PK_P2_LK,PK_P2_RUN,PK_P2_SPECIAL};
    for(int i=0;i<26;i++)if(keys[i]==k)return buttons>>i&1;
    return 0;
}
int plat_pad_read(PLAT_PAD*p){memset(p,0,sizeof *p);return 0;}
int plat_pad2_read(PLAT_PAD*p){return plat_pad_read(p);}
void *st_malloc(size_t n){return malloc(n);}
void *st_calloc(size_t n,size_t s){return calloc(n,s);}
void *st_realloc(void *p,size_t s){return realloc(p,s);}
void *st_realloc_any(void *p,size_t s){return realloc(p,s);}
void st_free(void*p){free(p);}
void st_free_any(void*p){free(p);}
#include "platform/ui_alert.h"
#define OFF(name) int name(void){return 0;}
#define NOOP(name) void name(void){}
NOOP(plat_input_used) NOOP(plat_fullscreen) NOOP(plat_fullscreen_exclusive)
NOOP(plat_close) NOOP(plat_quit) NOOP(plat_audio_list) NOOP(plat_monitor_list)
NOOP(plat_pad_list) NOOP(plat_text_clear)  NOOP(plat_audio_update)
int plat_mouse_buttons(void){return (buttons>>26)!=0;} OFF(plat_mouse_wheel) int plat_key_any(void){return !!(buttons&0x3ffffff);} int plat_key_backspace(void){return buttons>>14&1;}
OFF(plat_monitor)  OFF(ui_font_ok)
int plat_monitor_count(void){return 1;}
int plat_key_bound(int i){return i;}
void plat_key_label(int k,char *s,int n){snprintf(s,n,"%s",k==PK_OK?"Enter":k==PK_BACK?"Back":"");}
void plat_key_glyph(int k,char*s,int n){plat_key_label(k,s,n);}
void plat_monitor_name(int i,char*s,int n){snprintf(s,n,"Chimera");}
void plat_monitor_select(int i){}
void plat_display(int m,int w,int h){}
void plat_bind_key(int c,int k){}
void plat_pad_select(const char*s){}
void plat_pad2_select(const char*s){}
void plat_wait_until(double t){}
void plat_audio_device(const char*s){}
const char*plat_audio_device_name(void){return "";}
int plat_audio_names(char (*out)[64],int n){return 0;}
void music_sample(int *left,int *right);
int plat_text_take(char*s,int n){return 0;}
int plat_clipboard_text(char*s,int n){return 0;}
int plat_clipboard_set(const char*s){return 0;}
int ui_key(int k){return 0;}
int ui_focused(void){return 1;}
void ui_sleep_ms(int n){}
int ui_ask_native(const unsigned short*m,const unsigned short*o,const unsigned short*c){return 1;}
int ui_font_width(const unsigned short*s,int n,int p,int b){return 0;}
int ui_font_height(int p,int b){return 0;}
unsigned char*ui_font_line(const unsigned short*s,int n,int p,int b,int*w,int*h){return NULL;}
NOOP(st_init) NOOP(st_heap_this_thread) NOOP(st_photo_forget) NOOP(st_trainer_forget)
NOOP(st_rb_end) OFF(st_available) OFF(st_rb_running)
int st_owns(const void*p){return 0;}
int st_has(int k){return 0;}
int st_save(int k,const char**why){*why="Use Chimera";return 1;}
int st_load(int k,const char**why){return st_save(k,why);}
unsigned long st_size(int k){return 0;}
#define FAIL(name) int name(void){return 1;}
FAIL(st_trainer_save) FAIL(st_trainer_load) FAIL(st_photo_save) FAIL(st_photo_load)
int st_rb_begin(int n){return 1;}
int st_rb_save(int n){return 1;}
int st_rb_load(int n){return 1;}
void st_rb_skip(const void*p,unsigned long n){}
unsigned long st_rb_size(void){return 0;}
int st_arena(uint8_t**p,uint32_t*n){return 0;}
int st_sections(uint8_t**p,uint32_t*n,int max){return 0;}
int st_probe_save(int n){return 1;}
int st_probe_load(int n){return 1;}
unsigned long st_probe_region_size(int r){return 0;}
unsigned long st_probe_page_hashes(int r,uint64_t*out,unsigned long max){return 0;}
unsigned long st_probe_diff(int k,void(*cb)(int,uint32_t,void*),void*ctx){return 0;}
unsigned long st_probe_words(int k,int(*cb)(const void*,uint32_t,uint32_t,int,void*),void*ctx){return 0;}
uint64_t st_probe_hash(void){return 0;}
typedef struct {const unsigned char*data; unsigned len; uint64_t pos,step;float gain;} Voice;
static Voice voices[32];
int plat_audio_open(int rate){return 1;}
int plat_audio_play_at(const unsigned char*p,int len,int rate,float gain){
    if(!p||len<=0||rate<=0)return 0;
    for(int i=0;i<32;i++)if(!voices[i].data){
        voices[i]=(Voice){p,len,0,((uint64_t)rate<<32)/48000,gain};return 1;
    }
    return 0;
}
void plat_audio_stop_pcm(const unsigned char*p){for(int i=0;i<32;i++)if(voices[i].data==p)voices[i].data=NULL;}
void plat_audio_stop_all(void){memset(voices,0,sizeof voices);}
static void mix(void){
    for(int i=0;i<800;i++){
        int sum=0;
        for(Voice*v=voices;v<voices+32;v++)if(v->data){
            sum+=(int)((v->data[v->pos>>32]-128)*256*v->gain);
            v->pos+=v->step;if(v->pos>>32>=v->len)v->data=NULL;
        }
        int l=sum,r=sum;
        music_sample(&l,&r);
        pcm[2*i]=l>32767?32767:l< -32768?-32768:l;
        pcm[2*i+1]=r>32767?32767:r< -32768?-32768:r;
    }
}


char *getenv(const char *key){return NULL;}
int mkdir(const char*path,mode_t m){return -1;}
#include <sys/utsname.h>
int uname(struct utsname *u){memset(u,0,sizeof *u);strcpy(u->sysname,"Chimera");return 0;}
