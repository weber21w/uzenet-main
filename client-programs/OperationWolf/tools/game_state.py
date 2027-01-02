"""Source-addressed state layout shared by reference and network checks."""
import ctypes as C
class Input(C.Structure):
    _fields_=[(n,C.c_uint8) for n in ('x','y','buttons','reserved')]
class Game(C.Structure):
    _fields_=[('ram',C.c_uint8*0x580),('ticks',C.c_uint16),('fault_address',C.c_uint16),
              ('fault',C.c_uint8),('previous_buttons',C.c_uint8),('first',C.c_uint8),
              ('second_weapon',C.c_uint8*10),('second_buttons',C.c_uint8),
              ('damage',C.c_uint8*2),('hurt_turn',C.c_uint8),('weapon_owner',C.c_uint8),('coop',C.c_uint8),
              ('second_grenade',C.c_uint8*7),('pending',Input*2),('updates',C.c_uint16),('last_players',C.c_uint8)]
