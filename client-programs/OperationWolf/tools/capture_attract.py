"""Execute the SMS title/attract loop and retain its artwork and counters.

These are presentation records, never combat states or gameplay inputs.
"""
import hashlib,json
from pathlib import Path
from source_game import SourceGame,ROOT,ROM

OUT=ROOT/'assets/presentation/reference/attract'

def run_until(game,address,limit=262*2500):
    cpu=game.cpu;cpu.set_breakpoint(address)
    for _ in range(limit):
        game.sms.run_scanline()
        if cpu.pc==address:break
    else:raise RuntimeError(('SMS presentation breakpoint',hex(address),hex(cpu.pc)))
    cpu.clear_breakpoint(address)

def capture():
    OUT.mkdir(parents=True,exist_ok=True);game=SourceGame(False);sms=game.sms
    run_until(game,0x3249)
    title_calls=0
    while True:
        run_until(game,0x01af);title_calls+=1
        if game.get(0xc040):break
        run_until(game,0x3249)
    assert title_calls==1280 and game.get(0xc040)==1
    run_until(game,0x2d7f)
    changes=[];previous=None;first=None
    for tick in range(1,1281):
        run_until(game,0x01d2)
        names=bytes(sms.vram[0x3800:0x3e00])
        if game.get(0xc040):
            assert tick==1025,(tick,game.get(0xc040),game.get(0xc060),game.get(0xc061),game.get(0xc063));break
        if names!=previous:
            panel=len(changes);image=sms.render()
            if panel<4:
                image.save(OUT/f'panel-{panel}.png')
                (OUT/f'panel-{panel}.vram').write_bytes(sms.vram)
                (OUT/f'panel-{panel}.cram').write_bytes(sms.cram)
            else:raise AssertionError('Unexpected fifth SMS panel')
            if first is None:first=names
            changes.append({'source_call':tick,'panel':panel if panel<4 else 0,
                            'state':game.get(0xc063),'name_table_sha256':hashlib.sha256(names).hexdigest()})
            previous=names
        run_until(game,0x2d7f)
    assert [c['source_call']for c in changes]==[1,257,513,769],changes
    durations=[b['source_call']-a['source_call']for a,b in zip(changes,changes[1:])]+[1025-changes[-1]['source_call']]
    assert durations==[256]*4
    game.cpu.set_breakpoint(0xff00);inputs=[]
    for trigger,start,grenade,exit_expected in ((16,0,0,True),(0,4,0,True),(0,0,8,False)):
        for address,value in ((0xc092,trigger),(0xc089,start|grenade),(0xc040,0),
                              (0xc060,0),(0xc061,0),(0xc074,0),(0xc075,0),(0xc063,1)):
            game.set(address,value)
        game.call(0x2d7f)
        assert bool(game.get(0xc040))==exit_expected
        inputs.append({'trigger':trigger,'start':start,'grenade':grenade,'returns_to_title':exit_expected})
    record={'reference':'SMS $3249 title idle; $2d7f..$2ef8 attract loop',
            'rom_sha256':hashlib.sha256(ROM.read_bytes()).hexdigest(),
            'title_idle_calls':title_calls,'attract_calls':1025,'watchdog_calls':1280,'panel_changes':changes,'panel_durations':durations,
            'input_cases':inputs,'audio':'$6000 stops title audio; no new sound cue in attract script',
            'scope':'Executed original presentation instructions; counters exclude blocked graphics loading; not gameplay'}
    (OUT/'source.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
    return record

if __name__=='__main__':capture()
