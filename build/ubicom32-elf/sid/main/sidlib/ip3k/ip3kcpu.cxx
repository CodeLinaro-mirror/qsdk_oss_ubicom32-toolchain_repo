// ip3kcpu.cxx - ip3k main processor sid encapsulation.  -*- C++ -*-

// Copyright (C) 2001, 2002 Red Hat.
// This file is part of SID and is licensed under the GPL.
// See the file COPYING.SID for conditions for redistribution.

#include "config.h"

#include <ip3ksid.h>
#include <sidcpuutil.h>
#include <stdlib.h>

using namespace std;
using namespace sid;
using namespace sidlib;
using namespace sidutil;


// ----------------------------------------------------------------------------

ip3kcpu::ip3kcpu (const string& conf_file_name) :
  simwcpu (conf_file_name)
{
  // set the insn step count for the cpu to be 1
  this->cpu = lookup_component ("cpu");
  assert (cpu != 0);
  this->cpu_data_bus = cpu->find_bus ("data-bus");
  assert (cpu_data_bus != 0);
  this->cpu_insn_bus = cpu->find_bus ("debugger-bus");
  assert (cpu_insn_bus != 0);

  cpu->set_attribute_value ("step-insn-count", "1");
}

sid::bus::status 
ip3kcpu::read_data_memory (sid::host_int_4 addr,
			   unsigned int length,
			   sid::host_int_1 *buf)
{
  for (unsigned int i = 0; i < length; ++i)
    {
      big_int_1 k;
      sid::bus::status s = this->read_data_memory (addr, k);
      if (s != sid::bus::ok)
	return s;
      buf[i] = k;
      ++addr;
    }

  return sid::bus::ok;
}

sid::bus::status 
ip3kcpu::write_data_memory (sid::host_int_4 addr,
		  	    unsigned int length,
			    sid::host_int_1 *buf)
{
  for (unsigned int i = 0; i < length; ++i)
    {
      big_int_1 k = buf[i];
      sid::bus::status s = this->write_data_memory (addr, k);
      if (s != sid::bus::ok)
	return s;
      ++addr;
    }

  return sid::bus::ok;
}

sid::bus::status 
ip3kcpu::read_insn_memory (sid::host_int_4 addr,
			   unsigned int length,
			   sid::host_int_1 *buf)
{
  for (unsigned int i = 0; i < length; ++i)
    {
      big_int_1 k;
      sid::bus::status s = this->read_insn_memory (addr, k);
      if (s != sid::bus::ok)
	return s;
      buf[i] = k;
      ++addr;
    }

  return sid::bus::ok;
}

sid::bus::status 
ip3kcpu::write_insn_memory (sid::host_int_4 addr,
		  	    unsigned int length,
			    sid::host_int_1 *buf)
{
  for (unsigned int i = 0; i < length; ++i)
    {
      big_int_1 k = buf[i];
      sid::bus::status s = this->write_insn_memory (addr, k);
      if (s != sid::bus::ok)
	return s;
      ++addr;
    }

  return sid::bus::ok;
}

sid::component::status 
ip3kcpu::read_register (ip3kcpu::regno_t regno,
			sid::host_int_4& value)
{
  check_load ();
  string regname = string("gdb-register-") + sidutil::make_numeric_attribute (regno);
  string reg_value = cpu->attribute_value (regname);
  big_int_4 target_value = 0;
  if (reg_value.size() > 0)
    {
      for (unsigned int i = 0; i < reg_value.size(); ++i)
	target_value.write_byte (i, reg_value[i]);
      value = target_value;
      return sid::component::ok;
    }
  return sid::component::not_found;
}

sid::component::status 
ip3kcpu::read_register (int context,
			ip3kcpu::regno_t regno,
			sid::host_int_4& value)
{
  check_load ();
  string regname = string("c") + sidutil::make_numeric_attribute (context) + 
    string(":") + ip3kcpu::get_regname (regno);
  string reg_value = cpu->attribute_value (regname);
  if (reg_value.size() > 0)
    {
      value = atol (reg_value.c_str());
      return sid::component::ok;
    }

  /* otherwise assume it is global register and try again */
  return this->read_register (regno, value);
}

sid::component::status 
ip3kcpu::write_register (ip3kcpu::regno_t regno,
			 sid::host_int_4 value)
{
  check_load ();
  string regname = string("gdb-register-") + sidutil::make_numeric_attribute (regno);
  big_int_4 target_value = value;
  string attr;
  for (unsigned int i = 0; i < 4; ++i)
    attr += target_value.read_byte (i);
  return cpu->set_attribute_value (regname, attr);
}

sid::component::status 
ip3kcpu::write_register (int context,
			 ip3kcpu::regno_t regno,
			 sid::host_int_4 value)
{
  check_load ();
  string regname = string("c") + sidutil::make_numeric_attribute (context) + 
    string(":") + ip3kcpu::get_regname (regno);
  if (cpu->set_attribute_value (regname, sidutil::make_numeric_attribute (value)) 
                                == sid::component::not_found)
    return this->write_register (regno, value);
}

sid::component::status
ip3kcpu::interrupt (unsigned irq_num)
{
  if (irq_num < 0 || irq_num > 31)
    return component::not_found;

  check_load ();
  string pin_name = string("irq_") + sidutil::make_numeric_attribute (irq_num);
  sid::pin *irq_pin = cpu->find_pin (pin_name);

  if (!irq_pin)
    return component::not_found;

  irq_pin->driven (1);
  return component::ok;
}

void
ip3kcpu::checkpoint_all_state (std::ostream& file)
{
  map<string,string> snapshot = simwcpu::save_state_map ();

  typedef map<string,string>::const_iterator CI;
  for (CI i = snapshot.begin(); i != snapshot.end(); ++i)
    file << " " << i->first
         << " " << string2stream(i->second);
}


sid::component::status
ip3kcpu::restore_all_state (std::istream& file)
{
  map<string,string> snapshot;

  typedef map<string,string>::iterator It;
  while (!file.eof())
    {
      string x, y;
      file >> x;
      file >> stream2string(y);
      snapshot[x] = y;
    }

  return simwcpu::restore_state_map (snapshot);
}

string
ip3kcpu::get_regname (ip3kcpu::regno_t regno)
{
  switch (regno)
    {
    case ip3kcpu::d0:
      return "d0";
    case ip3kcpu::d1:
      return "d1";
    case ip3kcpu::d2:
      return "d2";
    case ip3kcpu::d3:
      return "d3";
    case ip3kcpu::d4:
      return "d4";
    case ip3kcpu::d5:
      return "d5";
    case ip3kcpu::d6:
      return "d6";
    case ip3kcpu::d7:
      return "d7";
    case ip3kcpu::d8:
      return "d8";
    case ip3kcpu::d9:
      return "d9";
    case ip3kcpu::d10:
      return "d10";
    case ip3kcpu::d11:
      return "d11";
    case ip3kcpu::d12:
      return "d12";
    case ip3kcpu::d13:
      return "d13";
    case ip3kcpu::d14:
      return "d14";
    case ip3kcpu::d15:
      return "d15";

#if 0
    case ip3kcpu::d16:
      return "d16";
    case ip3kcpu::d17:
      return "d17";
    case ip3kcpu::d18:
      return "d18";
    case ip3kcpu::d19:
      return "d19";
    case ip3kcpu::d20:
      return "d20";
    case ip3kcpu::d21:
      return "d21";
    case ip3kcpu::d22:
      return "d22";
    case ip3kcpu::d23:
      return "d23";
    case ip3kcpu::d24:
      return "d24";
    case ip3kcpu::d25:
      return "d25";
    case ip3kcpu::d26:
      return "d26";
    case ip3kcpu::d27:
      return "d27";
    case ip3kcpu::d28:
      return "d28";
    case ip3kcpu::d29:
      return "d29";
    case ip3kcpu::d30:
      return "d30";
    case ip3kcpu::d31:
      return "d31";
#endif
    case ip3kcpu::a0:
      return "a0";
    case ip3kcpu::a1:
      return "a1";
    case ip3kcpu::a2:
      return "a2";
    case ip3kcpu::a3:
      return "a3";
    case ip3kcpu::a4:
      return "a4";
    case ip3kcpu::a5:
      return "a5";
    case ip3kcpu::a6:
      return "a6";
    case ip3kcpu::sp:
      return "a7";
    case ip3kcpu::mac_hi:
      return "mac_hi";
    case ip3kcpu::mac_lo:
      return "mac_lo";
    case ip3kcpu::mac_rc16:
      return "mac_rc16";
    case ip3kcpu::source3:
      return "source3";
    case ip3kcpu::inst_cnt:
      return "inst_cnt";
    case ip3kcpu::csr:
      return "csr";
    case ip3kcpu::rosr:
      return "rosr";
    case ip3kcpu::iread_data:
      return "iread_data";
    case ip3kcpu::int_mask0:
      return "int_mask0";
    case ip3kcpu::int_mask1:
      return "int_mask1";
    case ip3kcpu::pc:
      return "pc";
    case ip3kcpu::scratchpad0:
      return "scratchpad0";
    case ip3kcpu::scratchpad1:
      return "scratchpad1";
    case ip3kcpu::scratchpad2:
      return "scratchpad2";
    case ip3kcpu::scratchpad3:
      return "scratchpad3";
    case ip3kcpu::acc1_hi:
      return "acc1_hi";
    case ip3kcpu::acc1_lo:
      return "acc1_lo";
    default:
      break;
    }

  return "";
}
