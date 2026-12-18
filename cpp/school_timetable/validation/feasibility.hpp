#pragma once

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

struct ValidationResult {
    std::vector<std::string> violations;
    bool feasible() const { return violations.empty(); }
};

ValidationResult validate_solution(const ProblemInstance& problem, const std::vector<Group>& groups);
ValidationResult validate_solution(const ProblemInstance& problem, const Solution& solution);
}  // namespace school_timetable
