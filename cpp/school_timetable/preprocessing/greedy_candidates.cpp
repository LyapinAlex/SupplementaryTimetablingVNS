#include "school_timetable/preprocessing/greedy_candidates.hpp"
#include "school_timetable/model/problem.hpp"

#include <algorithm>

#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace school_timetable::construction {

GeneratedCandidates generate_greedy_candidates(const ProblemInstance& p) {
    if (p.days <= 0 || p.slots_per_day <= 0 ||
        static_cast<long long>(p.days) * p.slots_per_day > std::numeric_limits<int>::max() ||
        p.teacher_count < 0 || p.room_count < 0 || p.g_min <= 0 || p.g_max < p.g_min ||
        p.teacher_max_day_span <= 0 || p.teacher_break < 0 || p.max_groups_per_course <= 0 ||
        p.group_penalties.size() != p.courses.size()) {
        throw std::invalid_argument("invalid greedy construction dimensions or limits");
    }
    const auto horizon = static_cast<std::size_t>(p.days * p.slots_per_day);
    GeneratedCandidates result;
    result.student_candidates.resize(p.students.size());
    std::vector<std::vector<std::vector<StudentId>>> at_start(
        p.courses.size(), std::vector<std::vector<StudentId>>(horizon));
    for (CourseId k = 0; k < p.courses.size(); ++k) {
        const auto& course = p.courses[k];
        if (course.id != k || course.lesson_length <= 0 || course.lesson_length > p.slots_per_day ||
            p.group_penalties[k].size() != static_cast<std::size_t>(p.max_groups_per_course) ||
            !std::all_of(p.group_penalties[k].begin(), p.group_penalties[k].end(),
                         [](double value) { return std::isfinite(value); })) {
            throw std::invalid_argument("invalid course or group penalty table");
        }
    }
    for (StudentId j = 0; j < p.students.size(); ++j) {
        const auto& student = p.students[j];
        if (student.id != j || student.course >= p.courses.size()) {
            throw std::invalid_argument("student ids must match indices and courses must exist");
        }
        for (const int h : student.availability) {
            if (h < 0 || static_cast<std::size_t>(h) >= horizon) {
                throw std::invalid_argument("student availability is outside the planning horizon");
            }
            at_start[student.course][h].push_back(j);
        }
    }
    // A student's availability is fixed. GFP, Management and SHAKE use the
    // same J_lp and the same canonical ordering of non-adjacent lesson days.
    for (const auto& course : p.courses) {
        const auto& starts = at_start[course.id];
        const auto minimum = static_cast<std::size_t>(p.g_min);
        for (int a = 0; a < p.days * p.slots_per_day; ++a) {
            const DateTimeSlot first{a / p.slots_per_day, a % p.slots_per_day};
            if (starts[a].size() < minimum || first.time > p.slots_per_day - course.lesson_length) continue;
            for (int b = a + 1; b < p.days * p.slots_per_day; ++b) {
                const DateTimeSlot second{b / p.slots_per_day, b % p.slots_per_day};
                if (second.day - first.day <= 1 || starts[b].size() < minimum ||
                    second.time > p.slots_per_day - course.lesson_length) continue;
                GreedyCandidate pair{course.id, {first, second}, {}};
                std::set_intersection(starts[a].begin(), starts[a].end(), starts[b].begin(), starts[b].end(),
                                      std::back_inserter(pair.students));
                if (pair.students.size() < minimum) continue;
                for (auto student : pair.students)
                    result.student_candidates[student].push_back(result.candidates.size());
                result.candidates.push_back(std::move(pair));
            }
        }
    }
    return result;
}

}  // namespace school_timetable::construction
