#pragma once

#include <random>

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

struct ShakeResult {
    std::size_t removed_groups{};
    std::string status;
    std::size_t removed_students{};
};

// Remove ceil(rate * |S|) groups by potential roulette. Recompute the weights
// after each removal. The caller passes the resulting partial timetable to VND.
Solution shake(const ProblemInstance& problem, const Solution& solution, double removal_rate,
               std::mt19937_64& random, ShakeResult* result = nullptr, double theta = 1.0);
}  // namespace school_timetable
