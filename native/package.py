import json,zipfile
from pathlib import Path
b=Path('work/n')
config=json.loads(Path('native/waterbox.config').read_text())
binds=json.dumps(json.loads(Path('native/keybinds.config').read_text()))
def store(z,name,data):
    z.writestr(zipfile.ZipInfo(name,(2026,12,12,0,0,0)),data,compress_type=zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(b/'UMK3-iOS-Decompiled.chimeraCore','w',zipfile.ZIP_DEFLATED) as z:
    store(z,'waterbox.config',json.dumps(config))
    store(z,'default_keybinds.json',binds)
    store(z,'file_slots.json',json.dumps(dict(slots=[dict(id='rom',title='UMK3 iOS 1.2.59',min=1,max=1,formats=['ipa'],help='Select the original iPhone IPA 1.2.59.')])))
    store(z,'core.wbx',(b/'core.wbx').read_bytes())
    store(z,'LICENSES.md','Local build from UMK3 PC 0.8.6 and your IPA. Do not redistribute.')
