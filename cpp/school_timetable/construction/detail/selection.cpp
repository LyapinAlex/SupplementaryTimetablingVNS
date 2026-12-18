#include "school_timetable/construction/detail/state.hpp"

#include "school_timetable/metaheuristics/detail/potential_context.hpp"
#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace school_timetable::construction {

using diagnostics::Clock;
using diagnostics::elapsed_seconds;
CompactionScore GreedyScheduleBuilder::State::compaction(const GreedyCandidate& candidate) const {
    CompactionScore score;
    const int length = p.courses[candidate.course].lesson_length;
    for (auto s : candidate.lessons) {
        const auto delta = compaction_delta(occupied[s.day], s.time, s.time + length, p.slots_per_day, bad_gap);
        score.span += delta.span;
        score.hole += delta.hole;
    }
    return score;
}

std::optional<GreedyScheduleBuilder::State::Choice> GreedyScheduleBuilder::State::select_candidate(CourseId course) {
    std::optional<Choice> best;
    const auto& bucket = buckets[course].levels[buckets[course].max_level];
    metrics.max_top_bucket_size = std::max(metrics.max_top_bucket_size, bucket.size());
    for (std::size_t i = 0; i < bucket.size();) {
        const CandidateId id = bucket[i];
        ++metrics.candidates_examined;
        const auto teacher = find_resources(catalog.candidates[id]);
        if (!teacher) {
            remove(id);
            ++metrics.candidates_removed_by_resources;
            continue;  // Inspect the candidate swapped into this same position.
        }
        const auto compaction_started = Clock::now();
        const auto score = compaction(catalog.candidates[id]);
        if (trace) metrics.compaction_seconds += elapsed_seconds(compaction_started);
        if (!best || std::tie(score.span, score.hole, id) <
                     std::tie(best->score.span, best->score.hole, best->candidate)) {
            best = Choice{id, *teacher, score};
        }
        ++i;
    }
    return best;
}

std::vector<StudentId> GreedyScheduleBuilder::State::select_students(CandidateId id) {
    std::vector<StudentId> free;
    for (const auto student : catalog.candidates[id].students)
        if (!solution.assignments()[student]) free.push_back(student);

    const auto required = candidates[id].level;
    if (free.size() < required) throw std::logic_error("inconsistent GFP candidate size");
    if (free.size() > required) {
        // Potential counts feasible pairs across the entire week, even when
        // the neighborhood restricts where this particular group may open.
        const search_detail::PotentialContext context(p);
        const auto values = context.student_potentials(solution, free);
        metrics.student_potentials_evaluated += free.size();
        std::stable_sort(free.begin(), free.end(), [&](StudentId a, StudentId b) {
            return values[a] < values[b];
        });
        free.resize(required);
    }
    return free;
}

}  // namespace school_timetable::construction
