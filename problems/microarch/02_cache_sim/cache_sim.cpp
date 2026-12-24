#include "cache_sim.hpp"

#include <stdexcept>
#include <cassert>
#include <bit>
#include <iostream>

// ---- StridePrefetcher -------------------------------------------------------

StridePrefetcher::StridePrefetcher(const PrefetcherConfig& cfg) {
    cfg_ = cfg;
    pref_entries.assign(cfg.table_entries, PrefetcherEntry{});

    idx_bits = std::countr_zero(cfg.table_entries);
    tag_bits = 64 - idx_bits - pc_shift;

    idx_mask = (std::uint32_t{1} << idx_bits) - 1;
    tag_mask = (std::uint64_t{1} << tag_bits) - 1;
}

AddressParts StridePrefetcher::decompose(std::uint64_t pc) const {
    return {
        (pc >> (idx_bits + pc_shift)) & tag_mask,
        (pc >> pc_shift) & idx_mask,
        pc & (pc_shift - 1)
    };
}

std::vector<std::uint64_t> StridePrefetcher::observe(std::uint64_t pc, std::uint64_t addr) {

    AddressParts addr_parts = decompose(pc);
    PrefetcherEntry& entry = pref_entries.at(addr_parts.set);
    if (entry.tag == addr_parts.tag && entry.valid) {

        std::vector<std::uint64_t> pref_addresses(cfg_.degree);

        std::int64_t delta = addr - entry.prev_addr;
        entry.prev_addr = addr;

        if (!entry.valid_stride) {
            entry.stride = delta;
            entry.valid_stride = true;
        }

        if (delta == entry.stride) {
            if (entry.conf < cfg_.confidence_max) entry.conf++;
        } else {
            if (entry.conf > 0)
                entry.conf--;
            else
                entry.stride = delta;
        }

        if (entry.conf >= cfg_.confidence_threshold) {
            for (std::uint64_t degree = 1; degree <= cfg_.degree; degree++) {
                pref_addresses.at(degree - 1) = addr + entry.stride * degree;
            }
            return pref_addresses;
        } else {
            return {};
        }

    } else {
        /* insert entry */
        entry.tag       = addr_parts.tag;
        entry.prev_addr = addr;
        entry.stride    = 0; /* unknown */
        entry.conf      = 0;
        entry.valid     = true;
        return {};
    }

}

// ---- Cache ------------------------------------------------------------------

Cache::Cache(const CacheConfig& cfg, std::optional<PrefetcherConfig> prefetcher) {

    if (std::popcount(cfg.line_bytes) != 1)
        throw std::invalid_argument("line_bytes requires power of 2.");

    if ((cfg.replacement == Replacement::TreePLRU) && (std::popcount(cfg.ways) != 1))
        throw std::invalid_argument("TreePLRU requires power of 2 for ways.");

    cfg_ = cfg;

    std::uint64_t num_entries = (cfg.size_bytes / cfg.line_bytes);
    num_sets_ = num_entries / cfg.ways;

    if (std::popcount(num_sets_) != 1)
        throw std::invalid_argument("number of sets requires power of 2.");

    line_vec.assign(num_entries, Line{});

    ofs_bits = std::countr_zero(cfg.line_bytes);
    idx_bits = std::countr_zero(num_sets_);
    tag_bits = 64 - idx_bits - ofs_bits;

    ofs_mask = (std::uint64_t{1} << ofs_bits) - 1;
    idx_mask = (std::uint64_t{1} << idx_bits) - 1;
    tag_mask = (std::uint64_t{1} << tag_bits) - 1;

    PLRU_bits.assign(num_sets_, std::uint64_t{0});

    if (prefetcher)
        pf_.emplace(*prefetcher);
}

std::uint32_t Cache::num_sets() const {
    return num_sets_;
}

AddressParts Cache::decompose(std::uint64_t addr) const {
    return {
        (addr >> (ofs_bits + idx_bits)) & tag_mask,
        (addr >> ofs_bits) & idx_mask,
        addr & ofs_mask
    };
}

void Cache::update_lru(Line& line, std::uint64_t set, std::uint64_t way) {

    if (cfg_.replacement == Replacement::LRU) {
        line.mru_timestamp = num_accesses;

    } else if (cfg_.replacement == Replacement::TreePLRU) {
        /* set each bit on the path away from the victim line */
        std::uint64_t bitmap_pos = way + cfg_.ways;
        std::uint64_t new_PLRU_bits = PLRU_bits.at(set);
        while (bitmap_pos > 1) {
            if (bitmap_pos % 2) { /* right child */
                bitmap_pos = bitmap_pos / 2;
                new_PLRU_bits  &= ~(std::uint64_t{1} << bitmap_pos);
            } else { /* left child */
                bitmap_pos = bitmap_pos / 2;
                new_PLRU_bits |= (std::uint64_t{1} << bitmap_pos);
            }
        }
        PLRU_bits.at(set) = new_PLRU_bits;
    }
}

std::uint64_t Cache::evict_line(std::uint64_t set) {
    std::uint64_t victim_way_ = victim_way(set);
    Line& line = line_vec[set * cfg_.ways + victim_way_];
    if (line.dirty)
        stats_.writebacks++;
    return victim_way_;
}

void Cache::insert_line(Line& line, std::uint64_t tag, bool dirty, bool demand) {
    line.tag    = tag;
    line.valid  = true;
    line.dirty  = dirty;
    line.uses   = demand;
}

bool Cache::access(std::uint64_t addr, AccessType type, std::uint64_t pc) {

    bool hit = false;
    AddressParts addr_parts = decompose(addr);
    std::uint64_t base_vec_idx = addr_parts.set * cfg_.ways;

    std::optional<std::uint64_t> hit_way;
    for (std::uint64_t way = 0; way < cfg_.ways; way++) {
        Line curr_line = line_vec[base_vec_idx + way];
        if (curr_line.tag == addr_parts.tag && curr_line.valid) {
            hit_way = way;
        }
    }

    if (hit_way) {
        Line& line = line_vec[base_vec_idx + *hit_way];
        update_lru(line, addr_parts.set, *hit_way);

        num_accesses++;

        if (type == AccessType::Write)
            line.dirty = true;

        if (!line.uses)
            stats_.useful_prefetches++;
        line.uses++;

        stats_.accesses++;
        stats_.hits++;

        hit = true;
    } else {
        std::uint64_t vic_way = evict_line(addr_parts.set);
        Line& line = line_vec[base_vec_idx + vic_way];

        update_lru(line, addr_parts.set, vic_way);

        insert_line(line, addr_parts.tag, type == AccessType::Write, true);
        num_accesses++;

        stats_.accesses++;
        stats_.misses++;
    }

    if (pf_) {
        std::vector<uint64_t> pref_addresses = pf_->observe(pc, addr);

        for (uint64_t degree = 0; degree < pref_addresses.size(); degree++) {
            uint64_t pref_addr = pref_addresses.at(degree);
            if (!contains(pref_addr)) {

                AddressParts pref_addr_parts = decompose(pref_addr);

                std::uint64_t vic_way = evict_line(pref_addr_parts.set);
                Line& line = line_vec[pref_addr_parts.set * cfg_.ways + vic_way];

                update_lru(line, pref_addr_parts.set, vic_way);
                insert_line(line, pref_addr_parts.tag, false, false);
                num_accesses++;

                stats_.prefetches_issued++;
            }
        }
    }
    return hit;
}

bool Cache::contains(std::uint64_t addr) const {
    AddressParts addr_parts = decompose(addr);
    std::uint64_t base_vec_idx = addr_parts.set * cfg_.ways;

    for (std::uint64_t way = 0; way < cfg_.ways; way++) {
        Line curr_line = line_vec[base_vec_idx + way];
        if (curr_line.tag == addr_parts.tag && curr_line.valid) {
            return true;
        }
    }
    return false;
}

std::uint32_t Cache::victim_way(std::uint64_t set) const {

    std::uint64_t victim_way    = 0;

    if (cfg_.replacement == Replacement::LRU) {

        std::uint64_t lru_timestamp = line_vec[set * cfg_.ways].mru_timestamp;
        for (std::uint64_t way = 0; way < cfg_.ways; way++) {
            const Line& line = line_vec[set * cfg_.ways + way];
            if (!line.valid)
                return way;
            if (line.mru_timestamp < lru_timestamp) {
                lru_timestamp = line.mru_timestamp;
                victim_way = way;
            }
        }
        assert(victim_way < cfg_.ways);
        return victim_way;

    } else if (cfg_.replacement == Replacement::TreePLRU) {

        for (std::uint64_t way = 0; way < cfg_.ways; way++) {
            const Line& line = line_vec[set * cfg_.ways + way];
            if (!line.valid)
                return way;
        }

        /* otherwise, traverse the PLRU tree */
        uint64_t bitmap_pos = 1;
        while (bitmap_pos < cfg_.ways) {
            if ((PLRU_bits[set] >> bitmap_pos) & 1) {
                /* traverse right */
                bitmap_pos = bitmap_pos*2+1;
            } else {
                /* traverse left */
                bitmap_pos = bitmap_pos*2;
            }
        }
        return bitmap_pos - cfg_.ways;
    }
    assert(0);
    return 0;
}

const CacheStats& Cache::stats() const {
    return stats_;
}
