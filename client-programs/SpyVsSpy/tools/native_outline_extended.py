"""Native outlining with explicit LDS/STS address-word relocations.

The original outliner remains unchanged. This variant admits one additional
relocation position: the address word of an LDS/STS instruction. Byte and
relocation matching still determines every shared sequence.
"""
from hashlib import sha256
import json
from pathlib import Path
import native_outline as base


class Object(base.Object):
    def instructions(self,index):
        section=self.sections[index]
        for offset,length,key in super().instructions(index):
            word=int.from_bytes(section.data[offset:offset+2],'little')
            if length==4 and word&0xfe0f in (0x9000,0x9200):
                relocs=[r for r in self.relocations[index] if offset<=r.offset<offset+4]
                if len(relocs)==1 and relocs[0].offset==offset+2 and relocs[0].kind==4:
                    symbol=self.symbols[relocs[0].symbol]
                    if symbol.section==0xfff1 and symbol.value+relocs[0].addend<0x100:
                        key=None
                    else:
                        key=(section.data[offset:offset+length],((2,*self.relocation_key(relocs[0])),))
                elif not relocs and int.from_bytes(section.data[offset+2:offset+4],'little')<0x100:
                    key=None
            yield offset,length,key


def outline(paths,directory,max_instructions=12):
    previous=base.Object;base.Object=Object
    try: outputs,report=base.outline(paths,directory,max_instructions)
    finally: base.Object=previous
    report['lds_sts_address_relocations']=True
    report['extension_sha256']=sha256(Path(__file__).read_bytes()).hexdigest()
    (Path(directory)/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return outputs,report
