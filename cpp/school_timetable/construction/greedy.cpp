#include "school_timetable/construction/detail/state.hpp"
#include "school_timetable/validation/feasibility.hpp"
#include <limits>
#include <stdexcept>

namespace school_timetable::construction {

using diagnostics::Clock;
using diagnostics::elapsed_seconds;

Solution GreedyScheduleBuilder::State::build() {
    if (built) throw std::logic_error("a greedy builder can only run once");
    built = true;
    validate_invariants();
    for (;;) {
        auto stage = Clock::now();
        const auto course = select_course();
        if (trace) metrics.course_selection_seconds += elapsed_seconds(stage);
        if (!course) break;
        stage = Clock::now();
        const auto choice = select_candidate(*course);
        if (trace) metrics.candidate_selection_seconds += elapsed_seconds(stage);
        if (!choice) continue;
        stage = Clock::now();
        auto students = select_students(choice->candidate);
        if (trace) metrics.student_selection_seconds += elapsed_seconds(stage);
        stage = Clock::now();
        const auto& candidate = catalog.candidates[choice->candidate];
        const auto penalty_slot = course_groups[*course];
        if (next_id == std::numeric_limits<GroupId>::max()) throw std::overflow_error("group id space exhausted");
        Group group{next_id++, *course, std::move(students), candidate.lessons[0], candidate.lessons[1],
                    choice->teacher, p.group_penalties[*course][penalty_slot], penalty_slot};
        std::string reason;
        if (!solution.add_group(group, &reason)) throw std::logic_error("greedy resource check disagrees with validator: " + reason);
        ++course_groups[*course];
        commit_resources(group);
        update_candidates(group.students);
        ++metrics.groups_created;
        if (trace) metrics.update_seconds += elapsed_seconds(stage);
        validate_invariants();
    }
    for (TeacherId teacher = 0; teacher < teacher_lessons.size(); ++teacher) {
        if (scope.teacher && teacher != *scope.teacher) continue;
        if (solution.day_off(teacher) >= 0) continue;
        for (int day = 0; day < p.days; ++day) if (teacher_lessons[teacher][day].empty()) {
            solution.set_day_off(teacher, day);
            break;
        }
    }
    if (!validate_solution(p, solution).feasible()) throw std::logic_error("greedy result failed validation");
    if (trace) {
        trace->greedy = metrics;
        trace->total_seconds = elapsed_seconds(started);
        trace->groups_added = metrics.groups_created;
    }
    return solution;
}

GreedyScheduleBuilder::GreedyScheduleBuilder(const ProblemInstance& problem, const Solution& initial,
                                           const RebuildScope& scope, ConstructionTrace* trace) {
    const auto start = Clock::now();
    state_ = std::make_unique<State>(problem, initial, trace, scope);
    state_->started = start;
    state_->metrics.preprocessing_seconds = elapsed_seconds(start);
}
GreedyScheduleBuilder::~GreedyScheduleBuilder() = default;
Solution GreedyScheduleBuilder::build() { return state_->build(); }

}  // namespace school_timetable::construction
