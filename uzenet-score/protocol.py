TUNNEL_ELO = 7
TUNNEL_SCORE = TUNNEL_ELO

# AVR -> Room. Room authenticates UID/ROM/RSVP before forwarding anything.
CMD_REPORT = 0x01      # [01][rsvp_id][LOSS|DRAW|WIN]
CMD_SELF = 0x02        # [02]
CMD_TOP = 0x03         # [03][count 1..8]

RESULT_LOSS = 0
RESULT_DRAW = 1
RESULT_WIN = 2

# Room -> AVR immediate result-state response.
R_STATE = 0x80
STATE_SUBMITTED = 0
STATE_WAITING = 1
STATE_INVALID = 2
STATE_NOT_RATABLE = 3
STATE_CONFLICT = 4

# Score sidecar -> AVR persisted responses.
R_RESULT = 0x81
R_SELF = 0x82
R_TOP = 0x83

STATUS_OK = 0
STATUS_DISABLED = 1
STATUS_ERROR = 2
STATUS_UNRATED = 3

# Simple authenticated high-score commands.  Board 0 is the default board, so
# a one-board game can submit only an unsigned 32-bit score.
CMD_SCORE = 0x10          # [10][score:u32] (board 0)
CMD_SCORE_BOARD = 0x11    # [11][board:u8][score:u32]
CMD_SCORE_TOP = 0x12      # [12][board:u8][count 1..8]

R_SCORE = 0x90
R_SCORE_TOP = 0x91
SCORE_STATUS_OK = 0
SCORE_STATUS_DUPLICATE = 1
SCORE_STATUS_DISABLED = 2
SCORE_STATUS_INVALID = 3
SCORE_STATUS_ERROR = 4

# Room -> score sidecar. These opcodes never appear on the AVR wire.
SVC_MATCH = 0x40
SVC_SELF = 0x41
SVC_TOP = 0x42
SVC_SCORE = 0x50
SVC_SCORE_TOP = 0x51

# Correlated control-plane RPCs; legacy score commands remain unchanged.
SVC_SCORE_RPC = 0x52
SVC_SCORE_TOP_RPC = 0x53
R_SCORE_RPC = 0x92
R_SCORE_TOP_RPC = 0x93
