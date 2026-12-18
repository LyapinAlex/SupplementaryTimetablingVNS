#pragma once

#include <vector>

#include "school_timetable/model/types.hpp"

namespace school_timetable {

struct Group {
    GroupId id{}; CourseId course{}; std::vector<StudentId> students;
    DateTimeSlot first_lesson{}; DateTimeSlot second_lesson{}; TeacherId teacher{}; double penalty{}; std::size_t penalty_slot{};
};
}  // namespace school_timetable
