"""Mode 748 browser wire constants. All multibyte payload integers are LE."""
import struct

VERSION, TUNNEL = 2, 11
HEADER = struct.Struct('<BBHI')
ENVELOPE = struct.Struct('>HBH')
HELLO, POLL = 0x20, 0x21
SESSION, COMMAND, IDLE, ERROR = 0xA0, 0xA1, 0xA2, 0xFF
CLEAR, ROW_MODE, TEXT, IMAGE, PALETTE = range(1, 6)
NONE, UP, DOWN, PAGE_UP, PAGE_DOWN, NEXT, PREV, ACTIVATE, BACK, RELOAD, HOME, TYPE, BACKSPACE, URL, SUBMIT, TOGGLE_IMAGE = range(16)
KEY, POINTER, CLICK = range(16,19)
COLS, ROWS, HEIGHT = 64, 28, 224
MAX_REQUEST, MAX_REPLY = 24, 80
# BBGGGRRR color bytes. The image encoder quantizes to exactly these colors.
PORT_PALETTE = bytes((0, 255, 7, 56, 192, 63, 248, 199))
RGB_PALETTE = ((0,0,0),(255,255,255),(255,0,0),(0,255,0),
               (0,0,255),(255,255,0),(0,255,255),(255,0,255))

def header(kind, sequence, session, body=b''):
    result = HEADER.pack(VERSION, kind, sequence, session) + body
    if len(result) > MAX_REPLY:
        raise ValueError('oversized browser packet')
    return result

def text(row, value, inverse=False, col=0):
    if not 0<=row<ROWS or not 0<=col<COLS:raise ValueError('Text position outside display')
    value = value.encode('ascii')[:COLS-col]
    if not value:raise ValueError('Empty text span')
    return bytes((TEXT,row,col,int(inverse),len(value))) + value

def pack_pixels(values):
    """Mode 748 row mode 5 packs eight 3bpp pixels into three bytes."""
    if len(values) % 8:
        raise ValueError('pixel count must be a multiple of eight')
    out = bytearray()
    for i in range(0,len(values),8):
        a,b,c,d,e,f,g,h = values[i:i+8]
        if max(a,b,c,d,e,f,g,h)>7 or min(a,b,c,d,e,f,g,h)<0:
            raise ValueError('palette index outside 0..7')
        out.extend((((g>>2)<<7)|(a<<4)|((g>>1&1)<<3)|b,
                    ((g&1)<<7)|(c<<4)|((h>>2)<<3)|d,
                    ((h&2)<<6)|(e<<4)|((h&1)<<3)|f))
    return bytes(out)
