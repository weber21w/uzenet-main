"""Execute the linked mixer in every sync mode: pulse edges and sound samples."""
from pathlib import Path
import os, random, re, subprocess, tempfile
root = Path(__file__).resolve().parents[1]
listing = subprocess.check_output(['avr-objdump','-dz',str(root/'default'/os.environ.get('AX_TEST_ELF','Amoebax.elf'))],text=True)
start = int(re.search(r'^([0-9a-f]+) <update_sound>:',listing,re.M)[1],16)
program = {}
for address,raw,op,args in re.findall(r'^[ \t]*([0-9a-f]+):[ \t]*((?:[0-9a-f]{2}[ \t]+)+)[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M):
    program[int(address,16)] = (len(raw.split()),op,args)

# The dispatcher advances two words per scheduler entry. Test the linked
# table, where --relax previously shrank JMPs and caused recursive entry.
table=int(re.search(r'^([0-9a-f]+) <adpcm4_phase_table>:',listing,re.M)[1],16)
for slot,phase in enumerate((7,0,1,2,3,4,5,6)):
    address=table+slot*4
    assert program[address][:2]==(2,'nop')
    size,op,args=program[address+2]
    assert size==2 and op=='rjmp'
    target=int(re.search(r'; 0x([0-9a-f]+)',args)[1],16)
    expected=int(re.search(r'^([0-9a-f]+) <adpcm4_phase%d>:'%phase,listing,re.M)[1],16)
    assert target==expected

BRANCHES = dict(brne=('z',0), breq=('z',1), brcc=('c',0), brsh=('c',0), brcs=('c',1), brlo=('c',1),
                brtc=('t',0), brts=('t',1), brpl=('n',0), brmi=('n',1))
def symbol(name):
    found = re.search(r'^([0-9a-f]+) \S+ '+name+'$',names,re.M)
    return int(found[1],16) & 0xffff

layout = ''.join(path.read_text() for path in (root/'scanlineMixer').glob('*.h'))

def voice_state(name):
    return symbol('mb_mix')+int(re.search(r'#define\s+MBMIX_'+name+r'_ACTIVE\s+(\w+)',layout)[1],0)

names = subprocess.check_output(['avr-nm',str(root/'default'/os.environ.get('AX_TEST_ELF','Amoebax.elf'))],text=True)
flash = bytearray(b'\xff'*65536)
with tempfile.TemporaryDirectory() as folder:
    image = Path(folder)/'flash.bin'
    subprocess.run(['avr-objcopy','-O','binary','-j','.text','-j','.data',
                    str(root/'default'/os.environ.get('AX_TEST_ELF','Amoebax.elf')),str(image)],check=True)
    data = image.read_bytes(); flash[:len(data)] = data

def run(mode,slot,active,seed):
    """Return SYNC edges, total cycles and OCR2A writes of one update_sound."""
    rng = random.Random(seed)
    r = [rng.randrange(256) for _ in range(32)]; r[30] = mode; saved = r[:]
    ram = {}; io = {0x2b:slot, 0x1e:rng.randrange(256), 0x2a:rng.randrange(256), 0x2e:rng.randrange(256)}
    # Exercise stopped, playing and mixed voices; everything else is random.
    for name in ('MUSIC','SFX'): ram[voice_state(name)] = active
    f = dict(z=0,c=0,t=0,n=0)
    stack=[]; calls=[]; cycles=0; edges=[]; writes=[]; pc=start
    def load(a):
        return r[a] if a<32 else io.get(a-32,0) if a<256 else ram.setdefault(a,rng.randrange(256))
    def store(a,v):
        if a<32: r[a]=v
        elif a<256:
            io[a-32]=v
            if a==0xb3: writes.append((cycles,v))
        else: ram[a]=v
    for _ in range(1000):
        here=pc; size,op,args=program[pc]; pc+=size; cost=1
        o=[x.strip() for x in args.split(';')[0].split(',')]
        reg=lambda x:int(x[1:])
        def target(): return int(re.search(r'; 0x([0-9a-f]+)',args)[1],16)
        def pointer(text):
            pair={'X':26,'Y':28,'Z':30}[text.strip('-+0123456789xabcdef')[0]]
            address=r[pair]|r[pair+1]<<8
            step=1 if text.endswith('+') else 0
            offset=int(text.split('+')[1],0) if '+' in text and not step else 0
            if step:
                r[pair]=(address+1)&255; r[pair+1]=((address+1)>>8)&255
            return address+offset
        if op=='push': stack.append(r[reg(o[0])]); cost=2
        elif op=='pop': r[reg(o[0])]=stack.pop(); cost=2
        elif op=='ldi': r[reg(o[0])]=int(o[1],0)
        elif op=='mov': r[reg(o[0])]=r[reg(o[1])]
        elif op=='movw':
            a,b=reg(o[0]),reg(o[1]); r[a],r[a+1]=r[b],r[b+1]
        elif op in ('eor','and','or','andi','ori'):
            a=reg(o[0]); b=int(o[1],0) if op in ('andi','ori') else r[reg(o[1])]
            r[a]={'e':r[a]^b,'a':r[a]&b,'o':r[a]|b}[op[0]]; f['z']=int(r[a]==0); f['n']=r[a]>>7
        elif op in ('add','adc','sub','sbc','subi','sbci','cp','cpc','cpi'):
            a=reg(o[0]); b=int(o[1],0) if op in ('subi','sbci','cpi') else r[reg(o[1])]
            carry=f['c'] if op in ('adc','sbc','sbci','cpc') else 0
            v=r[a]+b+carry if op[0]=='a' else r[a]-b-carry
            zero=int(v&255==0); f['z']=zero&f['z'] if op in ('sbc','sbci','cpc') else zero
            f['c']=int(v<0 or v>255); f['n']=(v>>7)&1
            if not op.startswith('cp'): r[a]=v&255
        elif op in ('adiw','sbiw'):
            a=reg(o[0]); v=(r[a]|r[a+1]<<8)+(1 if op=='adiw' else -1)*int(o[1],0)
            f['c']=int(v<0 or v>65535); v&=65535; f['z']=int(v==0); r[a],r[a+1]=v&255,v>>8; cost=2
        elif op in ('inc','dec','neg','com','lsr','ror','swap','asr'):
            a=reg(o[0]); v=r[a]
            if op=='inc': v=(v+1)&255
            elif op=='dec': v=(v-1)&255
            elif op=='neg': v=-v&255; f['c']=int(v!=0)
            elif op=='com': v^=255; f['c']=1
            elif op=='swap': v=(v<<4|v>>4)&255
            else:
                top={'lsr':0,'ror':f['c']<<7,'asr':v&128}[op]; f['c']=v&1; v=v>>1|top
            r[a]=v
            if op!='swap': f['z']=int(v==0); f['n']=v>>7
        elif op in ('mul','fmul','mulsu','fmulsu','muls'):
            a,b=r[reg(o[0])],r[reg(o[1])]
            if op in ('mulsu','fmulsu','muls') and a>127: a-=256
            if op=='muls' and b>127: b-=256
            v=a*b*(2 if op[0]=='f' else 1); r[0],r[1]=v&255,(v>>8)&255; cost=2
        elif op=='bst': f['t']=r[reg(o[0])]>>int(o[1])&1
        elif op=='bld': r[reg(o[0])]=r[reg(o[0])]&~(1<<int(o[1]))|f['t']<<int(o[1])
        elif op in ('clt','set'): f['t']=int(op=='set')
        elif op in ('clc','sec'): f['c']=int(op=='sec')
        elif op=='in': r[reg(o[0])]=io.get(int(o[1],0),0)
        elif op=='out': io[int(o[0],0)]=r[reg(o[1])]
        elif op=='lds': r[reg(o[0])]=load(int(o[1],0)); cost=2
        elif op=='sts': store(int(o[0],0),r[reg(o[1])]); cost=2
        elif op in ('ld','ldd'): r[reg(o[0])]=load(pointer(o[1])); cost=2
        elif op in ('st','std'): store(pointer(o[0]),r[reg(o[1])]); cost=2
        elif op=='lpm': r[reg(o[0])]=flash[pointer(o[1])]; cost=3
        elif op in ('sbi','cbi'):
            cost=2
            if op=='sbi' and int(o[0],0)==5: edges.append(cycles+2)
        elif op in ('sbrc','sbrs','cpse','sbic','sbis'):
            if op=='cpse': skip=r[reg(o[0])]==r[reg(o[1])]
            else:
                bit=(r[reg(o[0])] if op[2]=='r' else io.get(int(o[0],0),0))>>int(o[1])&1
                skip=bit==int(op[3]=='s')
            if skip: skipped=program[pc][0]; pc+=skipped; cost+=skipped//2
        elif op in BRANCHES:
            flag,want=BRANCHES[op]
            if f[flag]==want: pc=target(); cost=2
        elif op=='rjmp': pc=target() if ';' in args else pc+int(args.strip()[1:]); cost=2
        elif op=='jmp': pc=int(o[0],0); cost=3
        elif op=='ijmp': pc=2*(r[30]|r[31]<<8); cost=2
        elif op in ('call','rcall'):
            calls.append(pc); pc=int(o[0],0) if op=='call' else target(); cost=4 if op=='call' else 3
        elif op=='ret':
            cycles+=4
            if calls: pc=calls.pop(); continue
            assert not stack
            assert all(r[i]==saved[i] for i in range(2,30)),'Register corruption'
            return edges,cycles,writes
        elif op!='nop': raise AssertionError('Unexpected mixer instruction: %s at %#x'%(op,here))
        cycles+=cost
    raise AssertionError('Mixer path did not return')

# Every one of the 262 calls per field must write the DAC; nothing may hold
# the last level through vertical sync.
totals={1:set(),2:set(),4:set()}
for mode in totals:
    for slot in range(8):
        for active in (0,1,2):
            for seed in range(12):
                edges,cycles,writes=run(mode,slot,active,seed)
                where=(mode,slot,active,seed)
                assert len(writes)==1,('Missing sound sample',where)
                # Six caller cycles between CBI completion and mixer entry give
                # the shared kernel's 68-cycle equalizing pulse. The later SBI
                # in the sample phase finds SYNC high already.
                if mode==1: assert 6+edges[0]==68,(where,edges)
                elif mode==2: assert edges==[129],(where,edges)
                else: assert edges==[],(where,edges)  # COMPB owns this edge.
                totals[mode].add(cycles)
assert len(totals[2])==1 and max(totals[1]|totals[4])<700,totals
print('ADPCM linked dispatch: eight fixed-width entries; one sample in every sync mode;',
      '68-cycle equalizing pulse; HSYNC body',totals[2])
