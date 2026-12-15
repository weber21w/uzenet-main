/* Check rendered pixels as well as AVR state; a running game can be blank. */
const {PNG}=require('pngjs'),fs=require('fs');
module.exports=async function visibility(page,file,count=15){
 await page.bringToFront();let visible=0;
 for(let i=0;i<count;i++){
  await page.waitForTimeout(83+(i*17)%71);
  const buffer=await page.locator('canvas').screenshot(),png=PNG.sync.read(buffer);
  let color=0;for(let p=0;p<png.data.length;p+=4){
   const r=png.data[p],g=png.data[p+1],b=png.data[p+2];
   if(r+g+b>48 && Math.max(r,g,b)-Math.min(r,g,b)>8)color++;
  }
  if(color>png.width*png.height/20){if(!visible && file)fs.writeFileSync(file,buffer);visible++;}
 }
 return {visible,total:count};
};
