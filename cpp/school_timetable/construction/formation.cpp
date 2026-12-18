#include "school_timetable/construction/formation.hpp"
#include "school_timetable/construction/greedy.hpp"

namespace school_timetable {

Solution formation_of_groups(const ProblemInstance& problem, const Solution& initial_solution,
                             ConstructionTrace* trace, const construction::RebuildScope& scope) {
    return construction::GreedyScheduleBuilder(problem, initial_solution, scope, trace).build();
}

}  // namespace school_timetable
