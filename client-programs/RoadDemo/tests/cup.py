"""A whole cup played by script: a launch, wheelspin, perfect shifts, the ghost,
the table between races. usage: cup.py OUT_DIR"""
import sys, os, re, math
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import emu
O = os.path.abspath(sys.argv[1]) + '/'; os.makedirs(O, exist_ok=True)
t=open(os.path.join(HERE, '..', 'data', 'track.inc')).read()
line=[(int(a),int(b)) for a,b in re.findall(r'\{(-?\d+),(\d+)\}',re.search(r'ai_line\[TRACK_LEN\]\[2\] PROGMEM = \{(.*)\};',t).group(1))]
head=list(map(int,re.search(r'road_head\[TRACK_LEN\] PROGMEM = \{([^}]*)\}',t).group(1).split(','))); N=len(line)
e=emu.Emu(port=26301)
r1=lambda n:e.rd(n)[0]
def tap(b,n=8): e.hold(b,3); e.run(n)
def cars(): v=e.rd('cars',96); return [v[k*24:k*24+24] for k in range(4)]
def bits(v): return dict(spd=v[8],lap=v[20],grip=v[21]&7,acc=v[21]>>3&7,man=v[21]>>6&1,top=v[22]&7,gear=v[22]>>3&3,burst=v[23]&31,spin=v[23]>>5&1,dmg=v[23]>>6)
def launch(lo,hi):
    while r1('race_state')==0:
        rt=r1('race_timer'); g=r1('grid_rev'); go=r1('go_at')
        if rt>=go-6 : b=''        # let go just before(the test knows when)
        else: b='B' if g<(lo+hi)//2 else ''
        e.hold(b,1); e.run(1)
    print('  revs at go',r1('grid_rev')); e.run(7); e.hold('B',5000); e.run(10)
def race(manual,laps=4,shots=None,maxf=6000):
    n=0; per=0; ghost=0; seen=set(); dm=0
    while n<maxf:
        v=cars()[0]; q=bits(v); x=v[2]|v[3]<<8; y=v[4]|v[5]<<8; slip=v[10]-256 if v[10]>127 else v[10]
        if v[17]&128 or q['lap']>laps: break
        seg=(y>>3)%N; look=(seg+3)%N; dh=(head[look]-head[seg]+128)%256-128
        aim=math.atan2(-(512-line[look][0]-x),24)*128/math.pi+dh/2; err=(aim-(v[6]-slip)+128)%256-128
        b=('B' if q['spd']<line[look][1]+8 else '')+('+RIGHT' if err>3 else '+LEFT' if err<-3 else '')
        if manual and n%3==0:
            if q['gear']<3 and q['spd']>=(21,40,61)[q['gear']]: b+='+R'
            elif q['gear'] and q['spd']<(0,14,32,50)[q['gear']]: b+='+L'
        e.hold(b.strip('+'),2); e.run(2); n+=1
        q2=bits(cars()[0])
        if q2['burst']>12 and not q2['spin'] and 'p' not in seen and q2['gear']: seen.add('p'); e.run(1); e.shot(O+'perfect.png')
        per+=q2['burst']>q['burst']
        g=r1('gh_on'); ghost+=g
        if g and shots:
            gy=e.w16('gh_y')/4; d=(gy-y+N*4)%(N*8)-N*4
            if 16<d<48 and 'g' not in seen: seen.add('g'); e.shot(O+'ghost.png')
            if 64<d<100 and 'g2' not in seen: seen.add('g2'); e.shot(O+'ghost2.png')
    print('  race',n,'perfect',per,'ghost pictures',ghost,'lap',q['lap'],'dmg',[bits(c)['dmg'] for c in cars()],'gh_time',e.w16('gh_time'),'len',e.w16('gh_len'))
try:
    e.run(300); e.shot(O+'menu.png'); print('spi ram',r1('gh_ok')); tap('Y',12); print('mode',r1('mode'),'cup',r1('cup'))
    tap('DOWN');tap('DOWN');tap('DOWN');tap('RIGHT')
    for rnd in range(4):
        e.shot(O+'setup%d.png'%rnd); tap('B',6); print('round',r1('cup'),'mode',r1('mode'),'setups',[ (lambda q:(q['grip'],q['acc'],q['top'],q['man']))(bits(c)) for c in cars()])
        if rnd==0:
            e.run(150); launch(128,191); e.shot(O+'launch.png')
        elif rnd==1:
            e.run(150); launch(230,255); e.shot(O+'spin.png'); print('  ',bits(cars()[0]))
        else: launch(0,0)
        race(True,4,rnd<2)
        print('  places',e.rd('finish_place',4),'times',[ (lambda v:v[0]|v[1]<<8)(e.rd('race_time',2,2*k)) for k in range(4)])
        e.run(200); e.shot(O+'fin%d.png'%rnd); tap('START',12); print('  mode',r1('mode'),'pts',e.rd('cup_pts',4),'extra',r1('cup_extra')); e.shot(O+'table%d.png'%rnd); tap('B',12)
    print('after cup mode',r1('mode'),'cup',r1('cup'),'set',e.rd('rec',4,7),'over',e.w16('overruns'),'plain',e.w16('plain_rows'),'ring',e.w16('buf_used_max'))
    bss=e.sym['__bss_end']; ram=[]
    for a in range(bss,0x1000,128): ram+=e.c('READ_MEM SRAM %d %d'%(a,min(128,0x1000-a)))['values']
    print('stack spare',next((i for i,v in enumerate(ram) if v!=0xA5),len(ram)))
finally: e.close()
