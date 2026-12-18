#pragma once

#include "school_timetable/model/solution.hpp"
#include "school_timetable/metaheuristics/options.hpp"
#include "school_timetable/diagnostics/trace.hpp"

namespace school_timetable {

// Run an initial VND, then RDG/VND attempts within one shared time budget.
// A zero budget preserves the input. Requested results retain solution metrics
// independently of the optional detailed trace; the input is never modified.
Solution vns(const ProblemInstance& problem, const Solution& initial_solution,
             const SolverOptions& options, SearchResult* result = nullptr);
}  // namespace school_timetable
