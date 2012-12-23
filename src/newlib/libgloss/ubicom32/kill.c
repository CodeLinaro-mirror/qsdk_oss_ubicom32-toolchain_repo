#include <_ansi.h>
#include <sys/types.h>
#include <sys/stat.h>
#include "intsys.h"


kill (n, m)
{
  return INT_SYS (SYS_exit, 0xdead, 0, 0);
}
