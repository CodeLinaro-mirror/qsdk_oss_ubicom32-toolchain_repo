MACHINE=
SCRIPT_NAME=elf
OUTPUT_FORMAT="elf32-ubicom32fdpic"
TEXT_START_ADDR=0x000000
MAXPAGESIZE=0x1000
TARGET_PAGE_SIZE=0x1000
NONPAGED_TEXT_START_ADDR=${TEXT_START_ADDR}
ARCH=ubicom32
TEMPLATE_NAME=elf32
ENTRY=_start
EMBEDDED=yes
GENERATE_SHLIB_SCRIPT=yes
EMBEDDED= # This gets us program headers mapped as part of the text segment.
OTHER_GOT_SYMBOLS=
OTHER_READONLY_SECTIONS="
  .rofixup        : {
    ${RELOCATING+__ROFIXUP_LIST__ = .;}
    *(.rofixup)
    ${RELOCATING+__ROFIXUP_END__ = .;}
  }
"
ELFSIZE=32
WRITABLE_RODATA=""
DATA_START_SYMBOLS=
CTOR_START='___ctors = .;'
CTOR_END='___ctors_end = .;'
DTOR_START='___dtors = .;'
DTOR_END='___dtors_end = .;'
