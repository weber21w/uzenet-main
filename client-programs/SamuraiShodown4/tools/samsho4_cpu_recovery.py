"""Recover the normal MVS first-route Slash CPU recovery profile from P ROMs.

The rest of the CPU remains the port's model. This deliberately exports the
default MVS rank and original personality/mood tables, not invented weights.
"""
import hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ROSTER=(("haohmaru",0),("genjuro",7),("kazuki",16),("jubei",12),("sogetsu",17),("kyoshiro",5),("ukyo",6),("shizumaru",9),("charlotte",14),("gaira",10),("hanzo",3),("amakusa",11),("zankuro",13))
class Program:
    def __init__(self):
        self.parts=[];self.hashes={}
        for name in ('222-p1.p1','222-p2.sp2'):
            raw=(ROOT/'assets/arcade-rom'/name).read_bytes();self.hashes[name]=hashlib.sha256(raw).hexdigest()
            r=bytearray(raw);r[::2],r[1::2]=r[1::2],r[::2];self.parts.append(r)
    def read(self,address,n):
        # CPU bank selector 3 maps P2 file offset 0x300000 at 0x200000.
        part,offset=(self.parts[0],address) if address<0x100000 else (self.parts[1],0x300000+address-0x200000)
        return bytes(part[offset:offset+n])
    def long(self,address):return int.from_bytes(self.read(address,4),'big')
def recover():
    rom=Program();rows=[];proofs=[]
    # 31fba: C0=1 uses root[0], then the armed/default Slash mood at +0.
    root=rom.long(0x321ec);fighters=rom.long(root)
    assert rom.read(0x31fe2+1,1)==b'\0'
    selectors=[];thresholds=[];mood_bits=[]
    for name,identity in ROSTER:
        commands_by_mood=[];proof_by_mood=[]
        for mood in range(2):
            table=rom.long(rom.long(fighters+identity*4)+mood*8)
            # Captured idle opponent context is zero; 3209a chooses downed spacing row four.
            address=table+4*8;groups=rom.read(address,8);commands=[]
            for group in groups:
                command=rom.read(0x2a0000+group*4,4)
                assert command[0] in range(0xe0,0xe5) and command[1:]==b'\0\0\0'
                commands.append(command[0]-0xe0)
            commands_by_mood.append(commands)
            proof_by_mood.append(dict(address=hex(address),groups=list(groups),commands=commands))
        rows.append(commands_by_mood)
        selectors.append([rom.read(0x2ab6d0+identity*32+seed*16,1)[0] for seed in range(2)])
        thresholds.append([list(rom.read(0x2ab910+identity*8+seed*4,3)) for seed in range(2)])
        packed=[]
        for seed in range(2):
            source=rom.read(0x2ab9a0+identity*192+seed*96,96)
            assert set(source)<={0,1}
            packed.append([[sum(source[phase*24+n*8+j]<<j for j in range(8)) for n in range(3)] for phase in range(4)])
        mood_bits.append(packed)
        proofs.append(dict(fighter=name,identity=identity,moods=proof_by_mood))
    # Default MVS level 4 (zero-based 3), first-route rank zero yields D4=0.
    assert rom.read(0x2ac720+3*4,4)==bytes(4)
    ranks=list(rom.read(0x2ac840,48));assert set(ranks)=={0,1}
    weights=[list(rom.read(0x2acb40+i*8,8)) for i in range(2)]
    assert all(sum(row)==256 for row in weights)
    return dict(passed=True,profile='Normal MVS level 4, initial rank, armed Slash, original two personality seeds and clock/HP moods, ordinary opponent action context',limits=['Adaptive arcade rank, Rage/unarmed mood flags and opponent-action overrides remain unported.','The port keeps its own deterministic RNG.'],rom_sha256=rom.hashes,rows=proofs,ranks=ranks,weights=weights,selectors=selectors,thresholds=thresholds,mood_bits=mood_bits),rows

def generate(out):
    from samsho4_cpu import tables as cpu_tables
    out=Path(out);proof,rows=recover()
    def c(value):return json.dumps(value).replace('[','{').replace(']','}')
    (out/'samsho4_cpu_recovery.h').write_text('/* Generated from executed MVS recovery selectors; see cpu-recovery-reference.json. */\n'+
        'static const uint8_t ss4_cpu_recovery[][2][8] FLASH='+c(rows)+';\n'+
        'static const uint8_t ss4_cpu_mood_selector[][2] FLASH='+c(proof['selectors'])+';\n'+
        'static const uint8_t ss4_cpu_mood_threshold[][2][3] FLASH='+c(proof['thresholds'])+';\n'+
        'static const uint8_t ss4_cpu_mood_bits[][2][4][3] FLASH='+c(proof['mood_bits'])+';\n'+
        'static const uint8_t ss4_cpu_recovery_rank[6][8] FLASH='+c([proof['ranks'][i:i+8] for i in range(0,48,8)])+';\n'+
        'static const uint8_t ss4_cpu_recovery_weights[2][8] FLASH='+c(proof['weights'])+';\n'+cpu_tables(out))
    (out/'cpu-recovery-reference.json').write_text(json.dumps(proof,indent=2)+'\n')
    return proof
if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True)
    generate(p.parse_args().output)
