# Console ROM: make. Test on this computer: ./run_host.sh
# Uses FrogFeast's kernel copy and packer in place, and changes nothing there.
FROG = ../../../client-programs/FrogFeast
KERNEL = $(FROG)/vendor/kernel
FW = ../..
B = build
# FrogFeast's own compiler settings, so its step costs what it costs there.
KFLAGS = -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DMAP_COMPRESSION=0 -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=1 \
	-DMUSIC_ENGINE=STREAM -DWITH_UZENET=1 -DSPIRAM_RELAX_GUARD -DUART=0 -DRAM_TILES_COUNT=2 -DMAX_SPRITES=1 \
	-DSCREEN_TILES_V=27 -DVRAM_TILES_V=28 -DFIRST_RENDER_LINE=26 \
	-DMIXER_WAVES=\"$(abspath $(FROG)/data/sound/sounds.inc)\"
COMMON = -mmcu=atmega644 -mrelax -DF_CPU=28636360UL $(KFLAGS) -I$(KERNEL) -I$(B) -I. -I$(FW)/client -I$(FW)/include
CFLAGS = $(COMMON) -flto -Wall -std=gnu99 -fgnu89-inline -Os -fsigned-char \
	-ffunction-sections -fdata-sections -fomit-frame-pointer -fmerge-all-constants -mcall-prologues
OBJECTS = $(B)/spiram.o $(B)/uzeboxSoundEngineCore.o $(B)/uzeboxVideoEngineCore.o $(B)/uzeboxCore.o \
	$(B)/uzeboxSoundEngine.o $(B)/uzeboxVideoEngine.o $(B)/frog_bench.o

all: $(B)/FROGSTEP.UZE
$(B)/packrom: $(FROG)/vendor/packrom/packrom.cpp
	@mkdir -p $(B)
	$(CXX) -O2 $< -o $@
$(B)/frog_step.inc: extract.py $(FROG)/FFDefines.h $(FROG)/FRGFEAST.c
	@mkdir -p $(B)
	python3 extract.py $@
$(B)/frog_vm.h: frog_vm.c frog_env.h $(B)/frog_step.inc
	python3 $(FW)/tools/vmcc/vmcc.py frog_vm.c -I $(FW)/tools/vmcc/include -I . -I $(B) \
		--stack 256 --prefix FROG_VM -o $(B)/frog_vm --list
$(B)/rom_data.inc: make_rom_data.py $(B)/frog_vm.h
	python3 make_rom_data.py
$(B)/frog_bench.o: frog_bench.c pads.h frog_env.h $(B)/rom_data.inc
	avr-gcc $(CFLAGS) -c $< -o $@
$(B)/%.o: $(KERNEL)/%.c
	@mkdir -p $(B)
	avr-gcc $(CFLAGS) -c $< -o $@
$(B)/%.o: $(KERNEL)/%.s
	@mkdir -p $(B)
	avr-gcc $(COMMON) -fsigned-char -x assembler-with-cpp -c $< -o $@
$(B)/frogstep.elf: $(OBJECTS) Makefile
	avr-gcc -mmcu=atmega644 -mrelax -flto -Os -ffunction-sections -fdata-sections -mcall-prologues \
		-Wl,-gc-sections,-Map=$(B)/frogstep.map $(OBJECTS) -o $@
	avr-size -C --mcu=atmega644 $@
$(B)/FROGSTEP.UZE: $(B)/frogstep.elf $(B)/packrom gameinfo.properties
	avr-objcopy -O ihex -R .eeprom $< $(B)/frogstep.hex
	$(B)/packrom $(B)/frogstep.hex $@ gameinfo.properties
clean:
	rm -rf $(B)
.PHONY: all clean
