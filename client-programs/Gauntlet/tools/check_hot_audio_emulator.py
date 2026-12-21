"""Actual mixer/SPI/state equivalence and IRQ-free audio call timings."""
import hashlib,json
from emulator_calls import Calls,ROOT,OUT

out=ROOT/'build/hot-asm'
CASES=[('waiting',0,2,2,0,0),('decode',0,2,0,0,0),('loop',0,11667,0,0,0),
       ('paused',0,2,0,1,0),('speech-wait',0,2,2,0,2),
       ('letter',0,2,2,0,0),('title',1,0,0,0,0),('menu',2,0,0,0,0),
       ('bank-carry',0,65535,0,0,0)]
FIELDS=[('music',2),('music_wait',1),('music_state',16),('effect_wait',1),('effect_mask',1),
        ('effect_state',8),('game_music_frames',2),('game_sfx',1),('SpeechEnabled',1),
        ('ApuPulse1Amp',1),('ApuPulse1DutyLimit',1),('ApuPulse1StepLo',1),('ApuPulse1StepHi',1),
        ('ApuPulse2Amp',1),('ApuPulse2DutyLimit',1),('ApuPulse2StepLo',1),('ApuPulse2StepHi',1),
        ('ApuTriAmp',1),('ApuTriStepLo',1),('ApuTriStepHi',1),('ApuNoiseAmp',1),('ApuNoiseMode',1),('ApuNoiseReload8',1)]

def capture(firmware,label):
    with Calls(firmware,out/('audio-'+label)) as c:
        c.mount();c.api.command('WRITE_MEM IO 95 0');rows=[]
        music=(OUT/'MUS04.DAT').read_bytes();front=(OUT/'FRNTALL.DAT').read_bytes()
        for name,mode,cursor,wait,paused,speech in CASES:
            c.write('SPIRAM',108225,music+bytes(32))
            if mode:
                c.write('SPIRAM',32768,front)
                c.write('SPIRAM',123000,front[113008-32768:113008-32768+7176])
            if name=='bank-carry':c.write('SPIRAM',42688,bytes([2,255,255])+bytes(range(16)))
            for field,value,size in [('music',cursor,2),('music_wait',wait,1),('gauntlet_frontend',mode,1),
                                     ('SpeechEnabled',speech,1),('effect',0,2),('effect_wait',0,1),
                                     ('effect_mask',8,1),('game_music_frames',65535,2),('game_sfx',0,1)]:c.put(field,value,size)
            c.write('SRAM',c.sym['music_state'],bytes([3,2,0x55,0x21])*4)
            c.write('SRAM',c.sym['effect_state'],bytes([7,1,11,0])*2)
            for field,_ in FIELDS:
                if field.startswith('Apu'):c.put(field,0x55)
            if name=='letter':c.call('GameSound',[(24,0x25,1)])
            _,cycles=c.call('GameAudioTick',[(24,paused,1)])
            state={field:c.api.memory('SRAM',c.sym[field],size).hex() for field,size in FIELDS}
            pointer=int.from_bytes(c.api.memory('SRAM',c.sym['effect'],2),'little')
            state['effect']=pointer-c.sym['nes_sound_25'] if name=='letter' and pointer else pointer
            assert c.api.command('READ_REGS')['sreg']&128==0
            rows.append(dict(case=name,cycles=cycles,state=state))
        return rows,c.minimum_guard

if __name__=='__main__':
    old,bguard=capture(out/'before','before');new,aguard=capture(OUT,'after')
    assert [x['state'] for x in old]==[x['state'] for x in new]
    result=dict(passed=True,cases=len(new),real_spi_and_channel_state=True,interrupt_enable_preserved=True,
                before=old,after=new,stack_guards=dict(before=bguard,after=aguard),
                binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
    (out/'audio-emulator.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(dict(passed=True,cycle_savings={a['case']:a['cycles']-b['cycles'] for a,b in zip(old,new)},stack_guards=result['stack_guards']),indent=2))
