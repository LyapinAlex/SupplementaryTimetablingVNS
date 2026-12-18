#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

// Move the day off to day and rebuild this teacher over the remaining week.
std::optional<Solution> ntd(const ProblemInstance& problem, const Solution& source,
                             TeacherId teacher, int day);
}  // namespace school_timetable
