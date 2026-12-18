#pragma once

#include <cstdint>
#include <optional>
#include "school_timetable/model/solution.hpp"
#include "school_timetable/preprocessing/greedy_candidates.hpp"

namespace school_timetable::search_detail {

struct PotentialLesson {
    int start;
    int end;
    GroupId group;
};

// Snapshot for exactly one state. Daily availability excludes the weekly limit:
// the two newly worked days must always be checked together at pair evaluation.
class PotentialResources {
public:
    PotentialResources(const ProblemInstance&, const Solution&, const std::vector<int>&);
private:
    friend class PotentialResourceView;
    std::vector<std::uint8_t> daily_availability(TeacherId, int day, int length,
                                               const std::vector<PotentialLesson>&) const;
    std::vector<int> room_prefix(const std::vector<int>&) const;
    const ProblemInstance& p_;
    const Solution& solution_;
    const std::vector<int>& lengths_;
    std::vector<std::vector<int>> rooms_;
    std::vector<std::vector<int>> room_prefix_;
    std::vector<std::vector<std::vector<PotentialLesson>>> lessons_;
    std::vector<int> work_days_;
    std::vector<std::vector<std::uint8_t>> available_;
};

class PotentialResourceView {
public:
    explicit PotentialResourceView(const PotentialResources&, const Group* excluded = nullptr);
    bool pair_feasible(const construction::GreedyCandidate&, std::size_t) const;
private:
    struct ChangedTeacherDay {
        std::vector<PotentialLesson> lessons;
        std::vector<std::vector<std::uint8_t>> available;
    };
    struct ChangedDay {
        int day;
        std::vector<int> room_prefix;
        ChangedTeacherDay teacher;
    };
    const ChangedDay* changed_day(int day) const;
    const ChangedTeacherDay* changed_teacher_day(TeacherId, int day) const;
    bool room_available(DateTimeSlot, int length) const;
    bool teacher_available(TeacherId, DateTimeSlot, std::size_t length_index) const;
    bool working_day(TeacherId, int day) const;
    const PotentialResources& base_;
    std::optional<TeacherId> released_teacher_;
    int remaining_days_{};
    std::vector<ChangedDay> changed_;
};
}  // namespace school_timetable::search_detail
