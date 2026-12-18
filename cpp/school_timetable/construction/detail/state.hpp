#pragma once

#include "school_timetable/construction/greedy.hpp"
#include "school_timetable/diagnostics/timing.hpp"

namespace school_timetable::construction {

struct GreedyScheduleBuilder::State {
    struct CandidateState {
        std::size_t available{};
        std::size_t level{};
        std::size_t position{};
        bool active{};
    };
    struct CourseBuckets {
        std::vector<std::vector<CandidateId>> levels;
        int max_level{-1};
    };
    struct Choice { CandidateId candidate; TeacherId teacher; CompactionScore score; };
    // Owned by one build only. Commit resources and update candidate links after each add.
    const ProblemInstance& p;
    Solution solution;
    const GeneratedCandidates& catalog;
    RebuildScope scope;
    ConstructionTrace* trace;
    GreedyMetrics metrics;
    std::vector<CandidateState> candidates;
    std::vector<CourseBuckets> buckets;
    std::vector<std::size_t> course_groups;
    std::vector<int> rooms;
    std::vector<std::vector<std::vector<std::pair<int, int>>>> teacher_lessons;
    std::vector<OccupiedIntervals> occupied;
    std::vector<int> bad_gap;
    std::vector<std::size_t> decrement;
    std::vector<CandidateId> touched;
    GroupId next_id{};
    bool built{};
    diagnostics::Clock::time_point started = diagnostics::Clock::now();

    State(const ProblemInstance& problem, const Solution& initial,
          ConstructionTrace* output, const RebuildScope& rebuild_scope);
    void normalize_penalties();
    void insert(CandidateId id, std::size_t level);
    void remove(CandidateId id);
    std::optional<CourseId> select_course();
    bool room_available(DateTimeSlot start, int length) const;
    bool teacher_available(TeacherId teacher, const DateTimeSlot* lessons, std::size_t count, int length) const;
    std::optional<TeacherId> find_resources(const GreedyCandidate& candidate) const;
    CompactionScore compaction(const GreedyCandidate& candidate) const;
    std::optional<Choice> select_candidate(CourseId course);
    std::vector<StudentId> select_students(CandidateId id);
    void commit_resources(const Group& group);
    void update_candidates(const std::vector<StudentId>& students);
    void validate_invariants() const;
    Solution build();
};

}  // namespace school_timetable::construction
