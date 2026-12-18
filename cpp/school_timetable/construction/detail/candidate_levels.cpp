#include "school_timetable/construction/detail/state.hpp"
#include "school_timetable/validation/feasibility.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace school_timetable::construction {

namespace { constexpr double epsilon = 1e-9; }
void GreedyScheduleBuilder::State::insert(CandidateId id, std::size_t level) {
    auto& state = candidates[id];
    auto& bucket = buckets[catalog.candidates[id].course].levels[level];
    state = {state.available, level, bucket.size(), true};
    bucket.push_back(id);
}

void GreedyScheduleBuilder::State::remove(CandidateId id) {
    auto& state = candidates[id];
    auto& bucket = buckets[catalog.candidates[id].course].levels[state.level];
    const auto moved = bucket.back();
    bucket[state.position] = moved;
    candidates[moved].position = state.position;
    bucket.pop_back();
    state.active = false;
}

std::optional<CourseId> GreedyScheduleBuilder::State::select_course() {
    std::optional<CourseId> best;
    double best_value = -std::numeric_limits<double>::infinity();
    for (CourseId k = 0; k < buckets.size(); ++k) {
        if (course_groups[k] >= static_cast<std::size_t>(p.max_groups_per_course)) continue;
        auto& bucket = buckets[k];
        while (bucket.max_level >= p.g_min && bucket.levels[bucket.max_level].empty()) --bucket.max_level;
        if (bucket.max_level < p.g_min) continue;
        const double value = bucket.max_level - p.group_penalties[k][course_groups[k]];
        if (value <= epsilon) continue;
        if (!best || value > best_value + epsilon ||
            (std::abs(value - best_value) <= epsilon &&
             std::make_pair(p.courses[k].lesson_length, k) <
             std::make_pair(p.courses[*best].lesson_length, *best))) {
            best = k;
            best_value = value;
        }
    }
    return best;
}

void GreedyScheduleBuilder::State::update_candidates(const std::vector<StudentId>& students) {
    touched.clear();
    for (StudentId j : students) for (CandidateId id : catalog.student_candidates[j]) {
        ++metrics.student_candidate_edges_processed;
        if (!candidates[id].active) continue;
        if (decrement[id]++ == 0) touched.push_back(id);
    }
    for (CandidateId id : touched) {
        auto& state = candidates[id];
        if (state.available < decrement[id]) throw std::logic_error("candidate decrement underflow");
        state.available -= decrement[id];
        decrement[id] = 0;
        ++metrics.candidate_updates;
        const auto level = std::min(state.available, static_cast<std::size_t>(p.g_max));
        if (level == state.level) continue;
        remove(id);
        if (level < static_cast<std::size_t>(p.g_min)) ++metrics.candidates_removed_by_students;
        else insert(id, level);
    }
}

void GreedyScheduleBuilder::State::validate_invariants() const {
#ifndef NDEBUG
    std::vector<std::size_t> appearances(candidates.size());
    for (CourseId k = 0; k < buckets.size(); ++k) {
        for (std::size_t level = 0; level < buckets[k].levels.size(); ++level) {
            const auto& bucket = buckets[k].levels[level];
            for (std::size_t pos = 0; pos < bucket.size(); ++pos) {
                const auto id = bucket[pos];
                const auto& state = candidates[id];
                assert(state.active && state.level == level && state.position == pos);
                assert(catalog.candidates[id].course == k);
                ++appearances[id];
            }
        }
    }
    for (CandidateId id = 0; id < candidates.size(); ++id) {
        const auto& state = candidates[id];
        assert(appearances[id] == (state.active ? 1U : 0U));
        // Inactive candidates intentionally stop receiving decrements.
        if (!state.active) continue;
        std::size_t exact = 0;
        for (StudentId j : catalog.candidates[id].students) if (!solution.assignments()[j]) ++exact;
        assert(state.available == exact);
        assert(state.level == std::min(exact, static_cast<std::size_t>(p.g_max)));
        assert(state.level >= static_cast<std::size_t>(p.g_min));
    }
    std::vector<int> exact_rooms(rooms.size());
    std::vector<std::optional<GroupId>> assigned(p.students.size());
    double objective = 0;
    for (const auto& [id, group] : solution.groups()) {
        for (StudentId j : group.students) { assert(!assigned[j]); assigned[j] = id; }
        objective += static_cast<double>(group.students.size()) - group.penalty;
        assert(group.penalty == p.group_penalties[group.course][group.penalty_slot]);
        for (auto s : {group.first_lesson, group.second_lesson}) {
            for (int t = s.time; t < s.time + p.courses[group.course].lesson_length; ++t) {
                ++exact_rooms[s.day * p.slots_per_day + t];
            }
        }
    }
    assert(exact_rooms == rooms && assigned == solution.assignments());
    assert(std::abs(objective - solution.objective()) <= epsilon * (1.0 + std::abs(objective)));
    assert(validate_solution(p, solution).feasible());
#endif
}
}  // namespace school_timetable::construction
