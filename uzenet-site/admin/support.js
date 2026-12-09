'use strict';
(() => {
 let csrf='',uid=0,selected='',busy=false,cursor=0,lines=[];
 const el=id=>document.getElementById(id);
 const commands=['other (arguments omitted)','AT','CIFSR','CIPSTATUS','CIPSEND','RST','GMR','CIPSTART','UNDIAG','UZFW'];
 const ssl=['Automatic raw reply','Escape to AT','SSL socket status','Resume passthrough','Server reply','Saved SSL active'];
 async function api(path='',action){
  const response=await fetch('/api/admin/support'+path,{method:action?'POST':'GET',cache:'no-store',credentials:'same-origin',
   headers:{'Content-Type':'application/json','X-CSRF-Token':csrf},body:action?JSON.stringify({action}):undefined});
  const data=await response.json();if(!response.ok){const error=new Error(data.error||'Support unavailable.');error.status=response.status;throw error;}return data;
 }
 function eventText(e){
  const prefix=`#${e.seq} tick=${e.tick} `;
  if(e.kind===1&&e.stage===4)return prefix+`WiFi step=${e.result} result=${e.value>>>8} join=${e.value&255}`;
  if(e.kind===1&&e.stage===5)return prefix+`WiFi received bytes=${e.value}`;
  if(e.kind===1&&e.stage===6)return prefix+`ESP mode=${['UNKNOWN','AT','TUNNEL','ROM'][e.result]||'UNKNOWN'}`;
  if(e.kind===1&&e.stage===7)return prefix+`IPv4 octets 1-2: ${e.value&255}.${e.value>>>8}`;
  if(e.kind===1&&e.stage===8)return prefix+`IPv4 octets 3-4: ${e.value&255}.${e.value>>>8}`;
  if(e.kind===1&&e.stage===9)return prefix+`Detected flash: ${['512K','1M','2M','4M'][e.result]||'unknown'}`;
  if(e.kind===1&&e.stage===10)return prefix+(e.result?'DNS resolution verified':'DNS resolution not verified');
  if(e.kind===1&&e.stage===11)return prefix+(e.result?'TCP connection verified':'TCP connection not verified');
  if(e.kind===1&&e.stage===12)return prefix+`Saved SSL repair result=${e.result} (credentials unchanged)`;
  if(e.kind===2)return prefix+`AT ${commands[e.stage]||'unknown'} ${['OK','ERROR','TIMEOUT'][e.result]||e.result} rx=${e.value}`;
  if(e.kind===3)return prefix+`SSL ${ssl[e.stage]||e.stage} attempt=${e.result}`;
  if(e.kind===5)return prefix+`TLS round trip ${e.value} ticks (~${Math.round(e.value*1000/60)} ms)`;
  return prefix+`kind=${e.kind} stage=${e.stage} result=${e.result} value=${e.value}`;
 }
 async function refresh(){
  if(busy)return;busy=true;
  try{
   const data=await api();el('sessions').replaceChildren();
   for(const s of data.sessions){
    const button=document.createElement('button');button.type='button';button.className='btn';
    button.textContent=`${s.code} · user #${s.user_id} · ${s.state} · ${new Date(s.created_at*1000).toLocaleString()}`;
    button.onclick=()=>{if(selected!==s.code){selected=s.code;cursor=0;lines=[];}refresh();};el('sessions').append(button);
   }
   el('status').textContent=data.sessions.length?`${data.sessions.length} recent sessions. Refreshes every two seconds.`:'No support requests.';
   if(selected){
    const detail=await api('/'+selected+'?after='+cursor),s=detail.session;
    el('detail').hidden=false;el('title').textContent='Support '+s.code;
    el('state').textContent=`${s.state} · Tool build ${s.tool_build} · Firmware ${s.firmware_build.toString(16).padStart(8,'0')} · ${s.claimed_by?'Admin #'+s.claimed_by:'Unclaimed'} · Last seen ${new Date(s.last_seen*1000).toLocaleTimeString()}`;
    const active=['waiting','claimed'].includes(s.state)||(s.state==='disconnected'&&s.resumable),owner=s.claimed_by===null||s.claimed_by===uid;
    el('claim').disabled=!active||!owner||s.claimed_by===uid;el('close').disabled=!active||!owner;
    for(const e of detail.events){lines.push(eventText(e));cursor=e.seq;}
    lines=lines.slice(-720);el('trace').textContent=lines.join('\n');
   }
  }catch(error){el('status').textContent=error.message;el('claim').disabled=el('close').disabled=true;
   if(error.status===401||error.status===403){selected='';cursor=0;lines=[];el('sessions').replaceChildren();el('trace').textContent='';el('detail').hidden=true;}
  }
  finally{busy=false;}
 }
 async function act(action){
  if(!selected||busy)return;
  busy=true;el('claim').disabled=el('close').disabled=true;
  try{await api('/'+selected,action);}catch(error){el('status').textContent=error.message;}
  finally{busy=false;}await refresh();
 }
 el('refresh').onclick=refresh;el('claim').onclick=()=>act('claim');el('close').onclick=()=>act('close');
 (async()=>{
  try{
   const response=await fetch('/api/me',{credentials:'same-origin',cache:'no-store'}),me=await response.json();
   if(!response.ok)throw new Error('Sign in as an administrator.');csrf=me.csrf_token;uid=me.id;
   await refresh();setInterval(()=>{if(!document.hidden)refresh();},2000);
  }catch(error){el('status').textContent=error.message;}
 })();
})();
