/* Native RAM storage and ROM-derived static tables. */
#include "joust_asm_offsets.h"
#include "joust_native_data.inc"

.section .joust_game_ram,"aw",@nobits
.global ram
.type ram,@object
ram:
    .zero JO_RAM_BYTES
.size ram,.-ram

.section .progmem.data.JoustView_StaticTables,"a",@progbits
.global JoustView_StaticTables
.type JoustView_StaticTables,@object
JoustView_StaticTables:
    .word JoustRomPlatforms,JoustRomPlatformCells,JoustRomBottomCells
.size JoustView_StaticTables,.-JoustView_StaticTables

.section .progmem.data.JoustView_PatchTables,"a",@progbits
.Lview_patch_tables:
    .word JoustRomBridgePatterns,JoustRomSpawnPositions,JoustRomSpawnCells

.section .text.JoustView_VisitBackgroundPatches,"ax",@progbits
.global JoustView_VisitBackgroundPatches
.type JoustView_VisitBackgroundPatches,@function
JoustView_VisitBackgroundPatches:
    ldi r20,lo8(.Lview_patch_tables)
    ldi r21,hi8(.Lview_patch_tables)
    jmp JoustView_BackgroundPatches
.size JoustView_VisitBackgroundPatches,.-JoustView_VisitBackgroundPatches
