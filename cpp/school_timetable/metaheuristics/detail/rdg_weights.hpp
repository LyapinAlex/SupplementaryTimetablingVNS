#pragma once

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace school_timetable::search_detail {

inline std::vector<double> rdg_theta_probabilities(const std::vector<double>& potentials, double theta) {
    if (!(theta >= 0.0 && theta <= 1.0)) throw std::invalid_argument("RDG theta must be in [0, 1]");
    if (potentials.empty()) throw std::invalid_argument("RDG sampling needs a group");
    double maximum{};
    for (const auto potential : potentials) {
        if (!std::isfinite(potential) || potential < 0.0)
            throw std::invalid_argument("RDG potentials must be finite and nonnegative");
        maximum = std::max(maximum, potential);
    }
    std::vector<double> probabilities(potentials.size());
    const double uniform = 1.0 / static_cast<double>(potentials.size());
    if (maximum == 0.0) {
        std::fill(probabilities.begin(), probabilities.end(), uniform);
        return probabilities;
    }
    // Scale before summation so even finite extreme potentials can be mixed.
    for (std::size_t index = 0; index < potentials.size(); ++index)
        probabilities[index] = potentials[index] / maximum;
    const double total = std::accumulate(probabilities.begin(), probabilities.end(), 0.0);
    for (auto& probability : probabilities)
        probability = theta * (probability / total) + (1.0 - theta) * uniform;
    return probabilities;
}

}  // namespace school_timetable::search_detail
