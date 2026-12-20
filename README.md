# Memory Visualizer

[**Try the live demo**](https://g08-memory-visualizer.workspace-157944.chatgpt.site) · [Ubuntu setup](#ubuntu-setup)

Memory Visualizer is a C++17 and Qt 6 desktop simulator for exploring how operating systems manage memory. Step through page requests, trace virtual addresses and watch heap fragmentation change as blocks are allocated and released.

![Memory Visualizer dashboard showing page frames, TLB entries and heap usage](graphs/overview.png)

## Features

- **Paging** — Compare FIFO and LRU using the same reference string.
- **Address translation** — Inspect hits and misses in direct-mapped and fully associative TLBs.
- **Heap allocation** — Compare first fit and best fit, then compact fragmented memory.
- **Memory pressure** — Run up to eight Linux worker processes and export results as CSV and PNG.

## Ubuntu setup

Run these commands in an Ubuntu desktop terminal.

```bash
sudo apt update
sudo apt install -y git build-essential pkg-config qt6-base-dev libgl-dev
git clone https://github.com/inadirdev/CS325L-A-G08-MemoryVisualizer.git MemoryVisualizer
cd MemoryVisualizer
make test && make run
```

Use one instance at a time. With three frames, the default trace produces **15 page faults with FIFO** and **12 with LRU**.

## Optional xv6 tests

Run the [xv6](xv6/) kernel tests separately in QEMU from the repository root.

```bash
bash install-ubuntu.sh
python3 tests/boot.py
```
