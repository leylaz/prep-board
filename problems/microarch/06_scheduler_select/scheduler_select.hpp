#pragma once

#include <cstdint>
#include <vector>

// Scheduler select: bit i of `ready` is set when entry i is ready to issue.
// A lower index means older. Returns the indices of the oldest min(n, popcount(ready))
// ready entries in ascending order. Use std::countr_zero / std::popcount from <bit>.
std::vector<unsigned> select_oldest(std::uint64_t ready, unsigned n);

// Number of ready entries.
unsigned ready_count(std::uint64_t ready);
