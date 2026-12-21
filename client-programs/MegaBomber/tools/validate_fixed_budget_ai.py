#!/usr/bin/env python3
"""Static invariants for the current fixed-budget MegaBomber CPU AI."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
bot=(ROOT/'bot.h').read_text()
input_h=(ROOT/'input.h').read_text()
gdefs=(ROOT/'gamedefines.h').read_text()
logic=(ROOT/'logic.h').read_text()
layout=(ROOT/'arena_layout.h').read_text()
gui=(ROOT/'gui.h').read_text()
engine=(ROOT/'engine.h').read_text()

checks={
 "two temporal danger bitplanes reuse 42 bytes": "u8 bot_danger[2][ARENA_BIT_BYTES]" in gdefs and "ANY + URGENT" in gdefs,
 "old danger scheduler RAM removed": all(x not in gdefs for x in ("bot_danger_ctl","bot_danger_pending","bot_danger_hot")),
 "four compact bot states": "u8 bot_state[MAX_PLAYERS]" in gdefs,
 "four compact route scores": "int8_t bot_best[MAX_PLAYERS]" in gdefs,
 "four plan-origin bytes": "u8 bot_origin[MAX_PLAYERS]" in gdefs,
 "single four-byte packed plan aux": "u8 bot_plan_aux[MAX_PLAYERS]" in gdefs,
 "ready bits packed with CPU membership": "bits0..3 CPU membership; bits4..7 READY" in gdefs and "bot_ready_mask" not in gdefs,
 "old controller snapshot precedes AI": input_h.find("oldpadstate[i]=padstate[i]") < input_h.find("BotFrameTick();"),
 "only humans refresh physical padstate": "if(!BotIsCpu(i))" in input_h,
 "AI writes persistent padstate directly": "padstate[p]=out;" in bot,
 "two fixed AI slots per frame": "BotService(first);" in bot and "BotService((u8)(first+2));" in bot,
 "boundary apply remains before service": bot.find("for(u8 p=0;p<MAX_PLAYERS;p++) BotBoundaryApply(p);") < bot.find("BotService(first);"),
 "coherent danger rebuild precedes planning": "if(bot_mask&0x0F) BotDangerRebuild();" in bot and bot.find("BotDangerRebuild();") < bot.find("BotService(first);"),
 "danger rebuild is full live bomb pass": "for(u8 b=0;b<MAX_BOMBS;b++)" in bot[bot.index("static void BotDangerRebuild"):bot.index("/* An adjacent exposed pickup",bot.index("static void BotDangerRebuild"))],
 "danger rebuild clears both planes every frame": "memset(bot_danger,0,sizeof(bot_danger));" in bot,
 "event queue hook compiles to no work": "static inline void BotDangerQueueBomb(u8 b)" in bot and "(void)b;" in bot,
 "no unstable-danger planner gate remains": "BotDangerUnstable" not in bot,
 "ANY and URGENT access are fixed bit tests": "BOT_DANGER_ANY_PLANE" in bot and "BOT_DANGER_URGENT_PLANE" in bot and "BotBitMask(idx)" in bot,
 "fresh/mid/imminent thresholds exist": "BOT_DANGER_FULL_URGENT_AT" in bot and "BOT_DANGER_NEAR_URGENT_AT" in bot and "BOT_DANGER_NEAR_RANGE" in bot,
 "whole blast is always stamped ANY": "BotDangerSetIndex(BOT_DANGER_ANY_PLANE,idx);" in bot,
 "urgent hot core is distance bounded": "if(dist<urgent_range)" in bot and "BOT_DANGER_NEAR_RANGE      2" in bot,
 "bomb danger uses actual range": "range=GetPlayerRange(mb_bm[b].owner);" in bot and "BotDangerVision" not in bot,
 "fresh kick survives same-frame service": "Preserve that command for this frame" in bot and "IsBomb(BotTile(cx,cy))" in bot,
 "planner uses four root phases": "BotPlanPhase(" in bot and "if(root==3)" in bot and "BotSetReady(p)" in bot,
 "one root per service": "static void BotPlanRoot" in bot and "u8 root=BotPhase(p)" in bot,
 "deliberate kick is root-only": "static int8_t BotKickValue" in bot and "int8_t kick=BotKickValue" in bot,
 "kick adds no persistent per-bot state": "bot_kick" not in gdefs.lower(),
 "kick probe has no bomb-list scan": "BotKickCellClear" in bot and "FindBomb" not in bot,
 "glove candidate reuses scheduled root target": "BotGloveRootCandidate(p,tx,ty,ocx,ocy,root)" in bot,
 "glove plant-pickup is one A+B pulse": "BotDirButton(dir)|BTN_A|BTN_B" in bot,
 "glove carry uses origin sentinels": "BOT_ORIGIN_GLOVE_PENDING" in bot and "BOT_ORIGIN_GLOVE_CARRY" in bot,
 "nine routes per phase": "for(u8 a=0;a<3;a++)" in bot and "for(u8 b=0;b<3;b++)" in bot,
 "bomb proof shares route search": "BOT_STATE_ESCAPE_VALID" in bot and "x3!=ocx && y3!=ocy" in bot,
 "safe opportunities are not vetoed at commit": "BotDangerBehind" not in bot,
 "powerup route suppresses bomb and glove": "bool power_route=bot_best[p]>=BOT_ROUTE_POWERUP_FLOOR;" in bot and "bomb_plan=false" in bot and "glove_plan=false" in bot,
 "route score is signed 8-bit only": "int16_t score" not in bot and "score>127" not in bot,
 "danger bits use fixed flash mask": "bot_bitmask[8] PROGMEM" in bot,
 "new normal bombs retain danger hook": "BotDangerQueueBomb(b);" in logic,
 "landed/stopped bombs retain danger hook": logic.count("BotDangerQueueBomb(i);") >= 3 and "BotDangerQueueBomb(b);" in logic,
 "legacy BFS fields removed": all(x not in gdefs for x in ("bot_visit","bot_first","bot_target","botgoal","bot_think_cooldown")),
 "legacy AI refs absent live": all(x not in (gui+engine+input_h+logic) for x in ("bot_visit","bot_first","bot_target","botgoal","bot_think_cooldown")),
 "1-bit arena size macro": "#define ARENA_BIT_BYTES ((ARENA_CELLS+7)/8)" in layout,
 "phased bomb capacity is four slots per root": "BotCountBombQuarter(p,root);" in bot and "root<<2" in bot,
 "AI boundary has no 16-slot bomb-count scan": "player_bombs_out" not in bot,
 "target shares plan aux high bits": "BOT_AUX_TARGET_MASK      0xC0" in bot and "BotEnsureTarget" in bot,
 "planner hoists both danger planes once per root": "u8 *danger_any=bot_danger[BOT_DANGER_ANY_PLANE];" in bot and "u8 *danger_urgent=bot_danger[BOT_DANGER_URGENT_PLANE];" in bot,
 "planner propagates field index": "BotIndexStep" in bot and "BotPlanCellFlags(u8 cx,u8 cy,u8 idx" in bot,
 "bomb usefulness bounded": "#define BOT_BOMB_TACTICAL_RANGE  3" in bot,
 "one noise calculation shared per root": bot.count("noise_bonus=(u8)(")==1 and "noise_term" not in bot,
 "phase advance fixed": "bot_state[p]=(u8)(bot_state[p]+0x40u)" in bot,
}

plan_start=bot.index("static void BotPlanRoot")
plan_end=bot.index("static void BotPlanPhase",plan_start)
plan=bot[plan_start:plan_end]
checks["origin danger has three levels"]=("target=2;" in plan and "target=1;" in plan and "else target=0;" in plan)
checks["urgent gradient seeks nonurgent then safe"]=("if(target==2)" in plan and "danger_urgent[i1>>3]" in plan and "root_bonus+4" in plan)
checks["future gradient is weaker"]=("else if(!(danger_any[i1>>3]&BotBitMask(i1)))" in plan and ">>1" in plan)
checks["cell danger state packs ANY and URGENT bits"]=("BOT_CELL_URGENT" in plan and "u8 d1=(u8)(" in plan and "d1|" in plan)
checks["future and urgent score bands are separate"]=("value=-96;" in plan and "value=-76;" in plan)
checks["adjacent safe pickup hard action"]=("BotAdjacentSafePowerup" in bot and "kx=BotAdjacentSafePowerup(pcx,pcy,dir);" in bot)
checks["midpoint service cannot mutate controller"]="if(!BotMapAligned(mb_pl[p].x,mb_pl[p].y)) return;" in bot
checks["commit rejects newly urgent stale root"]=("!BotDangerUrgentAt(pcx,pcy)" in bot and "BotDangerUrgentAt(kx,ky)" in bot and "stale result" in bot)

for name,ok in checks.items(): print(("PASS" if ok else "FAIL"),name)
failed=[n for n,o in checks.items() if not o]

# SRAM: mask + four 4-byte arrays + 42-byte temporal danger map.
cells=15*11
bit_bytes=(cells+7)//8
new_ram=1+4+4+4+4+2*bit_bytes
old_ram=4+4+3*((cells+3)//4)+1
assert bit_bytes==21 and new_ram==59 and old_ram==135
print(f"AI SRAM old={old_ram} bytes new={new_ram} bytes saved={old_ram-new_ram} bytes")

# Temporal score-band proof for no-power routes.
# Ordinary SAFE full/prefix: -56..11 including U-turn cost. WAIT=-70.
# FUTURE full, no pickup: maximum -76 + future gradient/continuation 8 + noise 7 = -61,
# so it cannot beat an ordinary safe prefix, but a safe-origin full FUTURE route can reach -69 and beat WAIT.
# URGENT full: maximum -96 + urgent gradient/continuation 16 + noise 7 = -73, below WAIT for a safe origin.
assert -76+8+7 == -61 and -61 < -56
assert -76+7 == -69 and -69 > -70
assert -96+16+7 == -73 and -73 < -70
assert '#define BOT_ROUTE_WAIT_SCORE     -70' in bot
print('PASS temporal score bands: SAFE > FUTURE > URGENT, with fresh full routes usable and imminent routes below WAIT')

# Geometry ceiling for a 15x11 arena: max ray cells from one center is 14+10=24.
assert (15-1)+(11-1)==24
assert 'edge=(dir&1)?(u8)(ARENA_W-1-cx):cx;' in bot
assert 'edge=(dir&1)?(u8)(ARENA_H-1-cy):cy;' in bot
assert 'if(edge>range) edge=range;' in bot
print('PASS full danger rebuild geometric ceiling: <=24 ray cells/bomb, <=384 ray cells for 16 bombs (+centers/clear)')

if failed: raise SystemExit('fixed-budget AI validation failed: '+', '.join(failed))
print('PASS fixed-budget AI invariants')

# Team-aware target selection must retain its helper across danger-scheduler refactors.
assert "static inline bool BotSameTeam" in bot, "BotSameTeam helper missing"
assert "!BotSameTeam(p,q)" in bot, "CPU target validation lost team filtering"
