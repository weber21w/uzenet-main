"""Actual segment getter and immutable audio bytes after descriptor migration."""
import ctypes
import hashlib
import json
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path
from native_picture import asset_dir

ROOT = Path(__file__).resolve().parents[1]


class MusicSegmentStorage(unittest.TestCase):
    def test_embedded_segment_bytes_and_all_preexisting_clips_remain_exact(self):
        out = asset_dir();meta = json.loads((out/'audio.json').read_text())
        bank = (out/'AUDIO.DAT').read_bytes();table = meta['segment_table']
        expected = b''.join(s['address'].to_bytes(3,'little')+(s['quads']*4).to_bytes(3,'little') for s in meta['segments'])
        self.assertEqual(len(expected),48)
        self.assertEqual(bank[table['disk_offset']:table['disk_offset']+48],expected)
        old = json.loads((ROOT/'tools/reference/audio-migration-baseline.json').read_text())
        self.assertEqual(meta['segments'],old['segments'])
        self.assertEqual(meta['tracks'],old['tracks'])
        self.assertEqual(len(meta['clips']),len(old['clips']))
        for current,previous in zip(meta['clips'],old['clips']):
            self.assertEqual(current['bytes'],previous['bytes'])
            encoded=bank[current['disk_offset']:current['disk_offset']+current['bytes']]
            self.assertEqual(hashlib.sha256(encoded).hexdigest(),previous['sha256'])

    def test_actual_getter_reads_all_eight_segment_descriptors(self):
        out = asset_dir();meta = json.loads((out/'audio.json').read_text());table = meta['segment_table']
        text = (ROOT/'actor_video/audio_stream.h').read_text()
        start = text.index('static void MusicSegment(void){');end = text.index('/* A single byte head store',start)
        function = text[start:end]
        declaration = 'static unsigned char music_cursor[6];' # Native6-byte cursor layout is separately checked in AVR.
        prefix = '#include <stdint.h>\n#include <string.h>\ntypedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;\n#define MK_SKIP_INTRO 1\n'
        prefix += f'#define MK_MUSIC_SEGMENT_TABLE {table["address"]}UL\n'+declaration
        prefix += '\nstatic u8 producer_segment,data[48];static u32 read_address;static u16 read_bytes;\n'
        prefix += 'static void AudioRead(u32 a,void *p,u16 n){read_address=a;read_bytes=n;memcpy(p,data+a-MK_MUSIC_SEGMENT_TABLE,n);}\n'
        suffix = '\nvoid probe(u8 n,const void *p,u32 *out){memcpy(data,p,48);producer_segment=n;MusicSegment();out[0]=(u32)music_cursor[0]|((u32)music_cursor[1]<<8)|((u32)music_cursor[2]<<16);out[1]=(u32)music_cursor[3]|((u32)music_cursor[4]<<8)|((u32)music_cursor[5]<<16);out[2]=read_address;out[3]=read_bytes;}\n'
        with tempfile.TemporaryDirectory(prefix='umk3-segment-storage-') as tmp:
            path = Path(tmp);(path/'probe.c').write_text(prefix+function+suffix)
            cc = shutil.which('cc');self.assertIsNotNone(cc)
            r = subprocess.run([cc,'-shared','-fPIC','-O2',str(path/'probe.c'),'-o',str(path/'probe.so')],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr)
            lib = ctypes.CDLL(str(path/'probe.so'));lib.probe.argtypes=[ctypes.c_uint8,ctypes.c_void_p,ctypes.POINTER(ctypes.c_uint32)]
            packed = b''.join(s['address'].to_bytes(3,'little')+(s['quads']*4).to_bytes(3,'little') for s in meta['segments'])
            for n,s in enumerate(meta['segments']):
                actual = (ctypes.c_uint32*4)();lib.probe(n,packed,actual)
                self.assertEqual(list(actual),[s['address'],s['quads']*4,table['address']+n*6,6])


if __name__ == '__main__':unittest.main()
