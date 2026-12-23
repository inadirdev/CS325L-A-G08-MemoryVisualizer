#pragma once
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
enum Operation { Access, Allocate, Release, Flush, Compact, Stress };
struct Request {
  int op = 0, pid = 1, value = 0, seq = 0;
};
struct Map {
  Request r;
  int frame = 0, fault = 0;
};
struct Entry {
  int pid = -1, page = -1, frame = -1, age = 0;
};
struct Block {
  int start, size, id, pid;
};
struct Cost {
  int hit, cycles;
};
struct Snapshot {
  int seq = 0, addr = 0, frame = 0, faults = 0, hits = 0, total = 0, cycles = 0,
      elapsed = 0, count = 0, used = 0, frag = 0, id = 0;
  Entry entries[32]{};
  Block blocks[128]{};
  char message[100]{};
};
static_assert(sizeof(Snapshot) < 4096);
