CXXFLAGS = -std=c++17 -pthread -Wall -Wextra -O2
HEADERS = $(wildcard app/*.h module*/*.h)
all: build/memviz
build:
	mkdir -p build
build/pager_worker: app/worker.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) $< -o $@
build/tlb_worker build/heap_worker: build/pager_worker
	cp $< $@
build/stress_proc: extra-feature/stress.cpp app/model.h | build
	$(CXX) $(CXXFLAGS) $< -o $@
workers: build/pager_worker build/tlb_worker build/heap_worker build/stress_proc
build/memviz: app/main.cpp $(HEADERS) | workers
	$(CXX) $(CXXFLAGS) $< -o $@ $$(pkg-config --cflags --libs Qt6Widgets)
build/check: tests/check.cpp $(HEADERS) | workers
	$(CXX) $(CXXFLAGS) $< -o $@
test: build/check
	./build/check
run: all
	./build/memviz
.PHONY: all workers test run
