"""Check every packaged page and the actual linked flash/SRAM ABI."""
from pathlib import Path
import argparse,binascii,hashlib,json,struct,subprocess,re
from check import ROOT,TC

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--midi',action='store_true');parser.add_argument('--network',action='store_true');parser.add_argument('--pipeline',action='store_true');args=parser.parse_args()
    if args.pipeline:args.network=True
    prefix_name='.resident-network-pipeline-map' if args.pipeline else ('.resident-network-map' if args.network else '.resident-prototype-map')
    if args.midi:prefix_name='.resident-midi-network-pipeline-map'
    database=0x800e24 if args.network else 0x800e10
    if args.midi:database=0x800e16
    slot=0x1400 if args.midi else 0x2000
    audio_service='ProcessMusic' if args.midi else 'MbAdpcmVsyncService'
    def symbols(m):
        nm=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'{prefix_name}{m}/resident.elf'],text=True)
        return {n:int(a,16) for a,t,n in re.findall(r'^([0-9a-fA-F]+)\s+(\w)\s+(\S+)$',nm,re.M)}
    out=ROOT/('build/resident-network-pipeline' if args.pipeline else ('build/resident-network' if args.network else 'build/resident-allmaps'))
    if args.midi:out=ROOT/'build/resident-midi-network-pipeline'
    filename='MGABMBER.UZE' if args.midi else 'MGABMB4X.UZE'
    report=json.loads((out/'build-report.json').read_text())
    package=(out/filename).read_bytes()
    assert hashlib.sha256(package).hexdigest()==report['package_sha256']
    assert len(report['maps'])==(30 if args.midi else 29)
    assert struct.unpack_from('<I',package,405)[0]==len(package)-61952
    original=(ROOT/'default'/filename).read_bytes()
    assert hashlib.sha256(original).hexdigest()==report['source_release_sha256']
    if report.get('music_cache_updated'):
        assert args.midi and report['intro_rebuilt']
        music=(ROOT/'data/MUSIC.DAT').read_bytes()
        at=30*61952
        assert package[at:at+72*512]==music.ljust(72*512,b'\0')
        assert package[at+72*512:len(original)]==original[at+72*512:]
        title=(ROOT/'.resident-midi-title/MBINTRO.UZE').read_bytes()
        assert hashlib.sha256(title).hexdigest()==report['title_sha256']
        assert package[512:61952]==title.ljust(61952,b'\xff')[512:61952]
    else:
        assert package[30*61952:len(original)]==original[30*61952:]
    prefix=None;rows=[]
    for m in range(30 if args.midi else 29):
        sy=symbols(m)
        binary=(ROOT/f'{prefix_name}{m}/resident.bin').read_bytes()
        program=binary.ljust(61440,b'\xff')
        if prefix is None:prefix=program[:slot]
        assert program[:slot]==prefix
        at=(m+1)*61952
        if args.midi and m==0:at=report['arena0_sector']*512
        if args.midi and m==29:at=61952
        assert package[at:at+6]==b'UZEBOX'
        assert package[at+512:at+61952]==program
        assert struct.unpack_from('<I',package,at+8)[0]==61440
        meta=package[(report['metadata_first_sector']+m)*512:][:512]
        assert meta[:8]==b'MBR1'+bytes([m,240,slot//256,1])
        assert struct.unpack_from('<H',meta,510)[0]==binascii.crc_hqx(meta[:510],0xffff)
        if args.midi and report.get('sprite_banks'):
            source,count,fmt,crc,size=struct.unpack_from('<HBBHH',meta,8)
            assert fmt==1 and 1<=count<=15 and 0<size<=count*512
            assert source>=report['metadata_first_sector']+30
            bank=package[source*512:(source+count)*512]
            assert len(bank)==count*512 and binascii.crc_hqx(bank,0xffff)==crc
            expected=(ROOT/f'{prefix_name}{m}/sprites.bin').read_bytes()
            assert bank==expected.ljust(count*512,b'\0') and size==len(expected)
            assert 'GameSprites' not in sy and sy['MbReadSpriteTile']<slot
        for page in range(240):
            assert struct.unpack_from('<H',meta,16+page*2)[0]==binascii.crc_hqx(program[page*256:page*256+256],0xffff)
        fields=struct.unpack_from('<7HBB',program,slot+8)
        assert fields==tuple(sy[n]&65535 for n in ['__data_start','__data_end','__data_load_start','__bss_start','__bss_end'])+(sy['VideoModeVsync']//2,sy[audio_service]//2,m,1)
        assert sy['__resident_flash_end']<=slot
        assert sy['__resident_bss_start']==0x800100
        assert sy['__resident_bss_end']<=sy['__data_start']==database
        assert sy['__data_end']==sy['__bss_start']<=sy['__bss_end']<=0x801040
        assert sy['__data_load_end']<=61440
        for n in ['__wrap_VideoModeVsync','__wrap_'+audio_service,'RestoreBackground','MbResidentHandoff','MbResidentErrorWaiting']:
            assert sy[n]<slot,(m,n)
        if m in (2,9,27):assert slot<=sy['MaskTileRows']<61440
        if m in (4,7):assert slot<=sy['BlitSprite']<61440
        rows.append({'map':m,'program_bytes':len(binary),'free_program_bytes':61440-len(binary),'SRAM_stack_reserve':0x801100-sy['__bss_end']})
    for name,digest in report['source_sha256'].items():
        assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==digest,name
    (out/'layout-verification.json').write_text(json.dumps({'passed':True,'page_CRCs_checked':len(rows)*240,'all_6960_page_CRCs_checked':True,'all_resident_prefixes_identical':True,'all_slot_headers_and_SRAM_bounds_checked':True,'maps':rows},indent=2)+'\n')
    print(f'PASS {len(rows)} linked layouts, {len(rows)*240} page CRCs, resident identity, slot/SRAM bounds, map-specific helpers, one-file packaging')

if __name__=='__main__':main()
