"""Explicit screen-layout fixtures for the native world-space debug ABI.

Older combat cases describe a convenient 160-pixel screen layout. Translate
those placements here, while assertions about movement use full native world
coordinates. Camera fixtures shift the layout too; gameplay never rebases it.
All actual SRAM reads/writes remain correctly typed. Native-world cases bypass
this helper entirely and test signed raw fields against MKINIT/MKBKGD rules.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir

class Scene:
    def __init__(self,api,symbols):
        self.api=api;self.symbols=symbols
        self.stages=json.loads((asset_dir()/'world.json').read_text())['stages']
    def raw(self,name,count):return self.api.memory('SRAM',self.symbols[name],count)
    def store(self,name,values):
        # A manual subtype edit stands in for StartAction's cache reset.
        # Actual controller-driven gameplay initializes the same cache in C.
        if name=='mk_strike_kind' and 'cast_rule' in self.symbols:
            old=self.raw(name,2)
            for p,v in enumerate(values):
                if p<2 and v!=old[p]:
                    self.api.command(f'WRITE_MEM SRAM {(self.symbols["cast_rule"]&4095)+p*6+4} 0')
        self.api.command(f'WRITE_MEM SRAM {self.symbols[name]&4095} '+' '.join(str(v&255) for v in values))
    def capture(self,inject=None):
        """Show the next image; return the logic state it was drawn from.

        Simulation runs at 60 Hz and keeps advancing while a captured image is
        drawn and waits for its 30 Hz slot. Live fighter state after
        mk_presented is therefore newer than the picture on screen. Compare
        pixels with this snapshot, taken at Prepare's capture point.
        inject() may adjust the state there, immediately before it is copied.
        """
        def run(label):
            self.api.command('STEP_INTO');self.api.command(f'RUN_TO {self.symbols[label]//2}');self.api.wait()
        run('mk_world_clock_ready')
        if inject:inject()
        drawn=Drawn(self);run('mk_presented');return drawn
    def limits(self):return self.stages[self.raw('mk_stage',1)[0]%len(self.stages)]['physics']
    def camera(self):return int.from_bytes(self.raw('mk_camera',4),'little',signed=True)
    def world(self):return list(struct.unpack('<hh',self.raw('mk_x',4)))
    def screen(self):return [p-(self.camera()>>17) for p in self.world()]
    def face_players(self):
        """Initialize facing after a fixture places actors before play begins."""
        p,q=self.q16(0),self.q16(1);faces=[int(p>=q),int(q>=p)]
        self.store('attack_facing',faces)
        saved=struct.unpack('<HH',self.raw('native_walk_saved',4))
        self.store('native_walk_saved',struct.pack('<HH',*[(v&32767)|(face<<15) for v,face in zip(saved,faces)]))
    def q16(self,p=0):
        return (self.world()[p]*16+self.raw('position_fraction',2)[p])*8192+struct.unpack('<HH',self.raw('mk_motion_remainder',4))[p]
    def q4(self,p=0):return self.q16(p)//8192
    def bounds(self):
        r=self.limits();return ((r['player_left']-48)<<16,(r['player_right']-48)<<16)
    def integrate(self,p,v):
        lo,hi=self.bounds()
        if p>>16<=lo>>16:p=lo+(p&65535);v=max(0,v)
        elif p>>16>=hi>>16:p=hi+(p&65535);v=min(0,v)
        return p+v
    def no_repell_step(self,positions,velocities):
        from source_world import distance_cap
        points,speeds=distance_cap(positions,velocities)
        return [self.integrate(p,v) for p,v in zip(points,speeds)]
    def set_camera(self,native,shift_layout=True):
        if shift_layout:
            delta=(native>>17)-(self.camera()>>17)
            self.store('mk_x',struct.pack('<hh',*[p+delta for p in self.world()]))
        self.store('mk_camera',struct.pack('<i',native))
    def corner(self,mirror,gap=60):
        r=self.limits();edge=r['left' if mirror else 'right']
        self.set_camera(edge<<16)
        wall=r['player_left' if mirror else 'player_right']
        self.place_roots([(wall+(gap if mirror else -gap))<<16,wall<<16])
    def wall_clearance(self,mirror,clearance,gap=48):
        r=self.limits();self.set_camera(r['right' if mirror else 'left']<<16)
        owner=(r['right']+319-clearance) if mirror else r['left']+clearance
        self.place_roots([owner<<16,(owner+(-gap if mirror else gap))<<16])
    def place_roots(self,points):
        points=[p-(48<<16) for p in points]
        self.store('mk_x',struct.pack('<hh',*[p>>17 for p in points]))
        self.store('position_fraction',[(p>>13)&15 for p in points])
        self.store('mk_motion_remainder',struct.pack('<HH',*[p&8191 for p in points]))
    def read(self,name,count=1):
        if name=='mk_x':return self.screen()[:count]
        if name=='mk_camera':return [48+((self.camera()-(self.limits()['initial']<<16))>>17)]
        return self.raw(name,count)
    def write(self,name,values):
        if name=='mk_x':
            if len(values)!=2:raise ValueError('screen placement needs both players')
            self.store(name,struct.pack('<hh',*[v+(self.camera()>>17) for v in values]));return
        if name=='mk_camera':
            if len(values)!=1:raise ValueError('camera fixture uses one logical screen offset')
            self.set_camera((self.limits()['initial']<<16)+((values[0]-48)<<17));return
        self.store(name,values)

    def duck(self,field,player=0,desired=None):
        """Explicitly settle the original duck process before crouch attacks."""
        if desired is None:self.api.command(f'SET_INPUT {player} 32 2000')
        else:desired[player]=32
        for _ in range(20):
            field()
            if self.raw('mk_stance',2)[player]==1 and self.raw('mk_button_mode',2)[player]==2:return
        raise AssertionError('native duck did not enable its button vector')

    def draw_order(self):
        if 'mk_front_player' in self.symbols:
            front=self.raw('draw_front' if 'draw_front' in self.symbols else 'mk_front_player',1)[0];assert front in (0,1)
            return [1-front,front]
        owner=self.raw('mk_throw_owner',1)[0]
        if owner:
            behind=owner-1 if self.raw('throw_frame',13)[12]&4 else 2-owner
            return [behind,1-behind]
        return [0,1]

    def background(self):
        """Independent unpack/projection of the embedded native arena planes."""
        import numpy as np
        out=asset_dir()
        meta=json.loads((out/'world.json').read_text());stage=self.raw('mk_stage',1)[0]%len(meta['stages']);r=meta['stages'][stage]
        data=(out/'WORLD.DAT').read_bytes();shown=int.from_bytes(self.raw('mk_stage_shown',2),'little');planes=[]
        def unpack(b,height):
            p=np.frombuffer(b,np.uint8).reshape(height,128)
            return np.stack((p>>4,p&15),axis=-1).reshape(height,256)
        if 'draw_camera' in self.symbols:
            assert r['physics']['initial']%2==0,'projected camera snapshot requires even native stage origin'
            delta=int.from_bytes(self.raw('draw_camera',2),'little',signed=True)-r['physics']['initial']//2
        else:delta=(self.camera()-(r['physics']['initial']<<16))>>17
        for i,layer in enumerate(r['layers']):
            start=r['disk']+layer['base'];p=unpack(data[start:start+16384],128).copy()
            if layer['frame_bytes']:
                start=r['disk']+layer['animation']+((shown>>(i*8))&255)*layer['frame_bytes']
                p[layer['top']:layer['bottom']]=unpack(data[start:start+layer['frame_bytes']],layer['bottom']-layer['top'])
            view=np.empty((128,160),np.uint8)
            for y in range(128):
                shift=(48+int(delta*r['scroll_indices'][i][y]/4))&254
                view[y]=p[y,(np.arange(160)+shift)%256]
            planes.append(view)
        return np.where(planes[1],planes[1],planes[0])

class Drawn(Scene):
    """Read-only Scene over the SRAM contents behind one displayed image."""
    def __init__(self,scene):
        self.api=scene.api;self.symbols=scene.symbols;self.stages=scene.stages
        self.memory=scene.api.memory('SRAM',0,4096)
    def raw(self,name,count):
        start=self.symbols[name]&4095
        return bytes(self.memory[(start+n)&4095] for n in range(count))
    def word(self,name,player=0):return struct.unpack('<HH',self.raw(name,4))[player]
    def signed(self,name,player=0):return struct.unpack('<hh',self.raw(name,4))[player]
    def val(self,name,player=0):return self.raw(name,player+1)[player]
    def store(self,name,values):raise TypeError('a displayed image cannot be modified')
