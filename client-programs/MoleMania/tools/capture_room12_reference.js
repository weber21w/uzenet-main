#!/usr/bin/env node
/* Private original-engine observations for grid room 10 / route room 1-12. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
const [rom,state,out]=process.argv.slice(2);
if(!out)throw Error('usage: capture_room12_reference.js ROM ROOM10_STATE OUTPUT');
fs.mkdirSync(out,{recursive:true});
const gb=new GB();gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
const seed=JSON.parse(fs.readFileSync(state));
function frames(n,keys=[]){for(let i=0;i<n;i++){for(const k of keys)gb.pressKey(GB.KEYMAP[k]);gb.doFrame();}}
function reset(){c.saving(seed);frames(60);if(c.memory[0xcfdb]!==10)throw Error('wrong room');}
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
 const base=path.join(out,'level1_room_10_'+name),rgba=gb.getScreen(),rgb=Buffer.alloc(160*144*3);
 for(let i=0;i<160*144;i++)for(let j=0;j<3;j++)rgb[i*3+j]=rgba[i*4+j];
 fs.writeFileSync(base+'.ppm',Buffer.concat([Buffer.from('P6\n160 144\n255\n'),rgb]));
 for(const [suffix,data] of [['memory',c.memory],['tilemaps',c.BGCHRBank1],['tileattrs',c.BGCHRBank2],['vram-bank1',c.VRAM],['bg-palette',c.gbcBGRawPalette],['obj-palette',c.gbcOBJRawPalette],['oam',c.memory.slice(0xfe00,0xfea0)]])fs.writeFileSync(base+'.'+suffix+'.bin',Buffer.from(data));
 fs.writeFileSync(base+'.json',JSON.stringify(c.saveState()));
 console.log(name,'LCD',c.memory[0xff40],'player',Array.from(c.memory.slice(0xc220,0xc230)));
}
reset();save('reference');frames(240);save('patrol');
reset();place(6,3);frames(8,['LEFT']);frames(60);frames(3,['A']);frames(300);save('under-entry');
frames(16,['LEFT']);frames(120);save('item');
frames(5,['UP']);frames(20);frames(3,['B']);frames(300);save('sign');
reset();place(2,1);frames(48,['LEFT']);frames(30);frames(3,['A']);frames(300);save('hole-entry');
moveUntil('RIGHT',0,78,true);save('under-east');moveUntil('DOWN',1,45,true);save('under-south');moveUntil('LEFT',0,66,false);frames(240);save('potion');
frames(8,['UP']);frames(8);frames(3,['B']);frames(240);save('under-sign');frames(3,['B']);frames(120);
c.saving(JSON.parse(fs.readFileSync(path.join(out,'level1_room_10_potion.json'))));frames(60);
frames(8,['START']);frames(120);save('inventory');
frames(3,['UP']);frames(10);frames(3,['RIGHT']);frames(10);frames(3,['RIGHT']);frames(60);save('inventory-selected');frames(3,['A']);frames(180);save('recovered');
frames(3,['RIGHT']);frames(60);save('recovery-no');frames(3,['LEFT']);frames(10);frames(3,['A']);frames(180);save('used');
reset();place(8,6);frames(8,['DOWN']);frames(10);frames(130,['B']);save('held');
c.memory[0xc223]=32;c.memory[0xc227]=24;frames(8,['B']);frames(8,['B','UP']);frames(240);save('open');
reset();place(7,7);frames(8,['RIGHT']);frames(10);frames(130,['B']);
c.memory[0xc223]=32;c.memory[0xc227]=24;frames(8,['B']);frames(8,['B','UP']);frames(240);save('open-quarter');
console.log('quarter-turn door',c.BGCHRBank1[2]);
for(const [name,x,y] of [['throw-hole',8,3],['throw-stump',3,3]]){
 reset();place(8,6);frames(8,['DOWN']);frames(10);frames(130,['B']);
 c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;frames(8,['B']);frames(8,['B','UP']);frames(240);save(name);
 const balls=[];for(let yy=0;yy<9;yy++)for(let xx=0;xx<10;xx++)if(c.BGCHRBank1[yy*64+xx*2]===0x48)balls.push([xx,yy]);console.log(name,'balls',balls);
}
