.include	"sys/cpu.i"

.include	"actor.i"

.linecont	+

	.export	dlists_cutscene_base
dlists_cutscene_base:
	.addr	dlist_cutscene_base_shellcreeper
	.addr	dlist_cutscene_base_sidestepper
	.addr	dlist_cutscene_base_fighterfly
	.addr	dlist_cutscene_base_slipice
dlists_cutscene_base_end:
	.assert	(((dlists_cutscene_base_end-dlists_cutscene_base)/WORD_SIZE)=actor_enemies::ext_count)\
	,error\
	,"dlists_cutscene_base mis-sized"