#include "cache_sim.hpp"

#include <stdexcept>

// ---- StridePrefetcher -------------------------------------------------------

StridePrefetcher::StridePrefetcher(const PrefetcherConfig& /*cfg*/) {
    throw std::logic_error("not implemented");
}

std::vector<std::uint64_t> StridePrefetcher::observe(std::uint64_t /*pc*/, std::uint64_t /*addr*/) {
    throw std::logic_error("not implemented");
}

// ---- Cache ------------------------------------------------------------------

Cache::Cache(const CacheConfig& /*cfg*/, std::optional<PrefetcherConfig> /*prefetcher*/) {
    throw std::logic_error("not implemented");
}

std::uint32_t Cache::num_sets() const {
    throw std::logic_error("not implemented");
}

AddressParts Cache::decompose(std::uint64_t /*addr*/) const {
    throw std::logic_error("not implemented");
}

bool Cache::access(std::uint64_t /*addr*/, AccessType /*type*/, std::uint64_t /*pc*/) {
    throw std::logic_error("not implemented");
}

bool Cache::contains(std::uint64_t /*addr*/) const {
    throw std::logic_error("not implemented");
}

std::uint32_t Cache::victim_way(std::uint64_t /*set*/) const {
    throw std::logic_error("not implemented");
}

const CacheStats& Cache::stats() const {
    throw std::logic_error("not implemented");
}
