#pragma once

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace school_timetable::management_detail {

inline std::int64_t checked_add(std::int64_t a, std::int64_t b) {
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    if ((b > 0 && a > high - b) || (b < 0 && a < low - b))
        throw std::overflow_error("management integer addition overflow");
    return a + b;
}

inline std::int64_t checked_subtract(std::int64_t a, std::int64_t b) {
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    if ((b > 0 && a < low + b) || (b < 0 && a > high + b))
        throw std::overflow_error("management integer subtraction overflow");
    return a - b;
}

// The multiplier is a capacity, and must therefore be nonnegative.
inline std::int64_t checked_multiply(std::int64_t cost, std::int64_t capacity) {
    if (capacity < 0) throw std::invalid_argument("negative capacity multiplier");
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    if (capacity != 0 && ((cost > 0 && cost > high / capacity) ||
                          (cost < 0 && cost < low / capacity)))
        throw std::overflow_error("management integer multiplication overflow");
    return cost * capacity;
}

}  // namespace school_timetable::management_detail
