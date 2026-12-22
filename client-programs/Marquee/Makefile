# Marquee milestone 2: the VM renderer, run natively and on the coprocessor VM.
#
#   make            build the map, art, host harness and VM image
#   make shots      render the test shots both ways, compare them, write PNGs
#
# Output goes to build/. Needs python3 with Pillow for the PNGs.

FW      := ../../custom-firmware
VMCC    := python3 $(FW)/tools/vmcc/vmcc.py
CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter
INC     := -I$(FW)/include -I$(FW)/tools/vmcc/include -Ivm
B       := build

VM_SRC  := vm/vm_main.c vm/render.c vm/map_data.c vm/tables.c
FW_SRC  := $(FW)/src/uzenet_coproc.c $(FW)/src/uzenet_coproc_cpu.c

all: $(B)/marquee_host $(B)/marquee.code.bin

vm/map_data.c: tools/gen_map.py
	python3 tools/gen_map.py $@

vm/assets.h vm/tables.c $(B)/assets.bin: tools/gen_assets.py
	@mkdir -p $(B)
	python3 tools/gen_assets.py $(B) vm

$(B)/marquee_host: host/marquee_host.c vm/render.c vm/render.h vm/map.h vm/map_data.c vm/tables.c vm/assets.h $(FW_SRC)
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(INC) host/marquee_host.c vm/render.c vm/map_data.c vm/tables.c $(FW_SRC) -o $@

$(B)/marquee.code.bin: $(VM_SRC) vm/render.h vm/map.h vm/assets.h
	@mkdir -p $(B)
	$(VMCC) -Ivm $(VM_SRC) -o $(B)/marquee --list

shots: all
	@rm -rf $(B)/native $(B)/vm && mkdir -p $(B)/native $(B)/vm
	$(B)/marquee_host $(B)/assets.bin $(B)/native --walk 90 --boom 110 --arms
	$(B)/marquee_host $(B)/assets.bin $(B)/vm --vm $(B)/marquee.code.bin $(B)/marquee.data.bin $(B)/marquee.map --walk 90 --boom 110 --arms
	@for f in $(B)/native/*.fb $(B)/native/*.ccc; do cmp -s $$f $(B)/vm/$$(basename $$f) || { echo "MISMATCH $$f"; exit 1; }; done
	@echo "native and VM frames are identical"
	python3 tools/frames_to_png.py $(B)/native

clean:
	rm -rf $(B)

.PHONY: all shots clean
