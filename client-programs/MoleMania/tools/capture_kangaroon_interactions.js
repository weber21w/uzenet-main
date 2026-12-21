#!/usr/bin/env node
/* Private, reproducible original-engine boss observations; no ROM distribution. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
const [rom,state,out]=process.argv.slice(2);
if(!out)throw Error('usage: capture_kangaroon_reference.js ROM BOSS_ENTRY_STATE OUTPUT');
fs.mkdirSync(out,{recursive:true});
const gb=new GB();gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
const seed=JSON.parse(fs.readFileSync(state));
function frames(n,keys=[]){for(let i=0;i<n;i++){for(const k of keys)gb.pressKey(GB.KEYMAP[k]);gb.doFrame();}}
function reset(){c.saving(seed);if(c.memory[0xcfdb]!==3)throw Error('expected original grid room 3');}
function save(name){
 const base=path.join(out,name),rgba=gb.getScreen(),rgb=Buffer.alloc(160*144*3);
 for(let i=0;i<160*144;i++)for(let j=0;j<3;j++)rgb[i*3+j]=rgba[i*4+j];
 fs.writeFileSync(base+'.ppm',Buffer.concat([Buffer.from('P6\n160 144\n255\n'),rgb]));
 for(const [suffix,data] of [['memory',c.memory],['tilemaps',c.BGCHRBank1],['tileattrs',c.BGCHRBank2],['vram-bank1',c.VRAM],['bg-palette',c.gbcBGRawPalette],['obj-palette',c.gbcOBJRawPalette],['oam',c.memory.slice(0xfe00,0xfea0)]])fs.writeFileSync(base+'.'+suffix+'.bin',Buffer.from(data));
}
// Exploratory probes only: relocation/input has not reliably established boss
// control state. Capture names describe intended actions, not verified results.
// Do not derive pushpin, damage or attack rules from these images alone.
function place(x,y){c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;frames(1);}
reset();frames(720);place(3,4);frames(1,['LEFT']);save('pin-facing');
frames(120,['B']);save('pin-charged');frames(16,['B','RIGHT']);save('pin-pull');frames(30);save('pin-release');
reset();frames(720);place(2,5);frames(1,['UP']);frames(120,['B']);save('pin-below-charged');frames(16,['B','DOWN']);frames(30);save('pin-below-release');
reset();frames(720);place(4,5);save('before-dig');frames(3,['A']);frames(90);save('after-dig');
reset();frames(720);frames(3,['START']);frames(60);save('boss-pause');
console.log('Saved isolated boss pin and dig probes');

