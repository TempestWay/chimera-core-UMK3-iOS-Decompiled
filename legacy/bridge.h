/* Included in the local 0.8.6 Win32 platform backend. */
static volatile LONG *pad, *image;
static LONG serial;
static void *channel(const char *suffix, DWORD bytes) {
    char name[96];
    snprintf(name,sizeof name,"Local\\UMK3_%s_%s",getenv("UMK_SESSION"),suffix);
    HANDLE h=CreateFileMappingA(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,bytes,name);
    void *p=h ? MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,bytes) : NULL;
    if(h) CloseHandle(h);
    if(!p) ExitProcess(71);
    return p;
}
static void next_input(void) {
    static const unsigned char vk[]={'W','S','A','D','U','I','O','J','K','L','H','P','M',13,27,
        38,40,37,39,103,104,105,100,101,102,96};
    if(!pad) {
        if(!getenv("UMK_SESSION")) ExitProcess(72);
        pad=channel("pad",8);
        image=channel("video",4+960*540*4);
    }
    while(pad[0]==serial) Sleep(1);
    serial=pad[0];
    MemoryBarrier();
    unsigned bits=pad[1];
    memset(g_key,0,sizeof g_key);
    memset(g_tap,0,sizeof g_tap);
    for(unsigned i=0;i<sizeof vk;i++) g_key[vk[i]]=(bits>>i)&1;
    g_focused=true;
}
static void publish_frame(void) {
    static unsigned pixels[4096*2160];
    RECT r;
    GetClientRect(g_wnd,&r);
    int w=r.right,h=r.bottom;
    if(w<1 || h<1 || w>4096 || h>2160) ExitProcess(73);
    glReadPixels(0,0,w,h,0x80E1,GL_UNSIGNED_BYTE,pixels);
    for(int y=0;y<540;y++){
        unsigned *row=pixels+(h-1-y*h/540)*w;
        for(int x=0;x<960;x++) image[1+y*960+x]=row[x*w/960]|0xff000000u;
    }
    InterlockedExchange(image,serial);
    next_input();
}
