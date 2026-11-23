#pragma once

#include <cstdint>
#include <vector>

// Conventions (what the tests check):
//   - 2-bit saturating counters: 0 = strongly not-taken, 1 = weakly not-taken,
//     2 = weakly taken, 3 = strongly taken. Predict taken iff counter >= 2.
//   - Every counter starts at 1 (weakly not-taken).
//   - PCs are 4-byte aligned (AArch64), so drop the low 2 bits before indexing.
//   - Global history: newest outcome in bit 0, 1 = taken, starts at 0.
//     Gshare indexes with the history from before the branch, then shifts the outcome in.

struct BranchRecord {
    std::uint64_t pc;
    bool taken;
};

class Predictor {
public:
    virtual ~Predictor() = default;
    virtual bool predict(std::uint64_t pc) const = 0;
    // Train on the resolved outcome of the branch at pc.
    virtual void update(std::uint64_t pc, bool taken) = 0;
};

// Table of 2^index_bits 2-bit counters indexed by PC.
class Bimodal : public Predictor {
public:
    explicit Bimodal(unsigned index_bits);
    bool predict(std::uint64_t pc) const override;
    void update(std::uint64_t pc, bool taken) override;
    // Raw counter value for pc (0..3), for tests.
    std::uint8_t counter(std::uint64_t pc) const;

private:
    // TODO: your data members.
};

// 2^index_bits counters indexed by PC XOR global history (history_bits <= index_bits).
class Gshare : public Predictor {
public:
    Gshare(unsigned index_bits, unsigned history_bits);
    bool predict(std::uint64_t pc) const override;
    void update(std::uint64_t pc, bool taken) override;

private:
    // TODO: your data members.
};

// Extension: a 2-table TAGE-like predictor.
//   - Base: bimodal table with 2^base_index_bits counters.
//   - One tagged table with 2^tagged_index_bits entries, each holding a tag of
//     tag_bits bits, a prediction counter and a usefulness bit. It is indexed and
//     tagged with hashes of the PC and history_bits of global history.
// Predict with the tagged entry on a tag hit, otherwise with the base table.
// The allocation and usefulness policy is yours to choose.
class TageLite : public Predictor {
public:
    TageLite(unsigned base_index_bits, unsigned tagged_index_bits, unsigned tag_bits,
             unsigned history_bits);
    bool predict(std::uint64_t pc) const override;
    void update(std::uint64_t pc, bool taken) override;

private:
    // TODO: your data members.
};

struct SimResult {
    std::uint64_t branches = 0;
    std::uint64_t mispredictions = 0;
};

// For each record: predict, compare with the outcome, then update.
SimResult simulate(Predictor& predictor, const std::vector<BranchRecord>& trace);

// Mispredictions per 1000 instructions. Throws std::invalid_argument if instructions == 0.
double mpki(std::uint64_t mispredictions, std::uint64_t instructions);
