#pragma once

#include <map>
#include <vector>


namespace school_timetable::construction {

// School-wide occupied union for one day. Touching intervals are merged.
// These helpers also make compaction independently testable.
using OccupiedIntervals = std::map<int, int>;  // begin -> exclusive end
struct CompactionScore {
    long long span{};
    long long hole{};
};
void occupy_interval(OccupiedIntervals& intervals, int begin, int end);
CompactionScore compaction_delta(const OccupiedIntervals& intervals, int begin, int end,
                                int slots_per_day, const std::vector<int>& bad_gap);

}  // namespace school_timetable::construction
