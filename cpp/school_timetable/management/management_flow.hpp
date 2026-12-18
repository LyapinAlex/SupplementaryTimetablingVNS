#pragma once

#include "school_timetable/management/management.hpp"
#include "school_timetable/management/min_cost_flow.hpp"

#include <map>
#include <optional>
#include <vector>

namespace school_timetable::management_detail {

struct ManagementAssignmentOption { StudentId student; GroupId group; Cost cost; };
struct ManagementGroupData {
    GroupId id;
    Capacity min_size;
    Capacity max_size;
    double penalty{};
    CourseId course{};
};
struct ManagementInput {
    std::vector<StudentId> students;
    std::vector<ManagementGroupData> groups;
    std::vector<ManagementAssignmentOption> assignment_options;
    std::map<StudentId, Cost> waiting_costs;

    Cost cost_with_waiting(Cost assignment_cost, const std::vector<StudentId>& waiting_students) const;
};

struct FlowManagementResult {
    bool feasible{};
    Cost total_cost{};
    Cost assignment_cost{};
    std::map<GroupId, std::vector<StudentId>> group_students;
    std::vector<StudentId> waiting_students;
    std::size_t removed_nonprofitable_groups{};
    std::size_t released_students{};
};

// Count resource-feasible lesson pairs with every source group still installed.
std::vector<double> management_student_potentials(const ProblemInstance& problem, const Solution& source);
// Costs are frozen before redistribution.
ManagementInput build_management_input(const ProblemInstance& problem, const Solution& source);
// One flow over all input groups with capacities [min_size,max_size], followed
// by removal only when group size is below its fixed penalty. Released students go to
// WAIT without a second solve. Costs describe the cleaned assignment, not raw flow.
// Each student's waiting cost must dominate all assignment costs.
FlowManagementResult solve_management(const ManagementInput& input, ManagementTrace* trace = nullptr);
// Transactional application: builds and validates a copy, never mutates source.
std::optional<Solution> apply_management_result(const ProblemInstance& problem, const Solution& source,
                                              const FlowManagementResult& result, std::string* reason);
}  // namespace school_timetable::management_detail
