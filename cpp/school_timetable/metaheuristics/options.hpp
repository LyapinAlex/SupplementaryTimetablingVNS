#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

namespace school_timetable {

struct SolverOptions {
    double time_limit_seconds{300.0};
    std::uint64_t random_seed{};
    std::vector<double> shake_removal_rates{0.05, 0.075, 0.125, 0.20};
    bool collect_trace{};
    double theta_max{1.0};
    double theta_min{0.0};
    // Number of intermediate bisection points before theta_min.
    std::size_t theta_partitions{3};
    // Include VNS checkpoints and VND summaries, even without collect_trace.
    bool collect_diagnostics{true};
    bool print_vnd_summary{true};
};
}  // namespace school_timetable
