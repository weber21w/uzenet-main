from pathlib import Path
import importlib.util,subprocess,tempfile,shutil
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('decoder',ROOT/'tools/decode_serial_dump.py');decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
with tempfile.TemporaryDirectory() as folder:
    work=Path(folder);binary=work/'test'
    names=['disk_initialize','disk_status','disk_read','disk_write','disk_ioctl']
    subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-fsanitize=address,undefined','-DSCREEN_TILES_V=24','-DUNTOOL_SERIAL_DUMP_TEST',*('-D'+n+'=ff_'+n for n in names),'-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),str(ROOT/'tests/serial_dump_files_test.c'),str(ROOT/'serial_dump.c'),str(ROOT/'serial_dump_files.c'),str(ROOT/'serial_dump_disk.c'),str(ROOT/'third_party/fatfs/ff.c'),'-o',str(binary)],check=True)
    for fat,mib in ((16,64),(32,128)):
        image=work/f'fat{fat}.img';capture=work/f'fat{fat}.bin'
        with image.open('wb') as stream:stream.truncate(mib*1024*1024)
        # Standard CI Ubuntu image has dosfstools; no card or mount privileges.
        subprocess.run(['mkfs.fat','-F',str(fat),str(image)],check=True,stdout=subprocess.DEVNULL)
        subprocess.run([str(binary),str(image),str(capture)],check=True)
        blob=capture.read_bytes();result=decoder.decode(blob);assert result['clean_end'] and not result['warnings'],result['warnings']
        assert b''.join(r['data'] for r in result['records'] if r['kind']=='TX')==bytes(i&255 for i in range(1000))
        assert b''.join(r['data'] for r in result['records'] if r['kind']=='RX')==bytes((i^0x55)&255 for i in range(1000))
        assert not any(blob[result['sectors']*512:]),'Unwritten allocation contains stale disk contents'
print('PASS: FAT16 and FAT32 images, real file allocation and exact raw binary streams; no hardware/card writes')
