"""Native UNOS text commands over the existing acknowledged graphics stream."""
from collections import deque
from line_desktop import LineDesktop, TEXT, SIZE, apply_command


class NativeDesktop(LineDesktop):
    def __init__(self, backend):
        super().__init__(backend, source_width=248)
        self.geometry=None

    def poll(self,body):
        if len(body) not in (12,14):raise ValueError('native input length')
        self.next_geometry=None
        if len(body)==14:
            pos,size=body[12:14];x,y=pos&15,pos>>4;w,h=20+(size&15),10+(size>>4)
            if w>31 or h>16 or y<2 or x+w>31 or y+h>18:raise ValueError('native window geometry')
            self.next_geometry=(x,y,w,h)
        reply=super().poll(body[:12])
        return (reply[0],body[12:14]) if len(body)==14 else reply

    def before_input(self):
        if self.next_geometry!=self.geometry:
            self.geometry=self.next_geometry
            self.backend.set_window(self.geometry)
            # Do not restart stream serials or discard issued packets. The
            # client can clear its backing surface on a geometry commit, so
            # every new cell must be repaired, even if its old pixels matched.
            self.known=bytearray(SIZE);self.frame_ref=None

    def prepare(self):
        cells=self.backend.cells()
        if cells is self.frame_ref:return
        self.frame_ref=cells
        target=bytearray(SIZE)
        commands=[]
        # Compare against issued operations, so captures can safely supersede
        # unsent work while packets are still waiting for client acknowledgement.
        for row in range(20):
            col=0
            while col<31:
                colors=cells[row*31+col][1];start=col;text=bytearray()
                while col<31 and cells[row*31+col][1]==colors:
                    text.append(cells[row*31+col][0]);col+=1
                command=bytes((TEXT,row,start,colors,len(text)))+text
                apply_command(target,command)
                dirty=[]
                for x in range(start,col):
                    if any(self.sent[y*62+x*2:y*62+x*2+2]!=target[y*62+x*2:y*62+x*2+2] or
                           not all(self.known[y*62+x*2:y*62+x*2+2]) for y in range(row*8,row*8+8)):
                        dirty.append(x)
                if dirty:
                    left,right=dirty[0],dirty[-1]+1
                    commands.append(bytes((TEXT,row,left,colors,right-left))+text[left-start:right-start])
        self.pending=deque(commands);self.target=bytes(target);self.valid=True
