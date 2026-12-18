#pragma once

#include "school_timetable/metaheuristics/detail/potential_context.hpp"
#include "school_timetable/metaheuristics/vnd.hpp"
#include "school_timetable/metaheuristics/shake.hpp"
#include "school_timetable/metaheuristics/options.hpp"
#include "school_timetable/diagnostics/rdg_trace.hpp"

namespace school_timetable::search_detail {

Solution vnd_with_potential(const ProblemInstance&, const Solution&, VndTrace*, const PotentialContext&,
    std::optional<double>* final_potential = nullptr, bool collect_diagnostics = true, bool print_summary = true);
Solution shake_with_potential(const ProblemInstance&, const Solution&, double rate, std::mt19937_64&,
    ShakeResult*, const PotentialContext&, double theta, std::vector<diagnostics::RdgRemovalTrace>* = nullptr);
Solution vns_with_rdg_trace(const ProblemInstance&, const Solution&, const SolverOptions&,
    SearchResult*, std::vector<diagnostics::RdgIterationTrace>*);
}  // namespace school_timetable::search_detail
