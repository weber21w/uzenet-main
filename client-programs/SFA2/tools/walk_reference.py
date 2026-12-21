"""Independent pixel-array reference for the AVR walking compositor."""
import numpy as np
from walk_config import HEIGHT,TOP,BOTTOM,FEET,SPRITE_HEIGHT,row_camera
BG_END=16+200*HEIGHT
HUD_END=BG_END+(TOP+HEIGHT-BOTTOM)*80
POSE_BYTES=16*SPRITE_HEIGHT

def unpack(data,width):
    b=np.frombuffer(data,dtype=np.uint8)
    return np.stack((b>>4,b&15),axis=1).reshape(-1,width)

def compose(pack,state):
    x0,x1,left0,left1,frame,camera=state
    world=unpack(pack[16:BG_END],400)
    hud=unpack(pack[BG_END:HUD_END],160)
    image=world[:,camera:camera+160].copy()
    image[:TOP]=hud[:TOP];image[BOTTOM:]=hud[TOP:]
    for fighter,(x,left) in enumerate(((x0,left0),(x1,left1))):
        offset=HUD_END+(fighter*8+frame*2+left)*POSE_BYTES
        sprite=unpack(pack[offset:offset+POSE_BYTES],32)
        target=image[FEET-SPRITE_HEIGHT:FEET,x:x+32]
        target[sprite!=0]=sprite[sprite!=0]
    return bytes(((image[:,::2]<<4)|image[:,1::2]).ravel())

def rgb_frame(pack,frame):
    from PIL import Image
    indices=unpack(frame,160)
    dac=np.frombuffer(pack[:16],dtype=np.uint8)[indices].astype(np.uint16)
    rgb=np.stack(((dac&7)*255//7,((dac>>3)&7)*255//7,(dac>>6)*85),axis=-1).astype(np.uint8)
    return Image.fromarray(rgb)

def action_actors(state,meta):
    x0,x1,left0,left1,tick,camera=state
    result=[];actions=[]
    for i,(x,left) in enumerate(((x0,left0),(x1,left1))):
        step=(tick+i*16)%32;lift=0
        if step<8:
            action=0;w,h=32,SPRITE_HEIGHT
            address=HUD_END+(i*8+(tick%4)*2+left)*POSE_BYTES
        else:
            if step<13:
                action=1;pose=([0,6,7,6,0],[0,16,17,16,0])[i][step-8]
            elif step<18:
                action=2;pose=([0,10,11,10,0],[0,20,21,20,0])[i][step-13]
            elif step<30:
                action=3;t=step-18
                lift=[0,10,18,24,28,30,30,28,24,18,10,0][t]*HEIGHT//192
                pose=4 if t in (0,11) else (33,14)[i]
                if 4<=t<=7:pose=(40,50)[i]
            else:action=4;pose=0
            flip=x>(x1 if i==0 else x0)
            r=next(r for r in meta['pose_library'] if r['fighter']==i and r['pose']==pose and r['flipped']==flip)
            address,w,h=r['offset'],r['width'],r['height']
        px=max(0,min(160-w,x+16-w//2))&~1
        result.append((address,w,h,px,FEET-h-lift));actions.append(action)
    return result,actions

def compose_actions(pack,state,actors):
    world=unpack(pack[16:BG_END],400)
    image=np.stack([world[y,row_camera(state[5],y):row_camera(state[5],y)+160] for y in range(HEIGHT)])
    hud=unpack(pack[BG_END:HUD_END],160)
    image[:TOP]=hud[:TOP];image[BOTTOM:]=hud[TOP:]
    for address,w,h,x,y in actors:
        sprite=unpack(pack[address:address+w//2*h],w)
        top=max(TOP,y);bottom=min(BOTTOM,y+h)
        if bottom<=top:continue
        sprite=sprite[top-y:bottom-y]
        target=image[top:bottom,x:x+w]
        target[sprite!=0]=sprite[sprite!=0]
    return bytes(((image[:,::2]<<4)|image[:,1::2]).ravel())

def compose_stage(pack,state,actors):
    image=unpack(pack[16:BG_END],400).copy()
    for address,w,h,x,y,*flags in actors:
        sprite=unpack(pack[address:address+w//2*h],w)
        if flags and flags[0]:sprite=sprite[::-1]
        top=max(TOP,y);bottom=min(BOTTOM,y+h)
        if bottom<=top:continue
        sprite=sprite[top-y:bottom-y]
        for dy in range(bottom-top):
            world_x=x+row_camera(state[5],top+dy)
            target=image[top+dy,world_x:world_x+w]
            mask=sprite[dy]!=0;target[mask]=sprite[dy][mask]
    return bytes(((image[:,::2]<<4)|image[:,1::2]).ravel())
def resident_pack(archive,meta,identities):
    """Independent expected resident image after the SD bank loader."""
    if 'archive_fighters' not in meta:return archive
    result=bytearray(archive[:meta['asset_bytes']])
    if 'archive_menu_idle' in meta:
        target=meta['menu_idle_slot'];size=meta['menu_idle_bytes'];source=meta['archive_menu_idle']
        result.extend(bytes(max(0,target+size-len(result))))
        result[target:target+size]=archive[source:source+size]
    for slot,identity in enumerate(identities):
        normal,alternate,size=meta['archive_fighters'][identity]
        source=alternate if slot and identities[0]==identities[1] else normal
        target=meta['sprite_offset']+slot*meta['alternate_graphics_delta']
        result[target:target+size]=archive[source:source+size]
    if 'archive_stages' in meta:
        source=meta['archive_stages'][identities[1]]
        result[meta['bg_offset']:meta['bg_offset']+25600]=archive[source:source+25600]
        result[meta['super_background_offset']:meta['super_background_offset']+25600]=archive[source+25600:source+51200]
    return bytes(result)

