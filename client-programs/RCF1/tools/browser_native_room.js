/* Native Room test child, over stdio (optionally SSH); never a public service. */
const {spawn}=require('child_process');
const {BrowserLocalRoom}=require('./browser_local_room');
class BrowserNativeRoom extends BrowserLocalRoom{
 constructor(pages,command){super(pages);this.command=command;this.blocked=[false,false];this.state={};this.lines='';}
 start(){
  this.child=spawn(this.command[0],this.command.slice(1),{stdio:['pipe','pipe','pipe']});
  this.child.on('error',e=>this.error=e);
  this.child.stdin.on('error',e=>{if(!this.stopping)this.error=e;});
  this.child.stderr.on('data',b=>{this.error=new Error('Native Room fixture: '+b.toString().slice(0,2000));});
  this.child.stdout.on('data',b=>{
   this.lines+=b.toString();let end;
   while((end=this.lines.indexOf('\n'))>=0){
    const fields=this.lines.slice(0,end).trim().split(/\s+/);this.lines=this.lines.slice(end+1);
    if(fields[0]==='S'){
     const [active,host,reserved,returning,generation,phase]=fields.slice(1).map(Number);
     this.state={active,host,reserved,returning,generation,phase};continue;
    }
    const who=Number(fields[0]),kind=Number(fields[1]);
    if(!this.queue[who] || !Number.isInteger(kind)){this.error=new Error('Malformed native Room output');continue;}
    if(!this.blocked[who])this.queue[who].push({kind,p:fields[2]==='-'?Buffer.alloc(0):Buffer.from(fields[2],'hex')});
   }
  });
  this.child.on('exit',code=>{if(!this.stopping && code!==0)this.error=new Error('Native Room exited '+code);});
  this.ticker=setInterval(()=>this.child.stdin.write('0 0 -\n'),100);
  super.start();
 }
 receive(who,kind,bytes){if(!this.stopping && !this.blocked[who])this.child.stdin.write(`${who} ${kind} ${bytes.length?Buffer.from(bytes).toString('hex'):'-'}\n`);}
 setBlocked(who,value){this.blocked[who]=value;this.queue[who]=[];}
 stop(){this.stopping=true;clearInterval(this.ticker);this.child.stdin.end();this.child.kill();super.stop();}
}
module.exports={BrowserNativeRoom};
