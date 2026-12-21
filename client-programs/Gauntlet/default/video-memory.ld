/* Keep the raster's page-aligned buffers at their original SRAM addresses,
 * but omit their zero contents from the flash load image. */
SECTIONS
{
  .video 0x800100 (NOLOAD) : { KEEP(*(.video)) }
}
INSERT BEFORE .data;
ASSERT(SIZEOF(.video) == 3328, "Unexpected raster workspace size")
ASSERT(ADDR(.data) == 0x800e00, "Raster workspace overlaps initialized data")
ASSERT(ABSOLUTE(player_y - player_x) == 1, "PlayerSwap requires adjacent player X/Y bytes")
ASSERT(ABSOLUTE(player_invulnerable - player_attack) == 1, "PlayerSwap requires adjacent attack/hurt bytes")
ASSERT(gauntlet_tas_compat ? 1 : ABSOLUTE(player_py - player_px) == 2, "ActorViewport requires adjacent player position words")
ASSERT(gauntlet_tas_compat ? 1 : ABSOLUTE(s240_y - s240_x) == 2, "ActorViewport requires adjacent camera words")
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(pair_encode) % 256) == 0, "Pair encoder must be page aligned")
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(pair_decode) % 256) == 0, "Pair decoder must be page aligned")
PROVIDE(state_fields_end = state_fields);
ASSERT(gauntlet_tas_compat ? 1 : (ABSOLUTE(state_fields_end - state_fields) > 0 && ABSOLUTE(state_fields_end - state_fields) < 256), "StateCopy requires a bounded forward field table")
