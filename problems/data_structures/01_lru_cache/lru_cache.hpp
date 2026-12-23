#pragma once

#include <cstddef>
#include <optional>

// Fixed-capacity LRU cache mapping int -> int.
// get() and put() must both run in O(1) average time.
class LRUCache {
public:
    // Precondition: capacity >= 1.
    explicit LRUCache(std::size_t capacity);

    // Returns the value for key and marks it most recently used,
    // or std::nullopt if key is absent.
    std::optional<int> get(int key);

    // Inserts or updates key. Either way key becomes most recently used.
    // If inserting a new key into a full cache, evicts the least recently used key first.
    void put(int key, int value);

    // Number of keys currently stored.
    std::size_t size() const;

    std::size_t capacity() const;

private:
    // TODO: your data members.
};
