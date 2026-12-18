#include "school_timetable/construction/rebuild_scope.hpp"

#include <stdexcept>

namespace school_timetable::construction {
void RebuildScope::validate(const ProblemInstance& p) const {
    const auto valid_day = [&](int day) { return day >= 0 && day < p.days; };
    if ((teacher && *teacher >= static_cast<TeacherId>(p.teacher_count)) ||
        (course && *course >= p.courses.size()) ||
        (touching_day && !valid_day(*touching_day)) ||
        (excluded_day && !valid_day(*excluded_day))) {
        throw std::invalid_argument("invalid rebuild scope");
    }
}

bool RebuildScope::includes(const GreedyCandidate& candidate) const {
    const auto& [first, second] = candidate.lessons;
    return (!course || *course == candidate.course) &&
           (!touching_day || *touching_day == first.day || *touching_day == second.day) &&
           excluded_day != first.day && excluded_day != second.day;
}
}  // namespace school_timetable::construction
