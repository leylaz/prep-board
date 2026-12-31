# perf-lab: microbenchmarks for learning Linux perf.
#
#   make            build every benchmark into bin/
#   make check      08 and up: all variants must return the same checksum
#   make smoke      run each benchmark briefly, fail if a loop was optimized away
#   make disasm     write bin/<name>.s (objdump -d, source interleaved) for each
#   make clean
#
# -O2 so the code looks like a normal release build.
# -g for perf annotate and source lines.
# -fno-omit-frame-pointer so perf record -g (frame-pointer unwinding) can
#   walk the stack. -mno-omit-leaf-frame-pointer asks for frame pointers in
#   leaf functions too, but GCC 15 still skips them in leaves that need no
#   stack frame: the sampled leaf's caller is then missing from -g stacks.
#   05_hotspots/README.md shows the effect and the --call-graph dwarf fix.
# -fno-optimize-sibling-calls keeps `return f(x);` a call instead of a jmp,
#   so the calling function stays on the stack.
#
# Each kernel is guarded against being optimized away (see common/bench.hpp):
# noinline kernels, a checksum of every kernel's result that is printed,
# a memory clobber between repetitions, and a runtime check that exits with
# status 3 if a loop ran faster than the hardware could execute it.

CXX      ?= g++
CXXFLAGS ?= -O2 -g -fno-omit-frame-pointer -mno-omit-leaf-frame-pointer \
            -fno-optimize-sibling-calls
CXXFLAGS +=-std=c++20 -Wall -Wextra -Wpedantic -pthread

SRCS := $(sort $(wildcard [0-9][0-9]_*/*.cpp))
BINS := $(addprefix bin/,$(notdir $(SRCS:.cpp=)))
HDRS := common/bench.hpp common/lab.hpp
PAIRS := $(addprefix bin/,$(notdir $(basename $(shell grep -l common/lab.hpp $(SRCS)))))

vpath %.cpp $(sort $(dir $(SRCS)))

.PHONY: all check smoke disasm clean

all: $(BINS)

bin/%: %.cpp $(HDRS) Makefile | bin
	$(CXX) $(CXXFLAGS) -o $@ $<

# 30 measures the solutions of problems 21 and 32, so it rebuilds when they change.
bin/ring_vs_queue: ../problems/concurrency/21_spsc_ring/spsc.hpp \
                   ../problems/concurrency/32_queue_thread_pool/thread_pool.hpp

bin:
	mkdir -p $@

check: all
	@fail=0; for b in $(PAIRS); do $$b check || fail=1; done; exit $$fail

# Short runs (0.2 s each) at sizes that exercise every code path.
smoke: all
	bin/traversal seq 64K --seconds 0.2
	bin/traversal line 4M --seconds 0.2
	bin/traversal page 64M --seconds 0.2
	bin/traversal rand 64M --seconds 0.2
	bin/pointer_chase array 4M --seconds 0.2
	bin/pointer_chase list-seq 4M --seconds 0.2
	bin/pointer_chase list-rand 4M --seconds 0.2
	bin/branch unsorted 64K --seconds 0.2
	bin/branch sorted 64K --seconds 0.2
	bin/branch branchless 64K --seconds 0.2
	bin/matrix row 1024 --seconds 0.2
	bin/matrix col 1024 --seconds 0.2
	bin/hotspots 64K --seconds 0.2
	bin/false_sharing shared --seconds 0.2
	bin/false_sharing padded --seconds 0.2
	bin/topdown compute 16K --seconds 0.2
	bin/topdown memory 48M --seconds 0.2
	@echo "smoke: all benchmarks ran and none was optimized away"

disasm: all
	@for b in $(BINS); do objdump -d -S -C --no-show-raw-insn $$b > $$b.s; echo "wrote $$b.s"; done

clean:
	rm -rf bin
