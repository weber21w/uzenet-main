"""Bounded-memory HTTPS downloads of an explicitly staged updater catalog."""
from pathlib import Path
import re
import struct

def serve_updater(root: Path, name: str, environ: dict, start_response, meta_map: dict | None = None):
    def error(status, extra=()):
        start_response(status, [('Content-Length','0'),('Cache-Control','no-store'),*extra]);return []
    if name!='catalog.rum' and not re.fullmatch(r'[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}',name):
        return error('404 Not Found')
    root=root.resolve()
    try:
        catalog_path=root/'catalog.rum'
        if catalog_path.resolve().parent!=root:return error('404 Not Found')
        with catalog_path.open('rb') as f:catalog=f.read(32779)
        if len(catalog)<10 or catalog[:8]!=b'RUCAT3\0\0':return error('503 Service Unavailable')
        count=struct.unpack_from('<H',catalog,8)[0]
        if count>512 or len(catalog)!=10+count*64:return error('503 Service Unavailable')
        entries={}
        patched=bytearray(catalog) if (name=='catalog.rum' and meta_map) else None
        for i in range(count):
            r=catalog[10+i*64:74+i*64]
            filename=r[22:35].split(b'\0',1)[0].decode('ascii')
            if not re.fullmatch(r'[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}',filename) or filename in entries or r[34]:return error('503 Service Unavailable')
            entries[filename]=struct.unpack_from('<I',r,16)[0]
            if patched is not None:
                rid=r[0:8].split(b'\0',1)[0].decode('ascii','ignore').strip().upper()
                mval=meta_map.get(rid)
                if mval is None:mval=meta_map.get(filename.upper())
                if mval is not None:patched[10+i*64+21]=mval&0xFF
        if name!='catalog.rum' and name not in entries:return error('404 Not Found')
        path=root/name
        if path.resolve().parent!=root:return error('404 Not Found')
        f=path.open('rb')
        size=f.seek(0,2)
        expected=len(catalog) if name=='catalog.rum' else entries[name]
        if size!=expected or size<1:f.close();return error('503 Service Unavailable')
    except (OSError,UnicodeError):return error('404 Not Found')
    begin,end=0,size-1;status='200 OK'
    requested=environ.get('HTTP_RANGE','')
    if requested:
        m=re.fullmatch(r'bytes=([0-9]{0,20})-([0-9]{0,20})',requested)
        if not m or not any(m.groups()):
            f.close();return error('416 Range Not Satisfiable',[('Content-Range',f'bytes */{size}')])
        left,right=m.groups()
        if left:begin=int(left);end=min(int(right),size-1) if right else size-1
        else:begin=max(0,size-int(right));end=size-1
        if begin>end or begin>=size:
            f.close();return error('416 Range Not Satisfiable',[('Content-Range',f'bytes */{size}')])
        status='206 Partial Content'
    length=end-begin+1
    headers=[('Content-Type','application/octet-stream'),('Content-Length',str(length)),
        ('Accept-Ranges','bytes'),('Cache-Control','no-store'),('X-Content-Type-Options','nosniff'),
        ('Content-Disposition',f'attachment; filename="{name}"')]
    if requested:headers.append(('Content-Range',f'bytes {begin}-{end}/{size}'))
    start_response(status,headers)
    if environ.get('REQUEST_METHOD')=='HEAD':f.close();return []
    if patched is not None:
        f.close()
        return [bytes(patched[begin:end+1])]
    f.seek(begin)
    def chunks():
        remaining=length
        try:
            while remaining:
                block=f.read(min(65536,remaining))
                if not block:raise OSError('published file changed during download')
                remaining-=len(block);yield block
        finally:f.close()
    return chunks()
