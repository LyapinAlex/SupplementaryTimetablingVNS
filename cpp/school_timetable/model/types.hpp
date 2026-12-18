#pragma once

#include <cstddef>
#include <unordered_set>

namespace school_timetable {

using StudentId = std::size_t;
using CourseId = std::size_t;
using TeacherId = std::size_t;
using GroupId = std::size_t;

struct DateTimeSlot { int day{}; int time{}; };
struct Student { StudentId id{}; CourseId course{}; std::unordered_set<int> availability; };
struct Course { CourseId id{}; int lesson_length{}; };

}  // namespace school_timetable
