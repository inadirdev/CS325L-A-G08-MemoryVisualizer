
#include "kernel/types.h"
#include "user/user.h"

int main(void)
{
  int before = tlbflushes();
  for(int i=0; i<3; i++) pause(2);
  int diff = tlbflushes()-before;
  printf("tlbtest: %d more dispatches (flush proxy)\n",diff);
  exit(diff < 3);
}
