const el=id=>document.getElementById(id);
let token='';
async function directoryApi(method='GET',data){
    const response=await fetch('/api/admin/directory',{method,cache:'no-store',credentials:'same-origin',
        headers:{'Content-Type':'application/json','X-CSRF-Token':token},body:data?JSON.stringify(data):undefined});
    const result=await response.json(); if(!response.ok) throw new Error(result.error || 'Request failed'); return result;
}
function renderDirectory(data,settings=false){
    if(settings){
        el('publishServer').checked=data.settings.enabled;
        el('serverOrigin').value=data.settings.origin;
        el('serverName').value=data.settings.name;
        el('serverRegion').value=data.settings.region;
        el('serverId').textContent=data.settings.server_id;
    }
    el('directoryEntries').replaceChildren();
    for(const entry of data.servers){
        const row=document.createElement('div'); row.className='deviceRow';
        const text=document.createElement('p');
        text.textContent=`${entry.origin} · ${entry.observation}${entry.error ? ' · '+entry.error : ''}`;
        row.append(text);
        if(entry.observation!=='local'){
            const remove=document.createElement('button'); remove.type='button'; remove.className='btn danger'; remove.textContent='Remove listing';
            remove.onclick=()=>changeDirectory('DELETE',{origin:entry.origin},remove);
            row.append(remove);
        }
        el('directoryEntries').append(row);
    }
}
async function changeDirectory(method,data,button){
    button.disabled=true; el('directoryMessage').textContent='Saving…';
    try{renderDirectory(await directoryApi(method,data));el('directoryMessage').textContent='Saved. Remote checks run in the background.';}
    catch(error){el('directoryMessage').textContent=error.message;}
    finally{button.disabled=false;}
}
el('directorySettings').onsubmit=event=>{event.preventDefault();changeDirectory('PUT',{
    enabled:el('publishServer').checked,origin:el('serverOrigin').value.trim(),name:el('serverName').value.trim(),region:el('serverRegion').value.trim()
},event.submitter);};
el('addDirectoryServer').onsubmit=event=>{event.preventDefault();changeDirectory('POST',{origin:el('remoteOrigin').value.trim()},event.submitter);};
el('refreshDirectory').onclick=async()=>{try{renderDirectory(await directoryApi());}catch(error){el('directoryMessage').textContent=error.message;}};
(async()=>{
    try{
        const response=await fetch('/api/me',{credentials:'same-origin',cache:'no-store'});
        const me=await response.json();if(!response.ok)throw new Error('Sign in as an administrator to manage discovery.');token=me.csrf_token;
        renderDirectory(await directoryApi(),true);el('directoryAdmin').classList.remove('hidden');el('directoryMessage').textContent='';
    }catch(error){el('directoryMessage').textContent=error.message;}
})();
