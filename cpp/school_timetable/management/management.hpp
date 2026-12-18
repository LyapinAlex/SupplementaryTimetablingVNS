#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

struct ManagementResult {
    // For Flow, optimal means the min-cost flow assignment survived cleanup
    // without any group closure.
    // It does not claim optimality for fixed group-creation penalties.
    // rejected_objective_decrease means the original solution was retained.
    bool optimal{};
    std::string status;
};

struct ManagementTrace {
    // Counters describe the attempted solve, including a rejected candidate.
    std::size_t students{};
    std::size_t groups{};
    std::size_t assignment_edges{};
    std::size_t flow_solves{};
    std::size_t removed_groups{};
    std::size_t released_students{};
    std::size_t dijkstra_runs{};
    std::size_t waiting_students{};
    std::int64_t total_cost{};
    std::int64_t assignment_cost{};
    double prepare_seconds{};
    double build_network_seconds{};
    double lower_bound_seconds{};  // Reduction of the bounded network to min-cost flow.
    double min_cost_flow_seconds{};
    double decode_apply_seconds{};
    double total_seconds{};
};

// Algorithm 2. Minimize assignment cost at maximum attendance, then release
// groups whose fixed penalty exceeds their size. A failed check retains source.
Solution management(const ProblemInstance& problem, const Solution& source,
                    ManagementResult* result = nullptr, ManagementTrace* trace = nullptr);
}  // namespace school_timetable
