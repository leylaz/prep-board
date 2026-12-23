#include "branch_predictor.hpp"

#include <stdexcept>

// ---- Bimodal ----------------------------------------------------------------

Bimodal::Bimodal(unsigned /*index_bits*/) {
    throw std::logic_error("not implemented");
}

bool Bimodal::predict(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

void Bimodal::update(std::uint64_t /*pc*/, bool /*taken*/) {
    throw std::logic_error("not implemented");
}

std::uint8_t Bimodal::counter(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

// ---- Gshare -----------------------------------------------------------------

Gshare::Gshare(unsigned /*index_bits*/, unsigned /*history_bits*/) {
    throw std::logic_error("not implemented");
}

bool Gshare::predict(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

void Gshare::update(std::uint64_t /*pc*/, bool /*taken*/) {
    throw std::logic_error("not implemented");
}

// ---- TageLite (extension) ---------------------------------------------------

TageLite::TageLite(unsigned /*base_index_bits*/, unsigned /*tagged_index_bits*/,
                   unsigned /*tag_bits*/, unsigned /*history_bits*/) {
    throw std::logic_error("not implemented");
}

bool TageLite::predict(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

void TageLite::update(std::uint64_t /*pc*/, bool /*taken*/) {
    throw std::logic_error("not implemented");
}

// ---- Driver -----------------------------------------------------------------

SimResult simulate(Predictor& /*predictor*/, const std::vector<BranchRecord>& /*trace*/) {
    throw std::logic_error("not implemented");
}

double mpki(std::uint64_t /*mispredictions*/, std::uint64_t /*instructions*/) {
    throw std::logic_error("not implemented");
}

// ---- Trace runner -----------------------------------------------------------

std::vector<BranchRecord> read_trace(std::istream& /*in*/) {
    throw std::logic_error("not implemented");
}

TraceReport run_trace(Predictor& /*predictor*/, const std::vector<BranchRecord>& /*trace*/,
                      std::uint64_t /*instructions*/) {
    throw std::logic_error("not implemented");
}
