"""Corrupt compressed music/route input: fail before changing SPI output."""
import json,shutil,struct
from emulator_calls import Calls,ROOT,OUT
from uze_assets import find

out=ROOT/'build/burst-assets';rows=[]
for name in ('MUSCMP.DAT','ROUTCMP.DAT'):
    folder=out/('corrupt-'+name.split('.')[0].lower());folder.mkdir(exist_ok=True)
    data=bytearray((OUT/'GAUNT128.UZE').read_bytes());_,base,_=find(data,name)
    local=struct.unpack_from('<I',data,base+(0 if name=='MUSCMP.DAT' else 16))[0]
    data[base+local+4]^=1
    (folder/'GAUNT128.UZE').write_bytes(data);shutil.copy2(OUT/'Gauntlet.sym',folder/'Gauntlet.sym')
    with Calls(folder,folder/'emulator') as c:
        c.mount();initial=bytes((i*37^(i>>8))&255 for i in range(131072));c.write('SPIRAM',0,initial)
        if name=='MUSCMP.DAT':
            c.open(name);assert c.call('pf_lseek',[(22,local,4)])[0]==0
            error,_=c.call('CompressedAsset',[(24,108225&65535,2),(22,11670,2),(20,1,1)])
            assert error==1
        else:
            raw=(OUT/'ROUTES.DAT').read_bytes();count=struct.unpack_from('<H',raw,8)[0]
            source,target=next(tuple(raw[46+i*4:48+i*4]) for i in range(count) if raw[49+i*4]==0)
            c.put('gauntlet_level',source);error,_=c.call('RouteLoad',[(24,target,1)])
            assert error==19
        assert c.api.memory('SPIRAM',0,131072)==initial,(name,'output changed before CRC rejection')
        rows.append(dict(asset=name,error=error,spi_unchanged=True))
result=dict(passed=True,rows=rows)
(out/'corruption.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
