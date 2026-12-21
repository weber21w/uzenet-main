"""Stress the lossless codec with historical in-progress TAS SPI captures.
These may predate current assets/field layouts: byte-preservation and size
evidence only, not evidence that old saves can run on the current cartridge.
"""
from pathlib import Path
import json,subprocess
from check_emulator import ROOT,OUT
from level_pack import read_level_pack
from check_snapshot_delta import joined,decode

def main():
    d=ROOT/'build/uzenet/snapshot';cases=[]
    candidates=sorted((ROOT/'build').glob('tas*-fixed/continuation.spi'))
    for path in candidates:
        spi=path.read_bytes()
        if len(spi)!=131072 or spi[11808:11812]!=b'LEV2':continue
        level=spi[11812];asset=OUT/f'LVL{level:03d}.DAT'
        if not asset.exists():continue
        pack=read_level_pack(asset);base=joined(pack+bytes(131072-len(pack)))
        state=joined(spi);(d/'history-base.bin').write_bytes(base);(d/'history-state.bin').write_bytes(state)
        result=subprocess.run([str(d/'codec-test.exe'),str(d/'history-base.bin'),str(d/'history-state.bin'),str(d/'history.delta')],text=True,capture_output=True,check=True)
        assert decode(base,(d/'history.delta').read_bytes())==state
        size,blocks=map(int,result.stdout.split())
        cases.append(dict(source=str(path.relative_to(ROOT)),level=level+1,bytes=size,changed_blocks=blocks))
    assert cases
    report=dict(passed=True,cases=cases,minimum=min(c['bytes'] for c in cases),maximum=max(c['bytes'] for c in cases),
      scope='Historical in-progress worlds versus current default asset variants; preserves every captured byte. Not a checkpoint migration or networking test. Older captures may lack serialized SRAM fields.')
    (d/'history-report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='cases'}));print('cases',len(cases))
if __name__=='__main__':main()
