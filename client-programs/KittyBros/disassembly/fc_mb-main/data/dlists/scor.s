.include	"sys/ppu.i"

.include	"const.i"
.include	"charmap.slot.i"
.include	"chr_ext.i"

.segment	"PRG_SCOR_DATA"

	.export	kt_scor, kt_scor_end
kt_scor:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_11
	.byte	(:+)-kt_scor_00_val
	.export	kt_scor_00_val
kt_scor_00_val:
	.byte	"171930"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_20
	.byte	(:+)-kt_scor_00_name
	.export	kt_scor_00_name
kt_scor_00_name:
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_ri
	.byte	chr_slot_bg::hira_ya_sm
	.byte	chr_slot_bg::hira_a
	.byte	chr_slot_bg::kana_dash
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_11
	.byte	(:+)-kt_scor_01_val
	.export	kt_scor_01_val
kt_scor_01_val:
	.byte	"156440"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_20
	.byte	(:+)-kt_scor_01_name
	.export	kt_scor_01_name
kt_scor_01_name:
	.byte	chr_slot_bg::hira_yo
	.byte	chr_slot_bg::hira_yu
	.byte	chr_slot_bg::kana_dash
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::dakuten
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_11
	.byte	(:+)-kt_scor_02_val
	.export	kt_scor_02_val
kt_scor_02_val:
	.byte	"151580"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_20
	.byte	(:+)-kt_scor_02_name
	.export	kt_scor_02_name
kt_scor_02_name:
	.byte	chr_slot_bg::hira_i
	.byte	chr_slot_bg::hira_ma
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::space
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_11
	.byte	(:+)-kt_scor_03_val
	.export	kt_scor_03_val
kt_scor_03_val:
	.byte	"150310"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_20
	.byte	(:+)-kt_scor_03_name
	.export	kt_scor_03_name
kt_scor_03_name:
	.byte	chr_slot_bg::hira_mi
	.byte	chr_slot_bg::hira_tsu
	.byte	chr_slot_bg::hira_yo
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::space
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_11
	.byte	(:+)-kt_scor_04_val
	.export	kt_scor_04_val
kt_scor_04_val:
	.byte	"126380"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_20
	.byte	(:+)-kt_scor_04_name
	.export	kt_scor_04_name
kt_scor_04_name:
	.byte	chr_slot_bg::hira_ha
	.byte	chr_slot_bg::dakuten
	.byte	chr_slot_bg::kana_dash
	.byte	chr_slot_bg::hira_ha
	.byte	chr_slot_bg::dakuten
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	game_oiwai_code_buffer, game_oiwai_code_buffer_end
game_oiwai_code_buffer:
	.byte	1, 0, 8, 1, 0, 0
game_oiwai_code_buffer_end:
; ----------------
	.res	4, 0
kt_scor_end:
