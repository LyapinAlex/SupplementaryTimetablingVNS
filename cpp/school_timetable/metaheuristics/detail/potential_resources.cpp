#include "school_timetable/metaheuristics/detail/potential_resources.hpp"
#include <algorithm>

namespace school_timetable::search_detail {
namespace {
bool fits(const ProblemInstance& p, DateTimeSlot s, int length) {
    return s.day >= 0 && s.day < p.days && s.time >= 0 && length > 0 &&
           s.time <= p.slots_per_day - length;
}
}

std::vector<int> PotentialResources::room_prefix(const std::vector<int>& used) const {
    std::vector<int> prefix(used.size() + 1);
    for (std::size_t t = 0; t < used.size(); ++t) prefix[t + 1] = prefix[t] + (used[t] >= p_.room_count);
    return prefix;
}

std::vector<std::uint8_t> PotentialResources::daily_availability(
    TeacherId teacher, int day, int length, const std::vector<PotentialLesson>& lessons) const {
    std::vector<std::uint8_t> result(static_cast<std::size_t>(p_.slots_per_day));
    if (solution_.day_off(teacher) == day || length <= 0 || length > p_.slots_per_day) return result;
    // Preserve the old full-day rejection even if a caller supplies a day whose
    // existing lessons already violate a break or the workday span.
    for (std::size_t k = 1; k < lessons.size(); ++k) {
        if (lessons[k].start < lessons[k - 1].end ||
            lessons[k].start - lessons[k - 1].end < p_.teacher_break) return result;
    }
    if (!lessons.empty() && lessons.back().end - lessons.front().start > p_.teacher_max_day_span) return result;
    for (int start = 0; start <= p_.slots_per_day - length; ++start) {
        const int end = start + length;
        const auto next = std::lower_bound(lessons.begin(), lessons.end(), start,
            [](const PotentialLesson& lesson, int time) { return lesson.start < time; });
        if (next != lessons.end() && (end > next->start || next->start - end < p_.teacher_break)) continue;
        if (next != lessons.begin()) {
            const auto& previous = *(next - 1);
            if (previous.end > start || start - previous.end < p_.teacher_break) continue;
        }
        const int first = lessons.empty() ? start : std::min(start, lessons.front().start);
        const int last = lessons.empty() ? end : std::max(end, lessons.back().end);
        if (last - first <= p_.teacher_max_day_span) result[static_cast<std::size_t>(start)] = 1;
    }
    return result;
}

PotentialResources::PotentialResources(const ProblemInstance& p, const Solution& solution,
                                       const std::vector<int>& lengths)
    : p_(p), solution_(solution), lengths_(lengths) {
    if (p.days <= 0 || p.slots_per_day <= 0) return;
    rooms_.resize(p.days, std::vector<int>(p.slots_per_day));
    room_prefix_.resize(p.days);
    lessons_.resize(p.teacher_count, std::vector<std::vector<PotentialLesson>>(p.days));
    work_days_.resize(p.teacher_count);
    for (const auto& [id, group] : solution.groups()) {
        const int length = p.courses[group.course].lesson_length;
        for (const auto start : {group.first_lesson, group.second_lesson}) {
            if (!fits(p, start, length)) continue;
            for (int t = start.time; t < start.time + length; ++t) ++rooms_[start.day][t];
            if (group.teacher < lessons_.size()) lessons_[group.teacher][start.day].push_back({start.time, start.time + length, id});
        }
    }
    for (int day = 0; day < p.days; ++day) room_prefix_[day] = room_prefix(rooms_[day]);
    const auto horizon = static_cast<std::size_t>(p.days) * p.slots_per_day;
    available_.resize(lengths.size(), std::vector<std::uint8_t>(horizon * p.teacher_count));
    for (TeacherId teacher = 0; teacher < lessons_.size(); ++teacher) {
        for (int day = 0; day < p.days; ++day) {
            auto& daily = lessons_[teacher][day];
            std::sort(daily.begin(), daily.end(), [](const auto& a, const auto& b) {
                return a.start == b.start ? a.end < b.end : a.start < b.start;
            });
            if (!daily.empty()) ++work_days_[teacher];
            for (std::size_t li = 0; li < lengths.size(); ++li) {
                const auto row = daily_availability(teacher, day, lengths[li], daily);
                std::copy(row.begin(), row.end(), available_[li].begin() + teacher * horizon + day * p.slots_per_day);
            }
        }
    }
}

PotentialResourceView::PotentialResourceView(const PotentialResources& base, const Group* excluded)
    : base_(base) {
    if (!excluded) return;
    const auto teacher = excluded->teacher;
    const int length = base.p_.courses[excluded->course].lesson_length;
    int days = base.work_days_[teacher];
    for (const auto lesson : {excluded->first_lesson, excluded->second_lesson}) {
        ChangedDay day;
        day.day = lesson.day;
        auto rooms = base.rooms_[lesson.day];
        for (int t = lesson.time; t < lesson.time + length; ++t) --rooms[t];
        day.room_prefix = base.room_prefix(rooms);
        for (const auto& other : base.lessons_[teacher][lesson.day]) {
            if (other.group != excluded->id) day.teacher.lessons.push_back(other);
        }
        if (day.teacher.lessons.empty()) --days;
        for (const auto candidate_length : base.lengths_) {
            day.teacher.available.push_back(base.daily_availability(
                teacher, lesson.day, candidate_length, day.teacher.lessons));
        }
        changed_.push_back(std::move(day));
    }
    released_teacher_ = teacher;
    remaining_days_ = days;
}

const PotentialResourceView::ChangedTeacherDay* PotentialResourceView::changed_teacher_day(TeacherId teacher, int day) const {
    if (teacher == released_teacher_) {
        if (const auto* changed = changed_day(day)) return &changed->teacher;
    }
    return nullptr;
}

const PotentialResourceView::ChangedDay* PotentialResourceView::changed_day(int day) const {
    for (const auto& changed : changed_) if (changed.day == day) return &changed;
    return nullptr;
}

bool PotentialResourceView::room_available(DateTimeSlot start, int length) const {
    const auto* changed = changed_day(start.day);
    const auto& prefix = changed ? changed->room_prefix : base_.room_prefix_[start.day];
    return prefix[start.time + length] == prefix[start.time];
}

bool PotentialResourceView::teacher_available(TeacherId teacher, DateTimeSlot start, std::size_t li) const {
    if (const auto* day = changed_teacher_day(teacher, start.day)) return day->available[li][start.time] != 0;
    const auto horizon = static_cast<std::size_t>(base_.p_.days) * base_.p_.slots_per_day;
    return base_.available_[li][teacher * horizon + start.day * base_.p_.slots_per_day + start.time] != 0;
}

bool PotentialResourceView::working_day(TeacherId teacher, int day) const {
    if (const auto* changed = changed_teacher_day(teacher, day)) return !changed->lessons.empty();
    return !base_.lessons_[teacher][day].empty();
}

bool PotentialResourceView::pair_feasible(const construction::GreedyCandidate& pair, std::size_t li) const {
    const auto a = pair.lessons[0], b = pair.lessons[1];
    const int length = base_.lengths_[li];
    if (!room_available(a, length) || !room_available(b, length)) return false;
    for (TeacherId teacher = 0; teacher < base_.lessons_.size(); ++teacher) {
        if (!teacher_available(teacher, a, li) || !teacher_available(teacher, b, li)) continue;
        const int days = teacher == released_teacher_ ? remaining_days_ : base_.work_days_[teacher];
        if (days + !working_day(teacher, a.day) + !working_day(teacher, b.day) <= base_.p_.days - 1) return true;
    }
    return false;
}

}  // namespace school_timetable::search_detail
