.include	"sys/apu.i"

; ----------------------------------------------------------------------
; apu_sfx_pipe_fighterfly_sweep - sweep values for fighterfly in pipe sfx
	.export	apu_sfx_pipe_fighterfly_sweep, apu_sfx_pipe_fighterfly_sweep_end
apu_sfx_pipe_fighterfly_sweep:
	.byte	pulse_sweep::enable|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_5
apu_sfx_pipe_fighterfly_sweep_end:
