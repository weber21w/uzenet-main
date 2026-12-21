#!/bin/sh
# builds and runs escape.c: escape.sh WORK_DIR [segment left out heading speed policy]
T=$(cd "$(dirname "$0")" && pwd); W=$1; shift; mkdir -p "$W/avr"
cat > "$W/avr/pgmspace.h" <<E
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const unsigned char *)(p))
#define pgm_read_word(p) (*(const unsigned short *)(p))
#define memcpy_P memcpy
E
python3 -I - "$T/../RoadDemo.c" > "$W/road_part.inc" <<'E'
import sys, re
s = open(sys.argv[1]).read()
cut = lambda a, b: s[s.index(a):s.index(b, s.index(a))]
print('enum{ SPR_TREE, SPR_SIGN_R, SPR_BUSH, SPR_SIGN_L };\n#define MM_H 18')
print(cut('enum{ BG_NONE', 'void advance(').replace('#include "data/track.inc"', '#include "%s/data/track.inc"' % sys.argv[1].rsplit('/', 1)[0]))
print(cut('static inline bool due(', '/* The minimap'))
print(cut('static u8 seg_corner(', '/* ---', ))
E
cc -O2 -w $DEFS -I"$W" -I"$T/.." -o "$W/escape" "$T/escape.c" -lm && "$W/escape" "$@"
