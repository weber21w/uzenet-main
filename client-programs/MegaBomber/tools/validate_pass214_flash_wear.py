#!/usr/bin/env python3
from pathlib import Path

root=Path(__file__).resolve().parents[1]
g=(root/'gui.h').read_text()
bh=(root/'bootfs.h').read_text()
b=(root/'bootfs.c').read_text()
e=(root/'engine.h').read_text()

# PASS213 cache-preserving frontend marker remains the mechanism for the one
# explicitly-approved child -> MAP0 title reload.
assert '#define MB_RESUME_TARGET_FRONTEND 0x80U' in bh
assert 'return (r[5]&MB_RESUME_TARGET_FRONTEND)?MB_RESUME_FRONTEND:MB_RESUME_GAME;' in b
assert 'selected_map=resume_source_map;' in e
assert 'static void ReturnToBaseTitle(void)' in g
assert 'BootFsResumeWrite((u8)(MB_RESUME_TARGET_FRONTEND|MAP),gameoptions,playerslots,' in g
assert 'if(BootFsBootBundle(0))' in g

# Main/title is MAP0-only, but setup + map select must exist in child builds.
main_guard=g.index('#if MAP == 0')
main_end=g.index('#endif /* MAP == 0 title/main menu */')
assert main_guard < g.index('void MainMenu(){') < main_end
assert g.index('void SetupMenu(){') > main_end
assert g.index('void MapSelectMenu(){') > main_end

# Confirmation is child-only and defaults to NO.
assert '#if MAP != 0\nstatic u8 ConfirmReloadBaseRom(void)' in g
assert 'u8 yes=0; /* default NO:' in g
assert 'PSTR("RELOAD BASE ROM?")' in g
assert 'PSTR("YES")' in g and 'PSTR("NO")' in g
assert 'if(ConfirmReloadBaseRom()){' in g
# The title reload helper has exactly one caller: confirmed setup->title.
assert g.count('ReturnToBaseTitle();') == 1

# QUIT and completed matches remain local and go to setup.
assert 'QUIT returns to the setup screen in the current ROM' in g
assert 'guistate=GSETUPMENU;' in g
assert 'Finished matches return to setup in-place' in g
assert 'guistate = GSETUPMENU;' in g
assert 'StartSong(SETUP_SONG_OFFSET);' in g

# Child Gui supports setup/map-select locally and never auto-reflashes on an
# unexpected state.
child=g[g.index('#else\n   switch(guistate){',g.index('void Gui(){')):]
assert 'case GSETUPMENU:' in child and 'SetupMenu();' in child
assert 'case GMAPSELECTMENU:' in child and 'MapSelectMenu();' in child
assert 'case GVICTORYMENU:' in child and 'VictoryMenu();' in child
assert 'guistate=GSETUPMENU;' in child
assert 'ReturnToBaseTitle();' not in child

# The only ROM loads exposed by gui.h are confirmed base-title reload and
# explicit different-map selection.
assert g.count('BootFsBootBundle(') == 2

print('PASS pass214: quit/match-end stay in local setup; child setup->title requires explicit RELOAD BASE ROM confirmation')
