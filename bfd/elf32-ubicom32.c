/* Ubicom32 specific support for 32-bit ELF
   Copyright 2000 Free Software Foundation, Inc.

This file is part of BFD, the Binary File Descriptor library.

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.  */

#include <string.h>
#include "bfd.h"
#include "sysdep.h"
#include "libbfd.h"
#include "elf-bfd.h"
#include "elf/ubicom32.h"
#include "elf/dwarf2.h"

/* Call offset = signed 24bit word offset
   => 26bit signed byte offset.  */
#define UBICOM32_CALL_MAX_POS_OFFS ((1 << 25) - 1)
#define UBICOM32_CALL_MAX_NEG_OFFS (-(1 << 25))

#define UNDEFINED_SYMBOL (~(bfd_vma)0)
#define BASEADDR(SEC) ((SEC)->output_section->vma + (SEC)->output_offset)

struct debugLineInfo {
  unsigned int startOffset;
  unsigned int length;
  char *sectionName;
  unsigned int startRelocIndex;
  unsigned int endRelocIndex;
  unsigned int discard;
};

struct debugLineInfoHeader {
  unsigned int numEntries;
  struct debugLineInfo linfo[1];
};

/* we want RELA relocations, not REL */
#undef USE_REL
#define USE_RELA

static bfd_reloc_status_type ubicom32_elf_generic_reloc
  PARAMS ((bfd *abfd, arelent *reloc_entry, asymbol *symbol, PTR data,
	   asection *input_section, bfd *output_bfd, char **error_message));
static bfd_reloc_status_type ubicom32_elf_relocate_hi16
  PARAMS ((bfd *,  Elf_Internal_Rela *, bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo16
  PARAMS ((bfd *,  Elf_Internal_Rela *, bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_hi24 
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_s 
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_2_s 
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_4_s 
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_d
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_2_d
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo7_4_d
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_pcrel24 
  PARAMS ((bfd *, asection *, Elf_Internal_Rela *, bfd_byte *, bfd_vma));
static bfd_reloc_status_type ubicom32_elf_relocate_lo_calli 
  PARAMS ((bfd *,  Elf_Internal_Rela *,   bfd_byte *, bfd_vma, int));

static void ubicom32_info_to_howto_rela
  PARAMS ((bfd *, arelent *, Elf_Internal_Rela *));

static reloc_howto_type * ubicom32_reloc_type_lookup
  PARAMS ((bfd *abfd, bfd_reloc_code_real_type code));

static bfd_vma symbol_value
  PARAMS ((bfd *, Elf_Internal_Rela *));
static Elf_Internal_Shdr *file_symtab_hdr
  PARAMS ((bfd *));
static Elf_Internal_Sym *file_isymbuf
  PARAMS ((bfd *));
static Elf_Internal_Rela *section_relocs
  PARAMS ((bfd *, asection *));
static bfd_byte *section_contents
  PARAMS ((bfd *, asection *));
static bfd_boolean ubicom32_elf_relax_section
  PARAMS ((bfd *, asection *, struct bfd_link_info *, bfd_boolean *));
static bfd_boolean ubicom32_elf_relax_calli
  PARAMS ((bfd *, asection *, bfd_boolean *));
static bfd_boolean ubicom32_elf_relax_delete_bytes
  PARAMS ((bfd *, asection *, bfd_vma, int));
static void adjust_sec_relocations
  PARAMS ((bfd *, asection *, asection *, bfd_vma, int));
static void adjust_all_relocations
  PARAMS ((bfd *, asection *, bfd_vma, int));

static bfd_reloc_status_type ubicom32_final_link_relocate
  PARAMS ((reloc_howto_type *, bfd *, asection *, bfd_byte *,
	   Elf_Internal_Rela *, bfd_vma));
static bfd_boolean ubicom32_elf_relocate_section
  PARAMS ((bfd *, struct bfd_link_info *, bfd *, asection *,
	   bfd_byte *, Elf_Internal_Rela *, Elf_Internal_Sym *,
	   asection **));

static bfd_boolean ubicom32_elf_gc_sweep_hook
  PARAMS ((bfd *, struct bfd_link_info *, asection *, const
	   Elf_Internal_Rela *));
static asection * ubicom32_elf_gc_mark_hook
  PARAMS ((asection *, struct bfd_link_info *, Elf_Internal_Rela *, struct
	   elf_link_hash_entry *, Elf_Internal_Sym *));
static bfd_boolean ubicom32_elf_check_relocs
  PARAMS ((bfd *, struct bfd_link_info *, asection *,
	   const Elf_Internal_Rela *));
extern bfd_boolean ubicom32_elf_discard_info
  PARAMS ((bfd *, struct elf_reloc_cookie *, struct bfd_link_info *));

static bfd_boolean ubicom32_elf_object_p PARAMS ((bfd *));
static bfd_boolean ubicom32_elf_set_private_flags PARAMS ((bfd *, flagword));
static bfd_boolean ubicom32_elf_copy_private_bfd_data PARAMS ((bfd *, bfd *));
static bfd_boolean ubicom32_elf_merge_private_bfd_data PARAMS ((bfd *, bfd *));
static bfd_boolean ubicom32_elf_print_private_bfd_data PARAMS ((bfd *, PTR));

//static unsigned long read_unsigned_leb128 (bfd *, char *, unsigned int *);

//static long read_signed_leb128 (bfd *, char *, unsigned int *);

/* read dwarf information from a buffer */

#define UBICOM32_HOWTO(t,rs,s,bs,pr,bp,name,sm,dm) \
    HOWTO(t,			/* type */ \
	  rs,			/* rightshift */ \
	  s,			/* size (0 = byte, 1 = short, 2 = long) */ \
	  bs,			/* bitsize */ \
	  pr,			/* pc_relative */ \
	  bp,			/* bitpos */ \
	  complain_overflow_bitfield,	/* complain_on_overflow */ \
	  ubicom32_elf_generic_reloc,	/* special_function */ \
	  name,			/* name */ \
	  FALSE,		/* partial_inplace */ \
	  sm,			/* src_mask */ \
	  dm,			/* dst_mask */ \
	  pr)			/* pcrel_offset */

/* Special Note:  For addresses, we must always zero out the top byte of a
                  address because the harvard address space is represented as
                  a single virtual address space that uses the top byte to denote
                  whether the address belongs in the data or program space.  This is
                  done to accomodate GDB which cannot handle program and data addresses
                  overlapping.                                                       */

static reloc_howto_type ubicom32_elf_howto_table [] =
{
  /* This reloc does nothing.  */
  UBICOM32_HOWTO (R_UBICOM32_NONE, 0,	2, 32, FALSE, 0, "R_UBICOM32_NONE", 0, 0),

  /* A 16 bit absolute relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_16, 0, 1, 16, FALSE, 0,	"R_UBICOM32_16", 0, 0xffff),

  /* A 32 bit absolute relocation.  Must zero top byte of virtual address. */
  UBICOM32_HOWTO (R_UBICOM32_32, 0, 2, 32, FALSE, 0, "R_UBICOM32_32", 0, 0xffffffff),

  /* A 16 bit indirect relocation, low 16 bits of 32 */
  UBICOM32_HOWTO (R_UBICOM32_LO16, 0, 2, 16, FALSE, 0, "R_UBICOM32_LO16", 0x0, 0x0000ffff),

  /* A 16 bit indirect relocation, high 16 bits of 32 - must zero top byte of virtual address */
  UBICOM32_HOWTO (R_UBICOM32_HI16, 0, 2, 16, FALSE, 0, "R_UBICOM32_HI16", 0x0, 0x0000ffff),

  /* A 21 bit relative relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_21_PCREL, 2, 2, 21, TRUE, 0, "R_UBICOM32_21_PCREL", 0x0, 0x001fffff),

  /* A 24 bit relative relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_24_PCREL, 2, 2, 24, TRUE, 0, "R_UBICOM32_24_PCREL", 0x0, 0x071fffff),
  
  /* A 24 bit indirect relocation, bits 31:7 - assume top byte zero. */
  UBICOM32_HOWTO (R_UBICOM32_HI24, 7, 2, 24, FALSE, 0, "R_UBICOM32_HI24", 0x0, 0x0001ffff),

  /* A source operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_S, 0, 2, 7, FALSE, 0, "R_UBICOM32_LO7_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_2_S, 1, 2, 7, FALSE, 0, "R_UBICOM32_LO7_2_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_4_S, 2, 2, 7, FALSE, 0, "R_UBICOM32_LO7_4_S", 0x0, 0x0000031f),

  /* A destination operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_D, 0, 2, 7, FALSE, 0, "R_UBICOM32_LO7_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_2_D, 1, 2, 7, FALSE, 0, "R_UBICOM32_LO7_2_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_4_D, 2, 2, 7, FALSE, 0, "R_UBICOM32_LO7_4_D", 0x0, 0x031f0000),

  /* A 32 bit absolute relocation in debug section.  Must retain top byte of virtual address. */
  UBICOM32_HOWTO (R_UBICOM32_32_HARVARD, 0, 2, 32, FALSE, 0, "R_UBICOM32_32_HARVARD", 0, 0xffffffff),

  /* A calli offset operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO7_CALLI, 2, 2, 7, FALSE, 0, "R_UBICOM32_LO7_CALLI", 0x0, 0x071f071f),

  /* A calli offset operand low 18 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_LO16_CALLI, 2, 2, 16, FALSE, 0, "R_UBICOM32_LO16_CALLI", 0x0, 0x071f071f),

  /* A 24 bit indirect relocation, bits 31:7 - assume top byte zero. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_HI24, 7, 2, 24, FALSE, 0, "R_UBICOM32_GOT_HI24", 0x0, 0x0001ffff),

  /* A source operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_S, 0, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_2_S, 1, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_2_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_4_S, 2, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_4_S", 0x0, 0x0000031f),

  /* A destination operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_D, 0, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_2_D, 1, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_2_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_4_D, 2, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_4_D", 0x0, 0x031f0000),

  /* A 24 bit indirect relocation, bits 31:7 - assume top byte zero. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_HI24, 7, 2, 24, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_HI24", 0x0, 0x0001ffff),

  /* A source operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_S, 0, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_2_S, 1, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_2_S", 0x0, 0x0000031f),

  /* A source operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_4_S, 2, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_4_S", 0x0, 0x0000031f),

  /* A destination operand low 7 bit indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_D, 0, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_2_D, 1, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_2_D", 0x0, 0x031f0000),

  /* A destination operand low 7 bit .2 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_4_D, 2, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_4_D", 0x0, 0x031f0000),

  /* A calli offset operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_GOT_LO7_CALLI, 2, 2, 7, FALSE, 0, "R_UBICOM32_GOT_LO7_CALLI", 0x0, 0x071f071f),

  /* A calli offset operand low 7 bit .4 insn indirect relocation. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOT_LO7_CALLI, 2, 2, 7, FALSE, 0, "R_UBICOM32_FUNCDESC_GOT_LO7_CALLI", 0x0, 0x071f071f),

  /* A 32 bit absolute relocation.  Must zero top byte of virtual address. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_VALUE, 0, 2, 32, FALSE, 0, "R_UBICOM32_FUNCDESC_VALUE", 0, 0xffffffff),

  /* A 32 bit absolute relocation.  Must zero top byte of virtual address. */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC, 0, 2, 32, FALSE, 0, "R_UBICOM32_FUNCDESC", 0, 0xffffffff),

  /* A 16 bit absolute relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_GOTOFFSET_LO, 0, 1, 16, FALSE, 0,	"R_UBICOM32_GOTOFFSET_LO", 0, 0xffff),

  /* A 16 bit absolute relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_GOTOFFSET_HI, 0, 1, 16, FALSE, 0,	"R_UBICOM32_GOTOFFSET_HI", 0, 0xffff),

  /* A 16 bit absolute relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOTOFFSET_LO, 0, 1, 16, FALSE, 0,	"R_UBICOM32_FUNCDESC_GOTOFFSET_LO", 0, 0xffff),

  /* A 16 bit absolute relocation.  */
  UBICOM32_HOWTO (R_UBICOM32_FUNCDESC_GOTOFFSET_HI, 0, 1, 16, FALSE, 0,	"R_UBICOM32_FUNCDESC_GOTOFFSET_HI", 0, 0xffff),
};

/* GNU extension to record C++ vtable hierarchy */
static reloc_howto_type ubicom32_elf_vtinherit_howto =
  HOWTO (R_UBICOM32_GNU_VTINHERIT,   /* type */
         0,                     /* rightshift */
         2,                     /* size (0 = byte, 1 = short, 2 = long) */
         0,                     /* bitsize */
         FALSE,                 /* pc_relative */
         0,                     /* bitpos */
         complain_overflow_dont, /* complain_on_overflow */
         NULL,                  /* special_function */
         "R_UBICOM32_GNU_VTINHERIT", /* name */
         FALSE,                 /* partial_inplace */
         0,                     /* src_mask */
         0,                     /* dst_mask */
         FALSE);                /* pcrel_offset */

  /* GNU extension to record C++ vtable member usage */
static reloc_howto_type ubicom32_elf_vtentry_howto =
  HOWTO (R_UBICOM32_GNU_VTENTRY,     /* type */
         0,                     /* rightshift */
         2,                     /* size (0 = byte, 1 = short, 2 = long) */
         0,                     /* bitsize */
         FALSE,                 /* pc_relative */
         0,                     /* bitpos */
         complain_overflow_dont, /* complain_on_overflow */
         _bfd_elf_rel_vtable_reloc_fn,  /* special_function */
         "R_UBICOM32_GNU_VTENTRY",   /* name */
         FALSE,                 /* partial_inplace */
         0,                     /* src_mask */
         0,                     /* dst_mask */
         FALSE);                /* pcrel_offset */


/* Relocation helpers */
bfd_reloc_status_type
ubicom32_elf_generic_reloc (abfd,
		       reloc_entry,
		       symbol,
		       data,
		       input_section,
		       output_bfd,
		       error_message)
     bfd *abfd ATTRIBUTE_UNUSED;
     arelent *reloc_entry;
     asymbol *symbol;
     PTR data ATTRIBUTE_UNUSED;
     asection *input_section;
     bfd *output_bfd;
     char **error_message ATTRIBUTE_UNUSED;
{
  if (output_bfd != (bfd *) NULL
      && (symbol->flags & BSF_SECTION_SYM) == 0
      && (! reloc_entry->howto->partial_inplace
	  || reloc_entry->addend == 0))
    {
      reloc_entry->address += input_section->output_offset;
      symbol = *reloc_entry->sym_ptr_ptr;

      if((symbol->flags & BSF_OBJECT) == 0)
	{
	  reloc_entry->addend -= symbol->value;
	}
      return bfd_reloc_ok;
    }
  
  return bfd_reloc_continue;
}

bfd_reloc_status_type
ubicom32_elf_relocate_hi16 (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);
  
  value += relhi->r_addend;
  value >>= 16;
  value &= 0xffff;  /* take off top byte of virtual address */
  insn = ((insn & ~0xFFFF) | value);

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo16 (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0xFFFF;
  insn = ((insn & ~0xFFFF) | value);

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_hi24 (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  if (value & 0x80000000) {
    fprintf (stderr,"@@@: You are trying load the address of something at %08lx\n  This is >= 0x80000000 and the moveai instruction does not support it!\n",value);
  }
  value &= 0x7fffffff; /* zero off top bit of virtual address */
  value >>= 7;
  insn = (insn & ~0x071FFFFF);

  insn |= (value & 0x1FFFFF);
  insn |= (value & 0xe00000) << 3;

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_s (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x31f) | (top << 8) | bottom);

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_2_s (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;
  value >>= 1;  /* must shift by 1 because this is .2 insn */

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x31f) | (top << 8) | bottom);

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_4_s (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;
  value >>= 2;  /* must shift by 1 because this is .4 insn */

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x31f) | (top << 8) | bottom);

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_d (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x031f0000) | (top << 24) | (bottom << 16));

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_2_d (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;
  value >>= 1; /* must shift by 1 because this is for a .2 insn */

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x031f0000) | (top << 24) | (bottom << 16));

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo7_4_d (input_bfd, relhi, contents, value)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma top;
  bfd_vma bottom;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= 0x7f;
  value >>= 2; /* must shift by 2 because this is for a .4 insn */

  /* must split up value into top 2 bits and bottom 5 bits */
  top = value >> 5;
  bottom = value & 0x1f; 
  insn = ((insn & ~0x031f0000) | (top << 24) | (bottom << 16));

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}

/* Perform the relocation for call instructions */
static bfd_reloc_status_type
ubicom32_elf_relocate_pcrel24 (input_bfd, input_section, rello, contents, value)
     bfd *input_bfd;
     asection *input_section;
     Elf_Internal_Rela *rello;
     bfd_byte *contents;
     bfd_vma value;
{
  bfd_vma insn;
  bfd_vma value_top;
  bfd_vma value_bottom;

  /* Grab the instruction */
  insn = bfd_get_32 (input_bfd, contents + rello->r_offset);

  value -= input_section->output_section->vma + input_section->output_offset;
  value -= rello->r_offset;
  value += rello->r_addend;

  /* insn uses bottom 24 bits of relocation value times 4 */
  if (value & 0x03)
    return bfd_reloc_dangerous;
    
  value = (value & 0x3ffffff) >> 2;

  if ((long) value > 0xffffff)
    return bfd_reloc_overflow;

  value_top = (value >> 21) << 24;
  value_bottom = value & 0x1fffff;

  insn = insn & 0xf8e00000;
  insn = insn | value_top | value_bottom;

  bfd_put_32 (input_bfd, insn, contents + rello->r_offset);

  return bfd_reloc_ok;
}

bfd_reloc_status_type
ubicom32_elf_relocate_lo_calli (input_bfd, relhi, contents, value, bits)
     bfd *input_bfd;
     Elf_Internal_Rela *relhi;
     bfd_byte *contents;
     bfd_vma value;
     int bits;
{
  bfd_vma insn;

  insn = bfd_get_32 (input_bfd, contents + relhi->r_offset);

  value += relhi->r_addend;
  value &= (1 << bits) - 1;
  value >>= 2;  /* must shift by 2 because this is .4 insn */

  /* must split up value into top 2 bits and bottom 5 bits */
  insn &= ~0x071f071f;
  insn |= (value & 0x1f) << 0;
  value >>= 5;
  insn |= (value & 0x07) << 8;
  value >>= 3;
  insn |= (value & 0x1f) << 16;
  value >>= 5;
  insn |= (value & 0x07) << 24;

  bfd_put_32 (input_bfd, insn, contents + relhi->r_offset);
  return bfd_reloc_ok;
}


/* Set the howto pointer for a UBICOM32 ELF reloc.  */

static void
ubicom32_info_to_howto_rela (abfd, cache_ptr, dst)
     bfd * abfd ATTRIBUTE_UNUSED;
     arelent * cache_ptr;
     Elf_Internal_Rela * dst;
{
  unsigned int r_type;

  r_type = ELF32_R_TYPE (dst->r_info);
  switch (r_type)
    {
    case R_UBICOM32_GNU_VTINHERIT:
      cache_ptr->howto = &ubicom32_elf_vtinherit_howto;
      break;

    case R_UBICOM32_GNU_VTENTRY:
      cache_ptr->howto = &ubicom32_elf_vtentry_howto;
      break;

    default:
      cache_ptr->howto = &ubicom32_elf_howto_table[r_type];
      break;
    }
}


static reloc_howto_type *
ubicom32_reloc_type_lookup (abfd, code)
     bfd * abfd ATTRIBUTE_UNUSED;
     bfd_reloc_code_real_type code;
{
  switch (code)
    {
    case BFD_RELOC_NONE:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_NONE];
  
    case BFD_RELOC_16:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_16];
  
    case BFD_RELOC_32:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_32];
  
    case BFD_RELOC_LO16:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO16];

    case BFD_RELOC_HI16:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_HI16];

    case BFD_RELOC_UBICOM32_HI24:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_HI24];

    case BFD_RELOC_UBICOM32_LO7_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_S];

    case BFD_RELOC_UBICOM32_LO7_2_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_2_S];

    case BFD_RELOC_UBICOM32_LO7_4_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_4_S];

    case BFD_RELOC_UBICOM32_LO7_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_D];

    case BFD_RELOC_UBICOM32_LO7_2_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_2_D];

    case BFD_RELOC_UBICOM32_LO7_4_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_4_D];

    case BFD_RELOC_UBICOM32_21_PCREL:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_21_PCREL];

    case BFD_RELOC_UBICOM32_24_PCREL:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_24_PCREL];

    case BFD_RELOC_UBICOM32_GOT_HI24:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_HI24];

    case BFD_RELOC_UBICOM32_GOT_LO7_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_S];

    case BFD_RELOC_UBICOM32_GOT_LO7_2_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_2_S];

    case BFD_RELOC_UBICOM32_GOT_LO7_4_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_4_S];

    case BFD_RELOC_UBICOM32_GOT_LO7_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_D];

    case BFD_RELOC_UBICOM32_GOT_LO7_2_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_2_D];

    case BFD_RELOC_UBICOM32_GOT_LO7_4_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_4_D];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_HI24:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_HI24];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_S];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_2_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_2_S];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_4_S:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_4_S];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_D];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_2_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_2_D];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_4_D:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_4_D];

    case BFD_RELOC_UBICOM32_LO7_CALLI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO7_CALLI];

    case BFD_RELOC_UBICOM32_GOT_LO7_CALLI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOT_LO7_CALLI];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOT_LO7_CALLI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOT_LO7_CALLI];

    case BFD_RELOC_UBICOM32_LO16_CALLI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_LO16_CALLI];

    case BFD_RELOC_UBICOM32_FUNCDESC_VALUE:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_VALUE];

    case BFD_RELOC_UBICOM32_FUNCDESC:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC];

    case BFD_RELOC_UBICOM32_GOTOFFSET_LO:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOTOFFSET_LO];

    case BFD_RELOC_UBICOM32_GOTOFFSET_HI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_GOTOFFSET_HI];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOTOFFSET_LO:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOTOFFSET_LO];

    case BFD_RELOC_UBICOM32_FUNCDESC_GOTOFFSET_HI:
      return &ubicom32_elf_howto_table[(int)R_UBICOM32_FUNCDESC_GOTOFFSET_HI];

    case BFD_RELOC_VTABLE_INHERIT:
      return &ubicom32_elf_vtinherit_howto;

    case BFD_RELOC_VTABLE_ENTRY:
      return &ubicom32_elf_vtentry_howto;

    default:
      /* Pacify gcc -Wall. */
      return NULL;
    }

  return NULL;
}

static reloc_howto_type *
ubicom32_reloc_name_lookup (bfd *abfd ATTRIBUTE_UNUSED,
				 const char *r_name)
{
  unsigned int i;

  for (i = 0;
       i < (sizeof (ubicom32_elf_howto_table)
	    / sizeof (ubicom32_elf_howto_table[0]));
       i++)
    if (ubicom32_elf_howto_table[i].name != NULL
	&& strcasecmp (ubicom32_elf_howto_table[i].name, r_name) == 0)
      return &ubicom32_elf_howto_table[i];

  return NULL;
}

/* Return the value of the symbol associated with the relocation IREL.  */

static bfd_vma
symbol_value (abfd, irel)
     bfd *abfd;
     Elf_Internal_Rela *irel;
{
  Elf_Internal_Shdr *symtab_hdr = file_symtab_hdr (abfd);
  Elf_Internal_Sym *isymbuf = file_isymbuf (abfd);

  if (ELF32_R_SYM (irel->r_info) < symtab_hdr->sh_info)
    {
      Elf_Internal_Sym *isym;
      asection *sym_sec;

      isym = isymbuf + ELF32_R_SYM (irel->r_info);
      if (isym->st_shndx == SHN_UNDEF)
	sym_sec = bfd_und_section_ptr;
      else if (isym->st_shndx == SHN_ABS)
	sym_sec = bfd_abs_section_ptr;
      else if (isym->st_shndx == SHN_COMMON)
	sym_sec = bfd_com_section_ptr;
      else
	sym_sec = bfd_section_from_elf_index (abfd, isym->st_shndx);

      return isym->st_value + BASEADDR (sym_sec);
    }
  else
    {
      unsigned long indx;
      struct elf_link_hash_entry *h;

      indx = ELF32_R_SYM (irel->r_info) - symtab_hdr->sh_info;
      h = elf_sym_hashes (abfd)[indx];
      BFD_ASSERT (h != NULL);

      if (h->root.type != bfd_link_hash_defined
	  && h->root.type != bfd_link_hash_defweak)
	return UNDEFINED_SYMBOL;

      return (h->root.u.def.value + BASEADDR (h->root.u.def.section));
    }
}


static Elf_Internal_Shdr *
file_symtab_hdr (abfd)
     bfd *abfd;
{
  return &elf_tdata (abfd)->symtab_hdr;
}

static Elf_Internal_Sym *
file_isymbuf (abfd)
     bfd *abfd;
{
  Elf_Internal_Shdr *symtab_hdr;

  symtab_hdr = file_symtab_hdr (abfd);
  if (symtab_hdr->sh_info == 0)
    return NULL;

  if (symtab_hdr->contents == NULL)
    {
      Elf_Internal_Sym * contents = bfd_elf_get_elf_syms (abfd, symtab_hdr, symtab_hdr->sh_info, 0,
							  NULL, NULL, NULL);
      symtab_hdr->contents = (unsigned char *) contents;
    }

  return (Elf_Internal_Sym *) symtab_hdr->contents;
}

static Elf_Internal_Rela *
section_relocs (abfd, sec)
     bfd *abfd;
     asection *sec;
{
  if ((sec->flags & SEC_RELOC) == 0)
    return NULL;

  if (sec->reloc_count == 0)
    return NULL;

  if (elf_section_data (sec)->relocs == NULL)
    elf_section_data (sec)->relocs =
      _bfd_elf_link_read_relocs (abfd, sec, NULL, NULL, 1);

  return elf_section_data (sec)->relocs;
}

static bfd_byte *
section_contents (abfd, sec)
     bfd *abfd;
     asection *sec;
{
  bfd_byte *contents;
  
  sec->rawsize = sec->rawsize ? sec->rawsize: sec->size;

  if (elf_section_data (sec)->this_hdr.contents)
    return elf_section_data (sec)->this_hdr.contents;
    
  contents = (bfd_byte *) bfd_malloc (sec->rawsize);
  if (contents == NULL)
    return NULL;

  if (! bfd_get_section_contents (abfd, sec, contents,
				  (file_ptr) 0, sec->rawsize))
    {
      free (contents);
      return NULL;
    }

  elf_section_data (sec)->this_hdr.contents = contents;
  return contents;
}

/* This function handles relaxing for the ubicom32.

   Principle: Start with the first page and remove page instructions that
   are not require on this first page. By removing page instructions more
   code will fit into this page - repeat until nothing more can be achieved
   for this page. Move on to the next page.

   Processing the pages one at a time from the lowest page allows a removal
   only policy to be used - pages can be removed but are never reinserted.  */

static bfd_boolean
ubicom32_elf_relax_section (abfd, sec, link_info, again)
     bfd *abfd;
     asection *sec;
     struct bfd_link_info *link_info;
     bfd_boolean *again;
{
  /* Assume nothing changes.  */
  *again = FALSE;

  /* We don't have to do anything for a relocatable link,
     if this section does not have relocs, or if this is
     not a code section.  */
  if (link_info->relocatable
      || (sec->flags & SEC_RELOC) == 0
      || sec->reloc_count == 0
      || (sec->flags & SEC_CODE) == 0)
    return TRUE;

  /* If this is the first time we have been called
      for this section, initialise the cooked size.  
  if (sec->_cooked_size == 0)
    sec->_cooked_size = sec->rawsize;
  */

  /* This is where all the relaxation actually get done.  */
  if (!ubicom32_elf_relax_calli (abfd, sec, again))
    return FALSE;

  if (sec->rawsize != sec->size)
    sec->size = sec->rawsize;

  /* Success!  */
  return TRUE;
}

static bfd_boolean
ubicom32_elf_relax_calli (abfd, sec, again)
     bfd *abfd;
     asection *sec;
     bfd_boolean *again;
{
  bfd_byte *contents = section_contents (abfd, sec);
  Elf_Internal_Rela *irelbase = section_relocs (abfd, sec);
  Elf_Internal_Rela *irelend = irelbase + sec->reloc_count;
  Elf_Internal_Rela *irel_moveai = NULL;
  Elf_Internal_Rela *irel;
  unsigned long insn;
  bfd_vma symval;
  bfd_vma pc;
  bfd_vma dest;
  signed long offs;
  
  /* Walk thru the section looking for relaxation opertunities.  */
  for (irel = irelbase; irel < irelend; irel++)
    {
      /* Remember last moveai instruction */
      if (ELF32_R_TYPE (irel->r_info) == (int) R_UBICOM32_HI24)
        {
          irel_moveai = irel;
          continue;
        }

      /* Ignore non calli instructions */
      if (ELF32_R_TYPE (irel->r_info) != (int) R_UBICOM32_LO7_CALLI)
        continue;

      /* calli instruction => verify it is a calli instruction
         using a5 with a 5 bit positive offset */
      insn = bfd_get_32 (abfd, (bfd_byte *)(contents + irel->r_offset));
      if ((insn & 0xffffffe0) != 0xf0a000a0)
        continue;
      symval = symbol_value (abfd, irel);
      if (symval == UNDEFINED_SYMBOL)
        continue;
      dest = symval + irel->r_addend;

      /* Check proceeding instruction for a valid moveai */
      if (!irel_moveai)
        continue;
      if (irel_moveai->r_offset != (irel->r_offset - 4))
        continue;
      insn = bfd_get_32 (abfd, (bfd_byte *)(contents + irel_moveai->r_offset));
      if ((insn & 0xf8e00000) !=  0xe0a00000)
        continue;
      symval = symbol_value (abfd, irel_moveai);
      if (symval == UNDEFINED_SYMBOL)
        continue;
      symval += irel_moveai->r_addend;
      if (symval != dest)
        continue;
      
      /* Check offset required */
      pc = BASEADDR (sec) + irel_moveai->r_offset;
      offs = dest - pc;
      if (offs > (UBICOM32_CALL_MAX_POS_OFFS + 4))
        continue;
      if (offs < UBICOM32_CALL_MAX_NEG_OFFS)
        continue;
      
      /* Replace calli with a call instruction */
      irel->r_info = ELF32_R_INFO (ELF32_R_SYM (irel->r_info), R_UBICOM32_24_PCREL);
      bfd_put_32 (abfd, 0xd8a00000, contents + irel->r_offset);
      
      /* Delete moveai instruction */
      irel_moveai->r_info = ELF32_R_INFO (ELF32_R_SYM (irel_moveai->r_info), R_UBICOM32_NONE);
      if (!ubicom32_elf_relax_delete_bytes (abfd, sec, irel_moveai->r_offset, 4))
        return FALSE;

      /* Modified => will need to iterate relaxation again.  */
      *again = TRUE;
    }

  return TRUE;
}

/* Delete some bytes from a section while relaxing.  */

static bfd_boolean
ubicom32_elf_relax_delete_bytes (abfd, sec, addr, count)
     bfd *abfd;
     asection *sec;
     bfd_vma addr;
     int count;
{
  bfd_byte *contents = elf_section_data (sec)->this_hdr.contents;
  bfd_vma endaddr = sec->rawsize;

  /* Actually delete the bytes.  */
  memmove (contents + addr, contents + addr + count,
	   endaddr - addr - count);

  sec->rawsize -= count;

  adjust_all_relocations (abfd, sec, addr + count, -count);
  return TRUE;
}

/* Adjust all the relocations entries after adding or inserting instructions.  */

static void
adjust_sec_relocations (abfd, sec_to_process, addr_sec, addr, count)
     bfd *abfd;
     asection *sec_to_process;
     asection *addr_sec;
     bfd_vma addr;
     int count;
{
  Elf_Internal_Shdr *symtab_hdr;
  Elf_Internal_Sym *isymbuf, *isym;
  Elf_Internal_Rela *irel, *irelend, *irelbase;
  unsigned int addr_shndx;

  irelbase = section_relocs (abfd, sec_to_process);
  if (irelbase == NULL)
    return;
  irelend = irelbase + sec_to_process->reloc_count;

  symtab_hdr = file_symtab_hdr (abfd);
  isymbuf = file_isymbuf (abfd);

  addr_shndx = _bfd_elf_section_from_bfd_section (abfd, addr_sec);

  for (irel = irelbase; irel < irelend; irel++)
    {
      if (ELF32_R_TYPE (irel->r_info) != R_UBICOM32_NONE)
        {
          /* Get the value of the symbol referred to by the reloc.  */
          if (ELF32_R_SYM (irel->r_info) < symtab_hdr->sh_info)
            {
              asection *sym_sec;
              bfd_vma xaddr, symval, relval;

              /* A local symbol.  */
	      isym = isymbuf + ELF32_R_SYM (irel->r_info);
              sym_sec = bfd_section_from_elf_index (abfd, isym->st_shndx);
	      xaddr = BASEADDR (addr_sec) + addr;
	      symval = BASEADDR (sym_sec) + isym->st_value;
	      relval = symval + irel->r_addend;
	      
	      if ((isym->st_shndx == addr_shndx)
	       && (xaddr > symval)
	       && (xaddr <= relval))
                  irel->r_addend += count;
            }
        }

      /* Adjust irel base address for PC space relocations after a deleted instruction.  */
      if (sec_to_process == addr_sec)
        {
          if (addr <= irel->r_offset)
            irel->r_offset += count;
        }
    }
}

static void
adjust_all_relocations (abfd, sec, addr, count)
     bfd *abfd;
     asection *sec;
     bfd_vma addr;
     int count;
{
  Elf_Internal_Shdr *symtab_hdr;
  Elf_Internal_Sym *isymbuf, *isym, *isymend;
  struct elf_link_hash_entry **sym_hashes;
  struct elf_link_hash_entry **end_hashes;
  unsigned int symcount;
  asection *section;
  unsigned int shndx;

  symtab_hdr = file_symtab_hdr (abfd);
  isymbuf = file_isymbuf (abfd);

  shndx = _bfd_elf_section_from_bfd_section (abfd, sec);

  /* Adjust all relocations that are affected.  */
  for (section = abfd->sections; section != NULL; section = section->next)
    adjust_sec_relocations (abfd, section, sec, addr, count);

  /* Adjust the local symbols defined in this section.  */
  isymend = isymbuf + symtab_hdr->sh_info;
  for (isym = isymbuf; isym < isymend; isym++)
    {
      if (isym->st_shndx == shndx
	  && addr <= isym->st_value)
	isym->st_value += count;
    }

  /* Now adjust the global symbols defined in this section.  */
  symcount = (symtab_hdr->sh_size / sizeof (Elf32_External_Sym)
	      - symtab_hdr->sh_info);
  sym_hashes = elf_sym_hashes (abfd);
  end_hashes = sym_hashes + symcount;
  for (; sym_hashes < end_hashes; sym_hashes++)
    {
      struct elf_link_hash_entry *sym_hash = *sym_hashes;

      if ((sym_hash->root.type == bfd_link_hash_defined
	   || sym_hash->root.type == bfd_link_hash_defweak)
	  && sym_hash->root.u.def.section == sec)
	{
          if (addr <= sym_hash->root.u.def.value)
	    sym_hash->root.u.def.value += count;
	}
    }
}

/* Perform a single relocation.  By default we use the standard BFD
   routines. */

static bfd_reloc_status_type
ubicom32_final_link_relocate (howto, input_bfd, input_section, contents, rel, relocation)
     reloc_howto_type *  howto;
     bfd *               input_bfd;
     asection *          input_section;
     bfd_byte *          contents;
     Elf_Internal_Rela * rel;
     bfd_vma             relocation;
{
  bfd_reloc_status_type r = bfd_reloc_ok;

  switch (howto->type)
    {
    default:
      r = _bfd_final_link_relocate (howto, input_bfd, input_section,
				    contents, rel->r_offset,
				    relocation, rel->r_addend);
    }

  return r;
}

/* Relocate a UBICOM32 ELF section.
   There is some attempt to make this function usable for many architectures,
   both USE_REL and USE_RELA ['twould be nice if such a critter existed],
   if only to serve as a learning tool.

   The RELOCATE_SECTION function is called by the new ELF backend linker
   to handle the relocations for a section.

   The relocs are always passed as Rela structures; if the section
   actually uses Rel structures, the r_addend field will always be
   zero.

   This function is responsible for adjusting the section contents as
   necessary, and (if using Rela relocs and generating a relocatable
   output file) adjusting the reloc addend as necessary.

   This function does not have to worry about setting the reloc
   address or the reloc symbol index.

   LOCAL_SYMS is a pointer to the swapped in local symbols.

   LOCAL_SECTIONS is an array giving the section in the input file
   corresponding to the st_shndx field of each local symbol.

   The global hash table entry for the global symbols can be found
   via elf_sym_hashes (input_bfd).

   When generating relocatable output, this function must handle
   STB_LOCAL/STT_SECTION symbols specially.  The output symbol is
   going to be the section symbol corresponding to the output
   section, which means that the addend must be adjusted
   accordingly.  */

static bfd_boolean
ubicom32_elf_relocate_section (output_bfd, info, input_bfd, input_section,
			   contents, relocs, local_syms, local_sections)
     bfd *                   output_bfd ATTRIBUTE_UNUSED;
     struct bfd_link_info *  info;
     bfd *                   input_bfd;
     asection *              input_section;
     bfd_byte *              contents;
     Elf_Internal_Rela *     relocs;
     Elf_Internal_Sym *      local_syms;
     asection **             local_sections;
{
  Elf_Internal_Shdr *           symtab_hdr;
  struct elf_link_hash_entry ** sym_hashes;
  Elf_Internal_Rela *           rel;
  Elf_Internal_Rela *           relend;
  struct debugLineInfoHeader *lh = NULL;
  int cooked_size, discard_size;
  bfd_byte *src, *dest, *content_end;
  unsigned int i;

  symtab_hdr = & elf_tdata (input_bfd)->symtab_hdr;
  sym_hashes = elf_sym_hashes (input_bfd);
  relend     = relocs + input_section->reloc_count;

  for (rel = relocs; rel < relend; rel ++)
    {
      reloc_howto_type *           howto;
      unsigned long                r_symndx;
      Elf_Internal_Sym *           sym;
      asection *                   sec;
      struct elf_link_hash_entry * h;
      bfd_vma                      relocation;
      bfd_reloc_status_type        r;
      const char *                 name = NULL;
      int                          r_type;
      
      r_type = ELF32_R_TYPE (rel->r_info);
      
      if (   r_type == R_UBICOM32_GNU_VTINHERIT
	  || r_type == R_UBICOM32_GNU_VTENTRY)
	continue;
      
      r_symndx = ELF32_R_SYM (rel->r_info);

      if (info->relocatable)
	{
	  /* This is a relocatable link.  We don't have to change
             anything, unless the reloc is against a section symbol,
             in which case we have to adjust according to where the
             section symbol winds up in the output section.  */
	  if (r_symndx < symtab_hdr->sh_info)
	    {
	      sym = local_syms + r_symndx;
	      
	      if (ELF_ST_TYPE (sym->st_info) == STT_SECTION)
		{
		  sec = local_sections [r_symndx];
		  rel->r_addend += sec->output_offset + sym->st_value;
		}
	    }

	  continue;
	}

      /* This is a final link.  */
      howto  = ubicom32_elf_howto_table + ELF32_R_TYPE (rel->r_info);
      h      = NULL;
      sym    = NULL;
      sec    = NULL;
      
      if (r_symndx < symtab_hdr->sh_info)
	{
	  sym = local_syms + r_symndx;
	  sec = local_sections [r_symndx];
	  relocation = (sec->output_section->vma
			+ sec->output_offset
			+ sym->st_value);
	  
	  name = bfd_elf_string_from_elf_section
	    (input_bfd, symtab_hdr->sh_link, sym->st_name);
	  name = (name == NULL) ? bfd_section_name (input_bfd, sec) : name;
	}
      else
	{
	  h = sym_hashes [r_symndx - symtab_hdr->sh_info];
	  
	  while (h->root.type == bfd_link_hash_indirect
		 || h->root.type == bfd_link_hash_warning)
	    h = (struct elf_link_hash_entry *) h->root.u.i.link;

	  name = h->root.root.string;
	  
	  if (h->root.type == bfd_link_hash_defined
	      || h->root.type == bfd_link_hash_defweak)
	    {
	      sec = h->root.u.def.section;
	      relocation = (h->root.u.def.value
			    + sec->output_section->vma
			    + sec->output_offset);
	    }
	  else if (h->root.type == bfd_link_hash_undefweak)
	    {
	      relocation = 0;
	    }
	  else
	    {
	      if (! ((*info->callbacks->undefined_symbol)
		     (info, h->root.root.string, input_bfd,
		      input_section, rel->r_offset,
		     (!info->shared ))))
		return FALSE;
	      relocation = 0;
	    }
	}

      switch (r_type)
	{
	case R_UBICOM32_LO16:
	  r = ubicom32_elf_relocate_lo16 (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_HI16:
	  r = ubicom32_elf_relocate_hi16 (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_HI24:
	  r = ubicom32_elf_relocate_hi24 (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_S:
	  r = ubicom32_elf_relocate_lo7_s (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_2_S:
	  r = ubicom32_elf_relocate_lo7_2_s (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_4_S:
	  r = ubicom32_elf_relocate_lo7_4_s (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_D:
	  r = ubicom32_elf_relocate_lo7_d (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_2_D:
	  r = ubicom32_elf_relocate_lo7_2_d (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_4_D:
	  r = ubicom32_elf_relocate_lo7_4_d (input_bfd, rel, contents, relocation);
	  break;

	case R_UBICOM32_24_PCREL:
	  r = ubicom32_elf_relocate_pcrel24 (input_bfd, input_section, rel, contents, relocation);
	  break;

	case R_UBICOM32_LO7_CALLI:
	  r = ubicom32_elf_relocate_lo_calli (input_bfd, rel, contents, relocation, 7);
	  break;

	case R_UBICOM32_LO16_CALLI:
	  r = ubicom32_elf_relocate_lo_calli (input_bfd, rel, contents, relocation, 18);
	  break;

	case R_UBICOM32_32:
	  /* relocation &= ~(0xff << 24); */
	  /* FALLTHROUGH */

	default:
	  r = ubicom32_final_link_relocate (howto, input_bfd, input_section,
					 contents, rel, relocation);
	  break;
	}

      if (r != bfd_reloc_ok)
	{
	  const char * msg = (const char *) NULL;

	  switch (r)
	    {
	    case bfd_reloc_overflow:
	      r = info->callbacks->reloc_overflow
		(info, NULL, name, howto->name, (bfd_vma) 0,
		 input_bfd, input_section, rel->r_offset);
	      break;
	      
	    case bfd_reloc_undefined:
	      r = info->callbacks->undefined_symbol
		(info, name, input_bfd, input_section, rel->r_offset, TRUE);
	      break;
	      
	    case bfd_reloc_outofrange:
	      msg = _("internal error: out of range error");
	      break;

	    case bfd_reloc_notsupported:
	      msg = _("internal error: unsupported relocation error");
	      break;

	    case bfd_reloc_dangerous:
	      msg = _("internal error: dangerous relocation");
	      break;

	    default:
	      msg = _("internal error: unknown error");
	      break;
	    }

	  if (msg)
	    r = info->callbacks->warning
	      (info, msg, name, input_bfd, input_section, rel->r_offset);

	  if (! r)
	    return FALSE;
	}
    }

  /* 
   * now we have to collapse the .debug_line section if it has a 
   * sec_info section 
   */

  if(strcmp(input_section->name, ".debug_line"))
    return TRUE;

  /* this is a .debug_line section. See it has a sec_info entry */
  if(elf_section_data(input_section)->sec_info == NULL)
    return TRUE;

  lh = (struct debugLineInfoHeader *) elf_section_data(input_section)->sec_info; 

  if(lh->numEntries == 0)
    return TRUE;

  dest = contents + lh->linfo[0].startOffset;

  cooked_size = input_section->rawsize;
  content_end = contents + cooked_size;
  discard_size = 0;
    
  for(i=0; i< lh->numEntries; i++)
    {
      if(lh->linfo[i].discard)
	discard_size += lh->linfo[i].length;
      else
	{
	  src = contents + lh->linfo[i].startOffset;
	  (void) memcpy(dest, src, lh->linfo[i].length);
	  dest += lh->linfo[i].length;
	}
    }

  src = contents + lh->linfo[lh->numEntries-1].startOffset + lh->linfo[lh->numEntries-1].length;
  if(src < content_end)
    (void) memcpy(dest, src, content_end - src);

  i = bfd_get_32(input_bfd, contents);
  i -= discard_size;
  bfd_put_32(input_bfd, i, contents);
  //input_section->rawsize -= discard_size;  
  return TRUE;
}


/* Update the got entry reference counts for the section being
   removed.  */

static bfd_boolean
ubicom32_elf_gc_sweep_hook (abfd, info, sec, relocs)
     bfd *                     abfd ATTRIBUTE_UNUSED;
     struct bfd_link_info *    info ATTRIBUTE_UNUSED;
     asection *                sec ATTRIBUTE_UNUSED;
     const Elf_Internal_Rela * relocs ATTRIBUTE_UNUSED;
{
  return TRUE;
}

/* Return the section that should be marked against GC for a given
   relocation.  */

static asection *
ubicom32_elf_gc_mark_hook (sec, info, rel, h, sym)
     asection *                   sec;
     struct bfd_link_info *       info ATTRIBUTE_UNUSED;
     Elf_Internal_Rela *          rel;
     struct elf_link_hash_entry * h;
     Elf_Internal_Sym *           sym;
{
  if (h != NULL)
    {
      switch (ELF32_R_TYPE (rel->r_info))
	{
	case R_UBICOM32_GNU_VTINHERIT:
	case R_UBICOM32_GNU_VTENTRY:
	  break;
	  
	default:
	  switch (h->root.type)
	    {
	    case bfd_link_hash_defined:
	    case bfd_link_hash_defweak:
	      return h->root.u.def.section;
	      
	    case bfd_link_hash_common:
	      return h->root.u.c.p->section;
	      
	    default:
	      break;
	    }
	}
    }
  else
    {
      if (!(elf_bad_symtab (sec->owner)
	    && ELF_ST_BIND (sym->st_info) != STB_LOCAL)
	  && ! ((sym->st_shndx <= 0 || sym->st_shndx >= SHN_LORESERVE)
		&& sym->st_shndx != SHN_COMMON))
	{
	  return bfd_section_from_elf_index (sec->owner, sym->st_shndx);
	}
    }

  return NULL;
}

/* Look through the relocs for a section during the first phase.
   Since we don't do .gots or .plts, we just need to consider the
   virtual table relocs for gc.  */
 
static bfd_boolean
ubicom32_elf_check_relocs (abfd, info, sec, relocs)
     bfd *abfd;
     struct bfd_link_info *info;
     asection *sec;
     const Elf_Internal_Rela *relocs;
{
  Elf_Internal_Shdr *symtab_hdr;
  struct elf_link_hash_entry **sym_hashes, **sym_hashes_end;
  Elf_Internal_Rela *rel;
  Elf_Internal_Rela *rel_end;
  Elf_Internal_Rela *my_rel = ( Elf_Internal_Rela*)relocs;
  if (info->relocatable)
    return TRUE;
  
  symtab_hdr = &elf_tdata (abfd)->symtab_hdr;
  sym_hashes = elf_sym_hashes (abfd);
  sym_hashes_end = sym_hashes + symtab_hdr->sh_size/sizeof(Elf32_External_Sym);
  if (!elf_bad_symtab (abfd))
    sym_hashes_end -= symtab_hdr->sh_info;
  
  rel_end = my_rel + sec->reloc_count;
  for (rel = my_rel; rel < rel_end; rel++)
    {
      struct elf_link_hash_entry *h;
      unsigned long r_symndx;
      
      r_symndx = ELF32_R_SYM (rel->r_info);
      if (r_symndx < symtab_hdr->sh_info)
        h = NULL;
      else
        h = sym_hashes [r_symndx - symtab_hdr->sh_info];
      
      switch (ELF32_R_TYPE (rel->r_info))
        {
	  /* This relocation describes the C++ object vtable hierarchy.
	     Reconstruct it for later use during GC.  */
        case R_UBICOM32_GNU_VTINHERIT:
          if (!bfd_elf_gc_record_vtinherit (abfd, sec, h, rel->r_offset))
            return FALSE;
          break;
	  
	  /* This relocation describes which C++ vtable entries are actually
	     used.  Record for later use during GC.  */
        case R_UBICOM32_GNU_VTENTRY:
          if (!bfd_elf_gc_record_vtentry (abfd, sec, h, rel->r_addend))
            return FALSE;
          break;

	case R_UBICOM32_32:
	  /* For debug section, change to harvard relocations */
	  if (memcmp (sec->name, ".debug", 6) == 0
	      || memcmp (sec->name, ".stab", 5) == 0)
	    rel->r_info = ELF32_R_INFO (ELF32_R_SYM (rel->r_info), R_UBICOM32_32_HARVARD);
	  break;
        }
    }
  return TRUE;
}

static bfd_boolean
ubicom32_elf_object_p (abfd)
     bfd *abfd;
{
  flagword  mach = elf_elfheader (abfd)->e_flags & 0xffff;

  return bfd_default_set_arch_mach (abfd, bfd_arch_ubicom32, mach);
}


/* Function to set the ELF flag bits */

static bfd_boolean
ubicom32_elf_set_private_flags (abfd, flags)
     bfd *abfd;
     flagword flags;
{
  elf_elfheader (abfd)->e_flags = flags;
  elf_flags_init (abfd) = TRUE;
  return TRUE;
}

static bfd_boolean
ubicom32_elf_copy_private_bfd_data (ibfd, obfd)
	bfd *ibfd;
	bfd *obfd;
{
  if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
      || bfd_get_flavour (obfd) != bfd_target_elf_flavour)
    return TRUE;
  
  BFD_ASSERT (!elf_flags_init (obfd)
	      || elf_elfheader (obfd)->e_flags == elf_elfheader (ibfd)->e_flags);

  elf_elfheader (obfd)->e_flags = elf_elfheader (ibfd)->e_flags;
  elf_flags_init (obfd) = TRUE;
  return TRUE;
}

/* Merge backend specific data from an object file to the output
   object file when linking. */
static bfd_boolean
ubicom32_elf_merge_private_bfd_data (ibfd, obfd)
     bfd *ibfd;
     bfd *obfd;
{
  flagword old_flags, new_flags;
  bfd_boolean error = FALSE;

  new_flags = elf_elfheader (ibfd)->e_flags;
  old_flags = elf_elfheader (obfd)->e_flags;

#ifdef DEBUG
  (*_bfd_error_handler) ("old_flags = 0x%.8lx, new_flags = 0x%.8lx, init = %s, filename = %s",
			 old_flags, new_flags, elf_flags_init (obfd) ? "yes" : "no",
			 bfd_get_filename (ibfd));
#endif

  if (!elf_flags_init (obfd))			/* First call, no flags set */
    {
      elf_flags_init (obfd) = TRUE;
      elf_elfheader (obfd)->e_flags = new_flags;
    }

  if (error)
    bfd_set_error (bfd_error_bad_value);

  return !error;
}

static bfd_boolean
ubicom32_elf_print_private_bfd_data (abfd, ptr)
     bfd *abfd;
     PTR ptr;
{
  FILE *file = (FILE *) ptr;
  flagword flags;

  BFD_ASSERT (abfd != NULL && ptr != NULL);
  
  /* Print normal ELF private data.  */
  _bfd_elf_print_private_bfd_data (abfd, ptr);

  flags = elf_elfheader (abfd)->e_flags;
  fprintf (file, _("private flags = 0x%lx:"), (long)flags);

  fputc ('\n', file);

  return TRUE;
}

bfd_boolean
ubicom32_elf_discard_info(abfd, cookie, info)
     bfd *abfd;
     struct elf_reloc_cookie *cookie ATTRIBUTE_UNUSED; 
     struct bfd_link_info *info;

{
  unsigned int hasDebugLine=0;
  unsigned needExclude = 0;
  asection *o;
  asection *sec= NULL;
  bfd_byte *contents = NULL;
  bfd_byte *contentsEnd;
  Elf_Internal_Rela *irel, *irelend, *irelbase;
  Elf_Internal_Shdr *symtab_hdr;
  Elf_Internal_Sym *isym;
  Elf_Internal_Sym *isymbuf = NULL;
  struct debugLineInfoHeader *lh = NULL;
  unsigned int maxLineInfoEntries = 10;
  unsigned int offset, contentLength;
  unsigned char *ptr, *sequence_start;
  unsigned int setupEntry=1;
  unsigned int opcode_base, op_code;
  unsigned int bytes_read;

  for (o = abfd->sections; o != NULL; o = o->next)
    {
      if(!hasDebugLine)
	if(!strcmp(o->name, ".debug_line"))
	  {
	    hasDebugLine =1;
	    sec = o;
	  }

      /* Keep special sections.  Keep .debug sections.  */
      if (o->flags & SEC_EXCLUDE)
	{
	  needExclude = 1;
	}
    }

  if(needExclude == 0 || hasDebugLine ==0)
    return FALSE;

  /* 
   * you can be here only if we have .debug_line section and some 
   * section is being excudled
   */

  /* 
   * We need to extract .debug_line section contents and its 
   * relocation contents.
   */

  /* We don't have to do anything for a relocatable link,
     if this section does not have relocs */
  if (info->relocatable
      || (sec->flags & SEC_RELOC) == 0
      || sec->reloc_count == 0)
    return FALSE;

  /* If this is the first time we have been called
     for this section, initialise the cooked size. 
  if (sec->_cooked_size == 0)
    sec->_cooked_size = sec->rawsize;
  */

  symtab_hdr = &elf_tdata (abfd)->symtab_hdr;

  irelbase = _bfd_elf_link_read_relocs (abfd, sec, NULL,
					       (Elf_Internal_Rela *)NULL,
					       info->keep_memory);

  if(irelbase == NULL)
    return FALSE;

  irelend = irelbase +sec->reloc_count;

  /* Get section contents cached copy if it exists.  */
  if (contents == NULL)
    {
      contents = section_contents(abfd, sec);
    }

  if (isymbuf == NULL && symtab_hdr->sh_info != 0)
    {
      isymbuf = (Elf_Internal_Sym *) symtab_hdr->contents;
      if (isymbuf == NULL)
	isymbuf = bfd_elf_get_elf_syms (abfd, symtab_hdr,
					symtab_hdr->sh_info, 0,
					NULL, NULL, NULL);
      if (isymbuf == NULL)
	return FALSE;
    }

  /* allocate the line header and initialize it */
  lh = (struct debugLineInfoHeader *)
    realloc( (void *)lh, sizeof (struct debugLineInfo)*maxLineInfoEntries + 
	     sizeof(unsigned int));

  lh->numEntries = 0;

  /* the first 4 bytes contains the length */
  contentLength = bfd_get_32 (abfd, (bfd_byte *)contents);
  contentsEnd = contents + contentLength + 4;

  ptr = (unsigned char *)contents;
  ptr +=6;
  /* read the header length */
  offset = bfd_get_32(abfd, (bfd_byte *)ptr);
  ptr += 4;
  ptr += offset;

  /* extract the base opcode */
  opcode_base = (unsigned char)contents[14];
  sequence_start = NULL;
  while(ptr < (unsigned char *) contentsEnd)
    {
      if(setupEntry)
	{
	  if(lh->numEntries == maxLineInfoEntries)
	    {
	      /* need to do some reallocing. Bump up the entries by 10 */
	      maxLineInfoEntries += 10;
	      lh = (struct debugLineInfoHeader *)
		realloc( (void *)lh, 
			 sizeof (struct debugLineInfo)*maxLineInfoEntries + 
			 sizeof(unsigned int));
	    }

	  /* zero out the entry */
	  memset((void *) &lh->linfo[lh->numEntries],
		 0,
		 sizeof(struct debugLineInfo));
	  lh->linfo[lh->numEntries].startOffset = (bfd_byte *)ptr - contents;
	  setupEntry = 0;
	  sequence_start = ptr;
	}

      /* We need to run the state machine */
      op_code = bfd_get_8 (abfd, (bfd_byte *)ptr);
      ptr += 1;

      if(op_code >= opcode_base)
	continue;

      switch(op_code)
	{
	case DW_LNS_extended_op:
	  ptr += 1;	/* ignore length */
          op_code = bfd_get_8 (abfd, (bfd_byte *)ptr);
	  ptr += 1;
	  switch (op_code)
	    {
	    case DW_LNE_end_sequence:
	      /* end of sequence. Time to record stuff */
	      lh->linfo[lh->numEntries++].length = 
		(bfd_byte *)ptr - sequence_start;
	      setupEntry = 1;
	      break;
	    case DW_LNE_set_address:
	      ptr += 4;
	      break;
	    case DW_LNE_define_file:
	      {
		ptr += (strlen((char *)ptr) + 1);
		(void) read_unsigned_leb128(abfd, ptr, &bytes_read);
		ptr += bytes_read;
		(void) read_unsigned_leb128(abfd, ptr, &bytes_read);
		ptr += bytes_read;
		(void) read_unsigned_leb128(abfd, ptr, &bytes_read);
		ptr += bytes_read;
		break;
	      }
	    }
	case DW_LNS_negate_stmt:
	case DW_LNS_set_basic_block:
	case DW_LNS_const_add_pc:
	case DW_LNS_copy:
	  break;
	case DW_LNS_advance_pc:
	case DW_LNS_set_file:
	case DW_LNS_set_column:
	  (void) read_unsigned_leb128 (abfd, ptr, &bytes_read);
	  ptr += bytes_read;
	  break;
	case DW_LNS_advance_line:
	  (void) read_signed_leb128 (abfd, ptr, &bytes_read);
	  ptr += bytes_read;
	  break;
	case DW_LNS_fixed_advance_pc:
	  ptr += 2;
	  break;
	}
    }

  /* 
   * now scan through the relocations and match the 
   * lineinfo to a section name 
   */
  for(irel = irelbase; irel< irelend; irel++)
    {
      bfd_vma offset;
      asection *sym_sec;
      int i;

      offset = irel->r_offset;
      isym = isymbuf + ELF32_R_SYM (irel->r_info);

      sym_sec = bfd_section_from_elf_index (abfd, isym->st_shndx);

      /* find which line section this rel entry belongs to */
      for(i=0; i< (int) lh->numEntries; i++)
	{
	  if(lh->linfo[i].startOffset <= offset &&
	     offset < lh->linfo[i].startOffset + lh->linfo[i].length)
	    break;
	}

      if(lh->linfo[i].sectionName == NULL)
	lh->linfo[i].sectionName = strdup(sym_sec->name);
    }

  /* now scan through and find the exclude sections */
  for (o = abfd->sections; o != NULL; o = o->next)
    {
      if (o->flags & SEC_EXCLUDE)
	{
	  /* go through the lh entries and mark as discard */
	  int i;
	  for(i=0; i< (int) lh->numEntries; i++)
	    {
	      if(!strcmp(o->name, lh->linfo[i].sectionName))
		lh->linfo[i].discard = 1;
	    }
	}
    }

  elf_section_data(sec)->sec_info = (PTR)(lh);
  
  return TRUE;
}


extern const bfd_target bfd_elf32_ubicom32pic_vec;
#define IS_FDPIC(bfd) ((bfd)->xvec == &bfd_elf32_ubicom32pic_vec)

/* An extension of the elf hash table data structure, containing some
   additional Blackfin-specific data.  */
struct ubicom32pic_elf_link_hash_table
{
  struct elf_link_hash_table elf;

  /* A pointer to the .got section.  */
  asection *sgot;
  /* A pointer to the .rel.got section.  */
  asection *sgotrel;
  /* A pointer to the .rofixup section.  */
  asection *sgotfixup;
  /* A pointer to the .plt section.  */
  asection *splt;
  /* A pointer to the .rel.plt section.  */
  asection *spltrel;
  /* GOT base offset.  */
  bfd_vma got0;
  /* Location of the first non-lazy PLT entry, i.e., the number of
     bytes taken by lazy PLT entries.  */
  bfd_vma plt0;
  /* A hash table holding information about which symbols were
     referenced with which PIC-related relocations.  */
  struct htab *relocs_info;
};

/* Get the Ubicom32 ELF linker hash table from a link_info structure.  */

#define ubicom32pic_hash_table(info) \
  ((struct ubicom32pic_elf_link_hash_table *) ((info)->hash))

#define ubicom32pic_got_section(info) \
  (ubicom32pic_hash_table (info)->sgot)
#define ubicom32pic_gotrel_section(info) \
  (ubicom32pic_hash_table (info)->sgotrel)
#define ubicom32pic_gotfixup_section(info) \
  (ubicom32pic_hash_table (info)->sgotfixup)
#define ubicom32pic_plt_section(info) \
  (ubicom32pic_hash_table (info)->splt)
#define ubicom32pic_pltrel_section(info) \
  (ubicom32pic_hash_table (info)->spltrel)
#define ubicom32pic_relocs_info(info) \
  (ubicom32pic_hash_table (info)->relocs_info)
#define ubicom32pic_got_initial_offset(info) \
  (ubicom32pic_hash_table (info)->got0)
#define ubicom32pic_plt_initial_offset(info) \
  (ubicom32pic_hash_table (info)->plt0)

/* The name of the dynamic interpreter.  This is put in the .interp
   section.  */

#define ELF_DYNAMIC_INTERPRETER "/lib/ld.so.1"

#define DEFAULT_STACK_SIZE 0x20000

/* This structure is used to collect the number of entries present in
   each addressable range of the got.  */
struct _ubicom32pic_dynamic_got_info
{
  /* Several bits of information about the current link.  */
  struct bfd_link_info *info;
  /* Total size needed for GOT entries within the 18- or 32-bit
     ranges.  */
  bfd_vma got17m4, gothilo;
  /* Total size needed for function descriptor entries within the 18-
     or 32-bit ranges.  */
  bfd_vma fd17m4, fdhilo;
  /* Total size needed function descriptor entries referenced in PLT
     entries, that would be profitable to place in offsets close to
     the PIC register.  */
  bfd_vma fdplt;
  /* Total size needed by lazy PLT entries.  */
  bfd_vma lzplt;
  /* Number of relocations carried over from input object files.  */
  unsigned long relocs;
  /* Number of fixups introduced by relocations in input object files.  */
  unsigned long fixups;
};

/* Decide whether a reference to a symbol can be resolved locally or
   not.  If the symbol is protected, we want the local address, but
   its function descriptor must be assigned by the dynamic linker.  */
#define UBICOM32PIC_SYM_LOCAL(INFO, H) \
  (_bfd_elf_symbol_refs_local_p ((H), (INFO), 1) \
   || ! elf_hash_table (INFO)->dynamic_sections_created)
#define UBICOM32PIC_FUNCDESC_LOCAL(INFO, H) \
  ((H)->dynindx == -1 || ! elf_hash_table (INFO)->dynamic_sections_created)

/* This structure collects information on what kind of GOT, PLT or
   function descriptors are required by relocations that reference a
   certain symbol.  */
struct ubicom32pic_relocs_info
{
  /* The index of the symbol, as stored in the relocation r_info, if
     we have a local symbol; -1 otherwise.  */
  long symndx;
  union
  {
    /* The input bfd in which the symbol is defined, if it's a local
       symbol.  */
    bfd *abfd;
    /* If symndx == -1, the hash table entry corresponding to a global
       symbol (even if it turns out to bind locally, in which case it
       should ideally be replaced with section's symndx + addend).  */
    struct elf_link_hash_entry *h;
  } d;
  /* The addend of the relocation that references the symbol.  */
  bfd_vma addend;

  /* The fields above are used to identify an entry.  The fields below
     contain information on how an entry is used and, later on, which
     locations it was assigned.  */
  /* The following 2 fields record whether the symbol+addend above was
     ever referenced with a GOT relocation.  The 17M4 suffix indicates a
     GOT17M4 relocation; hilo is used for GOTLO/GOTHI pairs.  */
  unsigned got17m4;
  unsigned gothilo;
  /* Whether a FUNCDESC relocation references symbol+addend.  */
  unsigned fd;
  /* Whether a FUNCDESC_GOT relocation references symbol+addend.  */
  unsigned fdgot17m4;
  unsigned fdgothilo;
  /* Whether a FUNCDESC_GOTOFF relocation references symbol+addend.  */
  unsigned fdgoff17m4;
  unsigned fdgoffhilo;
  /* Whether symbol+addend is referenced with GOTOFF17M4, GOTOFFLO or
     GOTOFFHI relocations.  The addend doesn't really matter, since we
     envision that this will only be used to check whether the symbol
     is mapped to the same segment as the got.  */
  unsigned gotoff;
  /* Whether symbol+addend is referenced by a LABEL24 relocation.  */
  unsigned call;
  /* Whether symbol+addend is referenced by a 32 or FUNCDESC_VALUE
     relocation.  */
  unsigned sym;
  /* Whether we need a PLT entry for a symbol.  Should be implied by
     something like:
     (call && symndx == -1 && ! BFINFDPIC_SYM_LOCAL (info, d.h))  */
  unsigned plt:1;
  /* Whether a function descriptor should be created in this link unit
     for symbol+addend.  Should be implied by something like:
     (plt || fdgotoff17m4 || fdgotofflohi
      || ((fd || fdgot17m4 || fdgothilo)
          && (symndx != -1 || BFINFDPIC_FUNCDESC_LOCAL (info, d.h))))  */
  unsigned privfd:1;
  /* Whether a lazy PLT entry is needed for this symbol+addend.
     Should be implied by something like:
     (privfd && symndx == -1 && ! BFINFDPIC_SYM_LOCAL (info, d.h)
      && ! (info->flags & DF_BIND_NOW))  */
  unsigned lazyplt:1;
  /* Whether we've already emitted GOT relocations and PLT entries as
     needed for this symbol.  */
  unsigned done:1;

  /* The number of R_byte4_data, R_BFIN_FUNCDESC and R_BFIN_FUNCDESC_VALUE
     relocations referencing the symbol.  */
  unsigned relocs32, relocsfd, relocsfdv;

  /* The number of .rofixups entries and dynamic relocations allocated
     for this symbol, minus any that might have already been used.  */
  unsigned fixups, dynrelocs;

  /* The offsets of the GOT entries assigned to symbol+addend, to the
     function descriptor's address, and to a function descriptor,
     respectively.  Should be zero if unassigned.  The offsets are
     counted from the value that will be assigned to the PIC register,
     not from the beginning of the .got section.  */
  bfd_signed_vma got_entry, fdgot_entry, fd_entry;
  /* The offsets of the PLT entries assigned to symbol+addend,
     non-lazy and lazy, respectively.  If unassigned, should be
     (bfd_vma)-1.  */
  bfd_vma plt_entry, lzplt_entry;
};

/* Create a Ubicom32 ELF linker hash table.  */
static struct bfd_link_hash_table *
ubicom32pic_elf_link_hash_table_create (bfd *abfd)
{
  struct ubicom32pic_elf_link_hash_table *ret;
  bfd_size_type amt = sizeof (struct ubicom32pic_elf_link_hash_table);

  ret = bfd_zalloc (abfd, amt);
  if (ret == NULL)
    return NULL;

  if (!_bfd_elf_link_hash_table_init (&ret->elf, abfd,
				      _bfd_elf_link_hash_newfunc,
				      sizeof (struct elf_link_hash_entry)))
    {
      free (ret);
      return NULL;
    }

  return &ret->elf.root;
}

/* Compute a hash with the key fields of an ubicom32pic_relocs_info entry.  */
static hashval_t
ubicom32pic_relocs_info_hash (const void *entry_)
{
  const struct ubicom32pic_relocs_info *entry = entry_;

  return (entry->symndx == -1
	  ? (long) entry->d.h->root.root.hash
	  : entry->symndx + (long) entry->d.abfd->id * 257) + entry->addend;
}

/* Test whether the key fields of two ubicom32pic_relocs_info entries are
   identical.  */
static int
ubicom32pic_relocs_info_eq (const void *entry1, const void *entry2)
{
  const struct ubicom32pic_relocs_info *e1 = entry1;
  const struct ubicom32pic_relocs_info *e2 = entry2;

  return e1->symndx == e2->symndx && e1->addend == e2->addend
    && (e1->symndx == -1 ? e1->d.h == e2->d.h : e1->d.abfd == e2->d.abfd);
}

/* Find or create an entry in a hash table HT that matches the key
   fields of the given ENTRY.  If it's not found, memory for a new
   entry is allocated in ABFD's obstack.  */
static struct ubicom32pic_relocs_info *
ubicom32pic_relocs_info_find (struct htab *ht,
			   bfd *abfd,
			   const struct ubicom32pic_relocs_info *entry,
			   enum insert_option insert)
{
  struct ubicom32pic_relocs_info **loc =
    (struct ubicom32pic_relocs_info **) htab_find_slot (ht, entry, insert);

  if (! loc)
    return NULL;

  if (*loc)
    return *loc;

  *loc = bfd_zalloc (abfd, sizeof (**loc));

  if (! *loc)
    return *loc;

  (*loc)->symndx = entry->symndx;
  (*loc)->d = entry->d;
  (*loc)->addend = entry->addend;
  (*loc)->plt_entry = (bfd_vma)-1;
  (*loc)->lzplt_entry = (bfd_vma)-1;

  return *loc;
}

/* Obtain the address of the entry in HT associated with H's symbol +
   addend, creating a new entry if none existed.  ABFD is only used
   for memory allocation purposes.  */
inline static struct ubicom32pic_relocs_info *
ubicom32pic_relocs_info_for_global (struct htab *ht,
				 bfd *abfd,
				 struct elf_link_hash_entry *h,
				 bfd_vma addend,
				 enum insert_option insert)
{
  struct ubicom32pic_relocs_info entry;

  entry.symndx = -1;
  entry.d.h = h;
  entry.addend = addend;

  return ubicom32pic_relocs_info_find (ht, abfd, &entry, insert);
}

/* Obtain the address of the entry in HT associated with the SYMNDXth
   local symbol of the input bfd ABFD, plus the addend, creating a new
   entry if none existed.  */
inline static struct ubicom32pic_relocs_info *
ubicom32pic_relocs_info_for_local (struct htab *ht,
				bfd *abfd,
				long symndx,
				bfd_vma addend,
				enum insert_option insert)
{
  struct ubicom32pic_relocs_info entry;

  entry.symndx = symndx;
  entry.d.abfd = abfd;
  entry.addend = addend;

  return ubicom32pic_relocs_info_find (ht, abfd, &entry, insert);
}

/* Merge fields set by check_relocs() of two entries that end up being
   mapped to the same (presumably global) symbol.  */

inline static void
ubicom32pic_pic_merge_early_relocs_info (struct ubicom32pic_relocs_info *e2,
				      struct ubicom32pic_relocs_info const *e1)
{
  e2->got17m4 |= e1->got17m4;
  e2->gothilo |= e1->gothilo;
  e2->fd |= e1->fd;
  e2->fdgot17m4 |= e1->fdgot17m4;
  e2->fdgothilo |= e1->fdgothilo;
  e2->fdgoff17m4 |= e1->fdgoff17m4;
  e2->fdgoffhilo |= e1->fdgoffhilo;
  e2->gotoff |= e1->gotoff;
  e2->call |= e1->call;
  e2->sym |= e1->sym;
}

/* Add a dynamic relocation to the SRELOC section.  */

inline static bfd_vma
ubicom32pic_add_dyn_reloc (bfd *output_bfd, asection *sreloc, bfd_vma offset,
			 int reloc_type, long dynindx, bfd_vma addend,
			 struct ubicom32pic_relocs_info *entry)
{
  Elf_Internal_Rela outrel;
  bfd_vma reloc_offset;

  outrel.r_offset = offset;
  outrel.r_info = ELF32_R_INFO (dynindx, reloc_type);
  outrel.r_addend = addend;

  reloc_offset = sreloc->reloc_count * sizeof (Elf32_External_Rel);
  BFD_ASSERT (reloc_offset < sreloc->size);
  bfd_elf32_swap_reloc_out (output_bfd, &outrel,
			    sreloc->contents + reloc_offset);
  sreloc->reloc_count++;

  /* If the entry's index is zero, this relocation was probably to a
     linkonce section that got discarded.  We reserved a dynamic
     relocation, but it was for another entry than the one we got at
     the time of emitting the relocation.  Unfortunately there's no
     simple way for us to catch this situation, since the relocation
     is cleared right before calling relocate_section, at which point
     we no longer know what the relocation used to point to.  */
  if (entry->symndx)
    {
      BFD_ASSERT (entry->dynrelocs > 0);
      entry->dynrelocs--;
    }

  return reloc_offset;
}

/* Add a fixup to the ROFIXUP section.  */

static bfd_vma
ubicom32pic_add_rofixup (bfd *output_bfd, asection *rofixup, bfd_vma offset,
		       struct ubicom32pic_relocs_info *entry)
{
  bfd_vma fixup_offset;

  if (rofixup->flags & SEC_EXCLUDE)
    return -1;

  fixup_offset = rofixup->reloc_count * 4;
  if (rofixup->contents)
    {
      BFD_ASSERT (fixup_offset < rofixup->size);
      bfd_put_32 (output_bfd, offset, rofixup->contents + fixup_offset);
    }
  rofixup->reloc_count++;

  if (entry && entry->symndx)
    {
      /* See discussion about symndx == 0 in _ubicom32pic_add_dyn_reloc
	 above.  */
      BFD_ASSERT (entry->fixups > 0);
      entry->fixups--;
    }

  return fixup_offset;
}

/* Find the segment number in which OSEC, and output section, is
   located.  */

static unsigned
ubicom32pic_osec_to_segment (bfd *output_bfd, asection *osec)
{
  Elf_Internal_Phdr *p = _bfd_elf_find_segment_containing_section (output_bfd, osec);

  return (p != NULL) ? p - elf_tdata (output_bfd)->phdr : -1;
}

inline static bfd_boolean
ubicom32pic_osec_readonly_p (bfd *output_bfd, asection *osec)
{
  unsigned seg = ubicom32pic_osec_to_segment (output_bfd, osec);

  return ! (elf_tdata (output_bfd)->phdr[seg].p_flags & PF_W);
}


/* Create  a .got section, as well as its additional info field.  This
   is almost entirely copied from
   elflink.c:_bfd_elf_create_got_section().  */

static bfd_boolean
ubicom32pic_elf_create_got_section (bfd *abfd, struct bfd_link_info *info)
{
  flagword flags, pltflags;
  asection *s;
  struct elf_link_hash_entry *h;
  const struct elf_backend_data *bed = get_elf_backend_data (abfd);
  int ptralign;
  int offset;

  /* This function may be called more than once.  */
  s = bfd_get_section_by_name (abfd, ".got");
  if (s != NULL && (s->flags & SEC_LINKER_CREATED) != 0)
    return TRUE;

  /* Machine specific: although pointers are 32-bits wide, we want the
     GOT to be aligned to a 64-bit boundary, such that function
     descriptors in it can be accessed with 64-bit loads and
     stores.  */
  ptralign = 3;

  flags = (SEC_ALLOC | SEC_LOAD | SEC_HAS_CONTENTS | SEC_IN_MEMORY
	   | SEC_LINKER_CREATED);
  pltflags = flags;

  s = bfd_make_section_with_flags (abfd, ".got", flags);
  if (s == NULL
      || !bfd_set_section_alignment (abfd, s, ptralign))
    return FALSE;

  if (bed->want_got_plt)
    {
      s = bfd_make_section_with_flags (abfd, ".got.plt", flags);
      if (s == NULL
	  || !bfd_set_section_alignment (abfd, s, ptralign))
	return FALSE;
    }

  if (bed->want_got_sym)
    {
      /* Define the symbol _GLOBAL_OFFSET_TABLE_ at the start of the .got
	 (or .got.plt) section.  We don't do this in the linker script
	 because we don't want to define the symbol if we are not creating
	 a global offset table.  */
      h = _bfd_elf_define_linkage_sym (abfd, info, s, "__GLOBAL_OFFSET_TABLE_");
      elf_hash_table (info)->hgot = h;
      if (h == NULL)
	return FALSE;

      /* Machine-specific: we want the symbol for executables as
	 well.  */
      if (! bfd_elf_link_record_dynamic_symbol (info, h))
	return FALSE;
    }

  /* The first bit of the global offset table is the header.  */
  s->size += bed->got_header_size;

  /* This is the machine-specific part.  Create and initialize section
     data for the got.  */
  if (IS_FDPIC (abfd))
    {
      ubicom32pic_got_section (info) = s;
      ubicom32pic_relocs_info (info) = htab_try_create (1,
						      ubicom32pic_relocs_info_hash,
						      ubicom32pic_relocs_info_eq,
						      (htab_del) NULL);
      if (! ubicom32pic_relocs_info (info))
	return FALSE;

      s = bfd_make_section_with_flags (abfd, ".rel.got",
				       (flags | SEC_READONLY));
      if (s == NULL
	  || ! bfd_set_section_alignment (abfd, s, 2))
	return FALSE;

      ubicom32pic_gotrel_section (info) = s;

      /* Machine-specific.  */
      s = bfd_make_section_with_flags (abfd, ".rofixup",
				       (flags | SEC_READONLY));
      if (s == NULL
	  || ! bfd_set_section_alignment (abfd, s, 2))
	return FALSE;

      ubicom32pic_gotfixup_section (info) = s;
      offset = -2048;
      flags = BSF_GLOBAL;
    }
  else
    {
      offset = 2048;
      flags = BSF_GLOBAL | BSF_WEAK;
    }

  return TRUE;
}

/* Make sure the got and plt sections exist, and that our pointers in
   the link hash table point to them.  */

static bfd_boolean
ubicom32pic_elf_create_dynamic_sections (bfd *abfd, struct bfd_link_info *info)
{  flagword flags, pltflags;
  asection *s;
  const struct elf_backend_data *bed = get_elf_backend_data (abfd);

  /* We need to create .plt, .rel[a].plt, .got, .got.plt, .dynbss, and
     .rel[a].bss sections.  */

  flags = (SEC_ALLOC | SEC_LOAD | SEC_HAS_CONTENTS | SEC_IN_MEMORY
	   | SEC_LINKER_CREATED);

  pltflags = flags;
  pltflags |= SEC_CODE;
  if (bed->plt_not_loaded)
    pltflags &= ~ (SEC_CODE | SEC_LOAD | SEC_HAS_CONTENTS);
  if (bed->plt_readonly)
    pltflags |= SEC_READONLY;

  s = bfd_make_section_with_flags (abfd, ".plt", pltflags);
  if (s == NULL
      || ! bfd_set_section_alignment (abfd, s, bed->plt_alignment))
    return FALSE;
  /* Blackfin-specific: remember it.  */
  ubicom32pic_plt_section (info) = s;

  if (bed->want_plt_sym)
    {
      /* Define the symbol _PROCEDURE_LINKAGE_TABLE_ at the start of the
	 .plt section.  */
      struct elf_link_hash_entry *h;
      struct bfd_link_hash_entry *bh = NULL;

      if (! (_bfd_generic_link_add_one_symbol
	     (info, abfd, "__PROCEDURE_LINKAGE_TABLE_", BSF_GLOBAL, s, 0, NULL,
	      FALSE, get_elf_backend_data (abfd)->collect, &bh)))
	return FALSE;
      h = (struct elf_link_hash_entry *) bh;
      h->def_regular = 1;
      h->type = STT_OBJECT;

      if (! info->executable
	  && ! bfd_elf_link_record_dynamic_symbol (info, h))
	return FALSE;
    }

  /* Blackfin-specific: we want rel relocations for the plt.  */
  s = bfd_make_section_with_flags (abfd, ".rel.plt", flags | SEC_READONLY);
  if (s == NULL
      || ! bfd_set_section_alignment (abfd, s, bed->s->log_file_align))
    return FALSE;
  /* Blackfin-specific: remember it.  */
  ubicom32pic_pltrel_section (info) = s;

  /* Blackfin-specific: we want to create the GOT in the Blackfin way.  */
  if (! ubicom32pic_elf_create_got_section (abfd, info))
    return FALSE;

  /* Blackfin-specific: make sure we created everything we wanted.  */
  BFD_ASSERT (ubicom32pic_got_section (info) && ubicom32pic_gotrel_section (info)
	      /* && ubicom32pic_gotfixup_section (info) */
	      && ubicom32pic_plt_section (info)
	      && ubicom32pic_pltrel_section (info));

  if (bed->want_dynbss)
    {
      /* The .dynbss section is a place to put symbols which are defined
	 by dynamic objects, are referenced by regular objects, and are
	 not functions.  We must allocate space for them in the process
	 image and use a R_*_COPY reloc to tell the dynamic linker to
	 initialize them at run time.  The linker script puts the .dynbss
	 section into the .bss section of the final image.  */
      s = bfd_make_section_with_flags (abfd, ".dynbss",
				       SEC_ALLOC | SEC_LINKER_CREATED);
      if (s == NULL)
	return FALSE;

      /* The .rel[a].bss section holds copy relocs.  This section is not
     normally needed.  We need to create it here, though, so that the
     linker will map it to an output section.  We can't just create it
     only if we need it, because we will not know whether we need it
     until we have seen all the input files, and the first time the
     main linker code calls BFD after examining all the input files
     (size_dynamic_sections) the input sections have already been
     mapped to the output sections.  If the section turns out not to
     be needed, we can discard it later.  We will never need this
     section when generating a shared object, since they do not use
     copy relocs.  */
      if (! info->shared)
	{
	  s = bfd_make_section_with_flags (abfd,
					   (bed->default_use_rela_p
					    ? ".rela.bss" : ".rel.bss"),
					   flags | SEC_READONLY);
	  if (s == NULL
	      || ! bfd_set_section_alignment (abfd, s, bed->s->log_file_align))
	    return FALSE;
	}
    }

  return TRUE;
}

/* We need dynamic symbols for every section, since segments can
   relocate independently.  */
static bfd_boolean
ubicom32pic_elf_link_omit_section_dynsym (bfd *output_bfd ATTRIBUTE_UNUSED,
				    struct bfd_link_info *info
				    ATTRIBUTE_UNUSED,
				    asection *p ATTRIBUTE_UNUSED)
{
}

/* Look through the relocs for a section during the first phase.

   Besides handling virtual table relocs for gc, we have to deal with
   all sorts of PIC-related relocations.  We describe below the
   general plan on how to handle such relocations, even though we only
   collect information at this point, storing them in hash tables for
   perusal of later passes.

*/
static bfd_boolean
ubicom32pic_elf_check_relocs (bfd *abfd, struct bfd_link_info *info,
			asection *sec, const Elf_Internal_Rela *relocs)
{
}

/* Adjust a symbol defined by a dynamic object and referenced by a
   regular object.  */

static bfd_boolean
ubicom32pic_elf_adjust_dynamic_symbol
(struct bfd_link_info *info ATTRIBUTE_UNUSED,
 struct elf_link_hash_entry *h ATTRIBUTE_UNUSED)
{
}

static bfd_boolean
ubicom32pic_elf_always_size_sections (bfd *output_bfd,
				     struct bfd_link_info *info)
{
}

/* Set the sizes of the dynamic sections.  */

static bfd_boolean
ubicom32pic_elf_size_dynamic_sections (bfd *output_bfd,
				      struct bfd_link_info *info)
{
}

static bfd_boolean
ubicom32pic_elf_relocate_section (bfd * output_bfd,
			    struct bfd_link_info *info,
			    bfd * input_bfd,
			    asection * input_section,
			    bfd_byte * contents,
			    Elf_Internal_Rela * relocs,
			    Elf_Internal_Sym * local_syms,
			    asection ** local_sections)
{
}

/* Perform any actions needed for dynamic symbols.  */
static bfd_boolean
ubicom32pic_elf_finish_dynamic_symbol
(bfd *output_bfd ATTRIBUTE_UNUSED,
 struct bfd_link_info *info ATTRIBUTE_UNUSED,
 struct elf_link_hash_entry *h ATTRIBUTE_UNUSED,
 Elf_Internal_Sym *sym ATTRIBUTE_UNUSED)
{
  return TRUE;
}

static bfd_boolean
ubicom32pic_elf_finish_dynamic_sections (bfd *output_bfd,
					struct bfd_link_info *info)
{
}

static bfd_boolean
ubicom32pic_elf_modify_program_headers (bfd *output_bfd,
					struct bfd_link_info *info)
{
}

static bfd_boolean
ubicom32pic_elf_gc_sweep_hook (bfd *abfd,
			 struct bfd_link_info *info,
			 asection *sec,
			 const Elf_Internal_Rela *relocs)
{
}
/* Decide whether to attempt to turn absptr or lsda encodings in
   shared libraries into pcrel within the given input section.  */

static bfd_boolean
ubicom32pic_elf_use_relative_eh_frame
(bfd *input_bfd ATTRIBUTE_UNUSED,
 struct bfd_link_info *info ATTRIBUTE_UNUSED,
 asection *eh_frame_section ATTRIBUTE_UNUSED)
{
  /* We can't use PC-relative encodings in FDPIC binaries, in general.  */
  return FALSE;
}

/* Adjust the contents of an eh_frame_hdr section before they're output.  */

static bfd_byte
ubicom32pic_elf_encode_eh_address (bfd *abfd,
				struct bfd_link_info *info,
				asection *osec, bfd_vma offset,
				asection *loc_sec, bfd_vma loc_offset,
				bfd_vma *encoded)
{
}
static bfd_boolean
ubicom32pic_elf_copy_private_bfd_data (bfd *ibfd, bfd *obfd)
{
}


#define elf_info_to_howto			ubicom32_info_to_howto_rela
#define elf_info_to_howto_rel			NULL

#define bfd_elf32_bfd_reloc_type_lookup		ubicom32_reloc_type_lookup
#define bfd_elf32_bfd_reloc_name_lookup		ubicom32_reloc_name_lookup
#define bfd_elf32_bfd_relax_section		ubicom32_elf_relax_section

#define elf_backend_relocate_section		ubicom32_elf_relocate_section
#define elf_backend_gc_mark_hook		ubicom32_elf_gc_mark_hook
#define elf_backend_gc_sweep_hook		ubicom32_elf_gc_sweep_hook
#define elf_backend_check_relocs                ubicom32_elf_check_relocs
#define elf_backend_object_p		        ubicom32_elf_object_p

#define elf_backend_discard_info		ubicom32_elf_discard_info

#define elf_backend_can_gc_sections		1

#define bfd_elf32_bfd_set_private_flags		ubicom32_elf_set_private_flags
#define bfd_elf32_bfd_copy_private_bfd_data	ubicom32_elf_copy_private_bfd_data
#define bfd_elf32_bfd_merge_private_bfd_data	ubicom32_elf_merge_private_bfd_data
#define bfd_elf32_bfd_print_private_bfd_data	ubicom32_elf_print_private_bfd_data

#define bfd_elf32_bfd_extcode_relax		NULL

#define TARGET_BIG_SYM	 bfd_elf32_ubicom32_vec
#define TARGET_BIG_NAME  "elf32-ubicom32"

#define ELF_ARCH	 bfd_arch_ubicom32
#define ELF_MACHINE_CODE EM_UBICOM32
#define ELF_MAXPAGESIZE  0x1000

#include "elf32-target.h"

#undef TARGET_BIG_SYM
#define TARGET_BIG_SYM	 bfd_elf32_ubicom32pic_vec
#undef TARGET_BIG_NAME
#define TARGET_BIG_NAME  "elf32-ubicom32pic"
#undef	elf32_bed
#define	elf32_bed		elf32_ubicom32pic_bed

#undef elf_backend_relocate_section
#define elf_backend_relocate_section		ubicom32pic_elf_relocate_section

#undef elf_backend_check_relocs
#define elf_backend_check_relocs                ubicom32pic_elf_check_relocs

#undef elf_backend_gc_sweep_hook
#define elf_backend_gc_sweep_hook		ubicom32pic_elf_gc_sweep_hook
#undef bfd_elf32_bfd_link_hash_table_create
#define bfd_elf32_bfd_link_hash_table_create \
		ubicom32pic_elf_link_hash_table_create
#undef elf_backend_always_size_sections
#define elf_backend_always_size_sections \
		ubicom32pic_elf_always_size_sections
#undef elf_backend_modify_program_headers
#define elf_backend_modify_program_headers \
		ubicom32pic_elf_modify_program_headers
#undef bfd_elf32_bfd_copy_private_bfd_data
#define bfd_elf32_bfd_copy_private_bfd_data \
		ubicom32pic_elf_copy_private_bfd_data

#undef elf_backend_create_dynamic_sections
#define elf_backend_create_dynamic_sections \
		ubicom32pic_elf_create_dynamic_sections
#undef elf_backend_adjust_dynamic_symbol
#define elf_backend_adjust_dynamic_symbol \
		ubicom32pic_elf_adjust_dynamic_symbol
#undef elf_backend_size_dynamic_sections
#define elf_backend_size_dynamic_sections \
		ubicom32pic_elf_size_dynamic_sections
#undef elf_backend_finish_dynamic_symbol
#define elf_backend_finish_dynamic_symbol \
		ubicom32pic_elf_finish_dynamic_symbol
#undef elf_backend_finish_dynamic_sections
#define elf_backend_finish_dynamic_sections \
		ubicom32pic_elf_finish_dynamic_sections

#undef elf_backend_can_make_relative_eh_frame
#define elf_backend_can_make_relative_eh_frame \
		ubicom32pic_elf_use_relative_eh_frame
#undef elf_backend_can_make_lsda_relative_eh_frame
#define elf_backend_can_make_lsda_relative_eh_frame \
		ubicom32pic_elf_use_relative_eh_frame
#undef elf_backend_encode_eh_address
#define elf_backend_encode_eh_address \
		ubicom32pic_elf_encode_eh_address

#undef elf_backend_may_use_rel_p
#define elf_backend_may_use_rel_p       1
#undef elf_backend_may_use_rela_p
#define elf_backend_may_use_rela_p      1
/* We use REL for dynamic relocations only.  */
#undef elf_backend_default_use_rela_p
#define elf_backend_default_use_rela_p  1

#undef elf_backend_omit_section_dynsym
#define elf_backend_omit_section_dynsym ubicom32pic_elf_link_omit_section_dynsym

#undef elf_backend_can_refcount 1
#define elf_backend_can_refcount 1

#undef elf_backend_want_got_plt 0
#define elf_backend_want_got_plt 0

#undef elf_backend_plt_readonly 1
#define elf_backend_plt_readonly 1

#undef elf_backend_want_plt_sym 0
#define elf_backend_want_plt_sym 0

#undef elf_backend_got_header_size     12
#define elf_backend_got_header_size     12

#undef elf_backend_rela_normal         1
#define elf_backend_rela_normal         1

#include "elf32-target.h"
