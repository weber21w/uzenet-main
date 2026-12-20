"""Derive the native row loop with explicit alias/lifetime call substitutions."""
from hashlib import sha256
import json
from rom import ROOT,write_if_changed


def generate():
    source=ROOT/'src/mux_stream_row.S'
    text=source.read_text().split('/* Check allocation [cursor,cursor+length)')[0]
    text=text.replace('spy_mux_stream_row','spy_mux_unique_stream_row')
    assert text.count('call spy_mux_stream_overlaps')==1
    text=text.replace('call spy_mux_stream_overlaps','call spy_mux_unique_overlaps')
    marker='.Lmux_stream_target_length:';a,b=text.split(marker)
    assert b.count('call SpiRamReadU8')==1
    b=b.replace('call SpiRamReadU8','call spy_mux_unique_target_length')
    # The first U16 read is the current row's cache pointer. The later source
    # offset read stays unchanged because targets are first occurrences.
    assert a.count('call SpiRamReadU16')==1
    a=a.replace('call SpiRamReadU16','call spy_mux_unique_pointer')
    text=a+marker+b
    directory=ROOT/'data/native/mux-unique'
    path=directory/'row.S';write_if_changed(path,text)
    write_if_changed(directory/'row.json',json.dumps(dict(source=str(source.relative_to(ROOT)),
        source_sha256=sha256(source.read_bytes()).hexdigest(),generated_sha256=sha256(text.encode()).hexdigest(),
        replacements=['entry name','current cache pointer alias','target first-occurrence length','live last-use overlap']),indent=2)+'\n')
    return path


if __name__=='__main__':generate()
