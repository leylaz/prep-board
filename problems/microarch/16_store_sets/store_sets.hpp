#pragma once

// Store-set memory dependence predictor (Chrysos and Emer, "Memory Dependence Prediction
// using Store Sets", ISCA 1998).

#include <cstdint>
#include <optional>
#include <vector>

// ---- Predictor --------------------------------------------------------------

// Conventions (what the tests check):
//   - SSIT: kSsitEntries entries indexed by (pc >> 2) % kSsitEntries, each either invalid
//     or holding a store set ID (SSID) in [0, kLfstEntries). Every entry starts invalid.
//   - LFST: kLfstEntries entries indexed by SSID, each either invalid or holding the
//     sequence number of the last fetched (dispatched) store of that set that has not
//     issued yet. Every entry starts invalid.
//   - New SSIDs come from a counter that starts at 0 and wraps at kLfstEntries.
//   - Merge rules on violation(load_pc, store_pc):
//       1. Neither has an SSID: allocate a new SSID and give it to both.
//       2. Only the load has one: the store joins the load's set.
//       3. Only the store has one: the load joins the store's set.
//       4. Both have one and they differ: the larger SSID's instruction moves to the
//          smaller SSID (the smaller one "wins"). Only that one SSIT entry changes.
//       5. Both have the same SSID: nothing changes.
class StoreSetPredictor {
public:
    static constexpr unsigned kSsitEntries = 4096;
    static constexpr unsigned kLfstEntries = 128;

    StoreSetPredictor();

    // A load is dispatched. If its PC has an SSID and that set's LFST entry is valid,
    // return the store sequence number the load must wait for, otherwise nullopt.
    std::optional<std::uint64_t> dispatch_load(std::uint64_t pc) const;

    // A store is dispatched. If its PC has an SSID: return the set's previous unissued
    // store (stores in one set issue in order), or nullopt if there is none, and then
    // make this store the set's last fetched store. Without an SSID, return nullopt.
    std::optional<std::uint64_t> dispatch_store(std::uint64_t pc, std::uint64_t seq);

    // A store issued. If its set's LFST entry still names this store, invalidate it.
    void store_issued(std::uint64_t pc, std::uint64_t seq);

    // A load issued before an older store to the same address. Apply the merge rules.
    void violation(std::uint64_t load_pc, std::uint64_t store_pc);

    // Invalidate every SSIT entry (the paper clears the SSIT periodically).
    void clear_ssit();

    // ---- Introspection, for tests ----
    std::optional<std::uint32_t> ssid(std::uint64_t pc) const;
    std::optional<std::uint64_t> lfst(std::uint32_t ssid) const;

private:
    // TODO: your data members.
};

// ---- Trace-driven model -----------------------------------------------------

struct MemOp {
    std::uint64_t pc;
    bool is_store;
    std::uint64_t addr;  // 8-byte accesses: two ops alias iff their addresses are equal
    std::uint64_t seq;   // program order, strictly increasing; also the dispatch time
};

struct StoreSetStats {
    std::uint64_t loads = 0;
    std::uint64_t violations = 0;         // the load issued before its producing store
    std::uint64_t false_dependences = 0;  // the load waited for a store it did not alias
    std::uint64_t correct_waits = 0;      // the load waited for the store it aliased
    std::uint64_t correct_no_waits = 0;   // the load did not wait and needed nothing
    std::uint64_t correct() const { return correct_waits + correct_no_waits; }
};

// Timing model (one op per sequence number, time measured in sequence numbers):
//   1. Op `seq` dispatches at time seq.
//   2. A store issues at max(seq + store_issue_delay, issue time of the store that
//      dispatch_store told it to follow). Its address is unknown until then.
//   3. A load issues at the issue time of the store that dispatch_load named, or at its
//      own seq if none was named.
//   4. Before dispatching the op at time t, every store with issue time <= t issues, in
//      order of (issue time, seq). For each, call store_issued(), then violation() for
//      every load it caught (training happens when the violation is detected).
//   5. A load's producer is the youngest older store with the same address. The load is
//      a violation if the producer issues after the load does. Otherwise, if it waited
//      for a store, that wait is correct when that store is the producer and a false
//      dependence when it is not. A load that did not wait and is not a violation is a
//      correct no-wait.
//   6. Re-execution after a violation is not modelled. Stores still in flight at the end
//      of the trace issue in the same order, so their training is not lost.
// Throws std::invalid_argument if seq is not strictly increasing.
StoreSetStats simulate_store_sets(const std::vector<MemOp>& ops, unsigned store_issue_delay = 10);
