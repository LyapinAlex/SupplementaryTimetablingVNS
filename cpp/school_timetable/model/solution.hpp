#pragma once

#include <optional>
#include <string>
#include <unordered_map>

#include "school_timetable/model/problem.hpp"
#include "school_timetable/model/group.hpp"

namespace school_timetable {

class Solution {
public:
    explicit Solution(const ProblemInstance& problem)
        : problem_(problem), assignment_(problem.students.size()), teacher_days_off_(problem.teacher_count, -1) {}
    Solution(const Solution&) = default;
    Solution(Solution&&) noexcept = default;
    Solution& operator=(const Solution& other);
    Solution& operator=(Solution&& other) noexcept;
    bool add_group(const Group& group, std::string* reason = nullptr);
    bool remove_group(GroupId id, std::string* reason = nullptr);
    void clear_groups();
    void set_day_off(TeacherId teacher, int day);
    int day_off(TeacherId teacher) const;
    const std::unordered_map<GroupId, Group>& groups() const { return groups_; }
    const std::vector<std::optional<GroupId>>& assignments() const { return assignment_; }
    double objective() const { return objective_; }

private:
    bool locally_valid(const Group& group, std::string* reason) const;
    const ProblemInstance& problem_;
    std::unordered_map<GroupId, Group> groups_;
    std::vector<std::optional<GroupId>> assignment_;
    std::vector<int> teacher_days_off_;
    double objective_{};
};
}  // namespace school_timetable
