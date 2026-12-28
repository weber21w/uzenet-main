# Assembly-only Dig Dug runtime. No C translation units are compiled here.
# Compiler baseline provenance and hand replacements: ../asm/provenance.json.
.DEFAULT_GOAL := all
MAKEFLAGS += -r
GAME = DIGDUG-arcade-128k
CC = avr-gcc
PACKROM ?= $(if $(wildcard ../../../../bin/packrom),../../../../bin/packrom,packrom)
REGENERATE_ASSETS ?= 0
GAME_INFO = ../gameinfo.properties
TEST_ROM_COPY ?= ../../default/DIGDUG-ARCADE-128K.uze
ASFLAGS = -mmcu=atmega644 -DF_CPU=28636360UL -Os -g -I../../kernel -I../generated -I../asm/kernel -DVIDEO_MODE=13 -DEXTENDED_PALETTE=1 -DSCROLLING=0 -DINTRO_LOGO=0 -DDD_ARCADE_WORLD=1 -DVRAM_TILES_H=28 -DVRAM_TILES_V=36 -DSCREEN_TILES_V=25 -DFIRST_RENDER_LINE=34 -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCUSTOM_SOUND_MIXER=1 '-DCUSTOM_MIXER_FILE="namco_mixer.s"' -DAUDIO_OUT_HSYNC_CYCLES=225 -DAUDIO_OUT_VSYNC_CYCLES=225 -DDD_GAME_UZENET -DDD_GAME_DIRECT_ACTORS -DDD_GAME_FIXED_HUD -DDD_GAME_BACKGROUND_ROCKS -DDD_SOUND_COMPACT -DDD_GAME_ROCKS -DDD_GAME_COMBAT -DDD_GAME_LIFE -DDD_GAME_PROGRESS -DDD_GAME_FRUIT -DDD_GAME_HUD -DDD_GAME_FRONTEND -DMAX_SPRITES=1 -DDD_GAME_SPIRAM -DDD_GAME_VRAM_TAIL_STATE -DRAM_TILES_COUNT=63 -DSPRITE_RAM_TILES_COUNT=63 -DDD_GAME_PACKED_RAM -DDD_GAME_ASM_CRITICAL -DDD_GAME_ASM_TERRAIN -DDD_GAME_FOOTER_SCENE -DDD_GAME_ASM_VOICE -DDD_GAME_ASM_CONTACT -DDD_GAME_ASM_PLAYER -DDD_GAME_LEAN_KERNEL -DNO_FADER=1 -DDD_GAME_ASM_PITCH -DDD_AUDIO_PACKED -DDD_GAME_STATIC_BANKS -DDD_GAME_ASM_ACTOR -x assembler-with-cpp
LDFLAGS = -mmcu=atmega644 -Wl,--gc-sections,-Map=DIGDUG-arcade-128k.map -T ../../kernel/uzebox_linkscript.x -Wl,--defsym,arcade_hud_pointers=palette+248 -Wl,--defsym,arcade_life=vram+1009,--defsym,arcade_progress=vram+1013,--defsym,arcade_fruit=vram+1017 -Wl,--defsym,frequency_cache=palette+226,--defsym,interval_remainder=palette+235,--defsym,arcade_scene_count=palette+239,--defsym,arcade_rock_rom=palette+240,--defsym,arcade_text_rom=palette+246 -Wl,--defsym,arcade_scene_restore=vram+952 -Wl,--defsym,namco_build_offset=sprites,--defsym,net_tx_byte=sprites+1 -Wl,--defsym,arcade_world_frame=vram+1022
OBJECTS = video_core.o video.o turbo.o waves.o assets.o core.o sound_core.o restore.o namco.o sound_driver.o prototype.o stage_cache.o spiram.o actor_aligned.o actor_fragment.o scene_overlay.o terrain_lookup.o voice_fast.o contact_fast.o player_entry.o pitch_fast.o game_core.o enemy_core.o rock_core.o combat_core.o life_core.o progress_core.o fruit_core.o frontend_core.o tutorial_core.o entrance_core.o game_tiles.o draw_enemies.o enemy_fire.o rock_access.o actor_quad.o

.PHONY: all generated check test-copy clean audit
all: $(GAME).uze check audit test-copy
ifeq ($(REGENERATE_ASSETS),1)
generated:
	python3 ../tools/build_audio.py --packed-queue
	python3 ../tools/build_game_assets.py
else
generated: ;
endif
$(OBJECTS): Makefile

video.o: ../asm/runtime/video.s ../asm/optimized/video_sys.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

core.o: ../asm/runtime/core.s ../asm/optimized/core_sys.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

namco.o: ../asm/runtime/namco.s ../asm/optimized/namco.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

sound_driver.o: ../asm/runtime/sound_driver.s ../asm/optimized/sound_driver.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

prototype.o: ../asm/runtime/prototype.s ../asm/optimized/scene_render.s ../asm/optimized/prototype_core.s ../asm/optimized/coop_core.s ../asm/optimized/uzenet_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

stage_cache.o: ../asm/runtime/stage_cache.s ../asm/optimized/stage_cache.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

game_core.o: ../asm/runtime/game_core.s ../asm/optimized/game_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

enemy_core.o: ../asm/runtime/enemy_core.s ../asm/optimized/enemy_misc.s ../asm/optimized/enemy_read.s ../asm/optimized/enemy_frame.s ../asm/optimized/enemy_walkable.s ../asm/optimized/enemy_pursue.s ../asm/optimized/enemy_update.s ../asm/optimized/enemy_step.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

rock_core.o: ../asm/runtime/rock_core.s ../asm/optimized/rock_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

combat_core.o: ../asm/runtime/combat_core.s ../asm/optimized/combat_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

life_core.o: ../asm/runtime/life_core.s ../asm/optimized/life_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

progress_core.o: ../asm/runtime/progress_core.s ../asm/optimized/progress_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

fruit_core.o: ../asm/runtime/fruit_core.s ../asm/optimized/fruit_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

frontend_core.o: ../asm/runtime/frontend_core.s ../asm/optimized/frontend_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

tutorial_core.o: ../asm/runtime/tutorial_core.s ../asm/optimized/tutorial_core.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

entrance_core.o: ../asm/runtime/entrance_core.s ../asm/optimized/entrance_fx.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

boot.o: ../asm/runtime/boot.s ../asm/optimized/boot.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

video_core.o: ../asm/kernel/uzeboxVideoEngineCore.s ../asm/kernel/dd_core.s generated
	$(CC) $(ASFLAGS) -c ../asm/kernel/uzeboxVideoEngineCore.s -o $@

sound_core.o: ../../kernel/uzeboxSoundEngineCore.s
	$(CC) $(ASFLAGS) -c ../../kernel/uzeboxSoundEngineCore.s -o $@

assets.o: ../generated/game_sprite_assets.s generated
	$(CC) $(ASFLAGS) -c ../generated/game_sprite_assets.s -o $@

turbo.o: ../generated/game_blitter_turbo.s generated
	$(CC) $(ASFLAGS) -c ../generated/game_blitter_turbo.s -o $@

fresh.o: ../../kernel_local/blitter_fresh.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/blitter_fresh.s -o $@

restore.o: ../../kernel_local/restore.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/restore.s -o $@

waves.o: ../generated/namco_waves.s generated
	$(CC) $(ASFLAGS) -c ../generated/namco_waves.s -o $@

spiram.o: ../../kernel/spiram.s
	$(CC) $(ASFLAGS) -c ../../kernel/spiram.s -o $@

sd_base.o: ../../kernel/sdBase.S
	$(CC) $(ASFLAGS) -c ../../kernel/sdBase.S -o $@

actor_aligned.o: ../../kernel_local/actor_aligned.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/actor_aligned.s -o $@

actor_fragment.o: ../../kernel_local/actor_fragment.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/actor_fragment.s -o $@

scene_overlay.o: ../../kernel_local/scene_overlay.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/scene_overlay.s -o $@

terrain_lookup.o: ../../kernel_local/terrain_lookup.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/terrain_lookup.s -o $@

voice_fast.o: ../../kernel_local/voice_fast.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/voice_fast.s -o $@

contact_fast.o: ../../kernel_local/contact_fast.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/contact_fast.s -o $@

player_entry.o: ../../kernel_local/player_entry.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/player_entry.s -o $@

pitch_fast.o: ../../kernel_local/pitch_fast.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/pitch_fast.s -o $@

actor_quad.o: ../../kernel_local/actor_quad.s
	$(CC) $(ASFLAGS) -c ../../kernel_local/actor_quad.s -o $@

game_tiles.o: ../generated/game_tiles.s generated
	$(CC) $(ASFLAGS) -c ../generated/game_tiles.s -o $@

$(GAME).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ -o $@
$(GAME).hex: $(GAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(GAME).uze: $(GAME).hex $(GAME_INFO)
	$(PACKROM) $< $@ $(GAME_INFO)
check: $(GAME).elf
	avr-size -A $<
	python3 ../../tools/verify_mode13_link.py --elf $< --nm avr-nm --graphics-inc ../../data/graphics/graphics.inc --arcade-game --vram-tail-state
test-copy: $(GAME).uze check audit
	python3 -c "import shutil; from pathlib import Path; p=Path('$(TEST_ROM_COPY)'); shutil.copyfile('$(GAME).uze',p); shutil.copyfile('$(GAME).elf',p.with_suffix('.elf'))"
clean:
	rm -f $(OBJECTS) $(OBJECTS:.o=.d) $(GAME).elf $(GAME).hex $(GAME).uze $(GAME).map

-include video_core.d sound_core.d assets.d turbo.d restore.d waves.d spiram.d sd_base.d actor_aligned.d actor_fragment.d scene_overlay.d terrain_lookup.d voice_fast.d contact_fast.d player_entry.d pitch_fast.d actor_quad.d game_tiles.d

draw_enemies.o: ../asm/optimized/draw_enemies.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

enemy_fire.o: ../asm/optimized/enemy_fire.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

rock_access.o: ../asm/optimized/rock_access.s
	$(CC) -mmcu=atmega644 -x assembler -c $< -o $@

audit: $(GAME).elf
	python3 ../../tools/audit_assembly_runtime.py --elf $<
