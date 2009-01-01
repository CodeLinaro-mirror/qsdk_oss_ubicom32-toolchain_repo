	.text
	.global	___int_sys
	.global XX__verification_finish_pass
___int_sys:
XX__verification_finish_pass:
	move.4	d4,d3
	move.4	d3,d2
	move.4	d2,d1
	move.4	d1,d0
	bset int_set1,#0,#25
	cmpi d0,#0
	jmpeq.w.t .L0
	move.4 d3,a0
	moveai a0,#%hi(_errno)
	lea.4 a0,%lo(_errno)(a0)
	move.4 (a0),d5
	move.4 a0,d3
.L0:
	ret a5 
