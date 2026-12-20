# Memory Visualizer

**[Open the live demo](https://g08-memory-visualizer.workspace-157944.chatgpt.site)** · [Ubuntu setup](#ubuntu-setup) · [Experiments](#experiments) · [Tests](#tests) · [xv6 setup](#xv6-kernel-lab)

Memory Visualizer shows how an operating system manages memory, one request at a time. Follow a page through physical frames, see why an address translation misses the cache, or watch free space split into gaps as processes release heap blocks.

The C++17 desktop application uses Qt 6 to display events from three Linux worker processes. A separate xv6 lab runs kernel experiments in QEMU.

![Qt dashboard with resident pages, TLB slots, heap layout and a timestamped event log](graphs/overview.png)

## Choose how to run it

| Environment | What you can do |
| --- | --- |
| [Browser demo](https://g08-memory-visualizer.workspace-157944.chatgpt.site) | Explore paging, address translation and heap allocation without installing anything. The Experiments tab displays recorded desktop results. |
| Ubuntu desktop | Run the Qt dashboard, inspect Linux processes, generate memory pressure and export fresh results. |
| xv6 in QEMU | Measure lazy page faults, scheduler dispatches and process address-space growth inside a RISC-V kernel. |

The browser runs its own simulation. The Qt dashboard and xv6 kernel run independently.

## Ubuntu setup

Use an Ubuntu desktop or an Ubuntu VM with a graphical session. Run the application as a regular user. Only package installation requires administrator privileges.

### 1. Install the desktop dependencies

```bash
sudo apt update
sudo apt install -y git build-essential pkg-config qt6-base-dev libgl-dev
```

The dashboard draws its graphs with QPainter, so Qt Charts is optional and can be omitted.

### 2. Clone the repository

```bash
mkdir -p ~/Projects
cd ~/Projects
git clone https://github.com/inadirdev/CS325L-A-G08-MemoryVisualizer.git MemoryVisualizer
cd MemoryVisualizer
```

If you already have the project, open your existing checkout with `cd ~/Projects/MemoryVisualizer`. Run the remaining commands from the repository root.

### 3. Test and launch

```bash
make test && make run
```

The first command builds the workers and runs the tests. If they pass, the second builds and opens the Qt dashboard. Keep only one desktop instance open because the workers share fixed named pipes.

## Experiments

### Which page gets evicted?

Open **Paging & replacement**, select **3 frames**, choose **FIFO** and press **Start**. Repeat with **LRU** using the same 20 references.

```text
7 0 1 2 0 3 0 4 2 3 0 3 2 1 2 0 1 7 0 1
```

| Policy | Page faults | Page hits | Hit rate |
| --- | ---: | ---: | ---: |
| First in, first out (FIFO) | 15 | 5 | 25% |
| Least recently used (LRU) | 12 | 8 | 40% |

Use **Step** to inspect the sixth access. The fifth access just used page 0. FIFO still evicts it because it arrived first among the resident pages. LRU keeps it, so the next request for page 0 hits. See the [paging walkthrough](module1-242754/README.md) for a shorter example.

### Can a TLB miss occur without a page fault?

Reset the desktop simulator. Set four frames and four translation lookaside buffer (TLB) entries. In **TLB & translation**, translate virtual address `8197` twice, select **Flush TLB**, then translate it again.

| Access | TLB | Page fault | Simulated cycles |
| --- | --- | --- | ---: |
| First lookup | Miss | Yes | 121 |
| Same address | Hit | No | 11 |
| After flush | Miss | No | 21 |

With 4 KiB pages, address 8197 lies 5 bytes into page 2. The first lookup loads page 2 into frame 0, giving physical address 5. Flushing clears the cached translation while the page stays resident. Cycle costs come from the simulator's timing model.

### How does placement affect fragmentation?

1. Reset the heap and allocate **380, 40, 190, 40 and 100 KiB** in order.
2. Free blocks **1** and **3**. The free regions now hold 380, 190 and 274 KiB.
3. Allocate **160 KiB** using **First fit**. Record the largest free region.
4. Reset and repeat the same sequence using **Best fit**.

| After the 160 KiB request | Total free | Largest free region | External fragmentation |
| --- | ---: | ---: | ---: |
| First fit | 684 KiB | 274 KiB | 59% |
| Best fit | 684 KiB | 380 KiB | 44% |

A 300 KiB request would fit only in the second layout. Select **Compact** to bring all 684 KiB together while preserving allocation IDs. A 900 KiB request still fails because it exceeds total free space.

### What changes under load?

Select four processes and choose **Start load**. Pause the load and inspect the workers in another Ubuntu terminal.

```bash
ps -eo pid,ppid,pgid,stat,comm | grep '[s]tress_proc'
```

Match the PIDs against the dashboard. Paused processes show state `T`. Resume the load, then select **Stop load**. Starting a load resets the simulation.

### Export results

**Export graphs** ends the current run and executes four fixed workloads. Wait for the save confirmation before closing the application. The export updates CSV and PNG files in [graphs/](graphs/).

| Experiment | Data | Chart |
| --- | --- | --- |
| FIFO and LRU across 1–8 frames | [CSV](graphs/paging.csv) | [PNG](graphs/paging.png) |
| Direct-mapped and fully associative TLBs | [CSV](graphs/tlb.csv) | [PNG](graphs/tlb.png) |
| First-fit and best-fit fragmentation | [CSV](graphs/heap.csv) | [PNG](graphs/heap.png) |
| Memory pressure across 1–8 processes | [CSV](graphs/pressure.csv) | [PNG](graphs/pressure.png) |

## Tests

Close the desktop application before running integration or automated GUI tests.

| Command | Coverage |
| --- | --- |
| `make test-pager` | Frame limits, hit accounting, FIFO/LRU eviction and process isolation |
| `make test` | Pager checks, worker communication, TLB conflicts, heap operations and shutdown |
| `bash tests/desktop.sh` | Headless GUI playback, allocation, compaction, flush, graph exports and interrupt handling |
| `make clean && make test` | Remove generated desktop executables and rebuild the test suite |
| `python3 tests/boot.py` | Boot xv6 and verify all three kernel experiments after the setup below |

The desktop script regenerates graph files. Use `git status --short` to review changed exports before committing.

## xv6 kernel lab

The included [xv6 tree](xv6/) already contains the kernel changes. Applying the patches again can cause conflicts. The Ubuntu installer adds QEMU, Python and the RISC-V cross-compiler.

```bash
bash install-ubuntu.sh
python3 tests/boot.py
```

A successful test ends with `PASS: three xv6 programs`. For an interactive session, run `make -C xv6 qemu`, then enter these commands individually at the xv6 shell prompt.

| Command | Expected observation |
| --- | --- |
| `pftest` | Three lazy page faults |
| `tlbtest` | Additional scheduler dispatches, used as an indirect indicator of flush activity |
| `memtest` | Address-space growth of 4,096 bytes |

Exit QEMU with **Ctrl+A**, then **X**.

## Architecture

The Qt controller sends one request at a time. The heap worker resolves an address, the pager selects a frame, and the TLB worker checks the mapping. When a frame is reused, the simulation invalidates its previous translation. The controller displays the resulting snapshots in the event log.

| Location | Responsibility |
| --- | --- |
| [app/](app/) | Qt views, plots, process lifecycle, named pipes and worker synchronization |
| [module1-242754/](module1-242754/) | Paging and frame replacement |
| [module2-242715/](module2-242715/) | Translation cache and address mapping |
| [module3-242772/](module3-242772/) | Heap allocation, splitting, coalescing and compaction |
| [extra-feature/](extra-feature/) | Linux child processes for memory pressure |
| [tests/](tests/) | Integration, desktop and kernel checks |
| [report/](report/) | Technical notes and test logs |

## Troubleshooting

- **Qt build fails.** Run `pkg-config --modversion Qt6Widgets` to check Qt discovery. If the package is missing, install the desktop dependencies above.
- **Workers fail to start.** Close other simulator instances and check for running workers before investigating stale pipes left by a forced shutdown.
- **No window appears.** Start the application from a terminal inside an Ubuntu graphical session. For automated checks without a visible window, use `bash tests/desktop.sh`.

## Project background

**Air University Islamabad · CS-325L Operating Systems Lab · Section V-A · Group 08**

The project builds on an AI-generated reference implementation. AI assistance also supported testing and documentation. The [commit history](https://github.com/inadirdev/CS325L-A-G08-MemoryVisualizer/commits/main/) records subsequent repository changes.

The kernel is based on [MIT's xv6-riscv](https://github.com/mit-pdos/xv6-riscv/tree/riscv) and retains its [license](xv6/LICENSE). The upstream snapshot already supports lazy allocation. The lab extensions expose fault counts, scheduler dispatches and address-space size. The numbered files in [patches/](patches/) are sequential technical diffs. Their filenames do not establish individual authorship.
