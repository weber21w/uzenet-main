"""Packed gameplay-state layouts shared by host and AVR validation tools."""
import ctypes as C
class Player(C.LittleEndianStructure):
    _pack_=1
    _fields_=[('x',C.c_uint16),('y',C.c_int16),('vy',C.c_int16)]+[(n,C.c_uint8) for n in ('fraction','jump','edge','fall_freeze','facing','aim','water','state','timer','invincible','animation','moving','weapon','rapid','reload')]+[('barrier',C.c_uint16)]
class Enemy(C.LittleEndianStructure):
    _pack_=1
    _fields_=[('x',C.c_uint16),('y',C.c_int16),('vx',C.c_int16),('vy',C.c_int16)]+[(n,C.c_uint8) for n in ('xf','yf','state','timer','attributes','turns','frame')]
class Bullet(C.LittleEndianStructure):
    _pack_=1
    _fields_=[('x',C.c_uint16),('y',C.c_int16),('vx',C.c_int16),('vy',C.c_int16)]+[(n,C.c_uint8) for n in ('xf','yf','active')]
class Game(C.LittleEndianStructure):
    _pack_=1
    _fields_=[('player',Player),('enemies',Enemy*7),('bullets',Bullet*14)]+[(n,C.c_uint16) for n in ('camera','ticks','kills','shots','deaths')]+[(n,C.c_uint8) for n in ('old_pad','paused','lives','event','generation','reached_end','sniper_event','gun_event','turret_event')]+[('player2',Player)]+[(n,C.c_uint8) for n in ('old_pad2','lives2','players','extra_event','boss_phase','boss_timer')]+[('bridge_started',C.c_uint8*2),('bridge_age',C.c_uint8*2),('events',C.c_uint8),('rng',C.c_uint16)]+[(n,C.c_uint8) for n in ('gen_routine','gen_screen','gen_count','gen_x','gen_y','scrolling')]+[('slots',C.c_uint8*16)]
