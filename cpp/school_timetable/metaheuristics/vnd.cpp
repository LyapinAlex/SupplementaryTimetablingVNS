#include "school_timetable/metaheuristics/vnd.hpp"
#include "school_timetable/management/management.hpp"
#include "school_timetable/neighborhoods/ntr.hpp"
#include "school_timetable/neighborhoods/ncr.hpp"
#include "school_timetable/neighborhoods/ntcr.hpp"
#include "school_timetable/neighborhoods/ntd.hpp"
#include "school_timetable/metaheuristics/detail/acceptance.hpp"
#include "school_timetable/metaheuristics/detail/search_context.hpp"
#include "school_timetable/validation/feasibility.hpp"
#include "school_timetable/diagnostics/timing.hpp"
#include "school_timetable/diagnostics/vnd_logger.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace school_timetable {
namespace {
constexpr std::array<const char*, 4> neighborhood_names{"NTR", "NCR", "NTCR", "NTD"};
constexpr const char* policy_name = "paper_gfp_vnd";
}  // namespace

Solution search_detail::vnd_with_potential(const ProblemInstance& problem, const Solution& initial_solution,
    VndTrace* trace, const PotentialContext& context, std::optional<double>* final_potential,
    bool collect_diagnostics, bool print_summary) {
    if (!collect_diagnostics) trace = nullptr;
    const auto started = collect_diagnostics ? diagnostics::Clock::now() : diagnostics::Clock::time_point{};
    std::optional<diagnostics::VndLogger> logger;
    if (collect_diagnostics && (trace || print_summary))
        logger.emplace(std::clog, started, std::vector<std::string>(neighborhood_names.begin(), neighborhood_names.end()));
    if (trace) {
        *trace = {};
        trace->policy = policy_name;
        for (const auto* name : neighborhood_names) trace->neighborhoods.push_back({name});
    }
    if (!validate_solution(problem, initial_solution).feasible())
        throw std::invalid_argument("VND needs a feasible initial solution");
    const double initial_potential = logger ? context.solution_potential(initial_solution) : 0.0;
    Solution current = initial_solution;
    std::optional<double> current_potential;
    std::optional<std::size_t> previous;
    bool previous_improved{};
    for (std::size_t index = 0; index < neighborhood_names.size();) {
        const auto management_started = trace ? diagnostics::Clock::now() : diagnostics::Clock::time_point{};
        // Management guarantees a nondecreasing objective. Adopt its result
        // even at equal objective, since student assignments can change.
        current = management(problem, current);
        current_potential.reset();
        if (trace) {
            ++trace->management_calls;
            trace->management_seconds += diagnostics::elapsed_seconds(management_started);
        }
        const auto neighborhood_started = logger ? diagnostics::Clock::now() : diagnostics::Clock::time_point{};
        auto* metrics = trace ? &trace->neighborhoods[index] : nullptr;
        if (metrics) ++metrics->passes;
        std::optional<Solution> best;
        std::optional<double> best_potential;
        auto consider = [&](std::optional<Solution> candidate) {
            if (metrics) {
                ++metrics->candidates_considered;
                if (candidate) ++metrics->feasible_candidates;
            }
            std::optional<double> candidate_potential;
            if (candidate && search_detail::is_better(context, *candidate, candidate_potential, current, current_potential) &&
                (!best || search_detail::is_better(context, *candidate, candidate_potential, *best, best_potential))) {
                best = std::move(candidate);
                best_potential = candidate_potential;
            }
        };
        const auto teachers = static_cast<TeacherId>(problem.teacher_count);
        if (index == 0) {
            for (TeacherId i = 0; i < teachers; ++i)
                for (int day = 0; day < problem.days; ++day)
                    consider(ntr(problem, current, i, day));
        } else if (index == 1) {
            for (CourseId l = 0; l < problem.courses.size(); ++l)
                for (int day = 0; day < problem.days; ++day)
                    consider(ncr(problem, current, l, day));
        } else if (index == 2) {
            for (TeacherId i = 0; i < teachers; ++i)
                for (CourseId l = 0; l < problem.courses.size(); ++l)
                    consider(ntcr(problem, current, i, l));
        } else {
            for (TeacherId i = 0; i < teachers; ++i)
                for (int day = 0; day < problem.days; ++day)
                    if (current.day_off(i) != day) consider(ntd(problem, current, i, day));
        }
        const auto duration = logger ? diagnostics::Clock::now() - neighborhood_started : diagnostics::Clock::duration{};
        const auto seconds = std::chrono::duration<double>(duration).count();
        const bool improved = best.has_value();
        const double before = current.objective();
        const double gain = best ? best->objective() - before : 0;
        if (logger) logger->record(index, before, before + gain, improved, duration);
        if (metrics) {
            metrics->seconds += seconds;
            metrics->objective_gain += gain;
            if (improved) { metrics->improved = true; ++metrics->improving_passes; }
        }
        if (best) {
            current = std::move(*best);
            if (trace) ++trace->restarts;
            current_potential.reset();
        }
        const double realized = current.objective() - before;
        if (metrics) metrics->realized_objective_gain += realized;
        if (trace && previous) {
            auto found = std::find_if(trace->transitions.begin(), trace->transitions.end(), [&](const auto& edge) {
                return edge.from == neighborhood_names[*previous] &&
                    edge.from_improved == previous_improved && edge.to == neighborhood_names[index];
            });
            if (found == trace->transitions.end()) {
                trace->transitions.push_back({neighborhood_names[*previous], previous_improved,
                                              neighborhood_names[index]});
                found = std::prev(trace->transitions.end());
            }
            ++found->runs;
            if (improved) ++found->improving_runs;
            found->seconds += seconds;
            found->objective_gain += gain;
            found->realized_objective_gain += realized;
        }
        previous = index;
        previous_improved = improved;
        index = improved ? 0 : index + 1;
    }
    if ((logger || final_potential) && !current_potential)
        current_potential = context.solution_potential(current);
    if (logger) {
        const auto finished = diagnostics::Clock::now();
        auto summary = logger->finish(initial_solution.objective(), current.objective(), initial_potential,
            *current_potential, finished, policy_name, print_summary);
        if (trace) {
            trace->summary_log = std::move(summary);
            trace->total_seconds = std::chrono::duration<double>(finished - started).count();
        }
    }
    if (final_potential) *final_potential = current_potential;
    return current;
}

Solution vnd(const ProblemInstance& problem, const Solution& initial, VndTrace* trace) {
    return search_detail::vnd_with_potential(problem, initial, trace, search_detail::PotentialContext(problem));
}
}  // namespace school_timetable
