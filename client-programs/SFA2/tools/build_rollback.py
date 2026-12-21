"""Compile an isolated rollback candidate using the current exported assets.

Does not replace default ROMs or publish. Asset regeneration remains build_fifo.py.
"""
import hashlib,json,os,re,shutil,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BASE=Path(os.environ.get('SFA2_ASSET_BASE',ROOT/'build/audio-fifo'));OUT=Path(os.environ.get('SFA2_ROLLBACK_OUT',ROOT/'build/rollback'));OUT.mkdir(exist_ok=True)
for p in BASE.iterdir():
    if p.suffix in ('.h','.c','.inc') or p.name=='assets.json':
        shutil.copyfile(p,OUT/p.name)
from fmv_resident import refresh as refresh_fmv_resident
pack,preload_report=refresh_fmv_resident((BASE/'WALK.DAT').read_bytes(),json.loads((BASE/'assets.json').read_text()))
# Keep corrections local to this candidate. Never write through an old build
# symlink into the shared asset export or an earlier verified checkpoint.
dependency=OUT/'SFA2.DAT'
if dependency.exists()or dependency.is_symlink():dependency.unlink()
dependency.write_bytes(pack)
alias=OUT/'WALK.DAT'
if alias.exists()or alias.is_symlink():alias.unlink()
alias.symlink_to(dependency.resolve())
(OUT/'fmv-resident-checks.json').write_text(json.dumps(preload_report,indent=2)+'\n')
assets=type('Assets',(),{'HEIGHT':128})()
source=(ROOT/'tools/build_fifo.py').read_text()
exec(source[source.index('BIN=Path('):source.index("pack=(OUT/'WALK.DAT').read_bytes()")])
exec(source[source.index('def tool('):source.index('objects=[]')])
flags+=['-DSFA2_ROLLBACK=1','-fno-tree-loop-optimize']
compilation=source[source.index('objects=[]'):source.index('memory=dict(')]
compilation=compilation.replace("'-Wl,--gc-sections,--relax'","'-fno-tree-loop-optimize','-Wl,--gc-sections,--relax'")
exec(compilation)
entry=next(line.split() for line in symbols.splitlines() if line.split()[-1]=='net_state')
address,length=int(entry[0],16),int(entry[1],16)
binary=(OUT/'SFA2-walk.bin').read_bytes()
ranges=[struct.unpack_from('<HB',binary,address+i) for i in range(0,length,3)]
state_bytes=sum(n for p,n in ranges)
assert 0<state_bytes<=512 and all(n for p,n in ranges)
assert len({p+i for p,n in ranges for i in range(n)})==state_bytes
layout=json.loads((BASE/'memory.json').read_text())
assert layout.get('rollback_snapshot_offset',layout['highest_spi_address_exclusive'])<=0x3f0000
report=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,
            flash_free=61440-flash,rollback_window=4,snapshot_slots=8,snapshot_stride=512,
            snapshot_bytes=state_bytes,snapshot_bank=63,code_sha256=hashlib.sha256(binary).hexdigest(),
            published=False,compiler=tool('avr-gcc','--version').splitlines()[0],
            network_assembly=os.environ.get('SFA2_ASM_NETWORK','1')=='1',
            network_poll_assembly=os.environ.get('SFA2_ASM_NETWORK','1')=='1',
            bus_assembly=os.environ.get('SFA2_ASM_BUS','1')=='1')
(OUT/'memory.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
