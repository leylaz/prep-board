#pragma once

#include <cstddef>
#include <optional>
#include <list>
#include <unordered_map>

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

    /* "using" gives an existing type a new, shorter name. it's the same as typedef in C */
    using Node   = std::pair<int,int>;

    /* linked list:
    - the link list is stored by most recent to least recent access 
    - each link stores both the key and the value (storing the value is an implementation choice) */
    std::list<Node> lst_;

    using ListIt = std::list<Node>::iterator;

    /* hashmap: probing the hashmap with the key will return the addres of the corresponding node */
    std::unordered_map<int, ListIt> map_;

    std::size_t cap_;
};

