"""Persistent workspace, editor interactions and native stream regressions."""
from pathlib import Path
import hashlib
import os
import re
import tempfile
from native_backend import NativeBackend, Workspace, MAX_FILE, MAX_TOTAL, MAX_FILES
from native_font import GLYPHS
from native_desktop import NativeDesktop
from line_desktop import apply_command, iter_commands, plan
from server import Service,HEADER


def run():
    font=Path(__file__).resolve().parents[1]/'client-programs/UNOS/gfx/font5x7.inc'
    actual=tuple(tuple(int(v.strip(),16) for v in row.split(',')) for row in re.findall(r'\{([^}]+)\}',font.read_text()))
    assert actual==GLYPHS and GLYPHS[ord('a')-32]!=GLYPHS[ord('A')-32]
    with tempfile.TemporaryDirectory() as directory:
        root=Path(directory)
        b=NativeBackend(root,42)
        def click(x,y):b.input(x,y,1,0);b.input(x,y,0,0)
        def keys(text):
            for c in text:b.input(0,0,0,ord(c))
        click(8,8);assert b.mode=='name'
        keys('hello.c');b.input(0,0,0,13);assert b.mode=='edit' and b.dirty
        keys('int main(void) {\n    return 0;\n}\n')
        before=b.text
        b.input(0,0,0,19);assert not b.dirty
        path=root/'42/hello.c';assert path.read_text()==before and path.stat().st_mode&0o777==0o600
        # Recreate both VM/session and service: files remain, account 43 cannot see them.
        b.close();b=NativeBackend(root,42);assert b.listing==[('hello.c',len(before))]
        b.input(0,0,0,13);assert b.text==before
        other=NativeBackend(root,43);assert other.listing==[];other.close()
        # Simultaneous devices must not silently overwrite another saved revision.
        second=NativeBackend(root,42);second.input(0,0,0,13)
        second.input(0,0,0,ord('x'));second.input(0,0,0,19)
        b.input(0,0,0,ord('y'));b.input(0,0,0,19)
        assert b.dirty and 'Changed elsewhere' in b.status and path.read_text().startswith('x')
        # Leaving/opening/creating never silently drops a dirty edit buffer.
        b.action('files');b.action('new');assert b.mode=='files' and b.dirty
        b.action('open');assert b.dirty and b.text.startswith('y')
        b.key(27);assert b.mode=='edit' and b.dirty and b.text.startswith('y')
        b.action('discard');b.refresh();b.action('open');assert b.text.startswith('x')
        # Mouse navigation, insertion, deletion, multiline vertical/horizontal scrolling.
        b.cursor=0;b.move(dy=1);assert b.text[:b.cursor].count('\n')==1
        b.move(dx=3);cursor=b.cursor;b.key(8);assert b.cursor==cursor-1
        b.key(127);assert len(b.text)==len(before)-1
        b.text='\n'.join('abcdefghijklmnopqrstuvwxyz0123456789' for _ in range(30));b.cursor=len(b.text);b.refresh()
        assert b.top>0 and b.left>0
        b.keys=True;b.refresh();assert b.top>=20
        # Onscreen ASCII keys work with only the joypad pointer.
        b.text='';b.cursor=0;b.input(8,14*8,1,0);b.input(8,14*8,0,0)
        assert b.text=='@'
        # Long edits stop at 32 KB and do not alter existing text.
        b.text='a'*MAX_FILE;b.cursor=MAX_FILE;b.input(0,0,0,ord('b'))
        assert len(b.text)==MAX_FILE and '32 KB' in b.status
        second.close();b.close()
        w=Workspace(root,42)
        for name in ('../escape','/tmp/escape','.hidden','a/b','a\\b','a'*32,''):
            try:w.save(name,'x',None)
            except ValueError:pass
            else:raise AssertionError(name)
        (w.path/'link.txt').symlink_to('/etc/passwd')
        os.mkfifo(w.path/'pipe.txt')
        for name in ('link.txt','pipe.txt'):
            assert name not in dict(w.files())
            try:w.read(name)
            except (OSError,ValueError):pass
            else:raise AssertionError('read link/device')
        (w.path/'binary.txt').write_bytes(b'\xff\x00')
        try:w.read('binary.txt')
        except ValueError:pass
        else:raise AssertionError('read binary')
        # Quotas include existing regular files, with replacement accounted once.
        for i in range(MAX_FILES-len(w.files())):(w.path/f'file{i:02}.txt').write_bytes(b'')
        try:w.save('overflow.txt','x',None)
        except ValueError as e:assert '64 files' in str(e)
        else:raise AssertionError('file count quota')
        revision=w.save('hello.c','updated',hashlib.sha256(path.read_bytes()).digest())
        assert w.read('hello.c')==('updated',revision)
        for name in dict(w.files()):
            if name!='hello.c':(w.path/name).unlink()
        (w.path/'quota.txt').write_bytes(b'x'*MAX_TOTAL)
        try:w.save('hello.c','new',revision)
        except ValueError as e:assert '1 MB' in str(e)
        else:raise AssertionError('byte quota')
        (w.path/'quota.txt').unlink();w.close()
        for operation in (w.files,lambda:w.read('hello.c'),lambda:w.save('hello.c','x',revision)):
            try:operation()
            except ValueError as e:assert 'closed' in str(e)
            else:raise AssertionError('closed workspace used ambient working directory')
        # End-to-end RPC identity, replay, profile scoping and reconnect recovery.
        service=Service(workspace_root=root)
        mac=b'NAT001'
        hello=HEADER.pack(1,10,1,0)+bytes((31,20,2))+mac
        reply=service.handle(42,hello);token=HEADER.unpack_from(reply)[3]
        s=service.sessions[token];assert s.profile=='native'
        assert service.handle(43,HEADER.pack(1,10,2,token)+hello[8:])[8]==2
        assert service.handle(42,HEADER.pack(1,7,2,token)+hello[8:])[8]==2
        b=s.desktop.backend;b.action('open');b.refresh()
        poll=HEADER.pack(1,8,2,token)+bytes((ord('Z'),0,0,0,0,0,0,0,0,0,64,0))
        response=service.handle(42,poll);assert service.handle(42,poll)==response and b.text.count('Z')==1
        # Native updates contain TEXT only; each converges to the predicted image.
        d=s.desktop;image=bytearray(9920);now=d.clock
        def converge():
            nonlocal now
            for step in range(1000):
                now+=.01
                for p in d.chunks(token,now):
                    for c in iter_commands(p[8:]):assert c[0]==4;apply_command(image,c)
                d.ack=d.serial;d.outstanding.clear();d.limit=(d.ack+64)&65535
                if not d.pending and d.valid:return
            raise AssertionError('native stream stalled')
        converge();assert bytes(image)==d.target and all(d.known)
        baseline=d.wire_bytes;old=bytes(image)
        b.input(0,0,0,ord('a'));converge();assert bytes(image)==d.target
        wire=d.wire_bytes-baseline
        bitmap_commands=plan(old,d.target)
        bitmap_wire=0;packet=0
        for command in bitmap_commands:
            if packet+len(command)>72:bitmap_wire+=packet+10;packet=0
            packet+=len(command)
        if packet:bitmap_wire+=packet+10
        assert wire<bitmap_wire,(wire,bitmap_wire)
        print(f'Native typing sample: {wire} wire bytes vs {bitmap_wire} batched line-codec bytes')
        # Unsent intermediate screens are coalesced, preserving issued history.
        for i in range(100):b.input(0,0,0,ord('a')+i%26);d.prepare()
        converge();assert bytes(image)==d.target
        d.resync();image[:]=b'\xa5'*9920;d.limit=64;converge()
        assert bytes(image)==d.target and all(d.known)
        service.close()
    print('PASS: durable native files, account isolation, revision conflicts, no path traversal/links/devices, quotas, editor/onscreen keys, TEXT stream/replay/recovery')


if __name__=='__main__':run()
