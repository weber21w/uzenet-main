"""Shorten foreground calls using measured link addresses, never ISR code.

Markers have no runtime cost. The linker checks relative relocations, and
the final linked distances are checked again before packaging.
"""
import re

MODULES={'frontend','world','aim','network','game_avr'}

class ForegroundRelaxation:
    def __init__(self,directory):
        self.directory=directory;self.modules={};self.short=set()
    def prepare(self,source):
        if source.stem not in MODULES:return source
        lines=[];sites={}
        for line in source.read_text().splitlines():
            m=re.fullmatch(r'\s*(call|jmp)\s+([A-Za-z_]\w*)\s*',line)
            if m:
                site=f'wolf_fg_{source.stem}_{len(sites)}'
                lines.append(site+':');sites[site]=(len(lines),m[1],m[2])
            lines.append(line)
        target=self.directory/f'relaxed-{source.name}'
        self.modules[target]=(lines,sites);self.write(target)
        return target
    def write(self,path):
        lines,sites=self.modules[path];result=list(lines)
        for site,(at,op,target)in sites.items():
            if site in self.short:result[at]=f'\t{"rcall"if op=="call"else"rjmp"} {target}'
        path.write_text('\n'.join(result)+'\n')
    def update(self,symbols):
        changed=[]
        for path,(_,sites)in self.modules.items():
            new={site for site,(_,op,target)in sites.items()if site not in self.short and
                 site in symbols and target in symbols and abs(symbols[target]-symbols[site]-2)<4090}
            if new:self.short.update(new);self.write(path);changed.append(path)
        return changed
    def verify(self,symbols):
        for _,sites in self.modules.values():
            for site,(_,op,target)in sites.items():
                if site in self.short and site in symbols:
                    distance=symbols[target]-symbols[site]-2
                    assert -4096<=distance<=4094 and not distance&1,(site,target,distance)
