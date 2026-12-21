#!/usr/bin/env python3
from pathlib import Path
import re
from PIL import Image
r=Path(__file__).resolve().parents[1]
ids=(r/'adpcm_song_ids.h').read_text(); a4=(r/'adpcm4_audio.c').read_text(); lo=(r/'logic.h').read_text(); gui=(r/'gui.h').read_text()
assert '#define SETUP_SONG_OFFSET   6U' in ids
assert 'track_setup=TRACKDEF(setup,SETUP)' in a4 and 'id==SETUP_SONG_OFFSET' in a4
assert 'current_song==TITLE_SONG_OFFSET||current_song==PREGAME_SONG_OFFSET' in a4
assert gui.count('StartSong(SETUP_SONG_OFFSET);')>=3
assert 'vram[o]^=4' not in lo and 'RAM_TILES_COUNT+WALL_START+4' in lo
assert 'player_state[p]=MysteryDirBetween(mystery_cart.segment,1,0);' in lo
assert 'SetMapTile(sx,sy,MYSTERY_CART_STOP)' in lo
assert 'MYSTERY_PHASE_PARKED || mystery_cart.phase==MYSTERY_PHASE_ENTER || mystery_cart.phase==MYSTERY_PHASE_EXIT' in lo
assert '#elif MAP == 4 || MAP == 20' in lo and 'if(player_attrb[p]&INCART)' in lo
# MAP20 now keeps the user-supplied three warp frames directly in leveltiles.png.
assert Image.open(r/'data/graphics/map20/leveltiles.png').size==(16,704)
off=(r/'data/graphics/map20/tileoffsets.inc').read_text()
assert 'NUM_SPECIAL_TILES 40' in off and 'MYSTERY_PORTAL_RAM_BASE' not in off
assert 'if(++mystery_cart.portal_frame>=3) mystery_cart.portal_frame=0;' in lo
assert 'MysteryDrawPortals(mystery_cart.portal_frame);' in lo
assert 'MYSTERY_PORTAL_RAM_BASE' not in lo
assert not (r/'data/graphics/map20/portal_anim.inc').exists()
print('PASS: title/setup audio, MAP4 hardblocks, MAP20 flash-portal/exit/cart visibility and cart-victory deferral are consistent')
