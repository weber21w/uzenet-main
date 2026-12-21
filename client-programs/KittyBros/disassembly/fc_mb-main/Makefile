#
# UNIX Makefile for (Kaettekita) Mario Bros. (Classic Serie) for the Famicom (Disk System)
#
# Preprocessor Definitions:
#	FC	- Famicom-specific
#	VS	- Vs. System-specific
#	VS_2C04_0004 - Vs. System 2C04-0004 PPU-specific
#	FDS	- Famicom Disk System-specific
#	CONS	- Home Console-specific
#	KT	- Kaettekita Mario Bros.
#	CLS	- Classic Serie Version
#	AC	- Animal Crossing Version
#	ER	- eReader Version
#	V2	- The "V2" Engine (Kaettekita, Classic Serie)
#	PAL	- PAL-specific
#	PAL_APU	- PAL-specific APU reference table used
#	PAL_V2	- PAL-specific to "V2" Engine
#	OG_PAD	- Padding in the original is retained
#	OG_FALL	- Original fall-throughs (module adjacency for control flow) assumed
AS_TGT		=	ca65
APPFLAGS_TGT	=	-U -I ./include
ASFLAGS_FC	=	-DFC -DCONS
ASFLAGS_FDS	=	-DFDS -DCONS
ASFLAGS_BASE	=	$(ASFLAGS_FC)
ASFLAGS_KT	=	$(ASFLAGS_FDS) -DKT -DV2
ASFLAGS_PAL	=	-DPAL
ASFLAGS_PAL_V2	=	-DPAL_APU -DPAL_V2
ASFLAGS_AC	=	$(ASFLAGS_FC) -DAC
ASFLAGS_ER	=	$(ASFLAGS_FC) -DER
ASFLAGS_CLS	=	$(ASFLAGS_FC) -DCLS -DV2
ASFLAGS_HACKS	=	-DOG_PAD -DOG_FALL
ASFLAGS_TGT	?=	$(ASFLAGS_HACKS) $(ASFLAGS_BASE)
LD_TGT		=	ld65
LDFLAGS_BASE	=	-C link.1bank.ld
LDFLAGS_PAL	=	-C link.1bank.ld
LDFLAGS_AC	=	-C link.2bank.ld
LDFLAGS_ER	=	-C link.1bank.ld
LDFLAGS_CLS	=	-C link.2bank.ld
LDFLAGS_KT	=	-C link.fds.ld
CHECK		=	tools/check.sh
BINTOFDF	=	tools/bintofdf.sh
FDTC		=	tools/fdtc.sh

BIN		=	mb.nes
BIN_PAL		=	mb.pal.nes
BIN_AC		=	mb.ac.nes
BIN_ER		=	mb.er.nes
BIN_CLS		=	mb.cls.nes
BIN_KT		=	ktmb.fds

CKSUM		?=	1885312649
CKSUM_PAL	?=	415188591
CKSUM_AC	?=	3001495509
CKSUM_ER	?=	2292992396
CKSUM_CLS	?=	1083915193

CKSUM_PR_SIDEA	?=	1770964468
CKSUM_OSHIRASE_A ?=	449506122
CKSUM_OIWAI_1	?=	3333398034
CKSUM_OWARI_2	?=	2219606830
CKSUM_MARIO	=	2527915924
CKSUM_SLOT	=	1387756674
CKSUM_SOUND_BA	=	1811375982
CKSUM_SOUND_BB	=	3249737317

OBJS_BONUS_EN	=	src/obj/coin_collect.o \
			src/game/bonus.o \
			src/obj/fireball.o \
			src/obj/slipice.o

OBJS_APU	=	src/apu/proc.o \
			src/apu/store.o \
			src/apu/dey.o \
			src/apu/load.o \
			src/apu/sfx_pulse_1.o \
			src/apu/sfx_pulse_2.o \
			src/apu/sfx_triangle.o \
			src/apu/triangle.o \
			src/apu/noise.o \
			data/apu/offsets.o \
			data/apu/music/start_game.o \
			data/apu/music/start_phase.o \
			data/apu/music/perfect.o \
			data/apu/music/pause.o \
			data/apu/music/respawn_player.o \
			data/apu/music/coin_count.o \
			data/apu/music/game_over.o \
			data/apu/music/title.o

BIN_PRG00	=	prg00.bin
OBJS_PRG00	=	src/game/ac_head.o \
			src/start.o \
			src/int.o \
			src/obj/collision.o \
			src/main.o \
			src/course/proc.o \
			src/obj/player_proc.o \
			src/obj/actor/proc.o \
			src/obj/motion.o \
			src/game/nt_init.o \
			src/lib/oam_init.o \
			src/game/gfx_refresh.o \
			src/lib/ppu_px_to_nt.o \
			src/obj/tile_get_type.o \
			src/obj/scenery.o \
			src/lib/ppu_vram_read.o \
			src/obj/actor/misc.o \
			src/lib/joypad.o \
			src/lib/nmi_displist_write.o \
			src/lib/nt_init.o \
			src/lib/timers.o \
			src/lib/tbljmp.o \
			src/lib/ppu_add_offset_nt.o \
			src/lib/ppu_displist_write.o \
			src/lib/oam_buffer_copy.o \
			src/lib/dlist_buffer.o \
			src/obj/ani.o \
			src/obj/actor/init.o \
			src/obj/bump.o \
			src/score/render.o \
			src/score/base.o \
			src/obj/pow_block.o \
			src/lib/rand.o \
			src/course/setup.o \
			src/course/gameplay_init.o \
			src/course/title_demo.o \
			src/obj/platform_render.o \
			src/obj/actor/init_check.o \
			src/obj/misc_render.o \
			src/obj/actor/data_load.o \
			src/obj/player.o \
			src/game/mem_fill.o \
			data/course_offsets.o \
			src/game/state_restore.o \
			src/lib/blk.o \
			src/course/load.o \
			src/game/misc.o \
			src/game/title_enter.o \
			$(OBJS_BONUS_EN) \
			data/actor/score_tiles.o \
			data/actor/fireball_ani_b.o \
			data/actor/defs/fireball_b.o \
			data/actor/fireball_ani_a.o \
			data/actor/defs/fireball_a.o \
			data/actor/fireball_misc.o \
			data/dlists/course_platforms.o \
			data/dlists/palette_title.o \
			data/dlists/palette_game.o \
			data/dlists/platform_attr.o \
			data/actor/render_types.o \
			data/actor/defs/player.o \
			data/actor/motion_props.o \
			data/actor/spawn_groups.o \
			data/actor/defs/enemies.o \
			data/actor/animations.o \
			data/dlists/pipes.o \
			data/rlists/pow.o \
			data/platform_edges.o \
			data/actor/ani_scripts.o \
			data/actor/turns.o \
			data/actor/palettes.o \
			data/actor/motion_props_pipe.o \
			data/dlists/hud.o \
			data/oam/lives.o \
			data/dlists/score.o \
			data/oam/respawn_plat.o \
			data/actor/motion_player_death.o \
			data/actor/defs/coin_b.o \
			data/actor/ani_scripts_b.o \
			data/dlists/misc.o \
			data/actor/motion_strikes.o \
			$(OBJS_APU)

OBJS_V2_MAIN	=	src/start.o \
			src/int.o \
			src/main.o \
			src/course/setup.o \
			src/course/load.o \
			src/course/render.o \
			src/course/gameplay_init.o \
			src/course/proc.o \
			src/game/bonus_stats.o \
			src/game/cooldown.o

OBJS_V2_STATE	=	src/game/state_restore.o \
			src/game/state_reload.o

OBJS_V2_BODY	=	src/game/nt_init.o \
			src/lib/nt_init.o \
			src/game/mem_fill.o \
			src/game/gfx_refresh.o \
			src/obj/scenery.o \
			src/lib/ppu_vram_read.o \
			src/obj/actor/misc.o \
			src/lib/joypad.o \
			src/lib/nmi_displist_write.o \
			src/lib/timers.o \
			src/lib/tbljmp.o \
			src/lib/ppu_add_offset_nt.o \
			src/lib/ppu_displist_write.o \
			src/lib/oam_buffer_copy.o \
			src/lib/lsr.o \
			src/lib/dlist_buffer.o \
			src/obj/ani.o \
			src/lib/rand.o \
			src/apu/silence.o \
			src/lib/nmi_wait.o \
			src/lib/blk.o \
			src/lib/ppu_displist_copy.o \
			src/lib/neg.o \
			src/obj/tile_get_type.o \
			src/obj/bump.o \
			src/obj/actor/bump.o \
			src/obj/pow_block.o \
			src/obj/player_proc.o \
			src/obj/motion.o \
			src/obj/collision.o \
			src/obj/object_swap.o \
			src/obj/actor/init_check.o \
			src/obj/actor/init.o \
			src/obj/actor/data_load.o \
			src/obj/actor/proc.o \
			src/obj/actor/render_b.o \
			src/score/render.o \
			src/score/base.o \
			src/obj/player.o \
			src/game/misc.o \
			src/obj/platform_render.o \
			src/obj/misc_render.o

OBJS_V2_DATA	=	data/actor/defs/player.o \
			data/actor/defs/enemies.o \
			data/actor/defs/coin_b.o \
			data/actor/defs/fireball_a.o \
			data/actor/defs/fireball_b.o \
			data/actor/score_tiles.o \
			data/actor/fireball_ani_a.o \
			data/actor/fireball_misc.o \
			data/dlists/course_platforms.o \
			data/dlists/palettes_v2.o \
			data/dlists/platform_attr_v2.o \
			data/dlists/platform_attr.o \
			data/actor/motion_props.o \
			data/course_offsets.o \
			data/actor/spawn_groups.o \
			data/dlists/pipes.o \
			data/rlists/pow.o \
			data/platform_edges.o \
			data/actor/ani_scripts.o \
			data/actor/turns.o \
			data/actor/palettes.o \
			data/actor/motion_props_pipe.o \
			data/dlists/hud.o \
			data/oam/lives.o \
			data/dlists/score.o \
			data/oam/respawn_plat.o \
			data/actor/motion_player_death.o \
			data/actor/ani_scripts_b.o \
			data/dlists/misc.o \
			data/actor/motion_strikes.o

OBJS_V2_BODY_ACTORS =	src/obj/v2.o

OBJS_V2_ACTOR_DATA =	data/actor/animations_v2.o \
			data/actor/render_types_v2.o \
			data/actor/ani_frames_v2.o

OBJS_KT_DATA_EXT =	data/dlists/palette_v2_tbl.o \
			data/platform_bump_levels.o \
			data/v2_oam_ptrs.o \
			data/actor/player_icicle_death.o \
			data/rlists/game_over.o \
			data/bonus_data.o \
			data/actor/defs/coin.o \
			data/bonus_props.o \
			data/actor/defs/slipice.o \
			data/dlists/slipice_platform.o \
			data/oam/slipice.o \
			data/actor/icicle_base.o \
			data/actor/slipice_motion.o \
			data/actor/icicle_motion.o

OBJS_PRG00_KT	=	src/game/kt_bootstrap.o \
			data/kt_misc.o \
			$(OBJS_KT_DATA_EXT) \
			$(OBJS_V2_DATA) \
			$(OBJS_V2_ACTOR_DATA) \
			$(OBJS_V2_MAIN) \
			src/score/bonus_score_kt.o \
			$(OBJS_V2_STATE) \
			src/game/title_check_kt.o \
			$(OBJS_V2_BODY) \
			$(OBJS_BONUS_EN) \
			$(OBJS_V2_BODY_ACTORS) \
			$(OBJS_APU)

BIN_CHR01	=	chr01.bin
OBJS_CHR01	=	data/chr_bg.o

BIN_CHR00	=	chr00.bin
OBJS_CHR00	=	data/chr_obj.o

BIN_SECURITY	=	kyodaku_.bin
OBJS_SECURITY	=	data/security.o

BIN_PR_SIDEA	=	pr_sidea.bin

BIN_OSHIRASE_A	=	oshirase_a.bin

BIN_OIWAI_1	=	oiwai_1.bin

BIN_OWARI_2	=	owari_2.bin

BIN_MARIO	=	mario.bin

BIN_SLOT	=	srot.bin

BIN_SOUND_BA	=	sound_ba.bin

BIN_SOUND_BB	=	sound_bb.bin

OBJS_KT		=	$(OBJS_SECURITY) \
			src/info/stub.o \
			src/info/info.o \
			data/info_shellcreeper.o \
			data/info_script.o \
			data/dlists/info_screen.o \
			src/info/name_init.o \
			data/oam/name_reg.o \
			src/info/name_proc.o \
			data/dlists/name_register.o \
			data/chr_ext/pr_sidea_a.o \
			data/chr_ext/pr_sidea_b.o \
			data/chr_ext/pr_sidea_c.o \
			src/game/title_kt.o \
			data/dlists/title_kt.o \
			data/dlists/title_menu_kt.o \
			data/dlists/kt_flip_b.o \
			src/loading/init.o \
			data/dlists/load_screens.o \
			data/oam/load_a_init.o \
			src/loading/proc.o \
			src/loading/proc_a.o \
			src/loading/proc_b.o \
			src/loading/proc_c.o \
			src/loading/misc.o \
			data/loading/obj_buf.o \
			data/dlists/load_base.o \
			data/dlists/blossom.o \
			data/dlists/load_screen_c.o \
			data/loading/scripts.o \
			data/dlists/name_base.o \
			src/loading/flip.o \
			data/dlists/flip.o \
			data/flip_script.o \
			data/flip_sprites.o \
			src/lib/ppu_inc_col.o \
			src/lib/mirror_select.o \
			src/lib/oam_init_fds.o \
			src/game/nmi_displist_pal_fds.o \
			src/lib/disp.o \
			src/lib/lsr_asl.o \
			src/lib/oam_inc_dec.o \
			src/lib/rand_fds.o \
			src/lib/chr_ram_write.o \
			src/lib/superscript.o \
			src/lib/text_script.o \
			data/dlists/nmi_buffer_kt_b.o \
			src/game/nmi_displist_fds_b.o \
			data/dlists/slot_window.o \
			src/game/nmi_displist_fds_a.o \
			src/lib/oam_list_write.o \
			src/lib/chr_swap.o \
			src/lib/joypad_wrap.o \
			src/game/kt_misc.o \
			data/kt_low.o \
			src/game/kt_proc_req.o \
			data/kt_mid.o \
			src/start_fds.o \
			src/int_fds.o \
			src/lib/disk_error.o \
			data/dlists/nmi_pal_buffer_kt.o \
			src/game/disk_read.o \
			data/kt_high.o \
			src/apu/kt_proc.o \
			src/apu/kt_pause.o \
			src/apu/kt_load.o \
			src/apu/kt_store.o \
			data/apu/kt_lengths.o \
			data/apu/kt_notes.o \
			data/apu/kt_misc.o \
			src/apu/kt_bend.o \
			data/apu/kt_sfx_wave.o \
			src/apu/kt_sfx_wave.o \
			src/apu/kt_sfx_pulse_1.o \
			src/apu/kt_sfx_noise.o \
			data/apu/kt_props.o \
			src/apu/kt_music.o \
			data/apu/music/kt.o \
			data/chr_ext/oshi_b.o \
			data/chr_ext/oshi_c.o \
			data/chr_ext/title_bg.o \
			data/chr_ext/title_obj.o \
			data/chr_ext/err.o \
			src/apu/kt_music_b.o \
			data/apu/music/kt_b.o \
			$(OBJS_PRG00_KT) \
			src/ending/oiwai.o \
			data/dlists/oiwai.o \
			data/oiwai_player.o \
			data/chr_ext/oiwai.o \
			src/slot/proc.o \
			src/slot/actors.o \
			data/dlists/slot_bg.o \
			data/slot_gfx.o \
			src/slot/save.o \
			data/dlists/save_text.o \
			src/slot/over.o \
			data/chr_ext/owari.o \
			src/ending/stub.o \
			src/ending/owari.o \
			data/dlists/owari.o \
			data/oam/owari.o \
			data/owari_obj.o \
			data/chr_ext/owari_ext.o \
			data/chr_ext/cge_slot.o \
			data/chr_ext/cge_obj.o \
			data/chr_obj.o \
			data/chr_bg.o \
			data/dlists/scor.o

OBJS_CLS_CUTSCENE =	data/actor/defs/cutscene_player.o \
			data/actor/defs/cutscene_enemies.o \
			data/actor/defs/cutscene_slipices.o \
			src/cutscene/init.o \
			data/cutscene/base_dlists.o \
			src/cutscene/disp_init.o \
			src/cutscene/proc_render.o \
			data/cutscene/motion_scripts.o \
			src/cutscene/proc_full.o \
			src/cutscene/misc.o \
			data/cutscene/harm_scripts.o \
			src/cutscene/script_render.o \
			data/oam/cutscene.o \
			src/cutscene/actor.o \
			data/dlists/cutscene.o

OBJS_CLS_APU	=	data/apu/music/cutscene_ctd.o \
			data/apu/music/empty.o

OBJS_CLS	=	$(OBJS_BONUS_EN) \
			$(OBJS_V2_BODY_ACTORS) \
			$(OBJS_CLS_CUTSCENE) \
			data/score_cls_ref.o \
			$(OBJS_V2_DATA) \
			$(OBJS_V2_ACTOR_DATA) \
			data/cls/unk_a.o \
			$(OBJS_V2_MAIN) \
			$(OBJS_V2_STATE) \
			src/game/title_enter.o \
			src/game/title_render.o \
			$(OBJS_V2_BODY) \
			data/cls/unk_b.o \
			$(OBJS_APU) \
			$(OBJS_CLS_APU) \
			$(OBJS_CHR00) \
			$(OBJS_CHR01)

FDFS_KT_A	=	kyodaku_.fdf \
			oshirase_a.fdf \
			pr_sidea.fdf \
			oshirase_b.fdf \
			oshirase_c.fdf \
			titlchr.fdf \
			err_chr.fdf

FDFS_KT_B	=	sound_ba.fdf \
			sound_bb.fdf \
			mario.fdf \
			oiwai_1.fdf \
			srot.fdf \
			owari_2.fdf \
			cge_srot.fdf \
			cge_obj.fdf \
			cge_mari.fdf \
			scor.fdf

DEF_KT_A	=	data/fs/superblock/sidea.def

DEF_KT_B	=	data/fs/superblock/sideb.def

FDT_KT_A	=	sidea.fdt

FDT_KT_B	=	sideb.fdt

HEADER		=	data/header.fc.bin

HEADER_PAL	=	data/header.pal.bin

HEADER_AC	=	data/header.ac.bin

HEADER_CLS	=	data/header.cls.bin

HEADER_KT	=	data/header.kt.bin

BANKS		=	$(BIN_PRG00) \
			$(BIN_CHR00) \
			$(BIN_CHR01)

OBJS		=	$(OBJS_PRG00) \
			$(OBJS_CHR00) \
			$(OBJS_CHR01)

HEADERS		=	$(HEADER) \
			$(HEADER_PAL) \
			$(HEADER_AC) \
			$(HEADER_KT) \
			$(HEADER_CLS)

BINS		=	$(BIN) \
			$(BIN_PAL) \
			$(BIN_AC) \
			$(BIN_ER) \
			$(BIN_CLS) \
			$(BIN_KT)

FDFS		=	$(FDFS_KT_A) \
			$(FDFS_KT_B)

FDTS		=	$(FDT_KT_A) \
			$(FDT_KT_B)

.SUFFIXES : .bin .fdf .fdt .fds .sh .s

all: base

base: $(BIN)

pal: $(BIN_PAL)

ac: $(BIN_AC)

er: $(BIN_ER)

cls: $(BIN_CLS)

kt: $(BIN_KT)

check: check_base

check_base: $(BIN)
	$(CHECK) $(BIN) $(CKSUM)

check_pal: $(BIN_PAL)
	$(CHECK) $(BIN_PAL) $(CKSUM_PAL)

check_ac: $(BIN_AC)
	$(CHECK) $(BIN_AC) $(CKSUM_AC)

check_er: $(BIN_ER)
	$(CHECK) $(BIN_ER) $(CKSUM_ER)

check_cls: $(BIN_CLS)
	$(CHECK) $(BIN_CLS) $(CKSUM_CLS)

check_kt: $(BIN_KT)
	$(CHECK) $(BIN_PR_SIDEA) $(CKSUM_PR_SIDEA)
	$(CHECK) $(BIN_OSHIRASE_A) $(CKSUM_OSHIRASE_A)
	$(CHECK) $(BIN_OIWAI_1) $(CKSUM_OIWAI_1)
	$(CHECK) $(BIN_OWARI_2) $(CKSUM_OWARI_2)
	$(CHECK) $(BIN_MARIO) $(CKSUM_MARIO)
	$(CHECK) $(BIN_SLOT) $(CKSUM_SLOT)
	$(CHECK) $(BIN_SOUND_BA) $(CKSUM_SOUND_BA)
	$(CHECK) $(BIN_SOUND_BB) $(CKSUM_SOUND_BB)

$(BIN): $(HEADER) $(OBJS)
	$(LD_TGT) $(OBJS) $(LDFLAGS_BASE)
	cat $(HEADER) $(BANKS) >$@

$(BIN_PAL): $(HEADER_PAL) $(OBJS)
	$(LD_TGT) $(OBJS) $(LDFLAGS_PAL)
	cat $(HEADER_PAL) $(BANKS) >$@

$(BIN_AC): $(HEADER_AC) $(OBJS)
	$(LD_TGT) $(OBJS) $(LDFLAGS_AC)
	cat $(HEADER_AC) $(BANKS) >$@

$(BIN_ER): $(HEADER) $(OBJS)
	$(LD_TGT) $(OBJS) $(LDFLAGS_ER)
	cat $(HEADER) $(BANKS) >$@

$(BIN_CLS): $(HEADER_CLS) $(OBJS_CLS)
	$(LD_TGT) $(OBJS_CLS) $(LDFLAGS_CLS)
	cat $(HEADER_CLS) $(BANKS) >$@

$(BIN_KT): $(HEADER_KT) $(FDT_KT_A) $(FDT_KT_B)
	cat $(HEADER_KT) $(FDT_KT_A) $(FDT_KT_B) >$@

$(FDT_KT_A): $(BIN_SECURITY) $(FDFS_KT_A)
	$(FDTC) $(FDFS_KT_A) <$(DEF_KT_A) | cat - /dev/zero | dd of=$@ bs=1 count=65500 2>/dev/null

$(FDT_KT_B): $(BIN_SECURITY) $(FDFS_KT_B)
	$(FDTC) $(FDFS_KT_B) <$(DEF_KT_B) | cat - /dev/zero | dd of=$@ bs=1 count=65500 2>/dev/null

$(BIN_SECURITY): $(OBJS_KT)
	$(LD_TGT) $^ $(LDFLAGS_KT)

.s.o:
	$(AS_TGT) $(APPFLAGS_TGT) $(ASFLAGS_TGT) -o $@ $<

.bin.fdf:
	$(BINTOFDF) $< <data/fs/files/$<.def >$@

.sh.bin:
	$< >$@

clean:
	rm -rf *.bin $(BINS) $(BANKS) $(OBJS) $(OBJS_KT) $(OBJS_CLS) $(HEADERS) $(FDFS) $(FDTS)
