#!/usr/bin/env node
/* Offline original-engine reference. serverboy is supplied through NODE_PATH. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
if(![5,6].includes(process.argv.length))throw Error('usage: capture_room10_open.js ROM ROOM15_STATE OUTPUT_DIR [NEXT_ROOM_STATE]');
const [rom,state,out,nextState]=process.argv.slice(2),gb=new GB();
gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
c.saving(JSON.parse(fs.readFileSync(state,'utf8')));
function frames(n,keys=[]) {
    for(let i=0;i<n;i++){keys.forEach(k=>gb.pressKey(GB.KEYMAP[k]));gb.doFrame();}
}
function place(x,y){c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;}
frames(60);
if(c.memory[0xcfdb]!==15)throw Error('Expected grid room 15');
place(7,2);frames(15);frames(130,['B']);frames(20,['B','LEFT']);frames(90);
if(c.BGCHRBank1[2*64+6*2]!==0x48)throw Error('Charged flip did not reach cell 6,2');
place(6,3);frames(15);frames(200,['UP']);frames(180);
if(c.BGCHRBank1[12]!==0x40)throw Error('North door did not open');
fs.mkdirSync(out,{recursive:true});
const base=path.join(out,'level1_room_15_open');
for(const [suffix,data] of [['.memory.bin',c.memory],['.tilemaps.bin',c.BGCHRBank1],
    ['.tileattrs.bin',c.BGCHRBank2],['.vram-bank1.bin',c.VRAM],['.bg-palette.bin',c.gbcBGRawPalette]])
    fs.writeFileSync(base+suffix,Buffer.from(data));
frames(180,['UP']);
if(c.memory[0xcfdb]!==11)throw Error('Expected grid room 11 beyond north exit');
if(nextState)fs.writeFileSync(nextState,JSON.stringify(c.saveState()));
console.log('PASS original room 1-10: charged flip, door consumes ball, north exit leads to grid room 11');
