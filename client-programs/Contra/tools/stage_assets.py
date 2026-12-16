"""Export all eight stage backgrounds from the supplied US ROM/disassembly.

Bank7 graphics RLE, bank2 screen RLE, bank3 supertiles/attributes and original
initial/alternate palettes are decoded directly. The runtime bank is loaded
only between stages from the appended payload in the single padded UZE.
"""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from jungle_assets import tile,pack
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'
NAMES=['Jungle','Base 1','Waterfall','Base 2','Snow Field','Energy Zone','Hangar','Alien Lair']
BANK_ADDRESS=0x17000
CAPACITY=0x20000-BANK_ADDRESS

class Rom:
    def __init__(self):self.data=(ROOT/'assets/Contra (USA).nes').read_bytes()
    def get(self,bank,address,n=1):
        offset=16+bank*16384+address-(0xc000 if bank==7 else 0x8000)
        assert 0<=offset<len(self.data) and offset+n<=len(self.data),(bank,hex(address),n)
        return self.data[offset:offset+n]
    def word(self,bank,address):return int.from_bytes(self.get(bank,address,2),'little')
    def graphic(self,ppu,code):
        entry=self.get(7,0xc950+code*3,3);bank=(entry[2]&7) or 7;flip=entry[2]&128
        address=int.from_bytes(entry[:2],'little')
        dest=self.word(bank,address);address+=4 if flip else 2
        for command_count in range(30000):
            command=self.get(bank,address)[0];address+=1
            if command==255:return
            if command==127:
                dest=self.word(bank,address);address+=4 if flip else 2;continue
            if command&128:
                count=(command&127) or 256;data=self.get(bank,address,count);address+=count
            else:
                count=command or 256;data=self.get(bank,address)*count;address+=1
            if flip:data=bytes(int(f'{b:08b}'[::-1],2) for b in data)
            for b in data:ppu[dest&0x3fff]=b;dest+=1
        raise AssertionError('Graphics RLE did not terminate')
    def ppu(self,group):
        ppu=bytearray(16384);address=self.word(7,0xc8e3+group*2)
        for i in range(64):
            code=self.get(7,address+i)[0]
            if code==255:return ppu
            self.graphic(ppu,code)
        raise AssertionError('Bad graphic group')
    def cells(self,address,n):
        out=[]
        while len(out)<n:
            command=self.get(2,address)[0];address+=1
            if command&128:
                out.extend([self.get(2,address)[0]]*(command&127));address+=1
            else:out.append(command)
        assert len(out)==n,(hex(address),len(out),n)
        return out
    def palette(self,codes):
        result=[]
        for code in codes:result.extend([15,*self.get(7,0xd227+code*3,3)])
        return np.array(result,dtype=np.uint8)

def export():
    dest=OUT/'stages';dest.mkdir(parents=True,exist_ok=True)
    rom=Rom();records=[];blocks=[]
    rgb=np.frombuffer(Path('/usr/share/fceux/palettes/FCEUX.pal').read_bytes()[:192],dtype=np.uint8).reshape(64,3)
    # Independent check of the ROM graphics decompressor against the earlier
    # emulator PPU capture; Jungle background CHR is static at that point.
    decoded=rom.ppu(0);capture=(OUT/'reference/jungle.ppu').read_bytes()
    assert decoded[0x1000:0x2000]==capture[0x1000:0x2000], 'ROM graphics decoder differs from FCEUX'
    for stage,name in enumerate(NAMES):
        header=rom.get(2,0xb319+stage*32,32)
        indoor=header[0]==1;vertical=header[1]==1
        kind=2 if indoor else (1 if vertical else 0)
        count=header[24]+(1 if indoor else 2)
        map_ptr=int.from_bytes(header[2:4],'little');tiles_ptr=int.from_bytes(header[4:6],'little');pal_ptr=int.from_bytes(header[6:8],'little')
        ppu=rom.ppu(stage);alternate=bytearray(ppu)
        raw=rom.get(7,0xcd2c+stage*5,5);size=raw[4]*32
        if size:alternate[int.from_bytes(raw[:2],'little'):int.from_bytes(raw[:2],'little')+size]=rom.get(2,int.from_bytes(raw[2:4],'little'),size)
        initial_palette=rom.palette(header[16:20]);alt_palette=rom.palette(rom.get(7,0xd19e+stage*15+7,4))
        frames=[];frame_labels=[]
        def render(cells,rows,patterns,colors,tptr=tiles_ptr,aptr=pal_ptr):
            result=np.zeros((rows*32,256),dtype=np.uint8)
            for cell,meta in enumerate(cells):
                tiles=rom.get(3,tptr+meta*16,16);attrs=rom.get(3,aptr+meta)[0]
                for j,t in enumerate(tiles):
                    tx=j%4;ty=j//4;pal=(attrs>>((ty//2)*4+(tx//2)*2))&3
                    pixels=tile(patterns,t);values=colors[pal*4+pixels]
                    values=np.where(pixels==0,15,values)
                    x=(cell%8)*32+tx*8;y=(cell//8)*32+ty*8
                    result[y:y+8,x:x+8]=values
            return result[::2,::2]
        if indoor:
            for room in range(header[24]):
                for phase in range(4):
                    cells=rom.cells(rom.word(2,map_ptr+(room*4+phase)*2),56)
                    frames.append(render(cells,7,ppu,initial_palette));frame_labels.append(dict(room=room,phase=phase))
            boss_cells=rom.cells(rom.word(2,0x9013+(0 if stage==1 else 1)*2),56)
            frames.append(render(boss_cells,7,rom.ppu(8 if stage==1 else 9),alt_palette,0xb57a,0xbd7a))
            frame_labels.append(dict(room=header[24],phase=0,boss=True))
            pixels=np.concatenate(frames,axis=1)
        else:
            for screen in range(count):
                rows=8 if vertical else 7
                cells=rom.cells(rom.word(2,map_ptr+screen*2),rows*8)
                late=screen>=header[8]
                frame=render(cells,rows,alternate if late else ppu,alt_palette if late else initial_palette)
                # Vertical nametables wrap at $ef: 30 pattern rows, not 32.
                frames.append(frame[:120] if vertical else frame)
                frame_labels.append(dict(screen=screen,alternate=late))
            pixels=np.concatenate(frames[::-1],axis=0) if vertical else np.concatenate(frames,axis=1)
        colors_used,frequencies=np.unique(pixels,return_counts=True)
        chosen=[int(c) for c in sorted(colors_used,key=lambda c:-int(frequencies[np.where(colors_used==c)[0][0]])) if tuple(rgb[c])!=(0,0,0)][:14]
        colors=np.array([(0,0,0),(0,0,0),*[tuple(rgb[c]) for c in chosen]],dtype=np.int16)
        if len(colors)<16:colors=np.concatenate((colors,np.zeros((16-len(colors),3),dtype=np.int16)))
        mapping=np.ones(64,dtype=np.uint8)
        # Use int32 distances to avoid int16 squared overflow.
        for c in range(64):
            if tuple(rgb[c])!=(0,0,0):mapping[c]=2+np.argmin(((colors[2:].astype(np.int32)-rgb[c].astype(np.int32))**2).sum(axis=1))
        indexed=mapping[pixels];height,width=indexed.shape
        # Pad vertical imagery to complete 16-row tiles; its actual height is
        # retained in the descriptor. Indoor frames are exactly 7 tiles tall.
        atlas=[bytes([0x11])*128];ids={atlas[0]:0};grid=[]
        rows=(height+15)//16;cols=(width+15)//16
        for y in range(rows):
            for x in range(cols):
                chunk=np.ones((16,16),dtype=np.uint8)
                view=indexed[y*16:y*16+16,x*16:x*16+16];chunk[:view.shape[0],:view.shape[1]]=view
                data=pack(chunk)
                if data not in ids:ids[data]=len(atlas);atlas.append(data)
                grid.append(ids[data])
        palette=bytes(round(int(c[0])*7/255)|(round(int(c[1])*7/255)<<3)|(round(int(c[2])*3/255)<<6) for c in colors)
        map_bytes=struct.pack('<'+'H'*len(grid),*grid)
        atlas_offset=len(map_bytes);blob=map_bytes+b''.join(atlas)
        assert len(blob)<=CAPACITY,(name,len(blob),CAPACITY)
        assert len(atlas)<=256,(name,len(atlas))
        prefix=dest/f'{stage+1:02d}'
        prefix.with_suffix('.4bpp').write_bytes(pack(indexed))
        prefix.with_suffix('.bank').write_bytes(blob)
        Image.fromarray(colors[indexed].astype(np.uint8)).save(prefix.with_suffix('.png'))
        record=dict(stage=stage,name=name,kind=kind,screens=count,frames=len(frames),width=width,height=height,columns=cols,rows=rows,
                    tiles=len(atlas),map_bytes=len(map_bytes),atlas_bytes=len(atlas)*128,atlas_offset=atlas_offset,bank_bytes=len(blob),
                    spiram_start=BANK_ADDRESS,spiram_peak=BANK_ADDRESS+len(blob),spiram_free=131072-BANK_ADDRESS-len(blob),
                    palette=list(palette),initial_camera=height-116 if vertical else 0,frame_labels=frame_labels,sha256=hashlib.sha256(blob).hexdigest())
        records.append(record);blocks.append(blob)
    base=(OUT/'JUNGLE.DAT').read_bytes();payload=bytearray(base)
    for record,blob in zip(records,blocks):record['file_offset']=61952+len(payload);payload.extend(blob)
    (OUT/'CONTRA.DAT').write_bytes(payload)
    desc='\n'.join(' {'+','.join(str(r[k])+('UL' if k=='file_offset' else '') for k in ('file_offset','bank_bytes','atlas_offset','columns','rows','width','height','frames','kind'))+', {'+','.join(map(str,r['palette']))+'}},' for r in records)
    (OUT/'levels.h').write_text('#pragma once\n#include <avr/pgmspace.h>\n'
        +f'#define PACKAGE_ASSET_BYTES {len(payload)}UL\n#define TOUR_BANK_ADDRESS {BANK_ADDRESS}UL\n#define TOUR_LEVEL_COUNT 8\n'
        +'typedef struct {uint32_t file_offset;uint16_t bytes,atlas,columns,rows,width,height,frames;uint8_t kind,palette[16];} TourLevel;\n'
        +'static const TourLevel tour_levels[8] PROGMEM={\n'+desc+'\n};\n')
    report=dict(format=1,rom_sha256=hashlib.sha256(rom.data).hexdigest(),generator_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),base_sha256=hashlib.sha256(base).hexdigest(),package_bytes=len(payload),base_bytes=len(base),stages=records,
                scope='All-stage background tour; Jungle gameplay remains separately playable; other level gameplay is not ported')
    (OUT/'stages.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps([dict(name=r['name'],kind=r['kind'],dimensions=[r['width'],r['height']],tiles=r['tiles'],bank_bytes=r['bank_bytes'],spiram_peak=r['spiram_peak']) for r in records],indent=2))
if __name__=='__main__':export()
