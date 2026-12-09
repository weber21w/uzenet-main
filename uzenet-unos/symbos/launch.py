"""Private guest bootstrap with sparse, bounded-cache disk copying.

Buffered cp can charge over 100 MiB of dirty page cache to the service cgroup
while cloning the guest disk, killing the sidecar under its 128 MiB limit.
Flush and release cache in small batches before executing the emulator.
"""
import errno
import os
from pathlib import Path
import sys

BLOCK=1024*1024
BATCH=4*BLOCK


def copy_disk(image,destination):
    src=os.open(image,os.O_RDONLY|os.O_CLOEXEC)
    dst=None
    try:
        dst=os.open(destination,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_CLOEXEC,0o600)
        size=os.fstat(src).st_size;offset=0;flushed=0;sparse=True
        os.posix_fadvise(src,0,0,os.POSIX_FADV_RANDOM)
        def flush(end):
            nonlocal flushed
            os.fdatasync(dst)
            os.posix_fadvise(dst,flushed,end-flushed,os.POSIX_FADV_DONTNEED)
            os.posix_fadvise(src,flushed,end-flushed,os.POSIX_FADV_DONTNEED)
            flushed=end
        while offset<size:
            end=size
            if sparse:
                try:
                    offset=os.lseek(src,offset,os.SEEK_DATA)
                    end=min(size,os.lseek(src,offset,os.SEEK_HOLE))
                except OSError as e:
                    if e.errno==errno.ENXIO:break
                    if e.errno not in (errno.EINVAL,errno.ENOTSUP):raise
                    sparse=False
            os.lseek(src,offset,os.SEEK_SET);os.lseek(dst,offset,os.SEEK_SET)
            while offset<end:
                data=os.read(src,min(BLOCK,end-offset))
                if not data:raise OSError('Guest disk changed during copy')
                if data.count(0)==len(data):os.lseek(dst,len(data),os.SEEK_CUR)
                else:
                    view=memoryview(data)
                    while view:
                        n=os.write(dst,view)
                        if not n:raise OSError('Guest disk write stalled')
                        view=view[n:]
                offset+=len(data)
                if offset-flushed>=BATCH:flush(offset)
        os.ftruncate(dst,size);flush(size)
    finally:
        if dst is not None:os.close(dst)
        os.close(src)


if __name__=='__main__':
    image,root,binary=map(Path,sys.argv[1:])
    copy_disk(image,root/'disk.img')
    os.execv(str(binary),[str(binary)])
