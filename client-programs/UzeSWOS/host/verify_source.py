#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'main.c').read_text();cfg=(root/'uzeswos_config.h').read_text();asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text();pitch_h=(root/'pitch_assets.h').read_text();sprites_c=(root/'player_sprites.c').read_text();sprites_h=(root/'player_sprites.h').read_text();gk_h=(root/'goalkeeper_sprites.h').read_text();tactics=(root/'tactics_assets.c').read_text();team=(root/'team_assets.c').read_text();team_h=(root/'team_assets.h').read_text();swos=(root/'swos.c').read_text();swos_h=(root/'swos.h').read_text();render=(root/'render.c').read_text();hud=(root/'hud.c').read_text();make=(root/'default/Makefile').read_text()
assert '#define SWOS_SIM_DIV               2u' in cfg
assert '#define SWOS_HALF_SECONDS' in cfg and '#define SWOS_EXTRA_HALF_SECONDS' in cfg
assert '#define SWOS_KNOCKOUT_MATCH' in cfg and '#define SWOS_ENABLE_PENALTIES' in cfg
assert 'if(buildPhase==0u)' in main and 'SWOS_DrawBackgroundRows(0u,16u)' in main and 'SWOS_DrawBackgroundRows(16u,48u)' in main
# Pass 24E/24F: foreground SPI traffic starts only after the build buffer is available;
# the full path releases foreground SPI reservation before publishing the new frame.
assert main.index('waitDisplayBufferAvailable();') < main.index('displayFrameStartSpiBegin();')
assert main.index('displayReleaseSpi();') < main.rindex('updateDisplay();')
assert '#define SWOS_PLAYER_COUNT         22u' in cfg
assert '#define SWOS_METATILE_SIZE         6u' in cfg
assert '#define SWOS_RENDER_WORLD_W      252u' in cfg and '#define SWOS_RENDER_WORLD_H      330u' in cfg
assert 'SPI_WAIT17 r16' in asm
repeat=asm[asm.index('bumble_spi_line:'):asm.index('bumble_spi_pixels:')]
assert repeat.count('SPI_WAIT17 r16')==5 and 'ldi   r16, 0xFF' in repeat and 'DISPLAY_HCENTER_CYCLES - 7' in repeat
assert 'SWOS_PITCH_TILE_COUNT 215u' in pitch_h and 'SWOS_PITCH_TILE_BYTES 18u' in pitch_h
assert '#define SWOS_PLAYER_FRAME_COUNT 92u' in sprites_h
assert '#define SWOS_GOALKEEPER_FRAME_COUNT 58u' in gk_h
assert 'goalkeeper_sprites' in make and 'team_assets' in make
for name in ('swosPlayerThrowReadyFrame','swosPlayerThrowReleaseFrame','swosPlayerTackledFrame','swosPlayerInjuredFrame','swosPlayerHeaderFrame'):
    assert name in sprites_c
assert 'SWOS_PHASE_DOWN' in swos_h and 'SWOS_PHASE_HEADER' in swos_h
assert 'SWOS_MATCH_EXTRA_TIME' in swos_h and 'SWOS_MATCH_EXTRA_HALFTIME' in swos_h and 'SWOS_MATCH_PENALTIES' in swos_h
assert 'playerPassing' in swos and 'playerShooting' in swos and 'playerFinishing' in swos and 'playerHeading' in swos and 'playerTackling' in swos and 'playerControl' in swos and 'playerSpeed' in swos
assert 'applyShotAccuracy' in swos
assert 'periodEndSeconds' in swos and 'periodShouldContinue' in swos and 'endCurrentPeriod' in swos
assert 'startPenaltyShootout' in swos and 'startNextShootoutPenalty' in swos and 'resolveShootoutPenalty' in swos and 'shootoutFinished' in swos
assert 'swosMatch.penaltyTeam^=1u;swosMatch.half^=1u' in swos
assert 'PENALTY_READY_TICKS' in swos
assert 'teamAttacksDown' in swos and 'topDefendingTeam' in swos
assert 'startReferee' in swos and 'handleCardCeremony' in swos and 'SWOS_REF_BOOKING' in render
assert 'maybeInjure' in swos and 'handleSubstitution' in swos and 'SWOS_PLAYER_INJURED' in render
assert 'setupFreeKickWall' in swos and 'FREEKICK_WALL_DISTANCE' in swos
assert 'spinTicks' in swos_h and 'applyBallAfterTouch' in swos and 'spinDx[8][2]' in swos
assert 'projectBallAtY' in swos and 'keeperTrySave' in swos
assert 'strikeAirBall' in swos and 'aiAirContact' in swos
assert 'swosPlayerHeaderFrame' in render and 'swosPlayerTackledFrame' in render and 'swosPlayerInjuredFrame' in render
assert 'YELLOW CARD' in hud and 'RED CARD' in hud and '2ND YELLOW - OFF' in hud
assert 'HALF TIME' in hud and 'FULL TIME' in hud and 'EXTRA TIME' in hud and 'ET HALF TIME' in hud and 'PENS ' in hud
assert 'FREE KICK' in hud and 'PENALTY' in hud and 'GOAL KICK' in hud and 'KICK OFF' in hud
assert 'KICK_COMMIT_TICKS 4u' in swos and 'startShotWindup' in swos and 'handleKickWindup' in swos and 'shotSkillForZone' in swos
assert 'aiBadPassThreshold[8]' in swos and 'applyPassAccuracy' in swos and 'cpuBestPassTarget' in swos
assert 'markRole[11]' in swos and 'back line narrows' in swos
assert 'goalFrameBounce' in swos and 'POST_MARGIN' in swos and 'CROSSBAR_Z' in swos
assert 'drawGoalBack' in render and 'drawGoalFront' in render and 'Sparse checker net' in render
assert 'err+err' in (root/'framebuffer.c').read_text()
assert 'swosTacticData' in tactics and 'SWOS_TACTIC_COUNT*SWOS_TACTIC_BYTES' in tactics and tactics.count('0x')==4200
assert 'tacticBallQuadrant' in swos and 'TeamDb_PrepareTacticCache' in swos and 'tacticTarget' in swos and 'tacticXCoord' in swos and 'tacticYCoord' in swos
assert 'teamTactic[2]' in swos_h and 'swosDemoTeamTactic' in team and 'SWOS_TEAMFILE_BYTES 684u' in team_h and 'SWOS_PLAYERFILE_BYTES 38u' in team_h
assert 'swosDemoPlayerSkills' in team and 'Same ability values as Pass 10H' in team
assert 'rosterIdentityPacked' in swos_h and 'chooseBenchReplacement' in swos and 'rosterLocalForSlot' in swos and 'setRosterLocalForSlot' in swos
assert 'possessionTicks' in swos_h and 'goalAttempts' in swos_h and 'cornersWon' in swos_h and 'showStats' in swos_h
assert 'BALL_GROUND_FRICTION_TICKS 10u' in swos and 'pitchBounceSpeedLoss[7]' in swos
assert 'SHT ' in hud and 'POS ' in hud and 'COR ' in hud and 'FOU ' in hud and 'putTactic' in hud
assert '#define HUD_STR(s) PSTR(s)' in hud and 'pgm_read_byte(p)' in hud
assert 'markRole[11] PROGMEM' in swos and 'RD8(&markRole[role])' in swos
# Pass 11A deliberately retains HUD double buffering for active-scanout safety.
assert 'u8 hudVram[HUD_PAGES][HUD_PAGE_BYTES]' in hud and '#define HUD_PAGES 2' in (root/'hud.h').read_text()
print('PASS: Pass 11A SRAM cleanup, 10H presentation fix, all 12 tactics, TeamFile-packed roster cache and match stats')
# Pass 12: all SD/Petit FatFs access is confined to the pre-match team loader.
teamdb=(root/'teamdb.c').read_text();teamdb_h=(root/'teamdb.h').read_text();gameinfo=(root/'gameinfo.properties').read_text();builder=(root/'tools/build_team_pack.py').read_text()
assert 'TeamDb_InitPreMatch' in teamdb and 'TeamDb_LoadSelected' in teamdb and 'TeamDb_PrepareLogicCache' in teamdb
assert 'pf_mount' in teamdb and 'pf_open("UZESWOS.UZE")' in teamdb and 'pf_lseek' in teamdb and 'pf_read' in teamdb
assert 'pf_' not in main and 'pf_' not in swos and 'pf_' not in render
assert 'displayReserveSpi();' in main and main.index('displayReserveSpi();') < main.index('TeamDb_InitPreMatch()')
assert 'TeamDb_EndPreMatch();' in main and main.index('TeamDb_EndPreMatch();') < main.index('displayReleaseSpi();')
assert 'TeamDb_PrepareLogicCache();' in main and main.index('TeamDb_PrepareLogicCache();') < main.rindex('SWOS_Tick30')
assert 'displayBuffer' in teamdb and 'TEAMDB_CACHE_BYTES' in teamdb
assert 'TEAMDB_RAW_HOME_ADDR' in teamdb and 'TEAMDB_RAW_AWAY_ADDR' in teamdb
assert 'SWOS_TEAMFILE_PLAYER_ORDER_OFS' in teamdb and 'TeamDb_InitialRosterLocal' in teamdb_h and 'TeamDb_RosterOrder' in teamdb_h
assert 'TeamDb_RosterOrder(team,benchPos)' in swos
assert 'TeamDb_Tactic(0u)' in swos and 'TeamDb_PlayerSkillByte' in swos and 'TeamDb_GoalieSkill' in swos
assert 'obj/pff.o' in make and 'obj/diskio.o' in make and '-DPF_USE_LSEEK=1' in make
assert 'dependency=UZESWOS.DAT' in gameinfo and 'spiram=2' in gameinfo
assert "b'USW1'" in builder and 'TEAM=684' in builder and 'ENTRY=18' in builder and 'tactic_bank' in builder
assert 'UZESWOS_DEPENDENCY_OFFSET 61952UL' in cfg
print('PASS: Pass 12 SD-only-pre-match team pack, SPI directory/raw-team cache, framebuffer hot-skill scratch and 10H presentation')

# Pass 13: staged stoppage readability/parity.
assert 'SWOS_REF_WAITING_PLAYER' in swos_h and 'SWOS_REF_ABOUT_TO_BOOK' in swos_h
assert 'INJURY_ASSESS_TICKS 45u' in swos and 'SUB_INCOMING_FLAG 0x80u' in swos
assert 'SWOS_REF_WAITING_PLAYER' in swos_h and 'SWOS_REF_ABOUT_TO_BOOK' in swos_h
assert 'REFEREE WAITING PLAYER' in hud and 'SUBSTITUTE OFF' in hud and 'SUBSTITUTE ON' in hud
assert 'swosMatch.refereeState!=SWOS_REF_BOOKING' in render
print('PASS: Pass 13 staged referee/card/injury/substitution sequence')

# Pass 14: readable ordinary-play transitions without extra match-state SRAM.
assert 'SWOS_GOAL_SEQUENCE_FLAG' in swos_h and 'SWOS_GOAL_SEQUENCE_TICKS 60u' in swos_h
assert 'handleGoalSequence' in swos and 'Pass 13 reset all 22 players to kickoff' in swos
assert 'SWOS_KEEPER_MIN_HOLD_TICKS 8u' in swos_h and 'KEEPER_HOLD_TICKS 36u' in swos
assert 'does not magnetically award possession' in (root/'host/test_swos.c').read_text()
assert 'swosMatch.ball.target==i' in swos and 'named pass receiver' in swos
assert 'BLUE GOAL' in hud and 'RED GOAL' in hud and 'KEEPER BALL' in hud
assert 'SWOS_GOAL_SEQUENCE_FLAG' in render and 'SWOS_GOAL_NET_WOBBLE_TICKS' in render
print('PASS: Pass 14 delayed goal celebration/kickoff, tackle loose-ball reaction, keeper settle/hold and pass-receiver reaction')

# Pass 15: adaptive catch-up without returning to forced two-pixel scrolling.
assert 'CAMERA_CATCHUP_X2 10' in swos and 'CAMERA_CATCHUP_X3 24' in swos
assert 'CAMERA_CATCHUP_Y2 8' in swos and 'CAMERA_CATCHUP_Y3 18' in swos
assert 'cameraCatchupAxis' in swos and 'Preserve the smooth 1-pixel tracking' in swos
print('PASS: Pass 15 adaptive 1/2/3-pixel camera catch-up')

# Pass 16: contact/control overhaul, still zero extra match-state bytes.
assert 'TACKLE_WEAK_TICKS 3u' in swos and 'TACKLE_STRONG_TICKS 5u' in swos
assert 'static void beginTackle(SwosPlayer *p,u8 dir,u8 strong)' in swos
assert 'Strong tackles travel farther' in swos and 'short/weak tackle' in swos
assert 'Heavy first touch' in swos and 'Do not make loose-ball ownership purely magnetic' in swos
assert 'shoulderContact' in swos and 'Original SWOS has separate weak/strong tackle-ball paths' in swos
print('PASS: Pass 16 strong/weak tackle physics, first-touch control and non-magnetic contact contests')

# Pass 17: staged heading/volley model, still no new match-state bytes.
assert 'SWOS_AIR_STATIC' in swos_h and 'SWOS_AIR_JUMP' in swos_h and 'SWOS_AIR_FLYING' in swos_h and 'SWOS_AIR_VOLLEY' in swos_h
assert 'beginAirAction' in swos and 'resolveAirActionContact' in swos and 'applyHeaderAccuracy' in swos
assert 'swosMatch.ball.z>=6?2u:1u' in swos and 'static headers can still be aimed' in swos
assert 'SWOS_AIR_VOLLEY' in render and 'SWOS_AIR_FLYING' in render
print('PASS: Pass 17 staged static/jump/flying headers, volleys and projected aerial approach')

# Pass 18: kick geometry / pass leading, still no match-state growth.
assert 'passSpeedFor' in swos and 'leadPassPoint' in swos and 'applyPassAccuracy' in swos
assert 'preserve the requested angle' in swos and 'shotVector' in swos
assert 'true chip' in (root/'host/test_swos.c').read_text() and 'scalar-like major component' in swos
assert 'leadPassPoint(owner,best,speed' in swos
print('PASS: Pass 18 lead passing, proportional kick geometry, chip trajectory and direction-preserving friction')

# Pass 19: distinct dead-ball specialists/shapes and restart controls.
assert 'bestRestartTaker' in swos and 'setupRestartShape' in swos
assert 'setupCornerShape' in swos and 'setupThrowShape' in swos and 'setupGoalKickShape' in swos and 'setupPenaltyShape' in swos
assert 'Quick/pass throw' in swos and 'shortCorner' in swos
assert 'player 1 controls the goalkeeper' in swos and 'CPU penalties must not all go through the middle' in swos
assert 'gd>125||playerShooting' in swos
print('PASS: Pass 19 set-piece specialists/shapes, short/long controls, CPU restart choice and penalty keeper control')

# Pass 20: goalkeeper positioning/save decision fidelity, no new match-state fields.
assert 'keeperShouldRush' in swos and 'projectBallAtY' in swos and 'startKeeperDive' in swos
assert 'if ordinary movement can get there before the ball' in swos and 'KEEPER_ACT_SMOTHER' in swos
assert 'ballInKeeperArea' in swos and 'keeper may only claim/handle inside his own penalty area' in swos
assert 'CPU distribution is contextual' in (root/'host/test_swos.c').read_text()
assert 'action==5u' in render and 'return 56u' in render and 'return 57u' in render
print('PASS: Pass 20 angle positioning, one-on-one rush, timed dive decision, smother/catch/parry and contextual keeper distribution')

# Pass 21: original-style card gate and injury severity/recovery, still no new match-state bytes.
assert 'injuryWeightsFresh[7]' in swos and '42,7,5,4,3,2,1' in swos
assert 'injuryWeightsRepeat[7]' in swos and '14,15,12,9,7,5,2' in swos
assert 'injuryDownTicks30[7]' in swos and '66,72,78,84,90,96,108' in swos
assert 'prob=already?96u:48u' in swos and 'updateInjuryTimers' in swos
assert 'SWOS_CARD_BASE_CHANCE 6u' in swos and 'redRoll<4u' in swos
assert 'maybeInjure(owner,i)' in swos and 'Injury no longer means an automatic substitution' in swos
assert 'INJURY - DOWN' in hud and 'p->phase&1u' in render
print('PASS: Pass 21 card gating, direct-red split, legal-tackle injuries and severity-dependent recovery')


# Pass 22: dead-ball management is packed into existing state; no new menu fields.
assert 'MANAGE_ACTIVE_FLAG 0x80u' in swos and 'MANAGE_SUB_FLAG    0x10u' in swos
assert 'handleManagement' in swos and 'managementCanOpen' in swos and 'managementNextBench' in swos
assert 'MANAGE_MANUAL_SUB' in swos and 'INJURY_ASSESS_TICKS;}' in swos
assert 'beginRestart(swosMatch.restartType,swosMatch.restartTeam,swosMatch.restartX,swosMatch.restartY)' in swos
assert 'U/D L/R A OK' in hud and 'SUBS USED 3/3' in hud and 'putTactic' in hud
assert 'TeamDb_RosterOrder' not in hud  # framebuffer scratch is already overwritten during SWOS_Draw
assert 'showStats' in swos_h and 'managementMode' not in swos_h and 'managementCursor' not in swos_h
print('PASS: Pass 22 packed dead-ball tactic/substitution management with staged voluntary substitutions')

# Pass 23: all seven SWOS pitch factors plus event-rate CPU tactical decisions.
assert 'pitchGroundFrictionTicks[7]' in swos and '{11,9,8,10,10,11,11}' in swos
assert 'pitchBounceSpeedLoss[7]' in swos and '{24,80,80,72,64,40,32}' in swos
assert 'pitchBounceVerticalLoss[7]' in swos and '{88,112,104,104,96,88,80}' in swos
assert 'SWOS_GetPitchType' in swos and 'SWOS_SetPitchType' in swos and 'SWOS_PITCH_STATE_MASK' in swos
assert 'cpuBestPassTarget' in swos and 'cpuCarryTarget' in swos and 'second defender screens' in swos
assert 'Full receiver/lane scoring is deliberately event-rate' in swos
assert 'putPitch' in hud and 'SWOS_PITCH_FROZEN' in swos_h and 'SWOS_PITCH_HARD' in swos_h
print('PASS: Pass 23 seven-pitch SWOS ball physics and event-rate tactical CPU AI')

# Pass 23F flash rescue: tactic bank is dependency/SPI-resident and AVR uses LTO/relax.
assert 'TEAMDB_TACTIC_STORE_BYTES' in teamdb and 'TEAMDB_TACTIC_CACHE_BYTES 20u' in teamdb
assert 'copySdToSpi(TEAMDB_TACTIC_BANK,TEAMDB_TACTIC_ADDR,TEAMDB_TACTIC_STORE_BYTES)' in teamdb
assert 'TeamDb_PrepareTacticCache(tid0,tq0,tid1,tq1)' in swos
assert '-flto' in make and '--relax' in make and '-DNO_FADER=1' in make
print('PASS: Pass 23F flash rescue: 4200-byte tactic bank offloaded to dependency/SPI + LTO/relax')


# Pass 23H hardware repair: keep SPI pitch offload, restore known-good mixer, compact HUD font.
assert 'TEAMDB_PITCH_ADDR 0x2000u' in teamdb and 'TEAMDB_PITCH_BYTES' in teamdb
assert 'copySdToSpi(TEAMDB_PITCH_BANK,TEAMDB_PITCH_ADDR,TEAMDB_PITCH_BYTES)' in teamdb
assert 'TeamDb_DrawPitchWindow' in teamdb and 'TeamDb_DrawPitchRows' in render
# Target no longer links either the old pitch metatile bank or the source tactic bank.
game_names=next(line for line in make.splitlines() if line.startswith('GAME_NAMES ='))
assert 'pitch_assets' not in game_names and 'tactics_assets' not in game_names
assert '-DMUSIC_ENGINE=STREAM' in make and '-DSTREAM_MUSIC_RAM=1' in make
assert '-DENABLE_MIXER=0' not in make
assert 'obj/uzeboxSoundEngine.o' in make.split('GAME_NAMES =')[0].split('KERNEL_OBJECTS =',1)[1].split('GAME_NAMES =',1)[0]
hud_h=(root/'hud_tiles.h').read_text(); hud_c=(root/'hud.c').read_text()
assert ('#define HUD_TILE_COUNT 48u' in hud_h or '#define HUD_TILE_COUNT 41u' in hud_h)
assert 'pitch_background' in builder and "struct.pack('<HBB',len(records),ENTRY,7)" in builder
assert '41580-byte pitch background' in (root/'tools/verify_team_pack.py').read_text()
print('PASS: Pass 23H hardware repair: SPI pitch retained and safe mixer restored')

# Pass 23I 60K trim: retain only HUD glyphs actually required by built-in UI.
assert '#define HUD_TILE_COUNT 41u' in hud_h
assert "case '>':return 40u; default:return 0u;" in hud_c
print('PASS: Pass 23I HUD trim: 41 glyphs / 448 flash bytes removed from Pass 23H')


# Pass 24A: player/keeper frame payload + frame metadata live in dependency/SPI.
assert 'TEAMDB_PLAYER_SPRITE_ADDR 0xC300u' in teamdb and 'TEAMDB_KEEPER_SPRITE_ADDR 0xCE00u' in teamdb
assert 'TEAMDB_PLAYER_SPRITE_BYTES 2668u' in teamdb and 'TEAMDB_KEEPER_SPRITE_BYTES 1682u' in teamdb
assert 'TeamDb_ReadPlayerSpriteFrame' in teamdb and 'TeamDb_ReadGoalkeeperSpriteFrame' in teamdb
assert 'HUD_Scratch()' in render and 'drawPackedSprite' in render
assert '#ifdef UZESWOS_HOST\nconst u8 swosPlayerSpriteData[]' in sprites_c
assert '#ifdef UZESWOS_HOST\nconst u8 swosGoalkeeperSpriteData[]' in (root/'goalkeeper_sprites.c').read_text()
assert "sprite_bank('swosPlayer',92)" in builder and "sprite_bank('swosGoalkeeper',58)" in builder
assert '4350-byte fixed-record sprite bank' in (root/'tools/verify_team_pack.py').read_text()
print('PASS: Pass 24A 3312-byte player/keeper frame payload+offset metadata offloaded to dependency/SPI with inactive-HUD scratch')

# Pass 24B: hardware SPI arbitration fix + two-field render scheduling.
assert 'TeamDb_DrawPitchRows' in teamdb_h and 'TeamDb_DrawPitchRows' in teamdb
assert 'if(!pitchReady||frame>=SWOS_PLAYER_FRAME_COUNT' in teamdb
assert 'if(!pitchReady||frame>=SWOS_GOALKEEPER_FRAME_COUNT' in teamdb
assert 'displayFrameStartSpiBegin();' in main and main.count('displayFrameStartSpiEnd();')>=2
assert 'SWOS_DrawBackgroundRows(0u,16u)' in main and 'SWOS_DrawBackgroundRows(16u,48u)' in main
assert 'SWOS_DrawForeground();' in main and main.index('SWOS_DrawForeground();') < main.index('updateDisplay();', main.index('SWOS_DrawForeground();'))
assert 'Never spill the 49th source byte into another framebuffer row' in teamdb
print('PASS: Pass 24B boot/runtime SPI collision fix and split 30-Hz background/sprite render across two 60-Hz blanking windows')

# Pass 24E hardware ownership: reservation must end before publishing a completed frame.
main = (root / 'main.c').read_text()
phase_tail = main.index('SWOS_DrawBackgroundRows(16u,48u);')
assert main.index('displayFrameStartSpiEnd();', phase_tail) < main.index('updateDisplay();', phase_tail)
core = (root / 'videoModeBumble/videoModeBumblecore.s').read_text()
assert 'rjmp  bumble_sram_line       /* new frame: display SRAM + refresh SPI backing */' in core
assert 'displayActiveEpoch' not in core
