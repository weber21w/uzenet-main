"""Production COTD client + real two-seat drop-in endpoints; modeled network."""
import ctypes as C
import shutil
import subprocess
import tempfile
from pathlib import Path
from test_uzenet import ROOT, FIRMWARE, write_stubs, record


def main():
    with tempfile.TemporaryDirectory(prefix='cotd_join_') as name:
        tmp=Path(name);write_stubs(tmp)
        common=['gcc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-Wl,-Bsymbolic',
                f'-I{FIRMWARE/"include"}',f'-I{FIRMWARE/"client"}']
        subprocess.run(common+['-DWITH_UZENET=1','-DNETWORK_WORKSPACE_DEFINE','-DNETWORK_WORKSPACE_SIZE=160',
            f'-I{tmp}',f'-I{ROOT}',str(ROOT/'Tools/uzenet_host_regression.c'),
            str(FIRMWARE/'client/un_minimal.c'),str(FIRMWARE/'src/un_wire.c'),'-o',str(tmp/'a.so')],check=True)
        subprocess.run(common+[*[str(FIRMWARE/f'src/un_{n}.c') for n in
            ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
            str(FIRMWARE/'tests/relay_crypto.c'),str(ROOT/'Tools/cotd_network_peer_fixture.c'),
            '-lcrypto','-o',str(tmp/'peer.so')],check=True)
        shutil.copyfile(tmp/'a.so',tmp/'b.so')
        boards=[C.CDLL(str(tmp/f'{n}.so')) for n in ('a','b')];peer=C.CDLL(str(tmp/'peer.so'))
        for b in boards:
            for n in ('UzeNet_ExchangeInputs','UzeNet_HasError','UzeNet_MatchStarted','UzeNet_IsLoading'):
                getattr(b,n).restype=C.c_bool
        pending=[bytearray(),bytearray()];at=[bytearray(),bytearray()]
        started=[True,False];stage=[0,0];ack=[0,0];entered=[False,False];levels=[False,False]
        counts=[0,0];values=[[],[]];outputs=[[],[]];now=0;solo=0
        dropped=corrupted=False
        commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
        peer.fixture_reset();boards[0].UzeNet_Start();boards[0].UzeNet_StartAlone()
        for iteration in range(35000):
            now+=17
            for i,b in enumerate(boards):
                if not started[i]:continue
                b.UzeNet_AdvanceClock(1)
                for _ in range(4):
                    b.UzeNet_Pump()
                    for _ in range(3):
                        byte=b.test_take()
                        if byte<0:break
                        if stage[i]<5:
                            at[i].append(byte);assert commands[stage[i]].startswith(at[i])
                            if bytes(at[i])==commands[stage[i]]:
                                if stage[i] in (1,3):pending[i].extend(b'\r\nOK\r\n')
                                if stage[i]==4:pending[i].extend(b'\r\nOK\r\n>')
                                stage[i]+=1;at[i].clear()
                        else:peer.fixture_byte(i,byte,now)
                    if b.test_phase()==3 and not ack[i]:b.test_pin(0);ack[i]=now+51
                    if ack[i] and now>=ack[i] and not entered[i]:
                        b.test_pin(1);entered[i]=True
                        pending[i].extend(record(0x80,[85,78,4,2,255,1,0,7,6,40]))
                    if not entered[i] or b.test_flow():
                        for _ in range(min(3,len(pending[i]))):b.test_rx(pending[i].pop(0))
            peer.fixture_poll(now)
            for i,b in enumerate(boards):
                data=bytearray()
                while (byte:=peer.fixture_take(i))>=0:data.append(byte)
                if data and b.test_request()==26:
                    if i==0 and not dropped:dropped=True;continue
                    if i==1 and not corrupted:data[-2]^=1;corrupted=True
                pending[i].extend(data)
            for i,b in enumerate(boards):
                if not started[i]:continue
                assert not b.UzeNet_HasError(),(i,b.test_state(),b.UzeNet_GetError(),peer.fixture_phase())
                if not levels[i] and b.UzeNet_MatchStarted():
                    levels[i]=True;b.UzeNet_BeginLevel(1)
                    if i==0:b.UzeNet_StartAlone()
                if not levels[i] or b.UzeNet_IsLoading():continue
                inp=(counts[i]*13+i*37)&255;turn=((counts[i]*17+i*19)&255)-128
                li,ri,lt,rt=C.c_uint8(),C.c_uint8(),C.c_int8(),C.c_int8()
                if not b.UzeNet_ExchangeInputs(counts[i],inp,turn,C.byref(li),C.byref(lt),C.byref(ri),C.byref(rt)):continue
                if b.UzeNet_GetActiveMask()==1:
                    assert not i and ri.value==rt.value==0
                    solo+=1
                    if solo==100:started[1]=True;boards[1].UzeNet_Start()
                    continue
                assert b.test_join_done(), 'joint transfer must complete before paired simulation'
                values[i].append((inp,turn))
                pair=((li.value,lt.value),(ri.value,rt.value))
                outputs[i].append(pair if not i else pair[::-1]);counts[i]+=1
                depth=b.test_view_delay()
                assert depth==2 and b.test_view_count()==depth
                queue=[(b.test_view_input(n),b.test_view_turn(n)) for n in range(depth)]
                assert queue==([(0,0)]*depth+values[i])[-depth:]
            if min(counts)>=1800:break
        assert solo>=100 and min(counts)>=1800,(solo,counts)
        n=min(counts);assert outputs[0][:n]==outputs[1][:n]
        for f,pair in enumerate(outputs[0][:n]):
            expected=tuple((0,0) if f<2 else values[i][f-2] for i in range(2))
            assert pair==expected,(f,pair,expected)
        assert dropped and corrupted and peer.fixture_phase()==2
        assert all(b.test_join_done() for b in boards)
        for b in boards:b.UzeNet_Stop();assert b.test_stopped()
        print(f'PASS: {solo} solo grants, late admission, host snapshot, joint commit, {n} identical paired grants, signed turns, full-width neutral peer, lost/corrupt transfer replies and queued prediction inputs')


if __name__=='__main__':main()
