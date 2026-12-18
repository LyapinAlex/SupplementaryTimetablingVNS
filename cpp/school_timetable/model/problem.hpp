#pragma once

#include <utility>
#include <vector>
#include <stdexcept>

#include "school_timetable/model/types.hpp"
#include "school_timetable/preprocessing/greedy_candidates.hpp"

namespace school_timetable {

struct ProblemInstance {
    int days{}; int slots_per_day{}; int teacher_count{}; int room_count{};
    int g_min{}; int g_max{}; int teacher_max_day_span{}; int teacher_break{}; int max_groups_per_course{};
    std::vector<Course> courses;
    std::vector<Student> students;
    std::vector<std::vector<double>> group_penalties;

    // Derived construction data. Call initialize_time_pairs() after all input
    // fields above have been populated and before invoking construction.
    void initialize_time_pairs();
    bool has_initialized_time_pairs() const { return time_pairs_initialized_; }
    const construction::GeneratedCandidates& candidates() const {
        if (!time_pairs_initialized_) throw std::logic_error("initialize_time_pairs() must precede search");
        return candidates_;
    }

private:
    bool time_pairs_initialized_{};
    construction::GeneratedCandidates candidates_;
};
}  // namespace school_timetable
