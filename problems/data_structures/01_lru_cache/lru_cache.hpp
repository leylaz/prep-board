#pragma once

#include <utility>
#include <list>
#include <unordered_map>

#include <cstddef>
#include <optional>

// Fixed-capacity LRU cache mapping int -> int.
// get() and put() must both run in O(1) average time.
class LRUCache {
private:
    using Entry = std::pair<int,int>;
    using ListIt = std::list<Entry>::iterator;

public:
    // Precondition: capacity >= 1.
    explicit LRUCache(std::size_t capacity);

    // Returns the value for key and marks it most recently used,
    // or std::nullopt if key is absent.
    std::optional<int> get(int key);

    // Inserts or updates key. Either way key becomes most recently used.
    // If inserting a new key into a full cache, evicts the least recently used key first.
    void put(int key, int value);

    void touch(ListIt it);

    // Number of keys currently stored.
    std::size_t size() const;

    std::size_t capacity() const;

private:
    // TODO: your data members.

    /* full associative LRU cache:
    - to model LRU, use a structure that can insert elements at head and remove elements from anywhere
    - to track the location of an element using a key and value (address of element in list), use a hashmap */

    std::list<Entry> entries_;
    std::unordered_map<int,ListIt> map_;


    const size_t capacity_;
};
