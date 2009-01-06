MACHINE=
SCRIPT_NAME=ubicom32
OUTPUT_FORMAT="elf32-ubicom32"
DATA_ADDR=0x100000
EXT_DATA_START_ADDR=0x100000
EXT_DATA_SIZE=0x10000
TEXT_START_ADDR=0x40000000
EXT_PROGRAM_START_ADDR=0x40000000
EXT_PROGRAM_SIZE=0x80000
FLASHRAM_START_ADDR=0x20000000
COPROCESSOR_MEMORY=0x400000
COPROCESSOR_MEM_SIZE=0x100000
ARCH=ubicom32
TEMPLATE_NAME=elf32
ENTRY=_start
EMBEDDED=yes
ELFSIZE=32
MAXPAGESIZE=256
DATA_START_SYMBOLS=
CTOR_START='___ctors = .;'
CTOR_END='___ctors_end = .;'
DTOR_START='___dtors = .;'
DTOR_END='___dtors_end = .;'
OTHER_BSS_END_SYMBOLS='__end = .;'
OTHER_SECTIONS='
  /* Define _heapsize on at the commandline using -Wl,--defsym,_heapsize=value   */
  /* if you want to make the heap smaller than the default, effectively limiting */
  /* how much memory can be allocated.                                           */
  . = (DEFINED(_heapsize) ? (. + _heapsize) : 0x10c000);
  __heaplimit = .;
  . = . + (DEFINED(_c0ss) ? _c0ss : 2044);
  .stack  :  { _stack = .; *(.stack) } 
  _end1 = .;
  . = . + (DEFINED(_c1ss) ? _c1ss : 2044);
  .stackc1 : { _stackc1 = .; *(.stackc1) } 
  _end2 = .;
  . = . + (DEFINED(_c2ss) ? _c2ss : 2044);
  .stackc2 : { _stackc2 = .; *(.stackc2) } 
  _end3 = .;
  . = . + (DEFINED(_c3ss) ? _c3ss : 2044);
  .stackc3 : { _stackc3 = .; *(.stackc3) } 
  _end4 = .;
  . = . + (DEFINED(_c4ss) ? _c4ss : 2044);
  .stackc4 : { _stackc4 = .; *(.stackc4) } 
  _end5 = .;
  . = . + (DEFINED(_c5ss) ? _c5ss : 2044);
  .stackc5 : { _stackc5 = .; *(.stackc5) } 
  _end6 = .;
  . = . + (DEFINED(_c6ss) ? _c6ss : 2044);
  .stackc6 : { _stackc6 = .; *(.stackc6) } 
  _end7 = .;
  . = . + (DEFINED(_c7ss) ? _c7ss : 2044);
  .stackc7 : { _stackc7 = .; *(.stackc7) } 
'
