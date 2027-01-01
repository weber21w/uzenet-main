"""Air voice entry changes only the request, preserving linked gameplay state."""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_c_stack import CStack
from check_model_rules import seed
from native_picture import asset_dir
from source_quick_audio import voice_base

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--reference',type=Path,required=True);a=p.parse_args();out=a.candidate.resolve();reference=a.reference.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v

def machine(path):
    avr.artifact=lambda profile,suffix:path/('MK'+suffix)
    c=CPU('air-entry');c.symbols={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
    c.symbols.update(mk_dispatch_pose=c.symbols['walk_cache']+140,mk_command_velocity=c.symbols['walk_cache']+28,mk_object_velocity=c.symbols['walk_cache']+158)
    rom=(path/'MK.bin').read_bytes();uze=(path/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom;c.path=path;c.sha=hashlib.sha256(uze).hexdigest();return c

before,after=machine(reference),machine(out)
fields={'mk_action':2,'mk_action_tick':2,'mk_hit_latched':2,'mk_no_block':2,'mk_combo_phase':2,'mk_button_mode':2,'mk_skill_step':2,'mk_skill_tick':2,'mk_punch_pending':2,'mk_punch_variant':2,'attack_facing':2,'mk_front_player':1,'mk_native_jump':2,'mk_stance':2,'mk_jump_height':2,'mk_launch_height':2,'mk_prop_ready':2,'mk_reaction':2,'react_edge':2,'mk_react_pending':2,'air_saved':4,'mk_jump_fraction':4,'mk_prop_y':4,'mk_native_y':2,'mk_movement_step':2,'mk_command_velocity':8,'mk_object_velocity':8,'native_velocity':8}
# react_pending is a named scratch byte, published by check_port's ABI.
for c in (before,after):c.symbols['mk_react_pending']=c.symbols['walk_cache']+146

def invoke(c,f,player,mirror,direction,action,tick):
    sym=c.symbols;c.mem[256:4352]=bytes(4096);seed(c,sym,c.path);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.mem[0x5d:0x5f]=bytes([255,16]);guard=sym['__bss_end'];c.mem[guard:guard+16]=bytes([165])*16
    def put(n,i,v,size=1):
        address=sym[n]+i*size;c.mem[address:address+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
    for q in (0,1):
        put('mk_fighter',q,f);put('mk_x',q,70 if bool(q)^mirror else 10,2);put('position_fraction',q,15 if q else 0);put('mk_motion_remainder',q,0x1fff if q else 1,2);put('mk_dispatch_pose',q,37+q,2)
    for n,v in (('mk_native_jump',1),('mk_stance',4),('mk_jump_height',20),('mk_native_y',-30),('mk_movement_step',5),('mk_jump_fields',40),('jump_dx',direction*24),('mk_skill_step',6),('mk_skill_tick',7),('mk_punch_pending',3),('mk_combo_phase',1),('mk_reaction',0),('mk_prop_ready',65),('mk_strike_kind',0),('mk_hit_latched',1)):put(n,player,v)
    put('mk_jump_fraction',player,65000,2);put('mk_game_ticks',0,tick,2);put('audio_sfx_request',0,255)
    for n,v in (('mk_command_velocity',0x12345),('mk_object_velocity',-0x23456),('native_velocity',0x34567)):put(n,player,v,4)
    c.r[24]=player;c.r[22]=action;c.run(sym['StartAction'],-1)
    assert c.sp()==4351 and not c.calls and c.r[1]==0 and c.mem[guard:guard+16]==bytes([165])*16
    return {n:bytes(c.mem[sym[n]:sym[n]+length]).hex() for n,length in fields.items()},c.mem[sym['audio_sfx_request']]

cases=0
for fighter in (1,2,3,5,6,4,7,8):
    for player in (0,1):
        for mirror in (False,True):
            for direction in (-1,0,1):
                for action in (8,9):
                    for tick in (0,1,255,65535):
                        old,old_request=invoke(before,fighter,player,mirror,direction,action,tick)
                        new,request=invoke(after,fighter,player,mirror,direction,action,tick)
                        assert old_request==255,'Reference already has air voices; use the preserved CPU-only build'
                        assert new==old,(fighter,player,mirror,direction,action,tick,'air gameplay state changed',{n:(old[n],new[n]) for n in fields if old[n]!=new[n]})
                        voice=voice_base(fighter,0);expected=255 if voice==255 else voice+(tick&1)
                        assert request==expected,(fighter,player,mirror,direction,action,tick,'voice',request,expected)
                        cases+=1
    print('Air entry gameplay state and voice request passed:',fighter,flush=True)
r=dict(passed=True,uze_sha256=after.sha,reference_uze_sha256=before.sha,cases=cases,gameplay_fields=fields,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked StartAction, all eight fighters/both owners/facings, upright and both angled directions, punch/kick, four tick variants. Every listed gameplay state byte matches the CPU-only reference; only the source-grouped voice request changes. No IRQ/compositor/input-gate or complete-gameplay claim.')
(out/'air-entry-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print({k:r[k] for k in ('passed','uze_sha256','reference_uze_sha256','cases')})
