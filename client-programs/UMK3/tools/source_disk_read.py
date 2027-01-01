"""Reuse Petit FAT's read body for CopyDiskBank's bounded-sector contract."""
import hashlib,re

def read_function(text):
    match=re.search(r'\bFRESULT\s+pf_read\s*\([^;]*?\)\s*\{',text)
    assert match,'Petit FAT read function not found'
    end=match.end();depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[match.start():end]

def sector_read(text):
    original=read_function(text)
    assert original.count('while (btr)')==1
    assert 'rcnt = 512 - (UINT)fs->fptr % 512;' in original
    # The caller bounds btr by this sector's remaining bytes. Retain file-size
    # clipping, zero-length calls, errors, cluster traversal and partial reads.
    generated=original.replace('pf_read (','pf_read_sector (',1).replace('while (btr)','if (btr)',1)
    return '\n/* CopyDiskBank bounds each request to one current sector. */\n#if PF_USE_READ\n'+generated+'\n#endif\n',dict(original_sha256=hashlib.sha256(original.encode()).hexdigest(),generated_sha256=hashlib.sha256(generated.encode()).hexdigest(),contract='request<=512-(file_pointer&511); one sector maximum per call, caller verifies returned count')
