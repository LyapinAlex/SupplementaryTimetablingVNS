#pragma once

#include <chrono>


namespace school_timetable::diagnostics {

using Clock = std::chrono::steady_clock;
inline double elapsed_seconds(const std::chrono::steady_clock::time_point& started) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
}
}  // namespace school_timetable::diagnostics
