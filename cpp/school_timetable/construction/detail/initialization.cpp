#include "school_timetable/construction/detail/state.hpp"
#include "school_timetable/validation/feasibility.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <set>
#include <stdexcept>

namespace school_timetable::construction {

GreedyScheduleBuilder::State::State(const ProblemInstance& problem, const Solution& initial,
      ConstructionTrace* output, const RebuildScope& rebuild_scope)
    : p(problem), solution(initial), catalog(p.candidates()), scope(rebuild_scope), trace(output) {
    scope.validate(p);
    if (trace) *trace = {};

    if (solution.assignments().size() != p.students.size() ||
        !validate_solution(p, initial).feasible()) {
        throw std::invalid_argument("greedy construction requires a feasible partial solution");
    }
    const auto horizon = static_cast<std::size_t>(p.days * p.slots_per_day);
    course_groups.resize(p.courses.size());
    rooms.resize(horizon);
    teacher_lessons.resize(p.teacher_count,
        std::vector<std::vector<std::pair<int, int>>>(p.days));
    occupied.resize(p.days);
    std::set<int> lengths;
    for (const auto& course : p.courses) lengths.insert(course.lesson_length);
    bad_gap.resize(static_cast<std::size_t>(p.slots_per_day) + 1);
    for (int gap = 1; gap <= p.slots_per_day; ++gap) {
        bad_gap[gap] = static_cast<int>(std::distance(lengths.upper_bound(gap), lengths.end()));
    }
    normalize_penalties();
    for (const auto& [id, group] : solution.groups()) {
        if (id == std::numeric_limits<GroupId>::max()) throw std::invalid_argument("group id space exhausted");
        next_id = std::max(next_id, id + 1);
        commit_resources(group);
    }
    buckets.resize(p.courses.size());
    for (auto& bucket : buckets) {
        bucket.levels.resize(static_cast<std::size_t>(p.g_max) + 1);
        bucket.max_level = p.g_max;
    }
    candidates.resize(catalog.candidates.size());
    decrement.resize(candidates.size());
    for (CandidateId id = 0; id < candidates.size(); ++id) {
        if (!scope.includes(catalog.candidates[id])) continue;
        auto& state = candidates[id];
        for (StudentId j : catalog.candidates[id].students) {
            if (!solution.assignments()[j]) ++state.available;
        }
        const auto level = std::min(state.available, static_cast<std::size_t>(p.g_max));
        if (level < static_cast<std::size_t>(p.g_min)) ++metrics.candidates_removed_by_students;
        else insert(id, level);
    }
    if (trace) {
        std::set<std::pair<int, int>> starts;
        for (const auto& candidate : catalog.candidates) {
            if (!scope.includes(candidate)) continue;
            ++trace->formation_pairs;
            for (auto start : candidate.lessons) starts.emplace(start.day, start.time);
        }
        trace->available_starts = starts.size();
    }
}

void GreedyScheduleBuilder::State::normalize_penalties() {
    std::vector<Group> groups;
    for (const auto& [id, group] : solution.groups()) groups.push_back(group);
    std::sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) { return a.id < b.id; });
    solution.clear_groups();  // The copied solution retains days off.
    for (auto group : groups) {
        auto& count = course_groups[group.course];
        if (count >= static_cast<std::size_t>(p.max_groups_per_course)) {
            throw std::invalid_argument("partial solution exceeds the course group limit");
        }
        group.penalty_slot = count++;
        group.penalty = p.group_penalties[group.course][group.penalty_slot];
        std::string reason;
        if (!solution.add_group(group, &reason)) throw std::logic_error("penalty normalization failed: " + reason);
    }
}
}  // namespace school_timetable::construction
