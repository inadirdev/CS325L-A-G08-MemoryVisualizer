#include "pager.h"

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
  checkCounters();
  checkFrameLimits();
  std::cout << "Pager checks passed\n";
}
