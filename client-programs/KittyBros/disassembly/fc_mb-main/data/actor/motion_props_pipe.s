.include	"const.i"

; ----------------------------------------------------------------------
; actor_pipe_veloc_y_a - pipe emergence vertical (y) velocity graph
	.export	actor_pipe_veloc_y_a, actor_veloc_y_none
actor_pipe_veloc_y_a:
	.byte	<-5
	.byte	<-5
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1

actor_veloc_y_none:
	.byte	LIST_END
; ----------------------------------------------------------------------
; actor_pipe_veloc_y_b - pipe emergence vertical (y) velocity graph
	.export	actor_pipe_veloc_y_b
actor_pipe_veloc_y_b:
	.byte	<-9
	.byte	<-8
	.byte	<-6
	.byte	<-5
	.byte	<-4
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	0
	.byte	<-1
	.byte	LIST_END
