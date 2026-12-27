import json, os, subprocess, zipfile
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
llvm=Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/x64/bin'
kit=Path(os.getenv('MINIBOX','../VCOP3/kit/extern/chimera-common-minibox'))
import notice
notice.generate()
flags='--target=x86_64-linux-musl -O2 -ffreestanding -fno-builtin -fno-exceptions -fno-rtti -fno-stack-protector -fno-pic -mcmodel=large -mno-red-zone -fvisibility=hidden'
subprocess.run([llvm/'clang++.exe',*flags.split(),'-c','core.cpp','-o','core.o'],check=True)
subprocess.run([llvm/'ld.lld.exe','-static','--build-id=sha1','-T',kit/'source/guest/linkscript.T','-o','core.wbx','core.o'],check=True)
name='UMK3-iOS-Decompiled'
ctrl='UMK3 Dual'
keys='Up Down Left Right HP LP Block HK LK Run Special Pause Moves Start Back'.split()
buttons=['P1 '+k for k in keys]+['P2 '+k for k in keys[:11]]
binds='W S A D U I O J K L H P M Enter BackSpace Up Down Left Right Keypad7 Keypad8 Keypad9 Keypad4 Keypad5 Keypad6 Keypad0'.split()
assert len(buttons)==len(binds)==26
cfg=dict(coreName=name,kind='game',systemId='UMK3IOS',systemNames={'UMK3IOS':'Ultimate Mortal Kombat 3 iOS'},
    author='TempestWay',url='https://github.com/TempestWay/chimera-core-'+name,version='0.8.6',
    runsOn=['windows-x86_64'],romFile='umk3.ipa',deterministic=False,memoryLayoutMiB=[8,4,8,4,32],
    video=dict(drawEveryFrame=True,width=960,height=540,vsyncNumerator=60,vsyncDenominator=1,getBgra='GetVideoBgra'),
    audio=dict(samplesPerFrame=800,channels=2,rate=48000,get='GetAudio'),
    input=dict(name=ctrl,buttons=buttons,axes=[],mnemonics=dict(zip(keys,'UDLR12B34rSPMTE'))),settings=[],firmware=[])
with zipfile.ZipFile(name+'.chimeraCore','w',zipfile.ZIP_DEFLATED) as z:
    z.writestr('waterbox.config',json.dumps(cfg))
    z.writestr('default_keybinds.json',json.dumps(dict(AllTrollers={ctrl:dict(zip(buttons,binds))})))
    z.writestr('file_slots.json',json.dumps(dict(slots=[dict(id='rom',title='UMK3 iOS 1.2.59',min=1,max=1,formats=['ipa'],help='Use Jogar.cmd to start the x64 runtime with this IPA.')])))
    z.write('core.wbx')
    z.writestr('LICENSES.md','TempestWay - Windows x64 bridge. No game data included.')
