"""Public, unauthenticated music searches using curl. No API keys or browser.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import hashlib
from html.parser import HTMLParser
import ipaddress
import json
import os
from pathlib import Path
import selectors
import socket
import subprocess
import tempfile
import time
from urllib.parse import parse_qs, quote, urlencode, urljoin, urlsplit, urlunsplit

HOSTS = {'modarchive.org','www.modarchive.org','api.modarchive.org',
         'vgmrips.net','www.vgmrips.net','new.vgmrips.net'}


class FetchError(Exception):
    pass


class CurlHTTP:
    def __init__(self, directory, hosts=HOSTS, allow_local=False, cache_bytes=64*1024*1024):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True,exist_ok=True)
        self.hosts = set(hosts)
        self.allow_local = allow_local
        self.requests = 0
        self.cache_bytes = cache_bytes
        import threading
        self.cache_lock = threading.Lock()

    def get(self, url, maximum, deadline, ttl=3600):
        key = hashlib.sha256(url.encode()).hexdigest()
        body_path, meta_path = self.directory/(key+'.body'), self.directory/(key+'.json')
        meta = {}
        if meta_path.exists() and body_path.exists():
            try:
                meta = json.loads(meta_path.read_text())
                if meta['expires'] > time.time() and body_path.stat().st_size <= maximum:
                    return body_path.read_bytes()
            except (OSError,ValueError,KeyError):
                meta = {}
        original = url
        try:
            for _ in range(4):
                parts = urlsplit(url)
                if parts.scheme not in ('http','https') or parts.hostname not in self.hosts or parts.username or parts.password:
                    raise FetchError('disallowed source URL')
                port = parts.port or (443 if parts.scheme == 'https' else 80)
                if not self.allow_local and port not in (80,443):
                    raise FetchError('disallowed source port')
                addresses = socket.getaddrinfo(parts.hostname,port,type=socket.SOCK_STREAM)
                address = next((a[4][0] for a in addresses if self.allow_local or ipaddress.ip_address(a[4][0]).is_global),None)
                if not address:
                    raise FetchError('non-public source address')
                remaining = min(5.0,deadline-time.monotonic())
                if remaining <= .05:
                    raise FetchError('source time budget exhausted')
                with tempfile.TemporaryDirectory(prefix='curl-',dir=self.directory) as tmp:
                    header = Path(tmp)/'headers'
                    command = ['curl','--disable','--silent','--show-error','--fail',
                               '--noproxy','*','--globoff','--proto','=http,https',
                               '--connect-timeout',str(min(2,remaining)),
                               '--max-time',str(remaining),'--max-filesize',str(maximum),
                               '--user-agent','UzeNet-Music/1.0 (+https://uzenet.us)',
                               '--resolve',f'{parts.hostname}:{port}:[{address}]' if ':' in address else f'{parts.hostname}:{port}:{address}',
                               '--dump-header',str(header)]
                    if meta.get('etag'):
                        command += ['--header','If-None-Match: '+meta['etag']]
                    if meta.get('modified'):
                        command += ['--header','If-Modified-Since: '+meta['modified']]
                    command += ['--url',urlunsplit(parts._replace(fragment=''))]
                    process = subprocess.Popen(command,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
                    output = bytearray()
                    try:
                        with selectors.DefaultSelector() as selector:
                            selector.register(process.stdout,selectors.EVENT_READ)
                            while selector.get_map():
                                left = deadline-time.monotonic()
                                if left <= 0:
                                    raise FetchError('source deadline')
                                for event,_ in selector.select(min(left,.2)):
                                    block = os.read(event.fileobj.fileno(),65536)
                                    if not block:
                                        selector.unregister(event.fileobj)
                                    else:
                                        output.extend(block)
                                        if len(output) > maximum:
                                            raise FetchError('source response too large')
                        code = process.wait(timeout=max(.05,deadline-time.monotonic()))
                    finally:
                        if process.poll() is None:
                            process.kill()
                        process.wait()
                        process.stdout.close()
                    self.requests += 1
                    raw_headers = header.read_bytes() if header.exists() else b''
                    if len(raw_headers) > 65536:
                        raise FetchError('source headers too large')
                    headers = {}
                    status = 0
                    for line in raw_headers.decode('latin1').splitlines():
                        if line.startswith('HTTP/'):
                            status = int(line.split()[1]);headers = {}
                        elif ':' in line:
                            name, value = line.split(':',1)
                            headers[name.lower()] = value.strip()
                    if status in (301,302,303,307,308):
                        url = urljoin(url,headers.get('location',''))
                        meta = {}
                        continue
                    if status == 304 and body_path.exists():
                        meta['expires'] = time.time()+ttl
                        self._atomic(meta_path,json.dumps(meta).encode())
                        return body_path.read_bytes()
                    if code or status != 200:
                        raise FetchError('source HTTP failure '+str(status))
                    # Detect challenge/error HTML; do not cache it as music or
                    # attempt browser challenges, cookies or identity spoofing.
                    if b'Access Denied' in output[:20000] or b'Anubis' in output[:20000]:
                        raise FetchError('source blocks automated access')
                    if ttl:
                        saved = {k:headers.get(h,'')[:512] for k,h in [('etag','etag'),('modified','last-modified')]}
                        saved['expires'] = time.time()+ttl
                        with self.cache_lock:
                            bodies = sorted(self.directory.glob('*.body'),key=lambda p:p.stat().st_mtime)
                            used = sum(p.stat().st_size for p in bodies)
                            for old in bodies:
                                if used+len(output) <= self.cache_bytes:
                                    break
                                used -= old.stat().st_size
                                old.unlink(missing_ok=True)
                                old.with_suffix('.json').unlink(missing_ok=True)
                            if len(output) <= self.cache_bytes:
                                self._atomic(body_path,output)
                                self._atomic(meta_path,json.dumps(saved).encode())
                    return bytes(output)
            raise FetchError('too many redirects')
        except (FetchError,OSError,subprocess.SubprocessError) as error:
            # Cached HTTP metadata may be stale; all advertised audio is still
            # independently validated and stored immutably by the worker.
            if body_path.exists() and body_path.stat().st_size <= maximum:
                meta['expires'] = time.time()+60
                self._atomic(meta_path,json.dumps(meta).encode())
                return body_path.read_bytes()
            reason = str(error) if isinstance(error,FetchError) else type(error).__name__
            raise FetchError('source unavailable: '+urlsplit(original).hostname+'; '+reason)

    @staticmethod
    def _atomic(path, data):
        fd, name = tempfile.mkstemp(dir=path.parent,prefix=path.name+'.')
        try:
            with os.fdopen(fd,'wb') as out:
                out.write(data)
            os.replace(name,path)
        finally:
            if os.path.exists(name):
                os.unlink(name)


class ModuleLinks(HTMLParser):
    def __init__(self):
        super().__init__()
        self.modules, self.artists = [], []
        self.current = None

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'a':
            query = parse_qs(urlsplit(attrs.get('href','')).query)
            request = query.get('request',[''])[0]
            ident = query.get('query',[''])[0]
            if urlsplit(attrs.get('href','')).path.endswith('member.php') and 'search-result-link' in attrs.get('class','').split():
                request,ident = 'view_by_artistid',urlsplit(attrs['href']).query
            if urlsplit(attrs.get('href','')).path.endswith('module.php'):
                request,ident = 'view_by_moduleid',urlsplit(attrs['href']).query
            if request in ('view_by_moduleid','view_by_artistid') and ident.isdigit():
                self.current = (request,ident,attrs.get('title',''),'')

    def handle_data(self, text):
        if self.current:
            request, ident, title, old = self.current
            self.current = request, ident, title, old+text

    def handle_endtag(self, tag):
        if tag == 'a' and self.current:
            request, ident, title, text = self.current
            text = text.strip()
            if request == 'view_by_moduleid' and text.lower().endswith('.mod'):
                self.modules.append(dict(provider='modarchive',id=ident,filename=text,
                                         title=title or text,author='',collection='The Mod Archive',tags='Amiga ProTracker MOD'))
            elif request == 'view_by_artistid' and text:
                self.artists.append((ident,text))
            self.current = None


def modarchive(http, query, maximum, deadline, limit=12, profile=None):
    field, sep, term = query.partition(':')
    if not sep or field.lower() not in ('name','title','author','composer','tag','collection','game'):
        field,term = '',query
    term = term.strip()
    base = 'https://modarchive.org/index.php?'
    parser = ModuleLinks()
    if field.lower() in ('author','composer'):
        url = base+urlencode(dict(request='search',query=term,search_type='search_artist',submit='Find'))
        parser.feed(http.get(url,2*1024*1024,deadline).decode('utf-8','replace'))
        count = 0
        for ident,author in parser.artists[:2]:
            page = ModuleLinks()
            page.feed(http.get('https://modarchive.org/modules.php?'+ident,2*1024*1024,deadline).decode('utf-8','replace'))
            for item in page.modules:
                item['author'] = author
                yield item
                count += 1
                if count >= limit:
                    return
        return
    search_type = {'name':'filename','title':'songtitle','tag':'module_instruments'}.get(field.lower(),'filename_or_songtitle')
    url = base+urlencode(dict(request='search',query=term,search_type=search_type,submit='Find'))
    parser.feed(http.get(url,2*1024*1024,deadline).decode('utf-8','replace'))
    seen = set()
    for item in parser.modules:
        if item['id'] not in seen:
            seen.add(item['id'])
            yield item
            if len(seen) >= limit:
                break


def vgmrips(http, query, maximum, deadline, limit=12, profile=None):
    field,sep,term = query.partition(':')
    if not sep or field.lower() not in ('title','name','collection','game','author','composer'):
        field,term = '',query
    term = term.strip()
    foreign = {'songs':{'fields':['id','filename','track_name_en','track_name_jp']},
               'pack_chips':{'foreign':{'chip':{'fields':['name','url']}}}}
    where = {'conditions':[{'field':'title','type':'like','value':'%'+term+'%'}]}
    if field.lower() in ('author','composer'):
        where = {'foreign':{'songs':{'foreign':{'song_staff':{'foreign':{'person':{
            'conditions':[{'type':'or','value':[{'field':'name_en','type':'like','value':'%'+term+'%'},
                                               {'field':'name','type':'like','value':'%'+term+'%'}]}]}}}}}}}
    elif field.lower() in ('title','name'):
        where = {'foreign':{'songs':{'conditions':[{'field':'track_name_en','type':'like','value':'%'+term+'%'}]}}}
    aliases = {'psg':['sn76489','ay-3-8910','ym2149'], 'gb':['game-boy-dmg'],
               'nes':['nes-apu'], 'pokey':['pokey'], 'vb':['vsu-vue'],
               'ws':['wonderswan','wonder-swan']}
    if profile in aliases:
        where.setdefault('foreign',{})['pack_chips'] = {'foreign':{'chip':{
            'conditions':[{'type':'or','value':[{'field':'url','type':'=','value':chip}
                                              for chip in aliases[profile]]}]}}}
    params = dict(fields=['id','url','title'],foreign=foreign,where=where,limit=3,_p='packs')
    url = 'https://new.vgmrips.net/api/packs?'+urlencode({'query':json.dumps(params,separators=(',',':'))})
    response = json.loads(http.get(url,2*1024*1024,deadline).decode('utf-8'))
    if not isinstance(response.get('results'),list):
        raise FetchError('invalid VGMRips public response')
    count = 0
    for pack in response['results']:
        slug = pack.get('url','')
        if not slug or '/' in slug or slug in ('.','..'):
            continue
        chip_records = [c.get('chip',{}) for c in pack.get('pack_chips',[])]
        chips = ' '.join(str(c.get('name','')) for c in chip_records)
        # Reject visibly mixed/dual packs before downloading individual songs.
        # Admission still checks every actual clock and command in the file.
        if profile in aliases:
            if not 1 <= len(chip_records) <= (2 if profile == 'pokey' else 1):
                continue
            if any(chip.get('url') not in aliases[profile] for chip in chip_records):
                continue
        for song in pack.get('songs',[]):
            filename = song.get('filename','')
            if not filename or len(filename) > 512 or '/' in filename or '\\' in filename:
                continue
            yield dict(provider='vgmrips',id=str(song['id']),filename=filename,
                       title=song.get('track_name_en') or song.get('track_name_jp') or filename,
                       author='',collection=pack.get('title',''),tags=chips,
                       url='https://new.vgmrips.net/files/packs/'+quote(slug,safe='')+'/'+quote(filename,safe=''))
            count += 1
            if count >= limit:
                return


def download_url(item):
    if item['provider'] == 'modarchive':
        return 'https://api.modarchive.org/downloads.php?'+urlencode({'moduleid':item['id']})
    return item['url']


class ModuleCredits(HTMLParser):
    def __init__(self):
        super().__init__()
        self.heading = None
        self.registered = False
        self.capture = None
        self.artists = []

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'h2':
            self.heading = ''
            self.registered = False
        if tag == 'a' and self.registered and urlsplit(attrs.get('href','')).path.endswith('member.php'):
            self.capture = ''

    def handle_data(self, text):
        if self.heading is not None:
            self.heading += text
        if self.capture is not None:
            self.capture += text

    def handle_endtag(self, tag):
        if tag == 'h2':
            self.registered = 'registered artist' in (self.heading or '').lower()
            self.heading = None
        if tag == 'a' and self.capture is not None:
            if self.capture.strip():
                self.artists.append(self.capture.strip())
            self.capture = None


def enrich_mod(http, item, deadline):
    if item['author'] or deadline-time.monotonic() < .4:
        return item
    url = 'https://modarchive.org/index.php?'+urlencode(dict(request='view_by_moduleid',query=item['id']))
    try:
        parser = ModuleCredits()
        parser.feed(http.get(url,2*1024*1024,deadline).decode('utf-8','replace'))
        item['author'] = ', '.join(dict.fromkeys(parser.artists))[:512]
    except FetchError:
        pass
    return item
