#include "school_timetable/management/management_flow.hpp"
#include "school_timetable/management/detail/checked_arithmetic.hpp"
#include "school_timetable/metaheuristics/detail/potential_context.hpp"
#include "school_timetable/validation/feasibility.hpp"
#include "school_timetable/diagnostics/timing.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace school_timetable::management_detail {
namespace {

Capacity student_count(std::size_t count) {
    if (count > static_cast<std::size_t>(std::numeric_limits<Capacity>::max()))
        throw std::overflow_error("management student count overflow");
    return static_cast<Capacity>(count);
}

void increment(std::size_t& value, std::size_t amount = 1) {
    if (amount > std::numeric_limits<std::size_t>::max() - value)
        throw std::overflow_error("management diagnostic counter overflow");
    value += amount;
}

Cost checked_flow_cost(long double cost) {
    // On MSVC long double is double: INT64_MAX rounds up to 2^63, so check
    // against that exclusive power-of-two bound before converting to integer.
    if (!std::isfinite(cost) || cost < 0 || cost >= std::ldexp(1.0L, 63))
        throw std::overflow_error("management flow cost overflow");
    return static_cast<Cost>(cost);
}

}  // namespace

std::vector<double> management_student_potentials(const ProblemInstance& problem, const Solution& source) {
    return search_detail::PotentialContext(problem).student_potentials(source);
}

Cost ManagementInput::cost_with_waiting(Cost assignment_cost, const std::vector<StudentId>& waiting_students) const {
    Cost total = assignment_cost;
    for (auto student : waiting_students) total = checked_add(total, waiting_costs.at(student));
    return total;
}

ManagementInput build_management_input(const ProblemInstance& problem, const Solution& source) {
    if (problem.g_min <= 0 || problem.g_max < problem.g_min)
        throw std::invalid_argument("invalid management group size limits");
    ManagementInput input;
    const auto potentials = management_student_potentials(problem, source);
    std::vector<Cost> student_costs;
    student_costs.reserve(potentials.size());
    for (StudentId j = 0; j < problem.students.size(); ++j) {
        input.students.push_back(j);
        student_costs.push_back(checked_flow_cost(potentials[j]));
    }
    std::vector<GroupId> group_ids;
    for (const auto& [id, group] : source.groups()) group_ids.push_back(id);
    std::sort(group_ids.begin(), group_ids.end());
    Cost maximum_cost = 0;
    for (auto id : group_ids) {
        const auto& group = source.groups().at(id);
        if (!std::isfinite(group.penalty)) throw std::invalid_argument("nonfinite group penalty");
        input.groups.push_back({id, problem.g_min, problem.g_max, group.penalty, group.course});
        const auto first = checked_add(checked_multiply(problem.slots_per_day, group.first_lesson.day), group.first_lesson.time);
        const auto second = checked_add(checked_multiply(problem.slots_per_day, group.second_lesson.day), group.second_lesson.time);
        if (first < 0 || second < 0 || first > std::numeric_limits<int>::max() || second > std::numeric_limits<int>::max())
            throw std::overflow_error("management lesson start index overflow");
        for (StudentId j : input.students) {
            const auto& student = problem.students[j];
            if (student.course != group.course || !student.availability.count(static_cast<int>(first)) ||
                !student.availability.count(static_cast<int>(second))) continue;
            const Cost cost = student_costs[j];
            input.assignment_options.push_back({j, id, cost});
            maximum_cost = std::max(maximum_cost, cost);
        }
    }
    // One extra waiting student must cost more than all assignment arcs used together.
    const Cost waiting_cost = checked_add(checked_multiply(maximum_cost, student_count(input.students.size())), 1);
    for (auto student : input.students) input.waiting_costs.emplace(student, waiting_cost);
    return input;
}

FlowManagementResult solve_management(const ManagementInput& input, ManagementTrace* trace) {
    const auto started = diagnostics::Clock::now();
    const auto max_nodes = static_cast<std::size_t>(std::numeric_limits<NodeId>::max() - 5);
    if (input.students.size() > max_nodes || input.groups.size() > max_nodes - input.students.size())
        throw std::overflow_error("management node count overflow");
    const Capacity count = student_count(input.students.size());
    const NodeId source = 0;
    NodeId next_node = 1;
    std::map<StudentId, NodeId> student_nodes;
    std::map<GroupId, NodeId> group_nodes;
    // Ordered maps make equal-cost solutions independent of DTO insertion order.
    for (auto id : input.students)
        if (!student_nodes.emplace(id, 0).second) throw std::invalid_argument("duplicate management student");
    std::map<GroupId, ManagementGroupData> groups;
    for (const auto& group : input.groups) {
        if (group.min_size <= 0 || group.max_size < group.min_size)
            throw std::invalid_argument("invalid management group bounds");
        if (!std::isfinite(group.penalty))
            throw std::invalid_argument("nonfinite management group penalty");
        if (!groups.emplace(group.id, group).second) throw std::invalid_argument("duplicate management group");
    }
    for (auto& [id, node] : student_nodes) node = next_node++;
    for (const auto& [id, group] : groups) group_nodes.emplace(id, next_node++);
    const NodeId wait = next_node++, sink = next_node++;
    LowerBoundNetwork network(next_node);
    std::map<std::pair<StudentId, GroupId>, Cost> options;
    Cost maximum_cost = 0;
    for (const auto& option : input.assignment_options) {
        if (!student_nodes.count(option.student) || !group_nodes.count(option.group) || option.cost < 0)
            throw std::invalid_argument("invalid management assignment option");
        if (!options.emplace(std::make_pair(option.student, option.group), option.cost).second)
            throw std::invalid_argument("duplicate management assignment option");
        maximum_cost = std::max(maximum_cost, option.cost);
    }
    const Cost minimum_waiting_cost = checked_add(checked_multiply(maximum_cost, count), 1);
    if (input.waiting_costs.size() != student_nodes.size())
        throw std::invalid_argument("management requires one waiting cost per student");
    for (const auto& [id, node] : student_nodes) network.add_edge(source, node, 0, 1, 0);
    struct AssignmentEdge { StudentId student; GroupId group; Cost cost; LowerBoundEdgeHandle handle; };
    std::vector<AssignmentEdge> assignment_edges;
    for (const auto& [ids, cost] : options) {
        const auto handle = network.add_edge(student_nodes.at(ids.first), group_nodes.at(ids.second), 0, 1, cost);
        assignment_edges.push_back({ids.first, ids.second, cost, handle});
    }
    std::vector<std::pair<StudentId, LowerBoundEdgeHandle>> waiting_edges;
    for (const auto& [id, node] : student_nodes) {
        const auto cost = input.waiting_costs.find(id);
        if (cost == input.waiting_costs.end() || cost->second < minimum_waiting_cost)
            throw std::invalid_argument("student waiting cost must dominate assignment costs");
        waiting_edges.push_back({id, network.add_edge(node, wait, 0, 1, cost->second)});
    }
    // Retaining every existing group makes the input assignment feasible.
    // Fixed penalties then let maximum attendance preserve the main objective.
    for (const auto& [id, group] : groups)
        network.add_edge(group_nodes.at(id), sink, group.min_size, group.max_size, 0);
    network.add_edge(wait, sink, 0, count, 0);
    if (trace) trace->build_network_seconds += diagnostics::elapsed_seconds(started);
    if (trace) increment(trace->flow_solves);
    const auto solved = network.solve(source, sink, count);
    if (trace) {
        increment(trace->dijkstra_runs, solved.dijkstra_runs);
        trace->lower_bound_seconds += solved.transformation_seconds;
        trace->min_cost_flow_seconds += solved.min_cost_flow_seconds;
    }
    if (!solved.feasible) return {};
    const auto decode_started = diagnostics::Clock::now();
    FlowManagementResult result;
    result.feasible = true;
    for (const auto& [id, group] : groups) result.group_students.emplace(id, std::vector<StudentId>{});
    for (const auto& edge : assignment_edges) {
        if (solved.flow(edge.handle) == 1) {
            result.group_students.at(edge.group).push_back(edge.student);
            result.assignment_cost = checked_add(result.assignment_cost, edge.cost);
        }
    }
    for (const auto& [id, handle] : waiting_edges)
        if (solved.flow(handle) == 1) result.waiting_students.push_back(id);
    // Close only groups with negative objective contribution. The bounded flow
    // already guarantees the lower size bound for every retained group.
    for (const auto& [id, group] : groups) {
        const auto found = result.group_students.find(id);
        if (static_cast<long double>(found->second.size()) >= static_cast<long double>(group.penalty)) continue;
        ++result.removed_nonprofitable_groups;
        for (auto student : found->second) {
            result.waiting_students.push_back(student);
            result.assignment_cost = checked_subtract(result.assignment_cost, options.at({student, id}));
            ++result.released_students;
        }
        result.group_students.erase(found);
    }
    std::sort(result.waiting_students.begin(), result.waiting_students.end());
    result.total_cost = input.cost_with_waiting(result.assignment_cost, result.waiting_students);
    if (trace) trace->decode_apply_seconds += diagnostics::elapsed_seconds(decode_started);
    return result;
}

std::optional<Solution> apply_management_result(const ProblemInstance& problem, const Solution& source,
                                              const FlowManagementResult& result, std::string* reason) {
    auto fail = [&](const std::string& message) -> std::optional<Solution> {
        if (reason) *reason = message;
        return std::nullopt;
    };
    if (!result.feasible) return fail("management network is infeasible");
    std::vector<bool> seen(problem.students.size(), false);
    auto mark = [&](StudentId id) {
        if (id >= seen.size() || seen[id]) return false;
        seen[id] = true;
        return true;
    };
    for (auto id : result.waiting_students)
        if (!mark(id)) return fail("invalid or duplicate waiting student");
    for (const auto& [id, students] : result.group_students) {
        if (!source.groups().count(id)) return fail("management returned an unknown group");
        for (auto student : students)
            if (!mark(student)) return fail("invalid or duplicate assigned student");
    }
    if (std::find(seen.begin(), seen.end(), false) != seen.end()) return fail("management omitted a student");
    Solution rebuilt = source;
    rebuilt.clear_groups();
    for (const auto& [id, students] : result.group_students) {
        if (students.empty()) continue;
        Group group = source.groups().at(id);
        group.students = students;
        std::string failure;
        if (!rebuilt.add_group(group, &failure)) return fail("rebuilding management solution failed: " + failure);
    }
    if (!validate_solution(problem, rebuilt).feasible()) return fail("management result failed validation");
    return rebuilt;
}

}  // namespace school_timetable::management_detail

namespace school_timetable {
Solution management(const ProblemInstance& problem, const Solution& source,
                    ManagementResult* result, ManagementTrace* trace) {
    if (trace) *trace = {};
    const auto started = diagnostics::Clock::now();
    auto finish = [&](bool optimal, const std::string& status) {
        if (result) *result = {optimal, status};
        if (trace) trace->total_seconds = diagnostics::elapsed_seconds(started);
    };
    if (!validate_solution(problem, source).feasible()) {
        finish(false, "management input solution failed validation");
        return source;
    }
    const auto input = management_detail::build_management_input(problem, source);
    if (trace) {
        trace->students = input.students.size();
        trace->groups = input.groups.size();
        trace->assignment_edges = input.assignment_options.size();
        trace->prepare_seconds = diagnostics::elapsed_seconds(started);
    }
    const auto assignment = management_detail::solve_management(input, trace);
    const auto apply_started = diagnostics::Clock::now();
    std::string reason;
    auto rebuilt = management_detail::apply_management_result(problem, source, assignment, &reason);
    if (trace) {
        trace->decode_apply_seconds += diagnostics::elapsed_seconds(apply_started);
        trace->waiting_students = assignment.waiting_students.size();
        trace->total_cost = assignment.total_cost;
        trace->assignment_cost = assignment.assignment_cost;
        trace->removed_groups = input.groups.size() - assignment.group_students.size();
        trace->released_students = assignment.released_students;
    }
    if (!rebuilt) {
        finish(false, reason);
        return source;
    }
    if (rebuilt->objective() < source.objective()) {
        finish(false, "rejected_objective_decrease");
        return source;
    }
    const bool unchanged_groups = assignment.removed_nonprofitable_groups == 0;
    finish(unchanged_groups, unchanged_groups ? "optimal_flow" : "feasible_after_removing_nonprofitable_groups");
    return std::move(*rebuilt);
}

}  // namespace school_timetable
