/* Falls through from hud-handoff.S. r20 is the nonzero world line count
 * (184 for the normal 192-line picture). HUD, mixer and pixel cores preserve
 * it. Use timed-line.S with FC_TIMED_ENTRY=fc_frame_timed_line,
 * FC_TAIL_PADDING=57 and FC_LAST_MAP pointing at the separate 25th map row.
 * CALL + line = 1817 cycles; DEC/BRNE = 3, with final NOP balancing exit.
 * Final RET belongs to the frame caller, outside the visible line budget.
 */
.global fc_world_loop
fc_world_loop:
    call fc_frame_timed_line
#ifdef FC_RUNTIME_ENTRY
    dec r1
#else
    dec r20
#endif
    brne fc_world_loop
    nop
    ret
