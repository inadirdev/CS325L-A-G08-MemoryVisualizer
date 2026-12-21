#include "../app/session.h"
#include "../module3-242772/heap.h"
int main() {
  Session s("build");
  for (int lru : {0, 1}) {
    assert(s.start({3, 4, lru}));
    for (int v : {7, 0, 1, 2, 0, 3, 0, 4,
                  2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1})
      assert(s.execute({Access, 1, v * 4096}));
    assert(s.state[0].faults == (lru ? 12 : 15));
    cout << "Paging: " << s.state[0].faults << endl;
  }
  for (int a : {0, 1}) {
    assert(s.start({4, 4, 0, a}));
    for (int j = 0; j < 40; j++)
      assert(s.execute({Access, 1, j % 4 * 4096 + 3}));
    assert(s.state[1].hits == 36 &&
           s.state[1].addr == 12291);
    assert(s.execute({Flush}));
    assert(s.state[1].entries[0].pid == -1);
    assert(s.start({4, 4, 0, a}));
    for (int v : {0, 4, 0, 4})
      assert(s.execute({Access, 1, v * 4096}));
    assert(s.state[1].hits == (a ? 2 : 0));
    assert(s.state[1].count == 4);
    assert(s.state[1].entries[0].pid == 1);
    assert(s.state[1].entries[0].page == 0);
  }
  cout << "TLB: 36/40, conflicts and flush passed" << endl;
  assert(s.start({2, 4, 0, 1}));
  for (int page : {0, 1, 0, 2, 0})
    assert(s.execute({Access, 1, page * 4096}));
  assert(s.state[1].hits == 1);
  for (int i = 0; i < s.state[1].count; i++)
    assert(s.state[1].entries[i].pid != 1 ||
           s.state[1].entries[i].page != 0 ||
           s.state[1].entries[i].frame != 0);
  cout << "TLB: frame eviction invalidation passed" << endl;
  Heap h{false};
  h.list = {{0, 100, 0, 0},
            {101, 500, 0, 0},
            {602, 200, 0, 0},
            {803, 300, 0, 0},
            {1104, 600, 0, 0}};
  assert(h.choose(212) == 1);
  h.best = true;
  assert(h.choose(212) == 3);
  for (int n : {100, 200, 100})
    assert(s.execute({Allocate, 1, n}));
  assert(s.execute({Release, 1, 2}));
  assert(s.state[2].frag > 0);
  assert(s.execute({Compact}));
  assert(s.state[2].frag == 0);
  assert(s.execute({Allocate, 1, 2048}));
  assert(s.state[2].used == 200 &&
         !s.state[2].cycles);
  for (int id : {1, 3})
    assert(s.execute({Release, 1, id}));
  assert(s.state[2].count == 1);
  cout << "Heap: selection, split, free, coalesce, compact, OOM passed" << endl;
  assert(s.stress(8));
  for (int i = 0; i < 48; i++) {
    Request r;
    assert(s.nextStress(r) && s.execute(r));
  }
  s.pause(true);
  s.endStress();
  kill(s.workers[0], SIGKILL);
  assert(s.ready(s.out[1]) && !s.take(1));
  s.stop();
  assert(waitpid(-1, nullptr, WNOHANG) < 0 &&
         errno == ECHILD);
  for (auto name : s.names)
    assert(access(name, F_OK) < 0);
  cout << "PASS: 8 stress processes, paused stop, pager death, EOF and cleanup"
       << endl;
}
