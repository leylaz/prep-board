#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Store queue entry. A smaller age means older in program order.
struct StoreEntry {
    std::uint64_t age;
    std::uint64_t addr;
    std::uint32_t size;  // bytes: 1, 2, 4, 8 or 16
    bool data_valid;     // false while the store data is still being produced
};

struct LoadOp {
    std::uint64_t age;
    std::uint64_t addr;
    std::uint32_t size;  // bytes: 1, 2, 4, 8 or 16
};

enum class ForwardKind {
    NoMatch,         // no older store overlaps, so read the cache
    FullForward,     // the youngest older overlapping store covers every load byte and has its data
    PartialOverlap,  // the youngest older overlapping store covers only some load bytes: stall or replay
    DataNotReady,    // it covers every load byte, but data_valid is false: wait for the data
};

struct ForwardResult {
    ForwardKind kind = ForwardKind::NoMatch;
    // Position in the input vector of the store that decided the result (empty for NoMatch).
    std::optional<std::size_t> store_index;
    bool operator==(const ForwardResult&) const = default;
};

// Finds the youngest store that is older than the load and overlaps any of its
// bytes, then classifies the result. Entries may arrive in any order.
ForwardResult search_store_queue(const std::vector<StoreEntry>& stores, const LoadOp& load);
