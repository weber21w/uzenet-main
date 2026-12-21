"""Lossless byte RLE for the existing packed-pixel story pages.

0..127: copy control+1 literal bytes. 128..255: repeat the next byte
(control&127)+3 times. Decode stops at the exact declared output size.
"""
def encode(data):
    out=bytearray();p=0;n=len(data)
    while p<n:
        q=p+1
        while q<n and q-p<130 and data[q]==data[p]:q+=1
        if q-p>=3:
            out.extend((128+q-p-3,data[p]));p=q
        else:
            start=p;p=q
            while p<n and p-start<128:
                q=p+1
                while q<n and q-p<3 and data[q]==data[p]:q+=1
                if q-p>=3:break
                p=min(q,start+128)
            out.append(p-start-1);out.extend(data[start:p])
    return bytes(out)

def decode(data,size):
    out=bytearray();p=0
    while len(out)<size:
        if p>=len(data):raise ValueError('Truncated scene stream')
        control=data[p];p+=1
        if control<128:
            count=control+1
            if p+count>len(data):raise ValueError('Truncated scene literal')
            out.extend(data[p:p+count]);p+=count
        else:
            count=(control&127)+3
            if p>=len(data):raise ValueError('Truncated scene run')
            out.extend(bytes([data[p]])*count);p+=1
        if len(out)>size:raise ValueError('Scene output overrun')
    return bytes(out),p

def pages(archive,case):
    size=case['pages']*25600;at=case['disk_offset']
    if 'graphics_compressed_bytes' not in case:return archive[at:at+size]
    result,used=decode(archive[at:at+case['graphics_compressed_bytes']],size)
    assert used==case['graphics_compressed_bytes']
    return result
