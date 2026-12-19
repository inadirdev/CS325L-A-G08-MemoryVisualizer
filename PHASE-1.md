# Phase 1 | Reviewing the dashboard

Run from this directory with make run. Close any older instance first.
Open app/dashboard.h for the metrics, cursor and experiment viewer. The .cpp file
app/main.cpp connects controls to worker results. app/strip.h paints memory blocks.
Only these three source files differ from G8-Lab. Existing Linux and xv6 sources
are included for a standalone build. The technical report shows the earlier UI.
This is a study reference and includes no team Git history.

1. Click Paging & replacement and Step six times. At three frames, FIFO evicts
   page 0 on step 6. Select LRU and repeat. LRU evicts page 1. On the fifth
   request page 0 was just accessed, which refreshed its LRU timestamp.
2. Reset. On TLB & translation send 8197 twice. The first lookup misses and
   the second hits. Flush and translate again. The page stays resident while
   the TLB misses. Inspect the two different status lines on Overview.
3. Reset. On Heap allocator allocate 100, 200, 100 KiB. Free ID 2. Hover
   over the gap. Expect 824 KiB free and 24% fragmentation. Compact. Check
   that IDs 1 and 3 remain, with 824 KiB free and 0% fragmentation.
4. Set four processes. Start load, pause, inspect the PIDs, stop while paused.
   Counts and IDs come from the controller's process group membership.
5. Experiments reads the included CSV data. Export graphs runs fixed workloads,
   replaces the CSV and PNG files in this copy and resets the live simulation.
   Run bash tests/desktop.sh with the app closed to regenerate the sample images.

The reference cursor tracks only the Pages input. Manual operations and pressure
requests are separate. Card sparklines show up to 40 recent samples. The event log
uses GUI receipt times, which can differ from pipeline order.
