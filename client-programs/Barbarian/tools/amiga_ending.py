"""Replace the audited SDL boss/ending differences with the supplied source."""
from pathlib import Path
import re,hashlib,json
R=Path(__file__).resolve().parents[1]
def block(text,pattern,index=0):
 matches=list(re.finditer(pattern,text));m=matches[index];end=m.end();depth=1
 while depth:
  depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return m.start(),end
def restore_ending(part,text):
 source=(R/'reference/amiga-remake/barbarian.c').read_text()
 for anchor in ['if(xA < 29){','if(xAttB > xTA && xAttB <= xTA + 2){',
                'if(xAttB >= xGA && xAttB <= xGA + 2){','if(xA <= xB + 4){',
                'xB = 13: xA = 20','xB = 8: xA = 36','if(xA <= 33){']:
  assert anchor in source,anchor
 condition=r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*sorcier\s*==\s*1\s*\)\s*\{'
 if part=='pre_a':
  a,b=block(text,condition,1);text=text[:a]+'if(GOTOU==0&&sorcier==1){ BarbarianBossDamage(g,&ctx); }'+text[b:]
  a,b=block(text,condition);text=text[:a]+'if(GOTOU==0&&sorcier==1){ GOTOU=23; }'+text[b:]
  text=re.sub(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*jeu\s*==\s*2\s*\)\s*\{\s*GOTOU\s*=\s*23\s*;\s*\}','',text,count=1)
  # Both solo round-exit orientations enter the same original boss scene.
  text=text.replace('xA = 35, xB = 6;','xA = 36, xB = 8;')
  text=text.replace('reftempsB = temps;\n                          //couleurok = 0;\n                          GOTOU = 26;',
                    'reftempsB = temps;\n                          GOTOU = 35;')
 if part=='post_a_pre_b':
  a,b=block(text,r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*entreesorcier\s*==\s*1\s*\)\s*\{')
  text=text[:a]+'''if(GOTOU==0&&entreesorcier==1){
    if(xA<=33){ entreesorcier=0;GOTOU=26; }
    if(GOTOU==0){ levier1=4;GOTOU=25; }
}'''+text[b:]
  a,b=block(text,r'if\s*\(\s*sorcier\s*==\s*1\s*\|\|\s*marianna\s*==\s*1\s*\)\s*\{')
  text=text[:a]+'''if(GOTOU==0&&sorcier==1){
    sangB=0;
    if(xA<=xB+4){
        joueurB=85;joueurA=84;spriteB=57;spriteA=42;
        xB=13;xA=20;Boccupe=1;Aoccupe=1;reftempsB=temps;jeu=2;GOTOU=35;
    }
    if(GOTOU==0&&Boccupe==1){GOTOU=24;}
    if(GOTOU==0){sangB=0;GOTOU=21;}
}'''+text[b:]
 return text
