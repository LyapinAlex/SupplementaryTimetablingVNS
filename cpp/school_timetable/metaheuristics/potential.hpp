#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

// Count unordered pairs of non-adjacent lesson starts with room capacity and one
// common teacher. At least g_min students of the same course must be available
// for both starts, regardless of assignment. Existing resource usage is retained.
// An unknown student has zero potential.
double student_potential(const ProblemInstance& problem, const Solution& solution, StudentId student);

// Sum this group's student pair potentials as if only this group were removed.
// Its original pair is included: in a feasible solution the weight is at least
// the group's size. Other groups and days off retain their state.
// An unknown group has zero potential. The source solution is not modified.
double group_potential(const ProblemInstance& problem, const Solution& solution, GroupId group);

// Sum the pair potentials of students waiting for a group.
// Evaluation retains every group's resource usage.
double solution_potential(const ProblemInstance& problem, const Solution& solution);
}  // namespace school_timetable
