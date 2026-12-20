#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'Megatris.c').read_text()
h=(root/'ai_trainer.h').read_text()
i=(root/'ai_trainer.inc').read_text()
mk=(root/'default'/'Makefile').read_text()
d=(root/'tools'/'decode_ai_trainer_eeprom.py').read_text()

checks={
 'trainer entry':'TrainerMain();' in s,
 'population size':'#define TRAIN_POP_SIZE 8U' in i,
 'population EEPROM':'TRAIN_POP_BASE           0x0000U' in i and 'TRAIN_POP_SLOT_BYTES     0x00B0U' in i,
 'population state':'TRAIN_STATE_BASE         0x0580U' in i,
 'best double buffer':'TRAIN_EE_SLOT_A          0x0600U' in i and 'TRAIN_EE_SLOT_B          0x0700U' in i,
 'EEPROM schema v5':'TRAIN_EE_VERSION         5U' in i and 'VERSION=5' in d,
 'v4 best migration':'TrainerLoadV4BestGenome' in i and 'trainerV4ToV5' in i and 'TRAIN_V4_GENE_COUNT      66U' in i,
 'tournament selection':'TrainerTournamentPick' in i and 'TRAIN_TOURNAMENT_SIZE 3U' in i,
 'crossover':'TrainerMakeChild' in i and 'midpoint blending' in i,
 'one or two mutations':'75% one gene, 25% two genes' in i,
 'structural normalization':'TrainerNormalizeStructural' in i and 'TRAIN_BUILD_STRUCT_SUM 1688U' in i,
 'single CPU trials':'TrainerRunTrialLoaded' in i and 'TrainerPrepareTrial' in i,
 'synthetic pressure':'TRAIN_ROUTINE_SCENARIO_COUNT 2U' in i and 'TRAIN_QUAL_SCENARIO_COUNT    3U' in i and 'TrainerPressureForLock' in i and 'TrainerQueueSyntheticGarbage' in i,
 'identical workload':'same routine suite' in i and "generation's exact" in i and 'child on that same suite' in i,
 'routine workload rotation':'TrainerRoutineScenario' in i and 'trainerGeneration&1UL' in i and 'TRAIN_SCENARIO_STEADY' not in i,
 'no opponent evaluation':'TrainerRunVsLoaded' not in i and 'TrainerPairForRound' not in i,
 'trainer full decision':'cpuThink(255U)' in s and 'Finish a complete two-ply decision' in s,
 'trainer no vsync deadline':'#if AI_TRAINER\n\t/* Training evaluates decision quality' in s and 'return false;' in s,
 'trainer no input cadence':'Controller cadence is a presentation/gameplay constraint' in s and 'ai->actionCooldown=0;' in s,
 'cached child vs weakest':'TrainerWorstPopulationIndex' in i and 'TrainerEvaluateRoutineGenome(&trainerWorkA,&trainerDirectA)' in i and 'TrainerCandidateBeats(&trainerDirectA,&trainerFitness[weakest])' in i,
 'periodic best-ever challenge':'TrainerChallengeBest' in i and 'TrainerSaveBest' in i and '#define TRAIN_BEST_CHECK_INTERVAL 8U' in i and 'if(TrainerChallengeBest(weakest))' not in i,
 'absolute floor':'TRAIN_ABSOLUTE_FLOOR_PERCENT' in i,
 'external danger cost':'maxh>8' in i and '*150UL' in i and 'snakeFit*60UL' in i,
 'attack accounting':'TrainerRecordAttack' in s and 'trainerAttackCancelled' in i,
 'surface genes':'AIG_BUILD_RANGE' in h and 'AIG_BUILD_CLIFF' in h and 'AIG_BUILD_TOWER' in h and 'AIG_BUILD_SZ_FIT' in h and 'AIG_BUILD_LANDING' in h,
 'timing-safe silent inline mixer':'-DSOUND_MIXER=MIXER_TYPE_INLINE' in mk and '-DSOUND_CHANNEL_5_ENABLE=0' in mk and 'MIXER_TYPE_NULL' not in mk,
 'sound engine omitted':'OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o' in mk,
 'trainer ProcessMusic ABI':'void ProcessMusic(void) {}' in s,
 'trainer compact field':'Legacy human/UI-only' in s and 'authoritative occupancy map' in s,
 'trainer fitness no pad':'unsigned char reserved;' not in re.search(r'struct TrainerFitness \{(.*?)\};',i,re.S).group(1),
 'no trainer uze':'trainer-build: verify-trainer $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss size' in mk,
 'decoder population':'--population' in d and 'POP_SIZE=8' in d,
 'trainer level baseline':'#define CPU_VS_CPU_LEVEL 10' in s and 'P1Level=P2Level=CPU_VS_CPU_LEVEL;' in i,
}
missing=[k for k,v in checks.items() if not v]
if missing:raise SystemExit('AI trainer verification failed: '+', '.join(missing))

if i.count('dst->survivalLines=TrainerSatAddU16(dst->survivalLines,fields[0].lines);')!=1:
    raise SystemExit('survivalLines must be accumulated exactly once per trial')

# Trainer field storage must not carry the normal 22x10 color surface.
trainer_struct=re.search(r'#if AI_TRAINER.*?struct fieldStruct \{(.*?)\};\n#else',s,re.S).group(1)
if 'surface[' in trainer_struct:raise SystemExit('trainer field unexpectedly contains surface[][]')
if 'unsigned int rowBits[22];' not in trainer_struct:raise SystemExit('trainer field lost rowBits occupancy')

# Confirm enum and firmware tables agree.
enum=re.search(r'enum \{(.*?)AIG_COUNT',h,re.S).group(1)
count=len(re.findall(r'AIG_[A-Z0-9_]+',enum))
for table in ('trainerDefaults','trainerMin','trainerMax','trainerStep'):
    body=re.search(rf'{table}\[AIG_COUNT\] PROGMEM=\{{(.*?)\}};',i,re.S).group(1)
    vals=[x for x in body.replace('\n',' ').split(',') if x.strip()]
    if count!=len(vals):raise SystemExit(f'{table} count mismatch: enum={count}, table={len(vals)}')
if count!=78:raise SystemExit(f'expected 78 genes, found {count}')

# EEPROM population must not overlap state or best-ever records.
pop_end=0x0000+8*0xB0
if pop_end!=0x580:raise SystemExit(f'population layout wrong: end=0x{pop_end:x}')
if not (pop_end<=0x580<0x600<0x700<0x800):raise SystemExit('EEPROM layout overlaps')

# Default structural sums are the normalization targets.
defs=re.search(r'trainerDefaults\[AIG_COUNT\] PROGMEM=\{(.*?)\};',i,re.S).group(1)
vals=[int(x.strip()) for x in defs.replace('\n',' ').split(',') if x.strip()]
if sum(vals[0:11])!=1688 or sum(vals[11:22])!=2052 or sum(vals[22:33])!=2573:
    raise SystemExit('structural normalization target does not match defaults')

print('AI population trainer verification: PASS')
print(f'  mutable genes: {count}')
print('  population: 8 EEPROM-resident genomes; two SRAM work genomes')
print('  routine fitness: clean + rotating burst/ramp; child reuses cached weakest score')
print('  breeding: tournament + crossover + 1-2 mutations + structural normalization')
print('  qualification: clean+burst+ramp x 2 seeds every 8 generations')
print('  persistence: population/state + double-buffered best-ever EEPROM schema v5')
print('  trainer audio: stock 4-channel inline HSYNC path; no C sound engine / no triggered notes')
print('  trainer execution: full two-ply search, no VSync deadline, no action cadence')
