# Paging and replacement

The pager uses 4 KiB pages. Dividing a nonnegative byte address by 4096
gives the virtual page number. A hit requires both the PID and page number
to match. For example, addresses 0 and 4095 share page 0 for one process.
Address 4096 starts page 1.

Configure 1 to 8 frames and keep that count fixed for a run. Start each
new configuration with a fresh Pager. Invalid counts raise
`std::invalid_argument` before counters change.

## Why FIFO and LRU choose different frames

With two frames and one PID, try pages 0, 1, 0, 2.

| Reference | FIFO frames | LRU frames | Result |
| --- | --- | --- | --- |
| 0 | 0, empty | 0, empty | Fault |
| 1 | 0, 1 | 0, 1 | Fault |
| 0 | 0, 1 | 0, 1 | Hit |
| 2 | 2, 1 | 0, 2 | Fault |

FIFO records arrival time. LRU refreshes the timestamp on every hit.
The third access therefore protects page 0 only under LRU. Both policies
finish with one hit and three faults. Checking only totals would miss an
incorrect eviction.

Each lookup scans at most F frames, taking O(F) time and O(1) extra
space. Each completed lookup increments exactly one of hits or faults.

## Run from the repository root

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra module1-242754/test_pager.cpp -o build/test_pager
./build/test_pager
make test
```

The standalone test covers frame limits, page boundaries, counters,
replacement and PID isolation. The integration test checks the course
trace with three frames (15 FIFO faults and 12 LRU faults).
