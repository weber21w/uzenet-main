#!/usr/bin/env node
/* Original message pages, isolated using player relocation in existing rooms. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
const [rom,states,out]=process.argv.slice(2);
if(!out)throw Error('usage: capture_tutorial_signs.js ROM STATES OUTPUT');
fs.mkdirSync(out,{recursive:true});
const gb=new GB();gb.loadRom(fs.readFileSync(rom));
const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
function frames(n,keys=[]){for(let i=0;i<n;i++){for(const k of keys)gb.pressKey(GB.KEYMAP[k]);gb.doFrame();}}
const signs=[[8,8,0],[8,3,4],[0,2,2],[0,7,6],[1,6,6],[5,2,0],
 [9,4,3],[9,1,0],[9,5,0],[9,6,0],[9,7,0],[9,8,0],
 [14,6,3],[14,1,6],[15,7,1]];
const observations=[];
for(const [room,x,y] of signs){
 c.saving(JSON.parse(fs.readFileSync(path.join(states,'level1_'+String(room).padStart(2,'0')+'.json'))));
 frames(60);if(c.memory[0xcfdb]!==room)throw Error('wrong seed room');
 const side=room===9 && x===4 && y===3;
 c.memory[0xc223]=(side?y-1:y+1)*16+16;c.memory[0xc227]=x*16+8;
 frames(15);frames(8,[side?'DOWN':'UP']);frames(10);frames(3,['B']);frames(240);
 const name=`sign_${room}_${x}_${y}`,base=path.join(out,name);
 const rgba=gb.getScreen(),rgb=Buffer.alloc(160*144*3);
 for(let i=0;i<160*144;i++)for(let j=0;j<3;j++)rgb[i*3+j]=rgba[i*4+j];
 fs.writeFileSync(base+'.ppm',Buffer.concat([Buffer.from('P6\n160 144\n255\n'),rgb]));
 for(const [suffix,data] of [['memory',c.memory],['tilemaps',c.BGCHRBank1],['tileattrs',c.BGCHRBank2],['vram-bank1',c.VRAM],['bg-palette',c.gbcBGRawPalette]])fs.writeFileSync(base+'.'+suffix+'.bin',Buffer.from(data));
 observations.push({name,grid_room:room,cell:[x,y],result_room:c.memory[0xcfdb]});
}
fs.writeFileSync(path.join(out,'observations.json'),JSON.stringify(observations,null,2)+'\n');
console.log('Captured',observations.length,'candidate sign interactions; visually review before extraction.');
