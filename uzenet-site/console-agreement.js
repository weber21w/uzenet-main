'use strict';
(()=>{
 const byId=id=>document.getElementById(id);let version='',busy=false;
 function mode(){
  const email=byId('signupKind').value==='email';
  byId('emailFields').classList.toggle('hidden',!email);byId('invitationFields').classList.toggle('hidden',email);
  byId('invitationCode').required=!email;byId('signupEmail').required=byId('emailCode').required=email;
  byId('acceptTerms').checked=false;byId('agreementMsg').textContent='';
 }
 byId('signupKind').addEventListener('change',mode);
 fetch('/api/console-agreement',{cache:'no-store'}).then(r=>r.json()).then(options=>{if(options.console_email_available){byId('emailOption').hidden=false;byId('emailOption').disabled=false;}}).catch(()=>{});
 fetch('/api/service-agreement',{credentials:'same-origin',cache:'no-store'}).then(async response=>{
  if(!response.ok)throw Error('The agreement could not be loaded. Reload before proceeding.');
  const policy=await response.json();if(!policy.version||!Array.isArray(policy.paragraphs))throw Error('Agreement unavailable.');
  version=policy.version;byId('agreementText').replaceChildren(...policy.paragraphs.map(text=>{const p=document.createElement('p');p.textContent=text;return p;}));
  byId('agreementLink').href=policy.url;byId('acceptButton').disabled=false;
 }).catch(error=>{byId('agreementMsg').textContent=error.message;});
 byId('agreementForm').addEventListener('submit',async event=>{
  event.preventDefault();if(busy)return;
  if(!version||!byId('acceptTerms').checked){byId('agreementMsg').textContent='Read and agree to the notice first.';return;}
  busy=true;byId('acceptButton').disabled=true;byId('agreementMsg').textContent='Recording your agreement…';
  const email=byId('signupKind').value==='email';
  const data={terms_accepted:true,terms_version:version,...(email?{email:byId('signupEmail').value.trim(),email_code:byId('emailCode').value.trim()}:{invitation_code:byId('invitationCode').value.trim()})};
  try{
   const response=await fetch(email?'/api/console-email-agreement':'/api/console-agreement',{method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)});
   const result=await response.json();if(!response.ok)throw Error(result.error||'Agreement could not be saved.');
   byId('agreementMsg').textContent=(result.display_name?'For '+result.display_name+': ':'')+result.message;
   if(result.invitation_code){byId('approvedCode').textContent=result.invitation_code;byId('approvedInvite').classList.remove('hidden');}
   byId('agreementForm').classList.add('hidden');
  }catch(error){byId('agreementMsg').textContent=error.message;byId('acceptButton').disabled=false;}
  finally{busy=false;}
 });
})();
