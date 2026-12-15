"""Native completed-redraw tracing, with separate fixed-step counter samples."""
import collections,json,re,subprocess

def summarize(counts):
    fields=[i for i,c in enumerate(counts) for _ in range(c)]
    gaps=[b-a for a,b in zip(fields,fields[1:])]
    window=[sum(counts[i:i+60]) for i in range(max(0,len(counts)-59))]
    return {'sampled_video_frames':len(counts),'completed_redraws':sum(counts),
        'redraws_per_second':round((len(fields)-1)*60/(fields[-1]-fields[0]),3) if len(fields)>1 and fields[-1]>fields[0] else None,
        'minimum_one_second_fps':min(window) if window else None,
        'frames_without_redraw':counts.count(0),'longest_redraw_gap_frames':max(gaps,default=0),
        'gap_histogram':dict(sorted(collections.Counter(gaps).items()))}
class PerfCapture:
    def __init__(self,api,root,base,offsets):
        self.api=api;self.base=base;self.offsets=offsets
        self.tick=self.cmd('READ_SYMBOL MgTick')['addr'];start=self.cmd('READ_SYMBOL Display')['addr']*2
        d=subprocess.check_output(['avr-objdump','-d','--start-address='+str(start),'--stop-address='+str(start+128),str(root/'build/MiniGolf.elf')],text=True)
        self.complete=int(re.search(r'^\s*([0-9a-f]+):.*\bret\b',d,re.M).group(1),16)//2
        self.vsync=self.cmd('READ_SYMBOL vsync_counter')['addr']
        self.cmd('PROFILE ON')
    def cmd(self,text):
        r=self.api.command(text);assert r.get('ok'),(text,r);return r
    def frame(self):return int.from_bytes(bytes(self.cmd(f'READ_MEM SRAM {self.vsync} 2')['values']),'little')
    def ticks(self):return self.cmd(f'READ_PROFILE {self.tick} 1')['samples'][0]['hits']
    def start(self,path):
        self.path=path.resolve();self.cmd('LOGICAL CLEAR');self.cmd(f'LOGICAL CONFIG {self.tick} {self.complete} 1 20000000 0')
        for address,size in [(self.vsync,2),(self.base+self.offsets['state'],2),(self.base+self.offsets['cam'],4),(self.base+self.offsets['chatEditing'],1)]:self.cmd(f'LOGICAL RANGE SRAM {address} {size}')
        self.cmd('LOGICAL INPUT 0 1000000');self.begin=self.frame();self.begin_ticks=self.ticks();self.cmd('LOGICAL START 0')
    def stop(self):
        self.cmd('LOGICAL STOP');end=self.frame();updates=self.ticks()-self.begin_ticks
        self.cmd('LOGICAL EXPORT '+str(self.path));rows=[json.loads(s) for s in self.path.read_text().splitlines()][1:]
        span=(end-self.begin)&65535;counts=[0]*max(0,span-1);motion=[]
        for row in rows:
            data=bytes.fromhex(row['hex']);field=(int.from_bytes(data[:2],'little')-self.begin)&65535
            state=int.from_bytes(data[2:4],'little');assert data[8]==1,'chat input closed during capture'
            if 0<field<span:counts[field-1]+=1
            if state==8:motion.append(field)
        result={'all':summarize(counts),'video_frames':span,'game_updates':updates,'game_updates_per_second':round(updates*60/span,3),'trace':self.path.name}
        if len(motion)>1:
            moving=[0]*(motion[-1]-motion[0]+1)
            for field in motion:moving[field-motion[0]]+=1
            result['moving']=summarize(moving)
        else:result['moving']=None
        return result
