#!/usr/bin/env python3
from pathlib import Path

root=Path(__file__).resolve().parents[1]
bh=(root/'bootfs.h').read_text()
b=(root/'bootfs.c').read_text()
e=(root/'engine.h').read_text()
g=(root/'gui.h').read_text()

assert '#define MB_RESUME_TARGET_FRONTEND 0x80U' in bh
assert '#define MB_RESUME_TARGET_MAP_MASK 0x7fU' in bh
assert '#define MB_RESUME_GAME            1U' in bh
assert '#define MB_RESUME_FRONTEND        2U' in bh
assert '(!frontend && map!=expected_map)' in b
assert '(frontend && expected_map!=0U)' in b
assert '*source_map=map;' in b
assert 'return (r[5]&MB_RESUME_TARGET_FRONTEND)?MB_RESUME_FRONTEND:MB_RESUME_GAME;' in b
assert 'MbAdpcmInit(resume_adpcm_cache,(u8)(resume==MB_RESUME_GAME));' in e
assert 'if(resume==MB_RESUME_GAME)' in e
assert 'if(resume!=MB_RESUME_FRONTEND)' in e
assert 'selected_map=resume_source_map;' in e

# PASS214 deliberately retains only the title/main-menu portion of this split:
# the cache-preserving frontend marker remains valid, while setup/map-select are
# restored to child ROMs to avoid routine flash rewrites. Accept both the
# original PASS213 layout and the superseding PASS214 layout.
front_start=g.index('#if MAP == 0\nvoid MainMenu(){')
if '#endif /* MAP == 0 frontend */' in g:
    front_end=g.index('#endif /* MAP == 0 frontend */')
    for sym in ('void MainMenu(){','void SetupMenu(){','void MapSelectMenu(){'):
        assert front_start <= g.index(sym) < front_end
    assert 'static void ReturnToBaseMenu(void)' in g
    assert g.count('ReturnToBaseMenu();') >= 3
    print('PASS pass213: original complete MAP0 frontend split')
else:
    front_end=g.index('#endif /* MAP == 0 title/main menu */')
    assert front_start <= g.index('void MainMenu(){') < front_end
    assert g.index('void SetupMenu(){') > front_end
    assert g.index('void MapSelectMenu(){') > front_end
    assert 'static void ReturnToBaseTitle(void)' in g
    print('PASS pass213 retained: MAP0-only title + cache-preserving frontend handoff (PASS214 restores local setup/map-select)')
assert 'BootFsResumeWrite((u8)(MB_RESUME_TARGET_FRONTEND|MAP),gameoptions,playerslots,' in g
assert 'if(BootFsBootBundle(0))' in g
