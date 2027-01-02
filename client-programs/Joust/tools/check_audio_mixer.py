"""Execute the complete AVR mixer, including sync/UART/SPI/voice boundaries."""
import argparse, json, random, re, subprocess
from pathlib import Path
from joust_audio_codegen import generate,ROOT
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/audio-mixer-check');args=p.parse_args()
b=args.build_dir.resolve();generate(b,ROOT/'kernel')
subprocess.run(['avr-gcc','-mmcu=atmega644','-x','assembler-with-cpp','-DF_CPU=28636360UL','-DVIDEO_MODE=13','-DMAX_SPRITES=0','-DSOUND_MIXER=2','-DNO_CHANNELS=1','-DSCROLLING=0','-DUART=2','-DUART_RX_BUFFER_SIZE=32','-DUART_TX_BUFFER_SIZE=4','-I'+str(b),'-I'+str(ROOT/'kernel'),'-nostdlib','-Wl,-e,update_sound',*[f'-Wl,--defsym={name}=0x{addr:x}' for name,addr in dict(joust_audio_voices=0x800100,joust_audio_enabled=0x800110,uart_rx_buf=0x800120,uart_rx_head=0x800140,uart_tx_buf=0x800141,uart_tx_head=0x800149,uart_tx_tail=0x80014a).items()],str(ROOT/'tools/joust_audio_mixer.S'),'-o',str(b/'mixer.elf')],check=True)
subprocess.run(['avr-objcopy','-O','binary',str(b/'mixer.elf'),str(b/'mixer.bin')],check=True)
listing=subprocess.check_output(['avr-objdump','-dz',str(b/'mixer.elf')],text=True)
symbols={a[2]:int(a[0],16) for l in subprocess.check_output(['avr-nm',str(b/'mixer.elf')],text=True).splitlines() if len(a:=l.split())==3}
flash=(b/'mixer.bin').read_bytes(); instructions={}
for address,raw,op,tail in re.findall(r'^[ \t]*([0-9a-f]+):[ \t]+((?:[0-9a-f]{2} )+)[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M):
    operand,_,comment=tail.partition(';')
    instructions[int(address,16)]=(len(raw.split()),op,[x.strip() for x in operand.split(',')],comment)

def execute(phase,enabled,mode0,mode1,remaining,parity,uart,seed=0):
    rng=random.Random(seed); r=[rng.randrange(256) for _ in range(32)];r[30]=phase
    saved=r[:];m={i:rng.randrange(256) for i in range(0x100,0x150)}
    # ABI-independent register memory, initialized buffer descriptors.
    for channel,mode in enumerate((mode0,mode1)):
        base=0x100+channel*8;pos=0xfffe+channel*0x1000
        m.update({base:pos&255,base+1:(pos>>8)&255,base+2:pos>>16,base+3:remaining&255,base+4:remaining>>8,base+5:mode,base+6:rng.randrange(16)<<4,base+7:rng.randrange(256)})
    if enabled==2:
        for channel in range(2):
            base=0x100+channel*8
            m.update({base:rng.randrange(256),base+1:rng.randrange(256),base+2:rng.randrange(1,256),base+6:rng.randrange(46),base+7:rng.randrange(2)})
    m.update({0x110:enabled,0x140:3,0x149:1,0x14a:0})
    io={i:0 for i in range(0xe0)};io.update({0x1e:0x72,0x2a:0xd3,0x2b:parity,0xa0:0x80 if uart=='rx' else 0x20,0xa6:0x56})
    # IO addresses above 0x3f are accessed using LDS's memory offset.
    io[0xa0]=0x80 if uart=='rx' else 0x20
    if uart=='idle':m[0x149]=0
    before=dict(m); before_io=dict(io);stack=[];pc=symbols['update_sound'];cycles=0;c=z=n=t=0
    edges=[];writes=[];transaction=[];last_spi=-1000;spi_result=255
    def reg(x):return int(x[1:])
    def number(x):return int(x.split()[0],0)
    def read_mem(a):return r[a] if a<32 else io.get(a-32,0) if a<256 else m.get(a,0)
    def write_mem(a,v):
        if a<32:r[a]=v
        elif a<256:io[a-32]=v
        else:m[a]=v
    for count in range(1000):
        size,op,a,comment=instructions[pc];nextpc=pc+size;cost=1
        def target():return int(re.search(r'0x([0-9a-f]+)',comment)[1],16)
        if op=='ret':cycles+=4;break
        if op in ('push','pop'):
            if op=='push':stack.append(r[reg(a[0])])
            else:r[reg(a[0])]=stack.pop()
            cost=2
        elif op=='ldi':r[reg(a[0])]=number(a[1])
        elif op=='mov':r[reg(a[0])]=r[reg(a[1])]
        elif op in ('eor','or','and','andi','add','adc','subi','sbci','cpi','cp'):
            d=reg(a[0]);v=number(a[1]) if op in ('andi','subi','sbci','cpi') else r[reg(a[1])]
            out=r[d]
            if op=='eor':out^=v
            elif op=='or':out|=v
            elif op in ('and','andi'):out&=v
            elif op in ('add','adc'):
                out+=v+(c if op=='adc' else 0);c=int(out>255)
            else:
                out-=v+(c if op=='sbci' else 0);c=int(out<0)
            if op not in ('cpi','cp'):r[d]=out&255
            z=int((out&255)==0);n=(out>>7)&1
        elif op in ('inc','dec','neg','lsr','ror'):
            d=reg(a[0]);v=r[d]
            if op=='inc':v=(v+1)&255
            elif op=='dec':v=(v-1)&255
            elif op=='neg':v=(-v)&255;c=int(v!=0)
            else:v=(v>>1)|((c<<7) if op=='ror' else 0);c=r[d]&1
            r[d]=v;z=int(v==0);n=v>>7
        elif op=='bst':t=(r[reg(a[0])]>>number(a[1]))&1
        elif op=='swap':d=reg(a[0]);r[d]=((r[d]<<4)|(r[d]>>4))&255
        elif op=='in':
            port=number(a[1])
            if port==46:assert cycles-last_spi>=19,'SPI read before transfer completed'
            r[reg(a[0])]=spi_result if port==46 else io.get(port,0)
        elif op=='out':
            port=number(a[0]);v=r[reg(a[1])];io[port]=v
            if port==46:
                assert cycles-last_spi>=19,('SPI byte overwritten',cycles,last_spi)
                writes.append((cycles,v));last_spi=cycles;transaction.append(v)
                if len(transaction)==5:
                    address=(transaction[1]<<16)|(transaction[2]<<8)|transaction[3]
                    spi_result=(address*37+11)&255
        elif op in ('sbi','cbi'):
            port,bit=map(number,a);mask=1<<bit
            io[port]=(io.get(port,0)|mask) if op=='sbi' else (io.get(port,0)&~mask)
            if op=='sbi' and port==5:edges.append(cycles+2)
            cost=2
        elif op in ('lds','sts'):
            if op=='lds':r[reg(a[0])]=read_mem(number(a[1]))
            else:write_mem(number(a[0]),r[reg(a[1])])
            cost=2
        elif op in ('ldd','std','ld','st'):
            pointer=a[1] if op in ('ldd','ld') else a[0]
            pair={'X':26,'Y':28,'Z':30}[pointer[0]];address=r[pair]|r[pair+1]<<8
            if '+' in pointer and pointer[-1]!='+':address+=int(pointer.split('+')[1])
            if op in ('ldd','ld'):r[reg(a[0])]=read_mem(address)
            else:write_mem(address,r[reg(a[1])])
            if pointer.endswith('+'):address+=1;r[pair]=address&255;r[pair+1]=address>>8
            cost=2
        elif op=='lpm':
            address=r[30]|r[31]<<8;r[reg(a[0])]=flash[address];cost=3
        elif op in ('sbrs','sbrc'):
            bit=(r[reg(a[0])]>>number(a[1]))&1
            if bit==int(op=='sbrs'):skip=instructions[nextpc][0];nextpc+=skip;cost+=skip//2
        elif op in ('breq','brne','brcs','brlo','brcc','brtc','brts'):
            branch={'breq':z,'brne':not z,'brcs':c,'brlo':c,'brcc':not c,'brtc':not t,'brts':t}[op]
            if branch:nextpc=target();cost=2
        elif op=='rjmp':nextpc=target();cost=2
        elif op!='nop':raise AssertionError((pc,op,a))
        pc=nextpc;cycles+=cost
    else:raise AssertionError('Mixer failed to return')
    assert not stack
    assert all(r[i]==saved[i] for i in (16,17,18,20,28,29)),('Register corruption',r,saved)
    return cycles,edges,writes,before,m,before_io,io

if __name__=='__main__':
    import importlib.util
    spec=importlib.util.spec_from_file_location('codec',ROOT/'audio/megabomber-reference/adpcm_codec.py')
    codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
    for state in range(16):
      for code in range(16):
        ns,d=codec.adpcm4_fast16_transition(state,code)
        index=state*8+(code&7);base=symbols['joust_audio_delta']
        assert flash[base+index]*(-1 if code&8 else 1)==d
        assert flash[base+128+index]==ns<<4
    timings={};breakdown={};cases=0
    for phase in (1,2,4):
      for enabled in (0,1,2):
       for m0 in (0,1,2,4):
        for m1 in (0,1,2,4):
         for remaining in (0,1,2,255,256,65535):
          for parity in (0,8):
           for uart in ('rx','tx','idle'):
            result=execute(phase,enabled,m0,m1,remaining,parity,uart,cases)
            cycles,edges,writes=result[:3]
            timings.setdefault((phase,enabled),set()).add(cycles)
            if phase==2 and enabled and not parity and m0==0 and uart=='idle':breakdown[(m1,remaining)]=cycles
            assert (edges[0]==62 if phase==1 else edges==([129] if phase==2 else [])),(phase,enabled,m0,m1,remaining,parity,uart,cycles,edges)
            if enabled!=1:assert not writes
            if enabled==1:
                _,_,_,before,after,old_io,new_io=result
                accumulators=[]
                for channel,mode in enumerate((m0,m1)):
                    base=0x100+8*channel
                    code=old_io[(0x1e,0x2a)[channel]]&15
                    index=(before[base+6]>>1)|(code&7)
                    delta=flash[symbols['joust_audio_delta']+index]*(-1 if code&8 else 1)
                    predictor=flash[symbols['joust_audio_delta']+128+index]
                    accumulator=(before[base+7]+delta)&255 if mode==1 else 128
                    assert after[base+7]==accumulator
                    assert after[base+6]==(predictor if mode==1 else 0)
                    accumulators.append(accumulator)
                assert new_io[0x93]==sum(accumulators)//2,'Incorrect two-voice mix'
                selected=1 if parity==0 else 0;base=0x100+8*selected
                pos=int.from_bytes(bytes(before[base+i] for i in range(3)),'little')
                consumed=before[base+5] in (1,2) and remaining>0
                actual_pos=int.from_bytes(bytes(after[base+i] for i in range(3)),'little')
                assert actual_pos==pos+int(consumed),'Cursor carry/stop mismatch'
                assert after[base+5]==(1 if consumed else 0),'Arming/terminal/stop mismatch'
                packed=new_io[(0x1e,0x2a)[selected]]
                assert packed==((pos*37+11)&255 if consumed else 0),('Wrong refill byte',m0,m1,remaining,parity,uart,pos,packed,writes)
            if enabled==2:
                _,_,_,before,after,old_io,new_io=result
                mixed=[]
                for channel in range(2):
                    base=0x100+8*channel
                    total=before[base]+before[base+1];phase_value=total&255
                    noise=before[base+2]
                    if total>255:noise=(noise>>1)^(0xb8 if noise&1 else 0)
                    assert after[base]==phase_value and after[base+2]==noise,('Synth phase/noise',base,before,after)
                    source=noise if before[base+7]&1 else phase_value
                    amp=before[base+6]
                    mixed.append(128-amp if source&128 else 128+amp)
                    for offset in (1,3,4,5,6,7):assert before[base+offset]==after[base+offset]
                assert new_io[0x93]==sum(mixed)//2,('Synth mix',mixed,new_io[0x93])
            cases+=1
    print('cases',cases,'timings',timings)
    print('refill paths',breakdown)
    assert timings[(2,0)]==timings[(2,1)]==timings[(2,2)]=={242}
    assert all(timings[(1,e)]=={243} and timings[(4,e)]=={241} for e in range(3))
    (ROOT/'generated/dual-adpcm4-mixer.json').write_text(json.dumps(dict(cases=cases,voices=2,synth_fallback=True,synth_phase_noise_output_checked=True,lut_bytes=256,signed_symmetry_checked=True,sample_rate_per_voice=15720,samples_per_field=262,normal_cycles=242,equalization_rise_cycles=62,hsync_rise_cycles=129,uart_paths=['rx','tx','idle'],spi_minimum_byte_cycles=19,predictor_and_output_checked=True,cursor_carry_and_terminal_checked=True,full_kernel_tested=False,hardware_tested=False),indent=2)+'\n')
