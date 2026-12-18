#pragma once

#include <cstdint>

#include "school_timetable/core.hpp"

namespace school_timetable::demo {

// Builds the fixed, reproducible instance used by the standalone C++ demo.
ProblemInstance generate_demo_problem(std::uint64_t seed);

}  // namespace school_timetable::demo
