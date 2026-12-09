"""Credit-limited ordered graphics stream. Keep v1 tiles for older clients."""
from collections import Counter, deque, OrderedDict
import struct
import time
from desktop import Desktop

STRIDE,HEIGHT,SIZE=62,160,9920
RAW,RLE,FILL,COPY,TEXT=0,1,2,3,4
STREAM=0x86

def rle_encode(data):
    out=bytearray();i=0
    while i<len(data):
        j=i+1
        while j<len(data) and data[j]==data[i] and j-i<128:j+=1
        if j-i>=3:
            out.extend((0x80|(j-i-1),data[i]));i=j;continue
        start=i;i=j
        while i<len(data) and i-start<128:
            j=i+1
            while j<len(data) and data[j]==data[i] and j-i<128:j+=1
            if j-i>=3:break
            if j-start>128:break
            i=j
        out.append(i-start-1);out.extend(data[start:i])
    return bytes(out)

def spans(old,new,known=None):
    result=[]
    for y in range(HEIGHT):
        a=old[y*STRIDE:(y+1)*STRIDE];b=new[y*STRIDE:(y+1)*STRIDE]
        changed=[x for x in range(STRIDE) if a[x]!=b[x] or (known is not None and not known[y*STRIDE+x])]
        if not changed:continue
        # Split distant changes; short unchanged gaps are cheaper than headers.
        groups=[];start=last=changed[0]
        for x in changed[1:]:
            if x-last>6:groups.append((start,last+1));start=x
            last=x
        groups.append((start,last+1))
        for x,end in groups:
            data=bytes(b[x:end]);n=len(data)
            if data==data[:1]*n:
                result.append(bytes((FILL,y,x,n,data[0])))
            else:
                rle=rle_encode(data)
                if len(rle)+1<n:result.append(bytes((RLE,y,x,n,len(rle)))+rle)
                else:result.append(bytes((RAW,y,x,n))+data)
    return result

def apply_command(image,command):
    op=command[0]
    if op==TEXT:
        from native_font import GLYPHS
        _,row,col,colors,count=command[:5]
        for cell,c in enumerate(command[5:]):
            glyph=GLYPHS[c-32]
            for y in range(8):
                pixels=[colors>>2]*8
                for x in range(5):
                    if glyph[x]&(1<<y):pixels[x+1]=colors&3
                start=(row*8+y)*STRIDE+(col+cell)*2
                image[start:start+2]=bytes(sum(pixels[i+j]<<(6-2*j) for j in range(4)) for i in (0,4))
    elif op==COPY:
        _,sx,sy,dx,dy,w,h=command
        rows=[bytes(image[(sy+y)*STRIDE+sx:(sy+y)*STRIDE+sx+w]) for y in range(h)]
        for y,row in enumerate(rows):image[(dy+y)*STRIDE+dx:(dy+y)*STRIDE+dx+w]=row
    else:
        _,y,x,n=command[:4]
        if op==RAW:data=command[4:]
        elif op==FILL:data=command[4:5]*n
        else:
            out=bytearray();p=5
            while p<len(command):
                token=command[p];p+=1;count=(token&127)+1
                if token&128:out.extend(command[p:p+1]*count);p+=1
                else:out.extend(command[p:p+count]);p+=count
            data=out
        assert len(data)==n
        image[y*STRIDE+x:y*STRIDE+x+n]=data

def iter_commands(payload):
    p=0
    while p<len(payload):
        op=payload[p]
        if op==COPY:n=7
        elif op==TEXT:n=5+payload[p+4]
        elif op==FILL:n=5
        elif op==RAW:n=4+payload[p+3]
        elif op==RLE:n=5+payload[p+4]
        else:raise ValueError('unknown graphics opcode')
        if p+n>len(payload):raise ValueError('truncated graphics command')
        yield payload[p:p+n];p+=n

def plan(old,new,known=None):
    plain=spans(old,new,known)
    # Until the first refresh completes, unknown bytes must be transmitted even
    # when their placeholder happens to match. Avoid COPY searches over them.
    if known is not None and not all(known):return plain
    if sum(a!=b for a,b in zip(old,new))<128:return plain
    # Non-uniform 16-byte anchors identify byte-aligned window/scroll moves.
    anchors={};ambiguous=set()
    for y in range(0,HEIGHT,4):
        for x in range(0,STRIDE-15,4):
            key=bytes(old[y*STRIDE+x:y*STRIDE+x+16])
            if len(set(key))<3:continue
            if key in anchors:ambiguous.add(key)
            else:anchors[key]=(x,y)
    for key in ambiguous:anchors.pop(key,None)
    votes=Counter()
    changed_rows=[y for y in range(HEIGHT) if old[y*STRIDE:(y+1)*STRIDE]!=new[y*STRIDE:(y+1)*STRIDE]]
    for y in changed_rows:
        for x in range(STRIDE-15):
            pos=anchors.get(new[y*STRIDE+x:y*STRIDE+x+16])
            if pos and pos!=(x,y):votes[(x-pos[0],y-pos[1])]+=1
    cost=sum(map(len,plain));best=plain
    changed=[i for i in range(SIZE) if old[i]!=new[i]]
    if not changed:return []
    x0=min(i%STRIDE for i in changed);x1=max(i%STRIDE for i in changed)+1
    y0=changed[0]//STRIDE;y1=changed[-1]//STRIDE+1
    for (dx,dy),count in votes.most_common(3):
        if count<2:continue
        left=max(x0,dx,0);right=min(x1,STRIDE+dx,STRIDE)
        top=max(y0,dy,0);bottom=min(y1,HEIGHT+dy,HEIGHT)
        if right<=left or bottom<=top:continue
        copy=bytes((COPY,left-dx,top-dy,left,top,right-left,bottom-top))
        trial=bytearray(old);apply_command(trial,copy)
        rest=spans(trial,new);trialcost=7+sum(map(len,rest))
        if trialcost+16<cost:best=[copy]+rest;cost=trialcost
    return best

class LineDesktop(Desktop):
    def before_input(self):pass
    def __init__(self,backend,source_width=320,wide=False):
        super().__init__(backend)
        self.source_width=source_width;self.wide=wide
        self.frame_ref=None
        self.resync()

    def resync(self):
        self.sent=bytearray(SIZE)
        self.valid=False;self.pending=deque();self.frame_ref=None;self.target=None
        self.known=bytearray(SIZE);self.sent_pan=self.pan;self.pending_pan=None
        self.serial=0;self.ack=0;self.limit=0;self.outstanding=OrderedDict()
        self.tokens=160.;self.clock=time.monotonic();self.retry_at=self.clock
        self.packets=0;self.wire_bytes=0

    def poll(self,body):
        if len(body)!=12:raise ValueError('stream input length')
        ack,slots,pan=struct.unpack_from('<HBB',body,8)
        audio=bool(pan&128);pan&=127
        px,py=(pan&63,5 if pan&64 else 0) if self.wide else (pan&15,pan>>4)
        if px>(self.source_width-248)//8 or py>5 or (self.wide and pan&128) or slots not in (64,128):raise ValueError('stream credits/viewport')
        events=[]
        for i in range(2 if body[7]&128 else 1):
            key,lo,y,flags=body[i*4:i*4+4];x=lo+((flags&1)<<8)+((flags&8)<<6 if self.wide else 0);buttons=(flags>>1)&3
            reserved=(0x70 if i else 0xf0) if self.wide else (0x78 if i else 0xf8)
            if flags&reserved or x>=self.source_width or y>=200:raise ValueError('desktop input')
            if key not in (0,8,9,10,13,27,127) and not (getattr(self.backend,'native',False) and key==19) and not 32<=key<=126:raise ValueError('desktop key')
            events.append((x,y,buttons,key))
        limit=(ack+slots)&65535
        advance=(ack-self.ack)&65535
        if advance>len(self.outstanding):raise ValueError('stream acknowledgement')
        if ((limit-ack)&65535)>128:raise ValueError('stream credits')
        # Cumulative acknowledgement may only advance through issued chunks.
        for _ in range(advance):self.outstanding.popitem(last=False)
        self.ack=ack;self.limit=limit
        self.audio_active=audio
        # Reuse the input validation and panning, without building legacy tiles.
        pan=px*8,py*8
        if pan!=self.pan:
            self.pan=pan;self.frame_ref=None;self.valid=False
            # Keep issued operations in order. prepare() plans against their
            # predicted contents and only commits a pan when its COPY is issued.
        self.before_input()
        for event in events:self.backend.input(*event)
        return 0x83,b''

    def prepare(self):
        frame=self.backend.frame()
        if frame is None:return
        if frame is self.frame_ref:return
        if len(frame)!=self.source_width*200:raise ValueError('backend frame size')
        self.frame_ref=frame
        px,py=self.pan
        packed=bytes((frame[(py+y)*self.source_width+px+x]<<6)|(frame[(py+y)*self.source_width+px+x+1]<<4)|
            (frame[(py+y)*self.source_width+px+x+2]<<2)|frame[(py+y)*self.source_width+px+x+3]
            for y in range(HEIGHT) for x in range(0,248,4))
        if self.valid and packed==self.target:return
        self.pending_pan=None
        if self.pan!=self.sent_pan:
            # Guest coordinates shared by the two viewports already exist in
            # the client framebuffer. Copy those bytes, repairing only exposed,
            # changed or not-yet-known bytes. No new client opcode is required.
            dx=(self.sent_pan[0]-px)//4;dy=self.sent_pan[1]-py
            left=max(0,dx);right=min(STRIDE,STRIDE+dx)
            top=max(0,dy);bottom=min(HEIGHT,HEIGHT+dy)
            full=spans(self.sent,packed,bytearray(SIZE))
            commands=full
            if right>left and bottom>top:
                copy=bytes((COPY,left-dx,top-dy,left,top,right-left,bottom-top))
                trial=bytearray(self.sent);apply_command(trial,copy)
                mask=bytearray(SIZE)
                for y in range(top,bottom):
                    start=y*STRIDE+left;source=(y-dy)*STRIDE+left-dx
                    mask[start:start+right-left]=self.known[source:source+right-left]
                candidate=[copy]+spans(trial,packed,mask)
                if sum(map(len,candidate))+16<sum(map(len,full)):
                    commands=candidate;self.pending_pan=(self.pan,mask)
            if self.pending_pan is None:
                # A uniform/cheap screen may cost less to repaint than to copy.
                # With every byte invalid, changing its logical origin is safe.
                self.sent_pan=self.pan;self.known=bytearray(SIZE)
            self.pending=deque(commands)
        else:self.pending=deque(plan(self.sent,packed,self.known))
        self.target=packed;self.valid=True

    def chunks(self,token,now=None):
        now=time.monotonic() if now is None else now
        self.tokens=min(160.,self.tokens+(now-self.clock)*(10000. if getattr(self,'audio_active',False) else 20000.))
        self.clock=now
        self.prepare()
        result=[]
        while self.pending and ((self.limit-self.serial)&65535) in range(1,129):
            commands=[];size=0
            for command in self.pending:
                if size+len(command)>72:break
                commands.append(command);size+=len(command)
            wire=size+10
            if not commands or wire>self.tokens:break
            self.tokens-=wire;self.serial=(self.serial+1)&65535
            body=b''.join(commands)
            data=struct.pack('<BBHI',1,STREAM,self.serial,token)+body
            self.outstanding[self.serial]=data
            pan_copy=self.pending_pan is not None
            if pan_copy:
                self.sent_pan,self.known=self.pending_pan;self.pending_pan=None
            for command in commands:
                self.pending.popleft();apply_command(self.sent,command)
                if command[0]==COPY:
                    if pan_copy:pan_copy=False  # mask already describes this COPY
                    else:apply_command(self.known,command)
                elif command[0]==TEXT:
                    _,y,x,_,n=command[:5]
                    for row in range(y*8,y*8+8):
                        start=row*STRIDE+x*2;self.known[start:start+n*2]=b'\1'*(n*2)
                else:
                    _,y,x,n=command[:4];start=y*STRIDE+x
                    self.known[start:start+n]=b'\1'*n
            result.append(data);self.packets+=1;self.wire_bytes+=wire
            self.retry_at=now+.75
        # TCP normally preserves every chunk. Repeat only the oldest missing
        # chunk after a stall; never blast an entire window of duplicates.
        if not result and self.outstanding and now>=self.retry_at:
            data=next(iter(self.outstanding.values()));wire=len(data)+2
            if self.tokens>=wire:self.tokens-=wire;result.append(data);self.retry_at=now+.75
        return result
