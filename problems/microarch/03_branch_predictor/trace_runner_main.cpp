// Trace runner driver (not a test). Runs the Day 1 configurations over a text trace:
//   bp_trace_runner <trace-file> <instruction-count>
// Example:
//   ./build/release/problems/microarch/03_branch_predictor/bp_trace_runner trace.txt 100000000
#include "branch_predictor.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <utility>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <trace-file> <instruction-count>\n", argv[0]);
        return 2;
    }
    try {
        std::ifstream in(argv[1]);
        if (!in) {
            std::fprintf(stderr, "cannot open %s\n", argv[1]);
            return 1;
        }
        const auto trace = read_trace(in);
        const std::uint64_t instructions = std::stoull(argv[2]);

        Bimodal bimodal(14);    // 2^14 2-bit counters = 4 KiB of state
        Gshare gshare(16, 16);  // 16 bits of global history XOR PC, 2^16 counters

        std::printf("%-22s %12s %12s %10s %8s\n", "predictor", "branches", "mispredicts", "accuracy", "MPKI");
        for (auto [name, p] : {std::pair<const char*, Predictor*>{"bimodal (2^14)", &bimodal},
                               std::pair<const char*, Predictor*>{"gshare (16-bit hist)", &gshare}}) {
            const TraceReport r = run_trace(*p, trace, instructions);
            std::printf("%-22s %12llu %12llu %9.4f%% %8.3f\n", name,
                        static_cast<unsigned long long>(r.branches),
                        static_cast<unsigned long long>(r.mispredictions), 100.0 * r.accuracy, r.mpki);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
