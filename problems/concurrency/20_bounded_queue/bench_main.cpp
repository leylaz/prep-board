// False-sharing benchmark driver (not a test): 8 threads, 100M increments each.
//   cmake --build --preset release --target false_sharing_bench
//   ./build/release/problems/concurrency/20_bounded_queue/false_sharing_bench [threads] [iterations]
#include "bounded_queue.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>

int main(int argc, char** argv) {
    const unsigned threads = argc > 1 ? static_cast<unsigned>(std::stoul(argv[1])) : 8;
    const std::uint64_t iterations = argc > 2 ? std::stoull(argv[2]) : 100'000'000ull;
    try {
        const auto packed = run_false_sharing(false, threads, iterations);
        const auto padded = run_false_sharing(true, threads, iterations);
        std::printf("%u threads x %llu increments\n", threads, static_cast<unsigned long long>(iterations));
        std::printf("  packed counters:      %8.3f s  (total %llu)\n", packed.seconds,
                    static_cast<unsigned long long>(packed.total));
        std::printf("  alignas(64) counters: %8.3f s  (total %llu)\n", padded.seconds,
                    static_cast<unsigned long long>(padded.total));
        std::printf("  packed / padded:      %8.2fx\n", padded.seconds > 0 ? packed.seconds / padded.seconds : 0.0);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
