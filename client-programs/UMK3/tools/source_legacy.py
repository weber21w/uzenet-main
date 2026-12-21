"""Serialize inherited fixed-size C arrays without losing implicit zero rows."""
import ast,re,struct


def array_payload(text,name,word=False):
    match=re.search(r'static const (?:unsigned char|u8|u16|u32) '+name+r'((?:\[\d*\])+)[^=]*=(.*?);',text,re.S)
    assert match,name
    shape=[int(n) if n else None for n in re.findall(r'\[(\d*)\]',match[1])]
    initializer=re.sub(r'(\d+)(?:UL|U|L)\b',r'\1',match[2])
    values=ast.literal_eval(initializer.replace('{','[').replace('}',']'))
    def flatten(rows,dims):
        if not dims:return [rows]
        length=len(rows) if dims[0] is None else dims[0]
        assert len(rows)<=length,(name,dims,len(rows))
        empty=[] if len(dims)>1 else 0
        return [v for i in range(length) for v in flatten(rows[i] if i<len(rows) else empty,dims[1:])]
    values=flatten(values,shape)
    return match,struct.pack('<%d%s'%(len(values),'I' if 'const u32 ' in match[0] else 'H' if word else 'B'),*values)
