#include "school_timetable/metaheuristics/detail/potential_context.hpp"
#include "school_timetable/metaheuristics/detail/potential_resources.hpp"

#include <algorithm>
#include <iterator>

namespace school_timetable::search_detail {

PotentialContext::PotentialContext(const ProblemInstance& p)
    : problem_(p), pairs_(p.candidates().candidates), student_pairs_(p.candidates().student_candidates) {
    for (const auto& course : p.courses) {
        const auto found = std::find(lengths_.begin(), lengths_.end(), course.lesson_length);
        course_lengths_.push_back(static_cast<std::size_t>(found - lengths_.begin()));
        if (found == lengths_.end()) lengths_.push_back(course.lesson_length);
    }
}

double PotentialContext::student_potential(const Solution& solution, StudentId student) const {
    if (student >= student_pairs_.size()) return 0;
    return student_potentials(solution, {student})[student];
}

std::vector<double> PotentialContext::student_potentials(
    const Solution& solution, const std::vector<StudentId>& students) const {
    std::vector<double> result(problem_.students.size());
    PotentialResources resources(problem_, solution, lengths_);
    PotentialResourceView view(resources);
    for (const auto student : students) {
        for (const auto id : student_pairs_.at(student)) {
            const auto& pair = pairs_[id];
            if (view.pair_feasible(pair, course_lengths_[pair.course])) ++result[student];
        }
    }
    return result;
}

std::vector<double> PotentialContext::student_potentials(const Solution& solution) const {
    std::vector<double> result(problem_.students.size(), 0.0);
    if (pairs_.empty()) return result;
    PotentialResources resources(problem_, solution, lengths_);
    PotentialResourceView view(resources);
    for (const auto& pair : pairs_) {
        if (!view.pair_feasible(pair, course_lengths_[pair.course])) continue;
        for (const StudentId student : pair.students) result[student] += 1.0;
    }
    return result;
}

double PotentialContext::solution_potential(const Solution& solution) const {
    if (pairs_.empty()) return 0;
    PotentialResources resources(problem_, solution, lengths_);
    PotentialResourceView view(resources);
    const auto& assignments = solution.assignments();
    double result{};
    for (const auto& pair : pairs_) {
        if (!view.pair_feasible(pair, course_lengths_[pair.course])) continue;
        const auto waiting = std::count_if(pair.students.begin(), pair.students.end(),
            [&](StudentId student) { return !assignments[student]; });
        result += static_cast<double>(waiting);
    }
    return result;
}

double PotentialContext::evaluate_group(const Group& group, const PotentialResources& resources) const {
    std::vector<construction::CandidateId> relevant;
    std::size_t link_count{};
    for (const StudentId j : group.students) link_count += student_pairs_[j].size();
    relevant.reserve(link_count);
    for (const StudentId j : group.students) {
        relevant.insert(relevant.end(), student_pairs_[j].begin(), student_pairs_[j].end());
    }
    std::sort(relevant.begin(), relevant.end());
    PotentialResourceView view(resources, &group);
    double result{};
    for (auto first = relevant.begin(); first != relevant.end();) {
        const auto next = std::upper_bound(first, relevant.end(), *first);
        const auto& pair = pairs_[*first];
        if (view.pair_feasible(pair, course_lengths_[pair.course])) result += static_cast<double>(next - first);
        first = next;
    }
    return result;
}

double PotentialContext::group_potential(const Solution& solution, GroupId group_id) const {
    const auto found = solution.groups().find(group_id);
    if (found == solution.groups().end()) return 0;
    PotentialResources resources(problem_, solution, lengths_);
    return evaluate_group(found->second, resources);
}

std::vector<std::pair<GroupId, double>> PotentialContext::group_weights(const Solution& solution) const {
    PotentialResources resources(problem_, solution, lengths_);
    std::vector<std::pair<GroupId, double>> result;
    result.reserve(solution.groups().size());
    for (const auto& [id, group] : solution.groups()) result.emplace_back(id, evaluate_group(group, resources));
    return result;
}

}  // namespace school_timetable::search_detail
