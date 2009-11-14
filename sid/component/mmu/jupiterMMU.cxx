/*
** jupiterMMU.cxx - An implementation of the Ubicom jupiter MMU
** by Toshiyasu Morita
** Copyright (C) 2009 Ubicom, Inc.
**
**
** Quick intro to the MMU design:
**
** This code was originally derived from the armRemap.cxx file, but has been
** extensively modified.
**
** The MMU has six buses:
**
** data-access-port		(used by the CPU for data access)
** insn-access-port		(used by the CPU for instruction access)
** data-tlb-access-port		(used by sidrefcompare to update the data TLB)
** insn-tlb-access-port		(used by sidrefcompare to update the instruction TLB)
** thread-num-access-port	(used by sidrefcompare to set the thread number)
** privilege-level-access-port	(used by sidrefcompare to set the supervisor bit)
**
** All instruction access should be done through the insn-access-port
** and all data access should be performed through the data-acess-port.
**
** All data TLB accesses should be performed through the data-tlb-access-port
** and all instruction TLB accesses through the insn-tlb-access-port.
** All TLB accesses must be performed as 64-bit reads and writes.
**
** Note:
**
** This MMU only implements the features required for proper operation by
** sidrefcompare. This MMU is NOT usable in a standalone configuration
** without sidrefcompare.
**
** The following features are intentionally not implemented:
**
** 1) TLB replacement policy
**
**    The Jupiter processor performs a TLB lookup before the instruction
**    is determined to be either cancelled or graduated. Practically speaking,
**    this means that instructions which are never executed (such as those
**    immediately after a branch which is taken) affect the state of the
**    pseudo-LRU algorithm.
**
**    Therefore, the TLB replacement policy cannot be properly implemented
**    unless the trace file provides a complete list of addresses which are
**    translated by the TLB in the correct order.
**    MMU implemention.
**
**    Currently, this problem is worked around by relying on the trace file
**    to provide the TLB reload information.
**
** 2) Hardware TLB miss handler and PTEC
**
**    Again, the TLB reload information is supplied by the RTL trace file
**    so it is not necessary to simulate the hardware TLB miss handler
**    or the PTEC.
**
** 3) MMU exception queue
**
**    The data read from the queue is provided in the RTL trace file so
**    this is not simulated.
**
** 4) TLB miss handler thread wakeup
**
**    The information about which thread is currently executing is provided
**    by the RTL trace file. Therfore, the simulator does not "choose" which
**    thread to execute, so it is not necessary to simulate TLB miss handler
**    thread wakeup.
**
** Basically, we assume there is never a TLB miss because the RTL trace file
** should have information to preload the TLB entry before the instruction
** which uses the TLB entry is executed.
**
** Common abbreviations used in this file:
**
** vaddr = virtal address
** paddr = physical address
** ASID  = Address Space IDentifier
** TLB   = Translation Lookaside Buffer
** DTLB  = Data TLB
** ITLB  = Instruction TLB
** PTE   = Process Table Entry
** PPN   = Physical Page Number
** VPN   = Virtual Page Number
*/

//#define CHECK_TLB_INDEX

#define TRANSLATED_ADDRESS(x)		(x < 0xb0000000)
#define MMU_REGISTER_START_ADDRESS	0xb9000e00
#define MMU_REGISTER_END_ADDRESS	0xb9001000
#define MMU_REGISTERS_NUM		((MMU_REGISTER_END_ADDRESS - MMU_REGISTER_START_ADDRESS) / 4)

// Number of hardware threads
#define HW_THREADS_NUM		12

// The number of hardware TLB entries
#define TLB_ENTRIES_NUM		64
#define TLB_ENTRIES_SHIFTS_NUM	6

/*************************************
* Start MMU configuration macros 
*************************************/

/* MMU page size - 1 = 8kbytes, 3 = 16kbytes */

#define PAGE_MASK			(MMU_register[0] & 3)

/*************************************
* End MMU configuration macros 
*************************************/
/*************************************
* Start pseudo-LRU configuration macros 
*************************************/

#define TREE_NODES_NUM	((TLB_ENTRIES_NUM * 2) - 1)
#define LAST_NODE_NUM	(TREE_NODES_NUM - 1)

/*************************************
* End pseudo-LRU configuration macros 
*************************************/
/*************************************
* Start TLB entry macros 
*************************************/

/*
** The Jupiter hardware (and software) TLB value is in this format:
**
** |vpn|asid|ppn|r|w|x|s|v|
**
** where:
**
** field    description          # of  bits   bit positions
** --------------------------------------------------------
** vpn    virtual page number    19 bits       bits 52:34
** asid   address space ID       10 bits       bits 33:24
** ppn    physical page number   19 bits       bits 23:5
** r      read persmission        1 bit        bit  4 
** w      write permission        1 bit        bit  3 
** x      execute permission      1 bit        bit  2 
** s      supervisor permission   1 bit        bit  1
** v      valid qualifier         1 bit        bit  0
**
** IMPORTANT NOTE IMPORTANT NOTE IMPORTANT NOTE IMPORTANT NOTE
**
** The "supervisor permission" bit is inverted!
**
** 0 = supervisor mode
** 1 = user mode
**
** IMPORTANT NOTE IMPORTANT NOTE IMPORTANT NOTE IMPORTANT NOTE
*/

/*
** Note: "tlb" is a long long * (pointer to a 64-bit value) macros should return int
** in case the code prints the value with %d or %x.
*/

/* The upper 19 bits of the virtual page of the TLB entry (19 bits) */
#define TLB_ENTRY_VPN(tlb, index)		((int)(tlb[index] >> 34) & 0x7ffff)

/* The ASID of the TLB entry (10 bits) */
#define TLB_ENTRY_ASID(tlb, index)		((int)(tlb[index] >> 24) & 0x3ff)

/* The physical page page number of the TLB entry (20 bits) */
#define TLB_ENTRY_PPN(tlb, index)		((int)(tlb[index] >> 5) & 0x7ffff)

/* The read permission bit for the TLB entry (1 bit)*/
#define TLB_ENTRY_READ_BIT(tlb, index)		((int)(tlb[index] >> 4) & 1)

/* The write permission bit for the TLB entry (1 bit) */
#define TLB_ENTRY_WRITE_BIT(tlb, index)		((int)(tlb[index] >> 3) & 1)

/* The execute permission bit for the TLB entry (1 bit) */
#define TLB_ENTRY_EXECUTE_BIT(tlb, index)	((int)(tlb[index] >> 2) & 1)

/* The supervisor permission bit for the TLB entry (1 bit) */
/* 0 = supervisor mode, 1 = user mode - this is the way the hardware works! */
#define TLB_ENTRY_SUPERVISOR_BIT(tlb, index)	((int)(tlb[index] >> 1) & 1)

/* The valid bit for the TLB entry (1 bit) */
#define TLB_ENTRY_VALID_BIT(tlb, index)		((int)(tlb[index] >> 0) & 1)

/*************************************
* End TLB entry macros 
*************************************/
/*************************************
* MMU register offsets
*************************************/

/*
** Note: The values in the Jupiter Chip Specification section 9.1: MMU registers are BYTE indexes.
**       These are INT indexes (byte index / 4) 
*/

#define CONFIG		0
#define PTEC_CFG0	1
#define PTEC_CFG1	2
#define PTEC_CFG2	3
#define MISSQW0		4
#define MISSQW1		5
#define RESTART		6
#define INSERTW0	7
#define INSERTW1	8
#define I_PURGE		9
#define D_PURGE		10
#define PTEC_ERR	11
#define TLB_IDX		12
#define ENTRYW0		13
#define ENTRYW21	14
#define STATSU		15

/*************************************
* MMU register offsets
*************************************/
/*************************************
* Start ASID access macros 
*************************************/

#define ASID0(thread_num) 	((MMU_register[(0x104 + (thread_num << 4)) >> 2] >>  0) & 0x3ff)
#define ASID1(thread_num) 	((MMU_register[(0x104 + (thread_num << 4)) >> 2] >> 10) & 0x3ff)
#define ASID2(thread_num) 	((MMU_register[(0x104 + (thread_num << 4)) >> 2] >> 20) & 0x3ff)

#define CMP_0_EN(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >> 24) & 1)
#define CMP_1_EN(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >> 25) & 1)
#define CMP_2_EN(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >> 26) & 1)

#define ASID_CMP0(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >>  0) & 0xf)
#define ASID_CMP1(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >>  8) & 0xf)
#define ASID_CMP2(thread_num)	((MMU_register[(0x108 + (thread_num << 4)) >> 2] >> 16) & 0xf)

#define ASID_MASK0(thread_num)	((MMU_register[(0x10c + (thread_num << 4)) >> 2] >>   0) & 0xf)
#define ASID_MASK1(thread_num)	((MMU_register[(0x10c + (thread_num << 4)) >> 2] >>   8) & 0xf)
#define ASID_MASK2(thread_num)	((MMU_register[(0x10c + (thread_num << 4)) >> 2] >>  16) & 0xf)

/*************************************
* End ASID access macros 
*************************************/
/*************************************
* Start PTEC access macros 
*************************************/

#define PTEC_ENABLED		(MMU_register[0] & (1 << 4))

#define ATAG_BASE		((MMU_register[0x8 >> 2] >> 7) & ((1 << 25) - 1))
#define ENTRY_BASE		((MMU_register[0xc >> 2] >> 7) & ((1 << 25) - 1))

/* This is the equivalent of "ENTRYO_BITS" in the manual, but renamed to be less confusing */

#define PTEC_ENTRIES_LOG2	((MMU_register[0x4 >> 2] >> 16) & ((1 << 5) - 1))

#define PTEC_ENTRIES_NUM 	(1 << PTEC_ENTRIES_LOG2)

#define PTEC_TAG0(value)	((value >> 26) & ((1 <<  6) - 1))
#define PTEC_ASID0(value)	((value >> 16) & ((1 << 10) - 1))
#define PTEC_TAG1(value)	((value >> 10) & ((1 <<  6) - 1))
#define PTEC_ASID1(value)	((value >>  0) & ((1 << 10) - 1))

/*************************************
* End PTEC access macros 
*************************************/

#include "config.h"
#include "tconfig.h"
 
#include <sidcomp.h>
#include <sidso.h>
#include <sidcomputil.h>
#include <sidattrutil.h>
#include <sidmiscutil.h>
#include <sidpinutil.h>
#include <sidbusutil.h>
#include <sidtypes.h>
#include <sidwatchutil.h>
#include <stdint.h>

using std::map;
using std::vector;
using std::string;
using std::ostream;
using std::istream;
using std::pair;
using std::ios;

using sid::component;
using sid::bus;
using sid::host_int_1;
using sid::host_int_4;
using sid::little_int_1;
using sid::little_int_2;
using sid::little_int_4;
using sid::little_int_8;
using sid::big_int_1;
using sid::big_int_2;
using sid::big_int_4;
using sid::big_int_8;
using sid::component_library;
using sid::COMPONENT_LIBRARY_MAGIC;

using sidutil::attribute_coder_base;
using sidutil::attribute_coder_virtual_parameterized;
using sidutil::fixed_attribute_map_component;
using sidutil::fixed_bus_map_component;
using sidutil::fixed_pin_map_component;
using sidutil::fixed_accessor_map_component;
using sidutil::make_attribute;
using sidutil::parse_attribute;
using sidutil::no_relation_component;
using sidutil::callback_pin;
using sidutil::output_pin;
using sidutil::word_bus;
using sidutil::self_watcher;
using sidutil::tokenize;

#include <map>
#include <vector>
#include <string>

#ifdef CHECK_TLB_INDEX
typedef struct {

	int value;			/* Decision value; either 0 or 1 */
	int parent;			/* Index of parent node */
	int child;			/* Index of left child; index of right child is +1 */

} TREE_NODE;

int debug_plru_flag = 1;
#endif

typedef long long int TLB_ENTRY;

extern int running_flag;
int debug_mmu_flag = 0;

class jupiterMMU:

	public virtual component,
	protected fixed_attribute_map_component,
	protected fixed_bus_map_component,
	protected fixed_pin_map_component,
	protected fixed_accessor_map_component,
	protected no_relation_component
{
	public:
		jupiterMMU();
		~jupiterMMU () throw () {}

		/* These methods are called by the methods in the insn_access and data_access classes */

		bus::status write(host_int_4 address, little_int_1 data, int insn_flag) throw();
		bus::status write(host_int_4 address, little_int_2 data, int insn_flag) throw();
		bus::status write(host_int_4 address, little_int_4 data, int insn_flag) throw();
		bus::status write(host_int_4 address, little_int_8 data, int insn_flag) throw();
		bus::status write(host_int_4 address, big_int_1 data, int insn_flag) throw();
		bus::status write(host_int_4 address, big_int_2 data, int insn_flag) throw();
		bus::status write(host_int_4 address, big_int_4 data, int insn_flag) throw();
		bus::status write(host_int_4 address, big_int_8 data, int insn_flag) throw();

		bus::status read(host_int_4 address, little_int_1 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, little_int_2 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, little_int_4 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, little_int_8 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, big_int_1 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, big_int_2 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, big_int_4 &data, int insn_flag) throw();
		bus::status read(host_int_4 address, big_int_8 &data, int insn_flag) throw();

		long long int reformat_PTEC_to_TLB(int tag, int entry, int index);
		void check_PTEC(TLB_ENTRY *tlb, host_int_4 address, long long int data);

		bus::status TLB_write(host_int_4 address, little_int_1 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, little_int_2 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, little_int_4 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, little_int_8 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, big_int_1 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, big_int_2 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, big_int_4 data, int insn_flag) throw();
		bus::status TLB_write(host_int_4 address, big_int_8 data, int insn_flag) throw();

		bus::status TLB_read(host_int_4 address, little_int_1 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, little_int_2 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, little_int_4 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, little_int_8 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, big_int_1 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, big_int_2 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, big_int_4 &data, int insn_flag) throw();
		bus::status TLB_read(host_int_4 address, big_int_8 &data, int insn_flag) throw();

	private:

		class data_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				data_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {
					return mmu->write(address, data, 0);
				}
				bus::status read(host_int_4 address, little_int_1 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {
					return mmu->read(address, data, 0);
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {
					return mmu->read(address, data, 0);
				}
			};

		class insn_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				insn_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {
					return mmu->write(address, data, 1);
				}
				bus::status read(host_int_4 address, little_int_1 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {
					return mmu->read(address, data, 1);
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {
					return mmu->read(address, data, 1);
				}
		};

		class data_TLB_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				data_TLB_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {
					mmu->TLB_write(address, data, 0);
					return bus::ok;
				}

				bus::status read(host_int_4 address, little_int_1 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {
					mmu->TLB_read(address, data, 0);
					return bus::ok;
				}
		};

		class insn_TLB_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				insn_TLB_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {
					mmu->TLB_write(address, data, 1);
					return bus::ok;
				}

				bus::status read(host_int_4 address, little_int_1 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {
					mmu->TLB_read(address, data, 1);
					return bus::ok;
				}
		};

		/* Bus for setting the thread_number */

		class thread_num_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				thread_num_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					if (debug_mmu_flag)
						printf("jupiterMMU: current_thread_num set to %d\n", (int)data);

					mmu->current_thread_num = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {

					if (data >= HW_THREADS_NUM) {
						printf("Tried to set illegal thread number %d (max thread num is %d)\n", (int)data, HW_THREADS_NUM-1);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->current_thread_num = data;
					return bus::ok;
				}

				bus::status read(host_int_4 address, little_int_1 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {
					data = mmu->current_thread_num;
					return bus::ok;
				}
		};

		/* Bus for setting the privilege level */

		class privilege_level_access: public bus
		{
			class jupiterMMU *mmu;

			public:

				privilege_level_access(jupiterMMU *mmu) : mmu(mmu) { };

				bus::status write(host_int_4 address, little_int_1 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_2 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_4 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, little_int_8 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_1 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_2 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_4 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					if (debug_mmu_flag)
						printf("jupiterMMU: privilege_level set to %d\n", (int)data);

					mmu->privilege_level = data;
					return bus::ok;
				}
				bus::status write(host_int_4 address, big_int_8 data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					mmu->privilege_level = data;
					return bus::ok;
				}

				bus::status read(host_int_4 address, little_int_1 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_2 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_4 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, little_int_8 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_1 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_2 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_4 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
				bus::status read(host_int_4 address, big_int_8 &data) throw() {

					if (data & ~1) {
						printf("Privilege level must be 0 or 1, but was set to %d\n", (int)data);
						printf("Rerun sidrefcompare with -d flag to enable debug output\n");
						printf("** FAIL **\n");
						abort();
					}

					data = mmu->privilege_level;
					return bus::ok;
				}
		};

		/* Buses for incoming instruction fetch/data access to virtual addresses */
		data_access data_bus;
		insn_access insn_bus;

		/* Backdoor bus for TLB access */
		data_TLB_access data_TLB_bus;
		insn_TLB_access insn_TLB_bus;

		/* Backdoor bus for accessing the current thread number */
		thread_num_access thread_num_bus;

		/* Backdoor bus for setting the privilege_level (supervisor bit) */	
		privilege_level_access privilege_level_bus;

		// MMU registers - see the Jupiter manual section 9.1.16
		// for a description of the hardware registers.
		host_int_4 MMU_register[MMU_REGISTERS_NUM];

		/* TLB entries */
		TLB_ENTRY data_TLB[TLB_ENTRIES_NUM];
		TLB_ENTRY insn_TLB[TLB_ENTRIES_NUM];

		/* Bus for accessing physical memory */
		bus *downstream_bus;

		// Are we currently applying the translation map?
		bool enabled_flag;

		/* Current privilege level. (0 = supervisor mode, 1 = user mode - yes, this is intentional) */
		int privilege_level;

		/* The MMU must know which hardware thread is currently executing */
		int current_thread_num;

		/* Main address translation routine */
		int protection_check(TLB_ENTRY *tlb, int index, int read_bit, int write_bit, int execute_bit);
		int select_ASID(host_int_4 vaddr, int &asid);
		bus::status translate_address(host_int_4 vaddr, host_int_4 &paddr, int read_bit, int write_bit, int execute_bit);
		void snoop_write(host_int_4 vaddr, host_int_4 data);

		void reset(host_int_4 value);
		void enable(host_int_4 value);
		host_int_4 resetStatus;

		callback_pin<jupiterMMU> resetPin, enable_pin;
		friend class callback_pin<jupiterMMU>;

		output_pin halt;

		// State save/restore support.
		string save_state();
		sid::component::status restore_state(const string& state);
		friend ostream& operator<< (ostream& op, const jupiterMMU& obj);
		friend istream& operator>> (istream& ip, jupiterMMU& obj);

		// Triggerpoint support.
		friend class self_watcher<jupiterMMU>;
		self_watcher<jupiterMMU> triggerpoint_manager;

#ifdef CHECK_TLB_INDEXX
		TREE_NODE tree[TREE_NODES_NUM];

		// pseudo-LRU data
		int remap_tree_index_to_tlb_index[TLB_ENTRIES_NUM];
		int remap_tlb_index_to_tree_index[TLB_ENTRIES_NUM];
		uint64_t plru_tlb[TLB_ENTRIES_NUM];
		int plru_hits, plru_accesses;

		// pseudo-LRU code
		void Build_PLRU_Tree(void);
		void Dump_PLRU_Tree(void);
		int Reference_PLRU_Entry(int tlb_index);
		int Get_PLRU_Entry(void);
		void Init_PLRU(void);
		int Check_PLRU_TLB_Entries(uint64_t address);
#endif
};

jupiterMMU::jupiterMMU()
	: data_bus(this), insn_bus(this), data_TLB_bus(this), insn_TLB_bus(this), privilege_level_bus(this), thread_num_bus(this), downstream_bus(0), resetStatus(0),
	  enabled_flag(false), resetPin(this, &jupiterMMU::reset), enable_pin(this, &jupiterMMU::enable), triggerpoint_manager(this)
{
	/* Reset registers values current as of 10/8/2009 - TM */

	memset(this->MMU_register, 0, MMU_REGISTERS_NUM * sizeof(host_int_4));
	MMU_register[CONFIG]    = 0x000000f3;
	MMU_register[PTEC_CFG0] = 0x00005000;

	add_accessor("all", &downstream_bus);
	add_attribute_virtual("state-snapshot", this, &jupiterMMU::restore_state, &jupiterMMU::save_state);
	add_bus("data-access-port", dynamic_cast<sid::bus *>(&data_bus));
	add_bus("insn-access-port", dynamic_cast<sid::bus *>(&insn_bus));
	add_bus("data-tlb-access-port",  dynamic_cast<sid::bus *>(&data_TLB_bus));
	add_bus("insn-tlb-access-port",  dynamic_cast<sid::bus *>(&insn_TLB_bus));
	add_bus("thread-num-access-port",       dynamic_cast<sid::bus *>(&thread_num_bus));
	add_bus("privilege-level-access-port", dynamic_cast<sid::bus *>(&privilege_level_bus));
	add_pin("reset", &resetPin);
	add_pin("enable", &enable_pin);
	add_pin("halt!", &halt);

#ifdef CHECK_TLB_INDEX
	Init_PLRU();
#endif
}

void debug_TLB_entry(TLB_ENTRY *tlb, int insn_flag, int index)

{
	if (debug_mmu_flag) {

		printf(insn_flag ? "insn" : "data");

		printf(" TLB entry: %d: ASID: %x, VPN: %08x, PPN: %08x, R: %d, W: %d, X: %d, S: %d, V: %d\n",
			index, TLB_ENTRY_ASID(tlb, index), TLB_ENTRY_VPN(tlb, index) << 13, TLB_ENTRY_PPN(tlb, index) << 13,
			TLB_ENTRY_READ_BIT(tlb, index), TLB_ENTRY_WRITE_BIT(tlb, index), TLB_ENTRY_EXECUTE_BIT(tlb, index), TLB_ENTRY_SUPERVISOR_BIT(tlb, index),
			TLB_ENTRY_VALID_BIT(tlb, index));
	}
}

/*************************************
* Start pseudo-LRU code
*************************************/

#ifdef CHECK_TLB_INDEX

void jupiterMMU::Build_PLRU_Tree(void)

{
	int i, j, tree_index, parent_index;

	/* This code builds the binary tree from the bottom to the top.
	   Build first layer first (32 nodes) then second layer (16 nodes), etc. */

	memset(tree, 0, sizeof(tree));

	tree_index = 0;

	/* Build the layers of the tree */

	for (i=TLB_ENTRIES_NUM; i; i>>=1) {

		plru_tlb[i] = 0;

		parent_index = (i == 1) ? 0 : (tree_index + i);

		/* Build one layer of the tree */

		for (j=0; j<i; j++) {

			tree[tree_index].parent = parent_index;

			if (!(j & 1))
				tree[parent_index].child = tree_index;
			else
				parent_index++;

			tree_index++;
		}
	}

	plru_hits = plru_accesses = 0;
}

void jupiterMMU::Dump_PLRU_Tree(void)

{
	int i, j, node_index;

	for (i=0; i<TREE_NODES_NUM; i++) {

		printf("node %3d: value: %d, parent: %3d, left: %3d, right: %3d\n",
			i, tree[i].value, tree[i].parent, tree[i].child, tree[i].child + 1);
	}
}

int jupiterMMU::Reference_PLRU_Entry(int tree_index)

{
	int parent_index;

	if (debug_plru_flag)
		printf("jupiterMMU: Reference_PLRU_Entry(%d)\n", tree_index);

	do {
		parent_index = tree[tree_index].parent;

		/* Section 9.1.12 Replacement algorithm
		   ... When a(sp) entry is referenced or inserted, the values in all it's(sp) parent nodes are set to indicate the other side of the branch
		   is now least recently used. */

		if ((tree[parent_index].child + tree[parent_index].value) == tree_index)
			tree[parent_index].value ^= 1;

		tree_index = parent_index;

//		if (debug_mmu_flag)
//			printf("    Flipped bit at tree_index: %d\n", tree_index);

	} while (tree_index != LAST_NODE_NUM);
}

int jupiterMMU::Get_PLRU_Entry(void)

{
	int tree_index;

	/* Traverse until we hit a leaf node */

	for (tree_index = LAST_NODE_NUM; tree_index >= TLB_ENTRIES_NUM;)
		tree_index = tree[tree_index].child + tree[tree_index].value;

	
	if (debug_plru_flag)
		printf("    jupiterMMU::Get_PLRU_Entry(): tree_index: %d, tlb_index: %d\n", tree_index, remap_tree_index_to_tlb_index[tree_index]);

	Reference_PLRU_Entry(tree_index);

	return tree_index;
}

void jupiterMMU::Init_PLRU(void) 
{
	int tlb_index, tree_index;

	/* Initialize the tree. */

	Build_PLRU_Tree();

	/* Allocate all of the TLB entries to build the remap tables */

	for (tlb_index=0; tlb_index<TLB_ENTRIES_NUM; tlb_index++) {

		tree_index = Get_PLRU_Entry();

		printf("remapped tree_index %d to tlb_index %d\n", tree_index, tlb_index);

		remap_tlb_index_to_tree_index[tlb_index] = tree_index;
		remap_tree_index_to_tlb_index[tree_index] = tlb_index;
	}

	/* Reinitialize the tree for use. */
	Build_PLRU_Tree();
}

#endif

/*************************************
* End pseudo-LRU code
*************************************/
/*************************************
* Start translation read/write methods
*************************************/

int jupiterMMU::protection_check(TLB_ENTRY *tlb, int index, int read_bit, int write_bit, int execute_bit)

{
	if (read_bit && !TLB_ENTRY_READ_BIT(tlb, index)) {
		printf("jupiterMMU: read protection violation\n");
		return 0;
	}

	if (write_bit && !TLB_ENTRY_WRITE_BIT(tlb, index)) {
		printf("jupiterMMU: write protection violation\n");
		return 0;
	}

	if (execute_bit && !TLB_ENTRY_EXECUTE_BIT(tlb, index)) {
		printf("jupiterMMU: execute protection violation\n");
		return 0;
	}

	if (privilege_level && !TLB_ENTRY_SUPERVISOR_BIT(tlb, index)) {
		printf("jupiterMMU: supervisor protection violation: CPU in user mode accessed TLB requiring supervisor mode\n");
		return 0;
	}

	return 1;
}

int jupiterMMU::select_ASID(host_int_4 vaddr, int &asid)

{
	int upper_vaddr_bits, matches;

	matches = 0;

	upper_vaddr_bits = (vaddr >> 28) & 0x0f;

	if (CMP_0_EN(current_thread_num)) {
		if ((upper_vaddr_bits & ASID_MASK0(current_thread_num)) == ASID_CMP0(current_thread_num)) {
			asid = ASID0(current_thread_num);
			matches++;
		}
	}

	if (CMP_1_EN(current_thread_num)) {
		if ((upper_vaddr_bits & ASID_MASK1(current_thread_num)) == ASID_CMP1(current_thread_num)) {
			asid = ASID1(current_thread_num);
			matches++;
		}
	}

	if (CMP_2_EN(current_thread_num)) {
		if ((upper_vaddr_bits & ASID_MASK2(current_thread_num)) == ASID_CMP2(current_thread_num)) {
			asid = ASID2(current_thread_num);
			matches++;
		}
	}

	return matches;
}

bus::status jupiterMMU::translate_address(host_int_4 vaddr, host_int_4 &paddr, int read_bit, int write_bit, int execute_bit)

{
	int upper_vaddr_bits, asid, i, matches;
	TLB_ENTRY *tlb;

	if (!enabled_flag || !TRANSLATED_ADDRESS(vaddr)) {
		paddr = vaddr;
		return bus::ok;
	}

	/* Determine which ASID matches the virtual address. */

	upper_vaddr_bits = (vaddr >> 28) & 0x0f;

	if (debug_mmu_flag) {
		printf("Start of translation: vaddr: %x, R: %d, W: %d, X: %d\n", (int)vaddr, read_bit, write_bit, execute_bit);
		printf("upper_vaddr_bits: %d\n", upper_vaddr_bits);
		printf("CMP_0_EN: %d, ASID_MASK0: %x, ASID_CMP0: %x, ASID0: %x\n", CMP_0_EN(current_thread_num), ASID_MASK0(current_thread_num),
			ASID_CMP0(current_thread_num), ASID0(current_thread_num));
		printf("CMP_1_EN: %d, ASID_MASK1: %x, ASID_CMP1: %x, ASID1: %x\n", CMP_1_EN(current_thread_num), ASID_MASK1(current_thread_num),
			ASID_CMP1(current_thread_num), ASID1(current_thread_num));
		printf("CMP_2_EN: %d, ASID_MASK2: %x, ASID_CMP2: %x, ASID2; %x\n", CMP_2_EN(current_thread_num), ASID_MASK2(current_thread_num),
			ASID_CMP2(current_thread_num), ASID2(current_thread_num));
	}

	matches = select_ASID(vaddr, asid);

	/* Ensure that an ASID matched the virtual address */

	if (!matches) {
		printf("No matching ASID found for memory access asid: %x, vaddr: %x\n", asid, vaddr);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	} else if (matches > 1) {
		printf("%d matching ASID found for memory access asid: %x, vaddr: %x\n", matches, asid, vaddr);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("matched ASID: 0x%x\n", asid);

	/* Now that we have a valid ASID, we can search through the TLB entries to find one which matches. */

	upper_vaddr_bits = vaddr >> 13;

	/* The upper_vaddr_bits is always the highest 13 bits, so the LSB must be cleared in 16k page mode. */

	if (PAGE_MASK == 3)
		upper_vaddr_bits &= ~1;

	/* Select either data TLB or instruction TLB depending on access type */
	tlb = execute_bit ? insn_TLB : data_TLB;

	for (matches=i=0; i<TLB_ENTRIES_NUM; i++) {

		if (!TLB_ENTRY_VALID_BIT(tlb, i))
			continue;

		if (debug_mmu_flag)
			printf("checking ");

		debug_TLB_entry(tlb, execute_bit, i);

		if (TLB_ENTRY_ASID(tlb, i) != asid) {

			if (debug_mmu_flag)
				printf("...this TLB entry does not match (reason: TLB ASID: %x != ASID: %x)\n", TLB_ENTRY_ASID(tlb, i), asid);

			continue;

		} else if (TLB_ENTRY_VPN(tlb, i) != upper_vaddr_bits) {

			if (debug_mmu_flag)
				printf("...this TLB entry does not match (reason: TLB VPN: %x != VPN: %x)\n", TLB_ENTRY_VPN(tlb, i), upper_vaddr_bits);

			continue;

		} else {

			if (debug_mmu_flag)
				printf("...this TLB entry matches ASID & VPN\n");
		}

		if (!protection_check(tlb, i, read_bit, write_bit, execute_bit)) {
			printf("MMU protection violation\n");
			printf("Should never happen; probably bug in trace file or sidrefcompare\n");
			printf("Rerun sidrefcompare with -d flag to enable debug output\n");
			printf("** FAIL **\n");
			abort();
		}

#ifdef CHECK_TLB_INDEX
		if (!execute_bit)
			Reference_PLRU_Entry(remap_tlb_index_to_tree_index[i]);
#endif

		switch (PAGE_MASK) {

			case 1:

				/* The TLB_ENTRY_PPN is always 19 bits regardless of the page size.
				   For 8k mode, we need to OR in the lower 13 bits of the virtual address. */

				paddr = (TLB_ENTRY_PPN(tlb, i) << 13) | (vaddr & ((1 << 13) - 1));
				matches++;
				break;

			case 3:

				/* The TLB_ENTRY_PPN is always 19 bits regardless of the page size.
				   For 16k mode, we need to OR in the lower 14 bits of the virtual address. */

				paddr = (TLB_ENTRY_PPN(tlb, i) << 13) | (vaddr & ((1 << 14) - 1));
				matches++;
				break;

			default:

				/* Page size is reserved (Jupiter manual section 9.1.16) */
				assert(0);
		}
	}

	if (!matches) {
		printf("No matching TLB entries found for memory access ASID: %x, vaddr: %x\n", asid, (int)vaddr);
		printf("Should never happen; probably bug in either trace file or sidrefcompare\n");
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	} else if (matches != 1) {
		printf("%d matching TLB entries found for memory access ASID: %x, vaddr: %x\n", matches, asid, (int)vaddr);
		printf("Should never happen; probably bug in trace file or sidrefcompare\n");
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (paddr < 0xb0000000) {
		printf("MMU translated virtual address %x to physical address %x in unmapped space\n", (int)vaddr, (int)paddr);
		printf("Should never happen; probably bug in testcase or sidrefcompare\n");
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("End of translation; vaddr: %x => paddr: %x\n", vaddr, paddr);

	return bus::ok;
}

void jupiterMMU::snoop_write(host_int_4 vaddr, host_int_4 data)
{
	int offset;

	/* We translate all addresses below 0xb0000000. For addresses above 0xb0000000, we only intercept
	   MMU accesses and pass through all other addresses. */

	if ((vaddr >= MMU_REGISTER_START_ADDRESS) && (vaddr < MMU_REGISTER_END_ADDRESS)) {

		offset = (vaddr - MMU_REGISTER_START_ADDRESS) >> 2;

		MMU_register[offset] = data;

		switch (offset) {

			case INSERTW1:

				break;



		}
	}
}

/*************************************
* End translation read/write methods
*************************************/
/*************************************
* Start read/write memory methods
*************************************/

bus::status jupiterMMU::write(host_int_4 address, little_int_1 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, little_int_2 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, little_int_4 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, little_int_8 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, big_int_1 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	if (debug_mmu_flag)
		printf("jupiterMMU: write address: %08x = %02x\n", paddr, (int)data);

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, big_int_2 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	if (debug_mmu_flag)
		printf("jupiterMMU: write address: %08x = %04x\n", paddr, (int)data);

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, big_int_4 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	if (debug_mmu_flag)
		printf("jupiterMMU: write address: %08x = %08x\n", paddr, (int)data);

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::write(host_int_4 address, big_int_8 data, int insn_flag) throw ()
{
	host_int_4 paddr;
	bus::status retval;

	snoop_write(address, data);

	if (translate_address(address, paddr, 0, 1, insn_flag) == bus::unmapped)
		return bus::unmapped;

	if (debug_mmu_flag)
		printf("jupiterMMU: write address: %08x = %08llx\n", paddr, (long long int)data);

	retval = downstream_bus->write(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to write %x to unmapped address %x!\n", (int)data, (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, little_int_1 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, little_int_2 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, little_int_4 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, little_int_8 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, big_int_1 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, big_int_2 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, big_int_4 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

bus::status jupiterMMU::read(host_int_4 address, big_int_8 &data, int insn_flag) throw()
{
	host_int_4 paddr;
	bus::status retval;

	if (translate_address(address, paddr, 1, 0, insn_flag) == bus::unmapped)
		return bus::unmapped;

	retval = downstream_bus->read(paddr, data);

	if (retval == bus::unmapped && running_flag) {
		printf("jupiterMMU: CPU attempted to read from unmapped address %x!\n", (int)address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	if (debug_mmu_flag)
		printf("jupiterMMU: read address %08x = %02x\n", paddr, (int)data);

	return retval;
}

/*************************************
* End read/write memory methods
*************************************/
/*************************************
* Start read/write TLB methods
*************************************/

bus::status jupiterMMU::TLB_write(host_int_4 address, little_int_1 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, little_int_2 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, little_int_4 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

/*
** long long int jupiterMMU::reformat_PTEC_to_TLB(int tag, int entry, int index);
**
** Reformat the PTEC entry into TLB format so it can be easily compared against the TLB.
*/

long long int jupiterMMU::reformat_PTEC_to_TLB(int tag, int entry, int index)

{
	long long int perms, ppn, asid, vpn, tlb;
	long long int vpn_index_bits, vpn_tag_bits, vpn_entry_bits;

	perms = tag & ((1 << 5) - 1);
	ppn   = (entry >> 12) & ((1 << 20) - 1);
	asid  = ((long long int)tag & ((1 << 10) - 1)) << 33;

	/* VPN = (7 bits from the PTEC entry (rtag)) + (6 bits from the PTEC_TAG (tag)) + (PTEC_ENTRIES_LOG2 bits from the PTEC index) */

	vpn_index_bits  = (asid ^ index) & ((1 << PTEC_ENTRIES_LOG2) - 1);	/* VPN bits from the PTEC index */
	vpn_tag_bits    = (tag >> 10) & ((1 << 6) - 1);			/* VPN bits from the PTEC tag */
	vpn_entry_bits  = (entry >> 5) & ((1 << 7) - 1);		/* VPN bits from the PTEC entry */

	vpn = (((vpn_entry_bits << 6) | vpn_tag_bits) << PTEC_ENTRIES_LOG2) | vpn_index_bits;

	tlb = (vpn << 34) | (asid << 24) | (ppn << 5) | perms;

	return tlb;
}

void jupiterMMU::check_PTEC(TLB_ENTRY *tlb, host_int_4 address, long long int data)

{
	int vpn, vaddr, asid, matches, tag;
	int ptec_index, ptec_tag, ptec_atag, ptec_value, ptec_tag0, ptec_asid0, ptec_tag1, ptec_asid1;
	int ptec_way0_tag, ptec_way1_tag, ptec_way0_entry, ptec_way1_entry;
	long long int ptec_way0, ptec_way1;

	if (debug_mmu_flag)
		printf("jupiterMMU: check_PTEC called\n");

	/* Determine the ASID of the TLB entry */

	vpn = TLB_ENTRY_VPN(tlb, address);
	vaddr = vpn << 13;

	matches = select_ASID(vaddr, asid);

	if (!matches) {
		printf("No matching PTEC entry found for TLB value: %llx\n", data);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	} else if (matches > 1) {
		printf("%d matching PTEC entries found for TLB value: %llx\n", matches, data);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	/* Load the PTEC entry which matches the TLB entry */

	ptec_index = (asid ^ vpn) & ((1 << PTEC_ENTRIES_LOG2) - 1);

	ptec_tag = ((int *)ATAG_BASE)[ptec_index];

	ptec_way0_tag = (ptec_tag >> 16) & ((1 << 16) - 1);
	ptec_way1_tag = ptec_tag & ((1 << 16) - 1);

	ptec_way0_entry = ((int *)ENTRY_BASE)[ptec_index];
	ptec_way1_entry = ((int *)ENTRY_BASE)[ptec_index + (1 << PTEC_ENTRIES_LOG2)];

	ptec_way0 = reformat_PTEC_to_TLB(ptec_way0_tag, ptec_way0_entry, ptec_index);
	ptec_way1 = reformat_PTEC_to_TLB(ptec_way0_tag, ptec_way0_entry, ptec_index);

	matches = 0;

	if (ptec_way0 == data)
		matches++;

	if (ptec_way1 == data)
		matches++;

	if (!matches) {
		printf("TLB load does not match PTEC entry\n");
		printf("TLB value: %llx\n", data);
		printf("    ASID: %x, VPN: %x, PPN: %x, R: %d, W: %d, X: %d, S: %d, V: %d\n",
			TLB_ENTRY_ASID(tlb, address), TLB_ENTRY_VPN(tlb, address), TLB_ENTRY_PPN(tlb, address),
			TLB_ENTRY_READ_BIT(tlb, address), TLB_ENTRY_WRITE_BIT(tlb, address), TLB_ENTRY_EXECUTE_BIT(tlb, address), TLB_ENTRY_VALID_BIT(tlb, address));
		printf("PTEC way0 value (in TLB format): %llx\n", ptec_way0);
		printf("PTEC way1 value (in TLB format): %llx\n", ptec_way1);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	} else {
		printf("Both PTEC tags matched TLB entry - this is illegal\n");
		printf("    ASID: %x, VPN: %x, PPN: %x, R: %d, W: %d, X: %d, S: %d, V: %d\n",
			TLB_ENTRY_ASID(tlb, address), TLB_ENTRY_VPN(tlb, address), TLB_ENTRY_PPN(tlb, address),
			TLB_ENTRY_READ_BIT(tlb, address), TLB_ENTRY_WRITE_BIT(tlb, address), TLB_ENTRY_EXECUTE_BIT(tlb, address), TLB_ENTRY_VALID_BIT(tlb, address));
		printf("PTEC way0 value (in TLB format): %llx\n", ptec_way0);
		printf("PTEC way1 value (in TLB format): %llx\n", ptec_way1);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}
}

bus::status jupiterMMU::TLB_write(host_int_4 address, little_int_8 data, int insn_flag) throw ()
{
	int i, index, ptec_entries_num, asid;
	TLB_ENTRY *tlb;

	if (address >= TLB_ENTRIES_NUM) {
		printf(insn_flag ? "Tried to write to invalid insn TLB entry %d" : "Tried to write to invalid data TLB entry %d", address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	/* If the page size is 16k, then we clear the LSB of the VPN (bit 34).
	   The hardware implementation does this for speed to avoid an extra gate when comparing VPNs. */

	if (PAGE_MASK == 3)
		data = data & ~(1LL << 34);		// Stupid host_int_64 does not support &=

	tlb = insn_flag ? insn_TLB : data_TLB;

	tlb[address] = data;

#ifdef CHECK_PTEC
	if (PTEC_ENABLED)
		check_PTEC(tlb, address, (long long int)data);
#endif

	debug_TLB_entry(tlb, insn_flag, address);

	return bus::ok;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, big_int_1 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, big_int_2 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, big_int_4 data, int insn_flag) throw ()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_write(host_int_4 address, big_int_8 data, int insn_flag) throw ()
{
	int tree_index, tlb_index;
	long long int temp;
	TLB_ENTRY *tlb;

	if (address >= TLB_ENTRIES_NUM) {
		printf(insn_flag ? "Tried to write to invalid insn TLB entry %d" : "Tried to write to invalid data TLB entry %d", address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

#ifdef CHECK_TLB_INDEX
	if (!insn_flag) {

		tree_index = Get_PLRU_Entry();
		tlb_index  = remap_tree_index_to_tlb_index[tree_index];

		printf("Get_PLRU_Entry() SID loaded tlb_index %d (tree_index %d), RTL loaded tlb_index: %d (tree_index %d)\n",
			tlb_index, tree_index, (int)address, remap_tlb_index_to_tree_index[(int)address]);

		if (tlb_index != (int)address)
			printf("**** TLB reload index mispredict\n");

	}
#endif

	/* If the page size is 16k, then we clear the LSB of the VPN (bit 34).
	   The hardware implementation does this for speed to avoid an extra gate when comparing VPNs. */

	if (PAGE_MASK == 3)
		data = data & ~(1LL << 34);		// Stupid host_int_64 does not support &=

	tlb = insn_flag ? insn_TLB : data_TLB;

	tlb[address] = data;

#ifdef CHECK_PTEC
	if (PTEC_ENABLED)
		check_PTEC(tlb, address, (long long int)data);
#endif

	debug_TLB_entry(tlb, insn_flag, address);

	return bus::ok;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, little_int_1 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, little_int_2 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, little_int_4 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, little_int_8 &data, int insn_flag) throw()
{
	TLB_ENTRY *tlb;

	if (address >= TLB_ENTRIES_NUM) {
		printf(insn_flag ? "Tried to read from invalid insn TLB entry %d" : "Tried to read from invalid data TLB entry %d", address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	tlb = insn_flag ? insn_TLB : data_TLB;

	data = tlb[address];

	debug_TLB_entry(tlb, insn_flag, address);

	return bus::ok;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, big_int_1 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, big_int_2 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, big_int_4 &data, int insn_flag) throw()
{
	return bus::unmapped;
}

bus::status jupiterMMU::TLB_read(host_int_4 address, big_int_8 &data, int insn_flag) throw()
{
	TLB_ENTRY *tlb;

	if (address >= TLB_ENTRIES_NUM) {
		printf(insn_flag ? "Tried to read from invalid insn TLB entry %d" : "Tried to read from invalid data TLB entry %d", address);
		printf("Rerun sidrefcompare with -d flag to enable debug output\n");
		printf("** FAIL **\n");
		abort();
	}

	tlb = insn_flag ? insn_TLB : data_TLB;

	data = tlb[address];

	debug_TLB_entry(tlb, insn_flag, address);

	return bus::ok;
}

/*************************************
* End read/write TLB methods
*************************************/

string jupiterMMU::save_state()
{
	return make_attribute(*this);
}

sid::component::status jupiterMMU::restore_state(const string& state)
{
	return parse_attribute(state, *this);
}

ostream& operator<< (ostream& op, const jupiterMMU& obj)
{
	return op;
}
istream& operator>> (istream& ip, jupiterMMU& obj)
{
	return ip;
}

void jupiterMMU::reset(host_int_4 value)
{
	if (value > 0)
		resetStatus |= 1;
}

void jupiterMMU::enable(host_int_4 value)
{
	printf("MMU enable flag set to %d\n", (int)value);

	enabled_flag = !!value;
}

static vector<string> compMmuListTypes()
{
	vector<string> types;

	types.push_back("hw-mmu-ubicom32/jupiterMMU");

	return types;
}

static component* compMmuCreate(const string& typeName)
{
	if (typeName == "hw-mmu-ubicom32/jupiterMMU")
		return new jupiterMMU();

	return 0;
}

static void compMmuDelete(component* c)
{
	delete dynamic_cast<jupiterMMU*>(c);
}

DLLEXPORT extern const component_library jupiterMMU_component_library;

const component_library jupiterMMU_component_library =
{
	COMPONENT_LIBRARY_MAGIC,
	&compMmuListTypes,
	&compMmuCreate,
	&compMmuDelete
};
