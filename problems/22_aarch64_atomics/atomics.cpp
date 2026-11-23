#include "atomics.hpp"

#include <stdexcept>

#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

// ---- Atomics ----------------------------------------------------------------

std::uint64_t load_relaxed(const std::atomic<std::uint64_t>& /*x*/) {
    throw std::logic_error("not implemented");
}

std::uint64_t load_acquire(const std::atomic<std::uint64_t>& /*x*/) {
    throw std::logic_error("not implemented");
}

void store_release(std::atomic<std::uint64_t>& /*x*/, std::uint64_t /*v*/) {
    throw std::logic_error("not implemented");
}

void store_seq_cst(std::atomic<std::uint64_t>& /*x*/, std::uint64_t /*v*/) {
    throw std::logic_error("not implemented");
}

std::uint64_t fetch_add_seq_cst(std::atomic<std::uint64_t>& /*x*/, std::uint64_t /*v*/) {
    throw std::logic_error("not implemented");
}

bool cas_strong_seq_cst(std::atomic<std::uint64_t>& /*x*/, std::uint64_t& /*expected*/, std::uint64_t /*desired*/) {
    throw std::logic_error("not implemented");
}

void fence_seq_cst() {
    throw std::logic_error("not implemented");
}

// ---- Float sum --------------------------------------------------------------

float sum_f32_scalar(const float* /*a*/, std::size_t /*n*/) {
    throw std::logic_error("not implemented");
}

float sum_f32_neon(const float* /*a*/, std::size_t /*n*/) {
#if defined(__ARM_NEON)
    // TODO: NEON version.
    throw std::logic_error("not implemented");
#else
    // TODO: fall back to sum_f32_scalar.
    throw std::logic_error("not implemented");
#endif
}

bool have_neon() {
#if defined(__ARM_NEON)
    return true;
#else
    return false;
#endif
}
