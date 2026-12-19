#!/usr/bin/env bash
set -eu
export QT_QPA_PLATFORM=offscreen
make test
make
./build/memviz --smoke
./build/memviz --graphs
./build/memviz --load-test &
pid=$!
sleep 2
kill -INT "$pid"
wait "$pid"
for name in /tmp/memviz_{h2p,p2t,t2h}; do test ! -e "$name"; done
echo 'PASS: GUI playback, allocation, compact, flush, exports and SIGINT cleanup'
