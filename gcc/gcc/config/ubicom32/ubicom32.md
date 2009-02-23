; GCC machine description for Ubicom32
;
; Copyright (C) 2004-2009 Free Software Foundation, Inc.
; Contributed by Ubicom, Inc.
;
; This file is part of GCC.
;
; GCC is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 3, or (at your option)
; any later version.
;
; GCC is distributed in the hope that it will be useful,
; but WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
; GNU General Public License for more details.
;
; You should have received a copy of the GNU General Public License
; along with GCC; see the file COPYING3.  If not see
; <http://www.gnu.org/licenses/>.

; We did have a pattern for extzv at one point but it turned out to be
; no better than what we have for andsi3 when using the bfextu instruction.

; Condition code settings.
; none - insn does not affect cc
; set_zn  - insn sets z,n to usable values; v,c are unusable.
; set_z   - insn sets z to usable value; n, v,c are unusable.
; compare - compare instruction
; clobber - value of cc is unknown
;
(define_attr "cc" "none,set_z,set_zn,compare,clobber"
  (const_string "clobber"))

(define_constants
  [(AUX_DATA_REGNO 15)
   (LINK_REGNO     21)
   (SP_REGNO       23)
   (ACC0_HI_REGNO  24)])

(include "predicates.md")
(include "constraints.md")

(define_insn "movqi"
  [(set (match_operand:QI 0 "nonimmediate_operand" "=!d,*rm")
	(match_operand:QI 1 "ubicom32_move_operand"  "g,  g"))]
  ""
  "move.1\\t%0, %1")

(define_insn "movhi"
  [(set (match_operand:HI 0 "nonimmediate_operand" "=!d,*rm")
	(match_operand:HI 1 "ubicom32_move_operand"  "g,  g"))]
  ""
  "*{
      /* Writes to memory can safely use movei.  */
      if (CONST_INT_P (operands[1]) && ! REG_P (operands[0]))
	return \"movei\\t%0, %1\";

      /* If we're in range use move.2.  */
      if ((! CONST_INT_P (operands[1]))
	  || satisfies_constraint_I (operands[1]))
	return \"move.2\\t%0, %1\";

      /* We have told gcc that moves zero-extend so we have
	 to prevent them from sign-extending!  */
      if (INTVAL (operands[1]) >= 0)
	return \"movei\\t%0, %1\";

      return \"movei\\t%0, %1\;move.2\\t%0, %0\";
    }")

(define_expand "movsi"
  [(set (match_operand:SI 0 "nonimmediate_operand" "")
	(match_operand:SI 1 "general_operand" ""))]
  ""
  "{
     if (ubicom32_check_split (operands[1], SImode))
       {
         enum machine_mode mode = GET_MODE (operands[0]);
         rtx tem = (!can_create_pseudo_p ()
     		    ? operands[0] : gen_reg_rtx (mode));
     
         emit_insn (gen_rtx_SET (VOIDmode, tem,
     			         gen_rtx_HIGH (mode, operands[1])));
         operands[1] = gen_rtx_LO_SUM (mode, tem, operands[1]);
         if (can_create_pseudo_p() && ! REG_P (operands[0]))
           {
             tem = gen_reg_rtx (mode);
             emit_insn (gen_rtx_SET (VOIDmode, tem, operands[1]));
             emit_move_insn (operands[0], tem);
             DONE;
           }
       }
   }")

(define_insn "movsi_high"
  [(set (match_operand:SI 0 "ubicom32_address_register_operand"		"=a")
	(high:SI (match_operand:SI 1 "ubicom32_symbolic_address_operand" "s")))]
  ""
  "moveai\\t%0, #%%hi(%E1)")

(define_insn "movsi_lo_sum"
  [(set (match_operand:SI 0 "nonimmediate_operand"	 "=rm")
	(lo_sum:SI (match_operand:SI 1 "register_operand"  "a")
                   (match_operand:SI 2 "immediate_operand" "s")))]
  ""
  "lea.1\\t%0, %%lo(%E2)(%1)")

(define_insn "movsi_internal"
  [(set (match_operand:SI 0 "nonimmediate_operand"  "=!d,*rm")
	(match_operand:SI 1 "ubicom32_move_operand" "rmn,rmn"))]
  ""
  "*{
      if (ubicom32_address_register_operand (operands[0], VOIDmode)
	  && CONST_INT_P (operands[1])
	  && (INTVAL (operands[1]) & 0x80000000) == 0)
	{
	  if ((INTVAL (operands[1]) & 0x7f) == 0)
	    return \"moveai\\t%0, #%%hi(%E1)\";
	  else
	    return \"moveai\\t%0, #%%hi(%E1)\;lea.1\\t%0, %%lo(%E1)(%0)\";
	}

      if (CONST_INT_P (operands[1]))
        {
          ubicom32_emit_move_const_int (operands[0], operands[1]);
          return \"\";
        }

      if (GET_CODE (operands[1]) == CONST_DOUBLE)
        {
	  HOST_WIDE_INT i = CONST_DOUBLE_LOW (operands[1]);

          ubicom32_emit_move_const_int (operands[0], GEN_INT (i));
          return \"\";
        }

      if (ubicom32_address_register_operand (operands[0], VOIDmode)
	  && (ubicom32_address_register_operand (operands[1], VOIDmode)
	      || ubicom32_data_register_operand (operands[1], VOIDmode)))
	{
	  if (ubicom32_address_register_operand (operands[1], VOIDmode))
	    return \"lea.1\\t%0, 0(%1)\";
	  else
	    return \"lea.1\\t%0, (a0,%1)\";
	}

      return \"move.4\\t%0, %1\";
    }")

; optimize (mem) = short-constant with the peephole2.
;
(define_peephole2
  [(match_scratch:SI 2 "d")
   (set (match_operand:SI 0 "memory_operand" "")
	(match_operand:SI 1 "const_int_operand" ""))]
  "satisfies_constraint_N (operands[1])
   && ! satisfies_constraint_J (operands[1])"
  [(set (match_dup 2) (match_dup 1))
   (set (match_dup 0) (match_dup 2))]
  "")

(define_expand "movdi"
  [(set (match_operand:DI 0 "nonimmediate_operand" "")
	(match_operand:DI 1 "general_operand" ""))]
  ""
  "{
     if ((CONST_INT_P (operands[1])
          || GET_CODE (operands[1]) == CONST_DOUBLE)
         && MEM_P (operands[0])
         && can_create_pseudo_p())
       operands[1] = force_reg (DImode, operands[1]);
    }
  "
)

(define_insn "movdi_internal"
  [(set (match_operand:DI 0 "nonimmediate_operand" "=r,r,m,r,m")
	(match_operand:DI 1 "ubicom32_move_operand" "r,m,r,i,i"))]
  ""
  "@
   #
   #
   #
   #
   #")

(define_split
  [(set (match_operand:DI 0 "register_operand" "")
	(match_operand:DI 1 "register_operand" ""))]
  "reload_completed"
  [(set (match_dup 2) (match_dup 3))
   (set (match_dup 4) (match_dup 5))]
  "{
     if (REGNO (operands[0]) < REGNO (operands[1]))
       {
         operands[2] = gen_highpart (SImode, operands[0]);
         operands[3] = gen_highpart (SImode, operands[1]);
         operands[4] = gen_lowpart (SImode, operands[0]);
         operands[5] = gen_lowpart (SImode, operands[1]);
       }
     else
       {
         operands[2] = gen_lowpart (SImode, operands[0]);
         operands[3] = gen_lowpart (SImode, operands[1]);
         operands[4] = gen_highpart (SImode, operands[0]);
         operands[5] = gen_highpart (SImode, operands[1]);
       }
   }")

(define_split
  [(set (match_operand:DI 0 "register_operand" "")
	(match_operand:DI 1 "memory_operand" ""))]
  "reload_completed"
  [(set (match_dup 2) (match_dup 3))
   (set (match_dup 4) (match_dup 5))]
  "{
     operands[2] = gen_highpart (SImode, operands[0]);
     operands[3] = gen_highpart (SImode, operands[1]);
     operands[4] = gen_lowpart (SImode, operands[0]);
     operands[5] = gen_lowpart (SImode, operands[1]);
     if (reg_mentioned_p (operands[2], operands[3]))
       {
         rtx tem;
         tem = operands[4];
         operands[4] = operands[2];
         operands[2] = tem;
         tem = operands[5];
         operands[5] = operands[3];
         operands[3] = tem;
       }
   }")

(define_split
  [(set (match_operand:DI 0 "memory_operand" "")
	(match_operand:DI 1 "register_operand" ""))]
  "reload_completed"
  [(set (match_dup 2) (match_dup 3))
   (set (match_dup 4) (match_dup 5))]
  "{
     operands[2] = gen_highpart (SImode, operands[0]);
     operands[3] = gen_highpart (SImode, operands[1]);
     operands[4] = gen_lowpart (SImode, operands[0]);
     operands[5] = gen_lowpart (SImode, operands[1]);
   }")

(define_split
  [(set (match_operand:DI 0 "register_operand" "")
	(match_operand:DI 1 "immediate_operand" ""))]
  "reload_completed"
  [(set (match_dup 2) (match_dup 3))
   (set (match_dup 4) (match_dup 5))]
  "{
     operands[2] = gen_highpart (SImode, operands[0]);
     operands[4] = gen_lowpart (SImode, operands[0]);
     operands[3] = gen_highpart_mode (SImode, DImode, operands[1]);
     operands[5] = gen_lowpart (SImode, operands[1]);
   }")

(define_split
  [(set (match_operand:DI 0 "memory_operand" "")
	(match_operand:DI 1 "immediate_operand" ""))]
  "reload_completed"
  [(set (match_dup 2) (match_dup 3))
   (set (match_dup 4) (match_dup 5))]
  "{
     operands[2] = gen_highpart (SImode, operands[0]);
     operands[4] = gen_lowpart (SImode, operands[0]);
     operands[3] = gen_highpart_mode (SImode, DImode, operands[1]);
     operands[5] = gen_lowpart (SImode, operands[1]);
   }")

(define_insn "movsf"
  [(set (match_operand:SF 0 "nonimmediate_operand"  "=!d,*rm")
	(match_operand:SF 1 "ubicom32_move_operand" "rmF,rmF"))]
  ""
  "*
  {
    if (GET_CODE (operands[1]) == CONST_DOUBLE)
      {
	HOST_WIDE_INT val;
	REAL_VALUE_TYPE rv;

	REAL_VALUE_FROM_CONST_DOUBLE (rv, operands[1]);
	REAL_VALUE_TO_TARGET_SINGLE (rv, val);

	ubicom32_emit_move_const_int (operands[0], GEN_INT (val));
	return \"\";
      }

    return \"move.4\\t%0, %1\";
  }")

(define_insn "zero_extendqihi2"
  [(set (match_operand:HI 0 "ubicom32_data_register_operand"	   "=d")
	(zero_extend:HI (match_operand:QI 1 "nonimmediate_operand" "rm")))]
  ""
  "move.1\\t%0, %1")

(define_insn "zero_extendqisi2"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	   "=d")
	(zero_extend:SI (match_operand:QI 1 "nonimmediate_operand" "rm")))]
  ""
  "move.1\\t%0, %1")

(define_insn "zero_extendhisi2"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	   "=d")
	(zero_extend:SI (match_operand:HI 1 "nonimmediate_operand" "rm")))]
  ""
  "move.2\\t%0, %1")

(define_insn_and_split "zero_extendsidi2"
  [(set (match_operand:DI 0 "nonimmediate_operand"		  "=rm")
	(zero_extend:DI (match_operand:SI 1 "nonimmediate_operand" "rm")))]
  ""
  "#"
  "reload_completed"
  [(set (match_dup 0)
	(match_dup 1))
   (set (match_dup 2)
	(const_int 0))]
  "
  {
    operands[2] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
  }")

(define_insn "extendqihi2"
  [(set (match_operand:HI 0 "ubicom32_data_register_operand"	   "=d")
	(sign_extend:HI (match_operand:QI 1 "nonimmediate_operand" "rm")))]
  ""
  "ext.1\\t%0, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "extendqisi2"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	   "=d")
	(sign_extend:SI (match_operand:QI 1 "nonimmediate_operand" "rm")))]
  ""
  "ext.1\\t%0, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "extendhisi2"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	   "=d")
	(sign_extend:SI (match_operand:HI 1 "nonimmediate_operand" "rm")))]
  ""
  "ext.2\\t%0, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "cmpqi"
  [(set (cc0)
	(compare (match_operand:QI 0 "ubicom32_arith_operand" "rmI,  d")
		 (match_operand:QI 1 "ubicom32_arith_operand"   "d,rmI")))]
  "(ubicom32_v4)"
  "*{
      rtx x, cc_user;

      if (which_alternative == 0)
        {
	  if (ubicom32_can_remove_this_compare_insn_p (insn))
	    return \"; removed compare\";

          return \"sub.1\\t#0, %0, %1\";
	}

      cc_user = next_cc0_user (insn);
      if (cc_user)
        {
          x = single_set (cc_user);
          if (!x)
            abort ();
          x = SET_SRC (x);
          if (GET_CODE (x) == IF_THEN_ELSE)
	    {
              x = XEXP (x, 0);
              PUT_CODE (x, swap_condition (GET_CODE (x)));
            }
        }

      if (ubicom32_can_remove_this_compare_insn_p (insn))
        return \"; removed compare\";

      return \"sub.1\\t#0, %1, %0\";
    }"
  [(set_attr "cc" "compare,compare")])

(define_expand "cmphi"
  [(set (cc0)
	(compare (match_operand:HI 0 "ubicom32_arith_operand" "")
		 (match_operand:HI 1 "ubicom32_compare_operand" "")))]
  ""
  "{
     do {
       /* Is this a cmpi?  */
       if (CONST_INT_P (operands[1]))
	 break;

       /* Must be a sub.2 - if necessary copy an operand into a reg.  */
       if (! ubicom32_data_register_operand (operands[0], HImode)
	   && ! ubicom32_data_register_operand (operands[1], HImode))
         operands[1] = force_reg (HImode, operands[1]);
     } while (0);
   }")

(define_insn "cmphi_cmpi"
  [(set (cc0)
	(compare (match_operand:HI 0 "nonimmediate_operand" "rm")
		 (match_operand 1 "const_int_operand" "N")))]
  ""
  "*{
    if (ubicom32_can_remove_this_compare_insn_p (insn))
      return \"; removed compare\";

    return \"cmpi\\t%0, %1\";
    }"
  [(set_attr "cc" "compare")])

(define_insn "cmphi_sub2"
  [(set (cc0)
	(compare (match_operand:HI 0 "ubicom32_arith_operand" "rmI,  d")
		 (match_operand:HI 1 "ubicom32_arith_operand"   "d,rmI")))]
  ""
  "*{
      rtx x, cc_user;

      if (which_alternative == 0)
        {
	  if (ubicom32_can_remove_this_compare_insn_p (insn))
	    return \"; removed compare\";

          return \"sub.2\\t#0, %0, %1\";
	}

      cc_user = next_cc0_user (insn);
      if (cc_user)
        {
          x = single_set (cc_user);
          if (!x)
            abort ();
          x = SET_SRC (x);
          if (GET_CODE (x) == IF_THEN_ELSE)
	    {
              x = XEXP (x, 0);
              PUT_CODE (x, swap_condition (GET_CODE (x)));
            }
        }

      if (ubicom32_can_remove_this_compare_insn_p (insn))
        return \"; removed compare\";

      return \"sub.2\\t#0, %1, %0\";
    }"
  [(set_attr "cc" "compare,compare")])

(define_expand "cmpsi"
  [(set (cc0)
	(compare (match_operand:SI 0 "ubicom32_arith_operand" "")
		 (match_operand:SI 1 "ubicom32_compare_operand" "")))]
  ""
  "{
     do {
       /* Is this a cmpi?  We can't take a memory address as cmpi takes
          16-bit operands.  */
       if (register_operand (operands[0], SImode)
	   && CONST_INT_P (operands[1])
	   && satisfies_constraint_N (operands[1]))
	 break;

       /* Must be a sub.4 - if necessary copy an operand into a reg.  */
       if ((! ubicom32_data_register_operand (operands[0], SImode)
	    && ! ubicom32_data_register_operand (operands[1], SImode))
           || (CONST_INT_P (operands[1])
	       && ! (satisfies_constraint_N (operands[1]))))
         operands[1] = force_reg (SImode, operands[1]);
     } while (0);
   }")

(define_insn "cmpsi_cmpi"
  [(set (cc0)
	(compare (match_operand:SI 0 "register_operand" "r")
		 (match_operand 1 "const_int_operand"   "N")))]
  "(satisfies_constraint_N (operands[1]))"
  "*{
    if (ubicom32_can_remove_this_compare_insn_p (insn))
      return \"; removed compare\";

    return \"cmpi\\t%0, %1\";
    }"
  [(set_attr "cc" "compare")])

(define_insn "cmpsi_sub4"
  [(set (cc0)
	(compare (match_operand:SI 0 "ubicom32_arith_operand" "rmI,  d")
		 (match_operand:SI 1 "ubicom32_arith_operand"   "d,rmI")))]
  ""
  "*{
      rtx x, cc_user;

      if (which_alternative == 0)
        {
	  if (ubicom32_can_remove_this_compare_insn_p (insn))
	    return \"; removed compare\";

	  return \"sub.4\\t#0, %0, %1\";
	}

      cc_user = next_cc0_user (insn);
      if (cc_user)
        {
          x = single_set (cc_user);
          if (!x)
            abort ();
          x = SET_SRC (x);
          if (GET_CODE (x) == IF_THEN_ELSE)
	    {
              x = XEXP (x, 0);
              PUT_CODE (x, swap_condition (GET_CODE (x)));
            }
        }

      if (ubicom32_can_remove_this_compare_insn_p (insn))
        return \"; removed compare\";

      return \"sub.4\\t#0, %1, %0\";
    }"
  [(set_attr "cc" "compare,compare")])

(define_insn "cmpdi"
  [(set (cc0)
	(compare (match_operand:DI 0 "ubicom32_arith_operand" "rmI,  d")
		 (match_operand:DI 1 "ubicom32_arith_operand"   "d,rmI")))]
  ""
  "*{
      rtx x, cc_user;

      operands[2] = gen_highpart_mode (SImode, DImode, operands[0]);
      operands[0] = gen_lowpart (SImode, operands[0]);
      operands[3] = gen_highpart_mode (SImode, DImode, operands[1]);
      operands[1] = gen_lowpart (SImode, operands[1]);

      if (which_alternative == 0)
        {
	  if (ubicom32_can_remove_this_compare_insn_p (insn))
	    return \"; removed compare\";

          return \"sub.4\\t#0, %0, %1\;subc\\t#0, %2, %3\";
	}

      cc_user = next_cc0_user (insn);
      if (cc_user)
        {
          x = single_set (cc_user);
          if (!x)
            abort ();
          x = SET_SRC (x);
          if (GET_CODE (x) == IF_THEN_ELSE)
	    {
              x = XEXP (x, 0);
              PUT_CODE (x, swap_condition (GET_CODE (x)));
            }
        }

      if (ubicom32_can_remove_this_compare_insn_p (insn))
        return \"; removed compare\";

      return \"sub.4\\t#0, %1, %0\;subc\\t#0, %3, %2\";
    }"
  [(set_attr "cc" "compare,compare")])

(define_insn "btstsi"
  [(set (cc0)
	(zero_extract:SI
	  (match_operand:SI 0 "nonimmediate_operand" "rm")
	  (const_int 1)
	  (match_operand 1 "const_int_operand" "n")))]
  ""
  "btst\\t%0, %1"
  [(set_attr "cc" "set_z")])

; Move and compare pattern matched in the machine dependent reorg as
; a peephole optimization.
;
(define_insn "movsi_and_cmpsi_const_int_0_2"
  [(set (cc0)
	(ne:SI (match_operand:SI 0 "ubicom32_data_register_operand" "d")
	       (const_int 0)))
   (set (match_operand:SI 1 "nonimmediate_operand"		 "=rm")
   	(match_dup 0))]
  ""
  "add.4\\t%1, #0, %0")

(define_insn "addqi3"
  [(set (match_operand:QI 0 "nonimmediate_operand"		      "=rm")
	(plus:QI (match_operand:QI 1 "ubicom32_data_register_operand"  "%d")
		 (match_operand:QI 2 "ubicom32_arith_operand"	      "rmI")))]
  "(ubicom32_v4)"
  "add.1\\t%0, %2, %1"
  [(set_attr "cc" "compare")])

(define_insn "addhi3"
  [(set (match_operand:HI 0 "nonimmediate_operand"		     "=rm")
	(plus:HI (match_operand:HI 1 "ubicom32_data_register_operand" "%d")
		 (match_operand:HI 2 "ubicom32_arith_operand"	     "rmI")))]
  ""
  "add.2\\t%0, %2, %1"
  [(set_attr "cc" "compare")])

(define_insn_and_split "addsi3"
  [(set (match_operand:SI 0 "nonimmediate_operand"	   "=rm,rm,rm,rm,rm, rm,rm,rm,rm")
	(plus:SI (match_operand:SI 1 "register_operand"	     "a, a, a, a, a,  d, r, r, r")
		 (match_operand:SI 2 "ubicom32_move_operand" "L, K, J, P, d,rmI, n, d,rm")))]
  ""
  "@
   lea.4\\t%0, %E2(%1)
   lea.2\\t%0, %E2(%1)
   lea.1\\t%0, %E2(%1)
   pdec\\t%0, %n2(%1)
   lea.1\\t%0, (%1,%2)
   add.4\\t%0, %2, %1
   #
   add.4\\t%0, %1, %2
   #"
  "(ubicom32_reorg_completed
    && ((MEM_P (operands[2])
         && ! ubicom32_data_register_operand (operands[1], SImode))
	|| (REG_P (operands[2])
	    && ! ubicom32_data_register_operand (operands[2], SImode)
	    && ! ubicom32_data_register_operand (operands[1], SImode))
        || (CONST_INT_P (operands[2])
	    && ((ubicom32_address_register_operand (operands[1], SImode)
	        && ! satisfies_constraint_L (operands[2])
	        && ! satisfies_constraint_K (operands[2])
	        && ! satisfies_constraint_J (operands[2])
	        && ! satisfies_constraint_P (operands[2]))
	       || (ubicom32_data_register_operand (operands[1], SImode)
	           && ! satisfies_constraint_I (operands[2]))
	       || (! ubicom32_data_register_operand (operands[1], SImode)
	           && ! ubicom32_address_register_operand (operands[1], SImode))))))"
  [(set (reg:SI AUX_DATA_REGNO)
  	(match_dup 2))
   (set (match_dup 0)
	(plus:SI (reg:SI AUX_DATA_REGNO)
		 (match_dup 1)))]
  ""
  [(set_attr "cc" "none,none,none,none,none,compare,none,compare,none")])

;(define_insn "addsi3_addr"
;  [(set (match_operand:SI 0 "nonimmediate_operand"	       "=rm,rm,rm,rm,rm")
;	(plus:SI (match_operand:SI 1 "ubicom32_address_register_operand" "%a, a, a, a, a")
;		 (match_operand:SI 2 "lea_operand"		 "L, K, J, P, d")))]
;  ""
;  "@
;   lea.4\\t%0, %E2(%1)
;   lea.2\\t%0, %E2(%1)
;   lea.1\\t%0, %E2(%1)
;   pdec\\t%0, %n2(%1)
;   lea.1\\t%0, (%1,%2)"
;  [(set_attr "cc" "none,none,none,none,none")])

;(define_insn "addsi3"
;  [(set (match_operand:SI 0 "nonimmediate_operand" "=rm")
;	(plus:SI (match_operand:SI 1 "ubicom32_arith_operand" "%rmI")
;		 (match_operand:SI 2 "ubicom32_data_register_operand" "d")))]
;  ""
;  "@
;   add.4\\t%0, %1, %2"
;  [(set_attr "cc" "compare")])

; Add and compare pattern.
;
(define_insn "addsi3_and_cmpsi_const_int_0_1"
  [(set (cc0)
   	(compare (plus:SI (match_operand:SI 0 "ubicom32_data_register_operand" "d")
			  (match_operand:SI 1 "ubicom32_arith_operand"	     "rmI"))
		 (const_int 0)))]
  ""
  "add.4\\t%0, %2, %1"
  [(set_attr "cc" "compare")])

(define_insn "addsi3_and_cmpsi_const_int_0_2"
  [(set (cc0)
   	(compare (plus:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
			  (match_operand:SI 2 "ubicom32_arith_operand"	     "rmI"))
		 (const_int 0)))
   (set (match_operand:SI 0 "nonimmediate_operand"		       "=rm")
   	(plus:SI (match_dup 1)
		 (match_dup 2)))]
  ""
  "add.4\\t%0, %2, %1"
  [(set_attr "cc" "compare")])

; We construct a 64-bit add from 32-bit operations.  Note that we use the
; & constraint to prevent overlapping registers being allocated.  We do
; allow identical registers though as that won't break anything.
;
(define_insn "adddi3"
  [(set (match_operand:DI          0 "nonimmediate_operand"  "=&rm")
	(plus:DI (match_operand:DI 1 "register_operand"        "%d")
		 (match_operand:DI 2 "ubicom32_move_operand" "rmI0")))]
  ""
  "*{
      operands[3] = gen_highpart (SImode, operands[0]);
      operands[0] = gen_lowpart (SImode, operands[0]);
      operands[4] = gen_highpart (SImode, operands[1]);
      operands[1] = gen_lowpart (SImode, operands[1]);
      operands[5] = gen_highpart_mode (SImode, DImode, operands[2]);
      operands[2] = gen_lowpart (SImode, operands[2]);

      return \"add.4\\t%0, %2, %1\;addc\\t%3, %5, %4\";
    }"
  [(set_attr "cc" "clobber")])

(define_insn "subqi3"
  [(set (match_operand:QI 0 "nonimmediate_operand"		     "=rm")
	(minus:QI (match_operand:QI 1 "ubicom32_arith_operand"	     "rmI")
		  (match_operand:QI 2 "ubicom32_data_register_operand" "d")))]
  "(ubicom32_v4)"
  "sub.1\\t%0, %1, %2"
  [(set_attr "cc" "compare")])

(define_insn "subhi3"
  [(set (match_operand:HI 0 "nonimmediate_operand"		     "=rm")
	(minus:HI (match_operand:HI 1 "ubicom32_arith_operand"	     "rmI")
		  (match_operand:HI 2 "ubicom32_data_register_operand" "d")))]
  ""
  "sub.2\\t%0, %1, %2"
  [(set_attr "cc" "compare")])

(define_insn "subsi3"
  [(set (match_operand:SI 0 "nonimmediate_operand"		     "=rm")
	(minus:SI (match_operand:SI 1 "ubicom32_arith_operand"	     "rmI")
		  (match_operand:SI 2 "ubicom32_data_register_operand" "d")))]
  ""
  "sub.4\\t%0, %1, %2"
  [(set_attr "cc" "compare")])

; We construct a 64-bit add from 32-bit operations.  Note that we use the
; & constraint to prevent overlapping registers being allocated.  We do
; allow identical registers though as that won't break anything.
;
(define_insn "subdi3"
  [(set (match_operand:DI           0 "nonimmediate_operand"	    "=&rm,&rm, &d")
	(minus:DI (match_operand:DI 1 "ubicom32_arith_operand"	     "rmI,  0,rmI")
		  (match_operand:DI 2 "ubicom32_data_register_operand" "d,  d,  0")))]
  ""
  "*{
      operands[3] = gen_highpart (SImode, operands[0]);
      operands[0] = gen_lowpart (SImode, operands[0]);
      operands[4] = gen_highpart_mode (SImode, DImode, operands[1]);
      operands[1] = gen_lowpart (SImode, operands[1]);
      operands[5] = gen_highpart (SImode, operands[2]);
      operands[2] = gen_lowpart (SImode, operands[2]);

      return \"sub.4\\t%0, %1, %2\;subc\\t%3, %4, %5\";
    }"
  [(set_attr "cc" "clobber")])

(define_insn "negqi2"
  [(set (match_operand:QI 0 "nonimmediate_operand"		   "=rm")
	(neg:QI (match_operand:QI 1 "ubicom32_data_register_operand" "d")))]
  "(ubicom32_v4)"
  "sub.1\\t%0, #0, %1"
  [(set_attr "cc" "compare")])

(define_insn "neghi2"
  [(set (match_operand:HI 0 "nonimmediate_operand"		   "=rm")
	(neg:HI (match_operand:HI 1 "ubicom32_data_register_operand" "d")))]
  ""
  "sub.2\\t%0, #0, %1"
  [(set_attr "cc" "compare")])

(define_insn "negsi2"
  [(set (match_operand:SI 0 "nonimmediate_operand"		   "=rm")
	(neg:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")))]
  ""
  "sub.4\\t%0, #0, %1"
  [(set_attr "cc" "compare")])

(define_insn_and_split "negdi2"
  [(set (match_operand:DI 0 "nonimmediate_operand"		  "=&rm")
	(neg:DI (match_operand:DI 1 "ubicom32_data_register_operand" "d")))]
  ""
  "#"
  "reload_completed"
  [(set (match_dup 0)
	(minus:DI (const_int 0)
		  (match_dup 1)))]
  "")

(define_insn "umulhisi3"
  [(set (match_operand:SI 0 "ubicom32_acc_lo_register_operand"		       "=l")
	(mult:SI
	  (zero_extend:SI (match_operand:HI 1 "ubicom32_data_register_operand" "%d"))
	  (zero_extend:SI (match_operand:HI 2 "nonimmediate_operand"	       "rm"))))
   (clobber (reg:HI ACC0_HI_REGNO))]
  ""
  "mulu\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "mulhisi3"
  [(set (match_operand:SI 0 "ubicom32_acc_lo_register_operand"		       "=l")
	(mult:SI
	  (sign_extend:SI (match_operand:HI 1 "ubicom32_data_register_operand" "%d"))
	  (sign_extend:SI (match_operand:HI 2 "nonimmediate_operand"	       "rm"))))
   (clobber (reg:HI ACC0_HI_REGNO))]
  ""
  "muls\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "mulsi3"
  [(set (match_operand:SI 0 "ubicom32_acc_hi_register_operand" "")
	(mult:SI (match_operand:SI 1 "ubicom32_arith_operand" "")
		 (match_operand:SI 2 "ubicom32_arith_operand" "")))]
  ""
  "
  {
    if (ubicom32_emit_mult_sequence (operands))
      DONE;
  }")

(define_insn "umulsidi3"
  [(set (match_operand:DI 0 "ubicom32_acc_hi_register_operand"		       "=h")
	(mult:DI
	  (zero_extend:DI (match_operand:SI 1 "ubicom32_data_register_operand" "%d"))
	  (zero_extend:DI (match_operand:SI 2 "nonimmediate_operand"	       "rm"))))]
  "(ubicom32_v4)"
  "mulu.4\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "umulsidi3_const"
  [(set (match_operand:DI 0 "ubicom32_acc_hi_register_operand"		       "=h")
	(mult:DI
	  (zero_extend:DI (match_operand:SI 1 "ubicom32_data_register_operand" "%d"))
	  (match_operand 2 "const_int_operand"					"I")))]
  "(ubicom32_v4 && satisfies_constraint_I (operands[2]))"
  "mulu.4\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "mulsidi3"
  [(set (match_operand:DI 0 "ubicom32_acc_hi_register_operand"		       "=h")
	(mult:DI
	  (sign_extend:DI (match_operand:SI 1 "ubicom32_data_register_operand" "%d"))
	  (sign_extend:DI (match_operand:SI 2 "nonimmediate_operand"	       "rm"))))]
  "(ubicom32_v4)"
  "muls.4\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "mulsidi3_const"
  [(set (match_operand:DI 0 "ubicom32_acc_hi_register_operand"		       "=h")
	(mult:DI
	  (sign_extend:DI (match_operand:SI 1 "ubicom32_data_register_operand" "%d"))
	  (match_operand 2 "const_int_operand"					"I")))]
  "(ubicom32_v4 && satisfies_constraint_I (operands[2]))"
  "muls.4\\t%A0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "andqi3"
  [(set (match_operand:QI 0 "nonimmediate_operand" "")
	(and:QI (match_operand:QI 1 "register_operand" "")
		(match_operand:QI 2 "ubicom32_arith_operand" "")))]
  "(ubicom32_v4)"
  "
  do {
    /* Is this a bclr?  */
    if (CONST_INT_P (operands[2])
        && exact_log2 (~INTVAL (operands[2])) != -1)
      break;

    /* Must be an and.1  */
    if (!ubicom32_data_register_operand (operands[1], QImode))
      operands[1] = copy_to_mode_reg (QImode, operands[1]);
  } while (0);
  ")

(define_insn "andqi3_bclr"
  [(set (match_operand:QI 0 "register_operand"        "=r")
  	(and:QI (match_operand:QI 1 "register_operand" "r")
		(match_operand 2 "const_int_operand"   "n")))]
  "(exact_log2 (~INTVAL (operands[2])) != -1)"
  "bclr\\t%0, %1, #%D2"
  [(set_attr "cc" "set_z")])

(define_insn "andqi3_and1"
  [(set (match_operand:QI 0 "nonimmediate_operand"		   "=rm")
	(and:QI (match_operand:QI 1 "ubicom32_data_register_operand" "d")
		(match_operand:QI 2 "ubicom32_arith_operand"	   "rmI")))]
  "(ubicom32_v4)"
  "and.1\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "andhi3"
  [(set (match_operand:HI 0 "nonimmediate_operand" "")
	(and:HI (match_operand:HI 1 "register_operand" "")
		(match_operand:HI 2 "ubicom32_and_or_hi3_operand" "")))]
  ""
  "
  do {
    /* Is this a bfextu?  */
    if (ubicom32_data_register_operand (operands[0], HImode)
        && CONST_INT_P (operands[2])
        && exact_log2 (INTVAL (operands[2]) + 1) != -1)
      break;

    /* Is this a bclr?  */
    if (register_operand (operands[0], HImode)
	&& CONST_INT_P (operands[2])
        && exact_log2 (~INTVAL (operands[2])) != -1)
      break;

    /* Must be an and.2  */
    if (!ubicom32_data_register_operand (operands[1], HImode))
      operands[1] = copy_to_mode_reg (HImode, operands[1]);

    if (!ubicom32_arith_operand (operands[2], HImode))
      operands[2] = copy_to_mode_reg (HImode, operands[2]);
  } while (0);
  ")

(define_insn "andhi3_bfextu"
  [(set (match_operand:HI 0 "ubicom32_data_register_operand" "=d")
  	(and:HI (match_operand:HI 1 "register_operand"	      "r")
		(match_operand:HI 2 "const_int_operand"	      "O")))]
  "(satisfies_constraint_O (operands[2]))"
  "*{
      operands[3] = GEN_INT (exact_log2 (INTVAL (operands[2]) + 1));

      return \"bfextu\\t%0, %1, %3\";
  }")

(define_insn "andhi3_bclr"
  [(set (match_operand:HI 0 "register_operand"        "=r")
  	(and:HI (match_operand:HI 1 "register_operand" "r")
		(match_operand 2 "const_int_operand"   "n")))]
  "(exact_log2 (~INTVAL (operands[2])) != -1)"
  "bclr\\t%0, %1, #%D2"
  [(set_attr "cc" "set_z")])

(define_insn "andhi3_and2"
  [(set (match_operand:HI 0 "nonimmediate_operand"		   "=rm")
	(and:HI (match_operand:HI 1 "ubicom32_data_register_operand" "d")
		(match_operand:HI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "and.2\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "andsi3"
  [(set (match_operand:SI 0 "nonimmediate_operand" "")
	(and:SI (match_operand:SI 1 "nonimmediate_operand" "")
		(match_operand:SI 2 "ubicom32_and_or_si3_operand" "")))]
  ""
  "
  do {
    /* Is this a bfextu?  */
    if (ubicom32_data_register_operand (operands[0], SImode)
	&& CONST_INT_P (operands[2])
        && exact_log2 (INTVAL (operands[2]) + 1) != -1)
      break;

    /* Is this a bclr?  */
    if (CONST_INT_P (operands[2])
        && exact_log2 (~INTVAL (operands[2])) != -1)
      break;

    /* Must be an and.4  */
    if (!ubicom32_data_register_operand (operands[1], SImode))
      operands[1] = copy_to_mode_reg (SImode, operands[1]);

    if (!ubicom32_arith_operand (operands[2], SImode))
      operands[2] = copy_to_mode_reg (SImode, operands[2]);
  } while (0);
  ")

(define_insn "andsi3_bfextu"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand" "=d")
  	(and:SI (match_operand:SI 1 "nonimmediate_operand"   "rm")
		(match_operand:SI 2 "const_int_operand"	      "O")))]
  "(satisfies_constraint_O (operands[2]))"
  "*{
      operands[3] = GEN_INT (exact_log2 (INTVAL (operands[2]) + 1));

      return \"bfextu\\t%0, %1, %3\";
  }")

(define_insn "andsi3_bclr"
  [(set (match_operand:SI 0 "nonimmediate_operand"	  "=rm")
  	(and:SI (match_operand:SI 1 "nonimmediate_operand" "rm")
		(match_operand:SI 2 "const_int_operand"     "n")))]
  "(exact_log2 (~INTVAL (operands[2])) != -1)"
  "bclr\\t%0, %1, #%D2"
  [(set_attr "cc" "set_z")])

(define_insn "andsi3_and4"
  [(set (match_operand:SI 0 "nonimmediate_operand"		   "=rm")
	(and:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		(match_operand:SI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "and.4\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "andsi_and_cmpsi_const_int_0_1"
  [(set (cc0)
	(ne:SI (and:SI (match_operand:SI 0 "ubicom32_data_register_operand" "d")
		       (match_operand:SI 1 "ubicom32_arith_operand"	  "rmI"))
	       (const_int 0)))]
  ""
  "and.4\\t#0, %1, %0")

; XXX - do this via MDR?
(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
  	(and:SI (match_operand:SI 1 "ubicom32_data_register_operand" "")
		(match_operand:SI 2 "ubicom32_arith_operand" "")))
   (set (cc0)
	(match_dup 0))]
  "(peep2_reg_dead_p (2, operands[0])
    && (CONST_INT_P (operands[2])
        && exact_log2 (INTVAL (operands[2])) == -1))"
  [(set (cc0)
	(ne:SI (and:SI (match_dup 1)
		       (match_dup 2))
	       (const_int 0)))]
  "")

(define_insn "andsi_and_cmpsi_const_int_0_2"
  [(set (cc0)
	(ne:SI (and:SI (match_operand:SI 0 "ubicom32_data_register_operand" "d")
		       (match_operand:SI 1 "ubicom32_arith_operand"	  "rmI"))
	       (const_int 0)))
   (set (match_operand:SI 2 "nonimmediate_operand"               "=rm")
   	(and:SI (match_dup 0)
		(match_dup 1)))]
  ""
  "and.4\\t%2, %1, %0")

(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
  	(and:SI (match_operand:SI 1 "ubicom32_data_register_operand" "")
		(match_operand:SI 2 "ubicom32_arith_operand" "")))
   (set (cc0)
	(match_dup 0))]
  "(! peep2_reg_dead_p (2, operands[0]))"
  [(parallel [(set (cc0)
		   (ne:SI (and:SI (match_dup 1)
		   		  (match_dup 2))
			  (const_int 0)))
	      (set (match_dup 0)
		   (and:SI (match_dup 1)
			   (match_dup 2)))])]
  "")

(define_insn_and_split "anddi3"
  [(set (match_operand:DI 0 "nonimmediate_operand"		   "=&rm")
	(and:DI (match_operand:DI 1 "ubicom32_data_register_operand" "%d")
		(match_operand:DI 2 "ubicom32_arith_operand"	   "rmI0")))]
  ""
  "#"
  "reload_completed"
  [(set (match_dup 0)
	(and:SI (match_dup 1)
		(match_dup 2)))
   (set (match_dup 3)
	(and:SI (match_dup 4)
		(match_dup 5)))]
  "
  {
    operands[3] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
    operands[4] = gen_highpart (SImode, operands[1]);
    operands[1] = gen_lowpart (SImode, operands[1]);
    operands[5] = gen_highpart_mode (SImode, DImode, operands[2]);
    operands[2] = gen_lowpart (SImode, operands[2]);
  }")

(define_expand "iorqi3"
  [(set (match_operand:QI 0 "nonimmediate_operand" "")
	(ior:QI (match_operand:QI 1 "register_operand" "")
		(match_operand:QI 2 "ubicom32_arith_operand" "")))]
  "(ubicom32_v4)"
  "
  do {
    /* Is this a bset?  */
    if (CONST_INT_P (operands[2])
        && exact_log2 (~INTVAL (operands[2])) != -1)
      break;

    /* Must be an or.1  */
    if (!ubicom32_data_register_operand (operands[1], QImode))
      operands[1] = copy_to_mode_reg (QImode, operands[1]);
  } while (0);
  ")

(define_insn "iorqi3_bset"
  [(set (match_operand:QI 0 "register_operand"        "=r")
  	(ior:QI (match_operand:QI 1 "register_operand" "r")
		(match_operand 2 "const_int_operand"   "n")))]
  "(exact_log2 (INTVAL (operands[2])) != -1)"
  "bset\\t%0, %1, #%d2"
  [(set_attr "cc" "set_z")])

(define_insn "iorqi3_or1"
  [(set (match_operand:QI 0 "nonimmediate_operand"		   "=rm")
	(ior:QI (match_operand:QI 1 "ubicom32_data_register_operand" "d")
		(match_operand:QI 2 "ubicom32_arith_operand"	   "rmI")))]
  "(ubicom32_v4)"
  "or.1\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "iorhi3"
  [(set (match_operand:HI 0 "nonimmediate_operand" "")
	(ior:HI (match_operand:HI 1 "register_operand" "")
		(match_operand:HI 2 "ubicom32_arith_operand" "")))]
  ""
  "
  do {
    /* Is this a bset?  */
    if (CONST_INT_P (operands[2])
        && exact_log2 (INTVAL (operands[2])) != -1)
      break;

    /* Must be an or.2  */
    if (!ubicom32_data_register_operand (operands[1], HImode))
      operands[1] = copy_to_mode_reg (HImode, operands[1]);

    if (!ubicom32_arith_operand (operands[2], HImode))
      operands[2] = copy_to_mode_reg (HImode, operands[2]);
  } while (0);
  ")

(define_insn "iorhi3_bset"
  [(set (match_operand:HI 0 "register_operand"        "=r")
  	(ior:HI (match_operand:HI 1 "register_operand" "r")
		(match_operand 2 "const_int_operand"   "n")))]
  "(exact_log2 (INTVAL (operands[2])) != -1)"
  "bset\\t%0, %1, #%d2"
  [(set_attr "cc" "set_z")])

(define_insn "iorhi3_or2"
  [(set (match_operand:HI 0 "nonimmediate_operand"		   "=rm")
	(ior:HI (match_operand:HI 1 "ubicom32_data_register_operand" "d")
		(match_operand:HI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "or.2\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_expand "iorsi3"
  [(set (match_operand:SI 0 "nonimmediate_operand" "")
	(ior:SI (match_operand:SI 1 "nonimmediate_operand" "")
		(match_operand:SI 2 "ubicom32_and_or_si3_operand" "")))]
  ""
  "
  do {
    /* Is this a bset?  */
    if (CONST_INT_P (operands[2])
        && exact_log2 (INTVAL (operands[2])) != -1)
      break;

    /* Must be an or.4  */
    if (!ubicom32_data_register_operand (operands[1], SImode))
      operands[1] = copy_to_mode_reg (SImode, operands[1]);

    if (!ubicom32_arith_operand (operands[2], SImode))
      operands[2] = copy_to_mode_reg (SImode, operands[2]);
  } while (0);
  ")

(define_insn "iorsi3_bset"
  [(set (match_operand:SI 0 "nonimmediate_operand"        "=rm")
  	(ior:SI (match_operand:SI 1 "nonimmediate_operand" "rm")
		(match_operand 2 "const_int_operand"        "n")))]
  "(exact_log2 (INTVAL (operands[2])) != -1)"
  "bset\\t%0, %1, #%d2"
  [(set_attr "cc" "set_z")])

(define_insn "iorsi3_or4"
  [(set (match_operand:SI 0 "nonimmediate_operand"		   "=rm")
	(ior:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		(match_operand:SI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "or.4\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn_and_split "iordi3"
  [(set (match_operand:DI 0 "nonimmediate_operand"		   "=&rm")
	(ior:DI (match_operand:DI 1 "ubicom32_data_register_operand" "%d")
		(match_operand:DI 2 "ubicom32_arith_operand"	   "rmI0")))]
  ""
  "#"
  "reload_completed"
  [(set (match_dup 0)
	(ior:SI (match_dup 1)
		(match_dup 2)))
   (set (match_dup 3)
	(ior:SI (match_dup 4)
		(match_dup 5)))]
  "
  {
    operands[3] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
    operands[4] = gen_highpart (SImode, operands[1]);
    operands[1] = gen_lowpart (SImode, operands[1]);
    operands[5] = gen_highpart_mode (SImode, DImode, operands[2]);
    operands[2] = gen_lowpart (SImode, operands[2]);
  }")

(define_insn "xorqi3"
  [(set (match_operand:QI 0 "nonimmediate_operand"		   "=rm")
	(xor:QI (match_operand:QI 1 "ubicom32_data_register_operand" "d")
		(match_operand:QI 2 "ubicom32_arith_operand"	   "rmI")))]
  "(ubicom32_v4)"
  "xor.1\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "xorhi3"
  [(set (match_operand:HI 0 "nonimmediate_operand"		   "=rm")
	(xor:HI (match_operand:HI 1 "ubicom32_data_register_operand" "d")
		(match_operand:HI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "xor.2\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "xorsi3"
  [(set (match_operand:SI 0 "nonimmediate_operand"		   "=rm")
	(xor:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		(match_operand:SI 2 "ubicom32_arith_operand"	   "rmI")))]
  ""
  "xor.4\\t%0, %2, %1"
  [(set_attr "cc" "set_zn")])

(define_insn_and_split "xordi3"
  [(set (match_operand:DI 0 "nonimmediate_operand"		   "=&rm")
	(xor:DI (match_operand:DI 1 "ubicom32_data_register_operand" "%d")
		(match_operand:DI 2 "ubicom32_arith_operand"	   "rmI0")))]
  ""
  "#"
  "reload_completed"
  [(set (match_dup 0)
	(xor:SI (match_dup 1)
		(match_dup 2)))
   (set (match_dup 3)
	(xor:SI (match_dup 4)
		(match_dup 5)))]
  "
  {
    operands[3] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
    operands[4] = gen_highpart (SImode, operands[1]);
    operands[1] = gen_lowpart (SImode, operands[1]);
    operands[5] = gen_highpart_mode (SImode, DImode, operands[2]);
    operands[2] = gen_lowpart (SImode, operands[2]);
  }")

(define_insn "one_cmplhi2"
  [(set (match_operand:HI 0 "nonimmediate_operand"	     "=rm")
	(not:HI (match_operand:HI 1 "ubicom32_arith_operand" "rmI")))]
  ""
  "not.2\\t%0, %1"
  [(set_attr "cc" "set_zn")])

(define_insn "one_cmplsi2"
  [(set (match_operand:SI 0 "nonimmediate_operand"	     "=rm")
	(not:SI (match_operand:SI 1 "ubicom32_arith_operand" "rmI")))]
  ""
  "not.4\\t%0, %1"
  [(set_attr "cc" "set_zn")])

(define_insn_and_split "one_cmpldi2"
  [(set (match_operand:DI 0 "nonimmediate_operand"	  "=&rm,rm")
	(not:DI (match_operand:DI 1 "nonimmediate_operand" "rmI, 0")))]
  ""
  "#"
  ""
  [(set (match_dup 0)
	(not:SI (match_dup 1)))
   (set (match_dup 2)
	(not:SI (match_dup 3)))]
  "
  {
    operands[2] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
    operands[3] = gen_highpart (SImode, operands[1]);
    operands[1] = gen_lowpart (SImode, operands[1]);
  }")

; Conditional jump instructions

(define_expand "ble"
  [(set (pc)
	(if_then_else (le (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bleu"
  [(set (pc)
	(if_then_else (leu (cc0)
			   (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bge"
  [(set (pc)
	(if_then_else (ge (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bgeu"
  [(set (pc)
	(if_then_else (geu (cc0)
			   (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "blt"
  [(set (pc)
	(if_then_else (lt (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bltu"
  [(set (pc)
	(if_then_else (ltu (cc0)
			   (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bgt"
  [(set (pc)
	(if_then_else (gt (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bgtu"
  [(set (pc)
	(if_then_else (gtu (cc0)
			   (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "beq"
  [(set (pc)
	(if_then_else (eq (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_expand "bne"
  [(set (pc)
	(if_then_else (ne (cc0)
			  (const_int 0))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))]
  ""
  "")

(define_insn "jcc"
  [(set (pc)
	(if_then_else (match_operator 0 "comparison_operator"
			[(cc0)
			 (const_int 0)])
		      (label_ref (match_operand 1 "" ""))
		      (pc)))]
  ""
  "*{
      ubicom32_output_cond_jump (insn, operands[0], operands[1]);
      return \"\";
    }"
 [(set_attr "cc" "none")])

; Reverse branch - reverse our comparison condition so that we can
; branch in the opposite sense.
;
(define_insn_and_split "jcc_reverse"
  [(set (pc)
	(if_then_else (match_operator 1 "comparison_operator"
			[(cc0)
			 (const_int 0)])
		      (pc)
		      (label_ref (match_operand 0 "" ""))))]
  ""
  "#"
  "reload_completed"
  [(set (pc)
	(if_then_else (match_dup 2)
		      (label_ref (match_dup 0))
		      (pc)))]
  "{
    operands[2] = gen_rtx_fmt_ee (reverse_condition (GET_CODE (operands[1])),
	 		   GET_MODE (operands[1]),
			   cc0_rtx,
			   const0_rtx);
   }")

;(define_insn "movqi_jcc"
;  [(set (pc)
;        (if_then_else (match_operator 0 "comparison_operator"
;			[(match_operand:QI 1 "nonimmediate_operand" "rm")
;			 (const_int 0)])
;		      (label_ref (match_operand 2 "" ""))
;		      (pc)))
;   (set (match_operand:QI 3 "nonimmediate_operand" "=rm")
;	(match_dup 1))]
;  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
;  "*{
;      output_asm_insn (\"ext.1\\t%3, %1\", operands);
;      ubicom32_output_if_then_else_jcc (insn, operands[0], QImode, operands[2]);
;      return \"\";
;    }"
; [(set_attr "cc" "set_zn")])

(define_insn "tstqi_jcc"
  [(set (pc)
        (if_then_else (match_operator 0 "comparison_operator"
			[(match_operand:QI 1 "nonimmediate_operand" "rm")
			 (const_int 0)])
		      (label_ref (match_operand 2 "" ""))
		      (pc)))]
  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
  "*{
      output_asm_insn (\"ext.1\\t#0, %1\", operands);
      ubicom32_output_if_then_else_jcc (insn, operands[0], QImode, operands[2]);
      return \"\";
    }"
 [(set_attr "cc" "set_zn")])

;(define_insn "movhi_jcc"
;  [(set (pc)
;        (if_then_else (match_operator 0 "comparison_operator"
;			[(match_operand:HI 1 "nonimmediate_operand" "rm")
;			 (const_int 0)])
;		      (label_ref (match_operand 2 "" ""))
;		      (pc)))
;   (set (match_operand:HI 3 "nonimmediate_operand" "=rm")
;	(match_dup 1))]
;  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
;  "*{
;      output_asm_insn (\"ext.2\\t%3, %1\", operands);
;      ubicom32_output_if_then_else_jcc (insn, operands[0], HImode, operands[2]);
;      return \"\";
;    }"
; [(set_attr "cc" "set_zn")])

(define_insn "tsthi_jcc"
  [(set (pc)
        (if_then_else (match_operator 0 "comparison_operator"
			[(match_operand:HI 1 "nonimmediate_operand" "rm")
			 (const_int 0)])
		      (label_ref (match_operand 2 "" ""))
		      (pc)))]
  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
  "*{
      output_asm_insn (\"ext.2\\t#0, %1\", operands);
      ubicom32_output_if_then_else_jcc (insn, operands[0], HImode, operands[2]);
      return \"\";
    }"
 [(set_attr "cc" "set_zn")])

;(define_insn "movsi_jcc"
;  [(set (pc)
;        (if_then_else (match_operator 0 "comparison_operator"
;			[(match_operand:SI 1 "nonimmediate_operand" "rm")
;			 (const_int 0)])
;		      (label_ref (match_operand 2 "" ""))
;		      (pc)))
;   (set (match_operand:SI 3 "ubicom32_data_register_operand" "=d")
;	(match_dup 1))]
;  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
;  "*{
;      output_asm_insn (\"lsl.4\\t%3, %1, #0\", operands);
;      ubicom32_output_if_then_else_jcc (insn, operands[0], SImode, operands[2]);
;      return \"\";
;    }"
; [(set_attr "cc" "set_zn")])

(define_insn "tstsi_jcc"
  [(set (pc)
        (if_then_else (match_operator 0 "comparison_operator"
			[(match_operand:SI 1 "nonimmediate_operand" "rm")
			 (const_int 0)])
		      (label_ref (match_operand 2 "" ""))
		      (pc)))]
  "(GET_CODE (operands[0]) == EQ || GET_CODE (operands[0]) == NE)"
  "*{
      output_asm_insn (\"lsl.4\\td15, %1, #0\", operands);
      ubicom32_output_if_then_else_jcc (insn, operands[0], SImode, operands[2]);
      return \"\";
    }"
 [(set_attr "cc" "set_zn")])

; Unconditional and other jump instructions.

(define_insn "jump"
  [(set (pc)
	(label_ref (match_operand 0 "" "")))]
  ""
  "jmpt\\t%l0"
 [(set_attr "cc" "none")])

(define_expand "indirect_jump"
  [(parallel [(set (pc)
  		   (match_operand:SI 0 "register_operand" ""))
	      (clobber (match_dup 0))])]
  ""
  "")

(define_insn "indirect_jump_internal"
  [(parallel [(set (pc)
  		   (match_operand:SI 0 "register_operand" "a"))
	      (clobber (match_dup 0))])]
  ""
  "calli\\t%0,0(%0)"
  [(set_attr "cc" "none")])

; Program Space: The table contains instructions, typically jumps. 
; CALL An,TABLE_SIZE(PC)	;An = Jump Table Base Address. 
; <Jump Table is Here>	;An -> Here. 
; LEA Ak, (An,Dn) 	;Ak -> Table Entry
; JMP/CALL (Ak) 

(define_expand "tablejump"
  [(parallel [(set (pc)
  		   (match_operand:SI 0 "register_operand" ""))
	      (use (label_ref (match_operand 1 "" "")))
	      (clobber (match_dup 0))])]
  ""
  "")

(define_insn "tablejump_internal"
  [(set (pc)
	(match_operand:SI 0 "register_operand" "a"))
   (use (label_ref (match_operand 1 "" "")))
   (clobber (match_dup 0))]
  ""
  "calli\\t%0, 0(%0)"
  [(set_attr "cc" "none")])

; Call subroutine with no return value.

(define_expand "call"
  [(parallel [(call (match_operand:QI 0 "general_operand" "")
		    (match_operand:SI 1 "general_operand" ""))
	      (clobber (reg:SI LINK_REGNO))])]
  ""
  "{
     if (! ubicom32_call_address_operand (XEXP (operands[0], 0), VOIDmode))
       XEXP (operands[0], 0) = force_reg (SImode, XEXP (operands[0], 0));
   }")

(define_insn "call_internal"
  [(call (mem:QI (match_operand:SI 0 "ubicom32_call_address_operand" "a,S"))
	 (match_operand:SI 1 "general_operand"			     "g,g"))
   (clobber (reg:SI LINK_REGNO))]
  ""
  "@
   calli\\ta5, 0(%0)
   moveai\\ta5, #%%hi(%C0)\;calli\\ta5, %%lo(%C0)(a5)"
  [(set_attr "cc" "clobber")])

; Call subroutine, returning value in operand 0
; (which must be a hard register).

(define_expand "call_value"
  [(parallel [(set (match_operand 0 "" "")
		   (call (match_operand:QI 1 "general_operand" "")
			 (match_operand:SI 2 "general_operand" "")))
	      (clobber (reg:SI LINK_REGNO))])]
  ""
  "{
     if (! ubicom32_call_address_operand (XEXP (operands[1], 0), VOIDmode))
       XEXP (operands[1], 0) = force_reg (SImode, XEXP (operands[1], 0));
   }")

(define_insn "call_value_internal"
  [(set (match_operand 0 "register_operand"				 "=r,r")
	(call (mem:QI (match_operand:SI 1 "ubicom32_call_address_operand" "a,S"))
	      (match_operand:SI 2 "general_operand"			  "g,g")))
   (clobber (reg:SI LINK_REGNO))]
  ""
  "@
   calli\\ta5, 0(%1)
   moveai\\ta5, #%%hi(%C1)\;calli\\ta5, %%lo(%C1)(a5)"
  [(set_attr "cc" "clobber")])

(define_expand "untyped_call"
  [(parallel [(call (match_operand 0 "" "")
                    (const_int 0))
              (match_operand 1 "" "")
              (match_operand 2 "" "")])]
  ""
  "{
     int i;

     emit_call_insn (gen_call (operands[0], const0_rtx));

     for (i = 0; i < XVECLEN (operands[2], 0); i++)
       {
         rtx set = XVECEXP (operands[2], 0, i);
         emit_move_insn (SET_DEST (set), SET_SRC (set));
       }
     DONE;
   }")

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
;(define_insn "ashlqi3"
;  [(set (match_operand:QI 0 "ubicom32_data_register_operand"	      "=d")
;	(ashift:QI (match_operand:QI 1 "nonimmediate_operand" "rm")
;		   (match_operand:QI 2 "ubicom32_arith_operand"        "dM")))]
;  "(ubicom32_v4)"
;  "lsl.1\\t%0, %1, %2"
;  [(set_attr "cc" "set_zn")])

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
;(define_insn "ashlhi3"
;  [(set (match_operand:HI 0 "ubicom32_data_register_operand"	      "=d")
;	(ashift:HI (match_operand:HI 1 "nonimmediate_operand" "rm")
;		   (match_operand:HI 2 "ubicom32_arith_operand"        "dM")))]
;  ""
;  "lsl.2\\t%0, %1, %2"
;  [(set_attr "cc" "set_zn")])

(define_insn "ashlsi3"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	"=d")
	(ashift:SI (match_operand:SI 1 "nonimmediate_operand"   "rm")
		   (match_operand:SI 2 "ubicom32_arith_operand" "dM")))]
  ""
  "lsl.4\\t%0, %1, %2"
  [(set_attr "cc" "set_zn")])

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
; Ideally we'd have this use a simple nonimmediate operand 1 but the
; assumed sign extension of any data reg makes this unsafe :-(
;
;(define_insn_and_split "ashrqi3"
;  [(set (match_operand:QI 0 "ubicom32_data_register_operand"	       "=d, d")
;	(ashiftrt:QI (match_operand:QI 1 "nonimmediate_operand" "r, m")
;		     (match_operand:QI 2 "ubicom32_arith_operand"       "dM,dM")))]
;  "(ubicom32_v4)"
;  "@
;   #
;   asr.1\\t%0, %1, %2"
;  "ubicom32_reorg_completed && REG_P (operands[1])"
;  [(set (match_dup 3)
;	(sign_extend:SI (match_dup 1)))
;   (set (match_dup 3)
;	(ashiftrt:SI (match_dup 3)
;		     (match_dup 2)))]
;  "{
;     operands[3] = gen_rtx_REG (SImode, REGNO (operands[0]));
;   }"
;  [(set_attr "cc" "set_zn")])

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
; Ideally we'd have this use a simple nonimmediate operand 1 but the
; assumed sign extension of any data reg makes this unsafe :-(
;
;(define_insn_and_split "ashrhi3"
;  [(set (match_operand:HI 0 "ubicom32_data_register_operand"	       "=d, d")
;	(ashiftrt:HI (match_operand:HI 1 "nonimmediate_operand" "r, m")
;		     (match_operand:HI 2 "ubicom32_arith_operand"       "dM,dM")))]
;  ""
;  "@
;   #
;   asr.2\\t%0, %1, %2"
;  "ubicom32_reorg_completed && REG_P (operands[1])"
;  [(set (match_dup 3)
;	(sign_extend:SI (match_dup 1)))
;   (set (match_dup 3)
;	(ashiftrt:SI (match_dup 3)
;		     (match_dup 2)))]
;  "{
;     operands[3] = gen_rtx_REG (SImode, REGNO (operands[0]));
;   }"
;  [(set_attr "cc" "set_zn")])

(define_insn "ashrsi3"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	  "=d")
	(ashiftrt:SI (match_operand:SI 1 "nonimmediate_operand"   "rm")
		     (match_operand:SI 2 "ubicom32_arith_operand" "dM")))]
  ""
  "asr.4\\t%0, %1, %2"
  [(set_attr "cc" "set_zn")])

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
;(define_insn "lshrqi3"
;  [(set (match_operand:QI 0 "ubicom32_data_register_operand"	       "=d, d")
;	(lshiftrt:QI (match_operand:QI 1 "nonimmediate_operand" "r, m")
;		     (match_operand:QI 2 "ubicom32_arith_operand"       "dM,dM")))]
;  "(ubicom32_v4)"
;  "lsr.1\\t%0, %1, %2"
;  [(set_attr "cc" "set_zn")])

; XXX - we'd like to use this but the non-zero-extending of operands 0
; and 1 cause us problems in cases where the compiler doesn't expect
; 32-bit operations to have occurred.  This is something to resolve in
; the future or that we need a special post-reg-alloc pass to handle.
;
; Prior to v4 of the ISA lsr.2 sign extended all data regs which made
; this pretty non-functional.
;
;(define_insn "lshrhi3"
;  [(set (match_operand:HI 0 "ubicom32_data_register_operand"	       "=d, d")
;	(lshiftrt:HI (match_operand:HI 1 "nonimmediate_operand" "r, m")
;		     (match_operand:HI 2 "ubicom32_arith_operand"       "dM,dM")))]
;  "(ubicom32_v4)"
;  "lsr.2\\t%0, %1, %2"
;  [(set_attr "cc" "set_zn")])

(define_insn "lshrsi3"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	  "=d")
	(lshiftrt:SI (match_operand:SI 1 "nonimmediate_operand"   "rm")
		     (match_operand:SI 2 "ubicom32_arith_operand" "dM")))]
  ""
  "lsr.4\\t%0, %1, %2"
  [(set_attr "cc" "set_zn")])

(define_expand "prologue"
  [(const_int 0)]
  ""
  "{
     ubicom32_expand_prologue ();
     DONE;
   }")

(define_expand "epilogue"
  [(return)]
  ""
  "{
     ubicom32_expand_epilogue ();
     DONE;
   }")

(define_expand "return"
  [(return)]
  ""
  "{
     ubicom32_expand_epilogue ();
     DONE;
   }")

(define_expand "_eh_return"
  [(use (match_operand:SI 0 "register_operand" "r"))
   (use (match_operand:SI 1 "register_operand" "r"))]
  ""
  "{
     ubicom32_expand_eh_return (operands);
     DONE;
   }")

; XXX - it looks almost certain that we could make return_internal use a Dn
; register too.  In that instance we'd have to use a ret instruction
; rather than a calli but it might save cycles.
;
(define_insn "return_internal"
  [(const_int 2)
   (return)
   (use (match_operand:SI 0 "ubicom32_mem_or_address_register_operand" "rm"))]
  ""
  "*{
      if (REG_P (operands[0]) && REGNO (operands[0]) == LINK_REGNO && ubicom32_can_use_calli_to_ret)
        return \"calli\\t%0, 0(%0)\";

      return \"ret\\t%0\";
  }"
  [(set_attr "cc" "clobber")])

(define_insn "return_from_post_modify_sp"
  [(parallel
    [(const_int 2)
     (return)
     (use (mem:SI (post_modify:SI (reg:SI SP_REGNO)
				  (plus:SI (reg:SI SP_REGNO)
					   (match_operand:SI 0 "const_int_operand" "n")))))])]
  "INTVAL (operands[0]) >= 4 && INTVAL (operands[0]) <= 7 * 4"
  "ret\\t(sp)%E0++")

;(define_insn "eh_return_internal"
;  [(const_int 4)
;   (return)
;   (use (reg:SI 34))]
;  ""
;  "ret\\ta2"
;  [(set_attr "cc" "clobber")])

; No operation, needed in case the user uses -g but not -O.
(define_expand "nop"
  [(const_int 0)]
  ""
  "")

(define_insn "nop_internal"
  [(const_int 0)]
  ""
  "nop")

; The combiner will generate this pattern given shift and add operations.
; The canonical form that the combiner wants to use appears to be multiplies
; instead of shifts even if the compiled sources use shifts.
;
(define_insn "shmrg1_add"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	       "=d")
  	(plus:SI
	  (mult:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		   (const_int 256))
	  (zero_extend:SI
	    (match_operand:QI 2 "nonimmediate_operand"		       "rm"))))]
  ""
  "shmrg.1\\t%0, %2, %1")

; The combiner will generate this pattern given shift and or operations.
;
(define_insn "shmrg1_ior"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"		 "=d")
  	(ior:SI
	  (ashift:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		     (const_int 8))
	  (zero_extend:SI
	    (match_operand:QI 2 "nonimmediate_operand"			 "rm"))))]
  ""
  "shmrg.1\\t%0, %2, %1")

; The combiner will generate this pattern given shift and add operations.
; The canonical form that the combiner wants to use appears to be multiplies
; instead of shifts even if the compiled sources use shifts.
;
(define_insn "shmrg2_add"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"	       "=d")
  	(plus:SI
	  (mult:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		   (const_int 65536))
	  (zero_extend:SI
	    (match_operand:HI 2 "nonimmediate_operand"		       "rm"))))]
  ""
  "shmrg.2\\t%0, %2, %1")

; The combiner will generate this pattern given shift and or operations.
;
(define_insn "shmrg2_ior"
  [(set (match_operand:SI 0 "ubicom32_data_register_operand"		 "=d")
  	(ior:SI
	  (ashift:SI (match_operand:SI 1 "ubicom32_data_register_operand" "d")
		     (const_int 16))
	  (zero_extend:SI
	    (match_operand:HI 2 "nonimmediate_operand"			 "rm"))))]
  ""
  "shmrg.2\\t%0, %2, %1")

; Match the case where we load a word from the stack but then discard the
; upper 16 bits.  We turn this into a zero-extended load of that useful
; 16 bits direct from the stack where possible.
;
(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
	(mem:SI (plus:SI (reg:SI SP_REGNO)
			 (match_operand:SI 1 "const_int_operand" ""))))
   (set (match_operand:SI 2 "nonimmediate_operand" "")
	(zero_extend:SI (match_operand:HI 3 "register_operand" "")))]
  "(INTVAL (operands[1]) <= 252
    && REGNO (operands[3]) == REGNO (operands[0])
    && ((peep2_reg_dead_p (2, operands[0])
	 && ! reg_mentioned_p (operands[0], operands[2]))
        || rtx_equal_p (operands[0], operands[2])))"
  [(set (match_dup 2)
	(zero_extend:SI (mem:HI (plus:SI (reg:SI SP_REGNO)
					 (match_dup 4)))))]
  "{
     operands[4] = GEN_INT (INTVAL (operands[1]) + 2);
   }")

; Match the case where we load a word from the stack but then discard the
; upper 16 bits.  We turn this into a 16-bit load of that useful
; 16 bits direct from the stack where possible.
;
(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
	(mem:SI (plus:SI (reg:SI SP_REGNO)
			 (match_operand:SI 1 "const_int_operand" ""))))
   (set (match_operand:HI 2 "nonimmediate_operand" "")
	(match_operand:HI 3 "register_operand" ""))]
  "(INTVAL (operands[1]) <= 252
    && REGNO (operands[3]) == REGNO (operands[0])
    && ((peep2_reg_dead_p (2, operands[0])
	 && ! reg_mentioned_p (operands[0], operands[2]))
        || rtx_equal_p (operands[0], operands[2])))"
  [(set (match_dup 2)
	(mem:HI (plus:SI (reg:SI SP_REGNO)
			 (match_dup 4))))]
  "{
     operands[4] = GEN_INT (INTVAL (operands[1]) + 2);
   }")

; Match the case where we load a word from the stack but then discard the
; upper 24 bits.  We turn this into a zero-extended load of that useful
; 8 bits direct from the stack where possible.
;
(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
	(mem:SI (plus:SI (reg:SI SP_REGNO)
			 (match_operand:SI 1 "const_int_operand" ""))))
   (set (match_operand:SI 2 "nonimmediate_operand" "")
	(zero_extend:SI (match_operand:QI 3 "register_operand" "")))]
  "(INTVAL (operands[1]) <= 124
    && REGNO (operands[3]) == REGNO (operands[0])
    && ((peep2_reg_dead_p (2, operands[0])
	 && ! reg_mentioned_p (operands[0], operands[2]))
        || rtx_equal_p (operands[0], operands[2])))"
  [(set (match_dup 2)
	(zero_extend:SI (mem:QI (plus:SI (reg:SI SP_REGNO)
					 (match_dup 4)))))]
  "{
     operands[4] = GEN_INT (INTVAL (operands[1]) + 3);
   }")

; Match the case where we load a word from the stack but then discard the
; upper 24 bits.  We turn this into an 8-bit load of that useful
; 8 bits direct from the stack where possible.
;
(define_peephole2
  [(set (match_operand:SI 0 "register_operand" "")
	(mem:SI (plus:SI (reg:SI SP_REGNO)
			 (match_operand:SI 1 "const_int_operand" ""))))
   (set (match_operand:QI 2 "nonimmediate_operand" "")
	(match_operand:QI 3 "register_operand" ""))]
  "(INTVAL (operands[1]) <= 124
    && REGNO (operands[3]) == REGNO (operands[0])
    && ((peep2_reg_dead_p (2, operands[0])
	 && ! reg_mentioned_p (operands[0], operands[2]))
        || rtx_equal_p (operands[0], operands[2])))"
  [(set (match_dup 2)
	(mem:QI (plus:SI (reg:SI SP_REGNO)
			 (match_dup 4))))]
  "{
     operands[4] = GEN_INT (INTVAL (operands[1]) + 3);
   }")

