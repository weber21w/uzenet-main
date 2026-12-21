#!/usr/bin/env node
/* Private original-engine observations for grid room 7 / next main-route room. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
const [rom,state,out]=process.argv.slice(2);
if(!out)throw Error('usage: capture_room15_reference.js ROM ROOM7_STATE OUTPUT');
fs.mkdirSync(out,{recursive:true});
const gb=new GB();gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
const seed=JSON.parse(fs.readFileSync(state));
function frames(n,keys=[]){for(let i=0;i<n;i++){for(const k of keys)gb.pressKey(GB.KEYMAP[k]);gb.doFrame();}}
function reset(){c.saving(seed);frames(60);if(c.memory[0xcfdb]!==7)throw Error('wrong room');}
function place(x,y){c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;frames(15);}
function save(name){
 const base=path.join(out,'level1_room_07_'+name),rgba=gb.getScreen(),rgb=Buffer.alloc(160*144*3);
 for(let i=0;i<160*144;i++)for(let j=0;j<3;j++)rgb[i*3+j]=rgba[i*4+j];
 fs.writeFileSync(base+'.ppm',Buffer.concat([Buffer.from('P6\n160 144\n255\n'),rgb]));
 for(const [suffix,data] of [['memory',c.memory],['tilemaps',c.BGCHRBank1],['tileattrs',c.BGCHRBank2],['vram-bank1',c.VRAM],['bg-palette',c.gbcBGRawPalette],['obj-palette',c.gbcOBJRawPalette],['oam',c.memory.slice(0xfe00,0xfea0)]])fs.writeFileSync(base+'.'+suffix+'.bin',Buffer.from(data));
 fs.writeFileSync(base+'.json',JSON.stringify(c.saveState()));
 console.log(name,'LCD',c.memory[0xff40],'player',Array.from(c.memory.slice(0xc220,0xc230)));
}
// Relocations isolate observations; this is not a complete puzzle replay.
reset();save('reference');frames(120);save('patrol');
reset();place(4,2);frames(8,['UP']);frames(10);frames(3,['B']);frames(240);save('sign');
reset();place(5,2);frames(3,['A']);frames(180);save('below');frames(16,['UP']);frames(180);save('boss-advice');frames(8,['UP']);frames(10);frames(3,['B']);frames(240);save('hint');
reset();place(2,2);frames(8,['UP']);frames(10);frames(130,['B']);
c.memory[0xc223]=96;c.memory[0xc227]=88;frames(8,['B']);frames(8,['B','UP']);frames(240);save('lower-stone-open');
place(7,2);frames(8,['UP']);frames(10);frames(130,['B']);
c.memory[0xc223]=48;c.memory[0xc227]=88;frames(8,['B']);frames(8,['B','UP']);frames(240);save('both-stones-open');
const cells=name=>{const b=fs.readFileSync(path.join(out,'level1_room_07_'+name+'.tilemaps.bin'));return Array.from({length:90},(_,i)=>b[Math.floor(i/10)*64+(i%10)*2]);};
const original=cells('reference'),lower=cells('lower-stone-open'),opened=cells('both-stones-open');
if(original[15]!==0x44||original[45]!==0x44||lower[15]!==0x44||lower[45]!==0x40||opened[15]!==0x40||opened[45]!==0x40)throw Error('stone observation changed');
place(5,0);frames(120,['UP']);save('north-exit');const north=c.memory[0xcfdb];
reset();place(0,6);frames(120,['LEFT']);save('west-exit');const west=c.memory[0xcfdb];
if(north!==3||west!==6)throw Error('room connection observation changed');
fs.writeFileSync(path.join(out,'observations.json'),JSON.stringify({grid_room:7,black_balls:[[2,1],[7,1]],cabbages:[[1,1],[8,1]],stones:[[5,1],[5,4]],stone_ids:{closed:0x44,open:0x40},stones_open_independently:true,north_grid_room:north,west_grid_room:west,surface_sign:[4,1],underground_advice:[5,1],scope:'Original-engine observations use player relocation; not a full puzzle playthrough.'},null,2)+'\n');
reset();place(7,2);frames(8,['UP']);frames(10);frames(130,['B']);
c.memory[0xc223]=48;c.memory[0xc227]=88;frames(8,['B']);frames(8,['B','UP']);frames(240);save('upper-stone-only');
const upper=cells('upper-stone-only');
const enemyPieces=name=>{const o=fs.readFileSync(path.join(out,'level1_room_07_'+name+'.oam.bin'));let n=0;for(let i=0;i<160;i+=4)if(o[i]>0&&o[i]<160&&[4,5].includes(o[i+3]&7))n++;return n;};
if(upper[15]!==0x40||upper[45]!==0x44||enemyPieces('upper-stone-only')!==20||enemyPieces('lower-stone-open')!==20||enemyPieces('both-stones-open')!==0)throw Error('independent stone/patrol observation changed');
const observations=JSON.parse(fs.readFileSync(path.join(out,'observations.json')));
observations.enemy_count=5;observations.either_stone_first=true;observations.patrols_disappear_only_after_both=true;
fs.writeFileSync(path.join(out,'observations.json'),JSON.stringify(observations,null,2)+'\n');
