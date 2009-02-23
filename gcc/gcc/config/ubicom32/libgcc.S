; Copyright (C) 2004, 2005 Free Software Foundation, Inc.
; Contributed by Ubicom, Inc.
;
; This file is part of GCC.
;
; GCC is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2, or (at your option)
; any later version.
;
; In addition to the permissions in the GNU General Public License, the
; Free Software Foundation gives you unlimited permission to link the
; compiled version of this file with other programs, and to distribute
; those programs without any restriction coming from the use of this
; file.  (The General Public License restrictions do apply in other
; respects; for example, they cover modification of the file, and
; distribution when not linked into another program.)
;
; GCC is distributed in the hope that it will be useful,
; but WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
; GNU General Public License for more details.
;
; You should have received a copy of the GNU General Public License
; along with GCC; see the file COPYING.  If not, write to
; the Free Software Foundation, 59 Temple Place - Suite 330,
; Boston, MA 02111-1307, USA.  */

#if defined (L__libgcc_udivmodsi)
/*      d10 = d12 / d13 
	d11 = d12 % d13
	clobber d14
	clobber d15 
*/

	.global	__libgcc_udivmodsi
	.func	__libgcc_udivmodsi
	.section .text.__libgcc_udivmodsi
	
__libgcc_udivmodsi:
	movei	d15, #0
	move.4	d14, d13
	move.4	d11, d12
	movei	d10, #0

2:	btst	d14, #31
	jmpne.f	3f

	lsl.4	d14, d14, #1
	add.4	d15, #1, d15
	sub.4	#0, d11, d14
	jmphi.t	2b

3:	lsl.4	d10, d10, #1
	sub.4	#0, d11, d14
	jmplo.f	4f

	sub.4	d11, d11, d14
	bset	d10, d10, #0

4:	lsr.4	d14, d14, #1
	add.4	d15, #-1, d15
	jmpge.t	3b

	calli	a5, 0(a5)
	.endfunc
#endif

#if defined (L__libgcc_divmodsi)
/*      d10 = d12 / d13 
	d11 = d12 % d13
	clobber d9
	clobber d14
	clobber d15 
*/

	.global	__libgcc_divmodsi
	.func	__libgcc_divmodsi
	.section .text.__libgcc_divmodsi
	
__libgcc_divmodsi:
	movei	d15, #0
	move.4	d14, d13
	move.4	d11, d12
	movei	d10, #0
	movei	d9, #0
	sub.4	#0, #0, d12
	jmple	1f

	sub.4	d11, #0, d11
	add.4	d9, #3, d9

1:	sub.4	#0, #0, d14
	jmple.f	2f

	sub.4	d14, #0, d14
	xor.4	d9, #2, d9

2:	btst	d14, #31
	jmpne.f	3f

	lsl.4	d14, d14, #1
	add.4	d15, #1, d15
	sub.4	#0, d11, d14
	jmphi.t	2b

3:	lsl.4	d10, d10, #1
	sub.4	#0, d11, d14
	jmplo.f	4f

	sub.4	d11, d11, d14
	bset	d10, d10, #0

4:	lsr.4	d14, d14, #1
	add.4	d15, #-1, d15
	jmpge.t	3b

	btst	d9, #0
	jmpeq.f	5f

	sub.4	d11, #0, d11	; negate remainder if dividend was < 0

5:	btst	d9, #1		; negate result if both has same sign
	jmpeq.f	6f

	sub.4	d10, #0, d10

6:	calli	a5, 0(a5)
	.endfunc
#endif

#if defined (L__libgcc_muldi3)
#define r_arg1H  d8		/* multiplier High */
#define	r_arg1L  d9		/* multiplier Low */

#define	r_arg2H  d10		/* multiplicand High */
#define	r_arg2L  d11		/* multiplicand Low */
	
#define r_resH	 d12		/* result High */
#define r_resL   d13		/* result Low */

#define temp1  d14
#define temp2  d15

	.global	__libgcc_muldi3
	.func	__libgcc_muldi3
	.section .text.__libgcc_muldi3

__libgcc_muldi3:
	mulu	r_arg1L, r_arg2L
	move.4	r_resL, mac_lo
	
	lsr.4	temp1, r_arg1L, #16
	lsr.4	temp2, r_arg2L, #16
	mulu	temp1, temp2
	move.4	r_resH, mac_lo

	mulu	r_arg1H, r_arg2L
	add.4	r_resH, mac_lo, r_resH
	
	mulu	r_arg1L, r_arg2H
	add.4	r_resH, mac_lo, r_resH
	
	lsr.4	temp1, r_arg1H, #16
	mulu	temp1, r_arg2L
	lsl.4	temp2, mac_lo, #16
	add.4	r_resH, temp2, r_resH
	
	lsr.4	temp2, r_arg2L, #16
	mulu	r_arg1H, temp2
	lsl.4	temp2, mac_lo, #16
	add.4	r_resH, temp2, r_resH
	
	lsr.4	temp1, r_arg1L, #16
	mulu	temp1, r_arg2H
	lsl.4	temp1, mac_lo, #16
	add.4	r_resH, temp1, r_resH

	lsr.4	temp1, r_arg2H, #16
	mulu	temp1, r_arg1L
	lsl.4	temp2, mac_lo, #16
	add.4	r_resH, temp2, r_resH

	lsr.4	temp1, r_arg1L, #16
	mulu	temp1, r_arg2L
	lsl.4	temp2, mac_lo, #16
	lsr.4	temp1, mac_lo, #16
	add.4	r_resL, temp2, r_resL
	addc	r_resH, temp1, r_resH

	lsr.4	temp1, r_arg2L, #16
	mulu	temp1, r_arg1L
	lsl.4	temp2, mac_lo, #16
	lsr.4	temp1, mac_lo, #16
	add.4	r_resL, temp2, r_resL
	addc	r_resH, temp1, r_resH

	calli	a5, 0(a5)
	.endfunc
#endif

