#include "scheduler_select.hpp"

#include <bit>
#include <stdexcept>

std::vector<unsigned> select_oldest(std::uint64_t /*ready*/, unsigned /*n*/) {
    throw std::logic_error("not implemented");
}

unsigned ready_count(std::uint64_t /*ready*/) {
    throw std::logic_error("not implemented");
}
