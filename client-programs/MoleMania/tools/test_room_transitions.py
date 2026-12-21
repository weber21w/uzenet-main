#!/usr/bin/env python3
"""Compare compact routing against frozen build 9 dispatch, exhaustively.

The exit predicate is supplied as both true and false. Full gameplay fixtures
separately test collision, door predicates, scene loading and persistence.
"""
import argparse,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main(cc,output):
    source=(ROOT/'MoleMania.c').read_text()
    defines='\n'.join(line for line in source[:source.index('#if !MOLE_SPI_VIDEO &&')].splitlines()
                      if line.startswith('#define ') and not line.startswith('#define MOLE_SPI_VIDEO'))
    helper=source[source.index('static uint8_t try_room_transition('):source.index('static void begin_move(')]
    movement=source[source.index('static void begin_move('):source.index('    next_x =',source.index('static void begin_move('))]+'}\n'
    baseline=(ROOT/'tools/room_transition_reference.c').read_text()
    common='''#include <stdint.h>
#include <stdio.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BTN_UP 4
#define BTN_DOWN 8
static uint8_t current_room,player_cell_x,player_cell_y,underground;
static uint8_t boss_won,room15_door_open;
static uint8_t player_health,room7_destroyed_doors,gate,calls,to,x,y;
static int8_t facing,facing_y;
static uint8_t room_exit_cell(uint8_t a,uint8_t b){(void)a;(void)b;return gate;}
static void start_route_room(uint8_t r,uint8_t a,uint8_t b){calls++;to=r;x=a;y=b;}
'''
    maincode='''
int main(void){
 for(unsigned r=0;r<(MOLE_SPI_VIDEO?15:9);r++)for(unsigned cell=0;cell<90;cell++)
 for(unsigned dir=0;dir<4;dir++)for(unsigned g=0;g<2;g++)for(unsigned u=0;u<2;u++){
  if(MOLE_SPI_VIDEO && r==14 && (cell==4 || cell==5) && dir==2 && !u)continue;
  current_room=r;player_cell_x=cell%10;player_cell_y=cell/10;
  underground=u;gate=g;player_health=1;room7_destroyed_doors=7;
  facing=-1;facing_y=0;calls=to=x=y=0;
  begin_move(1<<dir);
  printf("%u %u %u %u %u %u %d %d\\n",calls,to,x,y,player_health,room7_destroyed_doors,facing,facing_y);
 }
 return 0;
}
'''
    counts={}
    with tempfile.TemporaryDirectory(prefix='mole-routes-') as tmp:
        tmp=Path(tmp)
        for spi in (0,1):
            results=[]
            for name,code in [('reference',baseline),('compact',helper+movement)]:
                src=tmp/(name+'.c');exe=tmp/name
                src.write_text(common+defines+'\n'+code+maincode)
                subprocess.run([cc,'-std=c99','-O2',f'-DMOLE_SPI_VIDEO={spi}',str(src),'-o',str(exe)],check=True)
                results.append(subprocess.check_output([str(exe)]).splitlines())
            assert len(results[0])==len(results[1])
            for i,(before,after) in enumerate(zip(*results)):
                assert before==after,(spi,i,before,after)
            counts['spi' if spi else 'legacy']=len(results[0])
    report=dict(passed=True,cases=counts,total=sum(counts.values()),
                scope='existing room routes excluding newly added boss north exits; four directions, both exit states and layers')
    if output:Path(output).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cc',default='gcc');p.add_argument('--out');a=p.parse_args();main(a.cc,a.out)
