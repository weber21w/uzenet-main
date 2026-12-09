async function refreshDirectory(){
    const message=document.getElementById('directoryMessage');
    try{
        const response=await fetch('/api/servers',{cache:'no-store'});
        if(!response.ok) throw new Error('Unable to load the server directory.');
        const data=await response.json();
        const list=document.getElementById('serverList'); list.replaceChildren();
        for(const server of data.servers){
            const info=server.manifest;
            const card=document.createElement('section'); card.className='card pageCard';
            const title=document.createElement('h2');
            const link=document.createElement('a'); link.href=server.origin; link.textContent=info.name; title.append(link);
            const detail=document.createElement('p'); detail.textContent=`${info.region} · ${server.origin}`;
            const observed=document.createElement('p'); observed.className='hint';
            const checked=server.checked_at ? new Date(server.checked_at*1000).toLocaleString() : 'not checked';
            observed.textContent=`${server.observation === 'local' ? 'Local observation' : 'Directory HTTPS check: '+server.observation} · ${checked}`;
            const services=document.createElement('p');
            services.textContent=Object.entries(info.services).map(([name,value])=>`${name.toUpperCase()}: ${value.status}`).join(' · ');
            const features=document.createElement('p'); features.className='hint';
            features.textContent='Capabilities: '+info.capabilities.join(', ');
            card.append(title,detail,observed,services,features); list.append(card);
        }
        message.textContent=data.servers.length ? 'Refreshes every 60 seconds.' : 'No servers are publishing here yet.';
    }catch(error){document.getElementById('serverList').replaceChildren();message.textContent=error.message;}
}
document.getElementById('refreshDirectory').onclick=refreshDirectory;
refreshDirectory();
setInterval(()=>{if(!document.hidden)refreshDirectory();},60000);
