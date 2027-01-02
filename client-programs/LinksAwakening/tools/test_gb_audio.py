"""Execute the linked AVR mixer against independent LFSR/phase arithmetic."""
import json
import os
import random
import unittest
from test_scanout import AVR,symbols,ROOT
from gen_gb_noise import sequence
PROFILE=os.environ.get('LADX_MIXER_PROFILE','foundation')

class MixerTests(unittest.TestCase):
    def test_samples_and_timing(self):
        sym=symbols(PROFILE); rnd=random.Random(371)
        cpu=AVR(PROFILE)
        data=(ROOT/f'default/{PROFILE}/{PROFILE}.bin').read_bytes()
        cpu.flash[:len(data)]=data
        def write(name,value,size=1,offset=0):
            addr=sym[name]+offset;cpu.mem[addr:addr+size]=value.to_bytes(size,'little')
        cycles=set();tested=0
        for width in (7,15):
            period=(1<<width)-1;bits=sequence(width)
            packed=cpu.flash[sym[f'GbNoise{width}']:sym[f'GbNoise{width}']+(period+7)//8]
            if width==15:
                prefix=packed[:2304]
                packed=prefix+bytes(prefix[i-1920]^prefix[i-1792]^255 for i in range(2304,4096))
            self.assertEqual([(packed[i//8]>>(i%8))&1 for i in range(period)],bits)
            for case in range(512):
                expected=68
                for channel in range(2):
                    phase=rnd.randrange(65536);step=rnd.randrange(65536)
                    duty=rnd.choice((32,64,128,192));amp=rnd.randrange(16)*2
                    for offset,value,size in ((0,phase,2),(2,step,2),(4,duty,1),(5,amp,1)):
                        write('GbPulses',value,size,channel*6+offset)
                    expected+=amp if ((phase+step)&65535)>>8<duty else 0
                wave=bytes(rnd.randrange(16)*2 for _ in range(64))
                cpu.mem[sym['GbWaveSamples']:sym['GbWaveSamples']+64]=wave
                wave_offset=rnd.choice((0,32));write('GbWaveOffset',wave_offset)
                phase=rnd.randrange(65536);step=rnd.randrange(65536)
                write('GbWavePhase',phase,2);write('GbWaveStep',step,2)
                expected+=wave[wave_offset+(((phase+step)&65535)>>11)]
                # Exercise exact period crossing and fastest GB noise rate.
                phase=rnd.randrange(period*256);step=rnd.randrange(9000)
                write('GbNoisePhase',phase,3);write('GbNoiseStep',step,3)
                write('GbNoisePeriod',period,2);write('GbNoiseBase',sym[f'GbNoise{width}'],2)
                amp=rnd.randrange(16)*2;write('GbNoiseAmp',amp);write('GbCenter',68)
                after=(phase+step)%(period*256)
                expected+=amp*bits[after>>8]
                saved=[rnd.randrange(256) for _ in range(6)];cpu.r[18:24]=saved
                cpu.r[30]=2;cpu.cycles=0;cpu.sync_rises=[]
                cpu.run(sym['update_sound'],-1)
                self.assertEqual(cpu.mem[sym['GbLastSample']],expected)
                self.assertEqual(int.from_bytes(cpu.mem[sym['GbNoisePhase']:sym['GbNoisePhase']+3],'little'),after)
                self.assertEqual(cpu.r[18:24],saved);self.assertEqual(cpu.stack,[])
                cycles.add(cpu.cycles+4);self.assertEqual(cpu.sync_rises,[127]);tested+=1
        self.assertEqual(cycles,{253 if PROFILE=='combat' else 213})
        hsync=253 if PROFILE=='combat' else 213
        # Vertical-sync lines synthesize a sample too, around their own edge.
        for mode,total,edges in ((1,hsync+55,[60]),(4,hsync-1,[])):
            cpu.r[30]=mode;cpu.cycles=0;cpu.sync_rises=[]
            cpu.run(sym['update_sound'],-1)
            self.assertEqual(cpu.cycles+4,total);self.assertEqual(cpu.sync_rises,edges)
        # Execute every noise phase, including both sides of the compressed
        # prefix boundary and the last byte's unused padding bit.
        cpu.mem[sym['GbPulses']:sym['GbPulses']+12]=bytes(12)
        cpu.mem[sym['GbWaveSamples']:sym['GbWaveSamples']+64]=bytes(64)
        write('GbCenter',128);write('GbNoiseAmp',30);write('GbNoiseStep',0,3)
        exhaustive=0
        for width in (7,15):
            bits=sequence(width);write('GbNoisePeriod',len(bits),2);write('GbNoiseBase',sym[f'GbNoise{width}'],2)
            for phase,bit in enumerate(bits):
                write('GbNoisePhase',phase*256,3);cpu.r[30]=2;cpu.cycles=0;cpu.sync_rises=[]
                cpu.run(sym['update_sound'],-1)
                self.assertEqual(cpu.mem[sym['GbLastSample']],128+30*bit,(width,phase))
                self.assertEqual(cpu.cycles+4,253 if PROFILE=='combat' else 213)
                self.assertEqual(cpu.sync_rises,[127]);exhaustive+=1
        (ROOT/f'default/{PROFILE}/audio-validation.json').write_text(json.dumps(dict(
            randomized_samples=tested,exhaustive_noise_phases=exhaustive,hsync_cycles=253 if PROFILE=='combat' else 213,hsync_edge=127,eq_cycles=hsync+55,eq_edge=60,
            noise_table_bytes=2328),indent=2)+'\n')

if __name__=='__main__':unittest.main(verbosity=2)
