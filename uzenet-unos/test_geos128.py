"""Real GEOS 128 desktop, direct headless capture and private input proof."""
from pathlib import Path
import argparse,json,tempfile,time
from geos128_backend import Geos128Backend
from desktop import PALETTE
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--vice',type=Path);ap.add_argument('--binary',type=Path);ap.add_argument('--data',type=Path);ap.add_argument('--image',type=Path,required=True);ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    def ppm(name,p):args.output.joinpath(name+'.ppm').write_bytes(b'P6\n640 200\n255\n'+bytes(c for pixel in p for c in PALETTE[pixel]))
    with tempfile.TemporaryDirectory(prefix='unos-geos-proof-') as root:
        binary=args.binary or args.vice/'src/x128';data=args.data or args.vice/'data'
        guest=Geos128Backend(binary.resolve(),data.resolve(),args.image.resolve(),root)
        def wait(seconds):
            end=time.monotonic()+seconds
            while time.monotonic()<end:guest.frame();time.sleep(.02)
        def click(x,y):
            guest.input(x,y,0,0);wait(.2);guest.input(x,y,1,0);wait(.15);guest.input(x,y,0,0);wait(.5)
        try:
            deadline=time.monotonic()+90
            while time.monotonic()<deadline:
                pixels=guest.frame()
                if pixels:
                    same=sum(pixels[y*640+x]==pixels[y*640+x+1] for y in range(40,120) for x in range(20,520))
                    menu=all(v==0 for v in pixels[40:260]) and all(v==2 for v in pixels[680:900])
                    if same>30000 and pixels.count(2)>20000 and menu and guest.ready:break
                time.sleep(.1)
            else:raise AssertionError('GEOS desktop did not become ready')
            wait(1);before=guest.pixels;ppm('desktop',before)
            click(48,6);opened=guest.pixels;ppm('file-menu',opened)
            changed=sum(a!=b for a,b in zip(before,opened))
            assert changed>500,('File menu did not open',changed,guest.pointer,guest.serial,guest.applied_input)
            assert guest.pointer==(48,6),guest.pointer
            guest.input(48,6,0,27);wait(.5);ppm('keyboard',guest.pixels)
            result=dict(width=640,height=200,mouse_changed_pixels=changed,pointer=guest.pointer,input_sent=guest.serial,input_applied=guest.applied_input,
                keyboard_changed_pixels=sum(a!=b for a,b in zip(opened,guest.pixels)))
            (args.output/'result.json').write_text(json.dumps(result,indent=2)+'\n')
            print(result,flush=True)
            assert guest.applied_input==guest.serial
            assert result['keyboard_changed_pixels']>0,'Native key did not change menu selection'
            print('PASS: real GEOS128 80-column desktop, private input, primary click and native 640x200 capture',flush=True)
        finally:
            guest.log.flush()
            args.output.joinpath('guest.log').write_text((guest.root/'guest.log').read_text())
            guest.close()
if __name__=='__main__':main()
