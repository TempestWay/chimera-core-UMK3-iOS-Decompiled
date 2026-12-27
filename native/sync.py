"""Test a project on the installed build across separate processes and file states."""
import json
import ctypes as c, hashlib, os, sys, subprocess, zipfile
from pathlib import Path as P
from movie import runner,ipa,row,b
folder=runner.parents[1]
gpu='--gpu' in sys.argv
settings=dict(resolution='640x360',filter='Nearest',renderer='opengl-hw' if gpu else 'software')
core=folder/'cores/UMK3-iOS-Decompiled.chimeraCore'
b=b/('sync-'+hashlib.sha256(core.read_bytes()).hexdigest()[:12]+'-'+settings['renderer'])
b.mkdir(exist_ok=True)
project_path=b/'UMK3-Arcade-Sync.chimeraProject'
assert core.read_bytes()==(b.parent/core.name).read_bytes()
if not project_path.exists():
    entries=[]
    for i in range(1800):
        line=row(i)
        if i>=1400:
            k=3 if i%40<16 else 4 if i%40<20 else 7 if i%40<25 else 6
            chars=list('.'*17)
            chars[k]='UDLR12B34rSPMTECX'[k]
            line='|0,0,'+''.join(chars)+'|...........|\n'
        entries.append(line)
    (b/'arcade.txt').write_text(''.join(entries))
    subprocess.run([runner,'--new-project',project_path,core,'--file','rom='+str(ipa),'--movie',b/'arcade.txt','--settings',json.dumps(settings)],check=True)
dllpath=os.add_dll_directory(str(folder/'lib'))
lib=c.CDLL(str(folder/'lib/libchimera.dll'))
err=c.c_char_p()
def fn(name,ret,*args):
    f=getattr(lib,'ce_'+name)
    f.argtypes=args
    f.restype=ret
    return f
ptr,txt,num,size=c.c_void_p,c.c_char_p,c.c_int,c.c_uint64
fn('gl_request',None,num)(int(gpu))
project=fn('project_open',ptr,txt,ptr)(os.fsencode(project_path),c.byref(err))
assert project,err.value
fn('project_resolve_dir',num,ptr,txt)(project,os.fsencode(ipa.parent))
s=fn('session_open_project',ptr,txt,ptr,txt,ptr,ptr,ptr,num,num,ptr)(os.fsencode(core),project,None,None,None,None,0,0,c.byref(err))
assert s,err.value
error=fn('session_last_error',txt,ptr)
movie=fn('movie_log_new',ptr)()
with zipfile.ZipFile(project_path) as z:
    data=z.read('input.input')
assert fn('movie_log_parse',num,ptr,txt,size)(movie,data,len(data))==0
assert fn('session_movie_load',num,ptr,ptr)(s,movie)==0,error(s)
length=fn('session_movie_length',size,ptr)(s)
assert length==1800,length
frame=fn('session_frame',size,ptr)
save=fn('session_state_save_file',num,ptr,txt,txt,num)
load=fn('session_state_load_file',num,ptr,txt,ptr,num,ptr)
advance=fn('session_movie_advance',num,ptr,size,ptr,num)
video=fn('session_video',ptr,ptr)
audio=fn('session_audio',ptr,ptr,ptr)
mode=sys.argv[1]
first=int(mode) if mode.isdigit() else 0
def state(i):return os.fsencode(b/('sync%d.state'%i))
if first:
    tag=c.create_string_buffer(64)
    n=num()
    assert load(s,state(first),tag,64,c.byref(n))==0,error(s)
    assert tag.value==b'UMK3'
    assert fn('session_movie_at',num,ptr,size)(s,first)==0,error(s)
    assert frame(s)==first,frame(s)
    print('restored',first,flush=True)
if mode=='replay':
    fn('session_greenzone_enable',None,ptr,size)(s,512*1024*1024)
trace=b/'baseline.sha256'
if mode!='baseline':
    ref=trace.read_text().splitlines()
    assert len(ref)==length
with (b/(mode+'.sha256')).open('w') as out:
    for i in range(first,length):
        assert advance(s,0,None,1)>=0,error(s)
        assert frame(s)==i+1
        n=num()
        pcm=audio(s,c.byref(n))
        assert n.value==800
        pic=c.string_at(video(s),640*360*4)
        digest=hashlib.sha256(pic).hexdigest()+' '+hashlib.sha256(c.string_at(pcm,3200)).hexdigest()
        print(digest,file=out)
        if mode!='baseline':assert digest==ref[i],(i+1,digest,ref[i])
        if (i+1)%200==0:
            print('checked',i+1,flush=True)
            out.flush()
        if mode=='baseline' and i+1 in (220,960,1500):
            assert save(s,state(i+1),b'UMK3',4)==0,error(s)
            print('saved',i+1,flush=True)
    from PIL import Image
    Image.frombytes('RGB',(640,360),pic,'raw','BGRX').save(b/(mode+'.png'))
if mode=='replay':
    seek=fn('session_seek',num,ptr,size)
    print('greenzone',fn('session_greenzone_count',size,ptr)(s),flush=True)
    for target in (1650,1510,1730,1590):
        assert seek(s,target)==0,error(s)
        assert frame(s)==target
        for j in range(target,target+10):
            assert advance(s,0,None,1)>=0,error(s)
            n=num()
            pcm=audio(s,c.byref(n))
            pic=c.string_at(video(s),640*360*4)
            digest=hashlib.sha256(pic).hexdigest()+' '+hashlib.sha256(c.string_at(pcm,n.value*4)).hexdigest()
            assert digest==ref[j],('seek',target,j+1,digest,ref[j])
        print('seek verified',target,flush=True)
if gpu:assert fn('session_gpu_drew',num,ptr)(s),'No GPU bridge'
fn('session_free',None,ptr)(s)
fn('project_free',None,ptr)(project)
fn('movie_log_free',None,ptr)(movie)
print('PASS',mode,length-first,flush=True)
