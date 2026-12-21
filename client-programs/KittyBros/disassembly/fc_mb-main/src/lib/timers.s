.include	"mem.i"

; ----------------------------------------------------------------------
; timers_tick - tick short and long timers
	.export	timers_tick
timers_tick:
	ldx	#(timers_nmi_end_short-timers_nmi)-1
	dec	timer_nmi_tick
	bpl	:+ ; if (--timers_nmi_tick < 0) {
		lda	#TIMER_LONG_DELAY
		sta	timer_nmi_tick
		ldx	#(timers_nmi_end-timers_nmi)-1
	: ; }

	: ; for (timer of timers) {
		lda	timers_nmi, x
		beq	:+ ; if (timer != 0) {
			dec	timers_nmi, x
		: ; }
		dex
		bpl	:--
	; }

	rts
