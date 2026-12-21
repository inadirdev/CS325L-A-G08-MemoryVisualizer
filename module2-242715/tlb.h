#pragma once
#include "../app/model.h"
struct Cache {
  int n;
  bool associative;
  Snapshot state{};
  void flush() {
    for (auto &e : state.entries)
      e = Entry{};
  }
  Cost run(Map m) {
    auto a = state.entries;
    int page = m.r.value / 4096;
    int pid = m.r.pid;
    // A frame can no longer back its previous translation after eviction.
    if (m.fault)
      for (auto &e : a)
        if (e.frame == m.frame)
          e = Entry{};
    int start = associative ? 0 : page % n, end = associative ? n : start + 1,
        slot = start;
    bool hit = false;
    for (int i = start; i < end; i++) {
      if (a[i].pid == pid && a[i].page == page && a[i].frame == m.frame) {
        slot = i;
        hit = true;
        break;
      }
      // Find the least recently used entry.
      if (a[i].age < a[slot].age)
        slot = i;
    }
    ++state.total;
    state.hits += hit;
    a[slot] = {pid, page, m.frame, state.total};
    for (int i = 0; i < n; i++)
      state.entries[i] = a[i];
    state.count = n;
    state.frame = slot;
    state.addr = m.frame * 4096 + m.r.value % 4096;
    state.cycles = (hit ? 11 : 21) + (m.fault ? 100 : 0);
    state.elapsed += state.cycles;
    snprintf(state.message, 100, "%s   VA %d → PA %d    %d cycles",
             hit ? "HIT" : "MISS", m.r.value, state.addr, state.cycles);
    return {hit, state.cycles};
  }
};
