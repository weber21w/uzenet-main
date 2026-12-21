#!/usr/bin/env node
/* Private original-engine observations for grid room 6 / route room 1-13. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
const [rom,state,out]=process.argv.slice(2);
if(!out)throw Error('usage: capture_room13_reference.js ROM ROOM6_STATE OUTPUT');
fs.mkdirSync(out,{recursive:true});
const gb=new GB();gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
const seed=JSON.parse(fs.readFileSync(state));
function frames(n,keys=[]){for(let i=0;i<n;i++){for(const k of keys)gb.pressKey(GB.KEYMAP[k]);gb.doFrame();}}
function reset(){c.saving(seed);frames(60);if(c.memory[0xcfdb]!==6)throw Error('wrong room');}
function place(x,y){c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;frames(15);}
function body(){
 const positions=[];
 for(let i=0xfe00;i<0xfea0;i+=4)if(c.memory[i]>0&&c.memory[i]<160&&c.memory[i+1]>0&&c.memory[i+1]<168&&!(c.memory[i+3]&7))positions.push([c.memory[i+1]-8,c.memory[i]-16]);
 return positions.find(([x,y])=>[[0,0],[8,0],[0,8],[8,8]].every(([dx,dy])=>positions.some(([a,b])=>a===x+dx&&b===y+dy)));
}
function moveUntil(key,axis,target,increasing){
 for(let t=0;t<200;t++){frames(1,[key]);const p=body();if(p&&(increasing?p[axis]>=target:p[axis]<=target)){frames(60);return;}}
 throw Error('movement did not reach '+key+' '+target);
}
function save(name){
 const base=path.join(out,'level1_room_06_'+name),rgba=gb.getScreen(),rgb=Buffer.alloc(160*144*3);
 for(let i=0;i<160*144;i++)for(let j=0;j<3;j++)rgb[i*3+j]=rgba[i*4+j];
 fs.writeFileSync(base+'.ppm',Buffer.concat([Buffer.from('P6\n160 144\n255\n'),rgb]));
 for(const [suffix,data] of [['memory',c.memory],['tilemaps',c.BGCHRBank1],['tileattrs',c.BGCHRBank2],['vram-bank1',c.VRAM],['bg-palette',c.gbcBGRawPalette],['obj-palette',c.gbcOBJRawPalette],['oam',c.memory.slice(0xfe00,0xfea0)]])fs.writeFileSync(base+'.'+suffix+'.bin',Buffer.from(data));
 fs.writeFileSync(base+'.json',JSON.stringify(c.saveState()));
 console.log(name,'LCD',c.memory[0xff40],'player',Array.from(c.memory.slice(0xc220,0xc230)));
}
reset();save('reference');frames(120);save('patrol');
reset();place(4,2);frames(8,['UP']);frames(10);frames(130,['B']);save('held');
c.memory[0xc223]=128;c.memory[0xc227]=136;frames(8,['B']);frames(8,['B','UP']);frames(240);save('open');
reset();place(8,2);frames(3,['A']);frames(240);save('below');frames(16,['UP']);frames(180);save('item');frames(8,['UP']);frames(10);frames(3,['B']);frames(240);save('hint');
frames(3,['B']);frames(120);save('hint-closed');frames(30,['UP']);frames(120);save('pickup');frames(8,['START']);frames(120);save('inventory');
frames(3,['UP']);frames(10);for(let i=0;i<3;i++){frames(3,['RIGHT']);frames(10);}save('selected');frames(3,['A']);frames(120);save('confirm');frames(3,['RIGHT']);frames(60);save('confirm-no');
reset();place(4,0);frames(120,['UP']);save('exit-uncleared');console.log('uncleared exit room',c.memory[0xcfdb]);
c.saving(JSON.parse(fs.readFileSync(path.join(out,'level1_room_06_open.json'))));frames(20);place(4,0);frames(120,['UP']);save('exit-cleared');console.log('cleared exit room',c.memory[0xcfdb]);
c.saving(JSON.parse(fs.readFileSync(path.join(out,'level1_room_06_confirm.json'))));frames(10);frames(3,['A']);frames(240);save('used');console.log('used door',c.BGCHRBank1[6*64+16],'room',c.memory[0xcfdb]);

