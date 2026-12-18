#pragma once

#include <array>
#include <vector>
#include "school_timetable/model/types.hpp"

namespace school_timetable { struct ProblemInstance; }

namespace school_timetable::construction {

using CandidateId = std::size_t;

struct GreedyCandidate {
    CourseId course{};
    std::array<DateTimeSlot, 2> lessons{};
    std::vector<StudentId> students;  // Sorted, unique, compatible with both starts.
};

struct GeneratedCandidates {
    // Vector positions are stable CandidateIds, ordered by course and lesson starts.
    std::vector<GreedyCandidate> candidates;
    std::vector<std::vector<CandidateId>> student_candidates;
};

// Keep only pairs with at least g_min compatible students from the original input.
// The immutable catalog describes the instance, independently of a partial solution.
GeneratedCandidates generate_greedy_candidates(const ProblemInstance& problem);

}  // namespace school_timetable::construction
