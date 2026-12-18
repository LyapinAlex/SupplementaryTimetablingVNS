#include "school_timetable/metaheuristics/vns.hpp"
#include "school_timetable/metaheuristics/detail/acceptance.hpp"
#include "school_timetable/metaheuristics/detail/rdg_theta.hpp"
#include "school_timetable/metaheuristics/detail/search_context.hpp"
#include "school_timetable/metaheuristics/solution_distance.hpp"
#include "school_timetable/diagnostics/timing.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace school_timetable {

using diagnostics::elapsed_seconds;
using search_detail::is_better;

Solution search_detail::vns_with_rdg_trace(const ProblemInstance& problem, const Solution& initial_solution,
    const SolverOptions& options, SearchResult* result,
    std::vector<diagnostics::RdgIterationTrace>* rdg_trace) {
    if (rdg_trace) rdg_trace->clear();
    if (!options.collect_diagnostics) rdg_trace = nullptr;
    const bool collect_trace = result && options.collect_diagnostics && options.collect_trace;
    const bool collect_checkpoints = options.collect_diagnostics && result;
    const auto started = std::chrono::steady_clock::now();
    auto elapsed = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    };
    if (result) *result = {initial_solution.objective(), initial_solution.objective(), 0.0, "unknown", {}};
    if (!std::isfinite(options.time_limit_seconds) || options.time_limit_seconds < 0 ||
        options.shake_removal_rates.empty() ||
        !search_detail::valid_rdg_theta_bounds(options.theta_max, options.theta_min)) {
        if (result) { result->runtime_seconds = elapsed(); result->status = "invalid_options"; }
        return initial_solution;
    }
    for (double rate : options.shake_removal_rates) if (!(rate > 0.0 && rate <= 1.0)) {
        if (result) { result->runtime_seconds = elapsed(); result->status = "invalid_options"; }
        return initial_solution;
    }
    Solution current = initial_solution;
    Solution best = initial_solution;
    std::optional<search_detail::PotentialContext> context;
    if (options.time_limit_seconds > 0 || collect_checkpoints) context.emplace(problem);
    std::optional<double> best_potential;
    std::mt19937_64 random(options.random_seed);
    std::size_t neighborhood{};
    const auto theta_max = options.theta_max;
    const auto theta_min = options.theta_min;
    search_detail::RdgThetaSchedule theta_schedule(theta_max, theta_min, options.theta_partitions);
    VnsTrace trace;
    std::vector<VnsSolutionMetrics> solution_metrics;
    std::size_t current_checkpoint{};
    const auto record_metrics = [&](const Solution& solution, const Solution& previous, const std::string& stage,
        std::size_t iteration, std::size_t level, double rate,
        double theta, const std::string& status, std::optional<double> potential = std::nullopt,
        std::size_t predecessor = 0, std::optional<bool> accepted = std::nullopt) {
        VnsSolutionMetrics row;
        row.stage = stage;
        row.checkpoint = solution_metrics.size();
        row.predecessor = predecessor;
        row.current_checkpoint = current_checkpoint;
        row.accepted = accepted;
        row.iteration = iteration;
        row.level = level;
        row.elapsed_seconds = elapsed();
        row.removal_rate = rate;
        row.theta = theta;
        row.status = status;
        row.objective = solution.objective();
        row.potential = potential ? *potential : context->solution_potential(solution);
        row.student_distance_from_initial = student_timetable_distance(problem, initial_solution, solution).normalized_distance;
        row.student_distance_from_current = student_timetable_distance(problem, previous, solution).normalized_distance;
        row.teacher_distance_from_initial = teacher_worktime_distance(problem, initial_solution, solution).normalized_distance;
        row.teacher_distance_from_current = teacher_worktime_distance(problem, previous, solution).normalized_distance;
        row.student_timetable = student_timetable_signature(problem, solution);
        row.teacher_work_spans = teacher_worktime_signature(problem, solution);
        row.slots_per_day = problem.slots_per_day;
        row.active_groups = solution.groups().size();
        for (const auto& [id, group] : solution.groups()) {
            row.accepted_students += group.students.size();
            row.group_penalties += group.penalty;
            row.group_sizes.push_back(group.students.size());
        }
        std::sort(row.group_sizes.begin(), row.group_sizes.end());
        row.waiting_students = problem.students.size() - row.accepted_students;
        if (row.active_groups != 0)
            row.average_group_size = static_cast<double>(row.accepted_students) /
                                     static_cast<double>(row.active_groups);
        solution_metrics.push_back(std::move(row));
        return solution_metrics.back().checkpoint;
    };
    if (collect_checkpoints)
        record_metrics(initial_solution, initial_solution, "initial", 0, 0, 0, theta_max, "ok");
    if (options.time_limit_seconds > 0) {
        if (collect_trace) trace.initial_vnd.emplace();
        current = search_detail::vnd_with_potential(problem, initial_solution,
            trace.initial_vnd ? &*trace.initial_vnd : nullptr, *context, &best_potential,
            options.collect_diagnostics, options.print_vnd_summary);
        best = current;
        // The initial VND establishes the record; it does not consume a theta step.
        if (collect_checkpoints)
            current_checkpoint = record_metrics(current, initial_solution, "initial_vnd", 0, 0, 0,
                theta_max, "ok", best_potential, 0, true);
    }
    std::size_t iteration_number{};
    std::size_t last_record_iteration{};
    while (elapsed() < options.time_limit_seconds) {
        ++iteration_number;
        const double theta = theta_schedule.theta();
        const auto level = neighborhood + 1;
        const double removal_rate = options.shake_removal_rates[neighborhood];
        std::optional<VnsIterationTrace> iteration;
        if (collect_trace) {
            iteration.emplace();
            iteration->level = level;
            iteration->removal_rate = removal_rate;
            iteration->objective_before = current.objective();
            iteration->theta = theta;
            iteration->theta_partitions = options.theta_partitions;
            iteration->theta_max = theta_max;
            iteration->theta_min = theta_min;
            iteration->theta_per_level = true;
            iteration->stagnation_before = iteration_number - 1 - last_record_iteration;
            iteration->record_objective_before = best.objective();
        }
        ShakeResult shake_status;
        std::vector<diagnostics::RdgRemovalTrace>* removal_trace = nullptr;
        if (rdg_trace) {
            rdg_trace->push_back({iteration_number, level, current.objective(), {}});
            removal_trace = &rdg_trace->back().removals;
        }
        const auto shake_started = iteration ? diagnostics::Clock::now() : diagnostics::Clock::time_point{};
        Solution shaken = shake_with_potential(problem, current, removal_rate, random, &shake_status,
                                               *context, theta, removal_trace);
        if (iteration) {
            iteration->shake_seconds = elapsed_seconds(shake_started);
            iteration->shake_distance = student_timetable_distance(problem, current, shaken).normalized_distance;
            iteration->removed_groups = shake_status.removed_groups;
            iteration->shake_status = shake_status.status;
        }
        // Capture destruction itself, before VND rebuilds the freed students.
        std::size_t shake_checkpoint{};
        if (collect_checkpoints)
            shake_checkpoint = record_metrics(shaken, current, "shake", iteration_number, level, removal_rate,
                theta, shake_status.status, std::nullopt, current_checkpoint);
        const auto vnd_started = iteration ? diagnostics::Clock::now() : diagnostics::Clock::time_point{};
        std::optional<double> candidate_potential;
        Solution candidate = search_detail::vnd_with_potential(problem, shaken,
            iteration ? &iteration->vnd : nullptr, *context, &candidate_potential,
            options.collect_diagnostics, options.print_vnd_summary);
        if (iteration) {
            iteration->vnd_seconds = elapsed_seconds(vnd_started);
            iteration->candidate_objective = candidate.objective();
            iteration->final_distance = student_timetable_distance(problem, current, candidate).normalized_distance;
        }
        const double delta = candidate.objective() - current.objective();
        const bool accepted = delta >= 0.0;
        const bool record_improved = candidate.objective() > best.objective() + 1e-9;
        if (is_better(*context, candidate, candidate_potential, best, best_potential)) {
            best = candidate;
            best_potential = candidate_potential;
        }
        if (collect_checkpoints) {
            const auto checkpoint = record_metrics(candidate, current, "vnd", iteration_number, level, removal_rate,
                theta, "ok", candidate_potential, shake_checkpoint, accepted);
            if (accepted) current_checkpoint = checkpoint;
        }
        if (accepted) current = std::move(candidate);
        const bool current_improved = delta > 1e-9;
        if (iteration) iteration->accepted = accepted;
        const bool level_exhausted = theta_schedule.at_last_point();
        if (current_improved) neighborhood = 0;
        else if (level_exhausted) neighborhood = (neighborhood + 1) % options.shake_removal_rates.size();
        const double completed_at = iteration ? elapsed() : 0.0;
        theta_schedule.complete_attempt(current_improved || level_exhausted);
        if (iteration) {
            if (record_improved) last_record_iteration = iteration_number;
            iteration->stagnation_after = iteration_number - last_record_iteration;
            iteration->record_improved = record_improved;
            iteration->record_gain = record_improved ? best.objective() - iteration->record_objective_before : 0.0;
            iteration->objective_after = current.objective();
            iteration->record_objective = best.objective();
            iteration->elapsed_seconds = completed_at;
            iteration->theta_after = theta_schedule.theta();
            trace.iterations.push_back(std::move(*iteration));
        }
    }
    trace.total_seconds = elapsed();
    if (result) *result = {initial_solution.objective(), best.objective(), trace.total_seconds, "ok", std::move(trace)};
    if (result) result->solution_metrics = std::move(solution_metrics);
    return best;
}

Solution vns(const ProblemInstance& problem, const Solution& initial_solution,
             const SolverOptions& options, SearchResult* result) {
    return search_detail::vns_with_rdg_trace(problem, initial_solution, options, result, nullptr);
}
}  // namespace school_timetable
