#pragma once
#include "../app/model.h"
struct Pager {
  int n;
  bool lru;
  Snapshot state{};
  Map run(Request r) {
    if (n < 1 || n > 8)
      throw std::invalid_argument("Pager requires 1 to 8 frames");
    int page = r.value / 4096, slot = 0;
    auto a = state.entries;
    bool miss = true;
    for (int i = 0; i < n; i++) {
      if (a[i].pid == r.pid && a[i].page == page) {
        slot = i;
        miss = false;
        break;
      }
      if (a[i].age < a[slot].age)
        slot = i;
    }
    ++state.total;
    if (miss)
      ++state.faults;
    else
      ++state.hits;
    if (miss || lru)
      a[slot] = {r.pid, page, slot, state.total};
    state.frame = slot;
    state.addr = r.value;
    state.count = n;
    snprintf(state.message, 100, "P%d   page %d   %s   frame %d", r.pid, page,
             miss ? "FAULT" : "HIT", slot);
    return {r, slot, miss};
  }
};
