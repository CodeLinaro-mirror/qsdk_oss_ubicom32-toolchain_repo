long __udivsi3 (long, long) __attribute__((naked));
long __umodsi3 (long, long) __attribute__((naked));
long __divsi3 (long, long) __attribute__((naked));
long __modsi3 (long, long) __attribute__((naked));

long
__udivsi3 (long a, long b)
{
	asm volatile (
	"	move.4		d3, d0		\n\t"

	/* Check if the denominator is zero.  If it is then quit.  We should
	   probably abort or something.  */
	"	lsl.4		d0, d1, #0	\n\t"
	"	jmpeq.w.f	9f		\n\t"

	/* Is the divide result zero?  */
	"	movei		d0, #0		\n\t"
	"	sub.4		#0, d3, d1	\n\t"
	"	jmplo.w.f	9f		\n\t"

	/* Find the most significant bit of the result in D2.  */
	"	movei		d2, #-1		\n\t"

	"1:	add.4		d2, #1, d2	\n\t"
	"	btst		d1, #31		\n\t"
	"	jmpne.w.f	2f		\n\t"

	"	lsl.4		d1, d1, #1	\n\t"
	"	sub.4		#0, d3, d1	\n\t"
	"	jmphs.w.t	1b		\n\t"

	"	lsr.4		d1, d1, #1	\n\t"

	/* Set up our result in D0 and our most significant result bit in
	   D2.  */
	"2:	movei		d0, #0		\n\t"
	"	lsl.4		d2, #1, d2	\n\t"

	/* Now do a long division.  */
	"3:	sub.4		d4, d3, d1	\n\t"
	"	subc		source3, d1, d1	\n\t"
	"	merge		d3, d3, d4	\n\t"
	"	or.4		d4, d0, d2	\n\t"
	"	merge		d0, d0, d4	\n\t"
	"	lsr.4		d1, d1, #1	\n\t"
	"	lsr.4		d2, d2, #1	\n\t"
	"	jmpne.w.t	3b		\n\t"

	"9:	calli		a5, 0(a5)	\n\t"
		:
		:
		: "d0", "d1", "d2", "d3", "d4", "source3"
	);
}

long
__umodsi3 (long a, long b)
{
	asm volatile (
	/* Check if the denominator is zero.  If it is then quit.  We should
	   probably abort or something.  */
	"	lsl.4		d3, d1, #0	\n\t"
	"	jmpeq.w.f	9f		\n\t"

	/* Is the divide result zero?  */
	"	sub.4		#0, d0, d1	\n\t"
	"	jmplo.w.f	9f		\n\t"

	/* Find the most significant bit of the result in D2.  */
	"	movei		d2, #-1		\n\t"

	"1:	add.4		d2, #1, d2	\n\t"
	"	btst		d1, #31		\n\t"
	"	jmpne.w.f	2f		\n\t"

	"	lsl.4		d1, d1, #1	\n\t"
	"	sub.4		#0, d0, d1	\n\t"
	"	jmphs.w.t	1b		\n\t"

	"	lsr.4		d1, d1, #1	\n\t"

	/* Set up our result in D0 and our most significant result bit in
	   D2.  */
	"2:	lsl.4		d2, #1, d2	\n\t"

	/* Now do a long division.  */
	"3:	sub.4		d4, d0, d1	\n\t"
	"	subc		source3, d1, d1	\n\t"
	"	merge		d0, d0, d4	\n\t"
	"	lsr.4		d1, d1, #1	\n\t"
	"	lsr.4		d2, d2, #1	\n\t"
	"	jmpne.w.t	3b		\n\t"

	"9:	calli		a5, 0(a5)	\n\t"
		:
		:
		: "d0", "d1", "d2", "d3", "d4", "source3"
	);
}

long
__divsi3 (long a, long b)
{
	asm volatile (
	/* Set D5 equal to -1 if we have a negative numerator (a), and set D3
	   equal to the absolute value of the numerator.  */
	"	asr.4		d5, d0, #31	\n\t"
	"	xor.4		d4, d5, d0	\n\t"
	"	sub.4		d3, d4, d5	\n\t"

	/* Set D6 equal to -1 if we have a negative denominator (b), and set D1
	   equal to the absolute value of the denominator.  */
	"	asr.4		d6, d1, #31	\n\t"
	"	xor.4		d4, d6, d1	\n\t"
	"	sub.4		d1, d4, d6	\n\t"

	/* Check if the denominator is zero.  If it is then quit.  We should
	   probably abort or something.  */
	"	lsl.4		d0, d1, #0	\n\t"
	"	jmpeq.w.f	9f		\n\t"

	/* Is the divide result zero?  */
	"	movei		d0, #0		\n\t"
	"	sub.4		#0, d3, d1	\n\t"
	"	jmplo.w.f	9f		\n\t"

	/* Find the most significant bit of the result in D2.  */
	"	movei		d2, #-1		\n\t"

	"1:	add.4		d2, #1, d2	\n\t"
	"	btst		d1, #31		\n\t"
	"	jmpne.w.f	2f		\n\t"

	"	lsl.4		d1, d1, #1	\n\t"
	"	sub.4		#0, d3, d1	\n\t"
	"	jmphs.w.t	1b		\n\t"

	"	lsr.4		d1, d1, #1	\n\t"

	/* Set up our result in D0 and our most significant result bit in
	   D2.  */
	"2:	movei		d0, #0		\n\t"
	"	lsl.4		d2, #1, d2	\n\t"

	/* Now do a long division.  */
	"3:	sub.4		d7, d3, d1	\n\t"
	"	subc		source3, d1, d1	\n\t"
	"	merge		d3, d3, d7	\n\t"
	"	or.4		d7, d0, d2	\n\t"
	"	merge		d0, d0, d7	\n\t"
	"	lsr.4		d1, d1, #1	\n\t"
	"	lsr.4		d2, d2, #1	\n\t"
	"	jmpne.w.t	3b		\n\t"

	/* If necessary negate the result.  */
	"	xor.4		d5, d5, d6	\n\t"
	"	xor.4		d4, d5, d0	\n\t"
	"	sub.4		d0, d4, d5	\n\t"

	"9:	calli		a5, 0(a5)	\n\t"
		:
		:
		: "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "source3"
	);
}

long
__modsi3 (long a, long b)
{
	asm volatile (
	/* Set D5 equal to -1 if we have a negative numerator (a), and set D0
	   equal to the absolute value of the numerator.  */
	"	asr.4		d5, d0, #31	\n\t"
	"	xor.4		d4, d5, d0	\n\t"
	"	sub.4		d0, d4, d5	\n\t"

	/* Set D6 equal to -1 if we have a negative denominator (b), and set D1
	   equal to the absolute value of the denominator.  */
	"	asr.4		d6, d1, #31	\n\t"
	"	xor.4		d4, d6, d1	\n\t"
	"	sub.4		d1, d4, d6	\n\t"

	/* Check if the denominator is zero.  If it is then quit.  We should
	   probably abort or something.  */
	"	lsl.4		d3, d1, #0	\n\t"
	"	jmpeq.w.f	9f		\n\t"

	/* Is the divide result zero?  */
	"	sub.4		#0, d0, d1	\n\t"
	"	jmplo.w.f	8f		\n\t"

	/* Find the most significant bit of the result in D2.  */
	"	movei		d2, #-1		\n\t"

	"1:	add.4		d2, #1, d2	\n\t"
	"	btst		d1, #31		\n\t"
	"	jmpne.w.f	2f		\n\t"

	"	lsl.4		d1, d1, #1	\n\t"
	"	sub.4		#0, d0, d1	\n\t"
	"	jmphs.w.t	1b		\n\t"

	"	lsr.4		d1, d1, #1	\n\t"

	/* Set up our result in D0 and our most significant result bit in
	   D2.  */
	"2:	lsl.4		d2, #1, d2	\n\t"

	/* Now do a long division.  */
	"3:	sub.4		d7, d0, d1	\n\t"
	"	subc		source3, d1, d1	\n\t"
	"	merge		d0, d0, d7	\n\t"
	"	lsr.4		d1, d1, #1	\n\t"
	"	lsr.4		d2, d2, #1	\n\t"
	"	jmpne.w.t	3b		\n\t"

	/* If necessary negate the result.  */
	"8:	xor.4		d4, d5, d0	\n\t"
	"	sub.4		d0, d4, d5	\n\t"

	"9:	calli		a5, 0(a5)	\n\t"
		:
		:
		: "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "source3"
	);
}
