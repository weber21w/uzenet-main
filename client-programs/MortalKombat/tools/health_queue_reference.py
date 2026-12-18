"""Effective damage for contact-total tests (native HP minus pending at $4984).

These helpers include queued damage. Tests of actual meter/KO timing must read
mk_damage directly, as check_damage_queues and the torpedo calendars do.
"""
def effective_units(read,target):
    applied=int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')
    pending=int.from_bytes(read('mk_pending_damage',4)[target*2:target*2+2],'little')
    return applied*120+read('damage_fraction',2)[target]+pending*100

def effective_damage(read,target):return effective_units(read,target)//120
