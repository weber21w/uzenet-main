"""Keep handwritten AVR instruction layouts fixed during C call relaxation.

ATmega644 has a16-bit byte flash address. Encode absolute JMP/CALL as
literal opcode + R_AVR_16_PM target rather than relaxable R_AVR_CALL.
Guard every retained assembly text section and compare every non-relocation
bit between unrelaxed and relaxed links, including branch/call opcode bits.
"""
import re
import struct
from pathlib import Path


class Elf:
    def __init__(self,path):
        self.data=Path(path).read_bytes();b=self.data
        assert b[:6]==b'\x7fELF\x01\x01', 'Expected little-endian ELF32'
        assert struct.unpack_from('<H',b,18)[0]==83, 'Expected AVR ELF'
        offset=struct.unpack_from('<I',b,32)[0]
        size,count,names=struct.unpack_from('<HHH',b,46)
        self.sections=[dict(zip(('name_index','type','flags','address','offset','size','link','info','align','entry_size'),struct.unpack_from('<10I',b,offset+i*size))) for i in range(count)]
        names=self.content(self.sections[names])
        for s in self.sections:s['name']=self.string(names,s['name_index'])
        self.symbols={};self.symbol_tables={}
        for table_index,section in enumerate(self.sections):
            if section['type']!=2:continue
            self.symbol_tables[table_index]=[]
            strings=self.content(self.sections[section['link']])
            raw=self.content(section)
            for pos in range(0,len(raw),section['entry_size']):
                name,value,length,info,other,index=struct.unpack_from('<IIIBBH',raw,pos)
                self.symbol_tables[table_index].append(index)
                if index:self.symbols[self.string(strings,name)]=dict(value=value,size=length,section=index)
    @staticmethod
    def string(b,offset):return b[offset:b.find(b'\0',offset)].decode()
    def content(self,s):return self.data[s['offset']:s['offset']+s['size']]
    def text_sections(self):
        return [(i,s) for i,s in enumerate(self.sections) if s['type']==1 and s['size'] and (s['name'].startswith('.text') or s['name']=='.vectors')]
    def relocations(self,index):
        for s in self.sections:
            if s['type']!=4 or s['info']!=index:continue
            b=self.content(s)
            for p in range(0,len(b),s['entry_size']):
                offset,info,addend=struct.unpack_from('<IIi',b,p)
                yield offset,info&255,self.symbol_tables[s['link']][info>>8]
    def at(self,address,length):
        for s in self.sections:
            if s['type']==1 and s['address']<=address and address+length<=s['address']+s['size']:
                return self.content(s)[address-s['address']:address-s['address']+length]
        raise AssertionError(('Unmapped linked section',hex(address),length))


def protect(source):
    pattern=r'(?im)^([ \t]*(?:[\w.$]+:[ \t]*)?)(jmp|call)[ \t]+([^;\n]+)(?:;[^\n]*)?$'
    return re.subn(pattern,lambda m:m[1]+'.word '+('0x940c' if m[2].lower()=='jmp' else '0x940e')+', pm('+m[3].strip()+')',source)


def guard(tool,obj,tag):
    elf=Elf(obj);args=[]
    for index,s in elf.text_sections():
        assert all(kind!=18 for _,kind,_ in elf.relocations(index)),('Unprotected assembly CALL/JMP',obj,s['name'])
        for suffix,offset in [('begin',0),('end',s['size'])]:
            name=f'__fixed_{tag}_{index}_{suffix}'
            if name in elf.symbols:
                assert elf.symbols[name]['section']==index and elf.symbols[name]['value']==offset
            else:args+=['--add-symbol',f'{name}={s["name"]}:{offset},global']
    if args:tool('avr-objcopy',*args,obj)


def relocation_mask(kind):
    if kind==0:return b''
    if kind in (1,32):return b'\xff'*4
    if kind==2:return (0x03f8).to_bytes(2,'little')
    if kind==3:return (0x0fff).to_bytes(2,'little')
    if kind in (4,5,31):return b'\xff'*2
    if kind in (*range(6,18),22,23,24,25):return (0x0f0f).to_bytes(2,'little')
    if kind in (26,27,28,29,30):return b'\xff'
    raise AssertionError(('Unhandled assembly relocation',kind))


def verify(objects,plain,relaxed):
    plain=Elf(plain);relaxed=Elf(relaxed);report=[];total=0
    for obj,tag in objects:
        original=Elf(obj)
        for index,s in original.text_sections():
            key=f'__fixed_{tag}_{index}_'
            present=[key+'begin' in e.symbols for e in (plain,relaxed)]
            assert present[0]==present[1],('Assembly section retention changed',obj,s['name'])
            if not present[0]:continue
            positions=[];images=[]
            for e in (plain,relaxed):
                start=e.symbols[key+'begin']['value'];end=e.symbols[key+'end']['value']
                assert end-start==s['size'],('Assembly section resized',obj,s['name'],end-start,s['size'])
                positions.append(start);images.append(e.at(start,s['size']))
            mask=bytearray(s['size']);kinds={}
            for offset,kind,target_section in original.relocations(index):
                kinds[str(kind)]=kinds.get(str(kind),0)+1
                ignore=b'' if kind in (2,3) and target_section==index else relocation_mask(kind)
                for n,value in enumerate(ignore):mask[offset+n]|=value
            for n,(a,b,ignore) in enumerate(zip(*images,mask)):
                assert not ((a^b)&~ignore),('Assembly instruction changed',obj,s['name'],hex(n),hex(a),hex(b),hex(ignore))
            report.append(dict(object=Path(obj).name,section=s['name'],bytes=s['size'],addresses=positions,relocations=kinds));total+=s['size']
    assert total>2000,('Missing assembly guard coverage',total)
    return dict(passed=True,assembly_bytes=total,sections=report,method='Identical text-section extents and every non-relocation bit; internal branches byte-identical; opcode/register bits retained in external-branch and LDI masks; absolute CALL/JMP fixed with R_AVR_16_PM')
