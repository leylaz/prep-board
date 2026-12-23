// Trace runner driver (not a test). Compares problem 03's gshare with TAGE:
//   tage_trace_runner <trace-file> <instruction-count>
// The trace format is problem 03's (see read_trace in branch_predictor.hpp).
#include "tage.hpp"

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

        Bimodal bimodal(14);
        Gshare gshare(16, 16);
        Tage tage;

        std::printf("%-22s %12s %12s %10s %8s\n", "predictor", "branches", "mispredicts", "accuracy", "MPKI");
        for (auto [name, p] : {std::pair<const char*, Predictor*>{"bimodal (2^14)", &bimodal},
                               std::pair<const char*, Predictor*>{"gshare (16-bit hist)", &gshare},
                               std::pair<const char*, Predictor*>{"TAGE (4 tables)", &tage}}) {
            const TraceReport r = run_trace(*p, trace, instructions);
            std::printf("%-22s %12llu %12llu %9.4f%% %8.3f\n", name,
                        static_cast<unsigned long long>(r.branches),
                        static_cast<unsigned long long>(r.mispredictions), 100.0 * r.accuracy, r.mpki);
        }
        std::printf("TAGE entries allocated: %llu, useful-counter aging steps: %llu\n",
                    static_cast<unsigned long long>(tage.allocations()),
                    static_cast<unsigned long long>(tage.useful_resets()));
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
