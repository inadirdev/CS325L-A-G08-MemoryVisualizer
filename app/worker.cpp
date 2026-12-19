#include "../module1-242754/pager.h"
#include "../module2-242715/tlb.h"
#include "../module3-242772/heap.h"
#include <atomic>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/time.h>
#include <unistd.h>
// exec switches in one role. fd 0 receives input, 1 reports snapshots,
// 3 sends to the next worker and 4 returns access costs to the heap.
static volatile sig_atomic_t tick = 0, special = 0, quitting = 0;
static atomic<bool> done = false;
static int role;
static void signalHandler(int sig) {
  if (sig == SIGALRM)
    tick = 1;
  else if (sig == SIGUSR1 || sig == SIGUSR2)
    special = sig;
  else
    quitting = 1;
}
static bool stop() { return quitting || done.load(); }
template <class T> bool sendTo(int fd, const T &value) {
  ssize_t n;
  do
    n = write(fd, &value, sizeof value);
  while (n < 0 && errno == EINTR && !stop());
  return n == sizeof value;
}
template <class T> int receive(int fd, T &v) {
  pollfd p{fd, POLLIN, 0};
  int k = poll(&p, 1, 20);
  if (!k || (k < 0 && errno == EINTR))
    return 0;
  ssize_t n = read(fd, &v, sizeof v);
  if (n < 0 && errno == EINTR)
    return 0;
  return n == sizeof v ? 1 : -1;
}
struct Mailbox {
  Map value;
  sem_t empty, full, finished;
  pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
} q;
static pthread_mutex_t stateGuard = PTHREAD_MUTEX_INITIALIZER;
static Pager pager{3, false};
static Cache cache{4, false};
static Heap heap{false};
static bool waitFor(sem_t *s) {
  while (!stop()) {
    if (!sem_trywait(s))
      return true;
    usleep(1000);
  }
  return false;
}
static void *reader(void *) {
  while (!stop()) {
    Map m{};
    if (special) {
      m.r.op = special == SIGUSR1 ? Flush : Compact;
      special = 0;
    } else {
      int k = role == 1 ? receive(0, m) : receive(0, m.r);
      if (k < 0) {
        done = true;
        break;
      }
      if (!k)
        continue;
    }
    if (!waitFor(&q.empty))
      break;
    pthread_mutex_lock(&stateGuard);
    bool valid = role == 0   ? pager.state.count <= 8
                 : role == 1 ? cache.state.count <= 32
                             : heap.list.size() <= 128;
    pthread_mutex_unlock(&stateGuard);
    if (!valid) {
      done = true;
      break;
    }
    pthread_mutex_lock(&q.guard);
    q.value = m;
    pthread_mutex_unlock(&q.guard);
    sem_post(&q.full);
  }
  sem_post(&q.finished);
  return nullptr;
}
static void *engine(void *) {
  Snapshot *s = role == 0   ? &pager.state
                : role == 1 ? &cache.state
                            : &heap.state;
  while (waitFor(&q.full)) {
    pthread_mutex_lock(&q.guard);
    Map m = q.value;
    pthread_mutex_unlock(&q.guard);
    sem_post(&q.empty);
    if (role == 0) {
      while (!tick && !stop())
        usleep(500);
      tick = 0;
      if (stop())
        break;
    }
    bool ok = true;
    pthread_mutex_lock(&stateGuard);
    if (role == 0)
      ok = sendTo(3, pager.run(m.r));
    if (role == 1) {
      if (m.r.op == Flush) {
        cache.flush();
        snprintf(s->message, 100, "TLB flushed • counters preserved");
      } else
        ok = sendTo(3, cache.run(m));
    }
    if (role == 2) {
      if (heap.run(m.r)) {
        ok = sendTo(3, m.r);
        Cost c{};
        int k = 0;
        while (ok && !stop() && !(k = receive(4, c))) {
        }
        ok = ok && k == 1;
        s->cycles = c.cycles;
      }
      heap.snapshot();
    }
    s->seq = m.r.seq;
    pthread_mutex_unlock(&stateGuard);
    if (!ok || !sendTo(1, *s))
      break;
  }
  done = true;
  return nullptr;
}
int main(int argc, char **argv) {
  if (argc != 4)
    return 2;
  role = atoi(argv[1]);
  int n = atoi(argv[2]);
  bool mode = atoi(argv[3]);
  if (role < 0 || role > 2 || n < 1 || n > (role == 0 ? 8 : 32))
    return 2;
  pager.n = n;
  pager.lru = mode;
  cache.n = n;
  cache.associative = mode;
  heap.best = mode;
  signal(SIGPIPE, SIG_IGN);
  signal(SIGINT, signalHandler);
  signal(SIGTERM, signalHandler);
  signal(SIGUSR1, signalHandler);
  signal(SIGUSR2, signalHandler);
  signal(SIGALRM, signalHandler);
  if (role == 0) {
    itimerval t{{0, 5000}, {0, 5000}};
    setitimer(ITIMER_REAL, &t, nullptr);
  }
  sem_init(&q.empty, 0, 1);
  sem_init(&q.full, 0, 0);
  sem_init(&q.finished, 0, 0);
  pthread_t a, b;
  pthread_attr_t attr;
  pthread_attr_init(&attr);
  if (role == 0)
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&a, &attr, reader, nullptr))
    return 3;
  pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
  if (role)
    pthread_attr_setstacksize(&attr, role == 1 ? 524288 : 262144);
  if (pthread_create(&b, &attr, engine, nullptr))
    return 3;
  pthread_attr_destroy(&attr);
  Snapshot ready;
  ready.seq = -1;
  sendTo(1, ready);
  pthread_join(b, nullptr);
  while (sem_wait(&q.finished) < 0 && errno == EINTR) {
  }
  if (role)
    pthread_join(a, nullptr);
  return 0;
}
