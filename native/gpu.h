// OpenGL compatibility backend for the clip-space vertices emitted by rgl_ff.
// Keep all source textures in the guest. Recreate GPU caches on a new context.
#include "gl-bridge.h"
#include <stdio.h>
static chimera_gl_bridge_fn bridge;
#include "calls.h"
enum { TEX=0x0de1, RGBA=0x1908, UBYTE=0x1401, FLOAT=0x1406,
       FBO=0x8d40, RBO=0x8d41, COLOR=0x4000, DEPTH=0x100, SCISSOR=0xc11 };
int want_gpu;
static int gpu;
static uint64_t context;
static unsigned textures[8192];
static unsigned char dirty[8192];
static struct Buffer { unsigned id,color,depth; int w,h; } fb[64];

void SetGpuBridge(uint64_t callback){
    chimera_gl_bridge_fn fn=(chimera_gl_bridge_fn)(uintptr_t)callback;
    bridge=fn&&fn(GL_OP_LIST_LENGTH,0,0,0,0,0)>=GL_REQUIRED?fn:NULL;
}
static void bind_target(int i){
    struct Buffer *b=fb+i;
    Surface *t=targets+i;
    if(!b->id){
        gpuGenFramebuffers(1,&b->id);
        gpuGenRenderbuffers(1,&b->color);
        gpuGenRenderbuffers(1,&b->depth);
    }
    gpuBindFramebuffer(FBO,b->id);
    if(b->w==t->w&&b->h==t->h)return;
    b->w=t->w;b->h=t->h;
    gpuBindRenderbuffer(RBO,b->color);
    gpuRenderbufferStorage(RBO,0x8058,b->w,b->h);
    gpuFramebufferRenderbuffer(FBO,0x8ce0,RBO,b->color);
    gpuBindRenderbuffer(RBO,b->depth);
    gpuRenderbufferStorage(RBO,0x81a6,b->w,b->h);
    gpuFramebufferRenderbuffer(FBO,0x8d00,RBO,b->depth);
    if(!b->id||gpuCheckFramebufferStatus(FBO)!=0x8cd5){
        fprintf(stderr,"UMK3: incomplete GL framebuffer, using software\n");
        gpu=0;return;
    }
    gpuDisable(SCISSOR);
    gpuColorMask(1,1,1,1);gpuDepthMask(1);
    gpuClearColor(0,0,0,1);gpuClearDepth(1);
    gpuClear(COLOR|DEPTH);
}
void gpu_begin_frame(void){
    if(!want_gpu||!bridge)return;
    uint64_t id=bridge(GL_OP_CONTEXT_ID,0,0,0,0,0);
    if(id==context)return;
    context=id;
    gpu=id!=0;
    rgl_vk.name=gpu?"Chimera OpenGL":"Software";
    if(!gpu)return;
    memset(textures,0,sizeof textures);
    memset(fb,0,sizeof fb);
    memset(dirty,1,sizeof dirty);
    gpuEnableClientState(0x8074); // vertex, colour and texture coordinates
    gpuEnableClientState(0x8076);
    gpuEnableClientState(0x8078);
    gpuDepthFunc(0x203);
    gpuDisable(0xbd0); // dithering
    if(cur)bind_target(cur-targets);
    fprintf(stderr,"UMK3: OpenGL context %llu\n",(unsigned long long)id);
}
static void capability(int cap,int on){if(on)gpuEnable(cap);else gpuDisable(cap);}
static void clip_rect(const rgl_rect*r){
    capability(SCISSOR,r!=NULL);
    if(r)gpuScissor(r->x,r->y,r->w,r->h);
}
static void gpu_clear(const rgl_rect*r,int color,const float*c,int depth,float z){
    clip_rect(r);
    if(color){gpuColorMask(1,1,1,1);gpuClearColor(c[0],c[1],c[2],c[3]);}
    if(depth){gpuDepthMask(1);gpuClearDepth(z);}
    gpuClear((color?COLOR:0)|(depth?DEPTH:0));
}
static void gpu_draw(const rgl_pipe*p,const rgl_frag*f,int id,const rgl_samp*s,
                     const rgl_rect*vp,const rgl_rect*sc,const rgl_vtx*v,int n){
    static const int blend[]={0,1,0x302,0x303,0x304,0x305,0x300,0x301,0x306,0x307};
    gpuViewport(vp->x,vp->y,vp->w,vp->h);
    clip_rect(sc);
    capability(0xbe2,p->blend);
    if(p->blend&&p->src<10&&p->dst<10)gpuBlendFunc(blend[p->src],blend[p->dst]);
    capability(0xb71,p->depth_test);
    gpuDepthMask(p->depth_write);
    capability(0xb44,p->cull);
    if(p->cull)gpuCullFace(p->cull==1?0x404:0x405);
    gpuColorMask(p->mask&1,p->mask&2,p->mask&4,p->mask&8);
    capability(0xbc0,f->alpha_func);
    if(f->alpha_func)gpuAlphaFunc(f->alpha_func,f->alpha_ref);
    Surface*t=tex+id;
    capability(TEX,f->tex_mode&&t->pix);
    if(f->tex_mode&&t->pix){
        if(!textures[id])gpuGenTextures(1,textures+id);
        gpuBindTexture(TEX,textures[id]);
        if(dirty[id]){
            gpuTexImage2D(TEX,0,0x8058,t->w,t->h,0,RGBA,UBYTE,t->pix);
            gpuTexParameteri(TEX,0x2800,linear?0x2601:0x2600);
            gpuTexParameteri(TEX,0x2801,linear?0x2601:0x2600);
            dirty[id]=0;
        }
        gpuTexParameteri(TEX,0x2802,s->wrap_s_clamp?0x812f:0x2901);
        gpuTexParameteri(TEX,0x2803,s->wrap_t_clamp?0x812f:0x2901);
        gpuTexEnvi(0x2300,0x2200,f->tex_mode==RGL_TEX_REPLACE?0x1e01:0x2100);
    }
    gpuVertexPointer(4,FLOAT,sizeof *v,&v->x);
    gpuColorPointer(4,UBYTE,sizeof *v,v->rgba);
    gpuTexCoordPointer(2,FLOAT,sizeof *v,&v->u);
    gpuDrawArrays(p->topo==RGL_TRIS?4:1,0,n);
}
static void gpu_blit(int i,const rgl_rect*a,int j,const rgl_rect*b,int smooth){
    bind_target(i);bind_target(j);gpuDisable(SCISSOR);
    gpuBindFramebuffer(0x8ca8,fb[i].id);
    gpuBlitFramebuffer(a->x,a->y,a->x+a->w,a->y+a->h,b->x,b->y,b->x+b->w,b->y+b->h,
                       COLOR,smooth?0x2601:0x2600);
    bind_target(cur-targets);
}
