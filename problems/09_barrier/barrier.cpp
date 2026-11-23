#include "barrier.hpp"

#include <stdexcept>

CentralBarrier::CentralBarrier(unsigned /*num_threads*/) {
    throw std::logic_error("not implemented");
}

void CentralBarrier::arrive_and_wait(unsigned /*tid*/) {
    throw std::logic_error("not implemented");
}

TreeBarrier::TreeBarrier(unsigned /*num_threads*/, unsigned /*fan_in*/) {
    throw std::logic_error("not implemented");
}

void TreeBarrier::arrive_and_wait(unsigned /*tid*/) {
    throw std::logic_error("not implemented");
}
