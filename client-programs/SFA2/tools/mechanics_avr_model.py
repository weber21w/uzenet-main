"""Execute linked game code with only its raw SPI transfers substituted."""
import json
import re
from runtime_avr_model import RuntimeAVR

def source_pad(value):
    """Map the original SNES button labels to the port's controller bits."""
    return (value&0xfc)+sum(new for old,new in
        ((2,1),(512,2),(1024,1024),(1,256),(256,512),(2048,2048))if value&old)

class MechanicsAVR(RuntimeAVR):
    def __init__(self, folder):
        super().__init__(folder)
        self.meta=json.loads((folder/'assets.json').read_text())
        pack=(folder/'SFA2.DAT').read_bytes()
        self.spi=bytearray(4*1024*1024)
        for source,dest,count in self.meta['boot_plan']:
            self.spi[dest:dest+count]=pack[source:source+count]
        self.table=int(re.search(r'#define FIGHTER_TABLES_OFFSET (\d+)',(folder/'fighter_table_assets.h').read_text())[1])
        self.hooks={self.sym[n]:n for n in ('AudioRead','FighterTableRead')}
        self.fresh()

    def service(self,name):
        if name=='AudioRead':address,dest,count=self.u32(22),self.word(20),self.word(18)
        elif name=='FighterTableRead':address,dest,count=self.table+self.word(22),self.word(24),self.r[20]
        else:raise AssertionError(name)
        assert address+count<=len(self.spi),(name,address,count)
        self.mem[dest:dest+count]=self.spi[address:address+count]
        return self.return_service()

    def call(self,name,*args):
        for register,value in zip((24,22,20,18,16),args):self.setword(register,value)
        saved=self.r[:]
        self.run(self.sym[name],-1)
        self.abi(saved)
        return self.word(24)

    def match(self,identity,slot=0,face=0):
        self.fresh()
        ids=[1 if identity==0 else 0]*2
        ids[slot]=identity
        self.val('game_player',ids[0])
        self.val('game_opponent',(ids[1]+2)%3 if ids[1]<3 else ids[1])
        self.val('game_mode',1)
        self.call('FighterSelect')
        self.call('Round')
        self.val('game',0,1,26)
        for i in range(2):
            reverse=face if i==slot else face^1
            self.val('game',192 if reverse else 64,2,i*10)
            self.val('game',reverse,1,i*10+4)

