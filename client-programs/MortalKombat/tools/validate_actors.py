"""Run release regressions against one fixed ROM, retaining per-check logs."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import argparse
import os

parser=argparse.ArgumentParser()
parser.add_argument('--no-publish',action='store_true')
parser.add_argument('--workers',type=int,default=3,choices=range(1,7))
parser.add_argument('--exclude',default='',help='Comma-separated checks already running separately; prevents publication.')
options=parser.parse_args()

R=Path(__file__).resolve().parents[1]
O=R/'build/actors'
logs=O/'validation-logs'
logs.mkdir(exist_ok=True)
sha=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest()
checks=['hitstop','endurance','ring','boss_moves','three_mixer','audio_stream','loading','world','single','select_reveal',
        'challenger','audio_menu','rounds','finish_transition','finishers',
        'hidden_roster','close_special','dynamics','throw_roots',
        'match_flow','punch_blood','pacing','throw_art','slide']
checks=['fatal_cache','fighter_loading','teleport','match_flow','finish_transition']+[name for name in checks if name not in ('match_flow','finish_transition')]
checks=['reptile','pacing','finishers','world','retained_scroll']+[name for name in checks if name not in ('pacing','finishers','world')]
if json.loads((O/'assets.json').read_text()).get('sprite_storage')=='unified-packed':
    checks+=['native_sweep_pixels']
checks+=['slide_recovery','recovery','recovery_render','body_collision','versus','presentation_fixes','boss_results','reported_issues','casts']
checks+=['goro_soak']
checks+=['air_kick_hold']
checks+=['combat_sound','rush_damage']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_recoil'):checks+=['torpedo_recoil']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_miss'):checks+=['torpedo_miss']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_hit'):checks+=['torpedo_hit']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_hit_recoil'):checks+=['torpedo_hit_recoil']
checks+=['audio_cues','recovery_audio']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_drain'):checks+=['torpedo_drain']
if json.loads((O/'assets.json').read_text()).get('native_torpedo_partial'):checks+=['torpedo_partial']
checks+=['torpedo_pending','damage_queues']
if json.loads((O/'assets.json').read_text()).get('native_sonya_moves'):checks+=['sonya_moves']
checks+=['movement_helpers']
checks+=['cpu_behaviour','special_matrix','simultaneous_hits']
checks+=['sweeps']
if 'ClipBounds' in {line.split()[-1] for line in (O/'MK.sym').read_text().splitlines() if line.split()}:
    checks+=['clip_bounds']
if 'RowDamage' in {line.split()[-1] for line in (O/'MK.sym').read_text().splitlines() if line.split()}:
    checks+=['row_damage']
commercial={'commercial-full':[], 'commercial-skip':['--skip'], 'commercial-pressure':['--pressure']}
network_checks={'rollback_game':'','network_socket_relay':'relay','network_socket_direct':'direct'}
if json.loads((O/'build.json').read_text()).get('network_enabled'):
    checks+=['rollback_state','network_cancel',*network_checks]
if json.loads((O/'build.json').read_text())['intro_enabled']:
    checks+=list(commercial)
if options.exclude:
    excluded=set(options.exclude.split(','));assert excluded<=set(checks),excluded
    checks=[name for name in checks if name not in excluded]

priority=['damage_queues','torpedo_pending','torpedo_partial','torpedo_drain','recovery_audio','torpedo_hit_recoil','torpedo_hit','torpedo_miss','torpedo_recoil','rush_damage','slide_recovery','native_sweep_pixels','recovery','recovery_render','reptile','fighter_loading','rollback_state','network_socket_direct','row_damage','rounds','rollback_game','network_socket_relay']
checks=[name for name in priority if name in checks]+[name for name in checks if name not in priority]

def run(name):
    report=O/f'{"round" if name=="rounds" else name.replace("_","-")}-checks.json'
    script='network_rollback' if name in network_checks else 'commercial' if name in commercial else name
    inputs=[R/f'tools/check_{script}.py',R/'tools/emulator_api.py',R/'tools/emulator_fixture.py',R/'tools/hud_reference.py',R/'tools/health_queue_reference.py',O/'MORTALK1.UZE']
    if name in ('torpedo_hit','torpedo_miss','torpedo_recoil','native_sweep_pixels','slide_recovery','recovery_render'):inputs.extend([R/'tools/pose_preservation.py',R/'tools/compact_combat_bitmaps.py',R/'tools/install_torpedo_hit.py',O/'native-torpedo-hit-art.json'])
    if name in ('torpedo_hit_recoil','torpedo_miss','torpedo_recoil'):inputs.append(R/'tools/audio_preservation.py')
    if name in ('torpedo_hit_recoil','torpedo_hit','slide_recovery','recovery_render'):inputs.extend([R/'tools/install_torpedo_hit_recoil.py',O/'native-torpedo-hit-recoil-art.json'])
    if name=='torpedo_hit_recoil':inputs.extend([O/'torpedo-hit-recoil-opt/baseline/MK.DAT',O/'native-torpedo-victim-reference.json',O/'native-torpedo-victim-lethal-reference.json',O/'sweep-recovery-layout.json',O/'assets.json',O/'MK.DAT',R/'tools/avr_call_fixture.py',R/'tools/pose_preservation.py'])
    if name=='boss_moves':inputs.append(O/'skull-contact-reference.json')
    if name=='rush_damage':inputs.extend([O/'rush-damage-rules.json',O/'native-rush-timing-reference.json',O/'native-slide-recovery-reference.json',O/'native-slide-block-reference.json',R/'tools/avr_call_fixture.py'])
    if name=='torpedo_recoil':inputs.extend([O/'native-torpedo-complete-art.json',O/'native-torpedo-reference.json',O/'torpedo-opt/baseline/MK.DAT',O/'assets.json',O/'MK.DAT',R/'tools/avr_call_fixture.py',R/'tools/install_torpedo_recoil.py'])
    if name=='torpedo_miss':inputs.extend([O/'native-torpedo-miss-art.json',O/'native-torpedo-miss-reference.json',O/'torpedo-flight-opt/baseline/MK.DAT',O/'assets.json',O/'MK.DAT',R/'tools/avr_call_fixture.py',R/'tools/install_torpedo_miss.py'])
    if name in ('slide_recovery','torpedo_recoil','recovery_render'):inputs.extend([R/'tools/install_torpedo_miss.py',O/'native-torpedo-miss-art.json'])
    if name=='combat_sound':inputs.extend([O/'shot-block-reference.json',O/'boss-sound-reference.json',O/'reaction-voices-reference.json',O/'audio-cues.json',R/'tools/avr_call_fixture.py'])
    if name in ('torpedo_drain','torpedo_hit','torpedo_hit_recoil','rush_damage'):inputs.extend([R/'tools/torpedo_health_reference.py',O/'native-torpedo-drain-reference.json'])
    if name=='damage_queues':inputs.extend([R/'tools/avr_call_fixture.py',R/'tools/audit_damage_queues.py',O/'native-damage-queues-reference.json',O/'native-close-damage-queues-reference.json',O/'native-extended-observer-reference.json',O/'damage-queue-rules.json',R/'tools/vendor/genesis-trace-extended-build.json',R/'tools/vendor/genesis_trace_extended_libretro.so',R/'tools/vendor/genesis_trace_extended_source.tar.gz'])
    if name=='torpedo_pending':inputs.extend([R/'tools/torpedo_health_reference.py',R/'tools/pose_preservation.py',R/'tools/avr_call_fixture.py',O/'native-torpedo-pending-reference.json',O/'native-torpedo-drain-reference.json',O/'assets.json',O/'MK.DAT'])
    if name=='torpedo_partial':inputs.extend([R/'tools/torpedo_health_reference.py',R/'tools/pose_preservation.py',R/'tools/avr_call_fixture.py',R/'tools/install_torpedo_partial.py',O/'native-torpedo-hit-partial-art.json',O/'native-torpedo-hit-recoil-partial-art.json',O/'native-torpedo-victim-partial-reference.json',O/'native-torpedo-drain-reference.json',O/'assets.json',O/'MK.DAT'])
    if name=='close_special':inputs.extend([R/'tools/torpedo_health_reference.py',O/'native-torpedo-drain-reference.json'])
    if name=='recovery_audio':inputs.extend([O/'audio-cues.json',O/'audio.json',O/'assets.json',O/'MK.DAT',R/'tools/install_recovery_audio.py',R/'tools/pose_preservation.py',O/'recovery-audio-opt/baseline/MK.DAT'])
    if name=='audio_cues':inputs.extend([O/'audio-cues.json',O/'audio.json',R/'tools/audio_cues.json',R/'tools/avr_call_fixture.py'])
    if name in ('throw_art','retained_scroll'):inputs.append(R/'tools/check_world.py')
    if name=='pacing':inputs.append(R/'tools/check_native_physics.py')
    if name=='dynamics':inputs.extend([O/'assets.json',O/'native-torpedo-miss-reference.json'])
    if name=='sonya_moves':inputs.extend([R/'tools/install_sonya_moves.py',R/'tools/pose_preservation.py',R/'tools/avr_call_fixture.py',O/'native-sonya-moves-art.json',O/'native-sonya-wave-reference.json',O/'native-sonya-leggrab-reference.json',O/'assets.json',O/'MK.DAT'])
    if name=='simultaneous_hits':inputs.append(O/'native-simultaneous-contacts-reference.json')
    if name=='special_matrix':inputs.extend([R/'tools/port_special_matrix.py',O/'native-special-matrix.json'])
    if name in ('sonya_moves','rush_damage'):inputs.append(O/'native-sonya-wave-reference.json')
    if name in network_checks:
        inputs += [R/'tools/rollback_peer_fixture.c',R/'tools/network_socket_fixture.c',R/'tools/network_socket_peer.py']
    if name in ('rollback_state','clip_bounds','row_damage','air_kick_hold','movement_helpers'):inputs.append(R/'tools/avr_call_fixture.py')
    if name=='rollback_state':inputs.extend([O/'audio-cues.json',O/'sweep-rules.json'])
    if name=='movement_helpers':inputs.append(O/'movement-helper-reference.json')
    if name=='native_sweep_pixels':inputs.extend([R/'tools/install_torpedo_recoil.py',O/'MK.DAT',O/'combat_assets.h',O/'recovery-art.json',O/'native-jump-recovery-art.json',O/'sweep-recovery-art.json',O/'assets.json'])
    if name=='slide_recovery':inputs.extend([R/'tools/check_slide_storage.py',R/'tools/compact_walk.py',R/'tools/sprite_storage.py',R/'tools/install_torpedo_recoil.py',O/'native-slide-recovery-art.json',O/'native-slide-recovery-reference.json',O/'native-slide-block-reference.json',O/'assets.json',O/'MK.DAT',R/'tools/avr_call_fixture.py'])
    if name=='sweeps':inputs.extend([O/'sweep-reference.json',O/'sweep-control-reference.json',O/'sweep-rules.json',R/'tools/avr_call_fixture.py'])
    if name in ('recovery','recovery_render','rollback_state'):inputs.extend([O/'sweep-recovery-reference.json',O/'sweep-recovery-layout.json'])
    if name=='air_kick_hold':inputs += [O/'air-kick-window-reference.json',O/'air-kick-motion-reference.json',O/'air-kick-contact-reference.json']
    if name=='air_kick_hold':inputs.append(O/'assets.json')
    if report.exists():
        try:saved=json.loads(report.read_text())
        except json.JSONDecodeError:saved={}  # Retry an interrupted/truncated report.
        if (name!='world' or 'stages' in saved) and saved.get('passed') and saved.get('rom_sha256')==sha and report.stat().st_mtime>=max(p.stat().st_mtime for p in inputs):
            print(name,'PASS (current report)',flush=True)
            return name,0
    with (logs/f'{name}.log').open('w') as log:
        if name in network_checks:
            import shlex
            if os.name=='nt':
                linux_root='/mnt/'+R.drive[0].lower()+R.as_posix()[2:]
                command='cd '+shlex.quote(linux_root)+' && MK_NET_SOCKET='+shlex.quote(network_checks[name])+' python3 tools/check_network_rollback.py'
                args=['wsl','-d','Ubuntu-22.04','--','bash','-lc',command]
            else:args=[sys.executable,str(R/'tools/check_network_rollback.py')]
        else:args=[sys.executable,str(R/f'tools/check_{script}.py'),*commercial.get(name,[])]
        env=dict(os.environ)
        if name in network_checks:env['MK_NET_SOCKET']=network_checks[name]
        if os.name!='nt':env.update(SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SDL_RENDER_DRIVER='software')
        result=subprocess.run(args,cwd=R,stdout=log,stderr=subprocess.STDOUT,env=env)
    print(name,'PASS' if result.returncode==0 else 'FAIL',flush=True)
    return name,result.returncode

with concurrent.futures.ThreadPoolExecutor(max_workers=options.workers) as pool:
    results=dict(pool.map(run,checks))
assert hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest()==sha,'ROM changed during validation'
(O/'validation.json').write_text(json.dumps(dict(rom_sha256=sha,passed=not any(results.values()),complete=not bool(options.exclude),checks=results),indent=2))
if any(results.values()):
    for name,code in results.items():
        if code:print((logs/f'{name}.log').read_text())
    sys.exit(1)
if not options.no_publish and not options.exclude:
    subprocess.run([sys.executable,str(R/'tools/publish_actors.py')],cwd=R,check=True)
