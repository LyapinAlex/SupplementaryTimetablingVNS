#include "school_timetable/model/solution.hpp"
#include "school_timetable/validation/feasibility.hpp"
#include <algorithm>

namespace school_timetable {

bool Solution::locally_valid(const Group& group, std::string* reason) const {
    if (group.teacher >= static_cast<TeacherId>(problem_.teacher_count) || group.course >= problem_.courses.size()) {
        if (reason) *reason = "group has invalid course or teacher"; return false;
    }
    if (teacher_days_off_[group.teacher] == group.first_lesson.day || teacher_days_off_[group.teacher] == group.second_lesson.day) {
        if (reason) *reason = "teacher day off"; return false;
    }
    std::vector<Group> all;
    all.reserve(groups_.size() + 1);
    for (const auto& [id, existing] : groups_) all.push_back(existing);
    all.push_back(group);
    const auto result = validate_solution(problem_, all);
    if (!result.feasible()) { if (reason) *reason = result.violations.front(); return false; }
    return true;
}
bool Solution::add_group(const Group& group, std::string* reason) {
    if (groups_.count(group.id)) { if (reason) *reason = "group id already exists"; return false; }
    if (!locally_valid(group, reason)) return false;
    for (auto id : group.students) if (assignment_[id]) { if (reason) *reason = "student already assigned"; return false; }
    groups_.emplace(group.id, group);
    for (auto id : group.students) assignment_[id] = group.id;
    objective_ += static_cast<double>(group.students.size()) - group.penalty;
    return true;
}
Solution& Solution::operator=(const Solution& other) {
    if (this == &other) return *this;
    groups_ = other.groups_;
    assignment_ = other.assignment_;
    teacher_days_off_ = other.teacher_days_off_;
    objective_ = other.objective_;
    return *this;
}
Solution& Solution::operator=(Solution&& other) noexcept {
    if (this == &other) return *this;
    groups_ = std::move(other.groups_);
    assignment_ = std::move(other.assignment_);
    teacher_days_off_ = std::move(other.teacher_days_off_);
    objective_ = other.objective_;
    return *this;
}
bool Solution::remove_group(GroupId id, std::string* reason) {
    const auto found = groups_.find(id);
    if (found == groups_.end()) { if (reason) *reason = "group id does not exist"; return false; }
    for (auto student : found->second.students) assignment_[student].reset();
    objective_ -= static_cast<double>(found->second.students.size()) - found->second.penalty;
    groups_.erase(found);
    return true;
}
void Solution::clear_groups() {
    groups_.clear();
    std::fill(assignment_.begin(), assignment_.end(), std::nullopt);
    objective_ = 0.0;
}
void Solution::set_day_off(TeacherId teacher, int day) { teacher_days_off_.at(teacher) = day; }
int Solution::day_off(TeacherId teacher) const { return teacher_days_off_.at(teacher); }

}  // namespace school_timetable
