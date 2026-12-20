from pathlib import Path
import shutil
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
d=r/'default/match-screenshots/emulator'
shutil.copytree('/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator',d,dirs_exist_ok=True)
p=d/'main.c';s=p.read_text();a=s.index('boole mainui_capture_screenshot_bmp(');b=s.index('\nboole ',a+10);chunk=s[a:b]
chunk=chunk.replace('guicore_getpixbufsize(&w, &h);','w=320U;h=270U;').replace('uint32 c = src[x];','uint32 c = guicore_get_source_pixel(x,h-1U-y);').replace('c >> pixfmt.bsh','c >> 0').replace('c >> pixfmt.gsh','c >> 8').replace('c >> pixfmt.rsh','c >> 16')
s=s[:a]+chunk+s[b:];p.write_text(s)
p=r/'default/capture_match.py';s=p.read_text().replace("emulator=S/'build/network-stack/emulator/cuzebox'", "emulator=D/'emulator/cuzebox'").replace("a.command('RESUME');time.sleep(.12);a.command('PAUSE')", "a.frames(2)");p.write_text(s)
