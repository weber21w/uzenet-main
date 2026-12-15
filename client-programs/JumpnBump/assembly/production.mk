# Frozen canonical Mode-18 production profile. Other profiles use JNB_ALL_ASM=0.
# The four LTO inputs became one native support unit at their original position.
OBJECTS := $(subst uzeboxCore.o,asm_support.o,$(OBJECTS))
OBJECTS := $(filter-out JnbUzeNet.o jnb_bootfs.o jnb_diskio.o,$(OBJECTS))
OBJECTS := $(subst JumpnBump.o,asm_game.o,$(OBJECTS))
OBJECTS := $(subst rcproam_spivram_mode.o,asm_mode.o,$(OBJECTS))
OBJECTS := $(subst videoModeRcProAm.o,asm_video.o,$(OBJECTS))
OBJECTS := $(subst JnbAudio.o,asm_audio.o,$(OBJECTS))
OBJECTS += asm_arena_uart.o asm_arena_net.o jnb_ui.o jnb_text.o jnb_stats_hud.o
LDFLAGS := $(filter-out -flto,$(LDFLAGS))

.PHONY: assembly-profile-check
assembly-profile-check:
	python3 ../tools/check_assembly_profile.py --mcu '$(MCU)' --kernel '$(KERNEL_DIR)' --configuration '$(KERNEL_OPTIONS) $(DEMO_OPTIONS) $(JNB_SIZE_FLAGS)'

$(OBJECTS): | assembly-profile-check
asm_%.o: ../assembly/%.s
	$(CC) $(COMMON) -x assembler -Wa,--defsym=JNB_ROM_BUILD=$(ROM_BUILD) -c $< -o $@

# Raw assembler .include does not emit CPP dependency files.
asm_support.o: ../kernel/startup.s ../kernel/io_table.inc ../kernel/uart_tx.s

jnb_ui.o: ../gameplay/jnb_ui.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_text.o: ../gameplay/jnb_text.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_blit.o: ASMFLAGS += -DM18_PACKED_SOURCE_ROWS=1

# Relink if configuration/provenance validation or release identity changes.
asm_game.o: ../official-rom.json
$(TARGET): ../assembly/production.mk ../assembly/BASELINE.json

jnb_stats_hud.o: ../gameplay/jnb_stats_hud.S ../gameplay/jnb_stats_rows.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
