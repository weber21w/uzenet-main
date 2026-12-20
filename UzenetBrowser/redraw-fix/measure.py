#!/usr/bin/env python3
"""Deterministic wire costs: initial short page, URL typing, changed tail."""
from pathlib import Path
import importlib.util,json,sys
ROOT=Path(__file__).resolve().parent
directory=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else ROOT.parent/'server'
sys.path.insert(0,str(directory))
from server import Screen
def drain(screen):
    commands=[]
    while (command:=screen.next()) is not None:commands.append(command)
    return commands
def cost(commands):
    return {'commands':len(commands),'command_bytes':sum(map(len,commands)),
            'uart_bytes':sum(len(c)+8+2+11+2 for c in commands),
            'uart_floor_seconds':round(sum(len(c)+23 for c in commands)*10/9600,3)}
s=Screen();drain(s);modes=[7]*28;lines=[('',False)]*28
lines[0]=('Short page',True);lines[1]=('Hello Uzebox',False);lines[27]=('Chromium',False)
s.set(modes,lines);initial=drain(s)
typing=[]
for value in ('e','ex','exa','exam','examp','exampl','example','example.','example.c','example.co','example.com'):
    lines[4]=(value,False);s.set(modes,lines);typing+=drain(s)
lines[4]=('e',False);s.set(modes,lines);deletion=drain(s)
print(json.dumps({'initial_short_page':cost(initial),'type_example_com':cost(typing),'delete_old_tail':cost(deletion)},indent=2))
