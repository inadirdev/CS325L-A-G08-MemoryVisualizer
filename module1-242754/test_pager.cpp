#include "pager.h"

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
  checkFrameLimits();
  std::cout << "Pager checks passed\n";
}
