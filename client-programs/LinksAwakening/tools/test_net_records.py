"""Execute production UzeNet state decoding for high facts and dungeon rooms."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
from test_asset_io import function

ROOT=Path(__file__).resolve().parents[1]


class NetRecords(unittest.TestCase):
    def test_production_record_decoder(self):
        decoder=function((ROOT/'network.h').read_text(),'static void NetRecord(')
        entrances=int(re.search(r'#define ENTRANCE_COUNT (\d+)',(ROOT/'default/combat/opening.h').read_text())[1])
        harness=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
static volatile u8 link_peer[5];static u16 link_events;
static u8 link_peer_age,link_named,interior,opening_room,world_room;
static u8 assist_nonce,assist_x,assist_y,assist_pending,peer_here;
static struct {u8 name_parts;} net;
static u8 names[6],joined;
static u8 PeerHere(void){return peer_here;}
static void BannerJoined(void){++joined;}
static void SpiRamWriteFrom(u8 bank,u16 at,const void *data,u16 n){
 assert(bank==1 && at>=0xf000 && at+n<=0xf006);memcpy(names+at-0xf000,data,n);
}
'''
        cases=r'''
int main(void){
 u8 v[4]={13,0,0,0};
 for(unsigned bit=0;bit<15;++bit){
  link_events=0;v[1]=(1U<<bit)&255;v[2]=(1U<<bit)>>8;
  NetRecord(1,v);assert(link_events==(1U<<bit));NetRecord(1,v);assert(link_events==(1U<<bit));
 }
 v[1]=v[2]=255;link_events=0;NetRecord(1,v);assert(link_events==0x7fff);
 v[0]=31;link_events=0;NetRecord(1,v);assert(!link_events);
 for(unsigned room=0;room<256;++room){
  v[0]=0xa6;v[1]=room;v[2]=144;v[3]=112;memset((void*)link_peer,0xaa,5);link_peer_age=77;
  NetRecord(0,v);
  unsigned valid=room<=ENTRANCE_COUNT || (room>=240 && room<250) || room==254 || room==255;
  if(valid){assert(!memcmp((void*)link_peer,v,4));assert(!link_peer_age);}
  else {assert(link_peer[0]==0xaa && link_peer_age==77);}
 }
 for(unsigned coordinate=2;coordinate<=3;++coordinate){
  v[0]=0xa6;v[1]=240;v[2]=144;v[3]=112;v[coordinate]++;
  memset((void*)link_peer,0xaa,5);NetRecord(0,v);assert(link_peer[0]==0xaa);
 }
 v[0]=64|13|32;v[1]=128;v[2]=7;link_events=0;NetRecord(1,v);
 assert(link_events==0x780 && link_peer[4]==v[0]);
 interior=240;peer_here=1;v[0]=1;v[1]=80;v[2]=48;v[3]=240;NetRecord(2,v);
 assert(assist_pending==2 && assist_x==80 && assist_y==48);
 assist_pending=0;NetRecord(2,v);assert(!assist_pending);
 v[0]=2;v[3]=241;NetRecord(2,v);assert(!assist_pending);
 u8 first[4]={'L','I','N','K'},last[4]={' ',0,0,0};NetRecord(3,first);NetRecord(4,last);
 assert(link_named && joined==1 && !memcmp(names,"LINK ",6));NetRecord(4,last);assert(joined==1);
 return 0;
}
'''
        compiler=shutil.which('gcc') or ('C:/mingw32/bin/gcc.exe' if os.name=='nt' else None)
        self.assertTrue(compiler)
        with tempfile.TemporaryDirectory(prefix='ladx-net-records-') as tmp:
            source=Path(tmp)/'records.c';exe=Path(tmp)/('records.exe' if os.name=='nt' else 'records')
            source.write_text(f'#define ENTRANCE_COUNT {entrances}\n'+harness+decoder+cases)
            subprocess.run([compiler,'-std=c99','-O2','-Wall','-Wextra','-Werror',str(source),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)


if __name__=='__main__':unittest.main()
