#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
game=(root/'game.c').read_text()
link=(root/'link.c').read_text()
hdr=(root/'link.h').read_text()

def need(c,m):
    if not c: raise SystemExit('FAIL: '+m)

need('#define TITLE_CHOICE_LINK      2u' in game and '#define TITLE_CHOICE_COUNT     4u' in game,
     'title does not expose one four-item LINK CABLE menu')
need('LINK CABLE P1' not in game and 'LINK CABLE P2' not in game,
     'manual P1/P2 title choices remain')
need('Link_StartCableAuto();' in game and 'void Link_StartCableAuto(void)' in hdr,
     'auto-role entry path missing')
need('CABLE_CTRL_BEACON_BASE (LINK_WIRE_CTRL_BASE+32u)' in link and
     'CABLE_CTRL_ACK_BASE    (LINK_WIRE_CTRL_BASE+48u)' in link and
     'CABLE_CTRL_MAX         (LINK_WIRE_CTRL_BASE+63u)' in link,
     'auto-role does not use the reserved two-byte control page')
need(('GetTrueRandomSeed()' in link or ('GetVsyncCounter()' in link and 'TCNT1' in link)) and '(local<token)?0u:1u' in link,
     'entropy token / lower-token P1 arbitration missing')
need('token==local' in link and 'cableChooseFreshToken();' in link,
     'token-clash re-roll missing')
need('ls.peerReady=1u' in link and 'if(cableRemoteKnown()) ls.status=LINK_STATUS_MATCHED;' in link,
     'peer acknowledgement gate missing')
need('ls.status==LINK_STATUS_ACTIVE' in link and 'cableServiceAuto();' in link,
     'discovery is not retained until active tick sync')
need('unJoinSent stores the' in link and 'unReadySent the remote token' in link and
     'cableToken;' not in link and 'cableRemoteToken;' not in link,
     'auto-role unexpectedly adds dedicated LinkState storage')
need('Link_Active() && !worldLoadPending' in game and 'Link_MatchReady()' in game,
     'level I/O begins before role match')
print('PASS: Pass 74 single LINK CABLE menu auto-negotiates P1/P2 with SRAM-neutral token+ACK discovery')
