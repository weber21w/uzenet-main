"""Publish a bounded source-backed gap register, not a claim of full parity."""
import hashlib,html,json,os
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/gameplay-audit';O.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
rows=[
 ('human-controls','candidate-fixed','Human/CPU control separation','Human SELECT remains a physical taunt/menu button; special shortcuts use a reserved CPU-only flag rejected by GameTickPair. Music no longer mutes on SELECT.',['fifo_display/game.c','fifo_display/audio.c','tools/test_production_controls.c','tools/check_cpu_control_equivalence.py']),
 ('custom-combos','recovered-not-integrated','Custom Combo mode','Original activation/timer/interruption, 18 Ryu/Ken ground-special timelines and targeted cancel/expiry rules have checked ROM traces. Custom damage/victim physics, other fighters and runtime/rollback integration remain open; the runtime has no Custom Combo mode.',['fifo_display/game.h','fifo_display/game.c','assets/custom-combos.json','assets/custom-combo-moves.json','assets/custom-combo-moves.bin','tools/recover_custom_combos.py','tools/recover_custom_moves.py']),
 ('gen-crane','missing','Gen second style','Current dispatch exposes Hyakurenko/Gekiro and Zanei/Shitenshu only. Stance switching, second-style normals, Jasen/Ouga and second-style supers need recovery/import.',['fifo_display/game.c','assets/gen-actions.json']),
 ('gen-countdown','recovered-not-integrated','Gen Shitenshu status','Countdown routine is recovered and replayed against entry/exit traces; runtime state, cancellation, low-health and alternate-victim behavior remain open.',['assets/gen-countdown.json','tools/recover_gen_countdown_contract.py']),
 ('command-normals','missing-or-incomplete','Command/proximity normals','Legacy Ryu/Ken dispatch selects normal by button/crouch only. Audit their forward-command normals and near/far variants across the full roster.',['fifo_display/game.c','fifo_display/normal_moves.h']),
 ('ken-roll','missing','Ken forward roll','Legacy Ken parser has no QCB+punch roll dispatch.',['fifo_display/game.c']),
 ('guy-followups','missing-or-incomplete','Guy follow-ups and chains','QCF special timelines exist, but no Guy-specific extra-button/run branch or Izuna victim-acquisition path is present. CommandGrabAcquire rejects identities below 9. Audit target chains as well.',['fifo_display/game.c','assets/guy-actions.json']),
 ('bison-warp','missing','Bison warp','ChargeCommand does not recognize the direction plus multiple-button teleport command for Bison.',['fifo_display/game.c']),
 ('air-throws','missing','Ordinary air throws','TryThrow rejects either fighter being airborne. Existing dedicated airborne command grabs are a separate implemented path.',['fifo_display/game.c']),
 ('alpha-counters','implemented-provisional','Alpha Counters','Recovered profiles 96/97 are playable. Input uses press edges and a fixed step window; original parser details and CPU selection need further checks.',['fifo_display/game.c','tools/test_alpha_counters.c']),
 ('recovery-roll','implemented-provisional','Recovery roll','Original roll poses/velocity are used. Strength-dependent duration and 12-update landing buffer remain provisional.',['fifo_display/game.c']),
 ('reaction-math','partly-source-tested','Reaction/damage/meter parity','Many recovered fixtures pass. Audit exceptions, low-health/chip KO thresholds, counter modifiers, dizzy/mash recovery and all-character combo scaling.',['fifo_display/game.c','tools/export_impacts.py','tools/test_airguard_meter.c']),
 ('trades-hitstop','implemented-provisional','Trades and hitstop','Both melee contacts are computed before resolution. A global hitstop counter still needs parity checks for asymmetric trades and projectile freezing.',['fifo_display/game.c','tools/export_impacts.py']),
 ('projectile-clashes','implemented-provisional','Projectile clashes','Hit counts are subtracted, including normal versus super shots. Clash distances/cooldowns and all character-specific projectile rules need original comparisons.',['fifo_display/game.c']),
 ('taunts','partial','Taunts','SELECT triggers a voice only; no dedicated animation state or once-per-round limit is implemented.',['fifo_display/game.c','fifo_display/game.h']),
 ('round-rules','partly-source-tested','Round decisions','Basic timeout, tie and KO fixtures exist. Verify simultaneous KO, repeated/final draws, state carryover and end-of-round input boundaries.',['fifo_display/game.c','tools/test_round_timer.c','tools/test_round_end.c']),
 ('cpu-ai','port-specific','CPU behavior','Difficulty/reaction schedules are port heuristics. Validate fairness and useful actions; original SNES AI parity is not claimed.',['fifo_display/game.c']),
 ('optional-fighters','incomplete-and-omitted','Rose/Sodom/Rolento','Default omits all three. Rose Reflect/Illusion and Sodom special recovery/failed-counter behavior remain incomplete. Optional code does not currently fit the application budget.',['fifo_display/roster_config.h','tools/recover_remaining_move_rules.py']),
 ('timing-network','partly-source-tested','Timing under dropped rendering/rollback','Input queues, bounded catch-up and bundled rollback have regression coverage. Continue outcome comparisons for move additions; hardware/physical Wi-Fi validation remains separate.',['fifo_display/game.c','fifo_display/network.c','tools/check_network_game.py'])]
systems=[dict(id=i,status=s,name=n,finding=f,evidence=e) for i,s,n,f,e in rows]
custom=json.loads((R/'assets/custom-combos.json').read_text())
assert custom['validation']['passed'] and not custom['runtime_implemented']
systems[1]['validation']=custom['validation']
moves=json.loads((R/'assets/custom-combo-moves.json').read_text())
assert moves['validation']['passed'] and not moves['runtime_implemented']
systems[1]['validation']['move_recovery']=moves['validation']
control=R/'build/control18-release/production-control-avr-checks.json'
cpu=R/'build/cpu-control-equivalence-checks.json'
if control.exists() and cpu.exists():
 c=json.loads(control.read_text());a=json.loads(cpu.read_text())
 if c['passed'] and a['passed'] and a['source_sha256']==sha(R/'fifo_display/game.c'):
  systems[0]['status']='source-and-emulator-tested'
  systems[0]['validation']={'human_input_cases':648,'cpu_comparison_ticks':a['simulation_ticks'],
      'physical_pad_cases':len(c['cases']),'reports':[str(control.relative_to(R)),str(cpu.relative_to(R))]}
roster=json.loads((R/'assets/fighters.json').read_text());fighters=[]
gap_map={'gen':['gen-crane','gen-countdown'],'ken':['ken-roll','command-normals'],
    'ryu':['command-normals'],'guy':['guy-followups'],'m-bison':['bison-warp']}
for i,f in enumerate(roster):
 key=f.get('key',f['name'].lower().replace(' ','-'));row=dict(id=i,name=f['name'],default_enabled=i not in (14,16,17),
    engine='legacy' if not f['engine'] else 'sequence',complete_move_parity_verified=False)
 if f.get('sequence'):
  data=json.loads((R/f"assets/resources/combat/{f['sequence']}.json").read_text())
  row.update(recovered_profile_slots=len(data['profiles']),capture_unsupported_slots=data.get('unsupported_profiles',[]))
  row['slot_note']='Fixed profile slots are not a canonical original move list; unused slots do not by themselves prove a missing move.'
 row['known_findings']=gap_map.get(key,[])
 fighters.append(row)
paths=sorted({p for v in systems for p in v['evidence']})
assert all((R/p).is_file() for p in paths)
report=dict(schema=1,source_build=18,reference='Original SNES USA ROM',source_rom_sha256=sha(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
 scope='Initial checked gap register plus roster/profile coverage. A complete move-by-move original-game comparison is still open.',
 source_sha256={p:sha(R/p) for p in paths},systems=systems,fighters=fighters,
 priorities=['Custom Combo mechanics','Gen complete move set/status behavior','Command normals, air throws and follow-ups','Defense/reversal/input timing','Combat math and round-rule edge cases'])
(R/'assets/gameplay-parity.json').write_text(json.dumps(report,indent=2)+'\n')
(O/'inventory.json').write_text(json.dumps(report,indent=2)+'\n')
content=''.join('<tr><td>'+html.escape(v['name'])+'</td><td>'+html.escape(v['status'])+'</td><td>'+html.escape(v['finding'])+'</td></tr>' for v in systems)
(O/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>SFA2 gameplay parity audit</title><style>body{font:16px system-ui;max-width:1200px;margin:40px auto;background:#16191f;color:#eef}table{border-collapse:collapse}td,th{padding:14px;border-bottom:1px solid #556;text-align:left;vertical-align:top}</style><h1>Gameplay parity audit</h1><p>'+html.escape(report['scope'])+'</p><table><tr><th>Area</th><th>Status</th><th>Finding</th></tr>'+content+'</table>',encoding='utf-8')
print('Checked gap register:',len(systems),'areas;',len(fighters),'roster entries. No complete-game parity claim.')
