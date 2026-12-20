#!/usr/bin/env python3
"""Server-assisted Mode 748 browser over authenticated Room, with optional local TCP."""
from __future__ import annotations
import argparse
from collections import deque, OrderedDict
from concurrent.futures import ThreadPoolExecutor
import io
import json
from pathlib import Path
import secrets
import selectors
import signal
import socket
import textwrap
import time
import unicodedata

from backends import HOME as HOME_URL, backend_factory, home_document
import protocol as p
from connection_log import CompactLog, SessionLog, LoggingUnavailable, CURRENT

CONTENT_ROWS = p.ROWS - 2  # One title and one status row; the rest is page content.

def ascii_text(value):
    text=unicodedata.normalize('NFKD',str(value)).encode('ascii','replace').decode()
    return ''.join(character if 32<=ord(character)<=126 else ' ' for character in text)

class Screen:
    """Diff desired output against commands already issued to this client."""
    def __init__(self):
        self.modes=[7]*p.ROWS;self.lines=[(' '*p.COLS,False)]*p.ROWS
        self.pixels={};self.reset=True;self.palette=True
        self.want_modes=list(self.modes);self.want_lines=list(self.lines);self.want_pixels={}
    def set(self,modes,lines,pixels=None):
        self.want_modes=list(modes)
        self.want_lines=[(ascii_text(text)[:64].ljust(64),bool(inverse)) for text,inverse in lines]
        self.want_pixels=pixels or {}
    def next(self):
        if self.reset:
            self.reset=False;self.modes=[7]*28;self.lines=[(' '*64,False)]*28;self.pixels={}
            return bytes((p.CLEAR,))
        if self.palette:
            self.palette=False;return bytes((p.PALETTE,))+p.PORT_PALETTE
        # Readable text and captions get bandwidth before inline bitmap data.
        for row,want in enumerate(self.want_lines):
            if self.want_modes[row]==7:
                if self.modes[row]!=7:
                    self.modes[row]=7;return bytes((p.ROW_MODE,row,7))
                if self.lines[row]!=want:
                    old,old_inverse=self.lines[row];self.lines[row]=want
                    start,stop=0,p.COLS
                    if old_inverse==want[1]:
                        while old[start]==want[0][start]:start+=1
                        while old[stop-1]==want[0][stop-1]:stop-=1
                    return p.text(row,want[0][start:stop],want[1],start)
        # Upload a newly exposed bitmap before selecting its color row mode.
        for y,want in sorted(self.want_pixels.items()):
            current=self.pixels.get(y,bytes(72))
            for start,(a,b) in enumerate(zip(current,want)):
                if a!=b:
                    stop=min(72,start+64)
                    self.pixels[y]=current[:start]+want[start:stop]+current[stop:]
                    return bytes((p.IMAGE,y,start,stop-start))+want[start:stop]
        for row,mode in enumerate(self.want_modes):
            if self.modes[row]!=mode:
                self.modes[row]=mode
                return bytes((p.ROW_MODE,row,mode))
        for row,want in enumerate(self.want_lines):
            if self.want_modes[row]==7 and self.lines[row]!=want:
                self.lines[row]=want
                return p.text(row,want[0],want[1])
        return None

def encode_image(raw,height=192,top=8):
    from PIL import Image
    Image.MAX_IMAGE_PIXELS=16*1024*1024
    image=Image.open(io.BytesIO(raw));image.load()
    if image.width*image.height>16*1024*1024:raise ValueError('Picture dimensions exceed limit')
    image=image.convert('RGBA')
    # Color pixels are approximately 3:2; stretch raster height to compensate.
    ratio=min(192/image.width,height/(image.height*1.5))
    size=(max(1,round(image.width*ratio)),max(1,round(image.height*ratio*1.5)))
    image=image.resize(size,Image.Resampling.LANCZOS)
    canvas=Image.new('RGB',(192,height),'white')
    canvas.paste(image,((192-size[0])//2,(height-size[1])//2),image)
    palette=Image.new('P',(1,1));palette.putpalette([v for i in range(256) for v in p.RGB_PALETTE[i%8]])
    indexed=canvas.quantize(palette=palette,dither=Image.Dither.FLOYDSTEINBERG)
    values=bytes(index&7 for index in indexed.tobytes())
    return {y+top:p.pack_pixels(values[y*192:(y+1)*192]) for y in range(height)}

class Session:
    def __init__(self,user,mac,token,factory,pool,home,audit=None):
        self.audit=SessionLog(audit,user,mac) if audit else None
        self.user,self.mac,self.token=user,mac,token
        self.last=time.monotonic();self.sequence=None;self.request=self.reply=None
        self.factory,self.pool,self.home=factory,pool,home
        self.backend=None;self.future=None;self.events=deque(maxlen=16)
        self.document=home_document();self.history=[];self.scroll=0;self.selected=0
        self.lines=[];self.actions=[];self.image_rows={};self.inline=OrderedDict();self.document_generation=0
        self.edit=None;self.edit_value='';self.picture=None
        self.status='Connecting browser...';self.screen=Screen();self.closed=False
        self.reflow();self.start('init',home)
    def start(self,op,arg=None):
        if self.future:raise RuntimeError('Browser already busy')
        self.operation=op
        if op!='inline':self.status='Loading...'
        def job():
            if op=='init':self.backend=self.factory();return ('doc',self.backend.load(arg))
            if op=='load':return ('doc',self.backend.load(arg))
            if op=='activate':return ('doc',self.backend.activate(arg))
            if op=='edit':
                item,value,submit=arg
                self.backend.fill(item,value)
                return ('doc',self.backend.submit(item) if submit else self.backend.doc)
            if op=='image':return ('image',(encode_image(self.backend.image(arg)),arg['text']))
            if op=='inline':
                action,generation=arg
                try:pixels=encode_image(self.backend.image(self.actions[action]),height=64,top=0)
                except Exception:pixels=None
                return ('inline',(action,generation,pixels))
        def work():
            token=CURRENT.set(self.audit)
            try:
                if op=='init' and self.audit:self.audit.emit('session.started')
                return job()
            finally:CURRENT.reset(token)
        self.future=self.pool.submit(work);self.render()
    def tick(self):
        if self.future and self.future.done():
            future,self.future=self.future,None
            try:
                kind,result=future.result()
                if self.closed:
                    return
                if kind=='doc':
                    if result['url']!=self.document['url']:self.screen.reset=True
                    self.document_generation+=1;self.inline.clear()
                    self.document=result;self.scroll=self.selected=0;self.picture=None;self.edit=None;self.reflow()
                elif kind=='inline':
                    action,generation,pixels=result
                    if generation==self.document_generation:
                        self.inline[action]=pixels;self.inline.move_to_end(action)
                        while len(self.inline)>16:self.inline.popitem(last=False)
                else:self.picture=result
                if kind!='inline':self.status=self.backend.name
            except Exception as exc:self.status='Error: '+ascii_text(exc)[:120]
            self.render()
        if not self.future and self.events:
            event,arg=self.events.popleft();self.event(event,arg)
        if not self.future and not self.events and not self.edit and not self.picture:
            for index in range(self.scroll,min(len(self.lines),self.scroll+CONTENT_ROWS)):
                if index in self.image_rows:
                    action,_=self.image_rows[index]
                    if action not in self.inline:
                        self.start('inline',(action,self.document_generation));break
    def reflow(self):
        self.lines=[];self.actions=[];self.image_rows={}
        for block in self.document['blocks'][:2048]:
            text=ascii_text(block.get('text','')).strip();action=None
            if block['kind'] in ('link','image','input','button'):
                action=len(self.actions);self.actions.append(block)
                if block['kind']=='image':text='Picture: '+text
                if block['kind']=='input':text+=': '+('********' if block.get('inputType')=='password' else ascii_text(block.get('value','')))
                text='[%d] '%(action+1)+text
            for line in textwrap.wrap(text,64,replace_whitespace=True,drop_whitespace=True) or ['']:
                self.lines.append((line,action))
            if block['kind']=='image':
                for offset in range(8):
                    self.image_rows[len(self.lines)]=(action,offset)
                    self.lines.append(('',action))
            self.lines.append(('',None))
        self.render()
    def render(self):
        modes=[7]*28;lines=[('',False) for _ in range(28)];pixels={}
        lines[0]=(ascii_text(self.document.get('title') or self.document['url']),True)
        if self.picture and not self.edit:
            pixels,caption=self.picture
            for row in range(1,25):modes[row]=5
            lines[25]=(ascii_text(caption),False);lines[26]=('B: return to page    A: close picture',False)
        elif self.edit:
            lines[2]=('Enter URL:' if self.edit=='url' else 'Edit selected field:',False)
            display=self.edit_value if self.edit=='url' or self.edit.get('inputType')!='password' else '*'*len(self.edit_value)
            for i,line in enumerate(textwrap.wrap(display,64)[-18:]):lines[4+i]=(line,False)
            lines[25]=('SELECT:keyboard  arrows:choose  A:type  B:delete',False)
            lines[26]=('START:open URL  X:cancel' if self.edit=='url' else 'START:save field  X:cancel',False)
        else:
            for row,(text,action) in enumerate(self.lines[self.scroll:self.scroll+CONTENT_ROWS],1):
                lines[row]=(text,action is not None and action==self.selected)
                image=self.image_rows.get(self.scroll+row-1)
                if image:
                    image_action,offset=image;preview=self.inline.get(image_action)
                    if preview:
                        modes[row]=5
                        for y in range(8):pixels[row*8+y]=preview[offset*8+y]
                    elif offset==0:lines[row]=('[Picture unavailable - open to retry]' if image_action in self.inline else '[Loading inline picture...]',False)
        lines[27]=(self.status,False);self.screen.set(modes,lines,pixels)
    def event(self,event,arg):
        if event==p.NONE:return
        if event==p.KEY:
            if 32<=arg<=126:event=p.TYPE
            else:
                event={8:p.BACKSPACE,6:p.BACKSPACE,9:p.NEXT,11:p.PAGE_UP,12:p.PAGE_DOWN,
                       13:p.SUBMIT if self.edit else p.ACTIVATE,27:p.BACK,26:p.UP,
                       28:p.DOWN,29:p.PREV,30:p.NEXT,31:p.URL}.get(arg,p.NONE)
            if event==p.NONE:return
        if self.future:
            # URL entry and typing do not use Chromium. Keep them responsive
            # while a lazy thumbnail is being prepared; navigation itself
            # remains serialized with the backend operation.
            local=self.operation=='inline' and (event==p.URL or self.edit and not self.events and event in (p.TYPE,p.BACKSPACE,p.BACK))
            if not local:
                if len(self.events)>=16:return False
                self.events.append((event,arg));return True
            if event==p.URL:self.events.clear()
        if event in (p.POINTER,p.CLICK):
            row=arg>>6
            if self.picture:
                if event==p.CLICK:self.picture=None
                self.render();return
            if self.edit:return
            index=self.scroll+row-1
            if not 1<=row<=CONTENT_ROWS or index>=len(self.lines):return
            action=self.lines[index][1]
            if action is None:return
            self.selected=action
            if event==p.POINTER:self.render();return
            event=p.ACTIVATE
        if self.edit:
            if event==p.TYPE and 32<=arg<=126 and len(self.edit_value)<1024:self.edit_value+=chr(arg)
            elif event==p.BACKSPACE:self.edit_value=self.edit_value[:-1]
            elif event==p.BACK:self.edit=None
            elif event in (p.SUBMIT,p.ACTIVATE):
                target,value=self.edit,self.edit_value;self.edit=None
                if target=='url':
                    value=value.strip()
                    if '://' not in value:value='https://'+value
                    self.history.append(self.document['url']);self.start('load',value)
                else:self.start('edit',(target,value,False))
            self.render();return
        if self.picture and event in (p.BACK,p.ACTIVATE,p.TOGGLE_IMAGE):self.picture=None;self.render();return
        if event in (p.UP,p.DOWN,p.PAGE_UP,p.PAGE_DOWN):
            step={p.UP:-1,p.DOWN:1,p.PAGE_UP:-CONTENT_ROWS,p.PAGE_DOWN:CONTENT_ROWS}[event]
            self.scroll=max(0,min(max(0,len(self.lines)-CONTENT_ROWS),self.scroll+step))
        elif event in (p.NEXT,p.PREV) and self.actions:
            self.selected=(self.selected+(1 if event==p.NEXT else -1))%len(self.actions)
            positions=[i for i,(_,action) in enumerate(self.lines) if action==self.selected]
            if positions and not self.scroll<=positions[0]<self.scroll+CONTENT_ROWS:self.scroll=positions[0]
        elif event in (p.ACTIVATE,p.TOGGLE_IMAGE) and self.actions:
            item=self.actions[self.selected]
            if item['kind']=='image':self.start('image',item)
            elif item['kind']=='input':self.edit=item;self.edit_value=item.get('value','')
            else:self.history.append(self.document['url']);self.start('activate',item)
        elif event==p.BACK:
            if self.history:self.start('load',self.history.pop())
        elif event==p.RELOAD:self.start('load',self.document['url'])
        elif event==p.HOME:self.start('load',self.home)
        elif event==p.URL:self.edit='url';self.edit_value=''
        self.render()
    def close(self):
        if self.closed:return
        self.closed=True
        def cleanup(_=None):
            try:
                if self.backend:self.backend.close()
            finally:
                if self.audit:
                    try:self.audit.emit('session.closed')
                    except LoggingUnavailable:pass
        if self.future:self.future.add_done_callback(cleanup)
        else:cleanup()

class Service:
    def __init__(self,factory=None,max_sessions=4,idle=300,home=HOME_URL,audit=None):
        self.audit=audit
        self.factory=factory or backend_factory();self.max_sessions=max_sessions;self.idle=idle;self.home=home
        self.sessions={};self.pool=ThreadPoolExecutor(max_workers=max_sessions,thread_name_prefix='uze-browser')
    def tick(self):
        now=time.monotonic()
        for key,s in list(self.sessions.items()):
            if now-s.last>self.idle:s.close();del self.sessions[key]
            else:s.tick()
    def handle(self,user,data):
        self.tick()
        if not 0<user<65535 or not 8<=len(data)<=p.MAX_REQUEST:return None
        version,kind,seq,token=p.HEADER.unpack_from(data)
        if version!=p.VERSION:return None
        error=lambda code:p.header(p.ERROR,seq,token,bytes((code,)))
        if kind==p.HELLO:
            if len(data)!=14:return error(1)
            mac=data[8:];key=(user,mac);s=self.sessions.get(key)
            if s and s.request==data:return s.reply
            if not s:
                if len(self.sessions)>=self.max_sessions:return error(3)
                s=Session(user,mac,secrets.randbelow(0xFFFFFFFE)+1,self.factory,self.pool,self.home,self.audit);self.sessions[key]=s
            elif token not in (0,s.token):return error(2)
            else:s.screen=Screen()
            reply=p.header(p.SESSION,seq,s.token,mac)
        elif kind==p.POLL:
            if len(data)!=11 or data[8]>p.CLICK:return error(1)
            s=next((session for (uid,_),session in self.sessions.items() if uid==user and session.token==token),None)
            if not s:return error(2)
            if s.sequence==seq:return s.reply if s.request==data else error(4)
            if s.sequence is not None and seq!=((s.sequence+1)&65535):return error(4)
            event,arg=data[8],int.from_bytes(data[9:11],'little')
            if event in (p.POINTER,p.CLICK) and arg>=64*28:return error(1)
            if event==p.KEY and arg not in (6,8,9,11,12,13,26,27,28,29,30,31) and not 32<=arg<=126:return error(1)
            if event==p.TYPE and not 32<=arg<=126:return error(1)
            # A full input queue withholds credit. Retrying this same request
            # after a browser job finishes preserves every accepted key.
            if s.event(event,arg) is False:return None
            command=s.screen.next()
            reply=p.header(p.COMMAND if command else p.IDLE,seq,s.token,command or b'')
        else:return error(1)
        s.sequence,s.request,s.reply,s.last=seq,data,reply,time.monotonic()
        return reply
    def close(self):
        for session in self.sessions.values():session.close()
        self.pool.shutdown(wait=True,cancel_futures=True)

def tcp_run(service,port):
    listener=socket.socket();listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    listener.bind(('127.0.0.1',port));listener.listen(8);listener.setblocking(False)
    print('Mode 748 browser listening on 127.0.0.1:%d'%listener.getsockname()[1],flush=True);clients={}
    with selectors.DefaultSelector() as select:
        select.register(listener,selectors.EVENT_READ)
        try:
            while True:
                service.tick()
                for key,events in select.select(.01):
                    sock=key.fileobj
                    if sock is listener:
                        conn,_=listener.accept();conn.setblocking(False);clients[conn]=[bytearray(),bytearray()]
                        select.register(conn,selectors.EVENT_READ);continue
                    rx,tx=clients[sock]
                    try:
                        if events&selectors.EVENT_WRITE:n=sock.send(tx);del tx[:n]
                        if events&selectors.EVENT_READ:
                            data=sock.recv(4096)
                            if not data:raise ConnectionError()
                            rx.extend(data)
                        while rx and len(rx)>=1+rx[0]:
                            size=rx[0]
                            if size<8 or size>p.MAX_REQUEST:raise ConnectionError('Invalid packet length')
                            data=bytes(rx[1:1+size]);del rx[:1+size];reply=service.handle(1,data)
                            if reply:tx.extend(bytes((len(reply),))+reply)
                        if len(tx)>4096:raise ConnectionError('Client stalled')
                        select.modify(sock,selectors.EVENT_READ|(selectors.EVENT_WRITE if tx else 0))
                    except (OSError,ConnectionError):select.unregister(sock);clients.pop(sock,None);sock.close()
        finally:
            for sock in clients:sock.close()
            listener.close()

def room_run(service,path):
    """Use the browser channel of Room's trusted UNIX stream.

    Room owns authentication and permission checks. The envelope UID is never
    accepted from a console payload; Service scopes all sessions by that UID.
    Reconnects replace only transport buffers, preserving sessions and cached
    replies so a console can safely retry an in-flight request.
    """
    delay=1
    while True:
        sock=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
        try:
            sock.connect(path);sock.setblocking(False);delay=1;rx=bytearray();tx=bytearray()
            with selectors.DefaultSelector() as select:
                select.register(sock,selectors.EVENT_READ)
                while True:
                    service.tick();select.modify(sock,selectors.EVENT_READ|(selectors.EVENT_WRITE if tx else 0))
                    for _,events in select.select(.01):
                        if events&selectors.EVENT_WRITE:n=sock.send(tx);del tx[:n]
                        if events&selectors.EVENT_READ:
                            data=sock.recv(4096)
                            if not data:raise ConnectionError('Room closed')
                            rx.extend(data)
                    while len(rx)>=5:
                        user,tunnel,size=p.ENVELOPE.unpack_from(rx)
                        if size>4096:raise ConnectionError('Oversized Room envelope')
                        if len(rx)<size+5:break
                        data=bytes(rx[5:5+size]);del rx[:5+size]
                        if tunnel!=p.TUNNEL or not 0<user<65535:continue
                        reply=service.handle(user,data)
                        if reply:tx.extend(p.ENVELOPE.pack(user,tunnel,len(reply))+reply)
                        if len(tx)>65536:raise ConnectionError('Room output stalled')
        except (OSError,ConnectionError):time.sleep(delay);delay=min(30,delay*2)
        finally:sock.close()

def arguments(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--backend',choices=('auto','chromium','static'),default='auto')
    parser.add_argument('--chromium',help='Optional Chromium executable path');parser.add_argument('--home',default=HOME_URL)
    parser.add_argument('--max-sessions',type=int,default=4);parser.add_argument('--idle',type=int,default=300)
    parser.add_argument('--allow-loopback',action='store_true',help='Local HTTP test fixtures only')
    parser.add_argument('--log-config',type=Path,default=Path('/etc/uzenet/browser-log.json'))
    transport=parser.add_mutually_exclusive_group()
    transport.add_argument('--tcp',type=int,metavar='PORT',help='Explicit localhost-only development listener; no Room authentication')
    transport.add_argument('--room-socket',default='/run/uzenet/room.sock',help='Authenticated Room service socket (default: /run/uzenet/room.sock)')
    args=parser.parse_args(argv)
    if not 1<=args.max_sessions<=16 or args.idle<10:parser.error('Invalid session limits')
    if args.tcp is not None and not 0<=args.tcp<=65535:parser.error('TCP port must be 0..65535')
    return args

def main():
    args=arguments()
    settings={'directory':'/var/lib/uzenet-web/connections','max_bytes':64*1024*1024,'retention_days':60}
    if args.log_config.exists():
        configured=json.loads(args.log_config.read_text())
        if set(configured)-set(settings):raise ValueError('Unknown connection log setting')
        settings.update(configured)
    if not Path(settings['directory']).is_absolute():raise ValueError('Connection log directory must be absolute')
    audit=CompactLog(settings['directory'],settings['max_bytes'],settings['retention_days'])
    service=Service(backend_factory(args.backend,args.allow_loopback,args.chromium),args.max_sessions,args.idle,args.home,audit)
    signal.signal(signal.SIGTERM,lambda *_:(_ for _ in ()).throw(SystemExit(0)))
    try:
        if args.tcp is not None:tcp_run(service,args.tcp)
        else:room_run(service,args.room_socket)
    except KeyboardInterrupt:pass
    finally:
        try:service.close()
        finally:audit.close()

if __name__=='__main__':main()
