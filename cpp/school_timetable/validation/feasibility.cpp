#include "school_timetable/validation/feasibility.hpp"
#include <algorithm>
#include <cstdlib>
#include <set>

namespace school_timetable {

namespace {
bool start_valid(const ProblemInstance& p, DateTimeSlot start, int length) {
    return start.day >= 0 && start.day < p.days && start.time >= 0 && start.time <= p.slots_per_day - length;
}
bool overlaps(DateTimeSlot a, int alen, DateTimeSlot b, int blen) {
    return a.day == b.day && a.time < b.time + blen && b.time < a.time + alen;
}
}

ValidationResult validate_solution(const ProblemInstance& p, const std::vector<Group>& groups) {
    ValidationResult result;
    std::vector<int> rooms(static_cast<std::size_t>(p.days * p.slots_per_day));
    std::vector<std::optional<GroupId>> assigned(p.students.size());
    std::vector<std::vector<std::pair<DateTimeSlot, int>>> teacher_lessons(p.teacher_count);
    for (const auto& g : groups) {
        if (g.course >= p.courses.size() || g.teacher >= static_cast<TeacherId>(p.teacher_count)) { result.violations.push_back("group has invalid course or teacher"); continue; }
        const int length = p.courses[g.course].lesson_length;
        if (g.students.size() < static_cast<std::size_t>(p.g_min) || g.students.size() > static_cast<std::size_t>(p.g_max)) result.violations.push_back("group size is outside limits");
        if (!start_valid(p, g.first_lesson, length) || !start_valid(p, g.second_lesson, length)) {
            result.violations.push_back("lesson start does not fit in planning horizon");
            continue;
        }
        if (std::abs(g.first_lesson.day - g.second_lesson.day) <= 1)
            result.violations.push_back("lesson days must be distinct and non-adjacent");
        for (auto student_id : g.students) {
            if (student_id >= p.students.size()) { result.violations.push_back("group contains unknown student"); continue; }
            const auto& student = p.students[student_id];
            if (student.course != g.course) result.violations.push_back("student course differs from group course");
            const int a = g.first_lesson.day * p.slots_per_day + g.first_lesson.time, b = g.second_lesson.day * p.slots_per_day + g.second_lesson.time;
            if (!student.availability.count(a) || !student.availability.count(b)) result.violations.push_back("student is unavailable for a group lesson");
            if (assigned[student_id]) result.violations.push_back("student is assigned to multiple groups"); else assigned[student_id] = g.id;
        }
        for (const auto lesson : {g.first_lesson, g.second_lesson}) {
            if (start_valid(p, lesson, length)) for (int t = lesson.time; t < lesson.time + length; ++t) ++rooms[lesson.day * p.slots_per_day + t];
            teacher_lessons[g.teacher].push_back({lesson, length});
        }
    }
    if (std::any_of(rooms.begin(), rooms.end(), [&](int used) { return used > p.room_count; })) result.violations.push_back("room capacity exceeded");
    for (auto& lessons : teacher_lessons) {
        std::sort(lessons.begin(), lessons.end(), [](const auto& a, const auto& b) { return a.first.day == b.first.day ? a.first.time < b.first.time : a.first.day < b.first.day; });
        std::set<int> days;
        for (std::size_t i = 0; i < lessons.size(); ++i) {
            days.insert(lessons[i].first.day);
            if (i && overlaps(lessons[i - 1].first, lessons[i - 1].second, lessons[i].first, lessons[i].second)) result.violations.push_back("teacher lessons overlap");
        }
        if (static_cast<int>(days.size()) > p.days - 1) result.violations.push_back("teacher works too many days");
        for (int day : days) {
            int first = p.slots_per_day, last = 0; std::vector<std::pair<int,int>> daily;
            for (const auto& lesson : lessons) if (lesson.first.day == day) { first = std::min(first, lesson.first.time); last = std::max(last, lesson.first.time + lesson.second); daily.push_back({lesson.first.time, lesson.second}); }
            std::sort(daily.begin(), daily.end());
            if (last - first > p.teacher_max_day_span) result.violations.push_back("teacher workday span exceeded");
            for (std::size_t i = 1; i < daily.size(); ++i) if (daily[i].first - (daily[i-1].first + daily[i-1].second) < p.teacher_break) result.violations.push_back("teacher break is shorter than required");
        }
    }
    return result;
}

ValidationResult validate_solution(const ProblemInstance& problem, const Solution& solution) {
    std::vector<Group> groups;
    for (const auto& [_, group] : solution.groups()) groups.push_back(group);
    auto result = validate_solution(problem, groups);
    for (const auto& group : groups) {
        if (group.teacher >= static_cast<TeacherId>(problem.teacher_count) || group.course >= problem.courses.size()) continue;
        if (solution.day_off(group.teacher) == group.first_lesson.day || solution.day_off(group.teacher) == group.second_lesson.day) {
            result.violations.push_back("teacher has a lesson on the assigned day off");
        }
    }
    return result;
}

}  // namespace school_timetable
