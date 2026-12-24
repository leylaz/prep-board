#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <cmath>

// ---------------------------------------------------------------------------
// Configuration and results
// ---------------------------------------------------------------------------

enum class Replacement {
    LRU,       // true LRU within each set
    TreePLRU,  // binary-tree pseudo-LRU, requires power-of-two ways
};

enum class AccessType { Read, Write };

struct CacheConfig {
    std::uint64_t size_bytes = 0;  // total data capacity
    std::uint32_t ways = 0;        // associativity
    std::uint32_t line_bytes = 0;  // power of two
    Replacement replacement = Replacement::LRU;
};

struct AddressParts {
    std::uint64_t tag = 0;
    std::uint64_t set = 0;
    std::uint64_t offset = 0;
    bool operator==(const AddressParts&) const = default;
};

struct CacheStats {
    std::uint64_t accesses = 0;           // demand accesses only (reads + writes)
    std::uint64_t hits = 0;               // demand hits, prefetched lines included
    std::uint64_t misses = 0;             // demand misses
    std::uint64_t writebacks = 0;         // dirty lines evicted (by demand or prefetch fills)
    std::uint64_t prefetches_issued = 0;  // prefetches that missed in the cache and were filled
    std::uint64_t useful_prefetches = 0;  // prefetched lines later hit by a demand access
};

// ---------------------------------------------------------------------------
// Stride prefetcher
// ---------------------------------------------------------------------------

struct PrefetcherConfig {
    std::uint32_t table_entries = 64;        // per-PC entries
    std::uint32_t degree = 4;                // prefetches per trigger
    std::uint32_t confidence_threshold = 2;  // confidence needed before issuing
    std::uint32_t confidence_max = 3;        // saturating counter ceiling
};

// Per-PC stride prefetcher. Trained on every demand access.
// Contract (what the tests check):
//   1. A PC that repeats the same nonzero stride s starts issuing prefetches
//      within a few accesses. Once it issues, observe(pc, a) returns
//      {a + s, a + 2s, ..., a + degree*s} (byte addresses, in that order).
//   2. A PC whose deltas keep changing issues nothing.
//   3. Different PCs train independently.
class StridePrefetcher {
public:
    explicit StridePrefetcher(const PrefetcherConfig& cfg);

    // Train on one demand access and return the byte addresses to prefetch (possibly empty).
    std::vector<std::uint64_t> observe(std::uint64_t pc, std::uint64_t addr);

    AddressParts decompose(std::uint64_t addr) const;

private:
    // TODO: your data members.
    PrefetcherConfig cfg_;

    struct PrefetcherEntry {
        std::uint64_t tag       = 0;
        std::uint64_t prev_addr = 0;
        std::int64_t  stride    = 0;
        std::uint32_t conf      = 0;
        bool valid              = false;
        bool valid_stride       = false;
    };

    std::uint64_t tag_bits;
    std::uint64_t idx_bits;

    std::uint64_t tag_mask;
    std::uint64_t idx_mask;

    std::vector<PrefetcherEntry> pref_entries;

    static constexpr std::uint64_t pc_shift = 6;
};

// ---------------------------------------------------------------------------
// Set-associative cache, write-back + write-allocate
// ---------------------------------------------------------------------------
//
// Conventions (what the tests check):
//   - Misses fill the lowest-numbered invalid way before evicting anything.
//   - A write marks the line dirty (on a hit or after allocating on a miss).
//   - Evicting a dirty line counts one writeback.
//   - Tree-PLRU: one bit per internal node. Bit 0 means the victim is in the
//     left (lower-numbered) half, bit 1 means the right half. All bits start
//     at 0. A touch (hit or fill) sets every bit on the path to point away
//     from the touched way.
//   - With a prefetcher, each demand access trains it after the access is
//     handled. A prefetch fill of a line already present is dropped and is
//     not counted as issued. The first demand hit on a prefetched line counts
//     as one useful prefetch.
class Cache {
private:
    struct Line {
        std::uint64_t tag;
        std::uint64_t mru_timestamp;
        bool          valid  = 0;
        bool          dirty  = 0;
        std::uint64_t uses   = 0;
    };

public:
    // Throws std::invalid_argument for an impossible geometry, e.g. sizes that
    // are not powers of two or TreePLRU with non-power-of-two ways.
    explicit Cache(const CacheConfig& cfg,
                   std::optional<PrefetcherConfig> prefetcher = std::nullopt);

    std::uint32_t num_sets() const;
    AddressParts decompose(std::uint64_t addr) const;

    void update_lru(Line& line, std::uint64_t set, std::uint64_t way);

    std::uint64_t evict_line(std::uint64_t set);

    void insert_line(Line& line, std::uint64_t tag, bool dirty, bool demand);

    // Demand access. Returns true on a hit.
    bool access(std::uint64_t addr, AccessType type, std::uint64_t pc = 0);

    // True if the line holding addr is currently valid in the cache.
    bool contains(std::uint64_t addr) const;

    // Way that the next miss in this set would fill (invalid way or victim).
    std::uint32_t victim_way(std::uint64_t set) const;

    const CacheStats& stats() const;

private:
    std::optional<StridePrefetcher> pf_;

    CacheConfig cfg_;

    std::vector<Line> line_vec;
    std::vector<uint64_t> PLRU_bits;

    CacheStats stats_;

    std::uint64_t num_sets_;
    std::uint64_t tag_bits;
    std::uint64_t idx_bits;
    std::uint64_t ofs_bits;

    std::uint64_t tag_mask;
    std::uint64_t idx_mask;
    std::uint64_t ofs_mask;

    std::uint64_t num_accesses = 0;

};
