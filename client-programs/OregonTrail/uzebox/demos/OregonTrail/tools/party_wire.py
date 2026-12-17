"""Host view of the version-5 party handoff; shared by native/emulator tests."""
import ctypes


class Party(ctypes.LittleEndianStructure):
    _pack_ = 1
    _fields_ = [('version', ctypes.c_uint8), ('phase', ctypes.c_uint8),
                ('names', (ctypes.c_char*10)*5), ('items', ctypes.c_uint16*7)] + [
        (name, ctypes.c_uint16) for name in ('money','year','ar_q8','leg_remaining','miles','hunt_raw_score')
    ] + [('condition', ctypes.c_int8*5), ('duration', ctypes.c_uint8*5)] + [
        (name, ctypes.c_uint8) for name in ('health','pace','rations','month','day','occupation','alive',
        'landmark','talk','rng','crossed','leg_prompt','route','next_landmark','leg_md','sound','barlow_paid')] + [
        ('snow_q8',ctypes.c_uint16),('fatigue_q8',ctypes.c_uint16)] + [
        (name,ctypes.c_uint8) for name in ('health_frac','weather','temperature','precip','weather_ready','miles_frac','leg_frac')] + [('random_state',ctypes.c_uint8*5),('random_ready',ctypes.c_uint8),('leg_month',ctypes.c_uint8),('simulation',(ctypes.c_uint8*5)*6),
        ('cached_clothing',ctypes.c_uint8*5),('cached_speed_q8',ctypes.c_uint16),
        ('cached_food',ctypes.c_uint8),('cached_ration',ctypes.c_uint8),('simulation_flags',ctypes.c_uint8),
        ('blocked_item',ctypes.c_uint8),('pending_acute',ctypes.c_uint8)]


class Raft(ctypes.LittleEndianStructure):
    _pack_ = 1
    _fields_ = [('tick', ctypes.c_uint16), ('rock_x', ctypes.c_int16*2), ('rock_y', ctypes.c_int16*2),
                ('sign_x', ctypes.c_int16), ('sign_y', ctypes.c_int16), ('trail_x', ctypes.c_int16),
                ('trail_y', ctypes.c_int16), ('position', ctypes.c_int8), ('direction', ctypes.c_int8),
                ('rock_active', ctypes.c_uint8*2), ('sign_active', ctypes.c_uint8),
                ('trail_active', ctypes.c_uint8), ('collision', ctypes.c_uint8), ('outcome', ctypes.c_uint8), ('moved', ctypes.c_uint8), ('visible', ctypes.c_uint8)]


def sample_party():
    party = Party()
    party.version = 5
    for index, name in enumerate((b'ALICE',b'Bob',b'Clara',b'Dan',b'Eve')):
        party.names[index].value = name
    party.items[:] = (8,12,120,2,1,3,730)
    party.money = 9415
    party.year = 1848; party.month = 9; party.day = 17; party.leg_month = 9
    party.ar_q8 = 917; party.miles = 1760
    party.condition[:] = (0,1,2,0,3); party.duration[:] = (0,4,9,0,7)
    party.health = 71; party.pace = 2; party.rations = 1
    party.occupation = 3; party.alive = 31; party.landmark = 16
    party.talk = 2; party.rng = 167; party.route = 255; party.next_landmark = 17
    party.leg_md = 12; party.sound = 1
    return party
