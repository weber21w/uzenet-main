"""Real helper integration and isolated cycles versus the preceding firmware."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT
from export_special_art import DESTINATION,data
OUT=ROOT/'build/player-shots-asm'
DX=(0,1,1,1,0,-1,-1,-1);DY=(1,1,0,-1,-1,-1,0,1)

def run(firmware,label,tas):
    rows=[]
    with Calls(firmware,OUT/label,resident_bootloader=not tas) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        c.put('s240_enabled',0);c.put('s240_busy',1)
        c.write('SPIRAM',0,bytes(131072));c.write('SPIRAM',DESTINATION,data())
        for case in ('idle','expires','flight','boundary','wall','bounce-wall','stun','enemy','piercing','bounce-object','work-gate'):
            for hero in range(4):
                direction=(hero*2+(case in ('stun','enemy','piercing','bounce-object')))&7
                flags=4 if case.startswith('bounce') else 16 if case=='piercing' else 0
                kind=1 if case=='stun' else 18 if case in ('enemy','piercing','work-gate') else 2 if case=='bounce-object' else 0
                blocked=case in ('wall','bounce-wall','stun','bounce-object')
                ram=bytearray(2048);ram[0x100:0x120]=bytes([128])*32;ram[0x380:0x400]=bytes([128])*128
                ram[0x65]=127
                actors=bytearray(1024);kinds=bytearray(256)
                if kind:
                    ram[0x106]=20;ram[0x414]=kind;ram[0x494]=48;ram[0x514]=48;ram[0x594]=20
                    kinds[20]=kind
                    struct.pack_into('<6BH',actors,20*8,12,12,18 if kind==18 else 0,0,20,1,0)
                interaction=bytearray(3840);terrain=bytearray(3840);occupancy=bytearray(3840)
                for y in (12,13):
                    for x in (12,13):
                        cell=y*64+x;terrain[cell]=int(blocked)
                        if kind:occupancy[cell]=21
                        if blocked and kind:interaction[cell]=21
                c.write('SPIRAM',11840,interaction);c.write('SPIRAM',15808,kinds)
                c.write('SPIRAM',88384,terrain);c.write('SPIRAM',92224,occupancy)
                c.write('SPIRAM',96064,actors);c.write('SPIRAM',97088,ram);c.call('NesCache',[(24,1,1)])
                context=bytearray(37);context[28]=(hero+1)&3;context[29]=2;context[33]=flags;c.write('SRAM',c.sym['other'],context)
                for name,value,size in (('player_count',2,1),('player_class',hero,1),('player_upgrades',0,1),('player_effects',flags,4),('interaction_work',int(case=='work-gate'),1),('exit_next',0,1),('monster_active',1,1),('shot_hits',0,2),('player_kills',0,2),('player_health',1000,2)):
                    c.put(name,value,size)
                life=0 if case=='idle' else 1 if case=='expires' else 20
                x,y=100-2*DX[direction],100-2*DY[direction]
                if case=='boundary':x,y,direction=0,0,5
                shot=struct.pack('<HHBB',x,y,direction,life);c.write('SRAM',c.sym['shots'],shot*2)
                result,cycles=c.call('ShotsTick')
                state={name:c.api.memory('SRAM',c.sym[name]&4095,size).hex() for name,size in (('shots',12),('other',37),('interaction_work',1),('exit_next',1),('shot_hits',2),('player_kills',2),('monster_active',1))}
                c.call('NesCache',[(24,0,1)])
                spi=c.api.memory('SPIRAM',0,131072)
                rows.append(dict(case=case,hero=hero,result=result,state=state,spi_sha256=hashlib.sha256(spi).hexdigest(),cycles=cycles))
        return dict(rows=rows,minimum_stack_guard=c.minimum_guard)

def main():
    report={}
    for mode,tas,before,after in (('normal',False,OUT/'before/default',ROOT/'default'),('tas',True,ROOT/'build/slime-asm/tas',ROOT/'build/tas-firmware')):
        a=run(before,mode+'-before',tas);b=run(after,mode+'-after',tas)
        savings=[]
        for old,new in zip(a['rows'],b['rows']):
            assert {k:v for k,v in old.items() if k!='cycles'}=={k:v for k,v in new.items() if k!='cycles'},(mode,old,new)
            savings.append(old['cycles']-new['cycles'])
        report[mode]=dict(passed=True,before=a,after=b,cycles_saved=dict(min=min(savings),max=max(savings),total=sum(savings)))
        (OUT/'native.json').write_text(json.dumps(report,indent=2)+'\n')
        print(mode,len(savings),'cases passed',report[mode]['cycles_saved'],flush=True)
if __name__=='__main__':main()
