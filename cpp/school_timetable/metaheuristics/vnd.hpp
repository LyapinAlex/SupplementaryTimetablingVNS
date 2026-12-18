#pragma once

#include "school_timetable/model/solution.hpp"
#include "school_timetable/diagnostics/trace.hpp"

namespace school_timetable {

// One final line per invocation reports per-type pass statistics and input/output
// objective and potential, independently of the optional profiling trace.
Solution vnd(const ProblemInstance& problem, const Solution& initial_solution, VndTrace* trace = nullptr);
}  // namespace school_timetable
