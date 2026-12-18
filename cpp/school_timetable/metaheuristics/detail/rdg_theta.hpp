#pragma once

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace school_timetable::search_detail {

inline bool valid_rdg_theta_bounds(double theta_max, double theta_min) {
    return std::isfinite(theta_max) && std::isfinite(theta_min) &&
           0.0 <= theta_min && theta_min <= theta_max && theta_max <= 1.0;
}

// The first theta_partitions misses visit all bisection points, down to the midpoint.
// The next miss takes the schedule to theta_min.
inline double partitioned_rdg_theta(std::size_t attempts_without_improvement,
                                   double theta_max, double theta_min, std::size_t theta_partitions) {
    if (!valid_rdg_theta_bounds(theta_max, theta_min))
        throw std::invalid_argument("RDG requires 0 <= theta_min <= theta_max <= 1");
    if (attempts_without_improvement == 0) return theta_max;
    if (attempts_without_improvement > theta_partitions) return theta_min;
    const auto exponent = theta_partitions - attempts_without_improvement + 1;
    // Such a small displacement rounds to zero; avoid narrowing a large count.
    if (exponent > static_cast<std::size_t>(std::numeric_limits<int>::max())) return theta_max;
    return theta_max - std::ldexp(theta_max - theta_min, -static_cast<int>(exponent));
}

inline std::vector<double> rdg_theta_values(double theta_max, double theta_min, std::size_t theta_partitions) {
    if (!valid_rdg_theta_bounds(theta_max, theta_min))
        throw std::invalid_argument("RDG requires 0 <= theta_min <= theta_max <= 1");
    std::vector<double> values;
    if (theta_partitions > values.max_size() - 2) throw std::length_error("too many theta partitions");
    values.reserve(theta_partitions + 2);
    for (std::size_t step = 0; step <= theta_partitions; ++step)
        values.push_back(partitioned_rdg_theta(step, theta_max, theta_min, theta_partitions));
    values.push_back(theta_min);
    return values;
}

class RdgThetaSchedule {
public:
    RdgThetaSchedule(double theta_max, double theta_min, std::size_t theta_partitions)
        : theta_max_(theta_max), theta_min_(theta_min), theta_partitions_(theta_partitions) {
        if (!valid_rdg_theta_bounds(theta_max, theta_min))
            throw std::invalid_argument("RDG requires 0 <= theta_min <= theta_max <= 1");
    }

    double theta() const {
        if (!attempts_without_improvement_) return theta_min_;
        return partitioned_rdg_theta(*attempts_without_improvement_, theta_max_, theta_min_, theta_partitions_);
    }

    bool at_last_point() const {
        return !attempts_without_improvement_;
    }

    // Restart at theta_max when VNS starts a new sweep.
    void complete_attempt(bool restart) {
        if (restart) {
            attempts_without_improvement_ = 0;
        } else if (attempts_without_improvement_ == theta_partitions_) {
            attempts_without_improvement_.reset();
        } else if (attempts_without_improvement_) {
            ++*attempts_without_improvement_;
        }
    }

private:
    double theta_max_;
    double theta_min_;
    std::size_t theta_partitions_;
    // The counter is empty once the schedule reaches theta_min.
    std::optional<std::size_t> attempts_without_improvement_{0};
};

}  // namespace school_timetable::search_detail
