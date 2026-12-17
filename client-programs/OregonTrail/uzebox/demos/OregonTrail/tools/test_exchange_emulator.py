#!/usr/bin/env python3
"""Two actual AVR ROMs through saved ESP TLS, with trade disconnect/restart faults."""
import argparse,binascii,contextlib,ctypes as C,hashlib,json,socket,struct,sys,tempfile,threading,time
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
from verify_exchange_journal import Exchange
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'server'))
from oregon_service import OregonService,HEADER,exact
from oregon_trades import TradeStore
class FaultService(OregonService):
    def __init__(self,store):
        super().__init__(trades=store);self.drop_commit=set();self.drop_ack=set();self.drop_confirm=set();self.drop_cancel=set();self.duplicates=False
    def handle(self,uid,tid,packet):
        if packet[:4]==b'OT\x02\x04' and uid in self.drop_confirm:return []
        if packet[:4]==b'OT\x02\x06' and uid in self.drop_cancel:return []
        replies=super().handle(uid,tid,packet);result=[]
        for target,reply in replies:
            if reply[:4]==b'OT\x02\x83' and reply[10]==1:
                if target in self.drop_commit or (target in self.drop_ack and reply[11]&4):continue
            result.append((target,reply))
            if self.duplicates and reply[:3]==b'OT\x02':result.append((target,reply))
        return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True);p.add_argument('--server-root',type=Path,required=True)
    p.add_argument('--fixture-tools',type=Path,required=True);p.add_argument('--cases',default='cancel_disconnect,commit_disconnect,restart_confirmed,restart_applied,cancel_commit_race,replay_completed')
    a=p.parse_args();sys.path.insert(0,str(a.fixture_tools));from uzenet_local import LocalNetwork
    rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey']
    names={n:symbol(elf,n) for n in ('oregon_exchange','oregon_exchange_view','oregon_online','bufferedKey','bufferedKeyShifted')}
    reports=[]
    with tempfile.TemporaryDirectory(prefix='oregon-trade-avr-') as d,contextlib.ExitStack() as outer:
        fixture=LocalNetwork(a.server_root,Path(d)/'network',players=2,baud=9600);outer.callback(fixture.stop);fixture.start()
        for case in a.cases.split(','):
            print('CASE',case,flush=True)
            with contextlib.ExitStack() as stack:
                dbpath=Path(d)/(case+'.db');store=TradeStore(dbpath);service=FaultService(None);errors=[];ready=threading.Event();bus_send=threading.Lock()
                bus=socket.socket(socket.AF_UNIX);bus.connect(str(Path(fixture.runtime.name)/'room.sock'))
                def dispatch():
                    writer=TradeStore(dbpath);service.trades=writer;ready.set()
                    try:
                        while True:
                            uid,tid,size=HEADER.unpack(exact(bus,5));data=exact(bus,size)
                            for target,reply in service.handle(uid,tid,data):
                                with bus_send:bus.sendall(HEADER.pack(target,2,len(reply))+reply)
                    except (EOFError,OSError):pass
                    except BaseException as error:errors.append(repr(error))
                    finally:writer.close()
                worker=threading.Thread(target=dispatch,daemon=True);worker.start();assert ready.wait(5)
                def close_bus():
                    bus.shutdown(socket.SHUT_RDWR);bus.close();worker.join(timeout=3);store.close()
                stack.callback(close_bus)
                emus=[];expected=[];guarded=[]
                configs=['\n'.join(line for line in record['config'].read_text().splitlines() if line.startswith(('Serial','Esp','Baud','Uart','Wifi','Ssl')))+'\n' for record in fixture.identities]
                def close(e):
                    if not getattr(e,'_closed',False):e._closed=True;e.__exit__(None,None,None)
                def launch(i,raw=None,eeprom=None):
                    e=Emulator(a.emulator,rom,config_text=configs[i]);e.__enter__();stack.callback(close,e)
                    if eeprom is not None:e.write('EEPROM',0,eeprom)
                    if raw is not None:
                        crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
                        e.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
                    e.wait(lambda:programs.active(e,'journey',consumed=True),frames=2400);e.run(140);return e
                def x(e):return Exchange.from_buffer_copy(e.read('SRAM',names['oregon_exchange'],C.sizeof(Exchange)))
                def view(e):return e.read('SRAM',names['oregon_exchange_view'],1)[0]
                def party(e):return Party.from_buffer_copy(e.read('SRAM',programs.party['journey'],C.sizeof(Party)))
                def keys(e,text):
                    for ch in text:
                        e.wait(lambda:e.read('SRAM',names['bufferedKey'],1)==b'\0',step=1,frames=300)
                        e.write('SRAM',names['bufferedKeyShifted'],bytes((ord(ch),)));e.write('SRAM',names['bufferedKey'],bytes((ord(ch),)))
                        e.wait(lambda:e.read('SRAM',names['bufferedKey'],1)==b'\0',step=1,frames=300);e.run(12)
                def pump(predicate,frames=2400):
                    for n in range(0,frames,20):
                        if predicate():return
                        for e in emus:e.run(20)
                    raise AssertionError((case,'timeout',[(view(e),x(e).id,x(e).phase) for e in emus],errors))
                def guard(e):
                    flash=e.read('FLASH',0,65536);pcs={0xf030//2}|{n//2 for n in range(0xf000,65536,2) if flash[n:n+2] in (b'\xe8\x95',b'\xf8\x95')}
                    for pc in pcs:e.command(f'BREAK SET {pc}')
                    e.flash_guard_addresses=pcs;guarded.append((e,flash))
                for i in range(2):
                    q=sample_party();q.route=7;q.landmark=7;q.next_landmark=9;q.leg_remaining=40-i*5
                    q.month=4+5*i;q.items[2]=100;q.items[6]=700;q.names[0].value=('Alice','Bob')[i].encode();expected.append(bytes(q));emus.append(launch(i,bytes(q)))
                pump(lambda:all(e.read('SRAM',names['oregon_online']+12,1)==b'\4' and int.from_bytes(e.read('SRAM',names['oregon_online'],2),'little') for e in emus))
                for e in emus:guard(e)
                alice,bob=emus;keys(alice,'o3\r5\r');alice.run(30)
                assert view(alice)==1,(view(alice),x(alice).phase)
                keys(alice,'\r');pump(lambda:view(alice)==2)
                keys(bob,'o3\r5\r');pump(lambda:view(bob)==2)
                assert x(alice).id==x(bob).id and x(alice).give==x(bob).take and x(alice).give_count==x(bob).take_count
                alice.screenshot(ROOT/'tests/results'/('trade_review_'+case+'.png'))
                def confirm(e):e.press(16);e.run(30);e.press(8);e.run(70)
                tid=x(alice).id
                stale_offer=b'OT\x02\x83'+store.view(1001,store.get(1001,tid))
                confirm(alice);pump(lambda:x(alice).phase==1)
                assert [bytes(party(e)) for e in emus]==expected,'first confirmation changed inventory'
                if case=='cancel_disconnect':
                    alice.command('SERIAL_SET ROUTE 0');service.players.pop(1001,None)
                    bob.press(8);bob.run(30) # Review defaults to Cancel.
                    alice.run(1250);alice.command('SERIAL_SET ROUTE 1')
                    pump(lambda:x(alice).phase==3 and view(alice)==0,frames=4200)
                    assert [bytes(party(e)) for e in emus]==expected
                    assert store.get(1001,tid)['state']==2
                else:
                    if case=='cancel_commit_race':
                        service.drop_cancel.add(1001);alice.press(1);alice.run(30)
                    service.drop_commit.add(1001);service.duplicates=True
                    confirm(bob);pump(lambda:x(bob).phase==3 and view(bob)==0)
                    assert store.get(1001,tid)['state']==1
                    assert x(alice).phase==1 and bytes(party(alice))==expected[0]
                    assert (party(bob).items[2],party(bob).items[6])==(120,680)
                    if case=='restart_applied':
                        service.drop_commit.clear();service.drop_ack.add(1001)
                        pump(lambda:x(alice).phase==2)
                        assert (party(alice).items[2],party(alice).items[6])==(80,720)
                    if case.startswith('restart_'):
                        saved=alice.read('EEPROM',0,2048);close(alice)
                        service.drop_commit.clear();service.drop_ack.clear()
                        alice=launch(0,eeprom=saved);emus[0]=alice;guard(alice)
                    else:
                        alice.command('SERIAL_SET ROUTE 0');service.players.pop(1001,None)
                        alice.run(1250);service.drop_commit.clear();service.drop_cancel.clear();alice.command('SERIAL_SET ROUTE 1')
                    pump(lambda:x(alice).phase==3 and view(alice)==0,frames=4200)
                    assert (party(alice).items[2],party(alice).items[6])==(80,720)
                    assert (party(bob).items[2],party(bob).items[6])==(120,680)
                    assert sum(party(e).items[2] for e in emus)==200 and sum(party(e).items[6] for e in emus)==1400
                    for e in emus:
                        assert e.read('EEPROM',0x200,1)!=b'\xa7' and e.read('EEPROM',0x300,1)!=b'\xa7'
                if case=='replay_completed':
                    def inject(packet):
                        with bus_send:bus.sendall(HEADER.pack(1001,2,len(packet))+packet)
                    def replay_attempt():
                        baseline=bytes(party(alice));saved=alice.read('EEPROM',0,2048)
                        keys(alice,'5\r');pump(lambda:view(alice)==1)
                        # A stale COMMIT alone cannot attach itself to a draft.
                        commit=b'OT\x02\x83'+store.view(1001,store.get(1001,tid))
                        inject(commit);alice.run(30)
                        assert x(alice).id==0 and view(alice)==1
                        service.drop_commit.add(1001)
                        inject(stale_offer);pump(lambda:view(alice)==2)
                        confirm(alice)
                        assert x(alice).phase==0 and x(alice).id==tid,'stale OPEN was confirmed'
                        assert bytes(party(alice))==baseline and alice.read('EEPROM',0,2048)==saved
                        alice.screenshot(ROOT/'tests/results'/'trade_stale_offer_rejected.png')
                        alice.press(1);alice.run(30);service.drop_commit.clear()
                        assert view(alice)==0
                    replay_attempt()
                    saved=alice.read('EEPROM',0,2048);baseline=bytes(party(alice));close(alice)
                    alice=launch(0,raw=baseline,eeprom=saved);emus[0]=alice;guard(alice)
                    pump(lambda:alice.read('SRAM',names['oregon_online']+12,1)==b'\4' and int.from_bytes(alice.read('SRAM',names['oregon_online'],2),'little'))
                    keys(alice,'o3\r');alice.run(30)
                    replay_attempt() # Fresh process, cleared markers, preserved receipt data.
                    keys(alice,'5\r');pump(lambda:view(alice)==1);keys(alice,'\r');pump(lambda:view(alice)==2)
                    keys(bob,'5\r');pump(lambda:view(bob)==2)
                    assert x(alice).id>tid and x(alice).id==x(bob).id
                    confirm(alice);confirm(bob)
                    pump(lambda:all(x(e).phase==3 and view(e)==0 for e in emus))
                    assert (party(alice).items[2],party(alice).items[6])==(60,740)
                    assert (party(bob).items[2],party(bob).items[6])==(140,660)
                for e,flash in guarded:
                    if not getattr(e,'_closed',False):assert e.read('FLASH',0,65536)==flash
                assert not errors,errors
                emus[0].screenshot(ROOT/'tests/results'/('trade_'+case+'.png'))
                reports.append({'case':case,'status':'PASS','transaction':tid,'flash_or_spm_hits':0,'two_players':True,'completed_replay_and_next_trade':case=='replay_completed'})
                print(reports[-1],flush=True)
    report={'status':'PASS','rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'cases':reports,'sd_input_files':['OREGON85.UZE']}
    (ROOT/'tests/results/exchange_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
