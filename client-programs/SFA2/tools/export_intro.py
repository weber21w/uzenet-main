"""Original boot artwork as SPI-resident timed pages, reusable by ending scripts.

Records are <duration:u16, page:u8, music:u8>. Duration zero returns to title;
music 254 retains the previous track, 255 is silence. No bytecode lives in flash.
Source PNGs and the title call are explicit resources in assets/resources.
"""
import hashlib,json,struct,wave
from pathlib import Path
import numpy as np
from PIL import Image
from game_resources import image as resource_image,RESOURCES
from frontend_palette import choose,indexer,page

ROOT=Path(__file__).resolve().parents[1]
SOURCE=RESOURCES/'graphics/intro'
TICKS=(864,1008,1104,1248,1344,1536,1584,1632,1728,1776,1872,1920,1968,2016,2064,2112,2208,2256,2304,2352,2400,2448,2496,2544,2592,2640,2688,2736,2928,3024,3120,3168,3312,3408,3504,3552)

def announcement():
 return RESOURCES/'audio/title-announcement.wav'

def generate(out,meta):
 palette_base=meta['palettes'];pages=[];records=[];manifest=[]
 # The Saturn opening is longer than the SNES montage. Retain scene order,
 # proportionally stretch the shot durations, and finish with its music.
 duration=round(51.008*60);ticks=(*TICKS,3600)
 for i,t in enumerate(TICKS):
  begin=round((t-TICKS[0])*duration/(3600-TICKS[0]))
  end=round((ticks[i+1]-TICKS[0])*duration/(3600-TICKS[0]))
  records.append((end-begin,i,20 if i==0 else 254));manifest.append(dict(source_tick=t,duration=end-begin))
 skip=len(records)
 # Original title call and three successive logo states. The last wait covers
 # the complete captured call before returning to the silent title menu.
 title=(3696,3744,3792)
 records.extend(((48,skip,21),(48,skip+1,254),(264,skip+2,254),(0,0,255)))
 for t in (*TICKS,*title):
  im=resource_image(f'intro/still-{t}.png').convert('RGB').resize((160,118),Image.Resampling.LANCZOS)
  palette=choose([(im,1)],palette_base);pixels=indexer(palette)(im)
  a=np.ones((128,400),np.uint8);a[:6,120:280]=pixels[:6];a[16:,120:280]=pixels[6:]
  pages.append(page(((a[:,::2]<<4)|a[:,1::2]).tobytes(),palette))
 # Keep the ordinary title page resident at its existing ID (18). Returning
 # from the title call then needs no disk load or loading-bar interruption.
 pages.insert(18,bytes(25600))
 records=[(wait,p+(p>=18),music) for wait,p,music in records]
 assert len(pages)<=40
 blob=b''.join(pages);script=b''.join(struct.pack('<HBB',*r) for r in records)
 (out/'intro-pages.bin').write_bytes(blob);(out/'intro-script.bin').write_bytes(script)
 report=dict(records=records,skip_record=skip,pages=len(pages),page_bytes=len(blob),script_bytes=len(script),intro_ticks=duration,title_ticks=360,source_sha256=hashlib.sha256((ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()).hexdigest(),shots=manifest,note='Timed original keyframes; montage timing stretched to Saturn opening music. Scene records also support future ending pages and music.')
 (out/'intro-scenes.json').write_text(json.dumps(report,indent=2))
 return blob,script,skip
