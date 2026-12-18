#include "school_timetable/metaheuristics/solution_distance.hpp"

#include <algorithm>
#include <vector>

namespace school_timetable {

std::vector<std::array<std::int64_t, 2>> student_timetable_signature(
    const ProblemInstance& problem, const Solution& solution) {
    if (solution.assignments().size() != problem.students.size())
        throw std::invalid_argument("student signature requires matching assignment sizes");
    std::vector<std::array<std::int64_t, 2>> result(problem.students.size(), {-1, -1});
    for (StudentId student = 0; student < problem.students.size(); ++student) {
        if (const auto group_id = solution.assignments()[student]) {
            const auto& group = solution.groups().at(*group_id);
            auto first = static_cast<std::int64_t>(group.first_lesson.day) * problem.slots_per_day + group.first_lesson.time;
            auto second = static_cast<std::int64_t>(group.second_lesson.day) * problem.slots_per_day + group.second_lesson.time;
            if (second < first) std::swap(first, second);
            result[student] = {first, second};
        }
    }
    return result;
}

std::vector<std::array<int, 2>> teacher_worktime_signature(
    const ProblemInstance& problem, const Solution& solution) {
    if (problem.teacher_count < 0 || problem.days < 0 || problem.slots_per_day < 0)
        throw std::invalid_argument("teacher worktime distance requires nonnegative dimensions");
    if (solution.assignments().size() != problem.students.size())
        throw std::invalid_argument("teacher worktime distance requires matching assignment sizes");
    if (problem.teacher_count == 0 || problem.days == 0 || problem.slots_per_day == 0) {
        if (!solution.groups().empty())
            throw std::invalid_argument("teacher worktime distance has lessons outside an empty horizon");
        return {};
    }
    const auto day_count = static_cast<std::size_t>(problem.days);
    const auto teacher_days = static_cast<std::size_t>(problem.teacher_count) * day_count;
    std::vector<std::array<int, 2>> spans(teacher_days, {-1, -1});
    for (const auto& [id, group] : solution.groups()) {
        if (group.teacher >= static_cast<TeacherId>(problem.teacher_count) || group.course >= problem.courses.size())
            throw std::invalid_argument("teacher worktime distance has an invalid teacher or course");
        const int length = problem.courses[group.course].lesson_length;
        if (length <= 0 || length > problem.slots_per_day)
            throw std::invalid_argument("teacher worktime distance has an invalid lesson length");
        for (const auto lesson : {group.first_lesson, group.second_lesson}) {
            if (lesson.day < 0 || lesson.day >= problem.days || lesson.time < 0 ||
                lesson.time > problem.slots_per_day - length)
                throw std::invalid_argument("teacher worktime distance has a lesson outside the horizon");
            auto& span = spans[group.teacher * day_count + static_cast<std::size_t>(lesson.day)];
            const int end = lesson.time + length;
            if (span[0] >= 0) {
                span[0] = std::min(span[0], lesson.time);
                span[1] = std::max(span[1], end);
            } else {
                span = {lesson.time, end};
            }
        }
    }
    return spans;
}

TeacherWorktimeDistance teacher_worktime_distance(
    const ProblemInstance& problem, const Solution& left, const Solution& right) {
    const auto left_spans = teacher_worktime_signature(problem, left);
    const auto right_spans = teacher_worktime_signature(problem, right);
    TeacherWorktimeDistance result;
    for (std::size_t index = 0; index < left_spans.size(); ++index) {
        const auto& a = left_spans[index];
        const auto& b = right_spans[index];
        if (a[0] >= 0) result.changed_slots += static_cast<std::size_t>(a[1] - a[0]);
        if (b[0] >= 0) result.changed_slots += static_cast<std::size_t>(b[1] - b[0]);
        if (a[0] >= 0 && b[0] >= 0) {
            const int overlap = std::max(0, std::min(a[1], b[1]) - std::max(a[0], b[0]));
            result.changed_slots -= 2 * static_cast<std::size_t>(overlap);
        }
    }
    const double horizon = static_cast<double>(problem.teacher_count) * problem.days * problem.slots_per_day;
    if (horizon > 0) result.normalized_distance = static_cast<double>(result.changed_slots) / horizon;
    return result;
}

}  // namespace school_timetable
