
#include "kernel/types.h"
#include "user/user.h"

int main(void)
{
  volatile char *buf = sbrklazy(3*4096);
  if (buf == SBRK_ERROR) exit(1);
  int before = pgfaults();
  for(int i=0;i<3;i++) buf[i*4096] = 1;
  buf[0] = 2;
  int diff = pgfaults()-before;
  printf("pftest: %d lazy faults (expected 3)\n", diff);
  exit(diff != 3);
}
