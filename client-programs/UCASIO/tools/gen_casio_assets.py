#!/usr/bin/env python3
"""
Generate UCASIO (Casio CFX-9850G / 9850GB+ 3-Color LCD) assets:
  1. casio_vm_gen.h        (compiles casio_vm.c via vmcc.py --stack 512)
  2. default/SNAKE98.CAT   (3-Color Casio-BASIC Snake: Green snake, Orange food, Blue walls!)
  3. default/INVAD98.CAT   (3-Color Casio-BASIC Space Invaders: Orange aliens, Green ship, Blue shields!)
  4. default/BREAK98.CAT   (3-Color Casio-BASIC Breakout: Orange/Blue/Green brick layers!)
  5. default/DUEL98.CAT    (3-Color Casio-BASIC 1P/2P [NET2P] Lightcycle Duel!)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# KEY bitmask: 1=DOWN, 2=LEFT, 4=RIGHT, 8=UP, 16=A, 32=B

SNAKE98_CAT = """' SNAKE98 - Casio CFX-9850G 3-Color Snake!
LBL 1
CLS
BLUE RECT 0,9,128,2
BLUE RECT 0,62,128,2
BLUE RECT 0,9,2,55
BLUE RECT 126,9,2,55
ORANGE LOCATE 1,1,"SNAKE98"
GREEN LOCATE 14,1,"SC:"
X=40
Y=32
U=4
V=0
F=84
G=28
S=0
L=8
H=0
I=0
LBL 2
M(I)=X
M(I+64)=Y
I=I+1
IF I<64 THEN GOTO 2
ORANGE RECT F,G,4,4
GREEN LOCATE 17,1,S
LBL 10
K=KEY
IF (K&8) && V==0 THEN U=0
IF (K&8) && U==0 THEN V=-4
IF (K&1) && V==0 THEN U=0
IF (K&1) && U==0 THEN V=4
IF (K&2) && U==0 THEN V=0
IF (K&2) && V==0 THEN U=-4
IF (K&4) && U==0 THEN V=0
IF (K&4) && V==0 THEN U=4
X=X+U
Y=Y+V
IF X<4 || X>120 || Y<12 || Y>56 THEN GOTO 90
T=(H+64-L)%64
WHITE RECT M(T),M(T+64),4,4
M(H)=X
M(H+64)=Y
H=(H+1)%64
GREEN RECT X,Y,4,4
IF X==F && Y==G THEN GOTO 30
WAIT 4
GOTO 10
LBL 30
S=S+1
IF L<50 THEN L=L+3
BEEP 1040,35
GREEN LOCATE 17,1,S
F=4+(RND(29)*4)
G=12+(RND(11)*4)
ORANGE RECT F,G,4,4
WAIT 3
GOTO 10
LBL 90
BEEP 220,120
ORANGE LOCATE 6,4,"GAME OVER"
WAIT 45
GOTO 1
"""

INVAD98_CAT = """' INVAD98 - Casio CFX-9850G 3-Color Space Invaders!
LBL 1
CLS
BLUE LOCATE 1,1,"INVAD98"
GREEN LOCATE 14,1,"SC:"
P=60
B=0
C=0
E=12
F=14
D=2
S=0
T=0
I=0
LBL 2
M(I)=1
I=I+1
IF I<6 THEN GOTO 2
BLUE RECT 14,48,16,3
BLUE RECT 56,48,16,3
BLUE RECT 98,48,16,3
GREEN LOCATE 17,1,S
LBL 10
K=KEY
WHITE RECT P,56,9,5
IF (K&2) && P>4 THEN P=P-3
IF (K&4) && P<114 THEN P=P+3
GREEN RECT P,57,9,4
GREEN RECT P+3,55,3,2
IF C==0 && (K&24) THEN B=P+4
IF C==0 && (K&24) THEN C=53
IF C==53 THEN BEEP 960,25
IF C>0 THEN WHITE RECT B,C,2,4
IF C>0 THEN C=C-4
IF C<11 THEN C=0
IF C>0 THEN GREEN RECT B,C,2,4
I=0
LBL 20
IF M(I)==0 THEN GOTO 25
A=E+(I*16)
IF C>0 && ABS(B-(A+4))<6 && ABS(C-(F+3))<5 THEN GOTO 30
LBL 25
I=I+1
IF I<6 THEN GOTO 20
GOTO 40
LBL 30
WHITE RECT A,F,10,6
WHITE RECT B,C,2,4
M(I)=0
C=0
S=S+10
BEEP 620,40
GREEN LOCATE 17,1,S
LBL 40
T=T+1
IF T<3 THEN GOTO 55
T=0
WHITE RECT 2,F,124,7
E=E+D
IF E>28 THEN D=-2
IF E>28 THEN F=F+4
IF E<4 THEN D=2
IF E<4 THEN F=F+4
IF F>40 THEN F=14
W=0
I=0
LBL 45
IF M(I)==1 THEN ORANGE RECT E+(I*16),F,9,5
IF M(I)==1 THEN ORANGE RECT E+(I*16)+2,F+5,5,1
IF M(I)==1 THEN W=W+1
I=I+1
IF I<6 THEN GOTO 45
IF W==0 THEN GOTO 60
LBL 55
WAIT 2
GOTO 10
LBL 60
BEEP 1200,80
F=14
E=12
I=0
LBL 62
M(I)=1
I=I+1
IF I<6 THEN GOTO 62
GOTO 10
"""

BREAK98_CAT = """' BREAK98 - Casio CFX-9850G 3-Color Breakout!
LBL 1
CLS
ORANGE LOCATE 1,1,"BREAK98"
GREEN LOCATE 14,1,"SC:"
P=54
X=64
Y=48
U=2
V=-2
S=0
I=0
LBL 2
M(I)=1
I=I+1
IF I<24 THEN GOTO 2
I=0
LBL 3
R=I/8
C=I%8
IF R==0 THEN ORANGE RECT 4+(C*15),12,13,4
IF R==1 THEN BLUE RECT 4+(C*15),18,13,4
IF R==2 THEN GREEN RECT 4+(C*15),24,13,4
I=I+1
IF I<24 THEN GOTO 3
GREEN LOCATE 17,1,S
LBL 10
K=KEY
WHITE RECT P,58,20,3
IF (K&2) && P>2 THEN P=P-4
IF (K&4) && P<106 THEN P=P+4
BLUE RECT P,58,20,3
WHITE RECT X,Y,3,3
X=X+U
Y=Y+V
IF X<2 THEN U=2
IF X>123 THEN U=-2
IF Y<10 THEN V=2
IF Y>=55 && Y<=59 && X+3>=P && X<=P+20 THEN V=-2
IF Y>=55 && Y<=59 && X+3>=P && X<=P+20 THEN BEEP 800,25
IF Y>61 THEN GOTO 80
IF Y<12 || Y>29 THEN GOTO 35
R=(Y-12)/6
C=(X-4)/15
IF R>=0 && R<3 && C>=0 && C<8 THEN GOTO 25
GOTO 35
LBL 25
I=(R*8)+C
IF M(I)==0 THEN GOTO 35
M(I)=0
WHITE RECT 4+(C*15),12+(R*6),13,4
V=-V
S=S+1
BEEP 1100,30
GREEN LOCATE 17,1,S
IF S%24==0 THEN GOTO 1
LBL 35
ORANGE RECT X,Y,3,3
WAIT 2
GOTO 10
LBL 80
BEEP 220,90
X=64
Y=48
V=-2
WAIT 20
GOTO 10
"""

DUEL98_CAT = """' DUEL98 - Casio CFX-9850G 3-Color 1P/2P [NET2P] Lightcycle Duel!
LBL 1
CLS
GREEN RECT 0,9,128,2
GREEN RECT 0,62,128,2
GREEN RECT 0,9,2,55
GREEN RECT 126,9,2,55
ORANGE LOCATE 1,1,"P1:"
BLUE LOCATE 14,1,"P2:"
O=0
Q=0
LBL 2
WHITE RECT 2,11,124,51
ORANGE LOCATE 4,1,O
BLUE LOCATE 17,1,Q
I=0
LBL 3
M(I)=0
I=I+1
IF I<256 THEN GOTO 3
A=24
B=36
U=4
V=0
C=100
D=36
W=-4
Z=0
LBL 10
K=KEY
IF (K&8) && V==0 THEN U=0
IF (K&8) && U==0 THEN V=-4
IF (K&1) && V==0 THEN U=0
IF (K&1) && U==0 THEN V=4
IF (K&2) && U==0 THEN V=0
IF (K&2) && V==0 THEN U=-4
IF (K&4) && U==0 THEN V=0
IF (K&4) && V==0 THEN U=4
J=KEY2
IF (J&256)==0 THEN GOTO 15
IF (J&8) && Z==0 THEN W=0
IF (J&8) && W==0 THEN Z=-4
IF (J&1) && Z==0 THEN W=0
IF (J&1) && W==0 THEN Z=4
IF (J&2) && W==0 THEN Z=0
IF (J&2) && Z==0 THEN W=-4
IF (J&4) && W==0 THEN Z=0
IF (J&4) && Z==0 THEN W=4
GOTO 20
LBL 15
IF C<12 && W<0 THEN W=0
IF C<12 && W==0 THEN Z=4
IF C>112 && W>0 THEN W=0
IF C>112 && W==0 THEN Z=-4
IF D<18 && Z<0 THEN Z=0
IF D<18 && Z==0 THEN W=-4
IF D>50 && Z>0 THEN Z=0
IF D>50 && Z==0 THEN W=4
LBL 20
A=A+U
B=B+V
C=C+W
D=D+Z
IF A<4 || A>120 || B<12 || B>56 THEN GOTO 80
IF C<4 || C>120 || D<12 || D>56 THEN GOTO 85
ORANGE RECT A,B,4,4
BLUE RECT C,D,4,4
WAIT 3
GOTO 10
LBL 80
Q=Q+1
BEEP 320,80
WAIT 30
GOTO 2
LBL 85
O=O+1
BEEP 880,80
WAIT 30
GOTO 2
"""


def build_vm_header():
    src = ROOT / "casio_vm.c"
    out_prefix = ROOT / "casio_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(src), "-o", str(out_prefix),
         "--prefix", "CASIO_VM", "--stack", "1024"],
        check=True,
    )
    code = (ROOT / "casio_vm_gen.code.bin").read_bytes()
    data = (ROOT / "casio_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "casio_vm_gen.h").read_text()

    nz = [i for i, b in enumerate(data) if b != 0]
    init_off = nz[0] if nz else 0
    init_end = (nz[-1] + 1) if nz else 1
    init_slice = data[init_off:init_end]

    lines = [
        "/* Auto-generated by tools/gen_casio_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_in.rstrip(),
        "",
        f"#define CASIO_VM_DATA_INIT_OFF {init_off}u",
        f"#define CASIO_VM_DATA_INIT_LEN {len(init_slice)}u",
        f"static const uint8_t casio_vm_code[{len(code)}] PROGMEM = {{",
    ]
    for i in range(0, len(code), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in code[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t casio_vm_data_init[{len(init_slice)}] PROGMEM = {{")
    for i in range(0, len(init_slice), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in init_slice[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "casio_vm_gen.h").write_text("\n".join(lines) + "\n")
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"casio_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated casio_vm_gen.h: code={len(code)} B, data={len(data)} B, total={len(code)+len(data)} B (init={len(init_slice)} B)")


def main():
    build_vm_header()
    d = ROOT / "default"
    for fn, text in [
        ("SNAKE98.CAT", SNAKE98_CAT),
        ("INVAD98.CAT", INVAD98_CAT),
        ("BREAK98.CAT", BREAK98_CAT),
        ("DUEL98.CAT", DUEL98_CAT),
    ]:
        raw = text.strip().encode("ascii") + b"\n"
        (d / fn).write_bytes(raw)
        print(f"Generated default/{fn}: {len(raw)} B")


if __name__ == "__main__":
    main()
