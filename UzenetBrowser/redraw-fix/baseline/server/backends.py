"""Persistent Chromium backend and a deliberately limited static HTML fallback."""
from __future__ import annotations
import base64
from html.parser import HTMLParser
import io
import json
import os
from pathlib import Path
import selectors
import shutil
import subprocess
import urllib.parse

from fetch import FetchError, GuardedProxy, fetch
from connection_log import CURRENT

HOME = 'uze:home'

def home_document():
    return {'url':HOME,'title':'Uzenet Browser','blocks':[
        {'kind':'text','text':'Uzenet Browser - 64 column text and eight color pictures'},
        {'kind':'text','text':'A opens the selected item. Left/right select items. Up/down scroll. L/R page. B goes back. X enters a URL. START reloads. SELECT toggles the keyboard. Y opens a picture.'},
        {'kind':'text','text':'The server renders modern websites. Text is sent as characters; pictures use Mode 748 color bands.'},
        {'kind':'image','id':'demo','url':'uze:demo-image','text':'Open the built-in color picture'},
        {'kind':'link','id':'example','url':'https://example.com','text':'Visit example.com'},
    ]}

def demo_image():
    from PIL import Image,ImageDraw
    image=Image.new('RGB',(384,192),'#d8efff')
    draw=ImageDraw.Draw(image)
    draw.rectangle((0,105,384,191),fill='#00a040')
    draw.ellipse((270,12,340,82),fill='#ffff20')
    draw.polygon(((20,150),(125,30),(235,150)),fill='#3030d0')
    draw.polygon(((140,165),(245,65),(360,165)),fill='#c020c0')
    draw.rectangle((155,120,225,175),fill='white')
    draw.rectangle((180,140,200,175),fill='black')
    out=io.BytesIO();image.save(out,format='PNG');return out.getvalue()

class StaticParser(HTMLParser):
    def __init__(self,url):
        super().__init__(convert_charrefs=True)
        self.url=url;self.blocks=[];self.pending='';self.skip=0;self.active=None
        self.forms=[];self.form=None;self.title='';self.in_title=False
    def flush(self):
        text=' '.join(self.pending.split());self.pending=''
        if text:self.blocks.append({'kind':'text','text':text})
    def atom(self,kind,**kwargs):
        self.flush();entry={'kind':kind,'id':'s%d'%len(self.blocks),**kwargs};self.blocks.append(entry);return entry
    def handle_starttag(self,tag,attrs):
        a=dict(attrs)
        if tag in ('script','style','noscript','template'):self.skip+=1;return
        if self.skip:return
        if tag=='title':self.in_title=True;return
        if tag in ('p','div','br','h1','h2','h3','h4','li','tr','section','article'):self.flush()
        if tag=='form':
            self.form={'action':urllib.parse.urljoin(self.url,a.get('action',self.url)),
                       'method':a.get('method','get').lower(),'fields':{}}
            self.forms.append(self.form)
        if tag=='a' and a.get('href'):
            self.active=self.atom('link',text='',url=urllib.parse.urljoin(self.url,a['href']))
        elif tag=='img' and a.get('src'):
            self.atom('image',text=a.get('alt','Picture'),url=urllib.parse.urljoin(self.url,a['src']))
        elif tag=='input':
            kind=a.get('type','text').lower();name=a.get('name','')
            if self.form is not None and name:self.form['fields'][name]=a.get('value','')
            if kind!='hidden':
                entry=self.atom('button' if kind in ('submit','button') else 'input',
                                text=a.get('value','Submit') if kind=='submit' else a.get('placeholder',name or kind),
                                value=a.get('value',''),inputType=kind,name=name,form=self.form)
        elif tag=='button':
            self.active=self.atom('button',text='',form=self.form)
    def handle_endtag(self,tag):
        if tag in ('script','style','noscript','template'):
            self.skip=max(0,self.skip-1);return
        if self.skip:return
        if tag=='title':self.in_title=False
        if tag in ('a','button'):self.active=None
        if tag=='form':self.form=None
        if tag in ('p','div','h1','h2','h3','h4','li','tr','section','article'):self.flush()
    def handle_data(self,data):
        if self.skip:return
        if self.in_title:self.title+=data
        elif self.active is not None:self.active['text']+=' '+data
        else:self.pending+=' '+data

class StaticBackend:
    name='Static HTML (JavaScript unavailable)'
    def __init__(self,allow_loopback=False,**kwargs):
        self.allow_loopback=allow_loopback;self.doc=home_document();self.audit=CURRENT.get()
    def load(self,url,data=None):
        if url==HOME:self.doc=home_document();return self.doc
        actual,content,raw=fetch(url,self.allow_loopback,data,'application/x-www-form-urlencoded' if data is not None else None,audit=self.audit)
        if 'html' not in content and not content.startswith('text/'):
            self.doc={'url':actual,'title':'Picture','blocks':[{'kind':'image','id':'direct-image','url':actual,'text':'Open picture'}]}
        else:
            parser=StaticParser(actual);parser.feed(raw.decode('utf-8','replace'));parser.flush()
            self.doc={'url':actual,'title':parser.title,'blocks':parser.blocks[:2048]}
        return self.doc
    def activate(self,item):
        if item['kind']=='link':return self.load(item['url'])
        return self.submit(item)
    def fill(self,item,value):
        item['value']=value
        if item.get('form') is not None and item.get('name'):
            item['form']['fields'][item['name']]=value
        return self.doc
    def submit(self,item):
        form=item.get('form')
        if not form:return self.doc
        data=urllib.parse.urlencode(form['fields'])
        if form['method']=='post':return self.load(form['action'],data.encode())
        p=urllib.parse.urlsplit(form['action']);query=p.query+('&' if p.query and data else '')+data
        return self.load(urllib.parse.urlunsplit(p._replace(query=query)))
    def image(self,item):
        if item['url']=='uze:demo-image':return demo_image()
        if item['url'].startswith('data:image/'):
            _,body=item['url'].split(',',1)
            raw=base64.b64decode(body,validate=True)
            if len(raw)>4*1024*1024:raise FetchError('Picture exceeds limit')
            return raw
        return fetch(item['url'],self.allow_loopback,audit=self.audit)[2]
    def close(self):pass

class ChromiumBackend:
    name='Chromium'
    def __init__(self,allow_loopback=False,executable=None,**kwargs):
        self.proxy=GuardedProxy(allow_loopback,audit=CURRENT.get())
        self.process=None;self.doc=home_document()
        try:
            self.process=subprocess.Popen([shutil.which('node') or 'node',str(Path(__file__).with_name('browser_helper.cjs'))],
                  stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,text=True,bufsize=1)
            self.rpc({'op':'init','proxy':self.proxy.url,'executable':executable})
        except BaseException:
            self.close();raise
    def rpc(self,command):
        self.process.stdin.write(json.dumps(command)+'\n');self.process.stdin.flush()
        with selectors.DefaultSelector() as wait:
            wait.register(self.process.stdout,selectors.EVENT_READ)
            if not wait.select(25):raise FetchError('Browser operation timed out')
        line=self.process.stdout.readline()
        if not line:raise FetchError('Browser process stopped')
        result=json.loads(line)
        if result.get('error'):raise FetchError(result['error'])
        return result
    def load(self,url):
        self.doc=home_document() if url==HOME else self.rpc({'op':'load','url':url})
        return self.doc
    def activate(self,item):
        if self.doc['url']==HOME:return self.load(item['url'])
        self.doc=self.rpc({'op':'activate','id':item['id']});return self.doc
    def fill(self,item,value):
        self.doc=self.rpc({'op':'fill','id':item['id'],'value':value});return self.doc
    def submit(self,item):
        self.doc=self.rpc({'op':'submit','id':item['id']});return self.doc
    def image(self,item):
        if item['url']=='uze:demo-image':return demo_image()
        return base64.b64decode(self.rpc({'op':'image','id':item['id']})['image'])
    def close(self):
        if self.process:
            self.process.terminate()
            try:self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:self.process.kill();self.process.wait()
            for stream in (self.process.stdin,self.process.stdout):
                if stream:stream.close()
        self.proxy.close()

def backend_factory(kind='auto',allow_loopback=False,executable=None):
    def create():
        if kind!='static':
            try:return ChromiumBackend(allow_loopback,executable)
            except (OSError,ValueError) as exc:
                if kind=='chromium':raise
        return StaticBackend(allow_loopback)
    return create
