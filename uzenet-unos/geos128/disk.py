"""Install the UNOS input driver into a private D81 copy; never modify a template."""
from pathlib import Path
def install_driver(path,driver):
    data=bytearray(Path(path).read_bytes())
    if len(data)!=819200 or len(driver)!=384:raise ValueError('GEOS D81/driver size')
    def sector(t,s):
        if not 1<=t<=80 or not 0<=s<40:raise ValueError('D81 link bounds')
        return ((t-1)*40+s)*256
    t,s=40,3;seen=set();entry=None
    while t:
        if (t,s) in seen:raise ValueError('D81 directory loop')
        seen.add((t,s));offset=sector(t,s);block=data[offset:offset+256]
        for i in range(8):
            e=block[i*32:i*32+32]
            if e[2]&7 and e[5:21].rstrip(b'\xa0')==b'128 JOYSTICK':entry=e;break
        if entry is not None:break
        t,s=block[:2]
    if entry is None:raise ValueError('GEOS 128 JOYSTICK driver not found')
    t,s=entry[3:5];seen=set();locations=[]
    while t:
        if (t,s) in seen:raise ValueError('D81 file loop')
        seen.add((t,s));offset=sector(t,s);nt,ns=data[offset:offset+2]
        n=254 if nt else ns-1
        locations.extend(range(offset+2,offset+2+n));t,s=nt,ns
    original=bytes(data[i] for i in locations)
    if len(original)<384 or original[:1]!=b'\x4c':raise ValueError('Unexpected GEOS driver layout')
    for i,b in zip(locations,driver):data[i]=b
    Path(path).write_bytes(data)
