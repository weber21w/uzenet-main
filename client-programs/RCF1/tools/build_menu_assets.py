"""Pack reusable menu glyphs/layouts on SD, including car stat bars."""
from pathlib import Path
import runpy,re
root=Path(__file__).resolve().parents[1]
font=runpy.run_path(str(root/'tools/build_banner_tiles.py'))['FONT5']
groups=[
    'RCF1 LOCAL UZENET A START',
    'MODE SOLO HOST JOIN UZENET AI EASY NORMAL HARD CAM CENTER AHEAD FAR EVENT SINGLE GRAND PRIX A NEXT B BACK',
    'WAITING FOR HOST LINK ERROR B BACK START - OTHERS LATE JOIN CONNECTING MODULE TO UZENET RACE IN PROGRESS STARTING RACE RETRYING CONNECTION',
    'CAR SETUP TOP SPEED ACCELERATION GRIP POINTS COST START RACE A BUY GP OF MAX WAITING SINGLE RACE',
    'PAUSED ONLINE CONTINUE QUIT A SELECT START BACK']
chars=[''.join(sorted(set(s)-{' '})) for s in groups]
chars[3]+='0123456789'
assert all(len(s)<=32 for s in chars),chars
bank=bytearray((root/'assets/results_bank.bin').read_bytes()[:3072])
final=bytearray(bank[2048:2848]);final[32+7:32+20]=bytes(13)
analysis_chars='ABCEILMNOPRSTY0123456789'
word='SERIES TOTAL';start=7+(13-len(word))//2
final[32+start:32+start+len(word)]=bytes(0 if c==' ' else 128+analysis_chars.index(c) for c in word)
final_offset=len(bank);bank+=final
name_font_offset=len(bank)
for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789':
    columns=font[ord(c)-65 if c.isalpha() else 26+int(c)]
    bank+=bytes(255 if 1<=x<=5 and y<7 and columns[x-1]&(1<<y) else 0 for y in range(8) for x in range(8))
name_layout_offset=len(bank)
drivers=bytearray(800)
for car in range(4):
    top=3+5*car
    for y in range(top,top+4):drivers[y*32+1:y*32+27]=bytes([2+car])*26
    drivers[(top+1)*32+3]=128+24+car
bank+=drivers
art_offset=len(bank)
for group,s in enumerate(chars):
    art=bytearray()
    for c in s:
        columns=[8]*5 if c=='-' else font[ord(c)-65 if c.isalpha() else 26+int(c)]
        art+=bytes(255 if 1<=x<=5 and y<7 and columns[x-1]&(1<<y) else 0 for y in range(8) for x in range(8))
    if group==3:
        assert len(s)==30
        art+=bytes(16 if 1<=x<=6 and 2<=y<=5 else 0 for y in range(8) for x in range(8))
        art+=bytes(255 if ((y in (1,6) and 1<=x<=6) or (x in (1,6) and 1<=y<=6)) else 0 for y in range(8) for x in range(8))
    bank+=art+bytes(2048-len(art))
layout_offset=len(bank);layouts=[]
def layout(group):
    m=bytearray(800)
    for y in (0,23):
        for x in range(28): m[y*32+x]=(x//2)&1
    def text(x,y,s):
        m[y*32+x:y*32+x+len(s)]=bytes(0 if c==' ' else 128+chars[group].index(c) for c in s)
    return m,text
m,t=layout(0);t(12,4,'RCF1');t(10,9,'LOCAL');t(10,12,'UZENET');t(10,21,'A START');layouts.append(m)
for event in range(2):
 for camera in range(3):
  for difficulty in range(3):
   for mode in range(4):
    m,t=layout(1)
    for y,name,value in [(6,'MODE',('SOLO','HOST','JOIN','UZENET')[mode]),
        (10,'AI',('EASY','NORMAL','HARD')[difficulty]),(14,'CAM',('CENTER','AHEAD','FAR')[camera]),
        (18,'EVENT',('SINGLE','GRAND PRIX')[event])]:
        t(4,y,name);t(13,y,value)
    t(4,21,'A NEXT');t(17,21,'B BACK');layouts.append(m)
for name in ('WAITING FOR HOST','LINK ERROR'):
 m,t=layout(2);t((28-len(name))//2,9,name);t(9,15,'B BACK');layouts.append(m)
for ready in range(2):
 for gp in range(2):
    m,t=layout(3)
    t(5,1,'GP 00 RACE 0 OF 3' if gp else 'SINGLE RACE')
    t(9,2,'CAR SETUP');t(4,4,'POINTS');t(12,4,'000')
    for y,s in [(6,'TOP SPEED'),(10,'ACCELERATION'),(14,'GRIP')]:t(4,y,s)
    t(4,18,'COST');t(11,18,'MAX')
    t(4,20,'A BUY');t(4,22,'WAITING' if ready else 'START RACE');layouts.append(m)
m,t=layout(4);t(11,5,'PAUSED');t(10,9,'BACK');t(10,17,'QUIT');t(5,21,'A SELECT B BACK');layouts.append(m)
m,t=layout(4);t(8,5,'ONLINE PAUSED');t(10,9,'BACK');t(10,17,'QUIT');t(5,21,'A SELECT B BACK');layouts.append(m)
m,t=layout(2);t(10,9,'WAITING');t(2,15,'START - OTHERS LATE JOIN');t(11,19,'B BACK');layouts.append(m)
m,t=layout(4);t(10,9,'CONTINUE');t(10,17,'QUIT');t(5,21,'A SELECT B BACK');layouts.append(m)
assert len(layouts)==83
for name in ('CONNECTING MODULE','RACE IN PROGRESS','STARTING RACE','RETRYING CONNECTION','CONNECTING TO UZENET'):
 m,t=layout(2);t((28-len(name))//2,9,name);t(9,15,'B BACK');layouts.append(m)
bank+=b''.join(layouts)
preview_offset=len(bank)
for mode in range(3):
    entries=[]
    def preview_text(x,y,s,color=255):
        for i,c in enumerate(s):
            if c!=' ':entries.append((x+i,y,26+int(c) if c.isdigit() else ord(c)-65,color))
    if mode==2: preview_text(2,3,'GP'); entries.append((5,3,252,255))
    preview_text(9,3,'L R',63);preview_text(12,3,'TRACK')
    entries += [(18,3,253,255),(19,3,254,255)]
    preview_text(10,4,('NORMAL','MIRROR','3 RACES')[mode])
    if mode!=2: preview_text(1,22,'SELECT',63)
    preview_text(9,22,'A SETUP',63);preview_text(21,22,'B BACK')
    entries.sort(key=lambda e:(e[1],e[0]));assert len(entries)<=32
    block=bytes(v for e in entries for v in e)+bytes((255,255,255,255))
    bank+=block+bytes(132-len(block))
bank+=bytes(-len(bank)%512)
assert 0x8000+len(bank)<=0x20000,'menu bank overlaps audio bank'
(root/'assets/results_bank.bin').write_bytes(bank)
p=root/'assets/results_assets.h';h=p.read_text(encoding='utf-8')
h=re.sub(r'RCP_RESULTS_SECTORS \d+u',f'RCP_RESULTS_SECTORS {len(bank)//512}u',h)
h=re.sub(r'RCP_RESULTS_SUM16 \d+u',f'RCP_RESULTS_SUM16 {sum(bank)&65535}u',h)
p.write_text(h,encoding='utf-8')
(root/'assets/menu_assets.h').write_text('#pragma once\n'+
    f'#define RCP_MENU_ART_SPI {0x8000+art_offset}UL\n#define RCP_MENU_LAYOUT_SPI {0x8000+layout_offset}UL\n'+
    f'#define RCP_PREVIEW_TEXT_SPI {0x8000+preview_offset}UL\n'+
    f'#define RCP_RESULTS_FINAL_LAYOUT_SPI {0x8000+final_offset}UL\n'+
    f'#define RCP_NAME_FONT_SPI {0x8000+name_font_offset}UL\n#define RCP_NAME_LAYOUT_SOURCE_SPI {0x8000+name_layout_offset}UL\n'+
    f'#define RCP_MENU_DIGIT {len(chars[3])-10}u\n',encoding='utf-8')
print(f'Menu/results SD bank: {len(bank)} bytes; {len(layouts)} templates, five 32-tile atlases; font counts {[len(s) for s in chars]}')
