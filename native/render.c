#include "render/rgl.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
extern int video_w,video_h,linear;
unsigned screen[1920*1080];
typedef struct {int w,h;unsigned *pix;float *depth;int used;} Surface;
static Surface tex[8192],targets[64],*cur;
#include "gpu.h"
static int allocid(Surface*a,int n){
    for(int i=1;i<n;i++)if(!a[i].used){a[i].used=1;return i;}
    return 0;
}
static void release(Surface*t){free(t->pix);free(t->depth);memset(t,0,sizeof *t);}
static int tnew(void){return allocid(tex,8192);}
static void tfree(int i){if(i>0){release(tex+i);dirty[i]=1;}}
static void upload(int i,int w,int h,int levels,const unsigned char*const*rgba){
    if(i<=0||w<=0||h<=0||w>4096||h>4096)return;
    dirty[i]=1;Surface*t=tex+i;free(t->pix);t->pix=calloc(w*h,4);t->w=w;t->h=h;
    if(rgba&&*rgba&&t->pix)memcpy(t->pix,*rgba,w*h*4);
}
static void sub(int i,int x,int y,int w,int h,const void*p){
    dirty[i]=1;Surface*t=tex+i;
    if(!p||!t->pix||x<0||y<0||x+w>t->w||y+h>t->h)return;
    for(int j=0;j<h;j++)memcpy(&t->pix[(y+j)*t->w+x],(unsigned*)p+j*w,w*4);
}
static int target(int w,int h,int samples,int depth){
    int i=allocid(targets,64);
    if(!i||w<=0||h<=0||w>4096||h>4096)return 0;
    fb[i].w=0;
    targets[i]=(Surface){w,h,calloc(w*h,4),calloc(w*h,4),1};return i;
}
static void drop(int i){if(i)release(targets+i);}
static void use(int i){cur=targets+i;if(gpu)bind_target(i);}
static void size(int i,int*w,int*h){*w=targets[i].w;*h=targets[i].h;}
static int start(void*p,int w,int h){
    targets[0]=(Surface){video_w,video_h,calloc(video_w*video_h,4),calloc(video_w*video_h,4),1};use(0);return 1;
}
static int lo(int a,int b){return a<b?a:b;}
static int hi(int a,int b){return a>b?a:b;}
static int clamp(int a,int n){return lo(n-1,hi(a,0));}
static void clear(const rgl_rect*s,int color,const float*c,int depth,float z){
    if(gpu){gpu_clear(s,color,c,depth,z);return;}
    unsigned px=0;
    if(color)for(int i=0;i<4;i++)px|=(unsigned)clamp(c[i]*255+0.5f,256)<<(8*i);
    for(int y=s?hi(0,s->y):0;y<(s?lo(cur->h,s->y+s->h):cur->h);y++)
    for(int x=s?hi(0,s->x):0;x<(s?lo(cur->w,s->x+s->w):cur->w);x++){
        int i=y*cur->w+x;if(color)cur->pix[i]=px;if(depth)cur->depth[i]=z;
    }
}
static int factor(int mode,int sa,int da,int s,int d){
    switch(mode){
    case 0:return 0;case 1:return 255;case 2:return sa;case 3:return 255-sa;
    case 4:return da;case 5:return 255-da;case 6:return s;case 7:return 255-s;
    case 8:return d;default:return 255-d;}
}
static int coord(float f,int n,int edge){
    if(!edge && (f<0 || f>=1))f-=__builtin_floorf(f);
    return clamp((int)(f*n),n);
}
static unsigned lerp8(unsigned x,unsigned y,unsigned f){
    const unsigned m=0xff00ff;
    unsigned rb=(x&m)*(256-f)+(y&m)*f+0x800080;
    unsigned ga=((x>>8)&m)*(256-f)+((y>>8)&m)*f+0x800080;
    return ((rb>>8)&m)|(ga&0xff00ff00);
}
static int pair(float u,int n,int edge,int *next,unsigned *weight){
    float x=u*n-.5f;
    int i=(int)__builtin_floorf(x);
    *weight=(unsigned)((x-i)*256);
    if(edge){*next=clamp(i+1,n);return clamp(i,n);}
    if(i<0||i>=n){i%=n;if(i<0)i+=n;}
    *next=i+1==n?0:i+1;return i;
}
static unsigned sample(Surface*t,const rgl_samp*s,float u,float v){
    int x1,y1;unsigned fx,fy;
    int x=pair(u,t->w,s->wrap_s_clamp,&x1,&fx);
    int y=pair(v,t->h,s->wrap_t_clamp,&y1,&fy);
    unsigned *a=t->pix+y*t->w,*b=t->pix+y1*t->w;
    return lerp8(lerp8(a[x],a[x1],fx),lerp8(b[x],b[x1],fx),fy);
}
static void draw(const rgl_pipe*p,const rgl_frag*f,int id,const rgl_samp*s,const rgl_rect*vp,const rgl_rect*sc,const rgl_vtx*v,int n){
    if(gpu){gpu_draw(p,f,id,s,vp,sc,v,n);return;}
    if(p->topo!=RGL_TRIS||!cur->pix)return;
    Surface*t=tex+id;
    int left=sc?hi(0,sc->x):0,right=sc?lo(cur->w,sc->x+sc->w):cur->w;
    int bottom=sc?hi(0,sc->y):0,top=sc?lo(cur->h,sc->y+sc->h):cur->h;
    for(;n>=3;n-=3,v+=3){
        float x[3],y[3],z[3],q[3];
        if(v[0].w<=0||v[1].w<=0||v[2].w<=0)continue;
        for(int i=0;i<3;i++){
            q[i]=1/v[i].w;x[i]=vp->x+(v[i].x*q[i]+1)*vp->w*.5f;
            y[i]=vp->y+(v[i].y*q[i]+1)*vp->h*.5f;z[i]=(v[i].z*q[i]+1)*.5f;
        }
        float ax=x[1]-x[0],ay=y[1]-y[0],bx=x[2]-x[0],by=y[2]-y[0],area=ax*by-ay*bx;
        if(fabsf(area)<.0001f||(p->cull==1&&area>0)||(p->cull==2&&area<0))continue;
        float inv=1/area;
        int white=1;
        for(int l=0;l<3;l++)for(int j=0;j<4;j++)white&=v[l].rgba[j]==255;
        const int simple=(!p->blend || (p->src==2&&p->dst==3))&&p->mask==15&&
            (white||f->tex_mode==RGL_TEX_REPLACE)&&!f->alpha_func;
        const int affine=q[0]==q[1]&&q[1]==q[2];
        int x0=hi(left,lo(x[0],lo(x[1],x[2]))),x1=lo(right,hi(x[0],hi(x[1],x[2]))+1);
        int y0=hi(bottom,lo(y[0],lo(y[1],y[2]))),y1=lo(top,hi(y[0],hi(y[1],y[2]))+1);
        for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){
            float dx=i+.5f-x[0],dy=j+.5f-y[0];
            float b=(dx*by-dy*bx)*inv,c=(dy*ax-dx*ay)*inv,a=1-b-c;
            if(a<0||b<0||c<0)continue;
            int k=j*cur->w+i;
            float depth=a*z[0]+b*z[1]+c*z[2];
            if(depth<0||depth>1||(p->depth_test&&depth>cur->depth[k]))continue;
            if(!affine){a*=q[0];b*=q[1];c*=q[2];float norm=1/(a+b+c);
            a*=norm;b*=norm;c*=norm;}
#define INTERP(field) (a*v[0].field+b*v[1].field+c*v[2].field)
            unsigned src=~0u,dst=cur->pix[k];
            if(linear&&f->tex_mode&&t->pix)src=sample(t,s,INTERP(u),INTERP(v));
            else if(f->tex_mode&&t->pix){
                int u=coord(INTERP(u),t->w,s->wrap_s_clamp),vv=coord(INTERP(v),t->h,s->wrap_t_clamp);
                src=t->pix[vv*t->w+u];
            }
            if(simple){
                if(p->depth_write)cur->depth[k]=depth;
                unsigned a8=src>>24;
                if(!p->blend||a8==255){cur->pix[k]=src;continue;}
                if(!a8)continue;
                unsigned rb=0x00ff00ffu;
                unsigned redblue=(src&rb)*a8+(dst&rb)*(255-a8)+0x00800080;
                unsigned gralpha=((src>>8)&rb)*a8+((dst>>8)&rb)*(255-a8)+0x00800080;
                redblue+=((redblue>>8)&rb);gralpha+=((gralpha>>8)&rb);
                cur->pix[k]=((redblue>>8)&rb)|(gralpha&0xff00ff00u);
                continue;
            }
            int rgba[4];
            for(int l=0;l<4;l++){
                int ch=src>>(8*l)&255;
                rgba[l]=f->tex_mode==RGL_TEX_REPLACE?ch:(int)(ch*INTERP(rgba[l])*(1.f/255)+.5f);
            }
            int alpha=rgba[3];float ref=f->alpha_ref*255;
            if((f->alpha_func==0x204&&alpha<=ref)||(f->alpha_func==0x206&&alpha<ref)||(f->alpha_func==0x201&&alpha>=ref))continue;
            if(p->depth_test&&p->depth_write)cur->depth[k]=depth;
            unsigned out=dst;
            for(int l=0;l<4;l++)if(p->mask&(1<<l)){
                int sc1=rgba[l],dc=dst>>(8*l)&255;
                if(p->blend)sc1=lo(255,(sc1*factor(p->src,alpha,dst>>24,sc1,dc)+dc*factor(p->dst,alpha,dst>>24,sc1,dc)+127)/255);
                out=(out&~(255u<<(8*l)))|((unsigned)sc1<<(8*l));
            }
            cur->pix[k]=out;
        }
    }
}
static void blit(int i,const rgl_rect*a,int j,const rgl_rect*b,int linear){
    if(gpu){gpu_blit(i,a,j,b,linear);return;}
    Surface*s=targets+i,*d=targets+j;
    for(int y=0;y<b->h;y++)for(int x=0;x<b->w;x++){
        int u=a->x+x*a->w/b->w,v=a->y+y*a->h/b->h;
        if((unsigned)u<s->w&&(unsigned)v<s->h&&(unsigned)(x+b->x)<d->w&&(unsigned)(y+b->y)<d->h)
            d->pix[(y+b->y)*d->w+x+b->x]=s->pix[v*s->w+u];
    }
}
static void readpx(int i,const rgl_rect*r,unsigned char*out){
    if(gpu){bind_target(i);gpuReadPixels(r->x,r->y,r->w,r->h,RGBA,UBYTE,out);bind_target(cur-targets);return;}
    Surface*t=targets+i;
    for(int y=0;y<r->h;y++)for(int x=0;x<r->w;x++)
        ((unsigned*)out)[y*r->w+x]=t->pix[clamp(y+r->y,t->h)*t->w+clamp(x+r->x,t->w)];
}
static void present(void){
    if(gpu){
        bind_target(0);
        gpuReadPixels(0,0,video_w,video_h,RGBA,UBYTE,targets[0].pix);
        bind_target(cur-targets);
    }
    const int w=video_w,h=video_h;
    for(int y=0;y<h;y++){
        const unsigned *src=targets[0].pix+y*w;
        unsigned *dst=screen+(h-1-y)*w;
        for(int x=0;x<w;x++){
            unsigned c=src[x];
            dst[x]=0xff000000|(c&0xff00)|((c&255)<<16)|((c>>16)&255);
        }
    }
}
static const char*device(void){return gpu?"Chimera OpenGL":"Chimera CPU";}
static void noop(void){}
static void map(int n){}
static void lights(const void*p,int n){}
rgl_backend rgl_vk={"Software",start,noop,device,4096,1,tnew,upload,sub,tfree,target,drop,use,size,clear,draw,blit,readpx,present,noop,map,lights,map,map,NULL,NULL,map};
