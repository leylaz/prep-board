#include "lru_cache.hpp"

#include <stdexcept>

LRUCache::LRUCache(std::size_t capacity) : capacity_(capacity) {}

std::optional<int> LRUCache::get(int key) {
    /* returns the value and marks the key as MRU, or returns 'std::nullopt' on a miss */

    auto iter = map_.find(key);
    if (iter != map_.end()/* line exists */) {
        /* mark MRU */
        touch(iter->second);
        return iter->second->second;
    }

    return std::nullopt;
}

void LRUCache::put(int key, int value) {

    auto iter = map_.find(key);
    if (iter != map_.end()) {
        /* mark MRU */
        touch(iter->second);
        iter->second->second = value;

    } else {
        if (size() >= capacity()) {
            map_.erase(entries_.back().first);
            entries_.pop_back();
        }

        Entry new_entry = {key, value};
        auto list_iter = entries_.insert(entries_.begin(), new_entry);
        map_.insert({key, list_iter});
    }
}

void LRUCache::touch(ListIt it) {
    entries_.splice(entries_.begin(), entries_, it);
}

std::size_t LRUCache::size() const {
    return entries_.size();
}

std::size_t LRUCache::capacity() const {
    return capacity_;
}
