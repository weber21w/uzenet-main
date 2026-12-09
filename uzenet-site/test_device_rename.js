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
    let answer='Office Uzebox', calls=[], reloads=0, reject=false;
    const context = {
        document:{createElement:()=>new Element()},
        byId:id=>elements[id], devices:[device], csrfToken:'test-csrf',
        formatTime:()=> 'Never', prompt:()=>answer,
        api:async(path, options)=>{ calls.push({path,options}); if(reject) throw new Error('Rename denied'); },
        loadDevices:async()=>{reloads++;}, loadDevelopmentCertificates:async()=>{},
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
    assert.equal(elements.accountMsg.textContent,'Rename denied');
    assert.equal(rename.disabled,false);
    console.log('PASS: account device labels/serials use text, owner rename submits CSRF, cancel and error handling');
})().catch(error=>{console.error(error);process.exitCode=1;});
