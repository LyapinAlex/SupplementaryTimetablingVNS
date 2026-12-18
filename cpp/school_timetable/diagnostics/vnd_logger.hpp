#pragma once

#include "school_timetable/diagnostics/timing.hpp"
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace school_timetable::diagnostics {

// One accumulator per VND invocation, independent of optional profiling.
// A run is a complete sweep over a neighborhood's parameters. Only finish
// emits output: one summary line, flushed immediately. Unused types are omitted.
class VndLogger {
public:
    VndLogger(std::ostream& output, Clock::time_point started, std::vector<std::string> neighborhoods);
    // Selected objective gain is measured before the subsequent management.
    // Success also includes potential-only moves accepted by the VND criterion.
    void record(std::size_t neighborhood, double before, double after, bool improved, Clock::duration duration);
    std::string finish(double objective_before, double objective_after, double potential_before,
                       double potential_after, Clock::time_point now,
                       const std::string& policy = "",
                       bool print_summary = true) const;

private:
    struct Entry {
        std::string name;
        std::size_t runs{};
        std::size_t improvements{};
        double seconds{};
        double gain{};
    };
    std::ostream& output_;
    Clock::time_point started_;
    std::vector<Entry> entries_;
};

}  // namespace school_timetable::diagnostics
