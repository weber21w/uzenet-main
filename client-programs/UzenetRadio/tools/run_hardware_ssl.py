#!/usr/bin/env python3
"""Supervised real-Radio reset trial with checked AVR restoration and raw UART capture."""
import argparse
from datetime import datetime,timezone
import hashlib,json,os
from pathlib import Path
import signal,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1]


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--hardware-root',type=Path,required=True);p.add_argument('--eeprom-snapshot',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);p.add_argument('--profile',choices=('normal','ssl-link','ssl-identify','ssl-hello','ssl-baud','ssl-delayed'),required=True)
    p.add_argument('--packages',type=Path,default=ROOT/'build/hardware-ssl')
    p.add_argument('--seconds',type=int,default=90)
    p.add_argument('--isp-bitclock-us',type=int,choices=[2,4,8,16],default=2)
    a=p.parse_args();hw=a.hardware_root.resolve();out=a.output.resolve()
    if out.exists() or not 45<=a.seconds<=360:p.error('Fresh output and a 45..360 second capture are required')
    if hashlib.sha256(a.eeprom_snapshot.read_bytes()).hexdigest()!='3a3397d27e634d76403b40c33cc116d2f97d447fc0ef0114facced79f90455d3':p.error('Wrong preservation snapshot')
    os.environ['UZENET_ISP_BITCLOCK_US']=str(a.isp_bitclock_us);sys.path[:0]=[str(hw),str(ROOT/'tools')]
    from avr_session import Session,ACTIVE
    from analyze_ssl_wire import analyze
    from run_hardware_sync import scope_capture
    if ACTIVE.exists():raise RuntimeError('Another AVR session is active')
    packages=a.packages.resolve()
    if a.profile=='normal':
        rom=ROOT/'default/UN_RADIO.UZE'
        meta={'sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'reset_phase':None,'reset_hold_frames':None}
    else:
        m=json.loads((packages/'manifest.json').read_text());meta=m['profiles'][a.profile]
        rom=packages/meta['uze'];assert hashlib.sha256(rom.read_bytes()).hexdigest()==meta['sha256']
    out.mkdir(parents=True);session=Session(out/'session',eeprom_snapshot=a.eeprom_snapshot)
    result={'passed':False,'profile':a.profile,'rom_sha256':meta['sha256'],'reset_phase':meta['reset_phase'],'reset_hold_frames':meta['reset_hold_frames'],'started_utc':datetime.now(timezone.utc).isoformat(),'audio_timing_qualified':False}
    def save():(out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    save()
    def stop(signum,frame):raise InterruptedError(f'Signal {signum}')
    signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
    capture=None;log=None
    try:
        samples=2000000*a.seconds
        command=['sigrok-cli','--driver','fx2lafw','--config','samplerate=2m','--samples',str(samples),'--output-format','binary','--output-file',str(out/'logic.bin')]
        (out/'capture-command.json').write_text(json.dumps(command,indent=2)+'\n')
        log=(out/'logic.log').open('w');capture=subprocess.Popen(command,stdout=log,stderr=subprocess.STDOUT)
        time.sleep(.5)
        if capture.poll() is not None:raise RuntimeError('Analyzer stopped during startup')
        session.deploy(rom,hw/'esp-reset/build/ESPRESET.UZE')
        # Normal Radio runs with no controller automation or host serial link.
        result['sync']=scope_capture(out,hw);save()
        print('Waiting for independent UART capture',flush=True)
        if capture.wait(timeout=a.seconds+30):raise RuntimeError('Analyzer acquisition failed')
        log.close();log=None
        result['wire']=analyze(out/'logic.bin',2000000,samples,hw,fault_meta=None if a.profile=='normal' else meta)
        result['capture_sha256']=hashlib.sha256((out/'logic.bin').read_bytes()).hexdigest()
        result['passed']=result['wire']['passed'] and result['sync']['passed']
        result['runtime_endpoint_probe_available']=meta.get('runtime_endpoint_probe',False)
        result['runtime_endpoint_probe_used']=any(v['explicit_tls_connect_commands'] for v in result['wire']['bauds'].values())
        result['saved_profile_recovery_qualified']=result['passed'] and not result['runtime_endpoint_probe_used']
        save()
        print('SSL wire qualification:',result['wire']['passed'],flush=True)
    except BaseException as error:
        result['error']=f'{type(error).__name__}: {error}';raise
    finally:
        signal.signal(signal.SIGTERM,signal.SIG_IGN);signal.signal(signal.SIGINT,signal.SIG_IGN)
        if capture is not None and capture.poll() is None:
            capture.terminate()
            try:capture.wait(10)
            except subprocess.TimeoutExpired:capture.kill();capture.wait()
        if log is not None:log.close()
        try:
            if session.state.get('target_write_attempted') and not session.state.get('restore_verified'):session.restore()
        finally:
            result['original_avr_restored']=bool(session.state.get('restore_verified'));result['finished_utc']=datetime.now(timezone.utc).isoformat();save()
    if not result['passed']:raise SystemExit('Trial restored; no qualified SSL exchange in capture')
    print('PASS: real SSL exchange, sync and restoration',flush=True)


if __name__=='__main__':main()
