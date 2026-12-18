#pragma once

#include <optional>
#include "school_timetable/model/problem.hpp"

namespace school_timetable::construction {

// Applies only to newly created groups, never to student-potential scoring.
struct RebuildScope {
    std::optional<TeacherId> teacher;
    std::optional<CourseId> course;
    std::optional<int> touching_day;
    std::optional<int> excluded_day;

    void validate(const ProblemInstance& problem) const;
    bool includes(const GreedyCandidate& candidate) const;
};
}  // namespace school_timetable::construction
