"""Exercise repeated full states against Chimera's public engine API on Windows."""
import ctypes as c, hashlib, os, sys, subprocess
import json,time
from movie import schedule, runner, ipa, core
from pathlib import Path as P
b=P("work/n").resolve()
rom=P(".").resolve()
folder=P(r'H:\EMULADORES\chimera Nightly 2026-12-12 (414da0c9)\lib')
dllpath=os.add_dll_directory(str(folder))
lib=c.CDLL(str(folder/'libchimera.dll'))
err=c.c_char_p()
def fn(name,ret,*args):
    f=getattr(lib,'ce_'+name)
    f.argtypes=args
    f.restype=ret
    return f
ptr,txt,num,size=c.c_void_p,c.c_char_p,c.c_int,c.c_uint64
gpu='--gpu' in sys.argv
settings=dict(renderer='opengl-hw' if gpu else 'software',achievements='--achievements' in sys.argv)
if '--fast' in sys.argv:settings.update(resolution='640x360',filter='Nearest')
fn('gl_request',None,num)(int(gpu))
project_path=b/('states-'+hashlib.sha256(json.dumps(settings).encode()).hexdigest()[:8]+'-'+hashlib.sha256(core.read_bytes()).hexdigest()[:12]+'.chimeraProject')
if not project_path.exists():
    subprocess.run([runner,'--new-project',project_path,core,'--file','rom='+str(ipa),'--settings',json.dumps(settings)],check=True)
project=fn('project_open',ptr,txt,ptr)(os.fsencode(project_path),c.byref(err))
assert project,err.value
fn('project_resolve_dir',num,ptr,txt)(project,os.fsencode(rom))

s=fn('session_open_project',ptr,txt,ptr,txt,ptr,ptr,ptr,num,num,ptr)(os.fsencode(b/'UMK3-iOS-Decompiled.chimeraCore'),project,None,None,None,None,0,0,c.byref(err))
assert s,err.value
save=fn('session_save_state',ptr,ptr,ptr)
load=fn('session_load_state',num,ptr,ptr,size)
advance=fn('session_frame_advance',num,ptr,size,num)
video=fn('session_video',ptr,ptr)
width=fn('session_video_width',num,ptr)
height=fn('session_video_height',num,ptr)
audio=fn('session_audio',ptr,ptr,ptr)
error=fn('session_last_error',txt,ptr)
def tick(i,alternate=False):
    buttons=next((1<<k for f,k in schedule if f<=i<f+3),0)
    if i>=1400:
        buttons=1<<(2 if alternate else (3 if i%30<20 else 4))
    assert advance(s,buttons,1)>=0,error(s)
def sequence(first,count,alternate=False):
    frames=[]
    for i in range(first,first+count):
        tick(i,alternate)
        count_audio=num()
        data=audio(s,c.byref(count_audio))
        assert count_audio.value==800
        sound=c.string_at(data,4*count_audio.value)
        frames.append((hashlib.sha256(c.string_at(video(s),width(s)*height(s)*4)).hexdigest(),hashlib.sha256(sound).hexdigest()))
    return frames
def capture():
    n=size()
    addr=save(s,c.byref(n))
    assert addr,error(s)
    print('state bytes',n.value,flush=True)
    return c.string_at(addr,n.value)
target=int(sys.argv[1])
started=time.perf_counter()
for i in range(target):
    tick(i)
    if i%50==49:
        print('frame',i+1,'elapsed',round(time.perf_counter()-started,2),flush=True)
        from PIL import Image
        Image.frombytes('RGB',(width(s),height(s)),c.string_at(video(s),width(s)*height(s)*4),'raw','BGRX').save(b/(settings['renderer']+'frame%d.png'%(i+1)))
if gpu:assert fn('session_gpu_drew',num,ptr)(s),'No GPU bridge'
a=capture()
ref=sequence(target,12)
bstate=capture()
ref2=sequence(target+12,12)
print('moving',len(set(ref+ref2)),flush=True)
assert len(set(ref+ref2))>1
bad=0
for i in range(3):
    data,expected,first=(a,ref,target) if i%3!=2 else (bstate,ref2,target+12)
    assert load(s,data,len(data))==0,error(s)
    result=sequence(first,len(expected))
    delta=sum(x!=y for x,y in zip(result,expected))
    print('load',i+1,'frame',first,'changed',len(set(result)),'mismatches',delta,flush=True)
    bad+=delta
if target>=1400:
    assert load(s,a,len(a))==0
    alt=sequence(target,24,True)
    changed=sum(x[0]!=y[0] for x,y in zip(alt,ref+ref2))
    print('alternate input changed',changed,'video frames',flush=True)
    assert changed>0
fn('session_free',None,ptr)(s)
fn('project_free',None,ptr)(project)
assert bad==0,bad
