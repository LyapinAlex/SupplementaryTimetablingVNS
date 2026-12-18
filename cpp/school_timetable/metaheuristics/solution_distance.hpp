#pragma once

#include <cstddef>
#include <cstdint>
#include <array>
#include <stdexcept>
#include <utility>
#include <vector>

#include "school_timetable/model/solution.hpp"

namespace school_timetable {

struct StudentTimetableDistance {
    std::size_t changed_students{};
    std::size_t changed_assignment_status{};
    double normalized_distance{};
};

// Compare each student's waiting status or unordered pair of lesson starts.
// Both solutions must describe the same instance and be internally consistent;
// mismatched assignment sizes throw invalid_argument. Empty instances return 0.
// This is a pseudometric of full solutions: group composition, teachers, penalties,
// and days off can differ without changing a student's timetable.
// Neither input is modified. Expected cost is O(number of students).
inline StudentTimetableDistance student_timetable_distance(
    const ProblemInstance& problem, const Solution& left, const Solution& right) {
    const auto student_count = problem.students.size();
    if (left.assignments().size() != student_count || right.assignments().size() != student_count) {
        throw std::invalid_argument("student timetable distance requires matching assignment sizes");
    }

    const auto lesson_pair = [](const Group& group) {
        auto first = std::make_pair(group.first_lesson.day, group.first_lesson.time);
        auto second = std::make_pair(group.second_lesson.day, group.second_lesson.time);
        if (second < first) std::swap(first, second);
        return std::make_pair(first, second);
    };

    StudentTimetableDistance result;
    for (StudentId student = 0; student < student_count; ++student) {
        const auto& left_group = left.assignments()[student];
        const auto& right_group = right.assignments()[student];
        if (left_group.has_value() != right_group.has_value()) {
            ++result.changed_assignment_status;
            ++result.changed_students;
        } else if (left_group && lesson_pair(left.groups().at(*left_group)) !=
                                 lesson_pair(right.groups().at(*right_group))) {
            ++result.changed_students;
        }
    }
    if (student_count != 0) {
        result.normalized_distance = static_cast<double>(result.changed_students) /
                                     static_cast<double>(student_count);
    }
    return result;
}

struct TeacherWorktimeDistance {
    std::size_t changed_slots{};
    double normalized_distance{};
};

// Compare actual daily work spans [first lesson start, last lesson end), including
// breaks. Count slots present in exactly one span for each teacher/day, then
// divide by I*D*T. Unused days off do not count as work.
// Inputs must describe the same instance. Neither solution is modified.
// An empty teacher/time horizon has distance zero when both schedules are empty.
TeacherWorktimeDistance teacher_worktime_distance(
    const ProblemInstance& problem, const Solution& left, const Solution& right);

// Compact observations used to reconstruct the existing pseudometrics offline.
// Waiting students and idle teacher-days have the sentinel {-1, -1}.
std::vector<std::array<std::int64_t, 2>> student_timetable_signature(
    const ProblemInstance& problem, const Solution& solution);
std::vector<std::array<int, 2>> teacher_worktime_signature(
    const ProblemInstance& problem, const Solution& solution);

}  // namespace school_timetable
