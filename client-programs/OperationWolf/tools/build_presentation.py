"""Pack SMS presentation artwork with native text and a 30 Hz intro stream.

Only cutscene pixels are sampled offline. Combat continues to execute native
simulation code; these records never supply a game state or a game input.
"""
from collections import Counter
import hashlib,json,struct,textwrap
from pathlib import Path
from PIL import Image,ImageDraw
from build_hud import ROWS
from extract_assets import ROOT,OUT,rgb332,dac_rgb
ASSET=ROOT/'assets/presentation';REF=ASSET/'reference';STRIDE=7680
NAMES=('COMMUNICATION CENTER','JUNGLE','VILLAGE','AMMUNITION DUMP','PRISON CAMP','AIRPORT')
ENTRIES=("CUT OFF THE ENEMY COMMUNICATIONS. DON'T LET THEM CALL FOR HELP.",
 'EXTRACT INFORMATION ABOUT THE PRISON CAMP LOCATION FROM THE ENEMY.',
 'DEFEAT ALL THE ENEMIES AND THEN TAKE A REST.',
 'WARNING! THE ENEMY HAS LOCATED YOU!',
 'THERE ARE 5 PRISONERS. RESCUE THEM.',
 'RESCUE THE PRISONERS. GET AWAY IN THE AIRPLANE.')
POST=(
 'SUCCEEDED IN DEMOLISHING THE COMMUNICATION CENTER AND CUT OFF THE ENEMY FROM RESCUE.',
 'THE LOCATION OF THE PRISON CAMP WAS EXTRACTED FROM THE ENEMY.',
 'THE VILLAGE IS FREED AND YOU RECOVER FROM INJURY.',
 'THE AMMUNITION DUMP RAID WAS SUCCESSFUL. NOW YOU HAVE A NEW SUPPLY.',
 'SUCCEEDED IN FREEING THE PRISONERS.',
 'A SUCCESSFUL GETAWAY. SUCCEEDED IN FREEING 5 PRISONERS.')
ENDS=("YOU HAVE FAILED YOUR MISSION! DON'T BOTHER COMING HOME.",
 'NOT VERY SATISFACTORY! BUT YOU CAN HAVE ANOTHER CHANCE.',
 'WELL DONE! I HOPE YOU DO YOUR NEXT MISSION JUST AS WELL.',
 'SPLENDID! YOU ARE A REAL PRO COMBATANT.')

def text(im,s,y,color=(255,255,255),center=True):
 d=ImageDraw.Draw(im);glyphs=[]
 punctuation={'.':[0,0,0,0,0,4,4],',':[0,0,0,0,4,4,8],"' ":[0]*7,
 '!':[4,4,4,4,4,0,4],"'":[4,4,8,0,0,0,0],'-':[0,0,0,31,0,0,0],
 '?':[14,17,1,2,4,0,4]}
 for c in s:
  if c==' ':glyphs.append(([],3));continue
  rows=[4]*7 if c=='I'else ROWS.get(c,punctuation.get(c))
  assert rows is not None,c
  pts=[(x,dy)for dy,b in enumerate(rows)for x in range(5)if b&(16>>x)]
  left=min(x for x,_ in pts);width=max(x for x,_ in pts)-left+2
  glyphs.append(([(x-left,dy)for x,dy in pts],width))
 width=sum(w for _,w in glyphs)-1;assert width<=128,(s,width)
 x=(128-width)//2 if center else 0
 for pts,w in glyphs:
  for dx,dy in pts:d.point((x+dx,y+dy),fill=color)
  x+=w

def hud_lines(s):
 # The scanout stores 28 cells but emits only 26. Punctuation is omitted
 # because the existing native font contains letters/digits/space only.
 s=''.join(c for c in s if c.isalnum()or c==' ')
 return textwrap.wrap(s,26)
def hud_map(lines):
 assert len(lines)<=3,lines
 result=bytearray(84)
 for row,line in enumerate(lines):
  assert len(line)<=26,line
  for x,c in enumerate(line):result[row*28+x]=1+int(c)if c.isdigit()else 11+ord(c)-65 if c!=' 'else 0
 return result

def pack(im,palette=None):
 canvas=Image.new('RGB',(128,112));canvas.paste(im,(0,8))
 colors=[rgb332(c)for c in canvas.getdata()]
 if palette is None:
  palette=[0,255,63]
  for c,_ in Counter(colors).most_common():
   if c not in palette:palette.append(c)
   if len(palette)==16:break
  palette +=[0]*(16-len(palette))
 def distance(a,b):return sum((x-y)**2 for x,y in zip(dac_rgb(a),dac_rgb(b)))
 mapping={c:min(range(16),key=lambda i:distance(c,palette[i]))for c in set(colors)}
 indices=[mapping[c]for c in colors]
 return bytes(indices[i]<<4|indices[i+1]for i in range(0,len(indices),2)),bytes(palette)

def generate():
 OUT.mkdir(parents=True,exist_ok=True);cards=[];previews=OUT/'presentation';previews.mkdir(exist_ok=True)
 def add(name,im,caption,duration,next_id,cue=255,animated=False,full=False):
  lines=hud_lines(caption)if isinstance(caption,str)else caption
  if len(lines)>3:
   assert len(lines)==4,lines
   text(im,lines.pop(0),64)
  if full:
   colors=Counter(rgb332(c)for c in im.getdata());palette=[0]+[v for v,_ in colors.most_common()if v]
   assert len(palette)<=16;palette+=[0]*(16-len(palette));pixels,palette=pack(im,palette)
   pixels=pixels[8*64:]+bytes(8*64)
  else:pixels,palette=pack(im)
  metadata=struct.pack('<BBHHBB',0,next_id,duration,0,int(animated),cue)
  card=pixels+palette+metadata+hud_map(lines)
  card+=bytes(STRIDE-len(card));cards.append(card)
  if full:
   im.resize((256,168),Image.Resampling.NEAREST).crop((0,0,256,167)).save(previews/(name+'.png'))
   return len(cards)
  preview=im.resize((256,144),Image.Resampling.NEAREST)
  # A native HUD preview uses exactly the ROM tiles including their 8th row.
  tiles=(OUT/'hud_tiles.bin').read_bytes();native=Image.new('RGB',(256,167));native.paste(preview)
  for row,line in enumerate(lines):
   m=hud_map([line])
   for x,t in enumerate(m[:26]):
    tile=Image.new('RGB',(8,8));tile.putdata([tuple(round(c)for c in dac_rgb(v))for v in tiles[t*64:t*64+64]])
    native.paste(tile,(24+x*8,144+row*8))
  native.save(previews/(name+'.png'))
  return len(cards)
 # Restrict the intro to its own source script. Remove any stale later probes.
 timing=json.loads((REF/'intro/timing.json').read_text());intro_fields=344
 source_frames=[Image.open(REF/'intro'/f'{f:03}.png').convert('RGB').crop((0,0,256,144)).resize((128,72),Image.Resampling.NEAREST)for f in range(0,intro_fields,2)]
 source_frames[0]=source_frames[1].copy()
 # Stable palette prevents fades in the source capture from changing indices.
 histogram=Counter(rgb332(c)for im in source_frames for c in im.getdata());intro_palette=[0,255,63]
 for c,_ in histogram.most_common():
  if c not in intro_palette:intro_palette.append(c)
  if len(intro_palette)==16:break
 frames=[pack(im,intro_palette)[0]for im in source_frames]
 add('intro',source_frames[0],['OPERATION INITIATED','RESCUE THE PRISONERS'],intro_fields,2,34,True)
 cards[0]=frames[0]+bytes(intro_palette)+cards[0][7184:]
 # Six original mission thumbnails, enlarged into the available grid. Original
 # enemy-type counters are deliberately omitted, as in the combat HUD.
 order=(4,2,0,5,3,1);short=('CAMP','VILLAGE','COMMS','AIRPORT','AMMO','JUNGLE')
 for stage in range(6):
  original=Image.open(REF/f'brief{stage}.png').convert('RGB');im=Image.new('RGB',(128,72));d=ImageDraw.Draw(im)
  for cell in range(6):
   col=cell%3;row=cell//3;x=col*43;y=row*36
   original_x=(24,104,184)[col];original_y=(26,116)[row]
   thumb=original.crop((original_x,original_y,original_x+48,original_y+40)).resize((36,25),Image.Resampling.NEAREST)
   im.paste(thumb,(x+3,y+9));d.rectangle((x,y,x+41,y+34),outline=(255,255,0)if order[cell]==stage else (170,0,0))
   # Narrow labels are rendered independently at native bitmap resolution.
   label=short[cell];temp=Image.new('RGB',(128,7));text(temp,label,0)
   bbox=temp.getbbox();im.paste(temp.crop(bbox),(x+(42-(bbox[2]-bbox[0]))//2,y+1))
  add(f'map-{stage}',im,[NAMES[stage],'START OR FIRE TO CONTINUE'],1024,8+stage,37)
 for stage in range(6):
  im=Image.new('RGB',(128,72));text(im,NAMES[stage],4,(255,255,0))
  lines=textwrap.wrap(ENTRIES[stage],24)
  for row,line in enumerate(lines):text(im,line,20+row*10)
  add(f'briefing-{stage}',im,['START OR FIRE TO CONTINUE'],1024,29)
 im=Image.new('RGB',(128,72));text(im,'OK, CLEARED THIS SCENE.',24);text(im,'CLEARANCE BONUS 10000',38,(255,255,0))
 add('clear',im,['SCORE 0000000','','START OR FIRE TO CONTINUE'],240,252,35)
 for stage in range(6):
  im=Image.new('RGB',(128,72));art=Image.open(REF/f'post{stage}.png').convert('RGB').crop((0,0,256,144))
  lines=hud_lines(POST[stage]);height=60 if len(lines)>3 else 72
  im.paste(art.resize((128,height),Image.Resampling.NEAREST))
  add(f'post-{stage}',im,lines,1024,253,35)
 for i,rescued in enumerate((0,1,2,4)):
  original=Image.open(REF/f'end{rescued}.png').convert('RGB')
  # Remove the whole connected white speech panel before re-rendering
  # its words. Bounding it from pixels avoids leaving a halved text fringe.
  from collections import deque
  white={(x,y)for y in range(192)for x in range(256)if original.getpixel((x,y))==(255,255,255)}
  components=[]
  while white:
   seed=white.pop();queue=deque([seed]);component=[seed]
   while queue:
    x,y=queue.popleft()
    for point in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
     if point in white:white.remove(point);queue.append(point);component.append(point)
   components.append(component)
  panel=max(components,key=len);assert len(panel)>500
  xs,ys=zip(*panel);background=original.getpixel((0,0))
  ImageDraw.Draw(original).rectangle((min(xs),min(ys),max(xs),max(ys)),fill=background)
  im=original.resize((128,72),Image.Resampling.NEAREST)
  add(f'ending-{rescued}',im,ENDS[i],1024,25,38)
 im=Image.new('RGB',(128,72));text(im,'MISSION RESULTS',16,(255,255,0));text(im,'RESCUE BONUS',34);text(im,'SCORE BELOW',48)
 add('tally',im,['RESCUED 0 BONUS 000000','SCORE 0000000','START OR FIRE TO CONTINUE'],1024,254)
 raw=(ROOT/'assets/death/scenes.bin').read_bytes()
 for i,caption in enumerate(('YOU HAVE SUSTAINED A LETHAL INJURY SORRY BUT YOU ARE FINISHED HERE','YOU HAVE NO AMMUNITION LEFT YOU MUST JOIN THE PRISONERS','ALL THE PRISONERS ARE DEAD')):
  block=raw[(i==1)*STRIDE:(i==1)*STRIDE+STRIDE]
  im=Image.new('RGB',(128,72));palette=block[7168:7184];indices=[v for b in block[8*64:80*64]for v in (b>>4,b&15)]
  im.putdata([tuple(round(c)for c in dac_rgb(palette[v]))for v in indices])
  if i==2:im=Image.new('RGB',(128,72))
  add(('death','empty','no-rescue')[i],im,caption,1024,251,36)
  # Preserve the exact already-qualified defeat pixels and palette.
  if i!=2:cards[-1]=block[:7184]+cards[-1][7184:]
 im=Image.new('RGB',(128,72));text(im,'BEGIN ROUND WITH',18,(255,255,0));text(im,'GOOD LUCK.',42)
 add('supplies',im,['P1 CLIPS 0 GRENADES 0','P2 CLIPS 0 GRENADES 0','START OR FIRE TO CONTINUE'],1024,255)
 im=Image.new('RGB',(128,72));text(im,'CONTINUE PLAY?',14,(255,255,0));text(im,'BUTTON 1 YES',34);text(im,'BUTTON 2 NO',46)
 add('continue',im,['START OR FIRE TO CONTINUE','GRENADE TO END','SCORE RESETS ON CONTINUE'],512,250)
 im=Image.new('RGB',(128,72));text(im,'COMBAT RESULTS',16,(255,255,0));text(im,'GUNFIRE AND GRENADES',34);text(im,'ACCURACY IN PERCENT',46)
 add('statistics',im,['GUN 0000 HIT 0000 RATE 00','GRE 0000 HIT 0000 RATE 00','SCORE 0000000'],512,32)
 im=Image.new('RGB',(128,72));text(im,'GAME OVER',28,(255,255,0))
 add('game-over',im,['START OR FIRE TO CONTINUE'],2048,0)
 im=Image.new('RGB',(128,72));text(im,'UZENET',16,(255,255,0));text(im,'CONNECTING',34);text(im,'AND WAITING FOR P2',46)
 add('uzenet-wait',im,['NET WAIT','SELECT TO CANCEL'],0,33)
 im=Image.new('RGB',(128,72));text(im,'UZENET',16,(255,255,0));text(im,'CONNECTION FAILED',38)
 add('uzenet-error',im,['NET ERROR','SELECT TO RETURN','CHECK NETWORK SETUP'],0,34)
 im=Image.new('RGB',(128,72));text(im,'WARNING!',16,(255,255,0));text(im,'THE ENEMY HAS',34);text(im,'LOCATED YOU!',46)
 add('ambush',im,['SURPRISE ATTACK','START OR FIRE TO CONTINUE'],1024,255,37)
 im=Image.new('RGB',(128,72));text(im,'GUNSIGHT SPEED',12,(255,255,0))
 text(im,'A OR RIGHT MOUSE ADJUST',32);text(im,'SELECT ALSO ADJUSTS',44)
 add('options',im,['P1 A2 SLOWEST','P2 A2 SLOWEST','START OR FIRE TO PLAY'],2048,1)
 attract=json.loads((REF/'attract/source.json').read_text())
 for panel,duration in enumerate(attract['panel_durations']):
  im=Image.open(REF/f'attract/panel-{panel}.png').convert('RGB').resize((128,84),Image.Resampling.NEAREST)
  add(f'attract-{panel}',im,[],duration,38+panel if panel<3 else 0,full=True)
 assert len(cards)==40
 stream=bytearray();max_spans=0;max_bytes=0
 for frame in range(1,len(frames)):
  previous=frames[max(0,frame-2)];current=frames[frame];spans=0;size=0
  for y in range(8,80):
   a=previous[y*64:(y+1)*64];b=current[y*64:(y+1)*64]
   changes=[x for x in range(64)if a[x]!=b[x]]
   if changes:
    first,last=changes[0],changes[-1]+1;stream+=bytes((y,first,last-first))+b[first:last];spans+=1;size+=last-first
  stream.append(255);max_spans=max(max_spans,spans);max_bytes=max(max_bytes,size)
 stream.append(254)
 payload=b''.join(cards)+stream;payload+=bytes((-len(payload))%512)
 (ASSET/'scenes.bin').write_bytes(payload)
 record={'reference':'Original SMS intro $3474, briefing $3792/$3b86/$3bff, clear $3c77/$3ccd, endings $3d6d, attract $2d7f',
 'rom_sha256':hashlib.sha256((ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()).hexdigest(),'scene_count':len(cards),'scene_stride':STRIDE,'payload_bytes':len(payload),
 'intro_source_ticks':intro_fields,'intro_pictures':len(frames),'intro_stream_bytes':len(stream),'intro_max_changed_rows':max_spans,'intro_max_changed_bytes':max_bytes,
 'source_artwork':True,'text':'Re-rendered in native bitmap and 26-column ROM-tile HUD; original words retained','presentation_only':True}
 (ASSET/'source.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
if __name__=='__main__':generate()
