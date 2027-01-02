#!/usr/bin/env python3
"""Build the native model and its one-file Uzebox client."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

from pose_codec import pack_poses
ROOT=Path(__file__).resolve().parents[1]


def run(args,**kw):
    p=subprocess.run(list(map(str,args)),capture_output=True,text=True,**kw)
    if p.returncode:raise RuntimeError(p.stdout+p.stderr)
    return p.stdout


def font(out):
    glyphs=['000000000000000',
        '111101101101111','010110010010111','111001111100111','111001111001111','101101111001001',
        '111100111001111','111100111101111','111001001001001','111101111101111','111101111001111',
        '010101111101101','110101110101110','111100100100111','110101101101110','111100110100111',
        '111100110100100','111100101101111','101101111101101','111010010010111','001001001101111',
        '101101110101101','100100100100111','101111111101101','101111111111101','111101101101111',
        '111101111100100','111101101111001','110101110101101','111100111001111','111010010010010',
        '101101101101111','101101101101010','101101111111101','101101010101101','101101010010010',
        '111001010100111','000010000010000','000000111000000']
    rows=[int(g[i:i+3],2) for g in glyphs for i in range(0,15,3)]
    (out/'font.h').write_text('#pragma once\n#include <avr/pgmspace.h>\nstatic const uint8_t nhl_font[] PROGMEM={'+','.join(map(str,rows))+'};\n')


def rink_blocks(out, rink):
    image=bytearray();index=[];unique={}
    for at in range(0,len(rink),32):
        block=rink[at:at+32];solid=len(set(block))==1
        if block not in unique:
            unique[block]=len(image)|(0x8000 if solid else 0)
            image.extend(block[:1] if solid else block)
        index.append(unique[block])
    assert len(image)<32768
    check=bytearray()
    for tag in index:
        at=tag&0x7fff
        check.extend(bytes([image[at]])*32 if tag&0x8000 else image[at:at+32])
    assert check==rink
    (out/'rink_blocks.h').write_text('#pragma once\n#include <avr/pgmspace.h>\nstatic const uint16_t rink_blocks[] PROGMEM={'+','.join(map(str,index))+'};\nstatic const uint8_t rink_bytes[] PROGMEM={'+','.join(map(str,image))+'};\n')
    return len(image)+len(index)*2


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=ROOT/'build')
    p.add_argument('--sprite-style',choices=['A','B'],default='A')
    args=p.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
    kernel=Path(os.environ.get('UZEBOX_KERNEL',str(ROOT/'vendor/kernel')))
    if not kernel.exists():kernel=Path('/home/datastream/dev/uzebox-master/kernel')
    vmcc=Path(os.environ.get('VMCC',str(ROOT/'vendor/vmcc/vmcc.py')))
    if not vmcc.exists():vmcc=Path('/home/datastream/dev/uzenet-main-vmcc/custom-firmware/tools/vmcc/vmcc.py')
    run(['python3',vmcc,ROOT/'src/native/game.c','-I',ROOT/'src/native','-o',out/'game_vm','--stack','1536','--large-code'])
    code=(out/'game_vm.code.bin').read_bytes();data=(out/'game_vm.data.bin').read_bytes()
    assert len(code)<=2097152 and len(data)+312<=10240,(len(code),len(data))
    rink=(ROOT/'assets/rink.4bpp').read_bytes();sprites=(ROOT/('assets/allposes-b.4bpp' if args.sprite_style=='B' else 'assets/allposes.4bpp')).read_bytes();palette=(ROOT/'assets/palette.bin').read_bytes()
    rink_flash_bytes=rink_blocks(out,rink)
    ro=(ROOT/'assets/model-ro.bin').read_bytes();lut=(ROOT/'assets/allposes-lut.bin').read_bytes()
    custom_luts=bytes([
        0,14,1,2,10,2,10,13,10,2,10,8,2,2,7,3,
        0,14,1,12,1,12,12,13,2,2,2,8,12,12,7,3,
    ])
    full_lut=lut+custom_luts
    pose_bytes=bytes((full_lut[p*16+(b>>4)]<<4)|full_lut[p*16+(b&15)] for p in range(5) for b in range(256))
    (out/'pose_bytes.h').write_text('#pragma once\n#include <avr/pgmspace.h>\nconst uint8_t nhl_pose_bytes[] PROGMEM __attribute__((aligned(256)))={'+','.join(map(str,pose_bytes))+'};\nstatic const uint8_t nhl_custom_luts[32] PROGMEM={'+','.join(map(str,custom_luts))+'};\n')
    assert len(rink)==32640 and len(sprites)==976*312 and len(palette)==16 and len(lut)==48
    flash_ro_offset=0 # VM remains an offline reference; native firmware needs only resources.
    sprite_flash_offset=flash_ro_offset+len(ro)
    sprite_image=pack_poses(sprites)
    assert 16384+len(sprite_image)<=131072,'Resident poses exceed SPI RAM'
    flash_image=ro+sprite_image
    payload=bytearray(b'NH94CP04'+bytes(504));flash_offset=len(payload);payload.extend(flash_image)
    offsets=[flash_offset]
    for section in (rink,palette,lut):offsets.append(len(payload));payload.extend(section)
    struct.pack_into('<7I',payload,8,len(payload),len(ro),0,flash_offset,offsets[1],offsets[2],flash_offset+sprite_flash_offset)
    (out/'nhl94.payload').write_bytes(payload)
    compat=zlib.crc32(code+data+ro+b'NH94CP04LIVE120')&0xffffffff
    (out/'nhl94_native_config.h').write_text('#pragma once\n#define NHL94_NATIVE_COMPAT '+str(compat)+'UL\n#define NHL94_NATIVE_MODEL_ID 0x3439484eUL\n')
    header='#pragma once\n'+f'#define PACKAGE_BYTES {len(payload)}UL\n#define NHL_COMPAT {compat}UL\n'
    for name,value in zip(('RESOURCE_DATA_OFFSET','RINK_DATA_OFFSET','PALETTE_DATA_OFFSET','LUT_DATA_OFFSET'),offsets):header+=f'#define {name} {value}UL\n'
    header+='#define VM_PC32 1\n'
    header+=f'#define FLASH_IMAGE_OFFSET {flash_offset}UL\n#define FLASH_IMAGE_BYTES {len(flash_image)}UL\n#define FLASH_IMAGE_CRC {zlib.crc32(flash_image)&0xffffffff}UL\n'
    header+=f'#define SPRITE_IMAGE_BYTES {len(sprite_image)}UL\n'
    header+=f'#define MODEL_RO_FLASH_OFFSET {flash_ro_offset}UL\n#define SPRITE_FLASH_OFFSET {sprite_flash_offset}UL\n'
    header+=f'#define ASSET_BYTES {len(rink)}UL\n#define SPRITE_SPI_OFFSET 0u\n'
    header+=f'#define SPRITE_INDEX_DATA_OFFSET {flash_offset+sprite_flash_offset}UL\n#define SPRITE_INDEX_SPI_OFFSET 16384UL\n#define SPRITE_INDEX_BYTES {976*8}u\n'
    header+='#define POSE_IMAGE_SPI_OFFSET 16384UL\n#define FRAMEBUFFER_STRIDE 64u\n#define FRAMEBUFFER_BANK_BYTES 8192u\n'
    (out/'package.h').write_text(header);font(out)
    pixels=[]
    for i in range(64):pixels+=['mov ZL,r10','swap ZL','andi ZL,15','ld r16,Z','out VIDEO_PORT,r16',*['nop']*6,'mov ZL,r10','andi ZL,15','ld r16,Z','out VIDEO_PORT,r16','in r10,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2',*['nop']*3]
    (out/'pixels.inc').write_text('\n'.join(pixels)+'\n')
    flags=['-mmcu=atmega644','-Os','-g','-fno-common','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL',
        '-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'src/video'),'-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1',
        '-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=135',
        '-DAUDIO_OUT_VSYNC_CYCLES=66','-DENABLE_MIXER=0','-DSCROLLING=0','-DUART=0','-DPF_USE_LSEEK=1',
        '-I'+str(kernel),'-I'+str(kernel/'petitfatfs'),'-I'+str(ROOT/'assets'),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/coproc'),'-I'+str(out)]
    sources=[kernel/'uzeboxVideoEngineCore.s',kernel/'uzeboxCore.c',kernel/'uzeboxVideoEngine.c',
        ROOT/'src/audio.s',ROOT/'src/sfx.c',ROOT/'src/spiram.s',kernel/'petitfatfs/pff.c',ROOT/'src/coproc/diskio.c',
        ROOT/'src/coproc/link.c',ROOT/'src/net.c',ROOT/'src/net/un_minimal.c',ROOT/'src/net/un_wire.c',ROOT/'src/main.c']
    objects=[]
    for i,s in enumerate(sources):
        obj=out/f'{i}-{s.stem}.o';objects.append(obj)
        extra=['-x','assembler-with-cpp'] if s.suffix.lower()=='.s' else (['-std=gnu99','-Wall','-Wextra'] if s.name=='main.c' else ['-std=gnu99','-Wall','-Wextra','-mcall-prologues'])
        run(['avr-gcc',*flags,*extra,'-MMD','-MF',out/f'{i}-{s.stem}.d','-c',s,'-o',obj])
    elf=out/'NHL94.elf';run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections,-Map='+str(out/'NHL94.map'),*objects,'-o',elf])
    symbols={line.split()[2]:int(line.split()[0],16) for line in run(['avr-nm','--defined-only',elf]).splitlines() if len(line.split())==3}
    assert symbols['nhl_pose_bytes']%256==0,'Sprite blitter requires a page-aligned palette lookup'
    for fmt,ext in [('ihex','hex'),('binary','bin')]:run(['avr-objcopy','-O',fmt,'-R','.eeprom',elf,out/f'NHL94.{ext}'])
    size=run(['avr-size','-A',elf]);(out/'size.txt').write_text(size)
    sections={r.split()[0]:int(r.split()[1]) for r in size.splitlines() if r.startswith('.')}
    flash=sections.get('.text',0)+sections.get('.data',0);sram=sections.get('.data',0)+sections.get('.bss',0)
    assert flash<=61440 and sram<=3580,(flash,sram)
    packrom=Path(os.environ.get('PACKROM',str(ROOT/'vendor/packrom.cpp')))
    if not packrom.exists():packrom=Path('/home/datastream/dev/uzebox-master/tools/packrom/packrom')
    if packrom.suffix=='.cpp':
        run(['g++','-O2',packrom,'-o',out/'packrom']);packrom=out/'packrom'
    (out/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
    (out/'gameinfo.properties').write_text('name=NHL94 Uzenet WIP\nauthor=Native port development\nyear=2026\nspiram=2\nesp8266=default\ndesc=Native hockey development build\nicon=icon.raw\ndependency=nhl94.payload\n')
    run([packrom,'NHL94.hex','NHL94.UZE','gameinfo.properties'],cwd=out)
    image=(out/'NHL94.UZE').read_bytes();program=(out/'NHL94.bin').read_bytes()
    assert image[:6]==b'UZEBOX' and image[61952:]==payload
    assert image[512:512+len(program)]==program and image[512+len(program):61952]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',image,334)[0]==zlib.crc32(program)&0xffffffff
    assert struct.unpack_from('<I',image,405)[0]==len(payload)
    result=dict(avr_flash_bytes=flash,avr_sram_bytes=sram,avr_stack_budget=4096-sram,vm_code_bytes=len(code),vm_data_bytes=len(data),
        vm_pc_bits=32,minimum_arena_bytes=8192,native_execution=True,vm_packaged=False,spi_ram_bytes=131072,spi_asset_bytes=len(sprite_image),rink_flash_bytes=rink_flash_bytes,resident_pose_frames=976,pose_image_spi_offset=16384,pose_image_spi_bytes=len(sprite_image),framebuffer_stride=64,framebuffer_bank_bytes=8192,framebuffer_high_byte=32,flash_cache_bytes=len(flash_image),pose_frames=976,pose_crop_bytes=len(sprite_image),pose_lossless_roundtrip_frames=976,live_snapshot_bytes=120,original_ratings_players=653,dependency_offset=61952,
        sprite_style=args.sprite_style,dependency_bytes=len(payload),uze_bytes=len(image),uze_sha256=hashlib.sha256(image).hexdigest(),package_verified=True,hardware_tested=False)
    (out/'build.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
