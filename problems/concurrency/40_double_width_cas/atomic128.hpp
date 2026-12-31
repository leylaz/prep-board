#pragma once

// A 16-byte atomic with one operation, a double-width CAS. Nothing to implement here.
//
// On x86-64 this is lock cmpxchg16b. std::atomic of a 16-byte struct also works, but GCC
// sends it through a call into libatomic and reports is_lock_free() == false.

#include <cstdint>
#include <cstring>

// The compiler would let a plain copy of a 16-byte struct tear, so all access to the shared
// one goes through Atomic128.
struct alignas(16) Pair128 {
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
    friend bool operator==(const Pair128&, const Pair128&) = default;
};

class Atomic128 {
public:
    Atomic128() = default;
    Atomic128(const Atomic128&) = delete;
    Atomic128& operator=(const Atomic128&) = delete;

    // If the current value equals expected, stores desired and returns true. Otherwise puts
    // the current value into expected and returns false. Sequentially consistent.
    bool compare_exchange(Pair128& expected, Pair128 desired) {
        const Raw want = ToRaw(expected);
#if defined(__x86_64__)
        const Raw seen = __sync_val_compare_and_swap(&raw_, want, ToRaw(desired));
#else
        Raw seen = want;
        __atomic_compare_exchange_n(&raw_, &seen, ToRaw(desired), false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
#endif
        if (seen == want) return true;
        std::memcpy(static_cast<void*>(&expected), &seen, sizeof expected);
        return false;
    }

    // An untorn 16-byte load, done with a CAS that changes nothing. See the README for what
    // that costs.
    Pair128 load() {
        Pair128 p;
        compare_exchange(p, p);
        return p;
    }

private:
    __extension__ typedef unsigned __int128 Raw;
    static Raw ToRaw(const Pair128& p) {
        Raw r;
        std::memcpy(&r, &p, sizeof r);
        return r;
    }
    alignas(16) Raw raw_ = 0;
};
