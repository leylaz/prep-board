#include "lru_cache.hpp"

#include <stdexcept>

LRUCache::LRUCache(std::size_t capacity) {
    cap_ = capacity;
    // throw std::logic_error("not implemented");
}

std::optional<int> LRUCache::get(int key) {

    /* check if the element is in the cache */
    auto iter = map_.find(key);
    if (iter == map_.end()) { /* map_.end() is a special "past-the-end" iterator */
        return std::nullopt;
    }

    /* lst_.begin() is the position to insert before
    lst_ is the list to move from
    iter->second is the iterator (pointer) to the node being moved */
    lst_.splice(lst_.begin(), lst_, iter->second);
    
    return iter->second->second;

    // throw std::logic_error("not implemented");
}

void LRUCache::put(int key, int value) {

    auto iter = map_.find(key);
    if (iter != map_.end()) {
        /* the line already exists, update the value in the node (data) and move to mru */
        iter->second->second = value;
        lst_.splice(lst_.begin(), lst_, iter->second);
        return;
    } 

    if (size() == capacity()) {
        /* retrieve the key of the lru element, so that we can index into the hashmap */
        int key = lst_.back().first;
        lst_.pop_back();
        map_.erase(key);
    }

    lst_.push_front({key, value});
    map_[key] = lst_.begin();

    // throw std::logic_error("not implemented");
}

std::size_t LRUCache::size() const {
    return lst_.size();
    // throw std::logic_error("not implemented");
}

std::size_t LRUCache::capacity() const {
    return cap_;
    // throw std::logic_error("not implemented");
}
