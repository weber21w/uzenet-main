"""Classify every clip through the linked C routing/announcer queue helpers.

Only ring refill is intercepted. Routing, cancellation, effect-table reads,
publication and queue writes execute real AVR instructions with the hardware
stack. Music selection stops at the segment producer boundary.
"""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_spi_address import read_address
from native_picture import asset_dir
from avr_c_stack import CStack
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--diagnostic',action='store_true');parser.add_argument('--report',type=Path);options=parser.parse_args();OUT=asset_dir()
from check_artifact_binding import identify
binding=identify(OUT,diagnostic=options.diagnostic)
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('audio-priority');rom=(OUT/'MK.bin').read_bytes()
cpu.flash[:len(rom)]=rom
sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',a[-1])[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
cpu.breakpoints={sym['Read'],sym['AudioRefill'],sym['MusicSegment']}
metadata=json.loads((OUT/'audio.json').read_text());clips=metadata['clips'];blob=(OUT/'AUDIO.DAT').read_bytes()
# Named semantic roles, independent of the runtime's numeric predicate.
announcers={n for n,c in enumerate(clips) if c['name'].startswith(('name-','wins-'))}
announcers|={26,27,28,65} # FINISH HIM/HER, FLAWLESS, FIGHT
bike_voice=next(n for n,c in enumerate(clips) if c['name']=='sonya-bike-voice')
def route(new,old,active,lane):
    preferred=1 if active[0] and old[0] in announcers else lane
    ordinary=new not in announcers and new!=bike_voice
    if not ordinary or not active[preferred] or old[preferred]!=bike_voice:return preferred
    alternatives=[p for p in (0,1) if p!=preferred and (not active[p] or old[p] not in announcers|{bike_voice})]
    return alternatives[0] if alternatives else None

def run(function,new,old,active,lane,same_music=False,old2=0,active2=0):
    cpu.mem[256:4352]=bytes(4096);cpu.mem[0x5d:0x5f]=bytes([255,16])
    cpu.r[:]=[0]*32;cpu.r[24]=new;cpu.r[22]=lane
    cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.t=cpu.s=0
    cpu.mem[sym['audio_sfx_current']]=old
    cpu.mem[sym['spiram_adpcm_sfx_active']]=active
    cpu.mem[sym['audio_sfx_current']+1]=old2
    cpu.mem[sym['spiram_adpcm_sfx_active']+1]=active2
    cpu.mem[sym['mk_sfx']]=254
    cpu.mem[sym['queued_name']]=255
    for n,v in (('music_first',23),('music_end',42),('music_loop',17),('mk_music',new if same_music else (254 if new==255 else 255))):cpu.mem[sym[n]]=v
    pc=sym[function];effect=None
    for _ in range(8):
        cpu.run(pc,-1)
        if cpu.pc==sym['Read']:
            address=read_address(cpu,sym);dst=cpu.word(20);size=cpu.word(18)
            table=metadata['effect_table']['address'];effect=(address-table)//6
            assert size==6 and 0<=effect<len(clips) and address==table+effect*6,('unexpected effect read',address,size)
            assert effect==new,('published wrong effect',effect,new)
            offset=address-metadata['base'];cpu.mem[dst:dst+size]=blob[offset:offset+size]
        elif cpu.pc==sym['AudioRefill']:pass # No ISR or SPI ring production in this isolated model.
        else:break
        assert cpu.calls,'producer interception lost the C return address'
        cpu.pop();cpu.pop();pc=cpu.calls.pop()
    else:raise AssertionError('audio helper did not finish')
    requested=(cpu.mem[sym['audio_sfx_lane']],cpu.mem[sym['audio_sfx_last']]) if effect is not None else None
    if effect is None:
        assert list(cpu.mem[sym['audio_sfx_current']:sym['audio_sfx_current']+2])==[old,old2],('unpublished effect changed lane identity',function,new,old,old2)
        assert list(cpu.mem[sym['spiram_adpcm_sfx_active']:sym['spiram_adpcm_sfx_active']+2])==[active,active2],('unpublished effect cancelled a lane',function,new,old,old2)
    else:
        selected=requested[0];other=1-selected
        assert cpu.mem[sym['audio_sfx_current']+other]==[old,old2][other] and cpu.mem[sym['spiram_adpcm_sfx_active']+other]==[active,active2][other],('routing altered other lane',function,new,selected)
    return requested,cpu.mem[sym['queued_name']]
cases=0
for old in range(len(clips)):
 for active in (0,1,2):
  for new in range(3,len(clips)):
   for lane in (0,1):
    request,queue=run('AudioHit',new,old,active,lane)
    expected_lane=route(new,[old,0],[active,0],lane)
    assert request==(None if expected_lane is None else (expected_lane,new)) and queue==255,('hit routing',new,old,active,lane,request,queue)
    cases+=1
   request,queue=run('AudioEffect',new,old,active,0)
   waiting=new in announcers and active and old in announcers
   expected=route(new,[old,0],[active,0],0 if new in announcers else 1)
   assert (request,queue)==((None,new) if waiting else ((None if expected is None else (expected,new)),255)),('effect routing',new,old,active,request,queue)
   cases+=1
both_lane_cases=0
for old0 in (0,7,26,bike_voice):
 for old1 in (0,7,26,bike_voice):
  for active0 in (0,1,2):
   for active1 in (0,1,2):
    for new in range(3,len(clips)):
     for lane in (0,1):
      request,queue=run('AudioHit',new,old0,active0,lane,old2=old1,active2=active1)
      selected=route(new,[old0,old1],[active0,active1],lane)
      assert (request,queue)==((None if selected is None else (selected,new)),255),('two-lane hit',new,old0,old1,active0,active1,lane,request,queue)
      both_lane_cases+=1
     request,queue=run('AudioEffect',new,old0,active0,0,old2=old1,active2=active1)
     waiting=new in announcers and active0 and old0 in announcers
     selected=route(new,[old0,old1],[active0,active1],0 if new in announcers else 1)
     expected=(None,new) if waiting else ((None if selected is None else (selected,new)),255)
     assert (request,queue)==expected,('two-lane effect',new,old0,old1,active0,active1,request,queue)
     both_lane_cases+=1
track_cases=0
# LTO specializes this private AudioMusic caller to the five IDs its actual
# call sites pass. Injecting other values into that optimized boundary is
# outside its compiled contract. test_audio_music_layout covers the selector's
# complete 0..255 source contract separately.
for new in (0,1,2,9,10):
 for unchanged in (False,True):
    run('AudioMusic',new,0,0,0,same_music=unchanged)
    actual=[cpu.mem[sym[n]] for n in ('music_first','music_end','music_loop')]
    expected=[23,42,17] if unchanged else metadata['tracks'][new]
    assert actual==expected,('music selection changed',new,unchanged,actual,expected)
    track_cases+=1
report=dict(passed=True,**binding,routing_cases=cases,both_lane_cases=both_lane_cases,bicycle_voice_id=bike_voice,announcer_ids=sorted(announcers),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 music_selector_cases=track_cases,scope='Linked C routing, lane preservation, bicycle-voice protection, cancellation, publication, queue predicates and reachable music-selection calls; ring refill is intercepted. Invalid selector IDs are source-tested separately; full playback and run-event timing use emulator checks.')
(options.report or OUT/'audio-priority-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
