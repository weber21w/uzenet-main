#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parent
source=(ROOT/'uzenet-room-server.c').read_text()
header=(ROOT/'uzenet-room-server.h').read_text()
checks={
    '#define TUNNEL_ELO                     7':'dedicated score/Elo tunnel 7',
    'case TUNNEL_ELO: return UZ_PERM_SCORES_SUBMIT;':'scores.submit permission gate',
    'tid != TUNNEL_MATCHMAKING && tid != TUNNEL_ELO':'raw score/Elo payload must not reach sidecars',
    'data[0] == SCORE_CMD_SUBMIT':'simple high-score submission path',
    'memcpy(&payload[1], c->rom8, 8);':'Room injects authenticated ROM instead of trusting client',
    'uid = (uint16_t)c->ident.user_id;':'Room injects authenticated UID instead of trusting client',
    'humans != 2':'only head-to-head human matches are rated',
    'r->slot_uid[rated_slot[0]] == r->slot_uid[rated_slot[1]]':'self play must not rate',
    'gen_token8(r->elo_match_key)':'fresh idempotency key per match/rematch',
    'ELO_ST_CONFLICT':'contradictory reports are rejected',
    'svc_forward_client_to_services(0, TUNNEL_ELO, service_payload':'Room forwards only authoritative result records',
}
text=source+'\n'+header
for needle,why in checks.items():
    assert needle in text, why
print('PASS: Room score/Elo identity trust boundary and Elo consensus contract')
