"""Execute linked fixed-pose scanout with cycle-timed SPI and SRAM sources."""
import json,sys,os,hashlib
os.environ["SFA2_HEIGHT"]="128"
os.environ["SFA2_FIFO"]="1"
from pathlib import Path
from walk_config import ROOT,OUT,HEIGHT,TOP,BOTTOM
from video_layout import SOURCE_ROWS,VISIBLE_HEIGHT,FIRST_RENDER_LINE
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import audio_avr_model as test_scanout
from check_spi_scanout import SPI
class SPI4M(SPI,test_scanout.AVR):
    def __init__(self,profile):
        test_scanout.AVR.__init__(self,profile)
        self.ram=bytearray(4*1024*1024)
        self.selected=False;self.phase=0;self.addr=0;self.ready=0;self.received=0
    run=test_scanout.AVR.run
    def io_read(self,port):
        return SPI.io_read(self,port) if port==0x2e else self.mem[32+port]
    def io_write(self,port,value):
        data_transfer=port==0x2e and self.selected and self.phase>=4
        if port!=0x2e:self.mem[32+port]=value;return
        super().io_write(port,value)
        if data_transfer:
            assert 0<=self.addr-1<len(self.ram),'SPI address outside the configured chip'
            self.received=self.ram[self.addr-1]
test_scanout.artifact=lambda profile,suffix:OUT/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
cpu=SPI4M('probe');rom=(OUT/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
pack=(OUT/'WALK.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
from walk_reference import compose_actions,action_actors
state=[8,112,0,1,0,120]
expected=compose_actions(pack,state,action_actors(state,meta)[0])
cpu.ram=bytearray(4*1024*1024)
cpu.ram[:len(pack)]=pack
rows=bytearray()
for y in SOURCE_ROWS:
    if y<TOP:bank,address=0,meta['hud_offset']+y*80
    elif y>=BOTTOM:bank,address=0,meta['hud_offset']+(y-(BOTTOM-TOP))*80
    else:
        bank,address=61,y*200+60
        cpu.ram[bank*65536+address:bank*65536+address+80]=expected[y*80:(y+1)*80]
    rows.extend((bank,address>>8,address&255))
cpu.mem[sym['walk_scanrows']:sym['walk_scanrows']+len(rows)]=rows
crop=int(os.environ.get('SFA2_RASTER_CROP','0'))
cpu.mem[sym['walk_scanstart']:sym['walk_scanstart']+2]=(sym['walk_scanrows']+crop*3).to_bytes(2,'little')
cpu.mem[sym['walk_ready']]=1
VISIBLE=int(os.environ.get('SFA2_RASTER_LINES',VISIBLE_HEIGHT))
assert (crop,VISIBLE) in ((0,104),(0,VISIBLE_HEIGHT),(7,110))
cpu.mem[sym['render_lines_count']]=VISIBLE
cpu.mem[sym['sync_pulse']]=252-FIRST_RENDER_LINE+2
cpu.mem[sym['walk_palette']:sym['walk_palette']+16]=pack[:16]
expected=bytes(pack[n] for b in expected for n in (b>>4,b&15))
# Exercise music and both auxiliary channels together, including ring wrap.
for lane,slot,size in [('music',0,192),('sfx',0,96),('sfx',1,96)]:
 for suffix,value in [('volume',192),('accumulator',128),('active',1)]:cpu.mem[sym['spiram_adpcm_'+lane+'_'+suffix]+slot]=value
 a=sym['audio_'+lane+'_ring']+slot*size;cpu.mem[a:a+size]=bytes([17])*size
 cpu.mem[sym['audio_'+lane+'_head']+slot]=size-1
 if os.environ.get('SFA2_FIFO_EMPTY')=='1':cpu.mem[sym['audio_'+lane+'_head']+slot]=0
 if os.environ.get('SFA2_FIFO_IDLE')=='1':cpu.mem[sym['spiram_adpcm_'+lane+'_active']+slot]=0
 if lane=='sfx' and os.environ.get('SFA2_FIFO_PENDING')=='1':
  cpu.mem[sym['spiram_adpcm_sfx_active']+slot]=2
  cpu.mem[sym['spiram_adpcm_sfx_pending_volume']+slot]=192
cpu.run(sym['walk_video'],-1)
outputs=[(t,v) for t,port,v in cpu.outputs if port==8]
assert len(outputs)==VISIBLE*161,len(outputs)
spacing=set();offsets=set();bad=0
for y in range(VISIBLE):
    row=outputs[y*161:(y+1)*161]
    bad+=sum(a!=b for a,b in zip(bytes(v for _,v in row),expected[SOURCE_ROWS[y+crop]*160:(SOURCE_ROWS[y+crop]+1)*160]+b'\0'))
    spacing.update(b[0]-a[0] for a,b in zip(row,row[1:]));offsets.add(row[0][0]-cpu.syncs[y])
periods={b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}
report=dict(pixels_verified=160*VISIBLE,pixel_mismatches=bad,pixel_periods=sorted(spacing),line_periods=sorted(periods),first_hsync=cpu.syncs[0],first_pixel_after_hsync=sorted(offsets),spi_collisions=0)
print(json.dumps(report,indent=2))
assert bad==0;assert spacing=={9};assert periods=={1820}
assert offsets=={298} and cpu.syncs[0]==1357
assert cpu.mem[sym['sync_pulse']]==252-FIRST_RENDER_LINE+1-VISIBLE
assert {r-f for f,r in zip(cpu.syncs,cpu.sync_rises)}=={136}
mode='empty' if os.environ.get('SFA2_FIFO_EMPTY')=='1' else 'idle' if os.environ.get('SFA2_FIFO_IDLE')=='1' else 'active'
assert cpu.mem[sym['audio_music_underruns']]==(1 if mode=='empty' else 0)
assert cpu.mem[sym['audio_sfx_underruns']]==(1 if mode=='empty' else 0)
report.update(passed=True,mode=mode,render_lines=VISIBLE,pending=os.environ.get('SFA2_FIFO_PENDING')=='1',rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/('raster-'+mode+('-pending' if report['pending'] else '')+('-short' if VISIBLE!=VISIBLE_HEIGHT else '')+'-checks.json')).write_text(json.dumps(report,indent=2))

