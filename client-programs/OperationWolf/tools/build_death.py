"""Pack authentic SMS defeat artwork as assets, separate from game simulation."""
import hashlib,json
from pathlib import Path
from PIL import Image
from extract_assets import convert,ROOT,OUT

def generate():
 asset=ROOT/'assets/death';asset.mkdir(exist_ok=True);payload=bytearray()
 for label in ('death','empty'):
  path=ROOT/'build/death/reference'/f'{label}-120.png'
  source=Image.open(path)
  canvas=Image.new('RGB',(256,192))
  canvas.paste(source.crop((0,0,256,152)).resize((256,144),Image.Resampling.NEAREST),(0,0))
  # Portrait in the 72-row bitmap; original words are presented using the
  # native 23-line HUD so halving the bitmap cannot destroy letter strokes.
  picture,palette=convert(canvas,'defeat-'+label)
  data=picture+palette;data+=bytes((-len(data))%512);payload+=data
 (asset/'scenes.bin').write_bytes(payload)
 (asset/'source.json').write_text(json.dumps({'reference':'SMS $076d defeat path, original VDP artwork and text','rom_sha256':hashlib.sha256((ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()).hexdigest(),'scene_stride':7680,'scenes':['lethal injury','out of ammunition/grenades'],'presentation_rows':72,'text':'Original words reflowed across three native HUD rows','asset_only':True},indent=2)+'\n')
if __name__=='__main__':generate()
