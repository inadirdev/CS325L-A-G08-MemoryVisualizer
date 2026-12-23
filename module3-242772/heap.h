#ifndef MEMORYVISUALIZER_MODULE3_HEAP_H
#define MEMORYVISUALIZER_MODULE3_HEAP_H

#include "../app/model.h"
struct Heap {
  bool best;
  vector<Block> list{{0, 1024, 0, 0}};
  int next = 1;
  Snapshot state{};
  int choose(int size) {
    if (size <= 0)
      return -1;
    int pos = -1;
    for (int i = 0; i < int(list.size()); i++) {
      auto b = list[i];
      if (!b.id && b.size >= size && (pos < 0 || b.size < list[pos].size)) {
        pos = i;
        if (!best)
          break;
      }
    }
    return pos;
  }
  void merge() {
    for (size_t i = 1; i < list.size();) {
      if (!list[i - 1].id && !list[i].id) {
        list[i - 1].size += list[i].size;
        list.erase(list.begin() + i);
      } else
        i++;
    }
  }
  void compact() {
    int offset = 0;
    vector<Block> packed;
    packed.reserve(list.size() + 1);
    for (auto b : list)
      if (b.id) {
        b.start = offset;
        packed.push_back(b);
        offset += b.size;
      }
    if (offset < 1024)
      packed.push_back({offset, 1024 - offset, 0, 0});
    list.swap(packed);
  }
  void snapshot() {
    int freeSpace = 0, big = 0;
    state.count = int(list.size());
    for (auto &b : state.blocks)
      b = Block{};
    for (int i = 0; i < state.count && i < 128; i++) {
      auto b = state.blocks[i] = list[i];
      if (!b.id) {
        freeSpace += b.size;
        big = max(big, b.size);
      }
    }
    state.used = 1024 - freeSpace;
    state.frag = freeSpace ? 100 * (freeSpace - big) / freeSpace : 0;
  }
  // Returns whether this operation produced an address for the pager.
  bool run(Request &r) {
    state.id = 0;
    state.cycles = 0;
    snapshot();
    if (r.op == Stress) {
      auto it = find_if(list.begin(), list.end(),
                        [&](Block b) { return b.id && b.pid == r.pid; });
      if (it != list.end() &&
          ((r.value % 3) == 0 || list.size() > 60 || state.used > 900)) {
        r.op = Release;
        r.value = it->id;
      } else {
        r.op = Allocate;
        r.value = 1 + r.value % 48;
      }
    }
    if (r.op == Allocate) {
      int i = r.value <= 0 ? -1 : choose(r.value);
      if (list.size() >= 128) {
        snprintf(state.message, 100, "Allocation failed: block limit");
        return false;
      }
      if (r.value <= 0 || i < 0) {
        snprintf(state.message, 100, "Allocation failed: out of memory");
        return false;
      }
      auto b = list[i];
      list[i] = {b.start, r.value, next++, r.pid};
      if (b.size > r.value)
        list.insert(list.begin() + i + 1,
                    {b.start + r.value, b.size - r.value, 0, 0});
      state.id = next - 1;
      snprintf(state.message, 100, "Allocated #%d   %d KiB at %d", state.id,
               r.value, b.start * 1024);
      r.value = b.start * 1024;
    } else if (r.op == Release) {
      auto it = find_if(list.begin(), list.end(),
                        [&](Block b) { return b.id && b.id == r.value; });
      if (it == list.end()) {
        snprintf(state.message, 100, "Unknown block #%d", r.value);
        return false;
      }
      snprintf(state.message, 100, "Freed #%d", it->id);
      r.value = it->start * 1024;
      r.pid = it->pid;
      it->id = it->pid = 0;
      merge();
    } else if (r.op == Compact) {
      compact();
      snprintf(state.message, 100, "Compacted • allocation IDs preserved");
      return false;
    } else
      snprintf(state.message, 100, "Address trace   P%d   VA %d", r.pid,
               r.value);
    return true;
  }
};

#endif
