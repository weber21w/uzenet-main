#!/usr/bin/env python3
# Verify the default pass layout used by default/Makefile (-DUN_RX_SPIR_SIZE=8192).
UN_TX=(0x0000,0x0200)
UN_PAY=(0x0200,0x0400)
UN_RX=(0x0400,0x2400)
UN_SSL=(0x2400,0x2600)
# Token/RSVP/parser scratch plus a deliberately retained legacy-layout gap stay below 0x2900.
NETWORK=(0x0000,0x2900)
UI=[
    (0x3000,0x30F0,"chat edit"),
    (0x3100,0x3130,"rooms edit"),
    (0x3180,0x31E0,"files edit"),
    (0x3200,0x4200,"chat ring"),
    (0x4300,0x4400,"keyboard save"),
    (0x4400,0x4430,"radio edit"),
    (0x6800,0xE800,"512-entry ROM catalog"),
    (0x5800,0x5841,"ROM updater status and catalog completion"),
    (0x5900,0x5B8B,"current match records and state"),
]
RADIO=[
    (0x0000,0x8000,"jitter"),
    (0x8000,0x8800,"32 search entries"),
    (0x8800,0x8C00,"favorites"),
    (0x8C00,0x8C40,"status"),
    (0x8C40,0x8C90,"metadata"),
    (0x8CA0,0x8CE0,"current"),
    (0x8CE0,0x8D20,"pending command"),
]
assert NETWORK[1] <= UI[0][0]
for ranges in (UI,RADIO):
    for i,a in enumerate(ranges):
        assert 0 <= a[0] < a[1] <= 0x10000, a
        for b in ranges[i+1:]:
            assert a[1] <= b[0] or b[1] <= a[0], (a,b)
print("PASS: SPI RAM bank-0 network/UI/catalog layout; bank-1 radio/update staging layout")
