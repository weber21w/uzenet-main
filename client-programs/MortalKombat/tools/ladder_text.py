"""Draw ladder labels at final display resolution, without resampling glyphs."""
from PIL import ImageDraw
# Five columns, seven rows; every stroke occupies whole display pixels.
FONT={
'A':['01110','10001','10001','11111','10001','10001','10001'],
'B':['11110','10001','10001','11110','10001','10001','11110'],
'C':['01111','10000','10000','10000','10000','10000','01111'],
'D':['11110','10001','10001','10001','10001','10001','11110'],
'E':['11111','10000','10000','11110','10000','10000','11111'],
'G':['01111','10000','10000','10111','10001','10001','01111'],
'H':['10001','10001','10001','11111','10001','10001','10001'],
'I':['11111','00100','00100','00100','00100','00100','11111'],
'J':['00111','00010','00010','00010','10010','10010','01100'],
'K':['10001','10010','10100','11000','10100','10010','10001'],
'L':['10000','10000','10000','10000','10000','10000','11111'],
'M':['10001','11011','10101','10101','10001','10001','10001'],
'N':['10001','11001','11001','10101','10011','10011','10001'],
'O':['01110','10001','10001','10001','10001','10001','01110'],
'P':['11110','10001','10001','11110','10000','10000','10000'],
'R':['11110','10001','10001','11110','10100','10010','10001'],
'S':['01111','10000','10000','01110','00001','00001','11110'],
'T':['11111','00100','00100','00100','00100','00100','00100'],
'U':['10001','10001','10001','10001','10001','10001','01110'],
'Y':['10001','10001','01010','00100','00100','00100','00100'],
'Z':['11111','00001','00010','00100','01000','10000','11111'],
'1':['00100','01100','00100','00100','00100','00100','01110'],
'2':['01110','10001','00001','00010','00100','01000','11111'],
'3':['11110','00001','00001','01110','00001','00001','11110'],
'-':['00000','00000','00000','11111','00000','00000','00000']}
CENTERS=(390,363,335,308,280,253,225,189,161,134,92,55)
def width(text):return sum(4 if ch==' ' else 6 for ch in text)-1

def draw_text(draw,text,y,color,center=111):
    x=center-width(text)//2
    for ch in text:
        if ch==' ':x+=4;continue
        for yy,row in enumerate(FONT[ch]):
            for xx,bit in enumerate(row):
                if bit=='1':draw.point((x+xx,y+yy),fill=color)
        x+=6

def redraw(image,order,names):
    image=image.copy();draw=ImageDraw.Draw(image)
    draw_text(draw,'BATTLE PLAN',20,(0,0,0),81)
    draw_text(draw,'BATTLE PLAN',19,(255,0,0),80)
    labels=[('SONYA BLADE' if f==3 else names[f]) for f in order]+['MIRROR MATCH','ENDURANCE 1','ENDURANCE 2','ENDURANCE 3','GORO','SHANG TSUNG']
    for center,label in zip(CENTERS,labels):
        lines=label.split() if width(label)>55 else [label]
        assert len(lines)<=2 and all(width(line)<=55 for line in lines),label
        top=center-(7 if len(lines)==2 else 3)
        for i,line in enumerate(lines):draw_text(draw,line,top+i*8+1,(0,0,0),112)
        for i,line in enumerate(lines):draw_text(draw,line,top+i*8,(255,255,255))
    return image
