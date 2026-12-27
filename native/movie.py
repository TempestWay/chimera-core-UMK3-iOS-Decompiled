"""Record a movie in Chimera and play back its own input log in a fresh project."""
from pathlib import Path as P
import subprocess as sp,sys,hashlib
b=P('work/n').resolve()
runner=P(r'H:\EMULADORES\chimera Nightly 2026-12-12 (414da0c9)\bin\chimera-run.exe')
core=b/'UMK3-iOS-Decompiled.chimeraCore'
ipa=next(P('.').resolve().glob('*.ipa'))
schedule=[(80,1),(105,13),(180,13),(245,13),(315,26),(390,26),(460,13),(540,13),(610,13),(720,13),(850,4),(890,7),(900,4),(1250,3),(1270,7),(1300,4),(1320,19),(1350,4),(1357,7)]
def row(i):
    p1=list('.'*17)
    p2=list('.'*11)
    for f,k in schedule:
        if f<=i<f+3:
            if 15<=k<26:p2[k-15]='1'
            else:p1[k if k<15 else k-11]='UDLR12B34rSPMTECX'[k if k<15 else k-11]
    return '|0,0,'+''.join(p1)+'|'+''.join(p2)+'|\n'
def main(n):
    src=b/'inputs.txt'
    src.write_text(''.join(map(row,range(n))))
    results=[]
    for name in ['record','replay']:
        proj=b/f'{name}{n}.chimeraProject'
        raw=b/f'{name}{n}.tga'
        sp.run([runner,'--new-project',proj,core,'--file','rom='+str(ipa),'--movie',src,'--settings','{"resolution":"640x360","filter":"Nearest"}'],check=True)
        cmd=[runner,'--project',proj,core,'--files',ipa.parent,'--frames',str(n),'--final-screenshot',raw]
        if name=='record':
            src=b/'recorded.txt'
            cmd+=['--record',src]
        with (b/f'{name}.log').open('wb') as out:
            sp.run(cmd,check=True,stdout=out,stderr=out)
        results.append(hashlib.sha256(raw.read_bytes()).hexdigest())
        print(name,results[-1],flush=True)
    assert results[0]==results[1]
if __name__=='__main__':main(int(sys.argv[1]))
