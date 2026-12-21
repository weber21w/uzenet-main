"""UMK3 MKJOY damage order and MKREACT/MKUTIL freeze sleeps.

Quarter/half object protection both use >>2 in the original bar_reducer.
The separate global half-damage cheat is outside this port's supported rules.
"""
FULL_STRENGTH=166
FREEZE_FIELDS=156


def damage_points(raw,protected=False):
    return max(1,raw>>2 if protected else raw)


def block_survives(strength,raw_chip):
    # strike_check does this before bar_reducer's shifts and minimum.
    return strength>0 and strength>raw_chip


def display_damage(native_damage):
    return divmod(native_damage*100+83,FULL_STRENGTH)


def freeze_offset(age):
    """shake2 adds integer +SCX(4), regardless of horizontal flip."""
    return 3 if 0<=age<60 and (age//3)%2==0 else 0
