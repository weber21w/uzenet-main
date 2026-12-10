const assert = require('assert').strict;
const fs = require('fs');
const vm = require('vm');

class Element {
    constructor(){ this.children=[]; this.style={}; this.listeners={}; }
    append(...items){ this.children.push(...items); }
    appendChild(item){ this.children.push(item); }
    replaceChildren(){ this.children=[]; }
    addEventListener(event, fn){ this.listeners[event]=fn; }
}

(async()=>{
    const elements = {deviceList:new Element(), accountMsg:new Element()};
    const device = {id:17,label:'<Living Room>',certificate_serial:'ABCD1234',ssl_associated:true};
    let answer='Office Uzebox', calls=[], reloads=0, reject=false, developmentRefreshes=0;
    const context = {
        document:{createElement:()=>new Element()},
        byId:id=>elements[id], devices:[device], csrfToken:'test-csrf',
        formatTime:()=> 'Never', prompt:()=>answer,
        api:async(path, options)=>{ calls.push({path,options}); if(reject) throw new Error('Request denied'); return {revoked:1}; },
        loadDevices:async()=>{reloads++;}, loadDevelopmentCertificates:async()=>{developmentRefreshes++;},
    };
    const source = fs.readFileSync(__dirname+'/account.js','utf8');
    const render = source.slice(source.indexOf('function renderDevices(){'),source.indexOf('async function loadDevices(){'));
    vm.runInNewContext(render+'\nrenderDevices();', context);
    const row=elements.deviceList.children[0], detail=row.children[0];
    assert.equal(detail.children[0].textContent,'<Living Room>');
    assert.equal(detail.children[2].textContent,'Certificate serial: ABCD1234');
    const rename=row.children[1].children.find(x=>x.textContent==='Rename');
    await rename.listeners.click();
    assert.equal(calls[0].path,'/api/device-codes/17');
    assert.equal(calls[0].options.method,'PATCH');
    assert.equal(calls[0].options.headers['X-CSRF-Token'],'test-csrf');
    assert.equal(JSON.parse(calls[0].options.body).label,'Office Uzebox');
    assert.equal(reloads,1);
    answer=null; await rename.listeners.click(); assert.equal(calls.length,1);
    answer='Another'; reject=true; await rename.listeners.click();
    assert.equal(elements.accountMsg.textContent,'Request denied');
    assert.equal(rename.disabled,false);

    // Run the actual bulk-revocation handler, including its confirmation and
    // refresh of the separately managed emulator development certificates.
    const button=elements.revokeAllDevicesButton=new Element();
    let confirmed=false, warnings=[];
    context.confirm=warning=>{warnings.push(warning);return confirmed;};
    const bulk=source.slice(source.indexOf('byId("revokeAllDevicesButton").addEventListener'),
        source.indexOf('byId("logoutButton").addEventListener'));
    vm.runInNewContext(bulk,context);
    const event={currentTarget:button}, beforeCalls=calls.length;
    await button.listeners.click(event);
    assert.equal(calls.length,beforeCalls);
    assert.match(warnings[0],/every device and development certificate/);
    confirmed=true;
    await button.listeners.click(event);
    assert.equal(button.disabled,false);
    assert.equal(context.devices.length,1);
    assert.equal(developmentRefreshes,0);
    assert.equal(elements.accountMsg.textContent,'Request denied');
    reject=false;
    await button.listeners.click(event);
    const last=calls.at(-1);
    assert.equal(last.path,'/api/device-codes');
    assert.equal(last.options.method,'DELETE');
    assert.equal(last.options.headers['X-CSRF-Token'],'test-csrf');
    assert.equal(context.devices.length,0);
    assert.equal(developmentRefreshes,1);
    assert.equal(button.disabled,false);
    assert.equal(elements.accountMsg.textContent,'Revoked 1 device.');
    const count=calls.length;
    await button.listeners.click(event);
    assert.equal(calls.length,count);
    console.log('PASS: safe device labels, rename, bulk revoke confirmation/CSRF, development refresh, empty state and error recovery');
})().catch(error=>{console.error(error);process.exitCode=1;});
