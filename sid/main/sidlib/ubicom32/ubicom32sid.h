// ubicom32sid.h - Define the external interface of the ubicom32 SID encapsulation
// classes.

// Copyright (C) 2001, 2002 Red Hat.
// This file is part of SID and is licensed under the GPL.
// See the file COPYING.SID for conditions for redistribution.
  
#ifndef IP3KSID_H
#define IP3KSID_H 
  
#include <sidlib.h>
namespace sidlib
{
  class ubicom32cpu: public simwcpu
  {
  public:
    
    // gdb register numbers for ubicom32 main 
    enum regno_t
    {
      d0                  = 0,
      d1                  = 1,
      d2                  = 2,
      d3                  = 3,
      d4                  = 4,
      d5                  = 5,
      d6                  = 6,
      d7                  = 7,
      d8                  = 8,
      d9                  = 9,
      d10                 = 10,
      d11                 = 11,
      d12                 = 12,
      d13                 = 13,
      d14                 = 14,
      d15                 = 15,

#if 0
      d16                 = 16,
      d17                 = 17,
      d18                 = 18,
      d19                 = 19,
      d20                 = 20,
      d21                 = 21,
      d22                 = 22,
      d23                 = 23,
      d24                 = 24,
      d25                 = 25,
      d26                 = 26,
      d27                 = 27,
      d28                 = 28,
      d29                 = 29,
      d30                 = 30,
      d31                 = 31,
#endif

      a0                  = 16,
      a1                  = 17,
      a2                  = 18,
      a3                  = 19,
      a4                  = 20,
      a5                  = 21,
      a6                  = 22,
      sp                  = 23,
      mac_hi              = 24,
      mac_lo              = 25,
      mac_rc16            = 26,
      source3             = 27,
      inst_cnt            = 28,
      csr                 = 29,
      rosr                = 30,
      iread_data          = 31,
      int_mask0           = 32,
      int_mask1           = 33,
      pc                  = 34,
      chip_id             = 35,
      int_stat0           = 36,
      int_stat1           = 37,
      int_set0            = 38,
      int_set1            = 39,
      int_clr0            = 40,
      int_clr1            = 41,
      global_ctrl         = 42,
      mt_active_set       = 43,
      mt_active_clr       = 44,
      mt_active           = 45,
      mt_dbg_active_set   = 46,
      mt_dbg_active       = 47,
      mt_en               = 48,
      mt_hpri             = 49,
      mt_hrt              = 50,
      mt_break_clr        = 51,
      mt_break            = 52,
      mt_single_step      = 53,
      mt_min_delay_en     = 54,
      mt_dbg_active_clr   = 55,
      perr_addr           = 56,
      dcapt_tnum          = 57,
      dcapt_pc            = 58,
      dcapt               = 59,
      scratchpad0	  = 60,
      scratchpad1	  = 61,
      scratchpad2	  = 62,
      scratchpad3	  = 63,
      acc1_hi		  = 64,
      acc1_lo		  = 65,
    };
    
    // constructor
    ubicom32cpu (const string& conf_file = "ubicom32-chiphw-gloss.conf");
    
    // load executable
    bool load (const string& object_file_name) 
     { return simwcpu::load ("cpu-loader", object_file_name); }

    // Some macros to make manufacturing of the cartesian-product
    // calls simpler.
#define DATA_READ(dtype) \
      sid::bus::status read_data_memory (sid::host_int_4 addr,    \
                                         dtype& data) \
        { return simwcpu::read_memory_bus (cpu_data_bus, addr, data); }
    
#define INSN_READ(dtype) \
      sid::bus::status read_insn_memory (sid::host_int_4 addr,    \
                                         dtype& data) \
        { return simwcpu::read_memory_bus (cpu_insn_bus, addr, data); }
    
#define DATA_WRITE(dtype) \
      sid::bus::status write_data_memory (sid::host_int_4 addr,    \
                                          const dtype& data) \
        { return simwcpu::write_memory_bus (cpu_data_bus, addr, data); }
    
#define INSN_WRITE(dtype) \
      sid::bus::status write_insn_memory (sid::host_int_4 addr,    \
                                          const dtype& data) \
        { return simwcpu::write_memory_bus (cpu_insn_bus, addr + 0x2000000, data); }
    
    // read/write memory calls for data and insn memory
    DATA_READ(sid::big_int_1);
    DATA_READ(sid::big_int_2);
    DATA_READ(sid::big_int_4);
    DATA_READ(sid::big_int_8);
    DATA_WRITE(sid::big_int_1);
    DATA_WRITE(sid::big_int_2);
    DATA_WRITE(sid::big_int_4);
    DATA_WRITE(sid::big_int_8);
    
    INSN_READ(sid::big_int_1);
    INSN_READ(sid::big_int_2);
    INSN_READ(sid::big_int_4);
    INSN_READ(sid::big_int_8);
    INSN_WRITE(sid::big_int_1);
    INSN_WRITE(sid::big_int_2);
    INSN_WRITE(sid::big_int_4);
    INSN_WRITE(sid::big_int_8);

#undef DATA_READ
#undef DATA_WRITE
#undef INSN_READ
#undef INSN_WRITE
    
    // block memory read/write
    sid::bus::status read_data_memory (sid::host_int_4 addr,
                                       unsigned int length,
				       sid::host_int_1 *buf);
    sid::bus::status write_data_memory (sid::host_int_4 addr,
                                        unsigned int length,
					sid::host_int_1 *buf);
    sid::bus::status read_insn_memory (sid::host_int_4 addr,
                                       unsigned int length,
				       sid::host_int_1 *buf);
    sid::bus::status write_insn_memory (sid::host_int_4 addr,
                                        unsigned int length,
					sid::host_int_1 *buf);

    // register access routines
    sid::component::status read_register (regno_t regno,
					  sid::host_int_4& value);
    sid::component::status read_register (int context,
					  regno_t regno,
					  sid::host_int_4& value);
    sid::component::status write_register (regno_t regno,
					   sid::host_int_4 value);
    sid::component::status write_register (int context,
					   regno_t regno,
					   sid::host_int_4 value);
    
    // translate interrupt number into appropriate interrupt pin
    sid::component::status interrupt (unsigned interrupt_number);
    
    // save/restore state of simulator
    void checkpoint_all_state (std::ostream& file);
    sid::component::status restore_all_state (std::istream& file);

    // get register attribute name from regno enum value
    static string get_regname (regno_t regno);

  private:

    sid::component *cpu;
    sid::bus *cpu_data_bus;
    sid::bus *cpu_insn_bus;

  };

  class ubicom32_main_plus_timer: public simwcpu
  {
    public:
    
    // default constructor
    ubicom32_main_plus_timer (const string& conf_file = "ubicom32-chiphw-gloss-loadf.conf");
    
    bool force_the_load (const string& loader_name)
      {
	sid::component *loader = this->lookup_component (loader_name);
	if (!loader)
	  return false;
       
	sid::pin *load_pin = loader->find_pin("load!");
	if(!load_pin)
	  return false;

	// Kick the pin to force the load
	load_pin->driven(1);

	return true;
      }

    // load core executable
    bool load_main (const string& object_file_name)
     { 
       bool ret= simwcpu::load ("cpu-loader", object_file_name); 
       if(ret == false)
	 return ret;

       return (force_the_load("cpu-loader"));
     }

    // Some macros to make manufacturing of the cartesian-product
    // calls simpler.
#define DATA_READ_MAIN(dtype) \
      sid::bus::status read_data_memory_main (sid::host_int_4 addr,    \
                                         dtype& data) \
        { return simwcpu::read_memory_bus (cpu_data_bus, addr, data); }

#define DATA_WRITE_MAIN(dtype) \
      sid::bus::status write_data_memory_main (sid::host_int_4 addr,    \
                                          const dtype& data) \
        { return simwcpu::write_memory_bus (cpu_data_bus, addr, data); }
    
#define INSN_READ_MAIN(dtype) \
      sid::bus::status read_insn_memory_main (sid::host_int_4 addr,    \
                                         dtype& data) \
        { return simwcpu::read_memory_bus (cpu_insn_bus, addr, data); }
    
#define INSN_WRITE_MAIN(dtype) \
      sid::bus::status write_insn_memory_main (sid::host_int_4 addr,    \
                                          const dtype& data) \
        { return simwcpu::write_memory_bus (cpu_insn_bus, addr, data); }


    // read/write memory calls for core data and insn memory
    DATA_READ_MAIN(sid::big_int_1);
    DATA_READ_MAIN(sid::big_int_2);
    DATA_READ_MAIN(sid::big_int_4);
    DATA_READ_MAIN(sid::big_int_8);
    DATA_WRITE_MAIN(sid::big_int_1);
    DATA_WRITE_MAIN(sid::big_int_2);
    DATA_WRITE_MAIN(sid::big_int_4);
    DATA_WRITE_MAIN(sid::big_int_8);
    
    INSN_READ_MAIN(sid::big_int_1);
    INSN_READ_MAIN(sid::big_int_2);
    INSN_READ_MAIN(sid::big_int_4);
    INSN_READ_MAIN(sid::big_int_8);
    INSN_WRITE_MAIN(sid::big_int_1);
    INSN_WRITE_MAIN(sid::big_int_2);
    INSN_WRITE_MAIN(sid::big_int_4);
    INSN_WRITE_MAIN(sid::big_int_8);

#undef DATA_READ_MAIN
#undef DATA_WRITE_MAIN
#undef INSN_READ_MAIN
#undef INSN_WRITE_MAIN

    // block memory read/write 
    sid::bus::status read_data_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_1 *buf);
    sid::bus::status write_data_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_1 *buf);

    sid::bus::status read_insn_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_1 *buf);
    sid::bus::status write_insn_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_1 *buf);
    sid::bus::status read_data_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_4 *buf);
    sid::bus::status write_data_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_4 *buf);
    sid::bus::status read_insn_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_4 *buf);
    sid::bus::status write_insn_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_4 *buf);

    sid::bus::status read_data_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_8 *buf);
    sid::bus::status write_data_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_8 *buf);
    sid::bus::status read_insn_memory_main (sid::host_int_4 addr,    \
                                            unsigned int length,     \
					    sid::host_int_8 *buf);
    sid::bus::status write_insn_memory_main (sid::host_int_4 addr,    \
                                             unsigned int length,     \
					     sid::host_int_8 *buf);

    // register access routines for core
    sid::component::status read_register_main (ubicom32cpu::regno_t regno,
					       sid::host_int_4& value);
    sid::component::status read_register_main (int context,
					       ubicom32cpu::regno_t regno,
					       sid::host_int_4& value);
    sid::component::status write_register_main (ubicom32cpu::regno_t regno,
					        sid::host_int_4 value);
    sid::component::status write_register_main (int context,
						ubicom32cpu::regno_t regno,
					        sid::host_int_4 value);
    
    // translate interrupt number into appropriate interrupt pin
    sid::component::status interrupt_main (unsigned interrupt_number);
    
    // save/restore state of simulator
    void checkpoint_all_state (std::ostream& file);
    sid::component::status restore_all_state (std::istream& file);

    //Timer block functions
    sid::component::status read_all_timer_registers(sid::host_int_4 *buf);
    sid::component::status write_all_timer_registers(sid::host_int_4 *buf);
    sid::component::status tick_mpt_clock(void);
    sid::component::status tick_sys_clock(void);

    // Scheduler, Execute, Retrieve Context functions
    int schedule();
    void execute_main();
    void execute_copro();
    
  private:

    sid::component *cpu;
    sid::component *timer;	/* Timer block */
    sid::pin *mpt_pin;		/* Timer block mpt clock */
    sid::pin *sys_pin;		/* Timer block sys clock */
    sid::pin *scheduler_pin;	/* Scheduler driver pin */
    sid::pin *execute_pin_main;	/* execute driver pin for main */
    sid::bus *cpu_data_bus;
    sid::bus *cpu_insn_bus;

  };
}

#endif // IP3KSID_H
