#include "bounded_queue.hpp"

#include <stdexcept>

FalseSharingResult run_false_sharing(bool /*padded*/, unsigned /*threads*/, std::uint64_t /*iterations*/) {
    throw std::logic_error("not implemented");
}
