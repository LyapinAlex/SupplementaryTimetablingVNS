#pragma once

#include "school_timetable/model/solution.hpp"
#include "school_timetable/construction/rebuild_scope.hpp"

namespace school_timetable::neighborhood_detail {

// Delete groups matching the teacher/course/day filter on a copy. For NTD,
// close that day and allow all other days in GFP. Never change the source.
std::optional<Solution> destroy_and_rebuild(const ProblemInstance& problem, const Solution& source,
                                            construction::RebuildScope scope,
                                            bool change_day_off = false);
}  // namespace school_timetable::neighborhood_detail
