#!/usr/bin/env python3
"""Supervised, SD-free Radio sync tests using the handed-over BL6 bench.

Explicitly programs temporary AVR applications and restores the checked original.
Uses existing Session and scope transports; no ESP flash or new probe wiring.
"""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import signal
import sys
import time

ROOT=Path(__file__).resolve().parents[1]


def stamp():return datetime.now(timezone.utc).isoformat()

def save(path,value):
    tmp=path.with_suffix(path.suffix+'.tmp');tmp.write_text(json.dumps(value,indent=2)+'\n');tmp.replace(path)


def scope_capture(directory,hw):
    import numpy as np
    from scope_usb import ScopeUSB
    from scope_waveform import export_waveforms
    from transport_capture import video_capture,hysteresis
    from analyze_hardware_capture import analyze
    record={'restored':False};settings=directory/'scope-settings.json'
    with ScopeUSB() as scope:
        query=lambda q:scope.query(q,4096).decode().strip()
        before={q:query(q) for q in ('TRMD?','TDIV?','WFSU?')}
        if before['TRMD?'] not in ('TRMD AUTO','TRMD NORM','TRMD STOP'):
            raise RuntimeError('Do not interrupt an existing SINGLE acquisition')
        record['before']=before;save(settings,record)
        try:
            # Change only timebase/acquisition, retaining probe/trigger/scale.
            scope._send_command('STOP');scope._send_command('TDIV 0.005S')
            scope._send_command('TRMD AUTO');query('*OPC?');query('INR?')
            deadline=time.monotonic()+8
            while not int(query('INR?').split()[1])&1:
                if time.monotonic()>deadline:raise TimeoutError('No fresh scope acquisition')
                time.sleep(.1)
            manifest=export_waveforms(scope,directory/'waveform',[1])
        finally:
            scope._send_command('STOP');scope._send_command(before['TDIV?'])
            scope._send_command(before['WFSU?']);scope._send_command('TRMD AUTO')
            query('*OPC?');scope._send_command(before['TRMD?'])
            record['after']={q:query(q) for q in before}
            record['restored']=record['after']==before;save(settings,record)
            if not record['restored']:raise RuntimeError('Scope settings restoration failed')
    info=manifest['channels']['C1'];wave=directory/'waveform'
    summary=video_capture(wave);save(directory/'video-summary.json',summary)
    data=np.frombuffer((wave/'C1-samples.i8').read_bytes(),dtype=np.int8)
    edges,levels=hysteresis(data)
    capture=directory/'sync.csv'
    with capture.open('w',newline='') as f:
        writer=csv.writer(f);writer.writerow(['time_s','sync'])
        writer.writerow([0,int(data[0]>=0)])
        for index,level in zip(edges,levels):writer.writerow([format(index*info['interval_s'],'.12f'),int(level)])
    result=analyze(capture,'sync',sample_rate=1/info['interval_s'])
    result.update(scope_settings_restored=record['restored'],hardware_tested=True,
                  audio_timing_qualified=False,voltage_calibrated=False)
    save(directory/'sync-results.json',result)
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--hardware-root',type=Path,required=True)
    parser.add_argument('--eeprom-snapshot',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--profiles',nargs='+',choices=('silence','low','high'),default=['silence','low','high'])
    args=parser.parse_args();hw=args.hardware_root.resolve();out=args.output.resolve()
    if out.exists():parser.error('Use a fresh output directory')
    # The preservation target came from the verified run-134 handoff.
    if hashlib.sha256(args.eeprom_snapshot.read_bytes()).hexdigest()!='3a3397d27e634d76403b40c33cc116d2f97d447fc0ef0114facced79f90455d3':
        parser.error('EEPROM preservation snapshot differs from verified handoff')
    os.environ['UZENET_ISP_BITCLOCK_US']='2'
    sys.path[:0]=[str(hw),str(ROOT/'tools')]
    from avr_session import Session,ACTIVE,program
    if ACTIVE.exists():parser.error('Existing AVR session must be restored by its owner')
    helper=hw/'esp-reset/build/ESPRESET.UZE'
    program(helper.read_bytes())
    manifest=json.loads((ROOT/'build/hardware-test/manifest.json').read_text())
    roms={}
    for name in args.profiles:
        info=manifest['profiles'][name];rom=ROOT/'build/hardware-test'/info['uze']
        if hashlib.sha256(rom.read_bytes()).hexdigest()!=info['sha256']:raise RuntimeError('Bench ROM hash mismatch')
        program(rom.read_bytes());roms[name]=rom
    out.mkdir(parents=True);result={'started_utc':stamp(),'passed':False,'profiles':{},'audio_timing_qualified':False}
    save(out/'results.json',result)
    def stop(signum,frame):raise InterruptedError(f'Signal {signum}; restoring original AVR')
    signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
    try:
        for name,rom in roms.items():
            directory=out/name;directory.mkdir()
            session=Session(directory/'session',eeprom_snapshot=args.eeprom_snapshot)
            report={'uze_sha256':manifest['profiles'][name]['sha256'],'restore_verified':False}
            result['profiles'][name]=report
            try:
                print('Deploying',name,flush=True);session.deploy(rom,helper)
                time.sleep(1)
                report['sync']=scope_capture(directory,hw)
                report['passed']=report['sync']['passed']
            finally:
                signal.signal(signal.SIGTERM,signal.SIG_IGN);signal.signal(signal.SIGINT,signal.SIG_IGN)
                if session.state.get('target_write_attempted') and not session.state.get('restore_verified'):
                    print('Restoring checked original AVR after',name,flush=True);session.restore()
                report['restore_verified']=bool(session.state.get('restore_verified'))
                save(out/'results.json',result)
                signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
            if not report.get('passed') or not report['restore_verified']:
                raise RuntimeError(f'{name} did not pass all sync/restoration checks')
        result.update(passed=True,original_avr_restored=not ACTIVE.exists())
    except BaseException as error:
        result['error']=f'{type(error).__name__}: {error}'
        raise
    finally:
        result['finished_utc']=stamp();save(out/'results.json',result)
    print('PASS: hardware sync checks and original AVR/scope restoration; audio unqualified (PD7 unprobed)',flush=True)


if __name__=='__main__':main()
