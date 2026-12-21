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
const runs=[];
// Independent controls from the same entry state. No health or AI patching.
for(const [name,keys] of [['idle',[]],['dig',['A']],['grab',['B']]]){
 reset();frames(360);const trace=[];
 for(let t=0;t<=600;t++){
  if(t%60===0)save(name+'-'+String(t).padStart(3,'0'));
  trace.push({frame:t,room:c.memory[0xcfdb],lcd:c.memory[0xff40],
   player:Array.from(c.memory.slice(0xc220,0xc230)),
   oam:Array.from(c.memory.slice(0xfe00,0xfea0))});
  frames(1,t<3?keys:[]);
 }
 runs.push({name,keys,trace});
}
fs.writeFileSync(path.join(out,'trace.json'),JSON.stringify({grid_room:3,
 warmup_frames:360,
 scope:'600-frame independent idle/A/B observations after the original boss-entry fade; not a boss defeat replay.',runs})+'\n');
const cells=fs.readFileSync(path.join(out,'idle-000.tilemaps.bin'));
const sites=id=>Array.from({length:90},(_,i)=>[i%10,Math.floor(i/10)])
 .filter(([x,y])=>cells[y*64+x*2]===id);
const summary={source:'private ROM; original engine via Serverboy',seed:state,
 grid_room:3,warmup_frames:360,
 runs:runs.map(r=>({name:r.name,frames:r.trace.length,
  room_ids:[...new Set(r.trace.map(v=>v.room))],lcd_values:[...new Set(r.trace.map(v=>v.lcd))]})),
 surface_cells:Array.from({length:9},(_,y)=>Array.from({length:10},(_,x)=>cells[y*64+x*2])),
 observed_special_cells:{tile_0x50:sites(0x50),tile_0x9a:sites(0x9a)},
 limitations:['The room 1-15 entry seed uses player relocation.',
  'Opening idle/A/B traces only; damage, pushpin handling, apples, defeat and completion remain unverified.',
  'No boss gameplay has been added to the port.']};
if(summary.runs.some(r=>r.room_ids.length!==1||r.room_ids[0]!==3))throw Error('observation left the boss arena');
fs.writeFileSync(path.join(out,'observations.json'),JSON.stringify(summary,null,2)+'\n');
console.log('Captured three 600-frame original Kangaroon observations');
