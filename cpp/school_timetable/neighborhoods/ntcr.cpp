#include "school_timetable/neighborhoods/ntcr.hpp"
#include "school_timetable/neighborhoods/detail/rebuild.hpp"

namespace school_timetable {

std::optional<Solution> ntcr(const ProblemInstance& problem, const Solution& source,
                              TeacherId teacher, CourseId course) {
    construction::RebuildScope scope;
    scope.teacher = teacher;
    scope.course = course;
    return neighborhood_detail::destroy_and_rebuild(problem, source, scope);
}
}  // namespace school_timetable
