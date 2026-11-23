#include "store_sets.hpp"

#include <stdexcept>

StoreSetPredictor::StoreSetPredictor() {
    throw std::logic_error("not implemented");
}

std::optional<std::uint64_t> StoreSetPredictor::dispatch_load(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

std::optional<std::uint64_t> StoreSetPredictor::dispatch_store(std::uint64_t /*pc*/, std::uint64_t /*seq*/) {
    throw std::logic_error("not implemented");
}

void StoreSetPredictor::store_issued(std::uint64_t /*pc*/, std::uint64_t /*seq*/) {
    throw std::logic_error("not implemented");
}

void StoreSetPredictor::violation(std::uint64_t /*load_pc*/, std::uint64_t /*store_pc*/) {
    throw std::logic_error("not implemented");
}

void StoreSetPredictor::clear_ssit() {
    throw std::logic_error("not implemented");
}

std::optional<std::uint32_t> StoreSetPredictor::ssid(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

std::optional<std::uint64_t> StoreSetPredictor::lfst(std::uint32_t /*ssid*/) const {
    throw std::logic_error("not implemented");
}

StoreSetStats simulate_store_sets(const std::vector<MemOp>& /*ops*/, unsigned /*store_issue_delay*/) {
    throw std::logic_error("not implemented");
}
