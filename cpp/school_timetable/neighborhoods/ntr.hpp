#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

// Rebuild one teacher on pairs containing day.
std::optional<Solution> ntr(const ProblemInstance& problem, const Solution& source,
                             TeacherId teacher, int day);
}  // namespace school_timetable
