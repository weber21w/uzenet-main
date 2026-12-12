#!/usr/bin/env python3
"""Decode calibrated Siglent 8N1 captures; raw decoded bytes stay private."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import numpy as np


def block(message):
    pos = message.index(b'#')
    digits = int(message[pos+1:pos+2])
    size = int(message[pos+2:pos+2+digits])
    start = pos+2+digits
    payload = message[start:start+size]
    if len(payload) != size:
        raise ValueError('Truncated waveform block')
    return payload


def calibrated(descriptor, data):
    desc = block(descriptor)
    if desc[:8] != b'WAVEDESC':
        raise ValueError('Unexpected waveform descriptor')
    endian = '<' if struct.unpack_from('<h', desc, 34)[0] == 1 else '>'
    kind = struct.unpack_from(endian+'h', desc, 32)[0]
    if kind != 0: raise ValueError('Expected BYTE waveform')
    count = struct.unpack_from(endian+'i', desc, 116)[0]
    gain, offset = struct.unpack_from(endian+'ff', desc, 156)
    # SDS1000X-E stores unattenuated volts/div and offset, not V/ADC code.
    probe = struct.unpack_from(endian+'f', desc, 328)[0]
    gain, offset = gain*probe/25, offset*probe
    interval = struct.unpack_from(endian+'f', desc, 176)[0]
    time_offset = struct.unpack_from(endian+'d', desc, 180)[0]
    samples = np.frombuffer(block(data), dtype=np.int8)
    if len(samples) != count or interval <= 0 or gain <= 0:
        raise ValueError('Invalid waveform scales/count')
    return samples, gain, offset, interval, time_offset


def decode(high, baud, interval):
    bit = 1/(baud*interval)
    if bit < 4: raise ValueError('Sample rate too low for requested baud')
    falls = np.flatnonzero(high[:-1] & ~high[1:])+1
    values, times = bytearray(), []
    cursor, errors = -1., 0
    for edge in falls:
        if edge < cursor: continue
        points = np.rint(edge + (np.arange(10)+.5)*bit).astype(np.int64)
        if points[-1] >= len(high): break
        sampled = high[points]
        if sampled[0] or not sampled[9]:
            errors += 1
            continue
        value = sum(int(sampled[i+1]) << i for i in range(8))
        values.append(value); times.append(float(edge*interval))
        cursor = edge+9.5*bit
    return bytes(values), times, errors


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('descriptor', type=Path)
    p.add_argument('data', type=Path)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--threshold', type=float, default=1.65)
    p.add_argument('--bauds', type=int, nargs='+', default=[9600,74880,115200,223460])
    a = p.parse_args()
    raw, gain, offset, dt, origin = calibrated(a.descriptor.read_bytes(), a.data.read_bytes())
    high = raw >= (a.threshold+offset)/gain
    rows = {'samples':len(raw),'sample_interval':dt,'time_origin':origin,
            'threshold_v':a.threshold,'low_fraction':float(np.mean(~high)),
            'gain':gain,'offset':offset,'bauds':{}}
    a.output.mkdir(parents=True,exist_ok=True,mode=0o700)
    for baud in a.bauds:
        if 1/(baud*dt) < 4: continue
        data,times,errors = decode(high,baud,dt)
        path = a.output/f'{baud}.bin';path.write_bytes(data);path.chmod(0o600)
        timing = a.output/f'{baud}-times.json';timing.write_text(json.dumps(times));timing.chmod(0o600)
        rows['bauds'][baud] = {'bytes':len(data),'framing_errors':errors,
             'printable_fraction':sum(b in (9,10,13) or 32<=b<127 for b in data)/max(1,len(data)),
             'sha256':hashlib.sha256(data).hexdigest()}
    (a.output/'summary.json').write_text(json.dumps(rows,indent=2)+'\n')
    print(json.dumps(rows,indent=2))


if __name__ == '__main__': main()
