#pragma once

#include "school_timetable/metaheuristics/potential.hpp"
#include "school_timetable/metaheuristics/detail/potential_context.hpp"

namespace school_timetable::search_detail {

// Caches belong to the concrete values being compared. Owners reset them after
// any mutation (including management), and move them with accepted solutions.
inline bool is_better(const PotentialContext& context, const Solution& candidate, std::optional<double>& candidate_potential,
                      const Solution& current, std::optional<double>& current_potential) {
    if (candidate.objective() > current.objective() + 1e-9) return true;
    if (current.objective() > candidate.objective() + 1e-9) return false;
    if (!candidate_potential) candidate_potential = context.solution_potential(candidate);
    if (!current_potential) current_potential = context.solution_potential(current);
    return *candidate_potential > *current_potential;
}

}  // namespace school_timetable::search_detail
