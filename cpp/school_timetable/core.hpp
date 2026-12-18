#pragma once

// Compatibility umbrella for existing C++ callers and pybind11.
// Implementation modules include their narrow interfaces instead.
#include <algorithm>
#include <random>
#include "school_timetable/model/solution.hpp"
#include "school_timetable/validation/feasibility.hpp"
#include "school_timetable/construction/formation.hpp"
#include "school_timetable/management/management.hpp"
#include "school_timetable/neighborhoods/ntd.hpp"
#include "school_timetable/neighborhoods/ntr.hpp"
#include "school_timetable/neighborhoods/ncr.hpp"
#include "school_timetable/neighborhoods/ntcr.hpp"
#include "school_timetable/metaheuristics/vnd.hpp"
#include "school_timetable/metaheuristics/potential.hpp"
#include "school_timetable/metaheuristics/shake.hpp"
#include "school_timetable/metaheuristics/vns.hpp"
