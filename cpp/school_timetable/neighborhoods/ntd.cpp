#include "school_timetable/neighborhoods/ntd.hpp"
#include "school_timetable/neighborhoods/detail/rebuild.hpp"

namespace school_timetable {

std::optional<Solution> ntd(const ProblemInstance& problem, const Solution& source,
                             TeacherId teacher, int day) {
    construction::RebuildScope scope;
    scope.teacher = teacher;
    scope.touching_day = day;
    return neighborhood_detail::destroy_and_rebuild(problem, source, scope, true);
}
}  // namespace school_timetable
