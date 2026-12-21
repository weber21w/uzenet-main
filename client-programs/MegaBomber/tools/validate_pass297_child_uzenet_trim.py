from pathlib import Path
root=Path(__file__).resolve().parents[1]
u=(root/'uzenet.h').read_text()
g=(root/'gui.h').read_text()
e=(root/'engine.h').read_text()
assert '#if MAP == 0\nbool UzeNetConnect(u8 local_count)' in u
assert '#if MAP == 0\nbool UzeNetWaitPending(u8 *out_map)' in u
assert '#if MAP == 0\nbool UzeNetGetPlayerName(u8 slot,char *dst,u8 width)' in u
assert '#if MAP == 0\n   /* MAP0 is the only ROM that can initially attach' in g
assert 'PSTR("PLAYER JOINED")' in g
assert 'carrying the UART\n      player-name parser in every arena costs hundreds of bytes' in g
assert '#if MAP == 0 && defined(MEGABOMBER_BASE_PARENT)\n   u8 resume_net_request=0;' in e
assert '#if MAP == 0 && defined(MEGABOMBER_BASE_PARENT)\n      resume_net_request=(resume_net_active==MB_RESUME_NET_CONNECT);' in e
print('PASS: child ROMs omit UzeNet connect/pending/name bootstrap and use a compact post-match join popup; MAP0 retains full alias handling')
