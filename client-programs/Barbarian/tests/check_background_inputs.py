"""Verify all seven editable PNGs feed packed graphics without resampling."""
from pathlib import Path
from PIL import Image
import importlib.util,tempfile,json,hashlib
R=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('backgrounds',R/'resources/make-bg-dat.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
raw=(R/'data/BARB-GFX.DAT').read_bytes();rows=[]
with tempfile.TemporaryDirectory() as directory:
    for i,(name,_,palette_name) in enumerate(module.BG_ORDER):
        path=R/'resources/gfx'/f'{name}.png'
        if name not in ('bg-title','bg-menu'):path=R/'resources/gfx'/f'panorama-{name[3:]}.png'
        saved=path.read_bytes()
        image=Image.open(path).convert('RGB');assert image.size==((160,128) if name in ('bg-title','bg-menu') else (214,128))
        palette=module.read_palette_rgb(palette_name,image)
        packed=module.pack_4bpp_png(path,palette)
        stored=packed if image.width==214 else b''.join(bytes(13)+packed[y*80:(y+1)*80]+bytes(14) for y in range(128))
        assert raw[i*13696:(i+1)*13696]==stored
        # Paint one explicit scene-palette pixel into a temporary copy. Only
        # its corresponding nibble may change; never edit the actual input.
        x,y=80,64;at=y*(image.width//2)+x//2;wanted=0 if packed[at]>>4==7 else 7
        image.putpixel((x,y),palette[wanted]);copy=Path(directory)/path.name;image.save(copy)
        changed=module.pack_4bpp_png(copy,palette)
        assert changed[at]>>4==wanted and (changed[at]&15)==(packed[at]&15)
        assert changed[:at]==packed[:at] and changed[at+1:]==packed[at+1:]
        assert path.read_bytes()==saved
        rows.append(dict(png=path.relative_to(R).as_posix(),sha256=hashlib.sha256(saved).hexdigest()))
builder=(R/'tools/build_sfa.py').read_text()
assert "ROOT/'tools/rip_amiga.py'" not in builder and "ROOT/'resources/make-bg-dat.py'" in builder
report=dict(passed=True,backgrounds=7,display=[160,128],packed_bytes=len(raw),
            single_pixel_edits_preserved=True,normal_build_preserves_png=True,inputs=rows)
(R/'build/background-inputs-check.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='inputs'}))
