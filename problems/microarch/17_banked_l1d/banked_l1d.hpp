#pragma once

#include <cstdint>
#include <vector>

// A 48 KiB, 12-way set-associative L1D with 64 B lines: 48 KiB / (12 × 64 B) = 64 sets.
// The data array is split into 8 banks. Each bank can read one line per cycle.
struct L1dGeometry {
    static constexpr std::uint32_t kSizeBytes = 48 * 1024;
    static constexpr std::uint32_t kWays = 12;
    static constexpr std::uint32_t kLineBytes = 64;
    static constexpr std::uint32_t kSets = kSizeBytes / (kWays * kLineBytes);  // 64
    static constexpr std::uint32_t kBanks = 8;
};

enum class BankHash {
    kPlain,  // bank = addr[8:6]: consecutive lines go to consecutive banks
    kXor,    // bank = addr[8:6] ^ addr[11:9] ^ addr[14:12]
};

// Set index: addr[11:6].
std::uint32_t set_of(std::uint64_t addr);

// Bank index in [0, 8) under the given hash.
std::uint32_t bank_of(std::uint64_t addr, BankHash hash);

struct BankConfig {
    BankHash hash = BankHash::kPlain;
    // Two loads to the same line in the same cycle: if true, the bank reads the line once
    // and both loads complete. If false, the second load conflicts like any other.
    // Pick the default you would build and justify it in the README.
    bool same_line_merges = true;
    unsigned load_ports = 3;  // loads that can access the L1D per cycle
};

// One cycle of bank arbitration. `addrs` holds at most load_ports loads, oldest first.
// Grant loads in age order: a load is granted if its bank is still free this cycle, or,
// when same_line_merges is set, if its bank was granted to a load of the same line.
// Returns one flag per load, true if it completes this cycle.
// Throws std::invalid_argument if addrs.size() > load_ports.
std::vector<bool> arbitrate(const std::vector<std::uint64_t>& addrs, const BankConfig& config);

struct BankStats {
    std::uint64_t loads = 0;          // loads completed (all of the stream)
    std::uint64_t cycles = 0;         // cycles until the last load completed
    std::uint64_t conflicts = 0;      // load-cycles lost: one per load per cycle it was refused
    std::uint64_t delayed_loads = 0;  // loads refused at least once

    // Fraction of loads delayed by at least one bank conflict.
    double conflict_rate() const { return loads ? static_cast<double>(delayed_loads) / loads : 0.0; }
    double loads_per_cycle() const { return cycles ? static_cast<double>(loads) / cycles : 0.0; }
};

// Feed `stream` (load addresses in program order) through the banks. Each cycle the
// load_ports slots are filled oldest first: loads refused last cycle keep their slots,
// and new loads from the stream fill the rest. Then arbitrate() decides who completes.
// An empty stream gives all-zero stats.
BankStats simulate_banks(const std::vector<std::uint64_t>& stream, const BankConfig& config);
