#include "demo_generator.hpp"

#include <algorithm>
#include <array>
#include <random>
#include <vector>

namespace school_timetable::demo {
namespace {

constexpr int kGmin = 2;
constexpr int kGmax = 6;
constexpr int kTeacher = 2;
constexpr int kRoom = 2;
constexpr int kDays = 4;
constexpr int kHoursPerDay = 5;
constexpr int kSlotsPerHour = 4;
constexpr int kSlotsPerDay = kHoursPerDay * kSlotsPerHour;
constexpr std::size_t kStudentCount = 50;
constexpr int kCourseCount = 2;
constexpr int kMaxGroupsPerCourse = 10;

std::array<int, 3> select_days(std::mt19937_64& random) {
    std::array<int, kDays> days{0, 1, 2, 3};
    std::shuffle(days.begin(), days.end(), random);
    return {days[0], days[1], days[2]};
}

void add_available_starts(Student& student, const Course& course, const std::array<int, 3>& days,
                          int central_hour) {
    const int first_hour = std::max(0, central_hour - 1);
    const int last_hour = std::min(kHoursPerDay - 1, central_hour + 1);
    for (const int day : days) {
        for (int hour = first_hour; hour <= last_hour; ++hour) {
            for (int slot_in_hour = 0; slot_in_hour < kSlotsPerHour; ++slot_in_hour) {
                const int start = hour * kSlotsPerHour + slot_in_hour;
                if (start + course.lesson_length <= kSlotsPerDay) {
                    student.availability.insert(day * kSlotsPerDay + start);
                }
            }
        }
    }
}

}  // namespace

ProblemInstance generate_demo_problem(std::uint64_t seed) {
    ProblemInstance problem;
    problem.days = kDays;
    problem.slots_per_day = kSlotsPerDay;
    problem.teacher_count = kTeacher;
    problem.room_count = kRoom;
    problem.g_min = kGmin;
    problem.g_max = kGmax;
    problem.teacher_max_day_span = 4 * kSlotsPerHour;
    problem.teacher_break = 1;
    problem.max_groups_per_course = kMaxGroupsPerCourse;
    problem.courses = {{0, 3}, {1, 5}};
    problem.group_penalties.assign(
        kCourseCount, std::vector<double>(static_cast<std::size_t>(kMaxGroupsPerCourse), 0.0));

    std::mt19937_64 random(seed);
    std::bernoulli_distribution second_course(0.5);
    std::uniform_int_distribution<int> central_hour(0, kHoursPerDay - 1);
    problem.students.reserve(kStudentCount);
    for (StudentId id = 0; id < kStudentCount; ++id) {
        Student student;
        student.id = id;
        student.course = second_course(random) ? 1U : 0U;
        add_available_starts(student, problem.courses[student.course], select_days(random), central_hour(random));
        problem.students.push_back(std::move(student));
    }

    return problem;
}

}  // namespace school_timetable::demo
