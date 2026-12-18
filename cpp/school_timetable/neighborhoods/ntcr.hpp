#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

// Rebuild this teacher and course over the entire week.
std::optional<Solution> ntcr(const ProblemInstance& problem, const Solution& source,
                              TeacherId teacher, CourseId course);
}  // namespace school_timetable
