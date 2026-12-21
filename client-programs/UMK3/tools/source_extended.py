"""Air, body-prop and projectile STRKTBL records from the supplied MK3 EXE.

Indices follow MKSTAT do_jumpup_kick_punch/do_flip_*, MKPROP prop_do_* and
MKZAP projectile_flight. PS1 source and executable callbacks are checked together.
"""
import struct
from source_combat import check_executable,CHARACTERS,STRIKE_TABLES

NAMES=('jump-punch','jump-kick','flip-punch','flip-kick','rush','projectile')
FREEZE_TICKS=156 # UMK3 MKREACT.C:r_freeze: 60 shake fields + process_sleep(0x60).
DISC_FREEZE_TICKS=188 # Supplied MK3 EXE instead sleeps 0x80.
INDICES=((9,10,12,11,19,21),(9,10,12,11,16,19),
         (9,10,12,11,17,18),(9,10,12,11,19,17),(9,10,12,11,19,18),
         (9,10,12,11,20,17), # Cyrax: robots share STRKTBL; net_proc strikes with 0x11.
         (9,10,12,11,0x17,0x10), # Stryker: prop_do_stick_sweep 0x17, swat_bomb_proc 0x10.
         (9,10,12,11,19,0x15)) # Smoke: Sektor's teleport punch; MK3's spear process strikes with 0x15.
# Cyrax's rush row holds bgrav9's bomb strike (0x14); his teleport never strikes.
CALLBACKS={0x1a:0x800611f0,0x1b:0x80061de8,0x1d:0x80061308,
           0x1e:0x80061e38,0x2c:0x80063d00,0x2d:0x8005f888,
           0x31:0x80061dbc,0x33:0x80060bfc,0x3b:0x80061dbc,0x3d:0x80060574,0x3e:0x80060634,0x55:0x80061d94,0x57:0x8005fabc,0x3f:0x8005f4a0}
REACTION_MAP={0x0a:37,0x0b:9,0x1a:33,0x1b:32,0x1d:34,
              0x1e:32,0x2c:255,0x2d:35,0x31:32,0x33:4,0x3b:32,0x3c:59,0x3d:58,0x3e:60,0x55:32,0x57:36,0x3f:61}  # 0x3f r_smoke_spear: the rope pull, reaction 61


def recover(executable):
    base=check_executable(executable)
    def get(a,fmt):return struct.unpack_from(fmt,executable,a-base+2048)
    for index,address in CALLBACKS.items():
        assert get(0x80096b88+index*4,'<I')[0]==address
    checks={
        0x8006122c:0x34a53333, # Kano roll victim vx=SCX(4)
        0x8006125c:0x34073666, # Kano roll victim gravity=SCY(0x4000)
        0x800605dc:0x3405cccc, # teleport punch victim vx=SCX(0x10000)
        0x800605e4:0x34c6a667, # teleport punch victim vy=-SCY(0xb0000)
        0x80060614:0x34075199, # teleport punch victim gravity=SCY(0x6000)
        0x80061348:0x34c6c000, # Square wave victim vy=-SCY(5)
        0x800606a0:0x34a5999a, # r_robo_bomb vx=-SCX(0x30000), toward Cyrax
        0x800606a8:0x34c6cccd, # r_robo_bomb vy=-SCY(0xc0000)
        0x800606d0:0x34075199, # r_robo_bomb gravity=SCY(0x6000)
        0x8005f8dc:0x34a5cccc, # Slide victim vx=SCX(3.5)
        0x8005f8f0:0x34075199, # Slide victim gravity=SCY(0x6000)
        0x8005fb08:0x34a5cccc, # flying kick victim vx=SCX(6)
        0x8005fb14:0x34073666, # flying kick victim gravity=SCY(0x4000)
        0x80061e98:0x34633333, # zap_stumble velocity=SCX(4)
        0x80063eac:0x34070002, # first freeze shake: count 2
        0x80063eb0:0x34100003, # freeze shake sleep 3
        0x80063ec8:0x34070008, # second freeze shake: count 8
        0x80063ed8:0x34040080, # MK3 waits 128; GitHub UMK3 source says 96
    }
    for a,w in checks.items():assert get(a,'<I')[0]==w,(hex(a),hex(get(a,'<I')[0]),hex(w))
    result=[]
    for character,indices in zip(CHARACTERS,INDICES):
        table,=get(STRIKE_TABLES+character*4,'<I');rows=[]
        for name,index in zip(NAMES,indices):
            address,=get(table+index*4,'<I')
            x,y,w,h,rx,dmg,flags=get(address,'<hhhhHHH')
            # The rope object sits adjust_xy(-230,34) behind Smoke and its
            # box is measured from there; the port's shot stays at Smoke.
            if character==14 and index==0x15:x-=230
            rows.append(dict(name=name,index=index,address=hex(address),box=[x,y,w,h],
                flags=flags,reaction=rx>>8,block_reaction=rx&255,
                port_reaction=REACTION_MAP[rx>>8],damage=dmg>>8,chip=dmg&255))
        result.append(dict(character=character,strikes=rows))
    return dict(strike_table=hex(STRIKE_TABLES),callbacks={hex(k):hex(v) for k,v in CALLBACKS.items()},freeze_ticks=FREEZE_TICKS,disc_freeze_ticks=DISC_FREEZE_TICKS,freeze_authority="UMK3 MKREACT.C:r_freeze",freeze_shake=dict(native_x=3,sleep=3,cycles=10,hold=96,facing_relative=False,fraction='retained',thaw='ground clears back_to_normal flags/counters; air preserves no-block/count until getup'),fighters=result)
