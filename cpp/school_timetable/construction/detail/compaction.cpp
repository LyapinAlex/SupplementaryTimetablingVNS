#include "school_timetable/construction/detail/compaction.hpp"
#include <algorithm>
#include <stdexcept>

namespace school_timetable::construction {

namespace {
long long span(const OccupiedIntervals& intervals) {
    return intervals.empty() ? 0 : intervals.rbegin()->second - intervals.begin()->first;
}
}

void occupy_interval(OccupiedIntervals& intervals, int begin, int end) {
    auto next = intervals.lower_bound(begin);
    if (next != intervals.begin() && std::prev(next)->second >= begin) --next;
    while (next != intervals.end() && next->first <= end) {
        begin = std::min(begin, next->first);
        end = std::max(end, next->second);
        next = intervals.erase(next);
    }
    intervals.emplace(begin, end);
}

CompactionScore compaction_delta(const OccupiedIntervals& intervals, int begin, int end,
                                int slots_per_day, const std::vector<int>& bad_gap) {
    if (begin < 0 || begin >= end || end > slots_per_day ||
        bad_gap.size() != static_cast<std::size_t>(slots_per_day) + 1) {
        throw std::invalid_argument("invalid compaction interval or gap table");
    }
    const long long new_span = intervals.empty() ? end - begin :
        std::max(end, intervals.rbegin()->second) - std::min(begin, intervals.begin()->first);
    // Visit only gaps touched by the insertion, including the two day boundaries.
    auto next = intervals.lower_bound(begin);
    int previous_end = next == intervals.begin() ? 0 : std::prev(next)->second;
    long long hole_delta = 0;
    for (;;) {
        const int next_begin = next == intervals.end() ? slots_per_day : next->first;
        const int cut_begin = std::max(previous_end, begin);
        const int cut_end = std::min(next_begin, end);
        if (cut_begin < cut_end) {
            hole_delta += static_cast<long long>(bad_gap[cut_begin - previous_end]) +
                          bad_gap[next_begin - cut_end] - bad_gap[next_begin - previous_end];
        }
        if (next == intervals.end() || next_begin >= end) break;
        previous_end = next->second;
        ++next;
    }
    return {new_span - span(intervals), hole_delta};
}

}  // namespace school_timetable::construction
