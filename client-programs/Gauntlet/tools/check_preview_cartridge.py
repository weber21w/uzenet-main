"""Exercise preview terrain queries and their AVR ABI in the packaged ROM."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
from emulator_calls import Calls, ROOT


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--firmware',type=Path,default=ROOT/'default')
    parser.add_argument('--out',type=Path,default=ROOT/'build/online-stall/preview')
    args=parser.parse_args()
    report=dict(passed=False,binary_sha256=hashlib.sha256((args.firmware/'GAUNT128.UZE').read_bytes()).hexdigest())
    cases=[]
    try:
        with Calls(args.firmware,args.out) as c:
            c.api.command('WRITE_MEM IO 95 0')
            c.call('SpiRamInitGetSize')
            c.write('SPIRAM',0,bytes(131072))
            # Calls checks SP, r1, all call-saved registers and a stack guard.
            for solid in (0,1):
                c.write('SPIRAM',88384,bytes([solid])*3840)
                for x,y in ((0,0),(100,100),(103,103),(510,448),(511,464),(100,465)):
                    value,cycles=c.call('PreviewObstruction',[(24,x,2),(22,y,2)])
                    assert value==int(bool(solid or y>=465)),(solid,x,y,value)
                    cases.append(dict(solid=solid,x=x,y=y,cycles=cycles))
            c.write('SPIRAM',88384,bytes(3840))
            for name,value,size in [('link_state',3,1),('player_health',900,2),
                    ('player_class',3,1),('player_upgrades',0,1),('player_attack',0,1),
                    ('player_exit',0,1),('player_teleport',0,1),('player_transition',0,1),
                    ('monster_paused',0,1),('player_effects',0,4),('vsync_counter',0,2),
                    ('preview_confirm',0,2),('input_latched',1,1)]:
                c.put(name,value,size)
            pointer=(c.sym['s240_pair_lut']&4095)+200
            for pad,expected in ((128,(106,100)),(32,(100,106)),(160,(104,104))):
                c.put('local_input',pad,2);c.put('preview_pad',pad,2)
                c.write('SRAM',pointer,struct.pack('<HHB',100,100,0))
                _,cycles=c.call('PreviewLocal',[(24,pointer,2)])
                actual=struct.unpack('<HHB',c.api.memory('SRAM',pointer,5))
                assert actual[:2]==expected,(pad,actual,expected)
                cases.append(dict(pad=pad,result=actual,cycles=cycles))
            assert c.api.memory('SPIRAM',0,131072)==bytes(131072),'preview changed SPI gameplay state'
            report.update(passed=True,cases=cases,minimum_stack_guard=c.minimum_guard,
                          avr_abi_preserved=True,spi_unchanged=True)
    except Exception as error:
        report['error']=repr(error)
        raise
    finally:
        args.out.mkdir(parents=True,exist_ok=True)
        (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
