# G8 Memory Visualizer | single-machine reference build

This is an AI-generated reference for study and testing. It has no .git history or
student authorship. Your lab requires each member's original implementation and
genuine commits. Do not submit this archive as the group's own work. Keep it
separate from your assessed repository. Compare the xv6 base with your lab version.

## Run from this directory inside Ubuntu
Use one instance at a time. The program uses the three fixed FIFO names in the spec.
Do not run it as root. The root Makefile builds the workers and Qt application.
Qt Charts is unnecessary because the application draws graphs with QPainter.

```sh
sudo apt update
sudo apt install -y build-essential pkg-config qt6-base-dev libgl-dev
make test && make run
```

### Choosing a test

Run these commands from the repository root. Close the GUI before running integration tests.

| Command | What it checks or changes |
| --- | --- |
| `make test-pager` | Checks frame limits, hit counts, replacement decisions and PID isolation without Qt or workers. |
| `make test` | Runs the pager checks and the integration suite for paging, TLB, heap and worker shutdown. |
| `make clean` | Removes the seven named build executables. Keeps exported graphs, reports and xv6 files. |

For a fresh test build, run `make clean && make test`. Expect
`Pager checks passed`, then paging fault counts of 15 (FIFO) and 12 (LRU).
See the [paging walkthrough](module1-242754/README.md) for a two-frame example.

### Manual checks

Open the default screen and press Start. At three frames FIFO ends at 15 faults.
Choose LRU in the paging tab and press Start again for 12 faults. Changing the
policy, capacity or input resets the simulation. Pause before manual actions.
Use Step to follow a single access. Stop closes the workers. Reset starts a fresh set.

1. TLB test. Reset. Set four frames and four entries. Translate 8197 twice.
   The first request faults. Page 2 enters frame 0 at offset 5. The next lookup
   hits and returns physical address 5. Flush then translate again for a TLB miss
   without a page fault. The timing model is 11 cycles on hit, 21 on miss and
   100 extra on a page fault. These are illustrative simulated cycles.
2. Heap test. Reset. Allocate 100, 200 and 100 KiB. Free ID 2. Inspect the gap
   and fragmentation. Compact to relocate the live blocks while preserving IDs.
   Request 2048 KiB to see failure with unchanged memory.
3. Pressure test. Select 4 then Start load. Pause load, resume, pause and Stop load.
   Start load resets the simulation and uses real child PIDs. A shared 1 MiB heap
   accepts tagged requests. Each process gets a turn in round-robin order.
4. Export graphs ends the current run and uses a separate process to run four
   fixed experiments. Wait for “Saved CSV + PNG” before closing. Files go under
   graphs/ in the current working directory. The default paging trace and
   comparison workloads are fixed so exported graphs are reproducible.
5. Close the GUI before automated checks. Run bash tests/desktop.sh from the root.
   This regenerates graphs and runs headless tests including Ctrl+C with active load.
   If startup fails verify other copies are closed. A forced SIGKILL of the parent
   can leave stale FIFOs. Check for active workers before removing any stale files.

## Kernel
Run the following from the project root. The installer uses apt on Ubuntu and
requests sudo. Inspect it first if desired. Boot tests use QEMU's built-in virt
machine in software emulation. A separate virtual machine is unnecessary.

```sh
bash install-ubuntu.sh
python3 tests/boot.py
make -C xv6 qemu
```

At the xv6 dollar prompt type pftest, tlbtest, memtest separately. Quit QEMU with
Ctrl+A then X. These are separate kernel demonstrations. Qt does not query xv6.
The version in xv6/ is already patched. Do not apply patches to it again.

## Source and scope
- app/main.cpp and strip.h implement the tabs and worker notifications.
  app/charts.h implements the plotter and experiments. app/memviz.pro is provided
  for Qt Creator. Build workers first using make workers in the project root.
- app/session.h creates FIFO endpoints before fork, replaces child descriptors
  via dup2, reaps workers and controls the pressure group. app/model.h contains
  the fixed-size protocol for local processes. One transaction is in flight.
- app/worker.cpp is a shared worker implementation built under three executable
  names. The role parameter selects the module. Three different processes run.
  Each has a producer, consumer, bounded mailbox, semaphore pair and mutexes.
  The pager reader is detached. TLB and heap consumer stacks are 512 and 256 KiB.
  Signals set flags. The GUI paces requests and the pager uses a 5 ms timer gate.
- The module headers hold the algorithms. The pager reader accepts heap-generated
  references. The pressure processes generate requests and the heap resolves
  allocation/free addresses. TLB invalidation on frame reuse precedes lookup.
- Event ordering follows the course pipeline, not CPU microarchitecture.
  A single request touches the first byte of an allocation or free. Compaction
  models moving blocks by ID. Heap capacity is 1024 KiB with up to 128 blocks.
  The window shows up to 150 recent samples per plot. A load tick drives one
  process at a time. Keep controls idle during graph export. A hung child can
  briefly delay startup or shutdown. These tests do not cover every timing race.
- xv6/ uses MIT's RISC-V source snapshot from
  https://github.com/mit-pdos/xv6-riscv/tree/riscv with its LICENSE retained.
  Upstream already provides sbrklazy and vmfault. Kernel changes count successful
  lazy user faults, count dispatches and expose process address-space size.
  This differs from older lab trees requiring lazy allocation from scratch.
  Archive SHA-256 of the fetched upstream tarball
  987e2a05a8c236a9727f8689fb9644b7248dc0a47e6a38ef2358d9f7503d9e07.
- patches/combined.patch is a unified diff for a clean matching tree under xv6/.
  From its parent use patch -p1 < patches/combined.patch. The three member files
  are sequential technical diffs (1,2,3), not student-authored Git patches.
  The course requires generating individual patches from actual commits.
- report/ contains technical notes. No student contribution or course validation
  is implied. Check the instructor's required source and demonstrate on the lab PC.
