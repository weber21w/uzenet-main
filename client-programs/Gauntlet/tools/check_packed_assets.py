"""Music bytes, route histories, GUI transfers and all error-screen codes."""
import hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT,OUT

DEST=ROOT/'build/burst-assets'

def assets():
    with Calls(OUT,DEST/'asset-calls') as c:
        c.mount();rows=[];music=(OUT/'MUSCMP.DAT').read_bytes()
        for track in (4,5,6,7,9,10):
            c.open('MUSCMP.DAT');offset=struct.unpack_from('<I',music,(track-4)*4)[0]
            assert c.call('pf_lseek',[(22,offset,4)])[0]==0
            expected=(OUT/f'MUS{track:02}.DAT').read_bytes();address=108225
            c.write('SPIRAM',address-32,bytes([165])*(len(expected)+64))
            error,cycles=c.call('CompressedAsset',[(24,address&65535,2),(22,len(expected),2),(20,1,1)])
            actual=c.api.memory('SPIRAM',address-32,len(expected)+64)
            assert error==0 and actual==bytes([165])*32+expected+bytes([165])*32,(track,'music/guards')
            rows.append(dict(track=track,cycles=cycles,bytes=len(expected)))
        return dict(passed=True,music=rows,minimum_stack_guard=c.minimum_guard)

def screens(firmware,label):
    rows=[];images=[];guis=[];errors=[]
    raw=(OUT/'ROUTES.DAT').read_bytes();entries=struct.unpack_from('<H',raw,8)[0]
    groups={}
    for i in range(entries):
        source,target,edge,group=raw[46+i*4:50+i*4]
        groups.setdefault(group,(source,target))
    assert len(groups)==5
    with Calls(firmware,DEST/('screens-'+label)) as c:
        initial=bytes((i*37^(i>>8))&255 for i in range(131072))
        for group,(source,target) in sorted(groups.items()):
            for history in (0,0xaa,255):
                c.write('SPIRAM',0,initial);c.write('SPIRAM',120240,bytes([history])*16)
                c.put('gauntlet_level',source)
                error,cycles=c.call('RouteLoad',[(24,target,1)])
                assert error==0,(label,group,history,'route',error)
                spi=c.api.memory('SPIRAM',0,131072);images.append(spi)
                video=c.api.memory('SRAM',c.sym['s240_lut'],1281)
                # Descriptor rows live in a fixed strided workspace; omit protocol gaps.
                descriptors=b''.join(c.api.memory('SRAM',c.sym['s240_workspace']+y*256,93) for y in range(8))
                rows.append(dict(group=group,history=history,source=source,target=target,cycles=cycles,
                                 spi_sha256=hashlib.sha256(spi).hexdigest(),video_sha256=hashlib.sha256(video+descriptors).hexdigest()))
        for address in (106852,117700):
            c.write('SPIRAM',0,initial);c.mount()
            error,_=c.call('GuiLoad',[(22,address,4)])
            assert error==0;guis.append(c.api.memory('SPIRAM',0,131072))
        for code in range(256):
            c.call('GameError',[(24,code,1)])
            errors.append(c.api.memory('SRAM',c.sym['s240_pair_lut'],256))
            assert c.api.memory('SRAM',c.sym['render_lines_count'],1)==b'\10'
        print(label,'routes/gui/errors passed',flush=True)
        return rows,images,guis,errors,c.minimum_guard

if __name__=='__main__':
    music=assets();old,a,g,e,bguard=screens(DEST/'before','before');new,b,h,f,aguard=screens(OUT,'after')
    assert a==b,'Route SPI differs'
    assert [r['video_sha256'] for r in old]==[r['video_sha256'] for r in new],'Route video differs'
    assert g==h,'GUI SPI differs'
    assert e==f,'Error text differs'
    result=dict(passed=True,music=music,route_cases=len(new),gui_cases=len(g),error_codes=len(e),
                complete_spi_images_identical=True,route_video_identical=True,before=old,after=new,
                minimum_stack_guards=dict(before=bguard,after=aguard),
                binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
    (DEST/'assets.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k not in ['before','after']},indent=2))
