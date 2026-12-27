"""Test-only loopback UDP fault injection, covering authenticated relay/direct paths.

The LD_PRELOAD shim envelopes original endpoints; this proxy preserves each
client's NAT endpoint and never decrypts, changes or logs packet payloads.
Each client->relay or relay->client leg is impaired once. Direct peer packets
are impaired once on egress, so a configured delay is one-way for that path.
"""
import collections
import heapq
import random
import selectors
import socket
import struct
import threading
import time

MAGIC=b'USFP'
def envelope(endpoint,payload):return MAGIC+socket.inet_aton(endpoint[0])+struct.pack('!H',endpoint[1])+payload
def endpoint(packet):return socket.inet_ntoa(packet[4:8]),struct.unpack_from('!H',packet,8)[0]
def packet_type(payload):
    if len(payload)>4 and payload[:4]==b'UNR2':return str(payload[4])
    if len(payload)>=28 and payload[0]&0xc0==0xc0:return f'uv3:{payload[10]}'
    return None

class UdpFaultProxy:
    def __init__(self,clock=time.monotonic):
        self.clock=clock
        self.selector=selectors.DefaultSelector();self.socket=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        self.socket.bind(('127.0.0.1',0));self.socket.setblocking(False)
        self.port=self.socket.getsockname()[1];self.selector.register(self.socket,selectors.EVENT_READ,None)
        self.clients={};self.upstreams={};self.queue=[];self.serial=0
        self.lock=threading.RLock();self.stopped=False;self.error=None
        self.configure('bootstrap',0,0,0,1)
        self.thread=threading.Thread(target=self.run,daemon=True);self.thread.start()
    def configure(self,name,latency_ms,jitter_ms,loss,seed):
        with self.lock:
            self.name=name;self.latency_ms=latency_ms;self.jitter_ms=jitter_ms;self.loss=loss;self.seed=seed;self.rng=random.Random(seed)
            self.blackout_until=0;self.counts=collections.Counter();self.types=collections.Counter();self.delays=[]
    def blackout(self,seconds):
        with self.lock:self.blackout_until=self.clock()+seconds
    def snapshot(self):
        with self.lock:
            if self.error:raise RuntimeError(self.error)
            return dict(profile=self.name,latency_ms=self.latency_ms,jitter_ms=self.jitter_ms,loss_probability=self.loss,seed=self.seed,
                        counters=dict(self.counts),packet_types=dict(self.types),queued=sum(item[8]==self.name for item in self.queue),
                        observed_delivery_delay_ms=dict(min=min(self.delays,default=0),max=max(self.delays,default=0),samples=len(self.delays)))
    def drop(self,kind,payload,reason,counts=None,types=None):
        counts=self.counts if counts is None else counts
        types=self.types if types is None else types
        counts['dropped']+=1;counts[reason]+=1
        record=packet_type(payload)
        if record is not None:types[f'{kind}:drop:{record}']+=1
    def schedule(self,sock,payload,destination,kind,impair=True,wrapped_source=None):
        now=self.clock();self.counts['received']+=1;self.counts[kind]+=1
        if impair:self.counts['impaired_packets']+=1
        record=packet_type(payload)
        if record is not None:self.types[f'{kind}:seen:{record}']+=1
        if now<self.blackout_until:self.drop(kind,payload,'blackout_drops');return
        if impair and self.rng.random()<self.loss:self.drop(kind,payload,'random_drops');return
        delay=max(0,self.latency_ms+self.rng.uniform(-self.jitter_ms,self.jitter_ms)) if impair else 0
        self.serial+=1
        wire=envelope(wrapped_source,payload) if wrapped_source else payload
        heapq.heappush(self.queue,(now+delay/1000,self.serial,sock,wire,destination,now,kind,payload,self.name,self.counts,self.types,self.delays))
    def run(self):
        try:
            while not self.stopped:
                with self.lock:wait=min(.005,max(0,self.queue[0][0]-self.clock())) if self.queue else .005
                events=self.selector.select(wait)
                with self.lock:
                    for key,_ in events:
                        while True:
                            try:packet,source=key.fileobj.recvfrom(65536)
                            except BlockingIOError:break
                            if key.data is None:
                                if len(packet)<10 or packet[:4]!=MAGIC:raise ValueError('Unexpected proxy envelope')
                                destination=endpoint(packet);body=packet[10:]
                                if not destination[0].startswith('127.'):raise ValueError('Proxy must only route private loopback tests')
                                if source not in self.clients:
                                    upstream=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);upstream.bind(('127.0.0.1',0));upstream.setblocking(False)
                                    self.clients[source]=upstream;self.upstreams[upstream.getsockname()]=source
                                    self.selector.register(upstream,selectors.EVENT_READ,source)
                                direct=destination in self.upstreams
                                self.schedule(self.clients[source],body,destination,'direct_tx' if direct else 'relay_tx')
                            else:
                                # Peer-origin packets were impaired on egress already.
                                direct=source in self.upstreams
                                self.schedule(self.socket,packet,key.data,'direct_rx' if direct else 'relay_rx',not direct,source)
                    now=self.clock()
                    while self.queue and self.queue[0][0]<=now:
                        _,_,sock,wire,destination,at,kind,payload,profile,counts,types,delays=heapq.heappop(self.queue)
                        if now<self.blackout_until:self.drop(kind,payload,'blackout_drops',counts,types);continue
                        sock.sendto(wire,destination);counts['delivered']+=1
                        if kind!='direct_rx':delays.append((now-at)*1000)
        except Exception as exc:
            self.error=repr(exc)
    def close(self):
        self.stopped=True;self.thread.join(timeout=2)
        for sock in list(self.clients.values())+[self.socket]:sock.close()
        self.selector.close()
