"""Separate runtime omissions from moves whose retail data is unavailable.

This is a completion inventory, not a gameplay test. The supplied executable
is MK3; a C routine in the UMK3 checkout does not establish that its artwork
or SMOVE definition exists on that disc.
"""
import hashlib,json,struct
from pathlib import Path
from psx_assets import Disc,Fighter
from source_combat import check_executable
from source_object_flags import function,SOURCE
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]
OUT=asset_dir()


def inventory(exe,heaps):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    assert 'common_slam(32);' in function('MKSLAM.C','thrown_by_lia')
    assert 'airborn_xfer(do_air_slam);' in function('MOVES.C','smoke_block_close')
    assert 'do_robo_air_grab' in function('MOVES.C','robo2_block_close')
    assert 'free_xfer(do_air_slam);' in function('MOVES.C','robo2_lp_close')
    assert 'ANIM_SWAT_GUN' in function('MKSTAT.C','stat_do_swat_gun')
    # MK3's stationary jump table has Kano's swipe at 10 but no Stryker
    # gun at 11. Its secondary animation table has no gun entry either.
    assert word(0x80097b18+10*4)==0x80077368
    gun_entry=word(0x80097b18+11*4)
    gun_art=heaps['SWAT'].u32((65+5)*4)
    assert gun_entry==gun_art==0
    robot_art={name:heaps[name].u32((65+6)*4) for name in ('ROBO2','ROBO3')}
    assert all(robot_art.values())
    # air_slam_jumps[8]/[14] pass 0x39 to air_slam_init in MK3.
    # ANIM_AFB_ROBO2 is 65 in UMK3's expanded primary table, 57 in MK3.
    assert word(0x80072b68)==word(0x800727f8)==0x34060039
    victim_art={name:f.u32(57*4) for name,f in heaps.items()}
    assert all(victim_art.values())
    return dict(complete=False,authority='UMK3 C routines and supplied SCUS_94201 tables',
        executable_sha256=hashlib.sha256(exe).hexdigest(),
        source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MOVES.C','MKSLAM.C','MKSTAT.C','MKPROP.C','MKGUYS.H')},
        runtime_omissions=[],
        supported_source_mechanics=[
            dict(fighter='Cyrax',move='pursuit and LP air capture',source=['MOVES robo2_block_close/robo2_lp_close','MKPROP prop_do_robo_air_grab','MKSLAM robo2_air_slam'],checks=['robot-air-checks.json','robot-recovery-checks.json']),
            dict(fighter='Smoke',move='Block air throw',source=['MOVES smoke_block_close','MKSLAM smoke_air_slam/common_slam'],checks=['robot-air-checks.json']),
            dict(fighter='Cyrax',move='independent bombs and normal net',source=['MKZAP bomb3/rbomb4/bomb_gravity','MKREACT r_net','MOVES q_robo_net'],checks=['bombs-checks.json','bomb-contacts-checks.json','net-checks.json','cooldowns-avr-checks.json']),
            dict(fighter='Cyrax',move='jumping body slam and independent victim reactions',source=['MKSLAM robo2_slam/stick_him_with_me/thrown_by_robo2'],checks=['cyrax-body-checks.json','cyrax-body-interrupts-checks.json']),
        ],
        remaining_fidelity_limits=[
            'Original CPU policy is adapted; source-present move/voice callbacks and uncommon cross-controller interactions are not all verified',
            'Display target30Hz is not consistently achieved; timestamped input and game logic remain60Hz',
            'Real hardware and full retail UMK3 comparisons remain unverified',
        ],
        unavailable_retail_data=[
            dict(fighter='Stryker',move='UMK3 gun',source='MKSTAT stat_do_swat_gun; MOVES q_swat_gun; external SMOVE tables',
                mk3_stationary_table='0x80097b18',index=11,entry=gun_entry,
                mk3_art_index=70,art_pointer=gun_art,
                remaining='UMK3 gun artwork, command definition and retail validation data'),
            dict(fighter='Kano',move='UMK3 upball',reference='kano-upball-source-gap.json'),
            dict(move='UMK3 title and exclusive arena artwork',remaining='The supplied disc contains MK3 title and arenas'),
            dict(move='UMK3-only combo graph changes',reference='combos.json',
                remaining='ct_*2 assembly definitions absent from the C checkout; supplied disc has MK3 graphs'),
        ],
        supported_move_programs=json.loads((OUT/'command-programs.json').read_text())['programs'],
        caution='Command/program presence is not proof of move timing, collision, audiovisual completeness or original CPU policy.')


def main():
    disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
    try:
        exe=disc.get('MK3.EXE')
        names=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
        heaps={n:Fighter(disc.get(n+'/'+n+'.BIN'),exe) for n in names}
        report=inventory(exe,heaps)
    finally:disc.file.close()
    report['uze_sha256']=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest()
    report['matching_runtime_reports']=[]
    for f in sorted(OUT.glob('*checks.json')):
        check=json.loads(f.read_text())
        if check.get('passed') is True and check.get('uze_sha256')==report['uze_sha256']:
            report['matching_runtime_reports'].append(f.name)
    (OUT/'move-coverage-audit.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('complete','runtime_omissions','unavailable_retail_data')},indent=2))


if __name__=='__main__':main()
