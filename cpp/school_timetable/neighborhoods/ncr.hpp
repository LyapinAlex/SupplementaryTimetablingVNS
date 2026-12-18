#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

// Rebuild one course on pairs containing day.
std::optional<Solution> ncr(const ProblemInstance& problem, const Solution& source,
                             CourseId course, int day);
}  // namespace school_timetable
