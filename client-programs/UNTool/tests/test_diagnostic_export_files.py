"""Real FAT16/32 diagnostic report creation; no card or OS mounts."""
from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as folder:
    work=Path(folder);binary=work/'test'
    names=['disk_initialize','disk_status','disk_read','disk_write','disk_ioctl']
    subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-fsanitize=address,undefined',*('-D'+n+'=ff_'+n for n in names),'-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),*(str(ROOT/n) for n in ['tests/diagnostic_export_test.c','diagnostic_ui.c','diagnostic_export.c','serial_dump_disk.c','third_party/fatfs/ff.c']),'-Wl,--gc-sections','-o',str(binary)],check=True)
    for fat,mib in ((16,64),(32,128)):
        for mode in ('empty','existing'):
            image=work/f'fat{fat}-{mode}.img'
            with image.open('wb') as stream:stream.truncate(mib*1024*1024)
            subprocess.run(['mkfs.fat','-F',str(fat),str(image)],check=True,stdout=subprocess.DEVNULL)
            subprocess.run([str(binary),str(image),mode],check=True)
print('PASS: FAT16/32 diagnostic creation without a supplied template')
