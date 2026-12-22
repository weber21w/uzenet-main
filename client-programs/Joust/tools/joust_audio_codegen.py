"""Generate the private mixer's shared LUT and fixed 28-cycle UART service."""
import importlib.util
import struct,zlib,binascii
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def generate(directory,kernel,uart=True):
    directory=Path(directory); directory.mkdir(parents=True,exist_ok=True)
    spec=importlib.util.spec_from_file_location('codec',ROOT/'audio/megabomber-reference/adpcm_codec.py')
    codec=importlib.util.module_from_spec(spec); spec.loader.exec_module(codec)
    delta=[]; nxt=[]
    # The sign changes only delta, so one aligned page serves both voices.
    for state in range(16):
        for code in range(8):
            ns,d=codec.adpcm4_fast16_transition(state,code)
            delta.append(d&255);nxt.append(ns<<4)
    (directory/'joust_audio_lut.inc').write_text('\n'.join('.byte '+','.join(map(str,row[i:i+16])) for row in (delta,nxt) for i in range(0,128,16))+'\n')
    if uart:
        source=(Path(kernel)/'soundMixerVsync.s').read_text()
        snippet=source[source.index('\tlds   r0,',source.index('#elif (UART == 2)')):source.index('\n#endif',source.index('uart2_end:'))]
        snippet=snippet.replace('\trjmp  .\t\t\t\t\t;26 ...','\tcbi _SFR_IO_ADDR(DDRA),7 ; release PA7 after RX')
        assert 'cbi _SFR_IO_ADDR(DDRA),7' in snippet
        # Share the UART's high scratch register with the decoder; the phase
        # waits in YL, leaving r18/r20 untouched and saving four stack bytes.
        snippet=snippet.replace('r18','r16')
    else:
        snippet='JPAD 28'
    (directory/'joust_audio_uart.inc').write_text('.macro JOUST_AUDIO_UART\n'+snippet+'\n.endm\n')

def asm_audio_table(name, values, directive='.byte'):
    lines = [f'.section .progmem.data.{name},"a",@progbits',
             f'.global {name}', f'.type {name},@object', name+':']
    for start in range(0,len(values),16):
        lines.append('    '+directive+' '+','.join(map(str,values[start:start+16])))
    lines.append(f'.size {name},.-{name}')
    return '\n'.join(lines)+'\n'

def generate_pack_header(directory,pack_path):
    data=Path(pack_path).read_bytes()
    magic,rate,count,length,crc,_=struct.unpack_from('<8sHHII12s',data)
    assert magic in (b'JOUST4\0\1',b'JOUST4\0\2',b'JOUST4\0\3') and rate==15180 and count==19
    assert length==len(data)<=131072 and zlib.crc32(data[32:])==crc
    entries=[]
    for i in range(count):
        offset,size,samples,flags,checksum=struct.unpack_from('<IIHHI',data,32+16*i)
        assert offset>=336 and offset+size<=length and size*2==samples and not flags
        assert zlib.crc32(data[offset:offset+size])==checksum
        entries.append(offset.to_bytes(3,'little')+size.to_bytes(2,'little'))
    # Version 1 has no matching invulnerability/dissolve/cheep recordings.
    # Version 2 fills those gaps with original-ROM captures in unused slots.
    mapping=[15,9,18,11,14,17,12,16,7,9,255,5,1,4,255,10,16,255,2]
    if magic[-1]>=2:
        mapping[10],mapping[14],mapping[17]=3,8,13
    mapping += [0,6] if magic[-1]>=3 else [7,255]
    text='#include <avr/pgmspace.h>\n#ifndef JOUST_AUDIO_TABLE\n#define JOUST_AUDIO_TABLE static\n#endif\n'
    text+=f'#define JOUST_AUDIO_STATE_VARIANTS {int(magic[-1]>=3)}\n'
    text+=f'#define JOUST_AUDIO_PACK_BYTES {length}UL\n#define JOUST_AUDIO_PACK_CRC 0x{crc:08x}UL\n'
    text+=f'#define JOUST_AUDIO_PACK_CRC16 0x{binascii.crc_hqx(data[32:],0):04x}u\n'
    text+=f'#define JOUST_AUDIO_IMAGE_CRC16 0x{binascii.crc_hqx(data,0):04x}u\n'
    text+='static const uint8_t JoustAudioHeader[32] PROGMEM={'+','.join(map(str,data[:32]))+'};\n'
    text+='JOUST_AUDIO_TABLE const uint8_t JoustAudioClips[19][5] PROGMEM={'+','.join('{'+','.join(map(str,e))+'}' for e in entries)+'};\n'
    text+='JOUST_AUDIO_TABLE const uint8_t JoustAudioSoundMap[21] PROGMEM={'+','.join(map(str,mapping))+'};\n'
    (Path(directory)/'joust_audio_pack.h').write_text(text)
    (Path(directory)/'joust_audio_runtime_config.h').write_text(f'#define JOUST_AUDIO_STATE_VARIANTS {int(magic[-1]>=3)}\n')
    (Path(directory)/'joust_audio_pack_avr.inc').write_text(
        f'#define JOUST_AUDIO_LAST_SECTOR {(length-1)//512}\n'
        f'#define JOUST_AUDIO_FINAL_BYTES {(length-1)%512+1}\n'
        f'#define JOUST_AUDIO_IMAGE_CRC16 {binascii.crc_hqx(data,0):#06x}\n'
        + asm_audio_table('JoustAudioClips', b''.join(entries))
        + asm_audio_table('JoustAudioSoundMap', mapping))
