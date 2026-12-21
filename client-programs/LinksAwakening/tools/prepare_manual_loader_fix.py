"""Patch the deployed manual picker to install UZFILES1 before booting."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'default/releases/manual-loader-20261027'
text=(root/'index-before.html').read_text(encoding='utf-8')
old='Module.FS.writeFile(n,new Uint8Array(await t.arrayBuffer()));var l=Module.ccall("mainui_load_rom_file","number",["string"],[n]);document.getElementById("status").textContent=l?"Loaded "+t.name:"Could not load "+t.name,await Module.flushStorage(),Module.canvas.focus({preventScroll:!0})'
new='try{var b=new Uint8Array(await t.arrayBuffer());if(Module.installBundledFiles)Module.installBundledFiles(b,"/user/roms");Module.FS.writeFile(n,b);var l=Module.ccall("mainui_load_rom_file","number",["string"],[n]);document.getElementById("status").textContent=l?"Loaded "+t.name:"Could not load "+t.name,await Module.flushStorage(),Module.canvas.focus({preventScroll:!0})}catch(error){document.getElementById("status").textContent="Could not load "+t.name+": "+error.message}'
assert text.count(old)==1,'Manual picker changed; review the current page'
(root/'index.html').write_text(text.replace(old,new),encoding='utf-8')
print('Prepared manual picker asset installation and load-error feedback')
