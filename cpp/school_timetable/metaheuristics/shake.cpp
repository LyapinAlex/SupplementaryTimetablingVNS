#include "school_timetable/metaheuristics/shake.hpp"
#include "school_timetable/metaheuristics/detail/search_context.hpp"
#include "school_timetable/metaheuristics/detail/rdg_weights.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace school_timetable {

Solution search_detail::shake_with_potential(const ProblemInstance&, const Solution& source,
    double removal_rate, std::mt19937_64& random, ShakeResult* result,
    const PotentialContext& context, double theta, std::vector<diagnostics::RdgRemovalTrace>* trace) {
    if (!(removal_rate > 0.0 && removal_rate <= 1.0) || !(theta >= 0.0 && theta <= 1.0))
        throw std::invalid_argument("invalid SHAKE removal rate or theta");
    if (trace) trace->clear();
    const auto count = static_cast<std::size_t>(std::ceil(removal_rate * source.groups().size()));
    Solution working = source;
    std::size_t removed_students{};
    for (std::size_t step = 0; step < count; ++step) {
        std::vector<std::pair<GroupId, double>> weights;
        if (theta == 0.0 && !trace) {
            for (const auto& [id, group] : working.groups()) weights.emplace_back(id, 0.0);
        } else {
            weights = context.group_weights(working);
        }
        // Keep the draw independent of unordered_map iteration order.
        std::sort(weights.begin(), weights.end());
        std::vector<double> potentials;
        potentials.reserve(weights.size());
        for (const auto& [id, value] : weights) potentials.push_back(value);
        const auto probabilities = rdg_theta_probabilities(potentials, theta);
        const auto total = std::accumulate(probabilities.begin(), probabilities.end(), 0.0);
        const auto draw = std::uniform_real_distribution<double>(0.0, total)(random);
        double cumulative{};
        GroupId chosen = weights.back().first;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            cumulative += probabilities[i];
            if (draw < cumulative) {
                chosen = weights[i].first;
                break;
            }
        }
        if (trace) {
            diagnostics::RdgRemovalTrace snapshot{step + 1, theta, chosen, {}};
            for (std::size_t i = 0; i < weights.size(); ++i) {
                const auto& group = working.groups().at(weights[i].first);
                snapshot.groups.push_back({group.id, group.course, group.teacher, group.students.size(),
                                           weights[i].second, probabilities[i] / total});
            }
            trace->push_back(std::move(snapshot));
        }
        removed_students += working.groups().at(chosen).students.size();
        if (!working.remove_group(chosen)) throw std::logic_error("SHAKE selected an absent group");
    }
    if (result) *result = {count, "ok", removed_students};
    return working;
}

Solution shake(const ProblemInstance& problem, const Solution& source, double rate,
               std::mt19937_64& random, ShakeResult* result, double theta) {
    return search_detail::shake_with_potential(problem, source, rate, random, result,
                                               search_detail::PotentialContext(problem), theta);
}
}  // namespace school_timetable
