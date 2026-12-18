#include "school_timetable/model/problem.hpp"

namespace school_timetable {

void ProblemInstance::initialize_time_pairs() {
    time_pairs_initialized_ = false;
    candidates_ = construction::generate_greedy_candidates(*this);
    time_pairs_initialized_ = true;
}

}  // namespace school_timetable
