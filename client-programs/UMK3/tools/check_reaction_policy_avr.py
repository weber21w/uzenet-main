"""Compare complete linked reaction startup against the prior verified game.

Table reads are trapped; real SPI/interrupt service requires emulator checks.
All non-pointer gameplay bytes, ABI preservation and read addresses are checked.
"""
import argparse,hashlib,json,random,re,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from check_model_rules import seed
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr

class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v

class Game:
    def __init__(self,path):
        self.path=path;avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.cpu=CPU('reaction');self.rom=(path/'MK.bin').read_bytes();self.cpu.flash[:len(self.rom)]=self.rom
        self.sym={p[-1].split('.lto_priv.')[0]:int(p[0],16)&65535 for line in (path/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
        self.cpu.breakpoints={self.sym['Read']}
        self.data=bytearray(64*65536);bank=(path/'MK.DAT').read_bytes();self.data[:len(bank)]=bank
        self.bank=bank
        self.meta=json.loads((path/'reactions.json').read_text())['fighters']
    def put(self,n,value):
        at=self.sym[n];self.cpu.mem[at:at+len(value)]=value
    def get(self,n,size):
        at=self.sym[n];return bytes(self.cpu.mem[at:at+size])
    def prepare(self,slot,target,kind,initial):
        c=self.cpu;c.mem[:]=bytes(len(c.mem));c.r[:]=[0]*32;c.setsp(4351)
        seed(c,self.sym,self.path)
        self.put('mk_process_state',initial);self.put('mk_fighter',bytes([self.meta[slot]['engine_slot']]*2))
        self.put('mk_game_mode',bytes([1]));self.put('mk_round_winner',bytes([255]))
        self.put('mk_action',bytes([14,14]));self.put('mk_reaction',bytes(2));self.put('mk_stamina',bytes([47,48]))
        self.put('mk_input_playback',bytes([1]));self.put('mk_input_raw',bytes(4))
        self.put('mk_x',(80).to_bytes(2,'little',signed=True)+(140).to_bytes(2,'little',signed=True))
        self.put('attack_facing',bytes([0,1]));self.put('frozen_pose',bytes(4))
        height=(86,87,107,108,109)[(kind+slot+target)%5];f=self.meta[slot]
        y=3+f['ground']-f['bounds'][0][1]-height
        self.put('mk_prop_y',y.to_bytes(2,'little',signed=True)*2)
        self.put('spiram_adpcm_sfx_active',bytes([1,1]))
        c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0
        for reg in (*range(2,18),28,29):c.r[reg]=reg*13&255
        c.r[24]=target;c.r[22]=kind
        return c.r[:]
    def run(self,slot,target,kind,initial):
        saved=self.prepare(slot,target,kind,initial);c=self.cpu;pc=self.sym['PsxReactionStart'];reads=[]
        for _ in range(300):
            c.run(pc,-1)
            if c.pc!=self.sym['Read']:break
            address=read_address(c,self.sym);dst=c.word(20);n=c.word(18)
            assert 0<n<=256 and address+n<=len(self.data),('Unmapped source read',hex(address),n)
            c.mem[dst:dst+n]=self.data[address:address+n];reads.append((address,n))
            c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Reaction startup did not return')
        assert c.sp()==4351 and c.r[1]==0
        assert all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),'C ABI violation'
        sizes=dict(mk_process_state=109,walk_cache=256,mk_row_scratch=80,attack_facing=2,react_direction=2,react_pose=4,mk_prop_y=4,mk_load_bitmap=20,mk_stamina=2,mk_button_mode=2,mk_ending_done=2,mk_idle_age=2,oldmotion=2,native_walk_saved=4,mk_psx_buttons=4,mk_front_player=1)
        state={n:self.get(n,size) for n,size in sizes.items()}
        cache=bytearray(state['walk_cache']);cache[231]=cache[239]=0;state['walk_cache']=bytes(cache)
        return state,reads

def main():
    p=argparse.ArgumentParser();p.add_argument('--allow-own-table-relocation',action='store_true');p.add_argument('--same-data-regression',action='store_true',help='Compare unchanged banks after the policy migration; omit the historical pre-migration address-contract negative');p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);args=p.parse_args()
    old=Game(args.baseline.resolve());new=Game(args.artifacts.resolve());rng=random.Random(0x94201);cases=0;max_reads=0
    if args.same_data_regression:
        assert not args.allow_own_table_relocation and old.bank==new.bank,'Same-data regression requires identical banks and no relocation'
    own_relocation=None
    if args.allow_own_table_relocation:
        def own_table(game):
            return int(re.search(r'#define PSX_OWN_TABLE (\d+)UL',(game.path/'psx_assets.h').read_text())[1])
        first,last=own_table(old),own_table(new)
        assert first!=last,'Relocation mode requires an actual table move'
        for slot in range(8):
            for column in (*range(7),*range(8,16)):
                a=first+(slot*16+column)*4;b=last+(slot*16+column)*4
                assert old.bank[a:a+4]==new.bank[b:b+4],('Unexpected own-table pointer change',slot,column)
        own_relocation=dict(baseline=first,candidate=last,bytes=512,delta=last-first,unchanged_columns=[*range(7),*range(8,16)],allowed_reaction_lookup_columns=[4,5])
    for slot in range(8):
      for target in (0,1):
       for kind in range(62):
        for preserve in (0,128):
            initial=rng.randbytes(109)
            before,reads=old.run(slot,target,kind|preserve,initial);after,other=new.run(slot,target,kind|preserve,initial)
            assert before==after,(slot,target,kind,preserve,[name for name in before if before[name]!=after[name]])
            normalized=[]
            for address,width in reads:
                if own_relocation and own_relocation['baseline']<=address<own_relocation['baseline']+512:
                    offset=address-own_relocation['baseline']
                    assert width==4 and offset%4==0 and (offset//4)%16 in (4,5),('Unexpected relocated lookup',address,width)
                    shifted=address+own_relocation['delta']
                    assert old.bank[address:address+width]==new.bank[shifted:shifted+width]
                    address=shifted
                normalized.append((address,width))
            assert normalized==other,(slot,target,kind,preserve,'source read order differs',normalized,other)
            cases+=1;max_reads=max(max_reads,len(reads))
      print('Linked startup/corner policy passed slot:',slot,flush=True)
    # The old four-byte value violates the model read-address contract.
    # The real SPI wrapper truncates to24bits, so this is not a claim that
    # an old ROM must fail on hardware with the packed table.
    prior_address_negative=False
    if not own_relocation and not args.same_data_regression:
        original=old.data;old.data=new.data
        try:
            try:old.run(0,0,0,bytes(109))
            except AssertionError as error:assert 'Unmapped source read' in str(error),error
            else:raise AssertionError('Prior-ROM negative control did not reject packed addresses')
            prior_address_negative=True
        finally:old.data=original
    # A genuinely wrong policy must change the linked gameplay result.
    good,_=new.run(0,0,0,bytes(109))
    at=new.meta[0]['reaction_directory']+8+3  # kind0, short image
    value=new.data[at];new.data[at]^=1  # turn a hit into a block policy
    try:
        bad,_=new.run(0,0,0,bytes(109))
        assert bad!=good,'Corrupt policy did not affect the checked gameplay state'
    finally:new.data[at]=value
    report=dict(passed=True,production_ready=False,cases=cases,baseline_program_sha256=hashlib.sha256(old.rom).hexdigest(),linked_program_sha256=hashlib.sha256(new.rom).hexdigest(),linked_bank_sha256=hashlib.sha256(new.bank).hexdigest(),maximum_read_calls=max_reads,prior_32bit_address_contract_negative=prior_address_negative,own_table_relocation=own_relocation,corrupted_policy_negative_control=True,scope='Complete linked startup and callees for all62 kinds/eight fighters/both seats/preserve variants; identical109-byte process state, other gameplay bytes, read addresses/order and ABI (only explicitly verified own-table hurt/reaction-pointer relocation is allowed when requested). Reads mocked; no IRQ or full-match parity claim.',checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    report['same_data_regression']=args.same_data_regression
    args.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
