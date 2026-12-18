#include "school_timetable/neighborhoods/detail/rebuild.hpp"
#include "school_timetable/construction/formation.hpp"

namespace school_timetable::neighborhood_detail {

std::optional<Solution> destroy_and_rebuild(const ProblemInstance& problem, const Solution& source,
                                            construction::RebuildScope scope, bool change_day_off) {
    if ((scope.teacher && *scope.teacher >= static_cast<TeacherId>(problem.teacher_count)) ||
        (scope.course && *scope.course >= problem.courses.size()) ||
        (scope.touching_day && (*scope.touching_day < 0 || *scope.touching_day >= problem.days))) {
        return std::nullopt;
    }
    Solution partial = source;
    for (const auto& [id, group] : source.groups()) {
        if (scope.teacher && group.teacher != *scope.teacher) continue;
        if (scope.course && group.course != *scope.course) continue;
        if (scope.touching_day && group.first_lesson.day != *scope.touching_day &&
            group.second_lesson.day != *scope.touching_day) continue;
        if (!partial.remove_group(id)) return std::nullopt;
    }
    if (change_day_off) {
        const auto teacher = scope.teacher.value();
        const int day = scope.touching_day.value();
        if (source.day_off(teacher) == day) return std::nullopt;
        partial.set_day_off(teacher, day);
        scope.touching_day.reset();
    }
    if (scope.teacher && partial.day_off(*scope.teacher) >= 0)
        scope.excluded_day = partial.day_off(*scope.teacher);

    // GFP validates both the partial timetable and the rebuilt result.
    return formation_of_groups(problem, partial, nullptr, scope);
}
}  // namespace school_timetable::neighborhood_detail
