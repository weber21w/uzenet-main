"""Compare the actual AVR clear primitive with the original Z80 store order."""
import hashlib,json
from check import Emulator,OUT,skip_presentation
from source_game import SourceGame
from check_campaign_avr import put

def main():
    cases=[]
    for count,slot in ((1,0),(4,56),(64,0),(128,0),(255,10),(0,0),(0,52)):
        source=SourceGame(False);source.cpu.set_breakpoint(0xff00);seed=bytes((i*17+13)&255 for i in range(0x580))
        for off,value in enumerate(seed):source.set(0xc000+off,value)
        source.cpu.b=count;source.cpu.c=slot;source.call(0x0f0b)
        expected=bytes(source.sms.ram[:0x580])
        e=Emulator(OUT/'assembly-clear'/f'{count}-{slot}');a=e.api
        try:
            a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
            e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0])
            a.frames(120);e.write('wolf_test_inputs',[120,72,16,0,160,72,0,0])
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfNativeAsm"]//2}');a.wait()
            put(e,0,seed);e.write('secondary_sprites',0)
            e.write('cpu',[0,0,count,slot,0,0,0,0,0,0,192,0,192])
            a.command('WRITE_REG R24 10');a.command('STEP_OUT');a.wait()
            actual=a.memory('SRAM',e.sym['wolf_game'],0x580)
            diff=[(hex(0xc000+i),x,y) for i,(x,y) in enumerate(zip(expected,actual)) if x!=y]
            assert not diff,('Clear store order',count,slot,diff[:20])
            cpu=a.memory('SRAM',e.sym['cpu'],13)
            assert cpu[0]==0 and cpu[2]==0 and cpu[3]==slot
            assert int.from_bytes(cpu[4:6][::-1],'little')==0xc280
            assert int.from_bytes(cpu[6:8][::-1],'little')==0xc280+2*slot+2*(count or 256)
            cases.append({'count_byte':count,'slot':slot,'ram_bytes_compared':0x580})
        finally:e.close()
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),'scope':'Actual assembly primitive vs executed ROM; includes overlapping Y/X ranges and zero meaning 256','cases':cases}
    (OUT/'assembly-clear-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
