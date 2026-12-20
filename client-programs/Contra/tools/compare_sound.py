"""Drive the translated NES sound driver with the sounds the original game started
during a Base 1 run and compare its whole state and every sound chip write."""
import argparse
import bisect
import compare_base as B, recompile as R
R.incbin('"assets/audio_data/sound_02.bin"')
FILES=sorted((v[0]-0x10-0x4000+0x8000,k.split('/')[-1][:-4]) for k,v in R.incbin.__defaults__[0].items() if 'audio_data' in k)
POINTERS=[(a,a+6) for a in (*range(0x12,0x18),*range(0x66,0x6c))]   # low byte, high byte
def ours(sym,state):
    """rewrite NES sound addresses as the addresses of the same bytes in flash"""
    s=bytearray(state)
    for lo,hi in POINTERS:
        a=s[lo]|s[hi]<<8;k=bisect.bisect(FILES,(a,'~'))-1
        if a and k>=0:
            b=sym.get('D_'+FILES[k][1]);b=0 if b is None else b+a-FILES[k][0]
            s[lo],s[hi]=b&255,b>>8
    return bytes(s)
def main():
    q=argparse.ArgumentParser();q.add_argument('--fields',type=int,default=7000);q.add_argument('--seed',type=int,default=2);q.add_argument('--weapon',type=lambda v:int(v,16),default=0x13);a=q.parse_args()
    c=B.Core();plan,states,worst=B.play(c,B.start(),a.fields,a.seed,a.weapon)
    B.capture(plan,sound=True)
    events=[l.split() for l in (B.D/'sound.txt').read_text().splitlines()]
    m=c.mem;base=c.sym['nes_sound'];port=c.sym['host_port'];log=c.sym['host_log'];queue=c.sym['base_sounds']
    first=next(k for k,e in enumerate(events) if e[0]=='S');st=ours(c.sym,bytes.fromhex(events[first][4]))
    for k,v in enumerate(st):m[base+k]=v
    m[log]=0;bad=[];mine_w=[];theirs=[];worst=0;kinds={};sounds={};writes=0
    def drain():
        n=m[log];mine_w.extend((m[port+k],m[port+k+1]) for k in range(0,n,2));m[log]=0
    for k in range(first,len(events)):
        e=events[k]
        if e[0]=='W':
            if int(e[2])not in range(0x10,0x14):theirs.append((int(e[2]),int(e[3])));writes+=1
        elif e[0]=='P':
            sounds[int(e[2])]=sounds.get(int(e[2]),0)+1
            if e[3]!='1':
                # only sounds started by the game; the driver starts its own
                c[0x194]=alive;m[c.sym['base_sound_tail']]=0;m[c.sym['base_sound_head']]=1;m[queue]=int(e[2]);m[c.sym['nes_025']]=pause
                worst=max(worst,c.call('SoundReset',int(e[2])));drain()
        else:
            mine=bytes(m[base+j] for j in range(0x84));nes=ours(c.sym,bytes.fromhex(e[4]))
            d=[hex(0x100+j) for j in range(0x84) if mine[j]!=nes[j] and j not in(0x22,)]
            w=mine_w!=theirs
            if d or w:
                bad.append((e[1],d,mine_w[:8],theirs[:8]))
                for j,v in enumerate(nes):m[base+j]=v
            mine_w.clear();theirs.clear()
            pause=int(e[2]);alive=int(e[3]);m[c.sym['nes_025']]=pause;c[0x194]=alive
            m[c.sym['base_sound_tail']]=m[c.sym['base_sound_head']]
            worst=max(worst,c.call('SoundTick'));drain()
    print('driver calls',sum(e[0]=='S' for e in events),'sounds',{hex(k):v for k,v in sorted(sounds.items())},'chip writes',writes)
    print('calls that differ',len(bad),'max cycles',worst)
    for b in bad[:10]:print('  ',b)
if __name__=='__main__':main()
