"""Compare build 5 with viewport reuse, using real guest captures and v1 ops."""
from pathlib import Path
import argparse,importlib.util,json,struct
from collections import Counter
from bench_stream_codec import Backend,pixels
from line_desktop import LineDesktop,iter_commands,apply_command

def measure(codec,frame):
    backend=Backend();backend.pixels=frame;sender=codec(backend)
    sender.clock=0;sender.limit=64;clock=0;image=bytearray(b'\xa5'*9920);results=[]
    for name,px,py in (('initial',0,0),('horizontal',9,0),('vertical',9,5),('diagonal',0,0),('reverse',9,5)):
        body=bytes(8)+struct.pack('<HBB',sender.serial,64,(py<<4)|px)
        sender.poll(body);total=count=0;ops=Counter()
        for _ in range(20000):
            clock+=.004
            for packet in sender.chunks(1,clock):
                total+=len(packet)+2;count+=1
                for command in iter_commands(packet[8:]):ops[command[0]]+=1;apply_command(image,command)
            sender.poll(bytes(8)+struct.pack('<HBB',sender.serial,64,(py<<4)|px))
            if not sender.pending:break
        else:raise AssertionError('stream did not converge')
        assert image==sender.target
        results.append(dict(scene=name,wire_bytes=total,packets=count,operations=dict(ops)))
    return results

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--frames',type=Path,required=True)
    ap.add_argument('--baseline',type=Path,required=True);ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();spec=importlib.util.spec_from_file_location('baseline',args.baseline)
    old=importlib.util.module_from_spec(spec);spec.loader.exec_module(old)
    results=[]
    for scene in ('desktop','typed','dragged','scrolling'):
        frame=pixels(args.frames/(scene+'-4color.png'))
        a=measure(old.LineDesktop,frame);b=measure(LineDesktop,frame)
        results.append(dict(capture=scene,before=a,after=b))
        print(scene,[(x['scene'],x['wire_bytes'],y['wire_bytes']) for x,y in zip(a,b)])
    args.output.write_text(json.dumps(results,indent=2)+'\n')
if __name__=='__main__':main()
