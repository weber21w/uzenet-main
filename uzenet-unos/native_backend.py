"""Server-backed UNOS file manager and editor; no guest OS or desktop VM."""
from __future__ import annotations
import hashlib
import os
from pathlib import Path
import re
import secrets
import stat

MAX_FILE=32768
MAX_FILES=64
MAX_TOTAL=1024*1024
NAME=re.compile(r'[A-Za-z0-9][A-Za-z0-9_.-]{0,30}\Z')


class Workspace:
    """One durable flat text workspace per authenticated Room account.

    Filenames cannot select host paths. Reads reject links and special files;
    saves use a private temporary file plus atomic rename and a revision check.
    """
    def __init__(self,root,uid):
        self.path=Path(root)/str(int(uid))
        self.path.mkdir(mode=0o700,parents=True,exist_ok=True)
        if self.path.is_symlink():raise ValueError('invalid workspace')
        self.fd=os.open(self.path,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)

    def close(self):
        if self.fd is not None:os.close(self.fd);self.fd=None

    @staticmethod
    def valid(name):
        if not NAME.fullmatch(name):raise ValueError('Use letters, digits, . _ -')
        return name

    def files(self):
        if self.fd is None:raise ValueError('Workspace is closed')
        result=[]
        for name in os.listdir(self.fd):
            if not NAME.fullmatch(name):continue
            s=os.stat(name,dir_fd=self.fd,follow_symlinks=False)
            if stat.S_ISREG(s.st_mode):result.append((name,s.st_size))
        return sorted(result)

    def read(self,name):
        if self.fd is None:raise ValueError('Workspace is closed')
        fd=os.open(self.valid(name),os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK,dir_fd=self.fd)
        try:
            s=os.fstat(fd)
            if not stat.S_ISREG(s.st_mode) or s.st_size>MAX_FILE:raise ValueError('File exceeds 32 KB text limit')
            data=os.read(fd,MAX_FILE+1)
            if len(data)>MAX_FILE:raise ValueError('File exceeds 32 KB text limit')
        finally:os.close(fd)
        # Exact ASCII round trip; do not silently damage binary/UTF-8 files.
        if any(c not in (9,10,13) and not 32<=c<=126 for c in data):raise ValueError('ASCII text files only')
        return data.decode('ascii').replace('\r\n','\n').replace('\r','\n'),hashlib.sha256(data).digest()

    def save(self,name,text,revision):
        if self.fd is None:raise ValueError('Workspace is closed')
        self.valid(name);data=text.encode('ascii')
        if len(data)>MAX_FILE:raise ValueError('File exceeds 32 KB text limit')
        # Serializes check+rename across simultaneous account/device sessions.
        import fcntl
        fcntl.flock(self.fd,fcntl.LOCK_EX)
        temp=None
        try:
            try:old,current=self.read(name)
            except FileNotFoundError:old=None;current=None
            if current!=revision:raise ValueError('Changed elsewhere: reopen file')
            files=self.files()
            if old is None and len(files)>=MAX_FILES:raise ValueError('Workspace full (64 files)')
            if sum(n for f,n in files if f!=name)+len(data)>MAX_TOTAL:raise ValueError('Workspace full (1 MB)')
            temp='.save-'+secrets.token_hex(12)
            fd=os.open(temp,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600,dir_fd=self.fd)
            try:
                with os.fdopen(fd,'wb') as out:out.write(data);out.flush();os.fsync(out.fileno())
                os.replace(temp,name,src_dir_fd=self.fd,dst_dir_fd=self.fd);temp=None
                os.fsync(self.fd)
            finally:
                if temp is not None:os.unlink(temp,dir_fd=self.fd)
        finally:fcntl.flock(self.fd,fcntl.LOCK_UN)
        return hashlib.sha256(data).digest()


class NativeBackend:
    native=True
    def __init__(self,root,uid,device=None,web_factory=None):
        self.workspace=Workspace(root,uid)
        self.mode='files';self.name='';self.text='';self.revision=None;self.dirty=False
        self.cursor=0;self.top=0;self.left=0;self.file_top=0;self.selected=0
        self.keys=False;self.buttons=0;self.prompt='';self.status='New opens a blank text file'
        self.web_factory=web_factory;self.web=None;self.workspace_mode='files';self.url_value=''
        self.window_rect=None
        self._cells=None
        try:self.refresh()
        except BaseException:self.workspace.close();raise

    def close(self):
        if self.web:self.web.close();self.web=None
        self.workspace.close()
    def tick(self):
        if self.web:
            try:
                if self.web.tick() and self.mode in ('web','url'):self.refresh()
            except RuntimeError:
                self.web.close();self.web=None
                if self.mode in ('web','url'):
                    self.mode='web' if self.window_rect else self.workspace_mode
                    self.status='Browser closed';self.refresh()
    def cells(self):return self._cells

    def set_window(self,rectangle):
        self.window_rect=rectangle
        if self.web and self.mode in ('web','url'):
            self.web.resize(rectangle[2]-2,rectangle[3]-4) if rectangle else self.web.resize(31,15)
        self.refresh()

    def refresh(self):
        if self.mode in ('web','url'):
            self.refresh_web();return
        self.listing=self.workspace.files()
        self.selected=min(self.selected,max(0,len(self.listing)-1))
        cells=[(32,4)]*620  # black foreground, white background
        def put(row,col,text,colors=4):
            for i,c in enumerate(text[:31-col]):cells[row*31+col+i]=(ord(c) if 32<=ord(c)<=126 else ord('?'),colors)
        def bar(row,text,colors=1):
            for x in range(31):cells[row*31+x]=(32,colors)
            put(row,0,text,colors)
        bar(0,'UNOS / SERVER WORKSPACE')
        bar(1,'New Files Save Keys Discard Web',13)
        bar(2,(self.name or '/files')+(' *' if self.dirty else ''),13)
        end=13 if self.keys else 17
        if self.mode=='files':
            put(3,0,'Name                       Size')
            self.file_top=max(0,min(self.file_top,max(0,len(self.listing)-(end-4))))
            if not self.listing:put(5,0,'No files yet. Choose New.')
            for row,(name,size) in enumerate(self.listing[self.file_top:self.file_top+end-4],4):
                index=self.file_top+row-4
                line=f'{name[:24]:24} {size:6}'
                for x in range(31):cells[row*31+x]=(ord(line[x]),1 if index==self.selected else 4)
        elif self.mode=='name':
            put(4,0,'Filename:');put(5,0,self.prompt+'_');put(7,0,'Enter: create   Esc: cancel')
        else:
            before=self.text[:self.cursor];cy=before.count('\n');cx=len(before.rsplit('\n',1)[-1])
            visible=end-4
            self.top=max(0,min(self.top,cy));self.top=max(self.top,cy-visible+1)
            self.left=max(0,min(self.left,cx));self.left=max(self.left,cx-30)
            put(3,0,f'Line {cy+1} Col {cx+1} / {len(self.text)}B')
            lines=self.text.split('\n')
            for y in range(visible):
                if self.top+y<len(lines):put(y+4,0,lines[self.top+y][self.left:self.left+31].replace('\t','>'))
            row=cy-self.top+4;col=cx-self.left
            c=cells[row*31+col][0];cells[row*31+col]=(c,1)
        if self.keys:
            for row in range(13,17):
                for x in range(31):
                    c=32+(row-13)*31+x
                    cells[row*31+x]=(c if c<=126 else 32,13)
        bar(17,'Up Dn Lt Rt Home End Bksp Del',13)
        bar(18,'Open Enter Back   Use Save',13)
        bar(19,self.status)
        self._cells=tuple(cells)

    def refresh_web(self):
        if self.window_rect:
            self.refresh_web_window();return
        cells=[(32,4)]*620
        def bar(row,text,colors=13):
            for x in range(31):cells[row*31+x]=(ord(text[x]) if x<len(text) else 32,colors)
        bar(0,'UNOS WEB / LYNX',1)
        if self.web:cells[2*31:17*31]=self.web.cells()
        bar(1,'URL Back Prev Next Open Keys X')
        bar(17,'PgUp PgDn Home Reload Workspace')
        bar(18,'Enter Bksp Clear     Use URL')
        if self.mode=='url':
            bar(2,'URL to open:')
            bar(3,(self.url_value+'_')[-31:],4)
        if self.keys:
            for row in range(13,17):
                for x in range(31):
                    c=32+(row-13)*31+x;cells[row*31+x]=(c if c<=126 else 32,13)
        bar(19,self.status,1);self._cells=tuple(cells)

    def refresh_web_window(self):
        x,y,w,h=self.window_rect;cols,rows=w-2,h-4
        cells=[(32,0)]*620
        def line(row,text,colors=13):
            for col in range(cols):cells[row*31+x+1+col]=(ord(text[col]) if col<len(text) else 32,colors)
        line(y+1,'URL < ^ v Go Keys')
        source=self.web.cells() if self.web else tuple((32,4) for _ in range(cols*rows))
        if len(source)!=cols*rows:source=tuple((32,4) for _ in range(cols*rows))
        for row in range(rows):cells[(y+2+row)*31+x+1:(y+2+row)*31+x+1+cols]=source[row*cols:(row+1)*cols]
        if self.mode=='url':
            for row in range(rows):line(y+2+row,'',4)
            line(y+2,'URL to open:',4);line(y+3,(self.url_value+'_')[-cols:],4)
        elif not self.web:line(y+2,'Browser closed',4)
        if self.keys:
            count=(95+cols-1)//cols;top=y+h-2-count
            for row in range(count):
                text=''.join(chr(c) if c<=126 else ' ' for c in range(32+row*cols,32+(row+1)*cols))
                line(top+row,text)
        line(y+h-2,'Pg- Pg+ Home Rld')
        self._cells=tuple(cells)

    def web_action(self,name):
        if name=='workspace':self.mode=self.workspace_mode;self.status='Workspace buffer retained';return
        if name=='close':
            if self.web:self.web.close();self.web=None
            self.mode=self.workspace_mode;self.status='Browser closed';return
        if name=='keys':self.keys=not self.keys;return
        if name=='url':self.url_value='';self.mode='url';self.status='Type URL, then Enter';return
        if not self.web:return
        commands={'back':b'\x1b[D','prev':b'\x1b[A','next':b'\x1b[B','open':b'\r',
                  'pgup':b'-','pgdn':b' ','home':b'm','reload':b'\x12'}
        if name in commands:self.web.key(commands[name]);self.status='Lynx: '+name

    def action(self,name):
        if name=='web':
            if self.web_factory is None:self.status='Web browser is not enabled';return
            if not self.web:self.web=self.web_factory()
            if self.mode not in ('web','url'):self.workspace_mode=self.mode if self.mode in ('files','edit') else 'files'
            self.mode='web';self.status='Prev/Next selects; Open follows'
            self.web.resize(self.window_rect[2]-2,self.window_rect[3]-4) if self.window_rect else self.web.resize(31,15)
        elif name=='keys':self.keys=not self.keys
        elif name=='files':
            self.mode='edit' if self.mode=='files' and self.name else 'files'
            self.status=('Editing '+self.name) if self.mode=='edit' else 'Select a file, then Open'
        elif name=='discard':
            self.text='';self.name='';self.revision=None;self.dirty=False;self.cursor=0;self.mode='files';self.status='Unsaved buffer discarded'
        elif name=='new':
            if self.dirty:self.status='Save or Discard changes first'
            else:self.mode='name';self.prompt='';self.status='Type filename, then Enter'
        elif name=='save':
            if not self.name:self.status='Open or create a file first'
            else:
                self.revision=self.workspace.save(self.name,self.text,self.revision)
                self.dirty=False;self.status='Saved '+self.name
        elif name=='open':
            if self.mode=='name':self.key(13);return
            if self.mode!='files' or not self.listing:return
            if self.dirty:self.status='Save or Discard changes first';return
            name=self.listing[self.selected][0];text,revision=self.workspace.read(name)
            self.name,self.text,self.revision=name,text,revision
            self.cursor=self.top=self.left=0;self.dirty=False;self.mode='edit';self.status='Editing '+name

    def move(self,dx=0,dy=0):
        if self.mode=='files':
            self.selected=max(0,min(len(self.listing)-1,self.selected+dy))
            self.file_top=max(0,min(self.selected,self.file_top))
            self.file_top=max(self.file_top,self.selected-(9 if self.keys else 13)+1)
        elif self.mode=='edit':
            if not dy:self.cursor=max(0,min(len(self.text),self.cursor+dx));return
            lines=self.text.split('\n');before=self.text[:self.cursor]
            y=before.count('\n');x=len(before.rsplit('\n',1)[-1]);ny=max(0,min(len(lines)-1,y+dy))
            self.cursor=sum(len(s)+1 for s in lines[:ny])+min(x,len(lines[ny]))

    def key(self,key):
        if self.mode in ('web','url'):
            if key==27:self.web_action('workspace');return
            if key==19:
                if self.mode=='web':self.web_action('url');return
                key=13
            if self.mode=='url':
                if key in (8,127):self.url_value=self.url_value[:-1]
                elif key in (10,13):
                    self.web.go(self.url_value);self.mode='web';self.status='Loading page...'
                elif 32<=key<=126 and len(self.url_value)<1024:self.url_value+=chr(key)
            elif self.web:self.web.key(13 if key==10 else key)
            return
        if key==19:self.action('save');return
        if key==27:self.action('files');return
        if self.mode=='files':
            if key in (10,13):self.action('open')
            return
        if self.mode=='name':
            if key in (8,127):self.prompt=self.prompt[:-1]
            elif key in (10,13):
                name=self.prompt or next((f'note{i:03}.txt' for i in range(1,1000) if f'note{i:03}.txt' not in dict(self.listing)),'note.txt')
                self.workspace.valid(name)
                if name in dict(self.listing):raise ValueError('Name exists: open that file')
                self.name=name;self.text='';self.revision=None;self.cursor=self.top=self.left=0
                self.dirty=True;self.mode='edit';self.status='New file: save to keep it'
            elif 32<=key<=126 and len(self.prompt)<31:self.prompt+=chr(key)
            return
        if key in (8,127):
            if key==8 and self.cursor:self.text=self.text[:self.cursor-1]+self.text[self.cursor:];self.cursor-=1;self.dirty=True
            elif key==127 and self.cursor<len(self.text):self.text=self.text[:self.cursor]+self.text[self.cursor+1:];self.dirty=True
        elif key in (9,10,13) or 32<=key<=126:
            if len(self.text)>=MAX_FILE:raise ValueError('File exceeds 32 KB text limit')
            c='\n' if key in (10,13) else chr(key)
            self.text=self.text[:self.cursor]+c+self.text[self.cursor:];self.cursor+=1;self.dirty=True
        self.status='Unsaved changes' if self.dirty else self.status

    def click(self,x,y):
        col,row=x//8,y//8
        if self.mode in ('web','url'):
            if self.window_rect:
                wx,wy,w,h=self.window_rect;cols=w-2
                col-=wx+1
                if col<0 or col>=cols:return
                if row==wy+1:
                    self.web_action('url' if col<4 else 'back' if col<6 else 'prev' if col<8 else 'next' if col<10 else 'open' if col<13 else 'keys')
                elif row==wy+h-2:self.web_action('pgup' if col<4 else 'pgdn' if col<8 else 'home' if col<13 else 'reload')
                elif self.keys:
                    top=wy+h-2-(95+cols-1)//cols
                    if top<=row<wy+h-2:
                        key=32+(row-top)*cols+col
                        if key<=126:self.key(key)
                return
            if row==1:self.web_action('url' if col<4 else 'back' if col<9 else 'prev' if col<14 else 'next' if col<19 else 'open' if col<24 else 'keys' if col<29 else 'close')
            elif row==17:self.web_action('pgup' if col<5 else 'pgdn' if col<10 else 'home' if col<15 else 'reload' if col<22 else 'workspace')
            elif row==18:
                if col<6:self.key(13)
                elif col<11:self.key(8)
                elif col<17:
                    if self.mode=='url':self.url_value=''
                    elif self.web:self.web.key(21)
            elif self.keys and 13<=row<=16:
                key=32+(row-13)*31+col
                if key<=126:self.key(key)
            return
        if row==1:self.action('new' if col<4 else 'files' if col<10 else 'save' if col<15 else 'keys' if col<20 else 'discard' if col<27 else 'web')
        elif row==17:
            if col<3:self.move(dy=-1)
            elif col<6:self.move(dy=1)
            elif col<9:self.move(dx=-1)
            elif col<12:self.move(dx=1)
            elif col<17:self.cursor-=len(self.text[:self.cursor].rsplit('\n',1)[-1])
            elif col<21:self.cursor+=len(self.text[self.cursor:].split('\n',1)[0])
            elif col<26:self.key(8)
            else:self.key(127)
        elif row==18:
            if col<5:self.action('open')
            elif col<11:self.key(13)
            elif col<18:self.key(8)
        elif self.keys and 13<=row<=16:
            key=32+(row-13)*31+col
            if key<=126:self.key(key)
        elif 4<=row<(13 if self.keys else 17):
            if self.mode=='files':
                index=self.file_top+row-4
                if index<len(self.listing):self.selected=index;self.status='Open '+self.listing[index][0]
            elif self.mode=='edit':
                lines=self.text.split('\n');line=min(len(lines)-1,self.top+row-4)
                self.cursor=sum(len(s)+1 for s in lines[:line])+min(len(lines[line]),self.left+col)

    def input(self,x,y,buttons,key):
        pressed=(buttons&1) and not (self.buttons&1);self.buttons=buttons
        if not pressed and not key:return
        try:
            if pressed:self.click(min(247,x),min(159,y))
            if key:self.key(key)
        except (OSError,ValueError) as e:
            self.status=str(e) if isinstance(e,ValueError) else 'File unavailable or not writable'
        self.refresh()
