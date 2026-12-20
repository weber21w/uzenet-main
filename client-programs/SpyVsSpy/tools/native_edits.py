"""Apply checked, shrinking edits to native AVR ELF objects (host only)."""
from collections import defaultdict
import copy
from hashlib import sha256
from pathlib import Path
import struct
from native_outline import Object, Relocation, Section, write_object


def rewrite(objects, edits, directory):
    """edits[(object,section)] = (begin,end,bytes,relative relocations) lists.

    Symbol tables may be extended by the caller before entry. Allocated code
    targets inside removed instructions are rejected; all other symbol and
    relocation addresses are adjusted, including external symbol + offsets.
    """
    directory=Path(directory).resolve();directory.mkdir(parents=True,exist_ok=True)
    original=copy.deepcopy(objects);output=copy.deepcopy(objects)
    for spans in edits.values(): spans.sort(key=lambda x:x[0])
    def mapped(number,index,value):
        delta=0
        for begin,end,data,_ in edits.get((number,index),()):
            if value<=begin: break
            assert value>=end,('Runtime target inside edited region',number,index,value)
            delta+=end-begin-len(data)
        return value-delta
    definitions={s.name:(n,s) for n,o in enumerate(original) for s in o.symbols
                 if s.info>>4 and 0<s.section<len(o.sections)}
    for number,(old,new) in enumerate(zip(original,output)):
        for index,section in enumerate(old.sections):
            spans=edits.get((number,index),())
            if not spans: continue
            data=bytearray();relocs=[];previous=0
            for begin,end,replacement,replacements in spans:
                assert previous<=begin<end<=len(section.data)
                data.extend(section.data[previous:begin]);where=len(data)
                relocs.extend(Relocation(where+r.offset,r.symbol,r.kind,r.addend) for r in replacements)
                data.extend(replacement);previous=end
            data.extend(section.data[previous:]);new.sections[index].data=bytes(data)
            for r in old.relocations[index]:
                if any(begin<=r.offset<end for begin,end,_,_ in spans): continue
                relocs.append(Relocation(mapped(number,index,r.offset),r.symbol,r.kind,r.addend))
            new.relocations[index]=relocs
        for index,symbol in enumerate(old.symbols):
            if 0<symbol.section<len(old.sections) and old.sections[symbol.section].flags&2:
                new.symbols[index].value=mapped(number,symbol.section,symbol.value)
                if symbol.size:
                    new.symbols[index].size=mapped(number,symbol.section,symbol.value+symbol.size)-new.symbols[index].value
        for index,section in enumerate(new.sections):
            if section.name.startswith(('.debug','.stab','.zdebug')):
                section.data=b'';new.relocations[index]=[]
        for index,relocs in list(new.relocations.items()):
            if not new.sections[index].flags&2:
                new.relocations[index]=[];continue
            adjusted=[]
            for r in relocs:
                assert r.kind in (2,3,4,5,6,7,18),r
                symbol=old.symbols[r.symbol];addend=r.addend
                if 0<symbol.section<len(old.sections) and old.sections[symbol.section].flags&2:
                    addend=mapped(number,symbol.section,symbol.value+addend)-new.symbols[r.symbol].value
                elif symbol.section==0 and symbol.name in definitions:
                    owner,definition=definitions[symbol.name]
                    addend=(mapped(owner,definition.section,definition.value+addend)-
                            mapped(owner,definition.section,definition.value))
                adjusted.append(Relocation(r.offset,r.symbol,r.kind,addend))
            new.relocations[index]=adjusted
        present=set()
        for section in new.sections:
            if section.kind!=4: continue
            present.add(section.info)
            section.data=b''.join(struct.pack('<IIi',r.offset,(r.symbol<<8)|r.kind,r.addend)
                                  for r in new.relocations[section.info])
        for index,relocs in list(new.relocations.items()):
            if index in present or not relocs: continue
            data=b''.join(struct.pack('<IIi',r.offset,(r.symbol<<8)|r.kind,r.addend) for r in relocs)
            new.sections.append(Section('.rela'+new.sections[index].name,4,0x40,0,0,len(data),
                new.symbol_section,index,4,12,data))
    paths=[]
    for number,obj in enumerate(output):
        old=original[number]
        unchanged=all(a.data==b.data and a.size==b.size for a,b in zip(old.sections,obj.sections) if a.flags&2)
        unchanged=unchanged and all(old.relocations[i]==obj.relocations[i] for i,s in enumerate(old.sections) if s.flags&2)
        unchanged=unchanged and all((a.value,a.size)==(b.value,b.size) for a,b in zip(old.symbols,obj.symbols)
            if 0<a.section<len(old.sections) and old.sections[a.section].flags&2)
        if unchanged:
            paths.append(str(old.path));continue
        path=directory/(str(number)+'-'+obj.path.name);write_object(obj,path)
        checked=Object(path)
        assert all(a.data==b.data for a,b in zip(obj.sections,checked.sections))
        paths.append(str(path))
    return paths
