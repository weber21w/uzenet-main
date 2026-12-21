"""Package build 3 MAP0 over the complete build 2 loading-hint bundles.
Run after both .speed-build-*-0 single builds have passed.
"""
from pathlib import Path
import hashlib,json,shutil
from build_uze_bundle import read_uze,ROM_BYTES
from avr_elf_size import avr_size
R=Path(__file__).resolve().parents[1];out=R/'build/ready-lobby';out.mkdir(exist_ok=True)
report={'hardware_tested':False,'peak_stack_measured':False,'editions':{}}
for edition,name,prefix,identity in [('midi','MGABMBER.UZE','MBRMAP','MB4MIDI0'),('ex','MGABMB4X.UZE','MB4MAP','MB4ADPC0')]:
    original=(R/'build/network-speed'/edition/name).read_bytes()
    work=R/('.speed-build-'+edition+'-0')
    record=read_uze(work/(prefix+'0.UZE'))
    assert identity.encode()+bytes([3,0,0,0]) in record
    flash,ram=avr_size(work/'MegaBomber.elf')
    assert flash<=61440 and ram==(3831 if edition=='midi' else 3832)
    blob=original[:ROM_BYTES]+record+original[2*ROM_BYTES:]
    assert len(blob)==len(original)
    (out/name).write_bytes(blob);shutil.copy2(work/'MegaBomber.elf',out/(edition+'.elf'))
    report['editions'][edition]={'trial_sha256':hashlib.sha256(blob).hexdigest(),'test_flash':flash,'test_static_ram':ram,'flash_free':61440-flash,'ram_tiles':36,'build':3}
(out/'footprint.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
