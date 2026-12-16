#!/usr/bin/env python3
"""Check the installed desktop sender's real hint and file-producer behavior."""
import io
from pathlib import Path
import sys

# This checkout's test host has conflicting user/local attrs packages. Prefer
# its coherent distro packages for this optional interoperability check only.
if Path('/usr/lib/python3/dist-packages/wormhole').exists():
    sys.path.insert(0, '/usr/lib/python3/dist-packages')
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from wormhole_uzebox import configure
from twisted.protocols.basic import FileSender
from twisted.internet import defer, task
from wormhole.transit import TransitSender
from wormhole.util import dict_to_bytes

assert configure(['send', 'GAME.UZE']) == ['send', '--no-listen', 'GAME.UZE']
assert configure(['receive', '17-a3-f4']) == ['receive', '--no-listen', '17-a3-f4']

@defer.inlineCallbacks
def check(reactor):
    sender = TransitSender('tcp:transit.magic-wormhole.io:4001', no_listen=True, reactor=reactor)
    hints = yield sender.get_connection_hints()
    message = dict_to_bytes({'transit': {'abilities-v1': sender.get_connection_abilities(), 'hints-v1': hints}})
    assert len(message)+40 <= 320, 'desktop encrypted hints exceed AVR body buffer'
    # Include a conservative server envelope around the hex-encoded ciphertext.
    assert 2*(len(message)+40)+160 <= 768, 'desktop hint exceeds AVR JSON buffer'
    class Consumer:
        producer = None
        records = []
        def registerProducer(self, producer, streaming): self.producer = producer
        def unregisterProducer(self): self.producer = None
        def write(self, data): self.records.append(data)
    data = bytes(range(256))*273 + b'last'
    sink = Consumer()
    done = FileSender().beginFileTransfer(io.BytesIO(data), sink)
    while sink.producer: sink.producer.resumeProducing()
    yield done
    assert b''.join(sink.records) == data and max(map(len, sink.records)) <= 512
    print(f'PASS: installed desktop client emits {len(message)+40}-byte hints and <=512-byte records for {len(data)} bytes')

task.react(check)
