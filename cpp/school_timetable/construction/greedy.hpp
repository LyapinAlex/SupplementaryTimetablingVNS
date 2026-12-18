#pragma once

#include <memory>

#include "school_timetable/construction/rebuild_scope.hpp"
#include "school_timetable/construction/detail/compaction.hpp"
#include "school_timetable/model/solution.hpp"
#include "school_timetable/diagnostics/trace.hpp"

namespace school_timetable::construction {

class GreedyScheduleBuilder {
public:
    // Copies the initial solution; callers retain ownership and unchanged state.
    // Throws on invalid input or an internal inconsistency; no-group is a normal result.
    GreedyScheduleBuilder(const ProblemInstance& problem, const Solution& initial,
                          const RebuildScope& scope, ConstructionTrace* trace = nullptr);
    ~GreedyScheduleBuilder();
    Solution build();

private:
    struct State;
    std::unique_ptr<State> state_;
};
}  // namespace school_timetable::construction
