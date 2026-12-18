#include "school_timetable/construction/detail/state.hpp"

#include <algorithm>

namespace school_timetable::construction {

namespace {
bool fits(const ProblemInstance& p, DateTimeSlot start, int length) {
    return start.day >= 0 && start.day < p.days && start.time >= 0 &&
           length > 0 && start.time <= p.slots_per_day - length;
}
}
bool GreedyScheduleBuilder::State::room_available(DateTimeSlot start, int length) const {
    if (!fits(p, start, length)) return false;
    for (int t = start.time; t < start.time + length; ++t) {
        if (rooms[start.day * p.slots_per_day + t] >= p.room_count) return false;
    }
    return true;
}

bool GreedyScheduleBuilder::State::teacher_available(TeacherId teacher, const DateTimeSlot* lessons, std::size_t count, int length) const {
    std::size_t work_days = 0;
    for (const auto& day : teacher_lessons[teacher]) if (!day.empty()) ++work_days;
    // Candidate lessons are on distinct days. Count their newly worked days jointly.
    for (std::size_t n = 0; n < count; ++n) {
        const auto s = lessons[n];
        if (!fits(p, s, length) || solution.day_off(teacher) == s.day) return false;
        const int end = s.time + length;
        const auto& daily = teacher_lessons[teacher][s.day];
        if (daily.empty()) ++work_days;
        int left = s.time, right = end;
        for (const auto& interval : daily) {
            if (end <= interval.first) {
                if (interval.first - end < p.teacher_break) return false;
            } else if (s.time >= interval.second) {
                if (s.time - interval.second < p.teacher_break) return false;
            } else return false;
            left = std::min(left, interval.first);
            right = std::max(right, interval.second);
        }
        if (right - left > p.teacher_max_day_span) return false;
    }
    return work_days <= static_cast<std::size_t>(p.days - 1);
}

std::optional<TeacherId> GreedyScheduleBuilder::State::find_resources(const GreedyCandidate& candidate) const {
    const int length = p.courses[candidate.course].lesson_length;
    for (auto s : candidate.lessons) if (!room_available(s, length)) return std::nullopt;
    if (scope.teacher) {
        if (teacher_available(*scope.teacher, candidate.lessons.data(), candidate.lessons.size(), length)) return *scope.teacher;
        return std::nullopt;
    }
    for (TeacherId teacher = 0; teacher < teacher_lessons.size(); ++teacher) {
        if (teacher_available(teacher, candidate.lessons.data(), candidate.lessons.size(), length)) return teacher;
    }
    return std::nullopt;
}

void GreedyScheduleBuilder::State::commit_resources(const Group& group) {
    const int length = p.courses[group.course].lesson_length;
    for (auto s : {group.first_lesson, group.second_lesson}) {
        for (int t = s.time; t < s.time + length; ++t) ++rooms[s.day * p.slots_per_day + t];
        auto& daily = teacher_lessons[group.teacher][s.day];
        const auto interval = std::make_pair(s.time, s.time + length);
        daily.insert(std::lower_bound(daily.begin(), daily.end(), interval), interval);
        occupy_interval(occupied[s.day], s.time, s.time + length);
    }
}
}  // namespace school_timetable::construction
