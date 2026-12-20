/* Persistent Playwright page. JSON lines in/out; terminal output is never sent. */
'use strict';
const readline = require('readline');
const path = require('path');
const fs = require('fs');
let playwright;
for (const candidate of [process.env.UZE_PLAYWRIGHT_MODULE,'playwright',
  path.resolve(__dirname,'../../build/browser-test-deps/node_modules/playwright'),
  path.resolve(__dirname,'../../../build/browser-test-deps/node_modules/playwright')]) {
  if (!candidate) continue;
  try { playwright = require(candidate); break; } catch (_) {}
}
if (!playwright) { process.stdout.write(JSON.stringify({error:'Playwright is unavailable'})+'\n'); process.exit(2); }
let browser, context, page, snapshot = 0;
async function extract() {
  return page.evaluate(prefix => {
    const blocks=[], idCounts=new Map(); let counter=0, pending='', total=0;
    for(const element of document.querySelectorAll('[data-uze-id]')) {
      const id=element.getAttribute('data-uze-id');idCounts.set(id,(idCounts.get(id)||0)+1);
    }
    function flush() { const text=pending.replace(/\s+/g,' ').trim().slice(0,8192); if(text){blocks.push({kind:'text',text});total+=text.length;} pending=''; }
    function atom(el,kind,extra={}) {
      flush(); const oldId=el.getAttribute('data-uze-id');
      const id=/^uze-[0-9]+-[0-9]+$/.test(oldId)&&idCounts.get(oldId)===1?oldId:prefix+counter++;
      el.setAttribute('data-uze-id',id);
      blocks.push({kind,id,text:(el.innerText||el.getAttribute('aria-label')||el.getAttribute('alt')||el.getAttribute('placeholder')||el.name||kind).trim().slice(0,1024),...extra});
    }
    function visit(el) {
      if(!el)return;
      if(blocks.length>=2048||total>=131072)return;
      if(el.nodeType===Node.TEXT_NODE) { pending+=' '+el.textContent.slice(0,8192); return; }
      if(el.nodeType!==Node.ELEMENT_NODE)return;
      const tag=el.tagName.toUpperCase(),style=getComputedStyle(el);
      if(['SCRIPT','STYLE','NOSCRIPT','TEMPLATE','HEAD'].includes(tag)||style.display==='none'||style.visibility==='hidden'||el.hidden)return;
      if(tag==='A'&&el.href) {
        const pictures=Array.from(el.querySelectorAll('img,svg')).filter(image=>(image.currentSrc||image.tagName.toUpperCase()==='SVG')&&image.getClientRects().length&&getComputedStyle(image).visibility!=='hidden'&&!image.ownerSVGElement);
        const label=[el.innerText,el.getAttribute('aria-label'),el.getAttribute('title')].map(value=>(value||'').trim()).find(Boolean)||(pictures.length?'Open picture link':'link');
        atom(el,'link',{url:el.href,text:label});
        for(const image of pictures) {
          const alt=(image.alt||image.getAttribute('aria-label')||'').trim()||'Picture';
          atom(image,'image',{url:image.currentSrc||location.href,text:alt===label?'Linked picture':alt});
        }
        return;
      }
      if(tag==='IMG'&&el.currentSrc) { atom(el,'image',{url:el.currentSrc,text:el.alt||'Picture'}); return; }
      if(tag==='SVG') { atom(el,'image',{url:location.href,text:el.getAttribute('aria-label')||'Vector picture'}); return; }
      if(tag==='INPUT') {
        if(el.type==='hidden')return;
        if(['submit','button','reset','image'].includes(el.type))atom(el,'button',{text:el.value||el.type});
        else atom(el,'input',{value:el.value||'',inputType:el.type});
        return;
      }
      if(tag==='TEXTAREA'||tag==='SELECT') { atom(el,'input',{value:el.value||'',inputType:tag.toLowerCase()}); return; }
      if(tag==='BUTTON') { atom(el,'button'); return; }
      const block=['block','flex','grid','list-item','table-row'].includes(style.display)||tag==='BR';
      if(block)flush();
      for(const child of el.childNodes)visit(child);
      if(block)flush();
    }
    visit(document.body||document.documentElement); flush();
    return {url:location.href,title:document.title,blocks};
  },'uze-'+(++snapshot)+'-');
}
async function dispatch(command) {
  if(command.op==='init') {
    browser=await playwright.chromium.launch({headless:true,chromiumSandbox:true,proxy:{server:command.proxy,bypass:'<-loopback>'},
      args:['--disable-background-networking','--disable-component-update','--disable-sync','--disable-quic','--force-webrtc-ip-handling-policy=disable_non_proxied_udp',
        ...(command.executable?[]:[])],...(command.executable?{executablePath:command.executable}:{})});
    context=await browser.newContext({viewport:{width:768,height:800},acceptDownloads:false,serviceWorkers:'block'});
    await context.route('**/*',async route=>{
      const url=route.request().url();
      if(!/^https?:\/\//i.test(url)&&!/^data:image\//i.test(url))return route.abort();
      return route.continue();
    });
    page=await context.newPage(); page.setDefaultTimeout(10000); page.setDefaultNavigationTimeout(15000);
    page.on('dialog',dialog=>dialog.dismiss());
    context.on('page',popup=>{ if(popup!==page)popup.close().catch(()=>{}); });
    return {ready:true};
  }
  if(command.op==='load') {
    if(!/^https?:\/\//i.test(command.url))throw Error('Only HTTP(S) navigation is allowed');
    await page.goto(command.url,{waitUntil:'domcontentloaded'});
    await page.waitForTimeout(150);
  } else if(command.op==='activate') {
    const target=page.locator('[data-uze-id="'+command.id+'"]');
    await target.click({noWaitAfter:true}); await page.waitForTimeout(200);
  } else if(command.op==='fill') {
    const target=page.locator('[data-uze-id="'+command.id+'"]');
    const tag=await target.evaluate(el=>el.tagName);
    if(tag==='SELECT') await target.selectOption(command.value);
    else await target.fill(command.value);
  } else if(command.op==='submit') {
    const target=page.locator('[data-uze-id="'+command.id+'"]');
    await target.evaluate(el=>{if(el.form)el.form.requestSubmit();else el.dispatchEvent(new KeyboardEvent('keydown',{key:'Enter',bubbles:true}));});
    await page.waitForTimeout(250);
  } else if(command.op==='image') {
    const target=page.locator('[data-uze-id="'+command.id+'"]');
    await target.scrollIntoViewIfNeeded();
    const raw=await target.screenshot({type:'png',timeout:10000});
    if(raw.length>4194304)throw Error('Image exceeds size limit');
    return {image:raw.toString('base64')};
  } else if(command.op==='close') {
    await browser.close(); return {closed:true};
  }
  return extract();
}
const rl=readline.createInterface({input:process.stdin,crlfDelay:Infinity});
let chain=Promise.resolve();
rl.on('line',line=>{
  chain=chain.then(async()=>{
    try { const result=await dispatch(JSON.parse(line)); process.stdout.write(JSON.stringify(result)+'\n'); }
    catch(error) {
      const message=String(error.message);
      const detail=message.length>1500?message.slice(0,300)+' ... '+message.slice(-1200):message;
      process.stdout.write(JSON.stringify({error:detail})+'\n');
    }
  });
});
rl.on('close',()=>chain.finally(()=>browser&&browser.close()).finally(()=>process.exit(0)));
