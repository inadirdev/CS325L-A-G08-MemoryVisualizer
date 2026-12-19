
#include "kernel/types.h"
#include "user/user.h"

int main(void)
{
  int pid = getpid();
  int before = memusage(pid);
  if(sbrk(4096)==SBRK_ERROR) exit(1);
  int diff = memusage(pid)-before;
  printf("memtest: address space grew by %d bytes\n",diff);
  exit(diff!=4096 || memusage(-1)!=-1);
}
