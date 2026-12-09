#!/usr/bin/env python3
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[1]
REPO=ROOT.parent
sys.path.insert(0,str(ROOT))
import protocol
header=(REPO/'uzenet-room/uzenet_compact_protocol.h').read_text()
pairs={
 'UN_TUNNEL_ELO':protocol.TUNNEL_ELO,
 'UN_ELO_CMD_REPORT':protocol.CMD_REPORT,
 'UN_ELO_CMD_SELF':protocol.CMD_SELF,
 'UN_ELO_CMD_TOP':protocol.CMD_TOP,
 'UN_ELO_RESULT_LOSS':protocol.RESULT_LOSS,
 'UN_ELO_RESULT_DRAW':protocol.RESULT_DRAW,
 'UN_ELO_RESULT_WIN':protocol.RESULT_WIN,
 'UN_ELO_R_STATE':protocol.R_STATE,
 'UN_ELO_R_RESULT':protocol.R_RESULT,
 'UN_ELO_R_SELF':protocol.R_SELF,
 'UN_ELO_R_TOP':protocol.R_TOP,
 'UN_ELO_STATE_SUBMITTED':protocol.STATE_SUBMITTED,
 'UN_ELO_STATE_WAITING':protocol.STATE_WAITING,
 'UN_ELO_STATE_INVALID':protocol.STATE_INVALID,
 'UN_ELO_STATE_NOT_RATABLE':protocol.STATE_NOT_RATABLE,
 'UN_ELO_STATE_CONFLICT':protocol.STATE_CONFLICT,
 'UN_ELO_STATUS_OK':protocol.STATUS_OK,
 'UN_ELO_STATUS_DISABLED':protocol.STATUS_DISABLED,
 'UN_ELO_STATUS_ERROR':protocol.STATUS_ERROR,
 'UN_ELO_STATUS_UNRATED':protocol.STATUS_UNRATED,
 'UN_SCORE_CMD_SUBMIT':protocol.CMD_SCORE,
 'UN_SCORE_CMD_SUBMIT_BOARD':protocol.CMD_SCORE_BOARD,
 'UN_SCORE_CMD_TOP':protocol.CMD_SCORE_TOP,
 'UN_SCORE_R_SUBMIT':protocol.R_SCORE,
 'UN_SCORE_R_TOP':protocol.R_SCORE_TOP,
 'UN_SCORE_STATUS_OK':protocol.SCORE_STATUS_OK,
 'UN_SCORE_STATUS_DUPLICATE':protocol.SCORE_STATUS_DUPLICATE,
 'UN_SCORE_STATUS_DISABLED':protocol.SCORE_STATUS_DISABLED,
 'UN_SCORE_STATUS_INVALID':protocol.SCORE_STATUS_INVALID,
 'UN_SCORE_STATUS_ERROR':protocol.SCORE_STATUS_ERROR,
}
for name,want in pairs.items():
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(0x[0-9A-Fa-f]+|\d+)\s*$',header,re.M)
    assert m, f'missing C constant {name}'
    got=int(m.group(1),0)
    assert got==want, f'{name}: C={got:#x} Python={want:#x}'
print('PASS: AVR/Room and Python Elo/high-score wire constants are synchronized')
