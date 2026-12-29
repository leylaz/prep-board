# Slow vs. fast examples. See README.md.
#
#   make          build every example into bin/
#   make check    every variant of an example must return the same checksum
#   make disasm   write bin/NN_name.s with the source interleaved
#
# -O2 like a release build, -g for perf annotate, frame pointers for perf -g.

CXX      ?= g++
CXXFLAGS ?= -O2 -g -fno-omit-frame-pointer
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic -pthread

BINS := $(patsubst %.cpp,bin/%,$(sort $(wildcard [0-9][0-9]_*.cpp)))

.PHONY: all check disasm clean

all: $(BINS)

bin/%: %.cpp lab.hpp Makefile | bin
	$(CXX) $(CXXFLAGS) -o $@ $<

bin:
	mkdir -p $@

check: all
	@fail=0; for b in $(BINS); do $$b check || fail=1; done; exit $$fail

disasm: all
	@for b in $(BINS); do objdump -d -S -C --no-show-raw-insn $$b > $$b.s; echo "wrote $$b.s"; done

clean:
	rm -rf bin
