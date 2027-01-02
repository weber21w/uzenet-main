"""Build the single padded UZE containing all six course application images."""
import hashlib,json,struct,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def build(out=None):
    out=Path(out or ROOT/'build');out.mkdir(parents=True,exist_ok=True)
    variants=[];table=bytearray(512);table[:8]=b'MMCP\x02\x00\x00\x00'
    for course in range(6):
        subprocess.run(['python3','-B',str(ROOT/'tools/build.py'),str(course)],check=True)
        image=(ROOT/f'build/course-{course}/MarbleMadness.uze').read_bytes()[:61952]
        assert len(image)==61952 and image[:6]==b'UZEBOX'
        struct.pack_into('<III',table,16+course*12,561152+course*61952,len(image),zlib.crc32(image))
        variants.append(image)
    subprocess.run(['python3','-B',str(ROOT/'tools/build.py'),'manager'],check=True)
    (out/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
    (out/'gameinfo.properties').write_text('name=Marble Madness Campaign\ndesc=Six-course two-player campaign development\nauthor=Marble Madness port\nyear=2026\nspiram=2\nicon=icon.raw\ndependency=campaign.dat\n')
    command=[str(ROOT/'build/manager/packrom'),str(ROOT/'build/manager/MarbleMadness.hex'),str(out/'MarbleMadness.uze'),str(out/'gameinfo.properties')]
    for pass_index in range(2):
        struct.pack_into('<I',table,508,zlib.crc32(table[:508]))
        payload=(ROOT/'assets/MMASSETS.DAT').read_bytes()+table+b''.join(variants)+b''.join((ROOT/f'assets/course-{c}/sprite_data.bin').read_bytes() for c in range(6))
        assert len(payload)==944640;(out/'campaign.dat').write_bytes(payload)
        subprocess.run(command,cwd=out,check=True,capture_output=True)
        primary=(out/'MarbleMadness.uze').read_bytes()[:61952]
        if not pass_index:struct.pack_into('<III',table,16+6*12,0,61952,zlib.crc32(primary))
        else:assert zlib.crc32(primary)==struct.unpack_from('<I',table,16+6*12+8)[0]
    rom=(out/'MarbleMadness.uze').read_bytes();assert rom[61952:]==payload
    result=dict(built=True,qualified=False,sha256=hashlib.sha256(rom).hexdigest(),bytes=len(rom),single_uze=True,embedded_images=6,manager=json.loads((ROOT/'build/manager/results.json').read_text()),courses=[json.loads((ROOT/f'build/course-{c}/results.json').read_text()) for c in range(6)])
    (out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print('BUILT single campaign UZE',result['bytes'],result['sha256'],flush=True)
    return result
if __name__=='__main__':build()
