# make -C default        (needs avr-gcc, avr-objcopy and python3)
GAME = Mesh3D
FW = ../../../custom-firmware
CFLAGS = -mmcu=atmega644 -DF_CPU=28636360UL -std=gnu11 -Os -Wall -Wextra -ffunction-sections -fdata-sections \
         -I.. -I$(FW)/include -I$(FW)/client

$(GAME).uze: $(GAME).elf ../pack.py
	avr-objcopy -O binary -R .eeprom $< $(GAME).bin
	python3 ../pack.py $(GAME).bin $@
	avr-size $<

$(GAME).elf: ../main.c ../video.S ../models.h Makefile $(FW)/client/un_run4_avr.h $(FW)/include/uzenet_coproc.h
	avr-gcc $(CFLAGS) -Wl,--gc-sections ../main.c ../video.S -o $@

../models.h: ../models.py
	cd .. && python3 models.py

clean:
	rm -f $(GAME).elf $(GAME).bin $(GAME).uze
.PHONY: clean
