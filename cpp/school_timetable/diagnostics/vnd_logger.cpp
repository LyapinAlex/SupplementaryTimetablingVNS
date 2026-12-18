#include "school_timetable/diagnostics/vnd_logger.hpp"

#include <iomanip>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>
#include <utility>

namespace school_timetable::diagnostics {

VndLogger::VndLogger(std::ostream& output, Clock::time_point started, std::vector<std::string> neighborhoods)
    : output_(output), started_(started) {
    entries_.reserve(neighborhoods.size());
    for (auto& name : neighborhoods) entries_.push_back({std::move(name)});
}

void VndLogger::record(std::size_t neighborhood, double before, double after, bool improved, Clock::duration duration) {
    auto& entry = entries_.at(neighborhood);
    ++entry.runs;
    entry.seconds += std::chrono::duration<double>(duration).count();
    if (improved) { ++entry.improvements; entry.gain += after - before; }
}

std::string VndLogger::finish(double objective_before, double objective_after, double potential_before,
                              double potential_after, Clock::time_point now,
                              const std::string& policy, bool print_summary) const {
    std::ostringstream line;
    line.imbue(std::locale::classic());
    line << "[VND] SUMMARY" << std::fixed << std::setprecision(6)
         << " total_s=" << std::chrono::duration<double>(now - started_).count()
         << std::defaultfloat << std::setprecision(std::numeric_limits<double>::max_digits10)
         << " objective_before=" << objective_before << " objective_after=" << objective_after
         << " objective_delta=" << objective_after - objective_before
         << " potential_before=" << potential_before << " potential_after=" << potential_after
         << " potential_delta=" << potential_after - potential_before;
    if (!policy.empty()) line << " policy=" << policy;
    for (const auto& entry : entries_) {
        if (entry.runs == 0) continue;
        const auto count = static_cast<double>(entry.runs);
        line << ' ' << entry.name << "={runs=" << entry.runs
             << ",improving_runs=" << entry.improvements
             << std::fixed << std::setprecision(6) << ",avg_s=" << (entry.runs ? entry.seconds / count : 0)
             << std::defaultfloat << std::setprecision(std::numeric_limits<double>::max_digits10)
             << ",avg_gain=" << (entry.runs ? entry.gain / count : 0)
             << std::fixed << std::setprecision(6)
             << ",improve_share=" << (entry.runs ? static_cast<double>(entry.improvements) / count : 0) << '}';
    }
    auto result = line.str();
    if (print_summary) output_ << result << '\n' << std::flush;
    return result;
}

}  // namespace school_timetable::diagnostics
