"""Compare actual native pose IDs/facing across the compact picture ABI."""
import argparse,json,struct,sys,hashlib
from pathlib import Path
from avr_spi_address import read_address
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';OLD=ROOT/'build/after-signed-projectiles'
parser=argparse.ArgumentParser();parser.add_argument('--candidate',type=Path);options=parser.parse_args()
if options.candidate:OUT=options.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda p,e:(OLD if p=='old' else OUT)/('MK'+e)
class CPU(avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
    def sp(self):return int.from_bytes(self.mem[0x5d:0x5f],'little')
    def setsp(self,v):self.mem[0x5d:0x5f]=(v&65535).to_bytes(2,'little')
    def push(self,v):a=self.sp();self.mem[a]=v;self.setsp(a-1)
    def pop(self):a=self.sp()+1;self.setsp(a);return self.mem[a]
    def before_step(self):
        # Unlike the small scanout model, C getters allocate real stack locals
        # with RCALL .+0. Model the unified hardware stack, not a value list.
        while True:
            if self.pc==self.sym['Read']:
                a=read_address(self,self.sym);dst=self.word(20);n=self.word(18)
                assert 0<n<=32 and a+n<=len(self.bank),(a,n,'invalid native picture table read')
                self.mem[dst:dst+n]=self.bank[a:a+n];self.pop();self.pop();self.pc=self.calls.pop();continue
            size,op,arg,target=self.code[self.pc];nextpc=self.pc+size
            if op=='push':self.push(self.r[int(arg[1:])]);self.pc=nextpc;self.cycles+=2
            elif op=='pop':self.r[int(arg[1:])]=self.pop();self.pc=nextpc;self.cycles+=2
            elif op in ('call','rcall'):
                self.push((nextpc//2)&255);self.push((nextpc//2)>>8)
                if target!=nextpc:self.calls.append(nextpc)
                self.pc=target;self.cycles+=4 if op=='call' else 3
            elif op=='ret':
                if not self.calls:return True
                self.pop();self.pop();self.pc=self.calls.pop();self.cycles+=4
            else:return False

def load(p,path):
    c=CPU(p);c.sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
    c.asset_path=path
    c.sym['throw_saved_face']=c.sym['walk_cache']+151
    b=(path/'MK.bin').read_bytes();c.flash[:len(b)]=b;c.bank=(path/'MK.DAT').read_bytes();return c
old=load('old',OLD);new=load('new',OUT)
def put(c,name,index,v,size=1):
    a=c.sym[name]+index*size;c.mem[a:a+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
def call(c,f,p,current,state):
    # Clear foreground globals, including each getter's cache, but preserve IO.
    c.mem[256:4096]=bytes(3840);
    from check_model_rules import seed
    seed(c,c.sym,c.asset_path)
    c.mem[0x5d:0x5f]=bytes([255,16]);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=0
    put(c,'mk_round_winner',0,255)
    for q in (0,1):put(c,'mk_fighter',q,f)
    if 'fighter_flags' in c.sym:
        for q in (0,1):put(c,'fighter_flags',q,int.from_bytes(c.flash[c.sym['fighter_flag_table']+(f-1)*2:][:2],'little'),2)
    for name,index,v,size in state:put(c,name,index,v,size)
    c.r[24]=p;c.r[22]=current
    if c is old:
        c.r[20:22]=[0,17];c.r[18:20]=[1,17];c.r[16:18]=[2,17]
        c.run(c.sym['PsxFrameId'],-1)
        return c.word(24)|(c.mem[0x1102]<<15)
    c.run(c.sym['PsxPictureAt'],-1)
    return c.word(24) if picture_abi(c)==2 else c.word(22)
def picture_abi(c):return c.sym.get('mk_picture_abi_bytes',4 if 'mk_psx_frame' in c.sym else 2)
count=0;groups={}
def case(group,f,p,current,values):
    global count
    a=call(old,f,p,current,values);b=call(new,f,p,current,values)
    assert a==b,(group,f,p,current,values,a,b)
    count+=1;groups[group]=groups.get(group,0)+1
for f in (1,2,3,5):
 for p in (0,1):
  for face in (0,1):
   for current in (0,1):
    def check(g,*v):case(g,f,p,current,[('attack_facing',p,face,1),*v])
    for age in (0,1,4,32):check('idle',('mk_idle_age',p,age,1),('native_walk_saved',p,17|(face<<15),2))
    for state in (1,2,3,5,6,7,8,9):
     for age in (0,1,8,255):check('ground',('mk_stance',p,state,1),('mk_movement_step',p,age,1),('mk_movement_tick',p,face,1),('native_walk_saved',p,17|(face<<15),2))
    for action,kind in ((1,0),(1,1),(2,2),(2,3),(5,4),(16,5),(7,6),(7,7),(1,8),(2,9),(6,10),(7,11),(13,12)):
     if action==13 and f!=1:continue
     for age in (0,1,6,18):check('normal',('mk_action',p,action,1),('mk_strike_kind',p,kind,1),('mk_action_tick',p,age,1))
    check('frozen',('mk_action',p,14,1),('frozen_pose',p,17,2))
    for kind in (1,5,15,33,50,51,56,58):
     # PsxReactionAnimation reads the resident descriptor's animation byte.
     check('reaction',('mk_reaction',p,kind,1),('react_pose',p,17,2),('react_rule',p*8+7,28,1))
    for id in (17,0xfff,0x800):
     for collision in (17,0xfff,0x800):check('controlled',('mk_action',p,12,1),('prop_rule',p*8+7,26,1),('prop_frame',p*8,id,2),('prop_frame',p*8+7,collision,2),('prop_saved',p,17,2))
    for action in (8,9):
     for direction in (-24,0,24):
      for age in (0,1,7,16,25):check('air-strike',('mk_action',p,action,1),('jump_dx',p,direction,1),('mk_action_tick',p,age,1),('air_saved',p,17,2))
    for kind in ((0,12,16) if f==5 else (0,)):
     for age in (0,1,12,28,52):check('cast',('mk_action',p,11,1),('mk_strike_kind',p,kind,1),('mk_action_tick',p,age,1),('prop_frame',p*8,17,2),('prop_frame',p*8+7,17,2))
    for direction in (-24,0,24):
     for age in (0,1,3,6,39,40,43):check('jump',('mk_native_jump',p,1,1),('jump_dx',p,direction,1),('mk_movement_step',p,age,1),('mk_jump_fields',p,40,1),('native_jump_saved',p,17,2))
    for tick in (0,1,7,24):check('run',('mk_running',p,1,1),('mk_run_tick',p,tick,1),('native_walk_saved',p,17|(face<<15),2))
    for motion in (1,2):
     for tick in (0,1,5,31):check('walk',('mk_motion',p,motion,1),('mk_walk_tick',p,tick,1),('native_walk_saved',p,17|(face<<15),2))
    for state in (2,6,7):
     for step in (0,1,255):check('victory',('mk_round_state',0,state,1),('mk_round_winner',0,p,1),('mk_ending_step',p,step,1))
    for id in (17,0x8011):check('combo',('mk_action',p,19,1),('mk_combo_pose',p,id,2),('mk_combo_node',p,0,1),('mk_action_tick',p,7,1))
    for flags in (0,32,64):
     for id in (17,0x8011,0xffff):
      check('paired-victim',('mk_throw_owner',0,2-p,1),('mk_action',p,17,1),('throw_frame',1,id,2),('throw_edge',0,flags,1),('throw_saved',0,19,2),('throw_saved_face',0,face,1))
      check('paired',('mk_throw_owner',0,p+1,1),('mk_action',p,10,1),('throw_frame',0,id,2),('throw_edge',0,flags,1),('throw_saved',0,19,2),('throw_saved_face',0,face,1))
r=dict(passed=True,uze_sha256=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest(),reference_uze_sha256=hashlib.sha256((OLD/'UMK3.UZE').read_bytes()).hexdigest(),cases=count,groups=groups,picture_abi_bytes=picture_abi(new),compared_fields='actual native pose ID and horizontal facing; animation/frame debug labels retired')
(OUT/'picture-abi-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
