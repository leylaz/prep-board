#include "banked_l1d.hpp"

#include <stdexcept>

std::uint32_t set_of(std::uint64_t /*addr*/) {
    throw std::logic_error("not implemented");
}

std::uint32_t bank_of(std::uint64_t /*addr*/, BankHash /*hash*/) {
    throw std::logic_error("not implemented");
}

std::vector<bool> arbitrate(const std::vector<std::uint64_t>& /*addrs*/, const BankConfig& /*config*/) {
    throw std::logic_error("not implemented");
}

BankStats simulate_banks(const std::vector<std::uint64_t>& /*stream*/, const BankConfig& /*config*/) {
    throw std::logic_error("not implemented");
}
