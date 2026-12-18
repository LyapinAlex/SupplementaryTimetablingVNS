#pragma once

#include <cstddef>
#include <vector>

#include "school_timetable/model/types.hpp"

namespace school_timetable::diagnostics {

struct RdgGroupTrace {
    GroupId group_id{};
    CourseId course_id{};
    TeacherId teacher_id{};
    std::size_t students{};
    double potential{};
    double probability{};
};

// The remaining groups immediately before one successful removal. Their
// potentials and probabilities are the values used by the real roulette.
struct RdgRemovalTrace {
    std::size_t removal_step{};
    double theta{};
    GroupId selected_group_id{};
    std::vector<RdgGroupTrace> groups;
};

struct RdgIterationTrace {
    std::size_t iteration{};
    std::size_t level{};
    double objective_before{};
    std::vector<RdgRemovalTrace> removals;
};

}  // namespace school_timetable::diagnostics
