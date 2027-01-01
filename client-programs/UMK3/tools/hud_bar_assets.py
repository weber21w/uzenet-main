"""Lossless source HUD fills, shared by life and stamina, one stored orientation."""
import hashlib,json

def payload():
 rows=[]
 for filled in range(63):
  pixels=[2]*filled+[0]*(62-filled)
  rows.append(bytes((pixels[n]<<4)|pixels[n+1] for n in range(0,62,2)))
 return b''.join(rows)

def export(out,allocate):
 data=payload();address=allocate(data)
 assert (address&65535)+len(data)<=65536,'HUD fill rows must share one SPI bank'
 (out/'hud_bar_assets.h').write_text('#pragma once\n#define MK_HUD_BAR_BANK %d\n#define MK_HUD_BAR_OFFSET %d\n'%(address>>16,address&65535))
 (out/'hud-bars.json').write_text(json.dumps(dict(offset=address,bytes=len(data),rows=63,row_bytes=31,stored_orientations=1,sha256=hashlib.sha256(data).hexdigest(),source='Inherited HudRow gold2 fill and transparent0; reverse uses the existing mirrored SPI blitter; run bar uses the first12bytes over opaque15'),indent=2)+'\n')
