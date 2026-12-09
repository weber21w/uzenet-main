(()=>{
 async function refresh(){
  if(document.hidden)return;
  const links=document.querySelectorAll('[data-admin-inbox]');
  try{
   const response=await fetch('/api/admin/messages',{credentials:'same-origin',cache:'no-store'});
   if(!response.ok)throw new Error();
   const data=await response.json();
   for(const link of links)link.textContent=data.unread?`Messages (${data.unread})`:'Messages';
  }catch{for(const link of links)link.textContent='Messages';}
 }
 refresh();setInterval(refresh,60000);window.addEventListener('admin-inbox-changed',refresh);
})();
