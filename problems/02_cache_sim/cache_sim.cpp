#include "cache_sim.hpp"

#include <iostream>
#include <bitset>
#include <cstdint>
#include <stdexcept>
#include <cassert>

// ---- StridePrefetcher -------------------------------------------------------

StridePrefetcher::StridePrefetcher(const PrefetcherConfig& /*cfg*/) {
    // throw std::logic_error("not implemented");
    return;
}

std::vector<std::uint64_t> StridePrefetcher::observe(std::uint64_t /*pc*/, std::uint64_t /*addr*/) {
    // throw std::logic_error("not implemented");
    std::vector<std::uint64_t> ret{};
    return ret;
}

// ---- Cache ------------------------------------------------------------------

Cache::Cache(const CacheConfig& cfg, std::optional<PrefetcherConfig> /* prefetcher */) {

    if (!std::has_single_bit(cfg.line_bytes)) {
        throw std::invalid_argument("line_bytes must be power of two");
    }

    num_sets_ = cfg.size_bytes / (cfg.ways * cfg.line_bytes);
    if (!std::has_single_bit(num_sets_)) {
        throw std::invalid_argument("number of sets must be power of two");
    }

    if (!std::has_single_bit(cfg.ways) && cfg.replacement == Replacement::TreePLRU) {
        throw std::invalid_argument("number of ways must be power of two for tree-plru");
    }

    if (cfg.ways >= 64 || cfg.ways == 0) {
        throw std::invalid_argument("number of ways is invalid");
    }

    cfg_ = cfg;
    // pref_cfg_ = prefetcher;

    std::uint8_t  ofs_bits = std::countr_zero(cfg.line_bytes);
    assert(std::countr_zero(num_sets_) == (std::countr_zero(cfg.size_bytes) - std::countr_zero(cfg.ways) - ofs_bits));
    std::uint8_t  set_bits = std::countr_zero(num_sets_);

    ofs_mask_  = (1 << ofs_bits) - 1;
    set_shift_ = ofs_bits;
    set_mask_  = (1 << set_bits) - 1;
    tag_shift_ = set_bits + ofs_bits;

    lines_.resize(num_sets_ * cfg.ways);
    assert((num_sets_ * cfg.ways) == (cfg.size_bytes / cfg.line_bytes));
    valids_.resize(num_sets_, 0);
    plru_bits_.resize(num_sets_, 0);

    valids_mask_ = (1ull << cfg.ways) - 1;
}

std::uint32_t Cache::num_sets() const {
    return num_sets_;
}

AddressParts Cache::decompose(std::uint64_t addr) const {
    return AddressParts{addr >> tag_shift_, (addr >> set_shift_) & set_mask_, addr & ofs_mask_};
}

void Cache::touch_line_plru(std::uint64_t set, std::uint32_t way) {
    std::uint8_t curr_pos   = way+(cfg_.ways-1);
    while (curr_pos) {
        std::uint8_t parent     = (curr_pos-1)/2;
        std::uint8_t set_parity = (curr_pos % 2); /* 1: point right, 0: point left */
        plru_bits_[set] = set_parity ? set_bit(plru_bits_[set], parent) : clear_bit(plru_bits_[set], parent);
        curr_pos = parent;
    }
}

bool Cache::access(std::uint64_t addr, AccessType type, std::uint64_t /* pc */) {

    global_time_++;
    stats_.accesses++;

    AddressParts addr_parts = decompose(addr);
    std::uint32_t set = addr_parts.set;
    for (std::uint8_t way = 0; way < cfg_.ways; way++) {
        Line* p_cl = &line_at(set, way);
        if (p_cl->tag == addr_parts.tag && get_bit(valids_[set], way)) {

            /* hit: update lru and cache stats */
            if (type == AccessType::Write)
                p_cl->dirty = true;

            stats_.hits++;

            switch (cfg_.replacement) {
            case (Replacement::LRU):
                p_cl->timestamp = global_time_;
                return true;
            case (Replacement::TreePLRU):
                touch_line_plru(set, way);
                return true;
            default:
                assert(0);
            }
        }
    }

    /* miss: find and evict victim, insert requested line */
    stats_.misses++;
    std::uint32_t vic_way = victim_way(set);

    Line* p_vic = &line_at(set, vic_way);
    stats_.writebacks += p_vic->dirty;
    p_vic->tag       = addr_parts.tag;
    valids_[set]     = set_bit(valids_[set], vic_way);

    if (type == AccessType::Write)
        p_vic->dirty = true;

    switch (cfg_.replacement) {
    case (Replacement::LRU):
        p_vic->timestamp = global_time_;
        return false;
    case (Replacement::TreePLRU):
        touch_line_plru(set, vic_way);
        return false;
    default:
        assert(0);
    }

    return false;
}

bool Cache::contains(std::uint64_t addr) const {
    /* decompose the address, then index into the cache and compare the tags */

    AddressParts addr_parts = decompose(addr);
    for (std::uint8_t way = 0; way < cfg_.ways; way++) {
        Line p_cl = line_at(addr_parts.set, way);
        if (p_cl.tag == addr_parts.tag && get_bit(valids_[addr_parts.set], way))
            return true;
    }

    return false;
}

std::uint32_t Cache::victim_way(std::uint64_t set) const {

    /* check if there are any invalid cache lines in the set. if so, pick the invalid cache line with the smallest way */
    uint8_t lowest_invalid_way = std::countr_zero(valids_[set] ^ valids_mask_);
    if (lowest_invalid_way < 64) return lowest_invalid_way;

    /* find the lru line within the set */

    switch(cfg_.replacement) {
    case (Replacement::LRU):
    {
        std::uint8_t  vic_way  = 0;
        std::uint64_t lru_time = line_at(set, 0).timestamp;
        for (std::uint8_t way = 1; way < cfg_.ways; way++) {
            Line p_cl = line_at(set, way);
            if (p_cl.timestamp < lru_time) {
                vic_way  = way;
                lru_time = p_cl.timestamp;
            }
        }
        return vic_way;
    }
    case (Replacement::TreePLRU):
    {
        /* traverse the tree from the root; 0 -> go left, 1 -> go right
        way = pos-(ways-1) */
        std::uint64_t plru_cpy_ = plru_bits_[set];
        std::uint8_t  curr_pos  = 0;

        std::uint8_t level = std::countr_zero(cfg_.ways);

        while (level--) {
            if ((plru_cpy_ >> curr_pos) & 1) { /* go right */
                curr_pos = 2*curr_pos+2;
            } else { /* go left */
                curr_pos = 2*curr_pos+1;
            }
        }
        /* reached leaf node; calculate way */
        assert(curr_pos >= (cfg_.ways-1) && curr_pos < (2*cfg_.ways-1));
        return curr_pos-(cfg_.ways-1);
    }
    }

    return 0;
}

const CacheStats& Cache::stats() const {
    return stats_;
}
