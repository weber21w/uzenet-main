"""Specialize native source-ZP loads/stores when X and arithmetic flags are dead.

The port has one loaded source ZP, selected by the spy_oam link symbol. This
optional build pass replaces pointer-helper + LD/ST with LDS/STS only when no
continuation observes the removed X/SREG effects. Timed objects are excluded.
All code stays native AVR; source CPU instruction dispatch is never added.
"""
from collections import defaultdict, deque
import copy
from hashlib import sha256
import json
from pathlib import Path
import struct
from native_outline import Object, Relocation, Symbol, write_object
from native_edits import rewrite

C,Z,N,V,S,H = (1 << i for i in range(6))
FLAGS = 63
XL,XH = 64,128
ALL = 255


def xread(register):
    return XL if register == 26 else XH if register == 27 else 0


def effects(word, data, offset):
    """Read/write masks for X and the six arithmetic flags; unknown => read all.

    Conservatively retain incoming Z for chained arithmetic, including ADC.
    Other register dependencies can only introduce false liveness here.
    """
    d = (word >> 4) & 31
    r = (word & 15) | ((word >> 5) & 16)
    group = word & 0xfc00
    if word == 0: return 0,0
    if word & 0xff00 == 0x0100:  # MOVW
        d,r = ((word >> 4)&15)*2,(word&15)*2
        return xread(r)|xread(r+1),xread(d)|xread(d+1)
    if group in (0x0400,0x0800,0x0c00,0x1000,0x1400,0x1800,0x1c00,
                 0x2000,0x2400,0x2800,0x2c00):
        reads = xread(d)|xread(r)
        if group == 0x2400 and d == r: reads = 0  # CLR
        if group == 0x2c00: return reads,xread(d)
        if group == 0x1000: return reads,0  # CPSE
        flags = FLAGS if group in (0x0400,0x0800,0x0c00,0x1400,0x1800,0x1c00) else Z|N|V|S
        if group in (0x0400,0x0800,0x1c00): reads |= C|Z
        return reads,flags | (0 if group in (0x0400,0x1400) else xread(d))
    if word & 0xf000 in (0x3000,0x4000,0x5000,0x6000,0x7000,0xe000):
        d = 16 + ((word >> 4)&15); group = word & 0xf000
        if group == 0xe000: return 0,xread(d)
        reads = xread(d) | (C|Z if group == 0x4000 else 0)
        flags = FLAGS if group in (0x3000,0x4000,0x5000) else Z|N|V|S
        return reads,flags | (0 if group == 0x3000 else xread(d))
    if word & 0xff00 in (0x9600,0x9700):  # ADIW/SBIW
        d = 24+2*((word>>4)&3)
        return xread(d)|xread(d+1),xread(d)|xread(d+1)|C|Z|N|V|S
    if word & 0xfe0f in (0x9400,0x9401,0x9402,0x9403,0x9405,0x9406,0x9407,0x940a):
        op = word&0xfe0f
        if op == 0x9402: return xread(d),xread(d)  # SWAP
        flags = Z|N|V|S if op in (0x9403,0x940a) else FLAGS if op == 0x9401 else C|Z|N|V|S
        return xread(d)|(C if op == 0x9407 else 0),xread(d)|flags
    if word & 0xfe08 in (0xf800,0xfa00):  # BLD/BST: T is not removed by this pass
        return (xread(d),xread(d)) if word & 0xfe08 == 0xf800 else (xread(d),0)
    if word & 0xfc00 == 0xfc00: return xread(d),0  # SBRC/SBRS
    if word & 0xfc00 in (0xf000,0xf400): return (1<<(word&7))&FLAGS,0
    if word & 0xff8f in (0x9408,0x9488): return 0,(1<<((word>>4)&7))&FLAGS
    if word & 0xf800 in (0xb000,0xb800):
        address = (word&15)|((word>>5)&48)
        if word & 0xf800 == 0xb000: return FLAGS if address==63 else 0,xread(d)
        return xread(d),FLAGS if address==63 else 0
    if word & 0xfe0f == 0x900f: return 0,xread(d)  # POP
    if word & 0xfe0f == 0x920f: return xread(d),0  # PUSH (conservative stack use)
    if word & 0xfe0f in (0x9000,0x9200):
        address = int.from_bytes(data[offset+2:offset+4],'little')
        if word & 0xfe0f == 0x9000: return FLAGS if address==95 else 0,xread(d)
        return xread(d),FLAGS if address==95 else 0
    # Pointer loads/stores. Preserve the complete pointer when read or updated.
    op = word&0xfe0f
    if op in (0x900c,0x900d,0x900e,0x920c,0x920d,0x920e):
        store = bool(word&0x0200); update = op&15 != 12
        return XL|XH|(xread(d) if store else 0),(XL|XH if update else 0)|(0 if store else xread(d))
    if op in (0x9009,0x900a,0x9209,0x920a,0x9001,0x9002,0x9201,0x9202,0x9004,0x9005):
        store = bool(word&0x0200)
        return xread(d) if store else 0,0 if store else xread(d)
    if word&0xd000 == 0x8000:  # LDD/STD Y/Z, including offset zero
        store = bool(word&0x0200)
        return xread(d) if store else 0,0 if store else xread(d)
    if word == 0x95c8: return 0,0  # LPM r0,Z
    if word&0xff00 == 0x0200:
        return xread(16+((word>>4)&15))|xread(16+(word&15)),Z|C
    if word&0xff00 == 0x0300: return 0,Z|C  # Operands are r16..r23.
    if word&0xfc00 == 0x9c00:
        return xread(d)|xread(r),Z|C
    if word&0xff00 in (0x9800,0x9900,0x9a00,0x9b00): return 0,0
    return ALL,0


class Analysis:
    def __init__(self, paths, code_paths=None):
        self.objects = [Object(p) for p in paths]
        code_paths = None if code_paths is None else {str(Path(p).resolve()) for p in code_paths}
        self.nodes = {}; self.effects = {}; self.next = {}; self.successors = defaultdict(set)
        self.callers = defaultdict(set); self.returns = defaultdict(set); self.gates = {}
        self.definitions = {}
        for number,obj in enumerate(self.objects):
            for symbol in obj.symbols:
                if symbol.info>>4 and 0<symbol.section<len(obj.sections):
                    self.definitions[symbol.name] = (number,symbol.section,symbol.value)
        for number,obj in enumerate(self.objects):
            self.gates[number] = ('return',number)
            if code_paths is not None and str(obj.path) not in code_paths: continue
            for index,section in enumerate(obj.sections):
                if not section.flags&4 or section.kind!=1: continue
                relocs = {r.offset:r for r in obj.relocations[index]}
                offset = 0
                while offset < len(section.data):
                    word = int.from_bytes(section.data[offset:offset+2],'little')
                    length = 4 if word&0xfe0c == 0x940c or word&0xfe0f in (0x9000,0x9200) else 2
                    relocation = relocs.get(offset)
                    name = obj.symbols[relocation.symbol].name if relocation else ''
                    if name in ('spy_compact_data_read','spy_compact_data_write') and word&0xfe0e==0x940e:
                        length = 6
                    key = number,index,offset
                    self.nodes[key] = word,length,relocation,name
                    self.next[key] = number,index,offset+length
                    offset += length
        # Include incoming runtime references from every object, even fixtures
        # whose execution is outside the source-code analysis domain.
        for number,obj in enumerate(self.objects):
            for index,relocations in obj.relocations.items():
                if not obj.sections[index].flags&2: continue
                for relocation in relocations:
                    target = self.target(number,relocation)
                    if target is not None: self.objects[target[0]].targets[target[1]].add(target[2])
        indirect_unknown = False
        known_preserved = {'spy_compact_source_enter','spy_compact_enter_6','spy_compact_enter_10',
            'spy_nmi_interrupt_8066'}
        for key,(word,length,relocation,name) in self.nodes.items():
            number,index,offset = key; obj = self.objects[number]; following = self.next[key]
            call = word&0xfe0e==0x940e or word&0xf000==0xd000
            jump = word&0xfe0e==0x940c or word&0xf000==0xc000
            if call and name.startswith('spy_compact_zptr_'):
                self.verify_pointer_helper(name)
                self.effects[key] = 0,ALL; self.successors[key].add(following); continue
            if call and name in ('spy_compact_data_read','spy_compact_data_write'):
                self.effects[key] = 0,ALL; self.successors[key].add(following); continue
            if call and name in known_preserved:
                self.effects[key] = 0,0; self.successors[key].add(following); continue
            if word==0x9508 or jump and name.startswith(('spy_compact_source_leave','spy_compact_leave_')):
                self.effects[key] = 0,0; self.successors[key].add(self.gates[number]); continue
            if call or jump:
                target = self.target(number,relocation)
                self.effects[key] = (0,0) if target in self.nodes else (ALL,0)
                if target in self.nodes:
                    self.successors[key].add(target)
                    if call: self.callers[target[0]].add(following)
                    else: self.successors[self.gates[target[0]]].add(self.gates[number])
                elif call: self.successors[key].add(following)
                continue
            if word&0xfc00 in (0xf000,0xf400):
                target = self.target(number,relocation)
                self.effects[key] = effects(word,obj.sections[index].data,offset)
                self.successors[key].update((target,following)); continue
            if word&0xfc00 in (0x1000,0xfc00) or word&0xff00 in (0x9900,0x9b00):
                self.effects[key] = effects(word,obj.sections[index].data,offset)
                self.successors[key].add(following)
                if following in self.next: self.successors[key].add(self.next[following])
                else: self.effects[key] = ALL,0
                continue
            if word==0x9509 and any(s.name=='.progmem.spy_ai_dispatch' for s in obj.sections):
                table = next(i for i,s in enumerate(obj.sections) if s.name=='.progmem.spy_ai_dispatch')
                targets = [self.target(number,r) for r in obj.relocations[table] if r.kind==5]
                # Original native AI dispatch compares against this complete
                # table, calls a local target and immediately returns.
                assert len(targets)==22 and all(t in self.nodes and t[0]==number for t in targets)
                assert self.nodes.get(following,(None,))[0]==0x9508
                self.effects[key] = 0,0
                self.successors[key].update(targets)
                self.callers[number].add(following)
                continue
            if word in (0x9409,0x9509,0x9518):  # Unresolved indirect flow/RETI
                self.effects[key] = ALL,0
                if word!=0x9518: indirect_unknown = True
                continue
            self.effects[key] = effects(word,obj.sections[index].data,offset)
            self.successors[key].add(following)
        for number,gate in self.gates.items():
            self.effects[gate] = (ALL,0) if indirect_unknown else (0,0)
            self.successors[gate].update(self.callers[number])
        # Public translated APIs expose status/query registers and preserve the
        # source ABI's low registers/Y. X and arithmetic flags are scratch.
        # Known private calls still propagate every actual X/flag use through
        # the conservative object-wide return gate above.
        self.live = {key:0 for key in self.effects}
        predecessors = defaultdict(set)
        for key,targets in self.successors.items():
            for target in targets: predecessors[target].add(key)
        work = deque(self.effects); queued = set(work)
        while work:
            key = work.popleft(); queued.discard(key)
            read,write = self.effects[key]
            value = read | (self.live_out(key)&~write)
            if value == self.live[key]: continue
            self.live[key] = value
            for previous in predecessors[key]:
                if previous not in queued: work.append(previous); queued.add(previous)

    def target(self, number, relocation):
        if relocation is None: return None
        symbol = self.objects[number].symbols[relocation.symbol]
        if 0<symbol.section<len(self.objects[number].sections):
            return number,symbol.section,symbol.value+relocation.addend
        if symbol.section==0 and symbol.name in self.definitions:
            owner,index,value = self.definitions[symbol.name]
            return owner,index,value+relocation.addend
        return None

    def live_out(self,key):
        value = 0
        for target in self.successors[key]: value |= self.live.get(target,ALL)
        return value

    def sites(self, selected):
        result = []
        for key,(word,length,relocation,name) in self.nodes.items():
            number,index,offset = key; obj = self.objects[number]
            if str(obj.path) not in selected or not name.startswith('spy_compact_zptr_'): continue
            if word&0xfe0e!=0x940e or length!=4: continue
            following = self.next[key]
            if following not in self.nodes: continue
            load,load_length,load_reloc,_ = self.nodes[following]
            if load_length!=2 or load_reloc or load&0xfe0f not in (0x900c,0x920c): continue
            reg = (load>>4)&31
            if reg in (14,15,26,27): continue
            if self.live_out(following)&ALL: continue
            if any(offset<target<offset+6 for target in obj.targets[index]): continue
            previous = next((n for n in self.nodes if n[:2]==key[:2] and self.next[n]==key),None)
            if previous:
                w = self.nodes[previous][0]
                if w&0xfc00 in (0x1000,0xfc00) or w&0xff00 in (0x9900,0x9b00): continue
            result.append(dict(kind='direct_zp',object=number,section=index,begin=offset,end=offset+6,
                zp_offset=int(name.removeprefix('spy_compact_zptr_')),register=reg,
                store=load&0xfe0f==0x920c,live_out=self.live_out(following)))
        return result

    def pointer_sites(self,selected,fixed_source):
        result=[]
        for key,(word,length,relocation,name) in self.nodes.items():
            number,index,offset=key;obj=self.objects[number]
            if str(obj.path) not in selected or length!=2:continue
            second=self.next[key];third=self.next.get(second)
            if second not in self.nodes or third not in self.nodes:continue
            w2,n2,r2,_=self.nodes[second];w3,n3,r3,_=self.nodes[third]
            if n2!=2 or n3!=2:continue
            previous=next((n for n in self.nodes if n[:2]==key[:2] and self.next[n]==key),None)
            if previous:
                w=self.nodes[previous][0]
                if w&0xfc00 in (0x1000,0xfc00) or w&0xff00 in (0x9900,0x9b00):continue
            if any(offset<t<offset+6 for t in obj.targets[index]):continue
            if (word==0x01d7 and w2&0xf0f0==0x50a0 and w3&0xf0f0==0x40b0 and
                not any((relocation,r2,r3)) and str(obj.path) in fixed_source):
                immediate=((((w3>>4)&240)|(w3&15))<<8)|((w2>>4)&240)|(w2&15)
                displacement=(-immediate)&65535
                if displacement<256 and not self.live_out(third)&FLAGS:
                    result.append(dict(kind='constant_zp_pointer',object=number,section=index,
                        begin=offset,end=offset+6,zp_offset=displacement,live_out=self.live_out(third)))
            if word&0xf0f0!=0xe0a0 or w2&0xf0f0!=0xe0b0 or w3&0xfe0f not in (0x900c,0x920c):continue
            reg=(w3>>4)&31
            if reg in (26,27) or r3 or self.live_out(third)&(XL|XH):continue
            if relocation is None and r2 is None:
                address=((((w2>>4)&240)|(w2&15))<<8)|((word>>4)&240)|(word&15)
                if address<0x100:continue
                expression=dict(address=address)
            elif relocation and r2 and relocation.kind==6 and r2.kind==7:
                if relocation.symbol!=r2.symbol or relocation.addend!=r2.addend:continue
                symbol=obj.symbols[relocation.symbol]
                if symbol.section==0xfff1 and symbol.value+relocation.addend<0x100:continue
                expression=dict(symbol=relocation.symbol,addend=relocation.addend)
            else:continue
            result.append(dict(kind='direct_constant',object=number,section=index,
                begin=offset,end=offset+6,register=reg,store=w3&0xfe0f==0x920c,
                expression=expression,live_out=self.live_out(third)))
        return result

    def constant_call_sites(self, fixed_source, occupied):
        """Keep X live, replacing a fixed-ZP helper only when its flags die.

        Two LDIs occupy the original CALL's four bytes. A preceding skip must
        therefore be rejected: AVR skips instructions rather than byte spans.
        The general helper remains for any call whose arithmetic flags live.
        """
        result=[]
        previous={following:key for key,following in self.next.items()}
        for key,(word,length,relocation,name) in self.nodes.items():
            number,index,offset=key;obj=self.objects[number]
            if key in occupied or str(obj.path) not in fixed_source:continue
            if length!=4 or word&0xfe0e!=0x940e or not name.startswith('spy_compact_zptr_'):continue
            if self.live_out(key)&FLAGS:continue
            if any(offset<t<offset+4 for t in obj.targets[index]):continue
            if (p:=previous.get(key)) is not None:
                w=self.nodes[p][0]
                if w&0xfc00 in (0x1000,0xfc00) or w&0xff00 in (0x9900,0x9b00):continue
            result.append(dict(kind='constant_zp_call',object=number,section=index,
                begin=offset,end=offset+4,zp_offset=int(name.removeprefix('spy_compact_zptr_')),
                live_out=self.live_out(key)))
        return result

    def verify_pointer_helper(self,name):
        offset = int(name.removeprefix('spy_compact_zptr_')); assert 0<=offset<256
        number,index,start = self.definitions[name]; obj = self.objects[number]
        immediate = (-offset)&65535
        def imm(op,reg,value): return op|((value&240)<<4)|((reg-16)<<4)|(value&15)
        expected = struct.pack('<4H',0x01d7,imm(0x5000,26,immediate&255),
                               imm(0x4000,27,immediate>>8),0x9508)
        assert obj.sections[index].data[start:start+8]==expected, ('Pointer helper body',name)
        assert not any(start<=r.offset<start+8 for r in obj.relocations[index])


def specialize(paths, selected, code_paths, directory, zp_symbol='spy_oam', fixed_source=None, constant_calls=False):
    directory=Path(directory).resolve();directory.mkdir(parents=True,exist_ok=True)
    analysis=Analysis(paths,code_paths)
    selected={str(Path(p).resolve()) for p in selected}
    fixed_source=selected if fixed_source is None else {str(Path(p).resolve()) for p in fixed_source}
    sites=analysis.sites(selected&fixed_source)+analysis.pointer_sites(selected,fixed_source)
    if constant_calls:
        occupied={(s['object'],s['section'],s['begin']) for s in sites}
        sites+=analysis.constant_call_sites(selected&fixed_source,occupied)
    edits=defaultdict(list);symbols={}
    for site in sites:
        number,index=site['object'],site['section'];obj=analysis.objects[number]
        if site['kind']!='direct_constant' and number not in symbols:
            symbol=next((i for i,s in enumerate(obj.symbols) if s.name==zp_symbol),None)
            if symbol is None:
                symbol=len(obj.symbols);obj.symbols.append(Symbol(zp_symbol,0,0,0x10,0,0))
            symbols[number]=symbol
        if site['kind'] in ('constant_zp_pointer','constant_zp_call'):
            data=struct.pack('<HH',0xe0a0,0xe0b0)
            relocs=[Relocation(0,symbols[number],6,site['zp_offset']),Relocation(2,symbols[number],7,site['zp_offset'])]
        else:
            opcode=(0x9200 if site['store'] else 0x9000)|(site['register']<<4)
            expression=site.get('expression',{})
            data=struct.pack('<HH',opcode,expression.get('address',0))
            relocs=([Relocation(2,expression['symbol'],4,expression['addend'])] if 'symbol' in expression else
                [] if 'address' in expression else [Relocation(2,symbols[number],4,site['zp_offset'])])
        edits[number,index].append((site['begin'],site['end'],data,relocs))
    outputs=rewrite(analysis.objects,edits,directory/'obj')
    records=[dict(source=str(o.path),source_sha256=sha256(o.raw).hexdigest(),
        output=p,output_sha256=sha256(Path(p).read_bytes()).hexdigest()) for o,p in zip(analysis.objects,outputs)]
    report=dict(scope=__doc__,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        rewrite_tool_sha256=sha256(Path(__file__).with_name('native_edits.py').read_bytes()).hexdigest(),
        objects=records,sites=sites,required_loaded_source_zp_symbol=zp_symbol,
        selected=sorted(selected),fixed_source=sorted(fixed_source),code_paths=sorted(map(str,code_paths)),
        instructions_analyzed=len(analysis.nodes),
        saved_bytes_before_link=sum(s['end']-s['begin']-4 for s in sites),
        pointer_helpers_validated=True,dead_effects_mask=ALL,production_timing_qualified=False,
        execution_verified=False)
    (directory/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return outputs,report


if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('objects',nargs='+');args=p.parse_args()
    analysis=Analysis(args.objects);sites=analysis.sites({str(Path(p).resolve()) for p in args.objects})
    print(json.dumps(dict(instructions=len(analysis.nodes),safe_sites=len(sites)),indent=2))
