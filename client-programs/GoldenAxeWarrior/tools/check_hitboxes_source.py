"""Execute the original collision routine across contact and axe boundaries."""
from build import BUILD
from rom_machine import SmsProbe
from check_loot_source import call


def check():
    # The source actor fields select receiver/attacker box IDs. Observe their
    # active values rather than inferring geometry from sprite dimensions.
    seen = {}
    for name in ('west-enemies', 'bridge', 'north-woods', 'north-west-road',
                 'graveyard-east', 'sea-coast', 'western-junction', 'rocky-pass', 'northern-grove'):
        p = SmsProbe.load(name)
        for _ in range(2500 if name=='northern-grove' else 200):
            p.write(0xc305, 255)
            p.frame(0)
            for actor in range(0xc600, 0xc6f0, 48):
                kind = p.mem[actor]
                if kind and p.mem[actor+27]:
                    seen.setdefault(kind, set()).add(tuple(p.mem[actor+27:actor+29]))
    expected = {kind: {(32, 32) if kind in (35,36) else
                      (5, 4) if kind in (38, 39) else (5, 5)}
                for kind in (32, 33, 35, 36, 38, 39, 41, 42, 43, 44, 46, 51, 58)}
    assert seen == expected, seen

    # Observe actual initialized shot and pickup actors too. Their sprite
    # dimensions do not determine the collision dimensions.
    for kind in (*range(8, 15), 16, 17, 23, 20, 19):
        p = SmsProbe.load('field')
        actor = 0xc4b0 if kind < 16 else 0xc780
        for address in range(0xc4b0, 0xc900):p.write(address, 0)
        for offset, value in ((0, kind), (17, 80), (19, 200), (10, 2)):
            p.write(actor+offset, value)
        p.write(0xc313, 40);p.write(0xc311, 144)
        for _ in range(4):p.frame(0)
        box = 2 if kind in (8, 9, 14) else 5
        assert tuple(p.mem[actor+27:actor+29]) == ((box, box) if kind < 16 else (0, 1))
    # Real enemy firing supplies its anchor to the shot initializer. Both
    # cardinal types initialize eight pixels above that anchor, including
    # the weak type 16 which previously spawned too low in the native port.
    for kind, name, shot in ((32, 'west-enemies', 16), (33, 'western-junction', 17)):
        p = SmsProbe.load(name)
        for _ in range(120):p.write(0xc305, 255);p.frame(0)
        actor = next(a for a in range(0xc600, 0xc6f0, 48) if p.mem[a] == kind)
        saved = bytes(p.mem[actor:actor+48])
        for address in range(0xc600, 0xc900):p.write(address, 0)
        for offset, value in enumerate(saved):p.write(0xc600+offset, value)
        for _ in range(512):
            for address, value in ((0xc613, 128), (0xc611, 112), (0xc313, 216),
                                   (0xc311, 112), (0xc305, 255)):
                p.write(address, value)
            p.frame(0)
            if p.mem[0xc780]:break
        else:raise AssertionError(('No original shot', kind))
        assert p.mem[0xc780] == shot and p.mem[0xc791] == 104

    out = bytearray(b'GAWHIT2\0')
    # Each 81x81 grid is returned by the unmodified 2346 collision routine,
    # including its inclusive/exclusive edge decisions. No stubbed predicate.
    cases = [(0, kind, 0) for kind in (32, 38, 36)]
    cases += [(1, kind, direction) for kind in (32, 36) for direction in range(4)]
    cases += [(2, 0, 0), (3, 8, 0), (3, 10, 0)]
    cases += [(4, kind, direction) for kind in (8, 10) for direction in range(4)]
    out.append(len(cases))
    for mode, kind, direction in cases:
        p = SmsProbe.load('field')
        for address in range(0xc300, 0xc900):p.write(address, 0)
        actor = 0xc780 if mode == 2 else 0xc4b0 if mode in (3, 4) else 0xc600
        axe = mode in (1, 4)
        slot = 9 if mode == 4 else 16 if mode == 1 else 0
        for address, value in ((0xc300, 2), (0xc303, 2), (0xc313, 136),
                               (0xc311, 112), (actor, 16 if mode == 2 else kind), (actor+3, 2),
                               (0xc046, slot), (0xc02f, slot & 1)):
            p.write(address, value)
        receiver = actor if axe else 0xc300
        box = 32 if kind in (35,36) else 2 if kind == 8 else 5
        p.write(receiver+27, box if axe else 5)
        attack_box = 1 if mode == 2 else box if mode == 3 else 32 if kind in (35,36) else 4 if kind == 38 else 5
        p.write(0xc31c if axe else actor+28, 10+direction if axe else attack_box)
        out.extend((mode, kind, direction))
        for y in range(-40, 41):
            for x in range(-40, 41):
                p.write(actor+19, 136+x);p.write(actor+17, 112+y)
                p.write(receiver+29, 0)
                if mode == 3:p.write(actor+3, 2)
                p.cpu.ix = receiver
                call(p, 0x2346)
                # Player contact with an item sets the item's contact
                # flag rather than adding damage to the player.
                out.append(bool(p.mem[actor+3] & 4) if mode == 3 else bool(p.mem[receiver+29]))
    for direction in range(4):
        p = SmsProbe.load('field');p.write(0xc30a, direction)
        active = []
        for field in range(24):
            p.frame(32 if field < 2 else 0)
            active.append(bool(p.mem[0xc31c]))
        assert active == [3 <= field <= 9 for field in range(24)], (direction, active)
        out.extend(active)
    (BUILD/'hitbox_reference.bin').write_bytes(out)
    # The original pickup routine accepts either body contact or an axe
    # hit. Wait for pickup activation before attacking, as the real game
    # activates a newly spawned reward only while the player is walking.
    for kind in range(8, 15):
        for attack in (False, True):
            p = SmsProbe.load('field')
            for address in range(0xc4b0, 0xc900):p.write(address, 0)
            for address, value in ((0xc4b0, kind), (0xc4c1, 88), (0xc4c3, 136),
                                   (0xc313, 136), (0xc311, 112), (0xc30a, 0), (0xc318, 8)):
                p.write(address, value)
            for _ in range(6):p.frame(0)
            assert p.mem[0xc4b3] & 2
            for field in range(20):p.frame(32 if attack and field == 0 else 0)
            assert bool(p.mem[0xc4b0]) != attack, (kind, attack)
    print('PASS SMS hitboxes: 13 enemy/5 shot/7 pickup selections, 144342 collision decisions, four axe windows, real shot anchors and seven axe-collected rewards')


if __name__ == '__main__':check()
