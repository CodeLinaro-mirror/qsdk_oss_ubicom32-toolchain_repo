/* Subroutines for insn-output.c for Ubicom32

   Copyright (C) 2000, 2001, 2002, 2003, 2004, 2005, 2006, 2007, 2008,
   2009 Free Software Foundation, Inc.
   Contributed by Ubicom, Inc.

   This file is part of GCC.

   GCC is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published
   by the Free Software Foundation; either version 3, or (at your
   option) any later version.

   GCC is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with GCC; see the file COPYING3.  If not see
   <http://www.gnu.org/licenses/>.  */

#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "tm.h"
#include "rtl.h"
#include "tree.h"
#include "regs.h"
#include "hard-reg-set.h"
#include "real.h"
#include "insn-config.h"
#include "conditions.h"
#include "insn-flags.h"
#include "output.h"
#include "insn-attr.h"
#include "flags.h"
#include "recog.h"
#include "expr.h"
#include "function.h"
#include "obstack.h"
#include "toplev.h"
#include "tm_p.h"
#include "tm-constrs.h"
#include "basic-block.h"
#include "integrate.h"
#include "target.h"
#include "target-def.h"
#include "reload.h"
#include "df.h"

static tree ubicom32_handle_fndecl_attribute (tree *, tree, tree, int, bool *);
static void ubicom32_layout_frame (void);
static void ubicom32_function_prologue (FILE *, HOST_WIDE_INT);
static void ubicom32_function_epilogue (FILE *, HOST_WIDE_INT);
static bool ubicom32_rtx_costs (rtx, int, int, int *, bool speed);
static int ubicom32_naked_function_p (void);
static void ubicom32_machine_dependent_reorg (void);
static void ubicom32_asm_init_sections (void);
static int ubicom32_arg_partial_bytes (CUMULATIVE_ARGS *, enum machine_mode,tree, 
				       bool);
static bool ubicom32_pass_by_reference (CUMULATIVE_ARGS *ca ATTRIBUTE_UNUSED,
					enum machine_mode mode, const_tree type,
					bool named ATTRIBUTE_UNUSED);
static bool ubicom32_callee_copies (CUMULATIVE_ARGS *ca ATTRIBUTE_UNUSED,
				    enum machine_mode mode, const_tree type,
				    bool named ATTRIBUTE_UNUSED);

static bool ubicom32_return_in_memory (const_tree type, 
				       const_tree fntype ATTRIBUTE_UNUSED);
static bool ubicom32_is_base_reg (rtx, int);

/* Case values threshold */
int ubicom32_case_values_threshold = 6;

/* Nonzero if this chip supports the Ubicom32 v3 ISA.  */
int ubicom32_v3 = 1;

/* Nonzero if this chip supports the Ubicom32 v4 ISA.  */
int ubicom32_v4 = 1;

/* Valid attributes:
   naked - don't generate function prologue/epilogue and `ret' command.  */
const struct attribute_spec ubicom32_attribute_table[] =
{
  /* { name, min_len, max_len, decl_req, type_req, fn_type_req, handler } */
  { "naked", 0, 0, true,  false, false, ubicom32_handle_fndecl_attribute },
  { NULL,    0, 0, false, false, false, NULL }
};

#undef TARGET_ASM_FUNCTION_PROLOGUE
#define TARGET_ASM_FUNCTION_PROLOGUE ubicom32_function_prologue

#undef TARGET_ASM_FUNCTION_EPILOGUE
#define TARGET_ASM_FUNCTION_EPILOGUE ubicom32_function_epilogue

#undef TARGET_ATTRIBUTE_TABLE
#define TARGET_ATTRIBUTE_TABLE ubicom32_attribute_table

/* All addresses cost the same amount.  */
#undef TARGET_ADDRESS_COST
#define TARGET_ADDRESS_COST hook_int_rtx_bool_0

#undef TARGET_RTX_COSTS
#define TARGET_RTX_COSTS ubicom32_rtx_costs

#undef TARGET_MACHINE_DEPENDENT_REORG
#define TARGET_MACHINE_DEPENDENT_REORG ubicom32_machine_dependent_reorg

#undef TARGET_ASM_INIT_SECTIONS
#define TARGET_ASM_INIT_SECTIONS ubicom32_asm_init_sections

#undef TARGET_ARG_PARTIAL_BYTES
#define TARGET_ARG_PARTIAL_BYTES ubicom32_arg_partial_bytes

#undef TARGET_PASS_BY_REFERENCE
#define TARGET_PASS_BY_REFERENCE ubicom32_pass_by_reference

#undef TARGET_CALLEE_COPIES
#define TARGET_CALLEE_COPIES ubicom32_callee_copies

#undef TARGET_RETURN_IN_MEMORY
#define TARGET_RETURN_IN_MEMORY ubicom32_return_in_memory


struct gcc_target targetm = TARGET_INITIALIZER;

static char save_regs[FIRST_PSEUDO_REGISTER];
static int nregs;
static int frame_size;
int ubicom32_stack_size = 0;	/* size of allocated stack (including frame) */
int ubicom32_can_use_calli_to_ret;

#define STACK_UNIT_BOUNDARY (STACK_BOUNDARY / BITS_PER_UNIT)
#define ROUND_CALL_BLOCK_SIZE(BYTES) \
  (((BYTES) + (STACK_UNIT_BOUNDARY - 1)) & ~(STACK_UNIT_BOUNDARY - 1))

/* In case of a PRE_INC, POST_INC, PRE_DEC, POST_DEC memory reference, we
   must report the mode of the memory reference from PRINT_OPERAND to
   PRINT_OPERAND_ADDRESS.  */
enum machine_mode output_memory_reference_mode;

/* Flag for some split insns from the ubicom32.md.  */
int ubicom32_reorg_completed;

enum reg_class const ubicom32_regclass_map[FIRST_PSEUDO_REGISTER] =
{
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  DATA_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ADDRESS_REGS, 
  ACC_REGS,
  ACC_LO_REGS,
  SOURCE3_REG,
  ACC_REGS,
  ACC_LO_REGS,
  ADDRESS_REGS
};

/* Handle command line option overrides.  */

void
ubicom32_override_options (void)
{
  flag_pic = 0;

  if (strcmp (ubicom32_arch_name, "ubicom32v1") == 0) {
    /* If we have a version 1 architecture then we want to avoid using jump
       tables.  */
    ubicom32_case_values_threshold = 30000;
    ubicom32_v3 = 0;
    ubicom32_v4 = 0;
  } else if (strcmp (ubicom32_arch_name, "ubicom32v2") == 0) {
    ubicom32_v3 = 0;
    ubicom32_v4 = 0;
  } else if (strcmp (ubicom32_arch_name, "ubicom32v3") == 0) {
    ubicom32_v3 = 1;
    ubicom32_v4 = 0;
  } else if (strcmp (ubicom32_arch_name, "ubicom32v4") == 0) {
    ubicom32_v3 = 1;
    ubicom32_v4 = 1;
  }
}

/* We have some number of optimizations that don't really work for the Ubicom32
   architecture so we deal with them here.  */

void
ubicom32_optimization_options (int level ATTRIBUTE_UNUSED,
			       int size ATTRIBUTE_UNUSED)
{
  /* The tree IVOPTs pass seems to do really bad things for the Ubicom32
     architecture - it tends to turn things that would happily use pre/post
     increment/decrement into operations involving unecessary loop
     indicies.  */
  flag_ivopts = 0;

  /* Copy prop can leave bad REG_DEAD notes that screws up the machine
     -dependent reorg pass.  */
  flag_cprop_registers = 0;

  /* We have problems where DSE at the RTL level misses partial stores
     to the stack.  For now we disable it to avoid this.  */
  flag_dse = 0;
}

/* Print operand X using operand code CODE to assembly language output file
   FILE.  */

void
ubicom32_print_operand (FILE *file, rtx x, int code)
{
  switch (code)
    {
      case 'A':
	/* Identify the correct accumulator to use.  */
	if (REGNO (x) == ACC0_HI_REGNUM || REGNO (x) == ACC0_LO_REGNUM)
	  fprintf (file, "acc0");
	else if (REGNO (x) == ACC1_HI_REGNUM || REGNO (x) == ACC1_LO_REGNUM)
	  fprintf (file, "acc1");
	else
	  abort ();
	break;

      case 'b':
      case 'B':
	/* These are normal and reversed branches.  */
	switch (code == 'b' ? GET_CODE (x) : reverse_condition (GET_CODE (x)))
	  {
	  case NE:
	    fprintf (file, "ne");
	    break;

	  case EQ:
	    fprintf (file, "eq");
	    break;

	  case GE:
	    fprintf (file, "ge");
	    break;

	  case GT:
	    fprintf (file, "gt");
	    break;

	  case LE:
	    fprintf (file, "le");
	    break;

	  case LT:
	    fprintf (file, "lt");
	    break;

	  case GEU:
	    fprintf (file, "cs");
	    break;

	  case GTU:
	    fprintf (file, "hi");
	    break;

	  case LEU:
	    fprintf (file, "ls");
	    break;

	  case LTU:
	    fprintf (file, "cc");
	    break;

	  default:
	    abort ();
	  }
	break;

      case 'C':
	/* This is used for the operand to a call instruction;
	   if it's a REG, enclose it in parens, else output
	   the operand normally.  */
	if (GET_CODE (x) == REG)
	  {
	    fputc ('(', file);
	    ubicom32_print_operand (file, x, 0);
	    fputc (')', file);
	  }
	else
	  ubicom32_print_operand (file, x, 0);
	break;

      case 'd':
	/* Bit operations we need bit numbers. */
	fprintf (file, "%d", exact_log2 (INTVAL (x)));
	break;

      case 'D':
	/* Bit operations we need bit numbers. */
	fprintf (file, "%d", exact_log2 (~ INTVAL (x)));
	break;

      case 'E':
        /* For lea, which we use to add address registers.
	   We don't want the '#' on a constant. */
	if (CONST_INT_P (x))
	  {
	    fprintf (file, "%ld", INTVAL (x));
	    break;
	  }
	/* FALL THROUGH */

      default:
	switch (GET_CODE (x))
	  {
	  case MEM:
	    output_memory_reference_mode = GET_MODE (x);
	    output_address (XEXP (x, 0));
	    break;

	  case PLUS:
	    output_address (x);
	    break;

	  case REG:
	    fprintf (file, "%s", reg_names[REGNO (x)]);
	    break;

	  case SUBREG:
	    fprintf (file, "%s",
		     reg_names[subreg_regno (x)]);
	    break;

	  /* This will only be single precision....  */
	  case CONST_DOUBLE:
	    {
	      unsigned long val;
	      REAL_VALUE_TYPE rv;

	      REAL_VALUE_FROM_CONST_DOUBLE (rv, x);
	      REAL_VALUE_TO_TARGET_SINGLE (rv, val);
	      fprintf (file, "0x%lx", val);
	      break;
	    }

	  case CONST_INT:
	  case SYMBOL_REF:
	  case CONST:
	  case LABEL_REF:
	  case CODE_LABEL:
	  case LO_SUM:
	    ubicom32_print_operand_address (file, x);
	    break;

	  case HIGH:
	    fprintf (file, "#%%hi(");
	    ubicom32_print_operand_address (file, XEXP (x, 0));
	    fprintf (file, ")");
	    break;
	  default:
	    abort ();
	  }
	break;
   }
}

/* Output assembly language output for the address ADDR to FILE.  */

void
ubicom32_print_operand_address (FILE *file, rtx addr)
{
  switch (GET_CODE (addr))
    {
    case POST_INC:
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "%d++", GET_MODE_SIZE (output_memory_reference_mode));
      break;

    case PRE_INC:
      fprintf (file, "%d", GET_MODE_SIZE (output_memory_reference_mode));
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "++");
      break;

    case POST_DEC:
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "%d++", -GET_MODE_SIZE (output_memory_reference_mode));
      break;

    case PRE_DEC:
      fprintf (file, "%d", -GET_MODE_SIZE (output_memory_reference_mode));
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "++");
      break;

    case POST_MODIFY:
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "%ld++", INTVAL (XEXP (XEXP (addr,1), 1)));
      break;

    case PRE_MODIFY:
      fprintf (file, "%ld", INTVAL (XEXP (XEXP (addr,1), 1)));
      ubicom32_print_operand_address (file, XEXP (addr, 0));
      fprintf (file, "++");
      break;

    case REG:
      fputc ('(', file);
      fprintf (file, "%s", reg_names[REGNO (addr)]); 
      fputc (')', file);
      break;

    case PLUS:
      {
	rtx base = XEXP (addr, 0);
	rtx index = XEXP (addr, 1); 

 	/* Switch around addresses of the form index * scaling + base.  */
 	if (! ubicom32_is_base_reg (base, 1))
 	  {
 	    rtx tmp = base;
 	    base = index;
 	    index = tmp;
 	  }

	if (CONST_INT_P (index)) 
	  {
	    fprintf (file, "%ld", INTVAL (index)); 
	    fputc ('(', file);
	    fputs (reg_names[REGNO (base)], file); 
	  }
 	else if (GET_CODE (index) == MULT
 	         || REG_P (index))
	  {
 	    if (GET_CODE (index) == MULT)
 	      index = XEXP (index, 0);
	    fputc ('(', file);
	    fputs (reg_names[REGNO (base)], file); 
	    fputc (',', file);
	    fputs (reg_names[REGNO (index)], file); 
	  }
	else 
	  abort (); 

	fputc (')', file);
	break;
      }

    case LO_SUM:
      fprintf (file, "%%lo(");
      ubicom32_print_operand (file, XEXP (addr, 1), 'L');
      fprintf (file, ")(");
      ubicom32_print_operand (file, XEXP (addr, 0), 0);
      fprintf (file, ")");
      break;

    case SYMBOL_REF:
      output_addr_const (file, addr);
      break;

    case CONST_INT:
      fputc ('#', file);
      output_addr_const (file, addr); 
      break;

    default:
      output_addr_const (file, addr);
      break;
    }
}

/* Code generation.  */

/* Emit code for mulsi3.  Return 1 if we have generated all the code
   necessary to do the multiplication.  */

int
ubicom32_emit_mult_sequence (rtx *operands)
{
  if (! ubicom32_v4)
    {
      rtx a1, a1_1, a2;
      rtx b1, b1_1, b2;
      rtx mac_lo_rtx;
      rtx t1, t2, t3;

      /* Give up if we cannot create new pseudos.  */
      if (!can_create_pseudo_p())
	return 0;

      /* Synthesize 32-bit multiplication using 16-bit operations:
     
	 a1 = highpart (a)
	 a2 = lowpart (a)

	 b1 = highpart (b)
	 b2 = lowpart (b)

	 c = (a1 * b1) << 32 + (a1 * b2) << 16 + (a2 * b1) << 16 + a2 * b2
	   =        0        + (a1 * b2) << 16 + (a2 * b1) << 16 + a2 * b2
	                       ^^^^^^^^^^^^^^^   ^^^^^^^^^^^^^^^   ^^^^^^^
			           Signed             Signed      Unsigned  */

      if (!ubicom32_data_register_operand (operands[1], GET_MODE (operands[1])))
	{
	  rtx op1;

	  op1 = gen_reg_rtx (SImode);
	  emit_move_insn (op1, operands[1]);
	  operands[1] = op1;
	}

      if (!ubicom32_data_register_operand (operands[2], GET_MODE (operands[2])))
	{
	  rtx op2;

	  op2 = gen_reg_rtx (SImode);
	  emit_move_insn (op2, operands[2]);
	  operands[2] = op2;
	}

      /* a1 = highpart (a)  */
      a1 = gen_reg_rtx (HImode);
      a1_1 = gen_reg_rtx (SImode);
      emit_insn (gen_ashrsi3 (a1_1, operands[1], GEN_INT (16)));
      emit_move_insn (a1, gen_lowpart (HImode, a1_1));

      /* a2 = lowpart (a)  */
      a2 = gen_reg_rtx (HImode);
      emit_move_insn (a2, gen_lowpart (HImode, operands[1]));

      /* b1 = highpart (b)  */
      b1 = gen_reg_rtx (HImode);
      b1_1 = gen_reg_rtx (SImode);
      emit_insn (gen_ashrsi3 (b1_1, operands[2], GEN_INT (16)));
      emit_move_insn (b1, gen_lowpart (HImode, b1_1));

      /* b2 = lowpart (b)  */
      b2 = gen_reg_rtx (HImode);
      emit_move_insn (b2, gen_lowpart (HImode, operands[2]));

      /* t1 = (a1 * b2) << 16  */
      t1 = gen_reg_rtx (SImode);
      mac_lo_rtx = gen_rtx_REG (SImode, ACC0_LO_REGNUM);
      emit_insn (gen_mulhisi3 (mac_lo_rtx, a1, b2));
      emit_insn (gen_ashlsi3 (t1, mac_lo_rtx, GEN_INT (16)));

      /* t2 = (a2 * b1) << 16  */
      t2 = gen_reg_rtx (SImode);
      emit_insn (gen_mulhisi3 (mac_lo_rtx, a2, b1));
      emit_insn (gen_ashlsi3 (t2, mac_lo_rtx, GEN_INT (16)));

      /* mac_lo = a2 * b2  */
      emit_insn (gen_umulhisi3 (mac_lo_rtx, a2, b2));

      /* t3 = t1 + t2  */
      t3 = gen_reg_rtx (SImode);
      emit_insn (gen_addsi3 (t3, t1, t2));

      /* c = t3 + mac_lo_rtx  */
      emit_insn (gen_addsi3 (operands[0], mac_lo_rtx, t3));

      return 1;
    }
  else
    {
      rtx acc_rtx;

      /* Give up if we cannot create new pseudos.  */
      if (!can_create_pseudo_p())
	return 0;

      if (!ubicom32_data_register_operand (operands[1], GET_MODE (operands[1])))
        {
	  rtx op1;

	  op1 = gen_reg_rtx (SImode);
	  emit_move_insn (op1, operands[1]);
	  operands[1] = op1;
	}

      if (!ubicom32_data_register_operand (operands[2], GET_MODE (operands[2])))
	{
	  rtx op2;

	  op2 = gen_reg_rtx (SImode);
	  emit_move_insn (op2, operands[2]);
	  operands[2] = op2;
	}

      acc_rtx = gen_rtx_REG (DImode, ACC0_HI_REGNUM);
      emit_insn (gen_umulsidi3 (acc_rtx, operands[1], operands[2]));
      emit_move_insn (operands[0], gen_lowpart (SImode, acc_rtx));

      return 1;
    }
}

/* Move the integer value VAL into OPERANDS[0].  */

void
ubicom32_emit_move_const_int (rtx dest, rtx imm)
{
  rtx xoperands[2];
  HOST_WIDE_INT val = INTVAL (imm);
  
  xoperands[0] = dest;
  xoperands[1] = imm;

  /* Treat mem destinations separately.  Values must be explicitly sign
     extended.  */
  if (MEM_P (dest))
    {
      rtx low_hword_mem;
      rtx low_hword_addr;

      /* Emit shorter sequence for unsigned 7-bit quantities.  */
      if (satisfies_constraint_J (imm))
	{
          output_asm_insn ("move.4\t%0, %1", xoperands);
          return;
	}

      /* Special case for pushing constants.  */
      if (GET_CODE (XEXP (dest, 0)) == PRE_DEC
	  && XEXP (XEXP (dest, 0), 0) == stack_pointer_rtx)
	{
	  output_asm_insn ("movei\t-4(sp)++, #%%hi(%E1)", xoperands);
	  output_asm_insn ("movei\t2(sp), #%%lo(%E1)", xoperands);
	  return;
	}

      /* See if we can add 2 to the original address.  This is only
	 possible if the original address is of the form REG or
	 REG+const.  */
      low_hword_addr = plus_constant (XEXP (dest, 0), 2);
      if (ubicom32_legitimate_address (HImode, low_hword_addr, 1))
	{
	  low_hword_mem = gen_rtx_MEM (HImode, low_hword_addr);
	  MEM_COPY_ATTRIBUTES (low_hword_mem, dest);
	  output_asm_insn ("movei\t%0, #%%hi(%E1)", xoperands);
	  xoperands[0] = low_hword_mem;
	  output_asm_insn ("movei\t%0, #%%lo(%E1)", xoperands);
	  return;
	}

      /* The original address is too complex.  We need to use a
	 scratch memory by (sp) and move that to the original
	 destination.  */
      if (! reg_mentioned_p (stack_pointer_rtx, dest))
	{
	  output_asm_insn ("movei\t-4(sp)++, #%%hi(%E1)", xoperands);
	  output_asm_insn ("movei\t2(sp), #%%lo(%E1)", xoperands);
	  output_asm_insn ("move.4\t%0, (sp)4++", xoperands);
	  return;
	}

      /* Our address mentions the stack pointer so we need to
	 use our scratch data register here as well as scratch
	 memory.  */
      output_asm_insn ("movei\t-4(sp)++, #%%hi(%E1)", xoperands);
      output_asm_insn ("movei\t2(sp), #%%lo(%E1)", xoperands);
      output_asm_insn ("move.4\td15, (sp)4++", xoperands);
      output_asm_insn ("move.4\t%0, d15", xoperands);
      return;
    }

  /* Move into registers are zero extended by default.  */
  if (GET_CODE (dest) != REG)
    abort ();

  if (satisfies_constraint_N (imm))
    {
      output_asm_insn ("movei\t%0, %1", xoperands);
      return;
    }

  if (REGNO_REG_CLASS (REGNO (xoperands[0])) == ADDRESS_REGS
      && ((INTVAL (xoperands[1]) & 0x80000000) == 0))
    {
      output_asm_insn ("moveai\t%0, #%%hi(%E1)", xoperands);
      output_asm_insn ("lea.1\t%0, %%lo(%E1)(%0)", xoperands);
      return;
    }

  if (REGNO_REG_CLASS (REGNO (xoperands[0])) == DATA_REGS
      && exact_log2(val) != -1)
    {
      output_asm_insn ("lsl.4\t%0, #1, #%d1", xoperands);
      return;
    }

  if (REGNO_REG_CLASS (REGNO (xoperands[0])) == DATA_REGS
      && ((INTVAL (xoperands[1]) & 0xffe00000) == 0))
    {
      /* We have a 21-bit unsigned constant.  */
      output_asm_insn ("movei\t%0,#%%lo(%E1)", xoperands);
      xoperands[1] = GEN_INT ((INTVAL (xoperands[1]) >> 16) & 0xffff);
      output_asm_insn ("shmrg.2\t%0, %0, %1", xoperands);
      return;
    }

  /* This is very expensive.  The constant is so large that we
     need to use a scratch memory to do the load. Using (sp).  */
  output_asm_insn ("movei\t-4(sp)++, #%%hi(%E1)", xoperands);
  output_asm_insn ("movei\t2(sp), #%%lo(%E1)", xoperands);
  output_asm_insn ("move.4\t%0, (sp)4++", xoperands);
}

/* Stack layout. Prologue/Epilogue.  */

static int save_regs_size;

static void 
ubicom32_layout_frame (void)
{
  int regno;
  
  memset ((char *) &save_regs[0], 0, sizeof (save_regs));
  nregs = 0;
  frame_size = get_frame_size ();

    if (frame_pointer_needed || df_regs_ever_live_p (FRAME_POINTER_REGNUM))
    {
      save_regs[FRAME_POINTER_REGNUM] = 1;
      ++nregs;
    }

    if (current_function_is_leaf && ! df_regs_ever_live_p (LINK_REGNO))
    ubicom32_can_use_calli_to_ret = 1;
  else
    {
      ubicom32_can_use_calli_to_ret = 0;
      save_regs[LINK_REGNO] = 1;
      ++nregs;
    }

  /* Figure out which register(s) needs to be saved.  */
  for (regno = 0; regno <= LAST_ADDRESS_REGNUM; regno++)
	if (df_regs_ever_live_p(regno)
	&& ! call_used_regs[regno]
	&& ! fixed_regs[regno]
	&& ! save_regs[regno])
    {
      save_regs[regno] = 1;
      ++nregs;
    }

  save_regs_size = 4 * nregs;
}

static void
ubicom32_emit_add_movsi (int regno, int adj)
{
  rtx x;
  rtx reg = gen_rtx_REG (SImode, regno);

  adj += 4;
  if (adj > 8 * 4) 
    {
      x = emit_insn (gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
				 GEN_INT (-adj)));
      RTX_FRAME_RELATED_P (x) = 1;
      x = emit_move_insn (gen_rtx_MEM (SImode, stack_pointer_rtx), reg);
    }
  else
    {
      rtx addr = gen_rtx_PRE_MODIFY (Pmode, stack_pointer_rtx,
				     gen_rtx_PLUS (Pmode, stack_pointer_rtx,
						   GEN_INT (-adj)));
      x = emit_move_insn (gen_rtx_MEM (SImode, addr), reg);
    }
  RTX_FRAME_RELATED_P (x) = 1;      
}

void
ubicom32_expand_prologue (void)
{
  rtx x;
  int regno;
  int outgoing_args_size = crtl->outgoing_args_size;
  int adj;

  if (ubicom32_naked_function_p ())
    return;

  ubicom32_builtin_saveregs ();
  
  ubicom32_layout_frame ();
  adj = (outgoing_args_size + get_frame_size () + save_regs_size
	 + crtl->args.pretend_args_size);
  
  if (!adj)
    ;
  else if (outgoing_args_size + save_regs_size < 508
	   && get_frame_size () + save_regs_size > 508)
    {
      int i = 0;
      x = gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
		      GEN_INT (-adj));
      x = emit_insn (x);
      RTX_FRAME_RELATED_P (x) = 1;

      for (regno = LAST_ADDRESS_REGNUM; regno >= 0; --regno)
	if (save_regs[regno] && regno != LINK_REGNO)
	  {
	    x = gen_rtx_MEM (SImode,
			     gen_rtx_PLUS (Pmode,
					   stack_pointer_rtx,
					   GEN_INT (i * 4 + outgoing_args_size)));
	    x = emit_move_insn (x, gen_rtx_REG (SImode, regno));
	    RTX_FRAME_RELATED_P (x) = 1;
	    ++i;
	  }
      if (save_regs[LINK_REGNO])
	{
	  x = gen_rtx_MEM (SImode,
			   gen_rtx_PLUS (Pmode,
					 stack_pointer_rtx,
					 GEN_INT (i * 4 + outgoing_args_size)));
	  x = emit_move_insn (x, gen_rtx_REG (SImode, LINK_REGNO));
	  RTX_FRAME_RELATED_P (x) = 1;
	}
    }
  else
    {
      int regno;
      int adj = get_frame_size () + crtl->args.pretend_args_size;
      int i = 0;

      if (save_regs[LINK_REGNO])
	{
	  ubicom32_emit_add_movsi (LINK_REGNO, adj);
	  ++i;
	}
      
      for (regno = 0; regno <= LAST_ADDRESS_REGNUM; ++regno)
	if (save_regs[regno] && regno != LINK_REGNO)
	  {
	    if (i)
	      {
		rtx mem = gen_rtx_MEM (SImode,
				       gen_rtx_PRE_DEC (Pmode,
							stack_pointer_rtx));
		x = emit_move_insn (mem, gen_rtx_REG (SImode, regno));
		RTX_FRAME_RELATED_P (x) = 1;
	      }
	    else
	      ubicom32_emit_add_movsi (regno, adj);
	    ++i;
	  }
      
      if (outgoing_args_size || (!i && adj))
	{
	  x = gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
			  GEN_INT (-outgoing_args_size - (i ? 0 : adj)));
	  x = emit_insn (x);
	  RTX_FRAME_RELATED_P (x) = 1;
	}
    }

  if (frame_pointer_needed)
    {
      int fp_adj = save_regs_size + outgoing_args_size;
      x = gen_addsi3 (frame_pointer_rtx, stack_pointer_rtx,
		      GEN_INT (fp_adj));
      x = emit_insn (x);
      RTX_FRAME_RELATED_P (x) = 1;
    }
}

void
ubicom32_expand_epilogue (void)
{
  rtx x;
  int regno;
  int outgoing_args_size = crtl->outgoing_args_size;
  int adj;
  int i;

  if (ubicom32_naked_function_p ())
    {
      emit_jump_insn (gen_return_internal (gen_rtx_REG (SImode,
						        LINK_REGNO)));
      return;
    }

  if (cfun->calls_alloca)
    {
      x = gen_addsi3 (stack_pointer_rtx, frame_pointer_rtx,
		      GEN_INT (-save_regs_size));
      emit_insn (x);
      outgoing_args_size = 0;
    }
  
  if (outgoing_args_size)
    {
      x = gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
		      GEN_INT (outgoing_args_size));
      emit_insn (x);
    }

  i = 0;
  for (regno = LAST_ADDRESS_REGNUM; regno >= 0; --regno)
    if (save_regs[regno] && regno != LINK_REGNO)
      {
	x = gen_rtx_MEM (SImode, gen_rtx_POST_INC (Pmode, stack_pointer_rtx));
	emit_move_insn (gen_rtx_REG (SImode, regno), x);
	++i;
      }

  /* Do we have to adjust the stack after we've finished restoring regs?  */
  adj = get_frame_size() + crtl->args.pretend_args_size;
  if (cfun->stdarg)
    adj += UBICOM32_FUNCTION_ARG_REGS * UNITS_PER_WORD;
 
#if 0
  if (crtl->calls_eh_return && 0)
    {
      if (save_regs[LINK_REGNO])
        {
          x = gen_rtx_MEM (SImode, gen_rtx_POST_INC (Pmode, stack_pointer_rtx));
          emit_move_insn (gen_rtx_REG (SImode, LINK_REGNO), x);
        }

      if (adj)
        {
          x = gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
			  GEN_INT (adj));
          x = emit_insn (x);
        }

      /* Perform the additional bump for __throw.  */
      emit_insn (gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
			     EH_RETURN_STACKADJ_RTX));
      emit_jump_insn (gen_eh_return_internal ());
      return;
    }
#endif

  if (save_regs[LINK_REGNO])
    {
      if (adj >= 4 && adj <= (6 * 4))
        {
	  x = GEN_INT (adj + 4);
          emit_jump_insn (gen_return_from_post_modify_sp (x));
	  return;
        }

      if (adj == 0)
	{
          x = gen_rtx_MEM (SImode, gen_rtx_POST_INC (Pmode, stack_pointer_rtx));
          emit_jump_insn (gen_return_internal (x));
          return;
	}

      x = gen_rtx_MEM (SImode, gen_rtx_POST_INC (Pmode, stack_pointer_rtx));
      emit_move_insn (gen_rtx_REG (SImode, LINK_REGNO), x);
    }

  if (adj)
    {
      x = gen_addsi3 (stack_pointer_rtx, stack_pointer_rtx,
		      GEN_INT (adj));
      x = emit_insn (x);
      adj = 0;
    }

  /* Given that we've just done all the hard work here we may as well use
     a calli to return.  */
  ubicom32_can_use_calli_to_ret = 1;
  emit_jump_insn (gen_return_internal (gen_rtx_REG (SImode, LINK_REGNO)));
}

void
ubicom32_expand_eh_return (rtx *operands)
{
  if (GET_CODE (operands[0]) != REG
      || REGNO (operands[0]) != EH_RETURN_STACKADJ_REGNO)
    {
      rtx sp = EH_RETURN_STACKADJ_RTX;
      emit_move_insn (sp, operands[0]);
      operands[0] = sp;
    }

  if (GET_CODE (operands[1]) != REG
      || REGNO (operands[1]) != EH_RETURN_HANDLER_REGNO)
    {
      rtx ra = EH_RETURN_HANDLER_RTX;
      emit_move_insn (ra, operands[1]);
      operands[1] = ra;
    }
}

/* Compute the offsets between eliminable registers.  */

int
ubicom32_initial_elimination_offset (int from, int to)
{
  ubicom32_layout_frame ();
  if (from == FRAME_POINTER_REGNUM && to == STACK_POINTER_REGNUM)
    return save_regs_size + crtl->outgoing_args_size;

  if (from == ARG_POINTER_REGNUM && to == FRAME_POINTER_REGNUM)
    return get_frame_size ()/* + save_regs_size */;

  if (from == ARG_POINTER_REGNUM && to == STACK_POINTER_REGNUM)
    return get_frame_size ()
	   + crtl->outgoing_args_size
	   + save_regs_size;

  return 0;
}

/* Return 1 if it is appropriate to emit `ret' instructions in the
   body of a function.  Do this only if the epilogue is simple, needing a
   couple of insns.  Prior to reloading, we can't tell how many registers
   must be saved, so return 0 then.  Return 0 if there is no frame
   marker to de-allocate.

   If NON_SAVING_SETJMP is defined and true, then it is not possible
   for the epilogue to be simple, so return 0.  This is a special case
   since NON_SAVING_SETJMP will not cause regs_ever_live to change
   until final, but jump_optimize may need to know sooner if a
   `return' is OK.  */

int
ubicom32_can_use_return_insn_p (void)
{
  if (! reload_completed || frame_pointer_needed)
    return 0;

  return 1;
}

/* Attributes and CC handling.  */

/* Handle an attribute requiring a FUNCTION_DECL; arguments as in
   struct attribute_spec.handler.  */
static tree
ubicom32_handle_fndecl_attribute (tree *node, tree name,
			      tree args ATTRIBUTE_UNUSED,
			      int flags ATTRIBUTE_UNUSED,
			      bool *no_add_attrs)
{
  if (TREE_CODE (*node) != FUNCTION_DECL)
    {
      warning ("`%s' attribute only applies to functions",
	       IDENTIFIER_POINTER (name));
      *no_add_attrs = true;
    }

  return NULL_TREE;
}

/* Update the condition code from the insn.  */

void
notice_update_cc (rtx exp, rtx insn)
{
  rtx set;

  CC_STATUS_INIT;
  return;

  switch (get_attr_cc (insn))
    {
    case CC_NONE:
      /* Insn does not affect CC at all.  */
      break;

    case CC_SET_Z:
      /* Insn sets the Z flag of CC to recog_data.operand[0].
	 N, V and C are unusable.  */
      CC_STATUS_INIT;
      set = single_set (insn);
      cc_status.value1 = SET_SRC (set);
      if (SET_DEST (set) != cc0_rtx)
	cc_status.value2 = SET_DEST (set);
      break;

    case CC_SET_ZN:
      /* Insn sets the Z and N flags of CC to recog_data.operand[0].
	 V and C are unusable.  */
      CC_STATUS_INIT;
      set = single_set (insn);
      cc_status.value1 = SET_SRC (set);
      if (SET_DEST (set) != cc0_rtx)
	cc_status.value2 = SET_DEST (set);
      break;

    case CC_COMPARE:
      /* The insn is a compare instruction.  */
      CC_STATUS_INIT;
      cc_status.value1 = SET_SRC (exp);
      break;

    case CC_CLOBBER:
      /* Insn doesn't leave CC in a usable state.  */
      CC_STATUS_INIT;
      break;

    default:
      abort ();
    }
}

/* A C expression that places additional restrictions on the register class to
   use when it is necessary to copy value X into a register in class CLASS.
   The value is a register class; perhaps CLASS, or perhaps another, smaller
   class.  On many machines, the following definition is safe:

        #define PREFERRED_RELOAD_CLASS(X,CLASS) CLASS

   Sometimes returning a more restrictive class makes better code.  For
   example, on the 68000, when X is an integer constant that is in range for a
   `moveq' instruction, the value of this macro is always `DATA_REGS' as long
   as CLASS includes the data registers.  Requiring a data register guarantees
   that a `moveq' will be used.

   If X is a `const_double', by returning `NO_REGS' you can force X into a
   memory constant.  This is useful on certain machines where immediate
   floating values cannot be loaded into certain kinds of registers.  */

enum reg_class
ubicom32_preferred_reload_class (rtx x, enum reg_class class)
{
  /* If a symbolic constant, HIGH or a PLUS is reloaded,
     it is most likely being used as an address, so
     prefer ADDRESS_REGS.  If 'class' is not a superset
     of ADDRESS_REGS, e.g. DATA_REGS, then reject this reload.  */
  if (GET_CODE (x) == PLUS
      || GET_CODE (x) == HIGH
      || GET_CODE (x) == LABEL_REF
      || GET_CODE (x) == SYMBOL_REF
      || GET_CODE (x) == CONST)
    {
      if (reg_class_subset_p (ADDRESS_REGS, class))
	return ADDRESS_REGS;

      return NO_REGS;
    }

  return class;
}

/* Function arguments and varargs.  */

int
ubicom32_reg_parm_stack_space (tree fndecl)
{
  return 0;
  
  if (fndecl
      && TYPE_ARG_TYPES (TREE_TYPE (fndecl)) != 0
      && (TREE_VALUE (tree_last (TYPE_ARG_TYPES (TREE_TYPE (fndecl)))) 
	  != void_type_node))
    return UBICOM32_FUNCTION_ARG_REGS * UNITS_PER_WORD;

  return 0;
}

/* Flush the argument registers to the stack for a stdarg function;
   return the new argument pointer.  */

rtx
ubicom32_builtin_saveregs (void)
{
  int regno;
  
  if (! cfun->stdarg)
    return 0;
  
  for (regno = UBICOM32_FUNCTION_ARG_REGS - 1; regno >= 0; --regno)
    emit_move_insn (gen_rtx_MEM (SImode,
				 gen_rtx_PRE_DEC (SImode,
						  stack_pointer_rtx)),
		    gen_rtx_REG (SImode, regno));
  
  return stack_pointer_rtx;
}

void
ubicom32_va_start (tree valist, rtx nextarg)
{
  std_expand_builtin_va_start (valist, nextarg);
}

rtx
ubicom32_va_arg (tree valist, tree type)
{
  HOST_WIDE_INT size, rsize;
  tree addr, incr, tmp;
  rtx addr_rtx;
  int indirect = 0;

  /* Round up sizeof(type) to a word.  */
  size = int_size_in_bytes (type);
  rsize = (size + UNITS_PER_WORD - 1) & -UNITS_PER_WORD;

  /* Large types are passed by reference.  */
  if (size > 8)
    {
      indirect = 1;
      size = rsize = UNITS_PER_WORD;
    }

  incr = valist;
  addr = incr = save_expr (incr);

  /* FIXME Nat's version - is it correct?  */
  tmp = fold_convert (ptr_type_node, size_int (rsize));
  tmp = build2 (PLUS_EXPR, ptr_type_node, incr, tmp);
  incr = fold (tmp);

  /* FIXME Nat's version - is it correct? */
  incr = build2 (MODIFY_EXPR, ptr_type_node, valist, incr);

  TREE_SIDE_EFFECTS (incr) = 1;
  expand_expr (incr, const0_rtx, VOIDmode, EXPAND_NORMAL);

  addr_rtx = expand_expr (addr, NULL, Pmode, EXPAND_NORMAL);

  if (size < UNITS_PER_WORD)
    emit_insn (gen_addsi3 (addr_rtx, addr_rtx,
			   GEN_INT (UNITS_PER_WORD - size)));

  if (indirect)
    {
      addr_rtx = force_reg (Pmode, addr_rtx);
      addr_rtx = gen_rtx_MEM (Pmode, addr_rtx);
      set_mem_alias_set (addr_rtx, get_varargs_alias_set ());
    }

  return addr_rtx;
}

void
init_cumulative_args (CUMULATIVE_ARGS *cum, tree fntype, rtx libname,
		      int indirect ATTRIBUTE_UNUSED)
{
  cum->nbytes = 0;

  if (!libname)
    {
      cum->stdarg = (TYPE_ARG_TYPES (fntype) != 0
		     && (TREE_VALUE (tree_last (TYPE_ARG_TYPES (fntype)))
			 != void_type_node));
    }
}

/* Return an RTX to represent where a value in mode MODE will be passed
   to a function.  If the result is 0, the argument will be pushed.  */

rtx
function_arg (CUMULATIVE_ARGS *cum, enum machine_mode mode, tree type,
	      int named ATTRIBUTE_UNUSED)
{
  rtx result = 0;
  int size, align;
  int nregs = UBICOM32_FUNCTION_ARG_REGS;
  
  /* Figure out the size of the object to be passed.  */
  if (mode == BLKmode)
    size = int_size_in_bytes (type);
  else
    size = GET_MODE_SIZE (mode);

  /* Figure out the alignment of the object to be passed.  */
  align = size;

  cum->nbytes = (cum->nbytes + 3) & ~3;

  /* Don't pass this arg via a register if all the argument registers
     are used up.  */
  if (cum->nbytes >= nregs * UNITS_PER_WORD)
    return 0;

  /* Don't pass this arg via a register if it would be split between
     registers and memory.  */
  result = gen_rtx_REG (mode, cum->nbytes / UNITS_PER_WORD);

  return result;
}

rtx
function_incoming_arg (CUMULATIVE_ARGS *cum, enum machine_mode mode, tree type,
		       int named ATTRIBUTE_UNUSED)
{
  if (cfun->stdarg)
    return 0;

  return function_arg (cum, mode, type, named);
}


/* Implement hook TARGET_ARG_PARTIAL_BYTES.

   Returns the number of bytes at the beginning of an argument that
   must be put in registers.  The value must be zero for arguments
   that are passed entirely in registers or that are entirely pushed
   on the stack.  */
static int
ubicom32_arg_partial_bytes (CUMULATIVE_ARGS *cum, enum machine_mode mode,
			    tree type, bool named ATTRIBUTE_UNUSED)
{
  int size, diff;

  int nregs = UBICOM32_FUNCTION_ARG_REGS;

  /* round up to full word */
  cum->nbytes = (cum->nbytes + 3) & ~3;

  if (targetm.calls.pass_by_reference (cum, mode, type, named))
      return 0;

  /* number of bytes left in registers */
  diff = nregs*UNITS_PER_WORD - cum->nbytes;

  /* regs all used up */
  if (diff <= 0)
    return 0;

  /* Figure out the size of the object to be passed.  */
  if (mode == BLKmode)
    size = int_size_in_bytes (type);
  else
    size = GET_MODE_SIZE (mode);

  /* enough space left in regs for size */
  if (size <= diff)
    return 0;

  /* put diff bytes in regs and rest on stack */
  return diff;

}

static bool
ubicom32_pass_by_reference (CUMULATIVE_ARGS *ca ATTRIBUTE_UNUSED,
			    enum machine_mode mode, const_tree type,
			    bool named ATTRIBUTE_UNUSED)
{
  int size;

  if (type)
    size = int_size_in_bytes (type);
  else
    size = GET_MODE_SIZE (mode);

  return size <= 0 || size > 8;
}

static bool
ubicom32_callee_copies (CUMULATIVE_ARGS *ca ATTRIBUTE_UNUSED,
			enum machine_mode mode, const_tree type,
			bool named ATTRIBUTE_UNUSED)
{
  int size;

  if (type)
    size = int_size_in_bytes (type);
  else
    size = GET_MODE_SIZE (mode);

  return size <= 0 || size > 8;
}
 
static bool
ubicom32_return_in_memory (const_tree type, const_tree fntype ATTRIBUTE_UNUSED)
{
  int size, mode;

  if (!type)
    return true;

  size = int_size_in_bytes(type);
  if (size > 8) 
    return true;

  mode = TYPE_MODE(type);
  if (mode == BLKmode)
    return true;

  return false;
}

/* The macros REG_OK_FOR..._P assume that the arg is a REG rtx
   and check its validity for a certain class.
   We have two alternate definitions for each of them.
   The usual definition accepts all pseudo regs; the other rejects
   them unless they have been allocated suitable hard regs.
   The symbol REG_OK_STRICT causes the latter definition to be used.

   Most source files want to accept pseudo regs in the hope that
   they will get allocated to the class that the insn wants them to be in.
   Source files for reload pass need to be strict.
   After reload, it makes no difference, since pseudo regs have
   been eliminated by then.  

   These assume that REGNO is a hard or pseudo reg number.
   They give nonzero only if REGNO is a hard reg of the suitable class
   or a pseudo reg currently allocated to a suitable hard reg.
   Since they use reg_renumber, they are safe only once reg_renumber
   has been allocated, which happens in local-alloc.c.  */

int
ubicom32_regno_ok_for_base_p (int regno, int strict)
{
  if ((regno >= FIRST_ADDRESS_REGNUM && regno <= STACK_POINTER_REGNUM) 
      || (!strict
	  && (regno >= FIRST_PSEUDO_REGISTER
	      || regno == ARG_POINTER_REGNUM))
      || (strict && (reg_renumber 
		     && reg_renumber[regno] >= FIRST_ADDRESS_REGNUM
		     && reg_renumber[regno] <= STACK_POINTER_REGNUM)))
    return 1;

  return 0;
}

int
ubicom32_regno_ok_for_index_p (int regno, int strict)
{
  if ((regno >= FIRST_DATA_REGNUM && regno <= LAST_DATA_REGNUM)
      || (!strict && regno >= FIRST_PSEUDO_REGISTER)
      || (strict && (reg_renumber 
		     && reg_renumber[regno] >= FIRST_DATA_REGNUM
		     && reg_renumber[regno] <= LAST_DATA_REGNUM)))
    return 1;

  return 0;
}

/* Returns 1 if X is a valid index register.  STRICT is 1 if only hard
   registers should be accepted.  Accept either REG or SUBREG where a
   register is valid.  */

static bool
ubicom32_is_index_reg (rtx x, int strict)
{
  if ((REG_P (x) && ubicom32_regno_ok_for_index_p (REGNO (x), strict))
      || (GET_CODE (x) == SUBREG && REG_P (SUBREG_REG (x))
	  && ubicom32_regno_ok_for_index_p (REGNO (SUBREG_REG (x)), strict)))
    return true;

  return false;
}

/* Return 1 if X is a valid index for a memory address.  */

static bool
ubicom32_is_index_expr (enum machine_mode mode, rtx x, int strict)
{
  /* Immediate index must be an unsigned 7-bit offset multiple of 1, 2
     or 4 depending on mode.  */
  if (CONST_INT_P (x))
    {
      switch (mode)
	{
	case QImode:
	  return satisfies_constraint_J (x);
	  
	case HImode:
	  return satisfies_constraint_K (x);

	case SImode:
	case SFmode:
	  return satisfies_constraint_L (x);

	case DImode:
	  return satisfies_constraint_L (x)
		 && satisfies_constraint_L (GEN_INT (INTVAL (x) + 4));
	  
	default:	  
	  return false;
	}
    }

  if (mode != SImode && mode != HImode && mode != QImode)
    return false;

  /* Register index scaled by mode of operand: REG + REG * modesize.
     Valid scaled index registers are:

     SImode	(mult (dreg) 4))
     HImode	(mult (dreg) 2))
     QImode	(mult (dreg) 1))  */
  if (GET_CODE (x) == MULT
      && ubicom32_is_index_reg (XEXP (x, 0), strict)
      && CONST_INT_P (XEXP (x, 1))
      && INTVAL (XEXP (x, 1)) == (HOST_WIDE_INT)GET_MODE_SIZE (mode))
    return true;

  /* REG + REG addressing is allowed for QImode.  */
  if (ubicom32_is_index_reg (x, strict) && mode == QImode)
    return true;

  return false;
}

/* Returns 1 if X is a valid index register.  STRICT is 1 if only hard
   registers should be accepted.  Accept either REG or SUBREG where a
   register is valid.  */

static bool
ubicom32_is_base_reg (rtx x, int strict)
{
  if ((REG_P (x) && ubicom32_regno_ok_for_base_p (REGNO (x), strict))
      || (GET_CODE (x) == SUBREG && REG_P (SUBREG_REG (x))
	  && ubicom32_regno_ok_for_base_p (REGNO (SUBREG_REG (x)), strict)))
    return true;

  return false;
}

/* Address validation.  */

int
ubicom32_legitimate_address (enum machine_mode mode, rtx x, int strict)
{
  if (TARGET_DEBUG_ADDRESS)
    {									
      fprintf (stderr, "\n==> GO_IF_LEGITIMATE_ADDRESS%s\n",
	       (strict) ? " (STRICT)" : "");
      debug_rtx (x);
    }									

  if (CONSTANT_ADDRESS_P (x))
    return 0;

  if (ubicom32_is_base_reg (x, strict)) 
    return 1;

  if ((GET_CODE (x) == POST_INC 
       || GET_CODE (x) == PRE_INC 
       || GET_CODE (x) == POST_DEC 
       || GET_CODE (x) == PRE_DEC)
      && GET_CODE (XEXP (x, 0)) == REG
      && ubicom32_is_base_reg (XEXP (x, 0), strict)
      && mode != DImode)
    return 1;

  if ((GET_CODE (x) == PRE_MODIFY || GET_CODE (x) == POST_MODIFY)
      && ubicom32_is_base_reg (XEXP (x, 0), strict)
      && GET_CODE (XEXP (x, 1)) == PLUS
      && rtx_equal_p (XEXP (x, 0), XEXP (XEXP (x, 1), 0))
      && CONST_INT_P (XEXP (XEXP (x, 1), 1))
      && mode != DImode)
    {
      HOST_WIDE_INT disp = INTVAL (XEXP (XEXP (x, 1), 1));
      switch (mode)
	{
	case QImode:
	  return disp >= -8 && disp <= 7;
	  
	case HImode:
	  return disp >= -16 && disp <= 14 && ! (disp & 1);
	  
	case SImode:
	  return disp >= -32 && disp <= 28 && ! (disp & 3);
	  
	default:
	  return 0;
	}
    }
  
  /* Accept base + index * scale.  */
  if (GET_CODE (x) == PLUS
      && ubicom32_is_base_reg (XEXP (x, 0), strict)
      && ubicom32_is_index_expr (mode, XEXP (x, 1), strict))
    return 1;

  /* Accept index * scale + base.  */
  if (GET_CODE (x) == PLUS
      && ubicom32_is_base_reg (XEXP (x, 1), strict)
      && ubicom32_is_index_expr (mode, XEXP (x, 0), strict))
    return 1;

  /* Accept (lo_sum (reg) (symbol_ref)) that can be used as a mem+7bits
     displacement operand:

     moveai a1, #%hi(SYM)
     move.4 d3, %lo(SYM)(a1)  */
  if (GET_CODE (x) == LO_SUM
      && ubicom32_is_base_reg (XEXP (x, 0), strict)
      && (GET_CODE (XEXP (x, 1)) == SYMBOL_REF
	  || GET_CODE (XEXP (x, 1)) == LABEL_REF /* FIXME: wrong */)
      && mode != DImode)
    return 1;

  if (TARGET_DEBUG_ADDRESS)
    fprintf (stderr, "\nNot a legitimate address.\n");

  return 0;
}

rtx
legitimize_address (rtx x, rtx oldx ATTRIBUTE_UNUSED,
		    enum machine_mode mode)
{
  rtx newx = NULL;

  /* Since the ubicom32 does not accept base+index addresses, we re-write them
     as base+index*scale and emit a shift operation to nullify the explicit
     scaling generated by the initial code generation phase.

     When optimizing, the two shift operations will be optimized away.  But
     at -O0 the code will still have them.  */
  if (GET_CODE (x) == PLUS)
    {
      if (REG_P (XEXP (x, 0)) && REG_P (XEXP (x, 1))
	  && (mode == SImode || mode == HImode))
	{
	  rtx undo_scale, new_base, new_index, old_base, old_index;
	  enum machine_mode addr_mode;

	  addr_mode = GET_MODE (x);
	  old_base = XEXP (x, 0);
	  old_index = XEXP (x, 1);

	  /* Create a new base+index*scale address.  */
	  newx = copy_rtx (x);
	  new_base = old_base;
	  new_index = gen_rtx_MULT (addr_mode, old_index,
				    GEN_INT (GET_MODE_SIZE (mode)));
	  XEXP (newx, 0) = new_base;
	  XEXP (newx, 1) = new_index;

	  /* Generate code to undo the explict scaling initially generated.  */
	  undo_scale
	    = gen_rtx_ASHIFTRT (addr_mode, old_index,
				GEN_INT (exact_log2 (GET_MODE_SIZE (mode))));
	  emit_insn (gen_rtx_SET (addr_mode, old_index, undo_scale));
	}
    }
  else if (GET_CODE (x) == SYMBOL_REF)
    {
      rtx tem = gen_reg_rtx (Pmode);
      
      emit_insn (gen_movsi_high (tem, x));
      newx = gen_rtx_LO_SUM (Pmode, tem, x);
    }
  return newx;
}

/* Compute a (partial) cost for rtx X.  Return true if the complete
   cost has been computed, and false if subexpressions should be
   scanned.  In either case, *TOTAL contains the cost result.  */

static bool
ubicom32_rtx_costs (rtx x, int code, int outer_code, int *total,
		    bool speed ATTRIBUTE_UNUSED)
{
  switch (code)
    {
    case CONST_INT:
      /* Larger constants that can be loaded via movei aren't too
         bad.  If we're just doing a set they cost nothing extra.  */
      if (satisfies_constraint_N (x))
	{
	  *total = COSTS_N_INSNS (1);
	  return true;
	}

      *total = COSTS_N_INSNS (2);
      return true;

    case CONST_DOUBLE:
      /* We don't optimize CONST_DOUBLEs well nor do we relax them well,
	 so their cost is very high.  */
      *total = COSTS_N_INSNS (6);
      return true;

    case CONST:
    case SYMBOL_REF:
    case MEM:
      *total = 0;
      return true;

    case IF_THEN_ELSE:
      /* Conditional branches based on CC0 are default cost, but
         ones based on anything else cost 2 instructions.  */
      if (GET_CODE (XEXP (XEXP (x, 0), 0)) == CC0)
        *total = COSTS_N_INSNS (1);
      else
        *total = COSTS_N_INSNS (2);
      return true;

    case LABEL_REF:
    case HIGH:
    case LO_SUM:
    case PLUS:
    case MINUS:
    case AND:
    case IOR:
    case XOR:
    case ASHIFT:
    case ASHIFTRT:
    case LSHIFTRT:
    case NEG:
    case NOT:
    case SIGN_EXTEND:
    case ZERO_EXTEND:
    case ZERO_EXTRACT:
    case COMPARE:
    case NE:
      if (outer_code == SET)
        *total = COSTS_N_INSNS (1);
      return true;

    case UMOD:
    case UDIV:
    case MOD:
    case DIV:
      if (outer_code == SET)
	*total = COSTS_N_INSNS (200);
      return true;

    case MULT:
      if (outer_code == SET)
	{
	  if (! ubicom32_v4)
	    *total = COSTS_N_INSNS (5);
	  else
	    *total = COSTS_N_INSNS (2);
	}
      return true;

    default:
      return false;
    }
}

/* Return 1 if ADDR can have different meanings depending on the machine
   mode of the memory reference it is used for or if the address is
   valid for some modes but not others.

   Autoincrement and autodecrement addresses typically have
   mode-dependent effects because the amount of the increment or
   decrement is the size of the operand being addressed.  Some machines
   have other mode-dependent addresses. Many RISC machines have no
   mode-dependent addresses.

   You may assume that ADDR is a valid address for the machine.  */

int
ubicom32_mode_dependent_address (rtx addr)
{
  if (GET_CODE (addr) == POST_INC 
      || GET_CODE (addr) == PRE_INC 
      || GET_CODE (addr) == POST_DEC 
      || GET_CODE (addr) == PRE_DEC 
      || GET_CODE (addr) == POST_MODIFY 
      || GET_CODE (addr) == PRE_MODIFY)
    return 1;

  return 0;
}

/* Miscellaneous.  */

int
ubicom32_check_split (rtx address, enum machine_mode mode)
{
  /* ??? This is the same check used in simple_memory_operand.
     We use it here because LO_SUM is not offsettable.  */
  if (GET_MODE_SIZE (mode) > (unsigned) UNITS_PER_WORD)
    return 0;

  if (GET_CODE (address) == SYMBOL_REF
      || (GET_CODE (address) == CONST
	  && GET_CODE (XEXP (address, 0)) == PLUS
	  && GET_CODE (XEXP (XEXP (address, 0), 0)) == SYMBOL_REF)
      || CONSTANT_ADDRESS_P (address))
    return 1;

  return 0;
}

static void
ubicom32_function_prologue (FILE *file, HOST_WIDE_INT size ATTRIBUTE_UNUSED)
{
  fprintf (file, "/* frame/pretend: %ld/%d save_regs: %d out_args: %d  %s */\n",
	   get_frame_size (), crtl->args.pretend_args_size,
	   save_regs_size, crtl->outgoing_args_size,
	   current_function_is_leaf ? "leaf" : "nonleaf");
}

static void
ubicom32_function_epilogue (FILE *file ATTRIBUTE_UNUSED,
			    HOST_WIDE_INT size ATTRIBUTE_UNUSED)
{
  ubicom32_reorg_completed = 0;  
}

/* See if we can remove this compare instruction because we've just
   executed a similar comparison. */

int
ubicom32_can_remove_this_compare_insn_p (rtx compare_insn)
{
  rtx comp_rtx;
  rtx insn;

  comp_rtx = PATTERN (compare_insn);

  for (insn = prev_nonnote_insn (compare_insn); insn; insn = prev_nonnote_insn (insn))
    {
      rtx set;

      if (JUMP_P (insn))
        {
          set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
	  if (set != NULL_RTX
	      && GET_CODE (XEXP (set, 0)) == PC
	      && GET_CODE (XEXP (set, 1)) == IF_THEN_ELSE
	      && GET_CODE (XEXP (XEXP (XEXP (set, 1), 0), 0)) == CC0
	      && CONST_INT_P (XEXP (XEXP (XEXP (set, 1), 0), 1))
	      && GET_CODE (XEXP (XEXP (set, 1), 1)) == LABEL_REF
	      && GET_CODE (XEXP (XEXP (set, 1), 2)) == PC)
	    continue;

	  return 0;
	}

      if (! NONJUMP_INSN_P (insn))
	return 0;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	return 0;

      if (GET_CODE (SET_DEST (set)) != CC0)
	return 0;

      if (rtx_equal_p (set, comp_rtx))
	return 1;

      return 0;
    }

  return 0;
}

/* Reverse-propagate reg move instructions.  Scan backwards through a
   function, looking at where we see a set between two regs where the
   source operand goes dead.  When we do we look backwards further to see
   if the source or destination operands are actually used before the
   source operand was itself set.  If we discover that there's no uses
   then we update the instruction where we set the source to set the final
   dest instead and delete the now-redundant set between the two.  */

static void
ubicom32_mdr_rev_prop_reg (void)
{
  rtx insn;

  /* We need to make sure we have correct REG_DEAD notes before starting
     here.  */
  df_clear_flags (DF_NO_INSN_RESCAN);
  df_note_add_problem ();
  df_scan_alloc (NULL);
  df_scan_blocks ();
  df_analyze ();

  for (insn = get_last_nonnote_insn ();
       insn;
       insn = prev_nonnote_insn (insn))
    {
      rtx set;
      rtx insn2;

      if (! NONJUMP_INSN_P (insn))
	continue;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	continue;

      if (! REG_P (SET_DEST (set))
	  || ! REG_P (SET_SRC (set))
	  || ! find_regno_note (insn, REG_DEAD, REGNO (SET_SRC (set))))
	continue;

      for (insn2 = prev_nonnote_insn (insn);
	   insn2;
	   insn2 = prev_nonnote_insn (insn2))
        {
	  rtx set2;

	  if (! NONJUMP_INSN_P (insn2))
	    break;

          set2 = (GET_CODE (PATTERN (insn2)) == SET) ? PATTERN (insn2) : NULL_RTX;
	  if (set2 == NULL_RTX)
	    break;

	  if (rtx_equal_p (SET_DEST (set2), SET_SRC (set)))
	    {
	      if (reg_overlap_mentioned_p (SET_DEST (set), SET_SRC (set2)))
		break;

	      if (validate_replace_rtx_part (SET_DEST (set2),
				      	     SET_DEST (set),
					     &XEXP (set2, 0), insn2))
	        SET_INSN_DELETED (insn);

	      break;
	    }

	  if (reg_overlap_mentioned_p (SET_DEST (set), set2))
	    break;

	  if (reg_overlap_mentioned_p (SET_SRC (set), set2))
	    break;
	}
    }
}

/* Assist the following function, ubicom32_mdr_fwd_prop_reg ().  */

static void
ubicom32_mdr_fwd_prop_reg_1 (rtx first_insn, rtx orig, rtx equiv)
{
  rtx try_insn;

  for (try_insn = next_nonnote_insn (first_insn);
       try_insn;
       try_insn = next_nonnote_insn (try_insn))
    {
      rtx set;
      rtx note;
      rtx dest;

      /* Look at if we a jump of some form.  If we do then try to continue
         propagating the move at the jump target too.  */
      if (JUMP_P (try_insn) && JUMP_LABEL (try_insn))
	{
	  rtx target_insn = JUMP_LABEL (try_insn);
	  rtx pat = PATTERN (try_insn);
	  int nuses = LABEL_NUSES (target_insn);

	  /* We need to look at continuing our move propagation at our branch
	     target site, but must be careful that it's not disappeared!  */
	  if (! NOTE_P (target_insn)
	      && GET_CODE (pat) == SET
	      && nuses == 1
	      && prev_nonnote_insn (target_insn)
	      && BARRIER_P (prev_nonnote_insn (target_insn)))
	    ubicom32_mdr_fwd_prop_reg_1 (target_insn, orig, equiv);
	}

      if ((! JUMP_P (try_insn)) && (! NONJUMP_INSN_P (try_insn)))
	break;

      set = (GET_CODE (PATTERN (try_insn)) == SET) ? PATTERN (try_insn) : NULL_RTX;
      if (set == NULL_RTX)
	break;

      if (GET_MODE_SIZE (GET_MODE (SET_DEST (set))) > GET_MODE_SIZE (SImode))
	break;

      validate_replace_rtx_part (orig, equiv, &XEXP (set, 1), try_insn);

      note = find_regno_note (try_insn, REG_DEAD, REGNO (orig));
      if (note)
        remove_note (try_insn, note);

      /* Decide if that's as far as we go now! */
      dest = SET_DEST (set);

      if (GET_CODE (dest) == ZERO_EXTRACT
	  || GET_CODE (dest) == SIGN_EXTRACT)
	dest = XEXP (dest, 0);

      /* If our destination RTX is mentioned or equivalent to our equivalent
         or original register then we can't continue.  */
      if (reg_overlap_mentioned_p (dest, equiv)
	  || reg_overlap_mentioned_p (dest, orig))
	break;

      /* If we've just written to memory and our equivalence is a memory
         expression then make a defensive assumption that we must stop here.
	 Proper alias analysis would allow us to make more progress.  */
      if (MEM_P (equiv) && MEM_P (SET_DEST (set)))
	break;
    }
}

/* Try propagating register move instructions forwards.  It may be that we
   can replace a register use with an equivalent expression that already
   holds the same value and thus allow one or more register loads to
   be eliminated. */

static void
ubicom32_mdr_fwd_prop_reg (void)
{
  rtx insn;

  for (insn = get_first_nonnote_insn ();
       insn;
       insn = next_nonnote_insn (insn))
    {
      rtx set;

      if (! NONJUMP_INSN_P (insn))
	continue;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	continue;

      /* If we're not setting a data register then we're not interested.  */
      if (! ubicom32_data_register_operand (SET_DEST (set),
					    GET_MODE (SET_SRC (set))))
	continue;

      /* If we've got an address register as our equivalent then we're not
         interested at the moment because of the potential for uses of an
	 address register with post/pre
	 incrementing/decrementing/modification.  */
      if (ubicom32_address_register_operand (SET_SRC (set),
					     GET_MODE (SET_SRC (set))))
	continue;

      /* If our data register isn't being set to another REG or a simple MEM
         then we're also not interested.  By simple MEM we mean one that
	 doesn't use post/pre incrementing/decrementing/modification and
	 isn't volatile.  */
      if (! (REG_P (SET_SRC (set))
	     || (MEM_P (SET_SRC (set))
		 && ! MEM_VOLATILE_P (SET_SRC (set))
		 && ! ubicom32_mode_dependent_address (XEXP (SET_SRC (set),
		 				       0)))))
	continue;

      /* Is there an overlap between our destination and source?  If yes
         then that's no good either.  */
      if (reg_overlap_mentioned_p (SET_DEST (set), SET_SRC (set)))
	continue;

      /* If we're dealing with more than a word then that's a problem
         too.  */
      if (GET_MODE_SIZE (GET_MODE (SET_SRC (set))) > GET_MODE_SIZE (SImode))
	continue;

      ubicom32_mdr_fwd_prop_reg_1 (insn, SET_DEST (set), SET_SRC (set));
    }

  df_clear_flags (DF_NO_INSN_RESCAN);
  df_note_add_problem ();
  df_scan_alloc (NULL);
  df_scan_blocks ();
  df_analyze ();

  for (insn = get_first_nonnote_insn ();
       insn;
       insn = next_nonnote_insn (insn))
    {
      rtx set;
      rtx note;

      if (! NONJUMP_INSN_P (insn))
	continue;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	continue;

      if (!nonimmediate_operand (SET_SRC (set), GET_MODE (set)))
	continue;

      note = find_regno_note (insn, REG_UNUSED, REGNO (SET_DEST (set)));
      if (note)
        SET_INSN_DELETED (insn);
    }
}

static void
ubicom32_mdr_rev_prop_volatile (void)
{
  rtx insn;

  /* We need to make sure we have correct REG_DEAD notes before starting
     here.  */
  df_clear_flags (DF_NO_INSN_RESCAN);
  df_note_add_problem ();
  df_scan_alloc (NULL);
  df_scan_blocks ();
  df_analyze ();

  for (insn = get_last_nonnote_insn ();
       insn;
       insn = prev_nonnote_insn (insn))
    {
      rtx set;
      rtx set2;
      rtx set2_src;
      rtx insn2;

      if (! NONJUMP_INSN_P (insn))
	continue;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	continue;

      /* Look for a set of a simple volatile MEM from a REG where the REG
         goes dead in the operation.  By simple MEM we mean one that
	 doesn't use post/pre incrementing/decrementing/modification.  */
      if (! REG_P (SET_SRC (set))
	  || ! find_regno_note (insn, REG_DEAD, REGNO (SET_SRC (set)))
          || ! MEM_P (SET_DEST (set))
	  || ! MEM_VOLATILE_P (SET_DEST (set))
	  || ubicom32_mode_dependent_address (XEXP (SET_DEST (set), 0)))
	continue;

      insn2 = prev_nonnote_insn (insn);
      if (! insn2)
	continue;

      if (! NONJUMP_INSN_P (insn2))
	continue;

      set2 = (GET_CODE (PATTERN (insn2)) == SET) ? PATTERN (insn2) : NULL_RTX;
      if (set2 == NULL_RTX)
        continue;

      set2_src = SET_SRC (set2);
      if (GET_CODE (set2_src) != AND
	  && GET_CODE (set2_src) != IOR
	  && GET_CODE (set2_src) != XOR
	  && GET_CODE (set2_src) != PLUS
	  && GET_CODE (set2_src) != MINUS)
	continue;

      if (! rtx_equal_p (SET_DEST (set2), SET_SRC (set)))
	continue;

      if (validate_replace_rtx_part (SET_DEST (set2),
				     SET_DEST (set),
				     &XEXP (set2, 0), insn2))
	SET_INSN_DELETED (insn);
    }
}

/* Scan for loads and stores of volatile memory locations that immediately
   preceed or follow simple set operations and where the register involved
   immediately goes dead.  Where these occur see if we can replace the
   register with the memory reference.  */

static void
ubicom32_mdr_fwd_prop_volatile (void)
{
  rtx insn;

  /* We need to make sure we have correct REG_DEAD notes before starting
     here.  */
  df_clear_flags (DF_NO_INSN_RESCAN);
  df_note_add_problem ();
  df_scan_alloc (NULL);
  df_scan_blocks ();
  df_analyze ();

  for (insn = get_first_nonnote_insn ();
       insn;
       insn = next_nonnote_insn (insn))
    {
      rtx set;
      rtx set2;
      rtx set2_src;
      rtx insn2;
      rtx note;

      if (! NONJUMP_INSN_P (insn))
	continue;

      set = (GET_CODE (PATTERN (insn)) == SET) ? PATTERN (insn) : NULL_RTX;
      if (set == NULL_RTX)
	continue;

      /* Look for a set of a REG from a simple volatile MEM.  By simple MEM
         we mean one that doesn't use post/pre incrementing/decrementing
	 /modification.  */
      if (! REG_P (SET_DEST (set))
	  || GET_MODE (SET_DEST (set)) == QImode
	  || GET_MODE (SET_DEST (set)) == HImode
          || ! MEM_P (SET_SRC (set))
	  || ! MEM_VOLATILE_P (SET_SRC (set))
	  || ubicom32_mode_dependent_address (XEXP (SET_SRC (set), 0)))
	continue;

      insn2 = next_nonnote_insn (insn);
      if (! insn2)
	continue;

      if (! INSN_P (insn2))
	continue;

      set2 = (GET_CODE (PATTERN (insn2)) == SET) ? PATTERN (insn2) : NULL_RTX;
      if (set2 == NULL_RTX)
	continue;

      note = find_regno_note (insn2, REG_DEAD, REGNO (SET_DEST (set)));
      if (!note)
	continue;

      set2_src = SET_SRC (set2);
      if (GET_CODE (set2_src) != AND
	  && GET_CODE (set2_src) != IOR
	  && GET_CODE (set2_src) != XOR
	  && GET_CODE (set2_src) != PLUS
	  && GET_CODE (set2_src) != MINUS)
	continue;

      if (! rtx_equal_p (XEXP (set2_src, 0), SET_DEST (set))
	  && ! rtx_equal_p (XEXP (set2_src, 1), SET_DEST (set)))
	continue;

      if (validate_replace_rtx_part (SET_DEST (set), SET_SRC (set),
				     &XEXP (set2, 1), insn2))
	{
	  remove_note (insn2, note);
	  SET_INSN_DELETED (insn);
	}
    }
}

/* Replace some code sequences with others that set condition code bits
   in useful ways so that we can eliminate instructions.  */

static void
ubicom32_mdr_cond_jump_peephole (void)
{
  rtx insn;

  for (insn = get_first_nonnote_insn ();
       insn;
       insn = next_nonnote_insn (insn))
    {
      rtx set;
      rtx insn2;
      rtx set2;
      rtx set2src;
      rtx insn3;
      rtx set3;
      rtx set3op;

      /* All of the patterns we're interested in involve a set instruction,
	 followed by a CC0 setter and then a conditional jump so we may as
	 well just look for those sequences first.  */
      if (! NONJUMP_INSN_P (insn))
	continue;

      set = single_set (insn);
      if (! set)
	continue;

      insn2 = next_nonnote_insn (insn);
      if (! insn2)
	continue;

      set2 = single_set (insn2);
      if (! set2)
	continue;

      if (! sets_cc0_p (set2))
	continue;

      set2src = SET_SRC (set2);

      insn3 = next_nonnote_insn (insn2);
      if (! insn3)
	continue;

      if (! any_condjump_p (insn3))
	continue;

      set3 = single_set (insn3);
      set3op = XEXP (SET_SRC (set3), 0);

      /* Look for another type of movsi followed by a compare
         with zero of either the source or destination operand.  */
      if (nonimmediate_operand (SET_DEST (set), SImode)
	  && GET_MODE (SET_DEST (set)) == SImode
	  && ubicom32_data_register_operand (SET_SRC (set), SImode)
	  && (rtx_equal_p (SET_DEST (set), set2src)
	      || rtx_equal_p (SET_SRC (set), set2src))
	  && (GET_CODE (set3op) == EQ
	      || GET_CODE (set3op) == NE)
	  && GET_CODE (XEXP (set3op, 0)) == CC0
	  && rtx_equal_p (XEXP (set3op, 1), const0_rtx))
	{
	  emit_insn_before (gen_movsi_and_cmpsi_const_int_0_2 (
			      SET_SRC (set),
			      SET_DEST (set)),
			    insn3);
	  delete_insn (insn2);
	  delete_insn (insn);
	  continue;
	}

      /* Look for an addsi3 followed by a compare with zero.  The add.4
	 opcode sets all flags in the same way as the compare.  */
// XXX - we've restricted this to NE and EQ for now - need to look at condition codes!
      if (nonimmediate_operand (SET_DEST (set), SImode)
	  && GET_MODE (SET_DEST (set)) == SImode
	  && GET_CODE (SET_SRC (set)) == PLUS
	  && ubicom32_data_register_operand (XEXP (SET_SRC (set), 0), SImode)
	  && ubicom32_arith_operand (XEXP (SET_SRC (set), 1), SImode)
	  && rtx_equal_p (SET_DEST (set), set2src)
	  && (GET_CODE (set3op) == EQ
	      || GET_CODE (set3op) == NE)
	  && GET_CODE (XEXP (set3op, 0)) == CC0
	  && rtx_equal_p (XEXP (set3op, 1), const0_rtx))
	{
	  rtx note = NULL_RTX;

	  if (REG_P (SET_DEST (set2)))
	    note = find_regno_note (insn2, REG_DEAD,
			    	    REGNO (SET_DEST (set2)));
	  if (note != NULL_RTX)
	    emit_insn_before (gen_addsi3_and_cmpsi_const_int_0_1 (
			        XEXP (SET_SRC (set), 0),
			        XEXP (SET_SRC (set), 1)),
			      insn3);
	  else
	    emit_insn_before (gen_addsi3_and_cmpsi_const_int_0_2 (
			        SET_DEST (set),
			        XEXP (SET_SRC (set), 0),
			        XEXP (SET_SRC (set), 1)),
			      insn3);
	  delete_insn (insn2);
	  delete_insn (insn);
	  continue;
	}
    }
}

static void
ubicom32_machine_dependent_reorg (void)
{
  if (optimize_size || optimize >= 1)
    {
//      ubicom32_mdr_rev_prop_reg ();
//      ubicom32_mdr_fwd_prop_reg ();
      ubicom32_mdr_rev_prop_volatile ();
      ubicom32_mdr_fwd_prop_volatile ();

      /* Implement a few conditional jump peepholes.  It would be easier
         to do these with define_peephole patterns if we could get at the
         branch probabilities but unfortunately we can't!  */
      ubicom32_mdr_cond_jump_peephole ();

      delete_trivially_dead_insns (get_insns(), max_reg_num());
    }

  ubicom32_reorg_completed = 1;
}

void
ubicom32_output_cond_jump (rtx insn, rtx cond, rtx target)
{
  rtx note;
  int mostly_false_jump;
  rtx pattern;
  rtx cc_setter;
  rtx xoperands[2];
  rtx x = NULL;
  enum machine_mode cc0_mode0;
  enum machine_mode cc0_mode1;
  rtx set_src;

  cc_setter = prev_cc0_setter (insn);
  if (! cc_setter)
    abort ();

  pattern = PATTERN (cc_setter);
  if (GET_CODE (pattern) == PARALLEL)
    {
      int j;

      for (j = 0; j < XVECLEN (pattern, 0); j++)
	{
	  rtx px = XVECEXP (pattern, 0, j);

	  if (GET_CODE (px) == SET
	      && GET_CODE (SET_DEST (px)) == CC0)
	    {
	      x = px;
	      break;
	    }
	}
    }
  else
    x = pattern;

  if (! x)
    abort ();

  note = find_reg_note (insn, REG_BR_PROB, 0);
  mostly_false_jump = !note || (INTVAL (XEXP (note, 0))
				<= REG_BR_PROB_BASE / 2);

  xoperands[0] = target;
  xoperands[1] = cond;

  /* Look at the source of the CC0 setter.  We need to work out what mode
    we're basing our comparisons on.  */
  set_src = SET_SRC (x);
  if (GET_CODE (set_src) != COMPARE)
    {
      cc0_mode0 = GET_MODE (set_src);
      cc0_mode1 = VOIDmode;
    }
  else
    {
      cc0_mode0 = GET_MODE (XEXP (set_src, 0));
      cc0_mode1 = GET_MODE (XEXP (set_src, 1));
    }

  if (cc0_mode0 == DImode || cc0_mode1 == DImode
      || cc0_mode0 == SImode || cc0_mode1 == SImode)
    {
      if (mostly_false_jump)
        output_asm_insn ("jmp%b1.w.f\t%0", xoperands);
      else
        output_asm_insn ("jmp%b1.w.t\t%0", xoperands);
      return;
    }

  if (cc0_mode0 == HImode || cc0_mode1 == HImode
      || cc0_mode0 == QImode || cc0_mode1 == QImode)
    {
      if (mostly_false_jump)
        output_asm_insn ("jmp%b1.s.f\t%0", xoperands);
      else
        output_asm_insn ("jmp%b1.s.t\t%0", xoperands);
      return;
    }

  abort ();
}

void
ubicom32_output_if_then_else_jcc (rtx insn, rtx cond, enum machine_mode jcc_mode, rtx target)
{
  rtx note;
  int mostly_false_jump;
  rtx xoperands[2];

  note = find_reg_note (insn, REG_BR_PROB, 0);
  mostly_false_jump = !note || (INTVAL (XEXP (note, 0))
				<= REG_BR_PROB_BASE / 2);

  xoperands[0] = target;
  xoperands[1] = cond;

  if (jcc_mode == DImode || jcc_mode == SImode)
    {
      if (mostly_false_jump)
        output_asm_insn ("jmp%b1.w.f\t%0", xoperands);
      else
        output_asm_insn ("jmp%b1.w.t\t%0", xoperands);
      return;
    }

  if (jcc_mode == HImode || jcc_mode == QImode)
    {
      if (mostly_false_jump)
        output_asm_insn ("jmp%b1.s.f\t%0", xoperands);
      else
        output_asm_insn ("jmp%b1.s.t\t%0", xoperands);
      return;
    }

  abort ();
}

/* Return non-zero if FUNC is a naked function.  */

static int
ubicom32_naked_function_p (void)
{
  return lookup_attribute ("naked", DECL_ATTRIBUTES (current_function_decl)) != NULL_TREE;
}

/* Return an RTX indicating where the return address to the
   calling function can be found.  */
rtx
ubicom32_return_addr_rtx (int count, rtx frame ATTRIBUTE_UNUSED)
{
  if (count != 0)
    return NULL_RTX;

  return get_hard_reg_initial_val (Pmode, LINK_REGNO);
}

/*
 * ubicom32_readonly_data_section: This routtine handles code
 * at the start of readonly data sections
 */
static void
ubicom32_readonly_data_section (const void *data ATTRIBUTE_UNUSED)
{
  static int num = 0;
  if (in_section == readonly_data_section){
    fprintf (asm_out_file, "%s", DATA_SECTION_ASM_OP);
    if (flag_data_sections){
      fprintf (asm_out_file, ".rodata%d", num);
      fprintf (asm_out_file, ",\"a\"");
    }
    fprintf (asm_out_file, "\n");
  }
  num++;
}

/*
 * ubicom32_text_section: not in readonly section
 */
static void
ubicom32_text_section(const void *data ATTRIBUTE_UNUSED)
{
  fprintf (asm_out_file, "%s\n", TEXT_SECTION_ASM_OP);
}

/*
 * ubicom32_data_section: not in readonly section
 */
static void
ubicom32_data_section(const void *data ATTRIBUTE_UNUSED)
{
  fprintf (asm_out_file, "%s\n", DATA_SECTION_ASM_OP);
}

/*
 * ubicom32_asm_init_sections: This routine implements special
 * section handling
 */
static void
ubicom32_asm_init_sections(void)
{
  text_section = get_unnamed_section(SECTION_CODE, ubicom32_text_section, NULL);

  data_section = get_unnamed_section(SECTION_WRITE, ubicom32_data_section, NULL);

  readonly_data_section = get_unnamed_section(0, ubicom32_readonly_data_section, NULL);
}

/*
 * ubicom32_profiler:  This routine would call
 * mcount to support prof and gprof if mcount
 * was supported. Currently, do nothing.
 */
void
ubicom32_profiler(void)
{
}

