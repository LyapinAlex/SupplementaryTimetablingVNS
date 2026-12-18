#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <array>

namespace school_timetable {

struct GreedyMetrics {
    std::size_t groups_created{};
    std::size_t candidates_examined{};
    std::size_t candidates_removed_by_students{};
    std::size_t candidates_removed_by_resources{};
    std::size_t student_candidate_edges_processed{};
    std::size_t candidate_updates{};
    std::size_t student_potentials_evaluated{};
    std::size_t max_top_bucket_size{};
    double preprocessing_seconds{};
    double course_selection_seconds{};
    double candidate_selection_seconds{};
    double compaction_seconds{};
    double student_selection_seconds{};
    double update_seconds{};
};
struct ConstructionTrace {
    double total_seconds{};
    std::size_t available_starts{};
    std::size_t formation_pairs{};
    std::size_t groups_added{};
    std::optional<GreedyMetrics> greedy;
};
struct VndNeighborhoodTrace {
    std::string name;
    double seconds{};
    std::size_t passes{};
    std::size_t candidates_considered{};
    std::size_t feasible_candidates{};
    bool improved{};
    std::size_t improving_passes{};
    double objective_gain{};
    double realized_objective_gain{};
};
struct VndTransitionTrace {
    std::string from;
    bool from_improved{};
    std::string to;
    std::size_t runs{};
    std::size_t improving_runs{};
    double seconds{};
    double objective_gain{};
    double realized_objective_gain{};
};
struct VndTrace {
    double total_seconds{};
    double management_seconds{};
    std::size_t management_calls{};
    std::size_t restarts{};
    std::vector<VndNeighborhoodTrace> neighborhoods;
    std::string summary_log;
    std::string policy;
    std::vector<VndTransitionTrace> transitions;
};
struct VnsIterationTrace {
    std::size_t level{};
    double removal_rate{};
    double objective_before{};
    double objective_after{};
    double shake_seconds{};
    double vnd_seconds{};
    std::size_t removed_groups{};
    std::string shake_status;
    bool accepted{};
    VndTrace vnd;
    double elapsed_seconds{};
    double record_objective{};
    std::optional<double> candidate_objective;
    double shake_distance{};
    std::optional<double> final_distance;
    double theta{};
    double theta_after{};
    std::size_t theta_partitions{};
    double theta_max{};
    double theta_min{};
    bool theta_per_level{};
    // Full streak since the last strict improvement of the best objective.
    std::size_t stagnation_before{};
    std::size_t stagnation_after{};
    double record_objective_before{};
    bool record_improved{};
    double record_gain{};
};
struct VnsTrace {
    double total_seconds{};
    std::vector<VnsIterationTrace> iterations;
    std::optional<VndTrace> initial_vnd;
};
// Scalar checkpoints retain diagnostics without keeping entire search solutions.
// level=iteration=0 identifies initialization; SHAKE levels start at one.
struct VnsSolutionMetrics {
    std::string stage;
    std::size_t iteration{};
    std::size_t level{};
    double elapsed_seconds{};
    double removal_rate{};
    double theta{};
    std::string status;
    double objective{};
    double potential{};
    double group_penalties{};
    std::size_t accepted_students{};
    std::size_t waiting_students{};
    std::size_t active_groups{};
    std::vector<std::size_t> group_sizes;
    double average_group_size{};
    double student_distance_from_initial{};
    double student_distance_from_current{};
    double teacher_distance_from_initial{};
    double teacher_distance_from_current{};
    std::size_t checkpoint{};
    std::size_t predecessor{};
    std::size_t current_checkpoint{};
    std::optional<bool> accepted;
    // Canonical observations for pairwise visualization, not a mutable search state.
    std::vector<std::array<std::int64_t, 2>> student_timetable;
    std::vector<std::array<int, 2>> teacher_work_spans;
    int slots_per_day{};
};
struct SearchResult {
    double initial_objective{};
    double best_objective{};
    double runtime_seconds{};
    std::string status;
    VnsTrace trace;
    // Collected for a requested result when collect_diagnostics is enabled.
    std::vector<VnsSolutionMetrics> solution_metrics;
};

}  // namespace school_timetable
