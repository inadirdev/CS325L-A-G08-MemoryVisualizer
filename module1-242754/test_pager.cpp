#include "pager.h"

static void checkProcessIsolation() {
  for (bool lru : {false, true}) {
    Pager p{2, lru};
    auto a = p.run({Access, 1, 8197});
    auto b = p.run({Access, 2, 8197});
    assert(a.fault && b.fault && a.frame != b.frame);
    auto again = p.run({Access, 1, 8197});
    assert(!again.fault && again.frame == a.frame);
    assert(p.state.entries[b.frame].pid == 2);
  }
}

static void checkReplacement() {
  for (bool lru : {false, true}) {
    Pager p{2, lru};
    for (int page : {0, 1, 0})
      p.run({Access, 1, page * 4096});
    // Page 0 arrived first, but page 1 was used least recently.
    auto result = p.run({Access, 1, 2 * 4096});
    assert(result.fault && result.frame == (lru ? 1 : 0));
    assert(p.state.entries[result.frame].page == 2);
    assert(p.state.hits == 1 && p.state.faults == 3);
  }
}

static void checkCounters() {
  Pager p{2, false};
  for (int address : {0, 4095, 4096, 4097}) {
    p.run({Access, 1, address});
    assert(p.state.total == p.state.hits + p.state.faults);
  }
  assert(p.state.total == 4 && p.state.hits == 2 && p.state.faults == 2);
}

static void checkFrameLimits() {
  for (int n : {-1, 0, 9, 33}) {
    Pager p{n, false};
    try {
      p.run({Access, 1, 0});
      assert(false && "Invalid frame count accepted");
    } catch (const std::invalid_argument &) {
      assert(p.state.total == 0);
    }
  }
  for (int n : {1, 8}) {
    Pager p{n, false};
    for (int i = 0; i < n; ++i) {
      auto result = p.run({Access, 1, i * 4096});
      assert(result.fault && result.frame == i);
    }
    assert(p.state.count == n);
  }
}

int main() {
  checkProcessIsolation();
  checkReplacement();
  checkCounters();
  checkFrameLimits();
  std::cout << "Pager checks passed\n";
}
