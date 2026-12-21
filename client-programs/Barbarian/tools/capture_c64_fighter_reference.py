"""Capture original C64 attract-mode poses in a private, disposable VICE run."""
from pathlib import Path
import socket,subprocess,struct,time,sys
from PIL import Image,ImageDraw
from c64_reference import Monitor
R=Path(__file__).resolve().parents[1];O=R/'build/c64-fighter-comparison';O.mkdir(exist_ok=True)
exe=Path('C:/Users/lwebe/Desktop/GTK3VICE-3.8-win64/bin/x64sc.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
args=[str(exe),'-default','-console','-binarymonitor','-binarymonitoraddress',f'ip4://127.0.0.1:{port}',
      '-warp','+sound','-autostartprgmode','1','-autostart',str(R/'build/c64/barbarian-i.prg')]
with (O/'vice.log').open('wb') as log:
    proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=log,stderr=log,startupinfo=startup,cwd=exe.parent)
    try:
        for _ in range(150):
            try:sock=socket.create_connection(('127.0.0.1',port),timeout=1);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError('VICE exited')
                time.sleep(.1)
        sock.settimeout(20);m=Monitor(sock);m.command(0x81);m.resume(4)
        assert m.memory(0xc148,0xc151)==bytes.fromhex('a9102c01dcd0034cc6c1')
        # Skip the same crack-intro wait as c64_reference.py, in RAM only.
        m.command(2,struct.pack('<BHHBH',0,0xc14d,0xc14e,0,0)+b'\xea\xea');m.resume(2)
        images=[]
        for i in range(20):
            m.resume(.035)
            path=O/f'c64-{i:02}.png';m.screenshot(path)
            images.append(Image.open(path).convert('RGB').crop((144,50,464,250)))
        sheet=Image.new('RGB',(1280,5*224),'#151922');d=ImageDraw.Draw(sheet)
        for i,im in enumerate(images):
            x=(i%4)*320;y=(i//4)*224;sheet.paste(im,(x,y+20));d.text((x+8,y+3),str(i),fill='white')
        sheet.save(O/'c64-contact.png')
        m.command(0xbb);sock.close()
    finally:
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=10)
print(O/'c64-contact.png')
