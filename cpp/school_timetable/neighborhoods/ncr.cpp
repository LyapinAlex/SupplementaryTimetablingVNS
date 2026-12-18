#include "school_timetable/neighborhoods/ncr.hpp"
#include "school_timetable/neighborhoods/detail/rebuild.hpp"

namespace school_timetable {

std::optional<Solution> ncr(const ProblemInstance& problem, const Solution& source,
                             CourseId course, int day) {
    construction::RebuildScope scope;
    scope.course = course;
    scope.touching_day = day;
    return neighborhood_detail::destroy_and_rebuild(problem, source, scope);
}
}  // namespace school_timetable
