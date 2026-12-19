#include "../app/model.h"
#include <signal.h>
#include <unistd.h>
static volatile sig_atomic_t run = 0;
void wake(int) { run = 1; }
int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  sigset_t mask, old;
  sigemptyset(&mask);
  sigaddset(&mask, SIGUSR1);
  sigprocmask(SIG_BLOCK, &mask, &old);
  signal(SIGUSR1, wake);
  sigdelset(&old, SIGUSR1);
  char c = 'R';
  if (write(1, &c, 1) != 1)
    return 1;
  unsigned seed = 17 + atoi(argv[1]);
  while (true) {
    while (!run)
      sigsuspend(&old);
    run = 0;
    seed = 1664525u * seed + 1013904223u;
    Request r{Stress, int(getpid()), int((seed >> 8) % 997)};
    if (write(1, &r, sizeof r) != sizeof r)
      break;
  }
}
