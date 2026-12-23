#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

// ---- Atomics: one operation per function, so the assembly is easy to read ------
// Each body is one line. The exercise is reading what the compiler emits for it
// (see the README table), not the C++.

// x.load(std::memory_order_relaxed)
std::uint64_t load_relaxed(const std::atomic<std::uint64_t>& x);

// x.load(std::memory_order_acquire)
std::uint64_t load_acquire(const std::atomic<std::uint64_t>& x);

// x.store(v, std::memory_order_release)
void store_release(std::atomic<std::uint64_t>& x, std::uint64_t v);

// x.store(v, std::memory_order_seq_cst)
void store_seq_cst(std::atomic<std::uint64_t>& x, std::uint64_t v);

// x.fetch_add(v, std::memory_order_seq_cst), returns the old value
std::uint64_t fetch_add_seq_cst(std::atomic<std::uint64_t>& x, std::uint64_t v);

// x.compare_exchange_strong(expected, desired, std::memory_order_seq_cst).
// Returns true on success. On failure, `expected` is updated to the current value.
bool cas_strong_seq_cst(std::atomic<std::uint64_t>& x, std::uint64_t& expected, std::uint64_t desired);

// std::atomic_thread_fence(std::memory_order_seq_cst)
void fence_seq_cst();

// ---- Float sum ------------------------------------------------------------------

// Plain loop, left to right.
float sum_f32_scalar(const float* a, std::size_t n);

// NEON intrinsics (<arm_neon.h>) on AArch64: several float32x4_t accumulators,
// vaddvq_f32 to reduce, and a scalar loop for the n % 4 tail.
// On builds without NEON (#if !defined(__ARM_NEON)), it calls sum_f32_scalar.
float sum_f32_neon(const float* a, std::size_t n);

// True if sum_f32_neon was compiled with NEON intrinsics in this build.
bool have_neon();
