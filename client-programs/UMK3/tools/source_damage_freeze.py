"""UMK3 MKJOY damage order and MKREACT/MKUTIL freeze sleeps.

The incomplete UMK3 C checkout shifts both named object flags by two.
Retail MK3's object half flag is tested at 0x800500c0 and shifts by one at
0x800500d4. Use half=1 and quarter=2, consistent with UMK3's documented
8% Cyrax ground throw (26 native points, halved to13 of166).
The separate global half-damage cheat is outside this port's supported rules.
"""
FULL_STRENGTH=166
FREEZE_FIELDS=156


def verify_retail_half(exe):
    import struct
    from source_combat import check_executable
    base=check_executable(exe)
    checks={0x800500b8:0x8e220024,0x800500c0:0x30420800,
        0x800500c4:0x10400005,0x800500d4:0x00021042}
    for a,w in checks.items():
        actual=struct.unpack_from('<I',exe,a-base+2048)[0]
        assert actual==w,(hex(a),hex(actual),hex(w))
    return {hex(a):hex(w) for a,w in checks.items()}


def damage_points(raw,shift=0):
    assert 0<=shift<=2
    return max(1,raw>>shift)


def block_survives(strength,raw_chip):
    # strike_check does this before bar_reducer's shifts and minimum.
    return strength>0 and strength>raw_chip


def display_damage(native_damage):
    return divmod(native_damage*100+83,FULL_STRENGTH)


def freeze_offset(age):
    """shake2 adds integer +SCX(4), regardless of horizontal flip."""
    return 3 if 0<=age<60 and (age//3)%2==0 else 0
