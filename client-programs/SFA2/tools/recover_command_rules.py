"""Record original command-rule evidence and its capture provenance."""
import json,struct,hashlib,csv
from next_special_data import R,load,special_rows,word
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
travel=list(struct.unpack_from('<4H',rom,0x1ff4d2));assert travel==[16,64,96,181]
report=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),bull_horn=dict(charge_helper='C60F67',dispatch='C61C9C',duration_tier_override='C61D60',charge_count=32,minimum_held_samples=33,release_trigger=True,button_priority=['PPP','LP+MP','LP+HP','MP+HP','KKK','LK+MK','LK+HK','MK+HK'],travel_parameter_rom_pc='1FF4D2',travel_parameters=travel,profile_order=[33,34,35,72]),hyakki=dict(gate='descending signed velocity at actor+35; input press OR release',punch=dict(entry='C13923',box=[-5,24,-67,19],throw_states=[12,14,16],strike_states=[34,36]),kick=dict(entry='C139EE',box=[-5,24,-38,19],throw_states=[24,26,28,30,32],strike_states=[18,20,22]),simultaneous='Punch helper runs first. A successful punch grab changes velocity and prevents the kick helper; otherwise kick overrides the failed punch strike.'),ground_helper='C104F9/C10558: near pushbox edge, signed facing offset and half-open radius',air_helper='C10699/C106F2: airborne victim and inclusive actor-center rectangle',command_record_bytes=15)
report['horn_captures']=[]
for c in load(R/'build/reference-timing/birdie-command-details')[:4]:
 s=special_rows(c);report['horn_captures'].append(dict(profile=c['profile'],updates=len(s),source_displacement=word(s[-1]['a'],9)-word(s[0]['a'],9)))
report['limitations']=['Bull Horn travel is a captured path; original dynamic distance/opponent-dependent termination is not yet implemented. The longest capture ends near its target before nominal full range.','Hyakki follow-up strike height adaptation uses a captured continuation plus height bias; original continuous physics remains to be ported.','Throw damage is the captured outcome, not a newly recovered random-damage formula. Port eligibility still maps to existing invulnerability/hit/knockdown states.','Circular input recognition, shared cancel/juggle rules and sub-60-Hz rendering remain existing limitations.']
report['sha256']={}
for name in ('birdie-command-details','akuma-command-details','zangief-command-details','akuma-branch-probes','akuma-hyakki-punch-contacts','akuma-hyakki-late-contacts','akuma-hyakki-strength-spaced'):
 for file in ('plan.json','initial.wram','compact-steps.bin','grab-checks.csv','executed-code.csv'):
  p=R/'build/reference-timing'/name/file
  if p.exists():report['sha256'][str(p.relative_to(R))]=hashlib.sha256(p.read_bytes()).hexdigest()
(R/'build/recovered-combat/command-rules.json').write_text(json.dumps(report,indent=2))
print('Recovered four Horn selectors, release charge, ground/air grab geometry and both Hyakki follow-up branches')
