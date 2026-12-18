"""Replace only the existing tower payloads, preserving all frontend offsets."""
import json,hashlib
from pathlib import Path
import numpy as np
from battle_plan_assets import build
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
def generate():
    m=json.loads((O/'frontend.json').read_text());blob=bytearray((O/'FRONT.DAT').read_bytes());before=bytes(blob)
    names=['JOHNNY CAGE','KANO','SUB-ZERO','SONYA','RAIDEN','LIU KANG','SCORPION','GORO','SHANG TSUNG','REPTILE']
    plans,orders,markers=build(R,names)
    assert orders==m['battle_orders'] and len(plans)==10
    at=m['battle_palette'];pal=np.frombuffer(bytes(blob[at:at+16]),np.uint8).copy()
    # Replace a near-black redundant shade with dedicated white for the labels.
    if 255 not in pal:pal[13]=255
    blob[at:at+16]=pal.tobytes()
    def rgb(p):return np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1)
    palette=rgb(pal.astype(int));lookup=((rgb(np.arange(256))[:,None]-palette)**2).sum(2).argmin(1)
    def encode(im):
        a=np.asarray(im,dtype=int);dac=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
        indices=lookup[dac].astype(np.uint8);return ((indices[:,::2]<<4)|indices[:,1::2]).tobytes()
    for i,(plan,marker) in enumerate(zip(plans,markers)):
        start=m['battle_rows'][i];payload=encode(plan)+encode(marker)
        assert len(payload)==412*80+200
        blob[start:start+len(payload)]=payload;plan.save(O/f'battle-plan-{i}.png')
    end=m['battle_rows'][-1]+412*80+200
    assert blob[:at]==before[:at] and blob[end:]==before[end:] and len(blob)==len(before)
    (O/'FRONT.DAT').write_bytes(blob)
    m['battle_text_style']='native-resolution 5x7 bitmap; one-pixel shadow over original plane-B stone'
    (O/'frontend.json').write_text(json.dumps(m,indent=2))
    report=dict(passed=True,plans=10,labels_per_plan=13,unchanged_bytes_outside_tower=True,frontend_bytes=len(blob),front_sha256=hashlib.sha256(blob).hexdigest())
    (O/'ladder-text-assets-checks.json').write_text(json.dumps(report,indent=2));print(report)
if __name__=='__main__':generate()
