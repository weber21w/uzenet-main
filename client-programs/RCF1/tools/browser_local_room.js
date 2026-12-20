/* In-process protocol fixture for browser cadence tests. No real Room,
 * WebSocket, account, guest ticket, traffic key or network authentication.
 * Browser firmware uses zero-key/redacted packets; the production gateway
 * normally authenticates them. This fixture only joins two local test tabs. */
const assert=require('assert');
class BrowserLocalRoom{
 constructor(pages){this.pages=pages;this.queue=[[],[]];this.seq=[0,0];this.active=0;this.phase=0;this.epoch=0;this.ready=0;this.finished=0;this.timer=null;this.busy=false;this.error=null;this.sent=[0,0];}
 packet(target,type,frame,mask,payload,width=1){
  const out=Buffer.alloc(payload.length>8?72:48);out.write('UNR2');out[4]=type;out[5]=target;out.write('LOCALRCF',6);
  out.writeUInt32LE(++this.seq[target],14);out.writeUInt32LE(frame>>>0,18);out[22]=mask;out[23]=width;
  Buffer.from(payload).copy(out,24);return out;
 }
 roster(who,nonce){
  this.queue[who].push({kind:2,p:this.packet(who,0x8c,nonce,0,[this.active,0,this.phase,this.phase===1?this.ready:this.finished,this.epoch&255,this.epoch>>8,0,0])});
 }
 receive(who,kind,bytes){
  const p=Buffer.from(bytes);this.sent[who]++;
  if(kind===1){
   assert(p.length===25 && p[0]===0x79 && p[1]===8);
   this.active|=1<<who;
   const ticket=Buffer.alloc(68);ticket.write('UNCT');ticket[4]=8;p.copy(ticket,6,21,25);ticket.write('LOCALRCF',10);
   ticket[18]=123;ticket[22]=who;ticket[23]=1<<who;ticket[24]=15;ticket[25]=1;
   ticket[26]=127;ticket[29]=1;ticket[30]=1;ticket.writeUInt32LE(3600,64);
   this.queue[who].push({kind:1,p:ticket});
   this.roster(who,0);this.queue[who].push({kind:2,p:this.packet(who,0x83,0,0,Buffer.alloc(8))});
   if(this.active&(1<<(1-who)))this.roster(1-who,0);return;
  }
  assert(kind===2 && p.length>=48);
  const type=p[4];
  if(type===11 || type===12){
   for(let target=0;target<2;target++)if(p[22]&(1<<target)){
    assert(target!==who);
    this.queue[target].push({kind:2,p:this.packet(target,type===11?0x8a:0x8b,p.readUInt32LE(18),(who<<4)|(1<<who),p.subarray(24,p.length-16),p[23])});
   }return;
  }
  if(type===13){
   const action=p[24],nonce=p.readUInt32LE(18);
   if(action===1 && !this.phase){assert(who===0);this.phase=1;this.epoch++;this.ready=this.finished=0;}
   if(action===2){this.ready|=1<<who;if(this.ready===this.active)this.phase=2;}
   if(action===3){this.finished|=1<<who;if(this.finished===this.active)this.phase=0;}
   this.roster(who,nonce);if(this.active&(1<<(1-who)))this.roster(1-who,0);
  }
 }
 start(){
  this.timer=setInterval(async()=>{
   if(this.busy || this.error)return;this.busy=true;
   try{
    await Promise.all(this.pages.map(async(page,who)=>{
     const packets=this.queue[who].splice(0,48);if(!packets.length)return;
     await page.evaluate(records=>{
      for(const {kind,p} of records){Module.__cadenceHeap().set(p,Module._web_net_buffer());if(!Module._web_net_receive(kind,p.length))throw new Error('Local test packet rejected, kind '+kind);}
     },packets.map(({kind,p})=>({kind,p:Array.from(p)})));
    }));
   }catch(error){this.error=error;}finally{this.busy=false;}
  },2);
 }
 stop(){clearInterval(this.timer);if(this.error)throw this.error;}
}
module.exports={BrowserLocalRoom};
