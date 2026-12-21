#!/usr/bin/env node
/* Offline static-art references; serverboy is supplied through NODE_PATH. */
'use strict';
const fs=require('fs'),path=require('path'),GB=require('serverboy');
if(process.argv.length!==5)throw Error('usage: capture_room11_reference.js ROM LEGIT_ROOM11_STATE OUTPUT_DIR');
const [rom,state,out]=process.argv.slice(2);
function engine(){
    const gb=new GB();gb.loadRom(fs.readFileSync(rom));
    const c=gb[Object.keys(gb).find(k=>gb[k]&&gb[k].gameboy)].gameboy;
    c.saving(JSON.parse(fs.readFileSync(state,'utf8')));
    const frames=(n,keys=[])=>{for(let i=0;i<n;i++){keys.forEach(k=>gb.pressKey(GB.KEYMAP[k]));gb.doFrame();}};
    const place=(x,y)=>{c.memory[0xc223]=y*16+16;c.memory[0xc227]=x*16+8;};
    frames(60);if(c.memory[0xcfdb]!==11)throw Error('Expected original grid room 11');
    return {c,frames,place};
}
function save(c,name){
    fs.mkdirSync(out,{recursive:true});const base=path.join(out,'level1_room_11_'+name);
    for(const [suffix,data] of [['.memory.bin',c.memory],['.tilemaps.bin',c.BGCHRBank1],
        ['.tileattrs.bin',c.BGCHRBank2],['.vram-bank1.bin',c.VRAM],
        ['.bg-palette.bin',c.gbcBGRawPalette],['.obj-palette.bin',c.gbcOBJRawPalette]])
        fs.writeFileSync(base+suffix,Buffer.from(data));
}
{
    const {c,frames,place}=engine();
    // Reset the enemy object-state bytes for the static opened-door reference.
    // Placement retries also avoid depending on a particular patrol phase.
    for(const at of [0xc240,0xc260,0xc280])c.memory[at]=0;
    frames(2);place(8,7);frames(15);frames(24,['UP']);frames(90);
    for(let attempt=0;attempt<12 && c.BGCHRBank1[5*64]!==0x40;attempt++){
        const balls=[];
        for(let y=0;y<9;y++)for(let x=0;x<10;x++)if(c.BGCHRBank1[y*64+x*2]===0x48)balls.push([x,y]);
        if(balls.length!==1 || balls[0][1]!==5)throw Error('Reference ball left row 5');
        if(balls[0][0]===8){
            place(7,5);frames(15);frames(8,['RIGHT']);frames(130,['B']);
            frames(20,['B','LEFT']);frames(240);
        }else{
            place(balls[0][0]+1,5);frames(15);frames(180,['LEFT']);frames(60);
        }
    }
    if(c.BGCHRBank1[5*64]!==0x40)throw Error('Reference door did not open');
    frames(180);save(c,'open');
}
{
    const {c,frames,place}=engine();
    place(4,3);frames(15);frames(24,['LEFT']);frames(60);
    if(c.BGCHRBank1[3*64+6]!==0xe0)throw Error('Heart was not collected');
    save(c,'heart');
    place(6,8);frames(15);frames(180,['DOWN']);frames(60);
    if(c.memory[0xcfdb]!==15)throw Error('Expected return to grid room 15');
    place(6,0);frames(15);frames(180,['UP']);frames(60);
    if(c.memory[0xcfdb]!==11 || c.BGCHRBank1[3*64+6]!==0xe0)throw Error('Collected heart did not persist');
}
console.log('PASS original room 1-11: opened-door art, collected-heart art, heart persists on re-entry');
