#include "lru_cache.hpp"

#include <stdexcept>

LRUCache::LRUCache(std::size_t /*capacity*/) {
    throw std::logic_error("not implemented");
}

std::optional<int> LRUCache::get(int /*key*/) {
    throw std::logic_error("not implemented");
}

void LRUCache::put(int /*key*/, int /*value*/) {
    throw std::logic_error("not implemented");
}

std::size_t LRUCache::size() const {
    throw std::logic_error("not implemented");
}

std::size_t LRUCache::capacity() const {
    throw std::logic_error("not implemented");
}
