"""Complete linked normal-input dispatch against the verified branch version."""
import argparse,hashlib,itertools,json
from pathlib import Path
from check_contact_cache_avr import Contact

class Input(Contact):
    pass # Shared exact constant-array initialization/comparison lives in Contact.

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Input(a.baseline.resolve());new=Input(a.artifacts.resolve())
    assert old.bank==new.bank and old.variables.keys()==new.variables.keys()
    # Logical MK buttons after the positional PS1/SNES adapter.
    buttons=(1024,2048,1,256,512) # LP, LK, HK, HP, Block
    cases=0;deltas=[]
    def run(g,slot,seat,face,gap,mode,held,edge,flight,low):
        g.prepare(slot,seat,face,gap,0,0,0,mode=1)
        g.pair('punch_low',seat,low,0)
        g.pair('mk_strike_kind',seat,19,0)
        g.pair('mk_stance',seat,4 if flight else 0,0)
        g.pair('mk_native_jump',seat,int(bool(flight)),0)
        g.pair('mk_native_y',seat,246 if flight==2 else 216,0)
        g.pair('mk_movement_step',seat,20 if flight==2 else 10,0)
        g.pair('jump_dx',seat,24 if flight else 0,0)
        g.pair('mk_jump_fields',seat,40,0)
        g.put('mk_input_raw',b''.join((held if q==seat else 0).to_bytes(2,'little') for q in (0,1)))
        _,reads,audio,cycles=g.invoke('ExtendedInput',[seat,(held,2),(edge,2),mode])
        return g.snapshot(),reads,audio,cycles
    for slot in range(8):
      for seat,face,gap,mode,mask,flight in itertools.product((0,1),(0,1),(31,160),(1,2,3),range(32),(0,1,2)):
        edge=sum(b for n,b in enumerate(buttons) if mask>>n&1)
        # Exercise held directions, down+back, and Select's input lock.
        direction=(0,32,64,128,96,160,4)[(mask+slot+seat)%7]
        held=edge|direction;low=(mask+face)&1
        args=(slot,seat,face,gap,mode,held,edge,flight,low)
        x=run(old,*args);y=run(new,*args)
        assert x[:3]==y[:3],(args,'input dispatch differs',[k for k in x[0] if x[0][k]!=y[0][k]])
        cases+=1;deltas.append(x[3]-y[3])
      print('Linked normal input passed slot:',slot,flush=True)
    args=(0,0,0,160,1,1024,1024,0,0)
    good=run(new,*args)
    tables=[(n,at) for n,at in new.sym.items() if n.startswith('normal_inputs')]
    assert len(tables)==1,tables
    at=tables[0][1];saved=new.cpu.flash[at];new.cpu.flash[at]^=1
    try:
        bad=run(new,*args)
        assert good[:3]!=bad[:3],'Corrupted normal action escaped checked state'
    finally:new.cpu.flash[at]=saved
    result=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],cases=cases,
                cycle_savings_min=min(deltas),cycle_savings_max=max(deltas),button_masks=list(buttons),
                corrupted_table_negative=True,initialized_switch_constants=sorted(new.constants),
                checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                scope='Complete ExtendedInput and callbacks, both seats/facings, near/far, three modes, all32 simultaneous button subsets, early/late airborne gates and held-direction/Select samples. Named mutable state, reads/order, sound arguments and C ABI match. SPI and AudioHit mocked; live input/render/audio require emulator gates.')
    a.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
