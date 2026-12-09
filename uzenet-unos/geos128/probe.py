"""Boot the real C128 headless guest, saving private visual proof and statistics."""
from pathlib import Path
import argparse,json,os,shutil,signal,struct,subprocess,time
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--vice',type=Path,required=True)
    ap.add_argument('--image',type=Path,required=True);ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--seconds',type=int,default=45);ap.add_argument('--full',action='store_true');args=ap.parse_args()
    root=args.output.resolve();root.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(args.image,root/'disk.d81');(root/'disk.d81').chmod(0o600)
    env=dict(os.environ,UNOS_FRAME=str(root/'frame.bin'),UNOS_INPUT=str(root/'input.sock'),UNOS_VIDEO='vdc')
    if args.full:env['UNOS_FULL_FRAME']='1'
    command=[str(args.vice/'src/x128'),'-default','-directory',str(args.vice/'data'),'-logfile',str(root/'vice.log'),
        '+sound','-80col','-VDC64KB','-drive8type','1581','-autostart',str(root/'disk.d81')]
    start=time.monotonic();samples=[]
    with (root/'console.log').open('w') as log:
        process=subprocess.Popen(command,env=env,cwd=root,stdin=subprocess.DEVNULL,stdout=log,stderr=log,start_new_session=True)
        try:
            for i in range(args.seconds):
                time.sleep(1)
                if process.poll() is not None:raise RuntimeError('x128 exited: '+str(process.returncode)+'; '+(root/'console.log').read_text()[-4000:])
                frame=root/'frame.bin'
                if not frame.exists():print('Waiting for capture',i,flush=True);continue
                data=frame.read_bytes();magic,serial,w,h,mx,my,flags=struct.unpack_from('<4sIHHHHI',data)
                assert magic==b'UGV1' and len(data)==1044+w*h
                palette=struct.unpack_from('<256I',data,20)
                rgb=bytes(c for p in data[1044:] for c in ((palette[p]>>16)&255,(palette[p]>>8)&255,palette[p]&255))
                (root/'screen.ppm').write_bytes(f'P6\n{w} {h}\n255\n'.encode()+rgb)
                row=dict(second=i+1,frame=serial,width=w,height=h,colors=len(set(data[1044:])))
                samples.append(row)
                if i%5==0:print(row,flush=True)
                if i in (4,14,29):shutil.copyfile(root/'screen.ppm',root/f'screen-{i+1}.ppm')
            assert samples,'No framebuffer captured'
            (root/'result.json').write_text(json.dumps(dict(command=command,elapsed=time.monotonic()-start,samples=samples),indent=2)+'\n')
        finally:
            os.killpg(process.pid,signal.SIGTERM)
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:os.killpg(process.pid,signal.SIGKILL);process.wait()
if __name__=='__main__':main()
