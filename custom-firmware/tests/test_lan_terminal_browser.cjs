const {chromium}=require('playwright');
const fs=require('fs'),path=require('path');
(async()=>{const browser=await chromium.launch({headless:true,...(process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH ? {executablePath:process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH} : {}),args:['--no-sandbox']});try{
 const page=await browser.newPage({acceptDownloads:true});await page.goto(process.argv[2]);await page.waitForFunction(()=>document.querySelector('#state').textContent.includes('Connected through'));
 await page.locator('#line').fill('AT');await page.locator('#form button').click();await page.waitForFunction(()=>document.querySelector('#out').textContent==='AT\r\n');
 await page.locator('#raw').check();await page.locator('#out').focus();await page.keyboard.type('x');await page.keyboard.press('Control+c');
 await page.waitForFunction(()=>document.querySelector('#out').textContent.endsWith('x\x03'));await page.keyboard.press('Enter');await page.waitForFunction(()=>document.querySelector('#out').textContent.endsWith('x\x03\r\n'));
 const bytes=Buffer.from(Array.from({length:256},(_,i)=>i));const sentPromise=page.evaluate(()=>new Promise((resolve,reject)=>{const el=document.querySelector('#state');const check=()=>{const t=el.textContent||'';if(t.includes('Sent 256 / 256'))return resolve(t);if(t.includes('Send stopped')||t.includes('Disconnected'))return reject(new Error(t));};const mo=new MutationObserver(()=>{check();});mo.observe(el,{childList:true,characterData:true,subtree:true});setTimeout(()=>{mo.disconnect();reject(new Error('Timeout waiting for Sent 256 / 256; state='+(el.textContent||'')));},20000);check();}));await page.locator('#file').setInputFiles({name:'binary.bin',mimeType:'application/octet-stream',buffer:bytes});
 await sentPromise;await page.waitForTimeout(1500);
 const downloadPromise=page.waitForEvent('download');await page.locator('#save').click();const download=await downloadPromise;const output=path.join(process.argv[3],'received.bin');await download.saveAs(output);
 const expected=Buffer.concat([Buffer.from('AT\r\nx\x03\r\n'),bytes]);if(!fs.readFileSync(output).equals(expected))throw Error('Binary download mismatch');
 await page.screenshot({path:path.join(process.argv[3],'lan-terminal.png')});await page.locator('#end').click();await page.waitForFunction(()=>document.querySelector('#state').textContent==='Session ended');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exitCode=1;});
