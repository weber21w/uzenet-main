"""Exercise the local real room server with TLS and synthetic fixture identities.

Requires Tools/local_uzenet_server.py; never connects to the public service.
"""
import socket, ssl, time, secrets

def receive(sock, count):
    data = b''
    while len(data) < count:
        part = sock.recv(count-len(data))
        assert part, 'Server closed a live TLS session'
        data += part
    return data

peers = []
try:
    rom = secrets.token_hex(4).encode()
    slots = []
    for i in range(2):
        peer = ssl._create_unverified_context().wrap_socket(
            socket.create_connection(('127.0.0.1',34567), timeout=5), server_hostname='localhost')
        peers.append(peer)
        peer.sendall(f'{i+1:08d}'.encode()+b'\x20'+rom+b'\x26\0\0\x35\xab')
        reply = receive(peer,3)
        assert reply[0] == 0x36 and reply[1]
        slots.append(reply[2])
    assert set(slots) == {0,1}
    for peer in peers: peer.sendall(b'\x27\0\1')
    starts = [receive(peer,6) for peer in peers]
    assert all(v[:2] == b'\x41\2' for v in starts)
    assert starts[0][3:] == starts[1][3:]
    # Longer than the server's 200 ms socket timeout, as during an SD load.
    time.sleep(2)
    for batch in range(10):
        payloads = [bytes(v for n in range(100) for v in (0x3c,(n+batch+i)&255,i)) for i in range(2)]
        for peer,data in zip(peers,payloads):
            # Deliberately split one command over TLS records.
            peer.sendall(data[:2]); peer.sendall(data[2:])
        for i,peer in enumerate(peers):
            other = 1-i
            expected = bytes(v for n in range(100) for v in (0x3c,slots[other],(n+batch+other)&255,other))
            assert receive(peer,len(expected)) == expected
    peers[0].close()
    assert receive(peers[1],1) == b'\x80'
    print('PASS: TLS matchmaking, idle loading pause, 2,000 relayed inputs, split commands, peer disconnect')
finally:
    for peer in peers: peer.close()
