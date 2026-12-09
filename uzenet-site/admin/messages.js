let csrf='';
const status=document.getElementById('messageStatus');
async function loadMessages(id,action){
 try{
  const response=await fetch('/api/admin/messages'+(id?'/'+id:''),{method:id?'POST':'GET',cache:'no-store',credentials:'same-origin',
   headers:{'Content-Type':'application/json','X-CSRF-Token':csrf},body:id?JSON.stringify({action}):undefined});
  const data=await response.json();if(!response.ok)throw new Error(data.error||'Administrator access required.');
  const list=document.getElementById('messages');list.replaceChildren();
  for(const message of data.messages){
   const card=document.createElement('section');card.className='opsPanel';
   const title=document.createElement('h2');title.textContent=message.title;
   const body=document.createElement('p');body.textContent=message.body;body.style.whiteSpace='pre-wrap';
   const meta=document.createElement('p');meta.className='hint';
   meta.textContent=`${message.state} · ${new Date(message.created_at*1000).toLocaleString()}${message.read_at?'':' · Unread'}${message.decided_by?' · Dismissed by user #'+message.decided_by:''}`;
   card.append(title,body,meta);
   if(message.kind==='trust_request'){
    const note=document.createElement('p');note.textContent='Trust decision unavailable: signed federation authorization is not implemented.';card.append(note);
   }
   for(const [action,label] of [['read','Mark read'],['dismiss','Dismiss for all admins']]){
    if((action==='read'&&message.read_at)||(action==='dismiss'&&message.state!=='open'))continue;
    const button=document.createElement('button');button.type='button';button.className='btn';button.textContent=label;
    button.onclick=async()=>{button.disabled=true;await loadMessages(message.id,action);button.disabled=false;};card.append(button);
   }
   list.append(card);
  }
  status.textContent=data.messages.length?`${data.unread} unread pending messages.`:'No admin messages.';
  window.dispatchEvent(new Event('admin-inbox-changed'));
 }catch(error){document.getElementById('messages').replaceChildren();status.textContent=error.message;}
}
document.getElementById('refreshMessages').onclick=()=>loadMessages();
(async()=>{
 try{const response=await fetch('/api/me',{credentials:'same-origin',cache:'no-store'});const me=await response.json();
  if(!response.ok)throw new Error('Sign in as an administrator.');csrf=me.csrf_token;await loadMessages();
 }catch(error){status.textContent=error.message;}
})();
