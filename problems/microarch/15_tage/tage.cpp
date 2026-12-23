#include "tage.hpp"

#include <stdexcept>

// ---- FoldedHistory ----------------------------------------------------------

FoldedHistory::FoldedHistory(unsigned /*orig_len*/, unsigned /*comp_len*/) {
    throw std::logic_error("not implemented");
}

void FoldedHistory::update(bool /*newest*/, bool /*outgoing*/) {
    throw std::logic_error("not implemented");
}

std::uint32_t FoldedHistory::value() const {
    throw std::logic_error("not implemented");
}

unsigned FoldedHistory::orig_len() const {
    throw std::logic_error("not implemented");
}

unsigned FoldedHistory::comp_len() const {
    throw std::logic_error("not implemented");
}

// ---- Tage -------------------------------------------------------------------

Tage::Tage() {
    throw std::logic_error("not implemented");
}

bool Tage::predict(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

void Tage::update(std::uint64_t /*pc*/, bool /*taken*/) {
    throw std::logic_error("not implemented");
}

int Tage::provider(std::uint64_t /*pc*/) const {
    throw std::logic_error("not implemented");
}

std::uint64_t Tage::allocations() const {
    throw std::logic_error("not implemented");
}

std::uint64_t Tage::useful_sum() const {
    throw std::logic_error("not implemented");
}

void Tage::age_useful() {
    throw std::logic_error("not implemented");
}

std::uint64_t Tage::useful_resets() const {
    throw std::logic_error("not implemented");
}
