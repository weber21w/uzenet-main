"""Compare codecs on captured guest frames; wire sizes, not hardware latency."""
from pathlib import Path
import argparse,json
from collections import Counter
from PIL import Image
from desktop import Desktop,PALETTE
from line_desktop import LineDesktop,iter_commands
class Backend:
    pixels=None
    def frame(self):return self.pixels
    def input(self,*args):pass
def pixels(path):
    im=Image.open(path).convert('RGB')
    assert im.size==(320,200)
    data=tuple(im.get_flattened_data() if hasattr(im,'get_flattened_data') else im.getdata())
    lookup={c:min(range(4),key=lambda i:sum((c[j]-PALETTE[i][j])**2 for j in range(3))) for c in set(data)}
    return bytes(lookup[c] for c in data)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--frames',type=Path,required=True);ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();backend=Backend();old=Desktop(backend);new=LineDesktop(backend);new.clock=0;new.limit=128
    clock=0;results=[]
    for scene in ('desktop','typed','dragged','scrolling','final'):
        backend.pixels=pixels(args.frames/(scene+'-4color.png'))
        legacy_bytes=legacy_packets=legacy_writes=0
        while True:
            kind,body=old.update()
            if kind==0x83:break
            legacy_packets+=1;legacy_bytes+=len(body)+10;legacy_writes+=body[0]*8
        size=packets=writes=0;ops=Counter()
        for _ in range(20000):
            clock+=.004;batch=new.chunks(1,clock)
            for packet in batch:
                packets+=1;size+=len(packet)+2
                for command in iter_commands(packet[8:]):
                    ops[command[0]]+=1;writes+=command[6] if command[0]==3 else 1
            new.ack=new.serial;new.limit=(new.serial+128)&65535;new.outstanding.clear()
            if not new.pending:break
        assert new.sent==new.target
        results.append(dict(scene=scene,old_wire_bytes=legacy_bytes,new_wire_bytes=size,
            old_packets=legacy_packets,new_packets=packets,old_framebuffer_writes=legacy_writes,
            new_framebuffer_writes=writes,op_counts=dict(ops)))
    args.output.write_text(json.dumps(results,indent=2)+'\n')
    for row in results:print(json.dumps(row))
if __name__=='__main__':main()
