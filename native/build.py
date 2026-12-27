from pathlib import Path as P
import os,sys,subprocess as sp,concurrent.futures as cf
os.chdir(P(__file__).resolve().parent.parent)
root=P('D:/DOWNLOAD/UMK3-PC-0.8.6')
r=root/'src/runtime'
v=P('../VCOP3/chimera-core-vcop3/build/standalone')
m=P('../VCOP3/kit/extern/chimera-common-minibox')
mus=m/'extern/musl'
z=P('../VCOP3/chimera-core-vcop3/build/deps/libchdr/deps/miniz-3.1.1')
b=P('work/n')
b.mkdir(exist_ok=True,parents=True)
llvm=P(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/x64/bin'
flags=f'--target=x86_64-linux-musl -std=gnu11 -O2 -ffreestanding -fno-builtin -nostdlibinc -fno-stack-protector -fno-pic -mno-red-zone -ffunction-sections -fdata-sections -ffp-contract=off -fwrapv -fno-strict-aliasing -fms-extensions -w -I{v} -I{b} -I{m}/source/gl -I{m}/extern/jsmn -I{m}/source/guest/include -isystem {mus}/arch/waterbox -isystem {mus}/arch/generic -isystem {mus}/include -I{r} -I{root}/src/decomp/lime -I{root}/src/decomp/gamecode/logic -I{r}/platform/linux-include -I{r}/render -I{z} -D_strdup=strdup -I{root}/src/thirdparty/blender -I{root}/src/thirdparty/blender/shim -D_GNU_SOURCE -DUMK3_HAVE_MK3 -DUMK3_REAL_GL -DUMK3_SHELL -DUMK3_LOW32 -DMINIZ_NO_STDIO -DMINIZ_NO_ARCHIVE_WRITING_APIS'.split()
import zipfile
portraits=root/'aditional textures/portraits'
assert (portraits/'SCORPION.png').is_file()
with zipfile.ZipFile(b/'portraits.zip','w') as archive:
    for png in sorted(portraits.glob('*.png')):
        archive.writestr(zipfile.ZipInfo('portraits/'+png.name),png.read_bytes())
(b/'guest.o').unlink(missing_ok=True)
from gl_calls import generate
generate(m/'source/gl/gl-entry-points.txt',b/'calls.h')
files=[]
for rsp in sorted(root.glob('build/obj64/*.o.rsp')):
    a=rsp.read_text().splitlines()
    p=P(a[a.index('-c')+1].strip('"'))
    if p.stem in 'win32_gl win32_audio rgl_d3d12 rgl_vk savestate'.split():continue
    extra=['-include',str(r/'savestate.h')]+[i for i in a if i.startswith('-DUMK3_STATE') or i.startswith('-DUMK3_NO_')]
    if p.stem=='achievements':
        t=p.read_text(encoding='utf8')
        for signature,ret in [('int achievementsUnlock(int id)','0'),('void achievementsDraw(void)','')]:
            header=signature+'\n{'
            assert t.count(header)==1
            t=t.replace(header,header+'\n    extern int achievements_enabled;\n    if(!achievements_enabled)return '+ret+';')
        p=b/'achievements.c'
        p.write_text(t,encoding='utf8')
    if p.stem=='game_main':
        t=p.read_text(encoding='utf8').replace('acc += dt * fight_speed();','acc = 1.0 / 60.0;').replace('int main(int argc','int game_main(int argc')
        t=t.replace('    st_init();','    extern int video_w,video_h,hide_controls,skip_intro,tablet,port_music_pct,port_sfx_pct,music_level,sfx_level; extern char aspect[],player_name[]; g_cfg_w=video_w;g_cfg_h=video_h;strcpy(g_cfg_aspect,aspect);g_aspect=parse_aspect(aspect);g_ui_k=tablet?2:1;g_cfg_buttons=6;PortHideControls=hide_controls;g_cfg_skip_intro=skip_intro;port_music_pct=music_level;port_sfx_pct=sfx_level; st_init();')
        t=t.replace("    long   ticks = 0;","    static long ticks = 0;").replace("    int    focused = 1,","    static int focused = 1,").replace("    double last, acc = 0.0;","    static double last, acc = 0.0; static int ready; if(ready)goto tick;")
        t=t.replace("    while (plat_poll() && !g_quit_now) {","    ready=1; tick: while (plat_poll() && !g_quit_now) {").replace("        pace_frame();","        return 0;")
        t=t.replace('prof_load(g_ini_path, Language', 'prof_load(g_ini_path, *player_name ? player_name : Language')
        p=b/'game_main.c'
        if not p.exists() or p.read_text(encoding='utf8')!=t:p.write_text(t,encoding='utf8')
    if p.stem=='lime_platform':
        t=p.read_text(encoding='utf8').replace('2048u << 20, 1536u << 20, 1024u << 20, 768u << 20,','')
        t=t.replace('640u << 20, 512u << 20, 384u << 20,','384u << 20,')
        p=b/'lime_platform.c'
        if not p.exists() or p.read_text(encoding='utf8')!=t:p.write_text(t,encoding='utf8')
    files.append((p,extra))
files.extend((p,[]) for p in [z/'miniz.c',*P('native').glob('*.c')])
def obj(p):return b/((p.parent.parent.name+'_' if p.stem.lower()=='events' else '')+p.stem+'.o')
def compile_one(item):
    p,extra=item
    o=obj(p)
    if p.stem!='render' and o.exists() and o.stat().st_mtime>max(p.stat().st_mtime,P(__file__).stat().st_mtime):return True
    if p.stem in ('moves','mkcanned'):
        ir=o.with_suffix('.ll')
        sp.run([llvm/'clang.exe',*flags,*extra,'-fno-jump-tables','-S','-emit-llvm',p,'-o',ir],check=True)
        q=sp.run([llvm/'clang.exe','--target=x86_64-linux-musl','-c',ir,'-o',o],capture_output=True)
    else:q=sp.run([llvm/'clang.exe',*flags,*extra,'-c',p,'-o',o],capture_output=True)
    (b/(p.stem+'.log')).write_bytes(q.stderr)
    if q.returncode:print(p.name,q.stderr.decode(errors='replace').split('error:')[-1][:90],flush=True)
    return not q.returncode
with cf.ThreadPoolExecutor(6) as pool:
    if not all(list(pool.map(compile_one,files))):sys.exit(1)
link=(m/'source/guest/linkscript.T').read_text().replace('0x36f00000000','0x400000')
(b/'link.T').write_text(link)
api='SetGpuBridge Init FrameAdvance SetButton SetAxis GetLoadError GetVideoBgra GetVideoWidth GetVideoHeight GetAudio GetAudioSampleCount GetMemoryDomainCount GetMemoryDomainName GetMemoryDomainPtr GetMemoryDomainSize GetMemoryDomainWritable __wbxsysinfo'
args=['--wrap=fopen','--wrap=fclose','--wrap=stat','-static','--gc-sections','--error-limit=0','--build-id=sha1','-T',b/'link.T',*[x for n in api.split() for x in ('-u',n)],*sorted((v/'startup').glob('*.o')),*[obj(p) for p,_ in files],v/'libc.a','-o',b/'core.wbx']
sp.run([llvm/'ld.lld.exe',*args],check=True)
