#pragma once

#include "school_timetable/model/solution.hpp"
#include "school_timetable/diagnostics/trace.hpp"
#include "school_timetable/construction/rebuild_scope.hpp"

namespace school_timetable {

// Algorithm 1. Extend a feasible timetable by GFP without modifying the input.
// Scope restricts only new groups. Invalid input throws.
Solution formation_of_groups(const ProblemInstance& problem, const Solution& initial_solution,
                             ConstructionTrace* trace = nullptr,
                             const construction::RebuildScope& scope = {});

}  // namespace school_timetable
