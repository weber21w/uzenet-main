# Host-side equivalence test for car_physics.c against the original ROM.
# Needs gcc, python3 and cc65 (ca65/ld65) on PATH.
ROOT=../..
all: host_phys rcproam.nes
host_phys: host_main.c $(ROOT)/car_physics.c $(ROOT)/car_physics.h
	gcc -O1 -DRCP_HOST_TEST -DRCP_HOST_FLAT_ROAD -DRCP_MOTION_SCALE=16 -DRCP_NES_HANDLING=1 -Ishim -I$(ROOT) \
	  -o $@ host_main.c $(ROOT)/car_physics.c $(ROOT)/assets/track_surface.c
rcproam.nes: $(ROOT)/disasm/traditional/rcproam_rev_a.asm
	ca65 $< -o rcproam.o && ld65 -C $(ROOT)/disasm/traditional/rcproam_mmc1_32k.cfg rcproam.o -o $@
	sha256sum $@
test: all
	python3 compare.py
.PHONY: all test
