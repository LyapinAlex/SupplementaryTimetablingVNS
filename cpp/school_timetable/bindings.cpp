#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "school_timetable/core.hpp"
#include "school_timetable/metaheuristics/detail/rdg_theta.hpp"

namespace py = pybind11;
using namespace school_timetable;

// Solution borrows ProblemInstance. Keep it alive on the solution itself
// because a Python tuple cannot hold a weak reference for keep_alive.
template<class Status>
static py::tuple with_status(const py::object& owner, Solution solution, Status status) {
    auto output = py::cast(std::move(solution));
    py::detail::keep_alive_impl(output, owner);
    return py::make_tuple(output, std::move(status));
}

PYBIND11_MODULE(_core, module) {
    module.def("rdg_theta_values", &search_detail::rdg_theta_values,
        py::arg("theta_max"), py::arg("theta_min"), py::arg("theta_partitions"));
    py::class_<DateTimeSlot>(module, "DateTimeSlot")
        .def(py::init<int, int>()).def_readwrite("day", &DateTimeSlot::day).def_readwrite("time", &DateTimeSlot::time);
    py::class_<Course>(module, "Course").def(py::init<>()).def_readwrite("id", &Course::id).def_readwrite("lesson_length", &Course::lesson_length);
    py::class_<Student>(module, "Student").def(py::init<>()).def_readwrite("id", &Student::id).def_readwrite("course", &Student::course).def_readwrite("availability", &Student::availability);
    py::class_<ProblemInstance>(module, "ProblemInstance")
        .def(py::init<>()).def_readwrite("days", &ProblemInstance::days).def_readwrite("slots_per_day", &ProblemInstance::slots_per_day)
        .def_readwrite("teacher_count", &ProblemInstance::teacher_count).def_readwrite("room_count", &ProblemInstance::room_count)
        .def_readwrite("g_min", &ProblemInstance::g_min).def_readwrite("g_max", &ProblemInstance::g_max)
        .def_readwrite("teacher_max_day_span", &ProblemInstance::teacher_max_day_span).def_readwrite("teacher_break", &ProblemInstance::teacher_break)
        .def_readwrite("courses", &ProblemInstance::courses)
        .def_readwrite("students", &ProblemInstance::students).def_readwrite("max_groups_per_course", &ProblemInstance::max_groups_per_course)
        .def_readwrite("group_penalties", &ProblemInstance::group_penalties)
        .def("initialize_time_pairs", &ProblemInstance::initialize_time_pairs)
        .def_property_readonly("time_pairs_initialized", &ProblemInstance::has_initialized_time_pairs);
    py::class_<Group>(module, "Group").def(py::init<>()).def_readwrite("id", &Group::id).def_readwrite("course", &Group::course)
        .def_readwrite("students", &Group::students).def_readwrite("first_lesson", &Group::first_lesson).def_readwrite("second_lesson", &Group::second_lesson)
        .def_readwrite("teacher", &Group::teacher).def_readwrite("penalty", &Group::penalty).def_readwrite("penalty_slot", &Group::penalty_slot);
    py::class_<ValidationResult>(module, "ValidationResult").def_readonly("violations", &ValidationResult::violations).def_property_readonly("feasible", &ValidationResult::feasible);
    py::class_<ManagementResult>(module, "ManagementResult").def_readonly("optimal", &ManagementResult::optimal).def_readonly("status", &ManagementResult::status);
    py::class_<SolverOptions>(module, "SolverOptions")
        .def(py::init<>())
        .def_readwrite("time_limit_seconds", &SolverOptions::time_limit_seconds)
        .def_readwrite("random_seed", &SolverOptions::random_seed)
        .def_readwrite("shake_removal_rates", &SolverOptions::shake_removal_rates)
        .def_readwrite("collect_trace", &SolverOptions::collect_trace)
        .def_readwrite("collect_diagnostics", &SolverOptions::collect_diagnostics)
        .def_readwrite("print_vnd_summary", &SolverOptions::print_vnd_summary)
        .def_readwrite("theta_max", &SolverOptions::theta_max)
        .def_readwrite("theta_min", &SolverOptions::theta_min)
        .def_readwrite("theta_partitions", &SolverOptions::theta_partitions);
    py::class_<ShakeResult>(module, "ShakeResult")
        .def_readonly("removed_groups", &ShakeResult::removed_groups)
        .def_readonly("removed_students", &ShakeResult::removed_students)
        .def_readonly("status", &ShakeResult::status);
    py::class_<GreedyMetrics>(module, "GreedyMetrics")
        .def_readonly("groups_created", &GreedyMetrics::groups_created)
        .def_readonly("candidates_examined", &GreedyMetrics::candidates_examined)
        .def_readonly("candidates_removed_by_students", &GreedyMetrics::candidates_removed_by_students)
        .def_readonly("candidates_removed_by_resources", &GreedyMetrics::candidates_removed_by_resources)
        .def_readonly("student_candidate_edges_processed", &GreedyMetrics::student_candidate_edges_processed)
        .def_readonly("candidate_updates", &GreedyMetrics::candidate_updates)
        .def_readonly("student_potentials_evaluated", &GreedyMetrics::student_potentials_evaluated)
        .def_readonly("max_top_bucket_size", &GreedyMetrics::max_top_bucket_size)
        .def_readonly("preprocessing_seconds", &GreedyMetrics::preprocessing_seconds)
        .def_readonly("course_selection_seconds", &GreedyMetrics::course_selection_seconds)
        .def_readonly("candidate_selection_seconds", &GreedyMetrics::candidate_selection_seconds)
        .def_readonly("compaction_seconds", &GreedyMetrics::compaction_seconds)
        .def_readonly("student_selection_seconds", &GreedyMetrics::student_selection_seconds)
        .def_readonly("update_seconds", &GreedyMetrics::update_seconds);
    py::class_<ConstructionTrace>(module, "ConstructionTrace")
        .def_readonly("total_seconds", &ConstructionTrace::total_seconds)
        .def_readonly("available_starts", &ConstructionTrace::available_starts)
        .def_readonly("formation_pairs", &ConstructionTrace::formation_pairs)
        .def_readonly("groups_added", &ConstructionTrace::groups_added)
        .def_readonly("greedy", &ConstructionTrace::greedy);
    py::class_<VndNeighborhoodTrace>(module, "VndNeighborhoodTrace")
        .def_readonly("name", &VndNeighborhoodTrace::name)
        .def_readonly("seconds", &VndNeighborhoodTrace::seconds)
        .def_readonly("passes", &VndNeighborhoodTrace::passes)
        .def_readonly("candidates_considered", &VndNeighborhoodTrace::candidates_considered)
        .def_readonly("feasible_candidates", &VndNeighborhoodTrace::feasible_candidates)
        .def_readonly("improved", &VndNeighborhoodTrace::improved)
        .def_readonly("improving_passes", &VndNeighborhoodTrace::improving_passes)
        .def_readonly("objective_gain", &VndNeighborhoodTrace::objective_gain)
        .def_readonly("realized_objective_gain", &VndNeighborhoodTrace::realized_objective_gain);
    py::class_<VndTransitionTrace>(module, "VndTransitionTrace")
        .def_readonly("from_name", &VndTransitionTrace::from)
        .def_readonly("from_improved", &VndTransitionTrace::from_improved)
        .def_readonly("to", &VndTransitionTrace::to)
        .def_readonly("runs", &VndTransitionTrace::runs)
        .def_readonly("improving_runs", &VndTransitionTrace::improving_runs)
        .def_readonly("seconds", &VndTransitionTrace::seconds)
        .def_readonly("objective_gain", &VndTransitionTrace::objective_gain)
        .def_readonly("realized_objective_gain", &VndTransitionTrace::realized_objective_gain);
    py::class_<VndTrace>(module, "VndTrace")
        .def_readonly("total_seconds", &VndTrace::total_seconds)
        .def_readonly("management_seconds", &VndTrace::management_seconds)
        .def_readonly("management_calls", &VndTrace::management_calls)
        .def_readonly("restarts", &VndTrace::restarts)
        .def_readonly("neighborhoods", &VndTrace::neighborhoods)
        .def_readonly("summary_log", &VndTrace::summary_log)
        .def_readonly("policy", &VndTrace::policy)
        .def_readonly("transitions", &VndTrace::transitions);
    py::class_<VnsIterationTrace>(module, "VnsIterationTrace")
        .def_readonly("level", &VnsIterationTrace::level)
        .def_readonly("removal_rate", &VnsIterationTrace::removal_rate)
        .def_readonly("objective_before", &VnsIterationTrace::objective_before)
        .def_readonly("objective_after", &VnsIterationTrace::objective_after)
        .def_readonly("shake_seconds", &VnsIterationTrace::shake_seconds)
        .def_readonly("vnd_seconds", &VnsIterationTrace::vnd_seconds)
        .def_readonly("removed_groups", &VnsIterationTrace::removed_groups)
        .def_readonly("shake_status", &VnsIterationTrace::shake_status)
        .def_readonly("accepted", &VnsIterationTrace::accepted)
        .def_readonly("vnd", &VnsIterationTrace::vnd)
        .def_readonly("elapsed_seconds", &VnsIterationTrace::elapsed_seconds)
        .def_readonly("record_objective", &VnsIterationTrace::record_objective)
        .def_readonly("candidate_objective", &VnsIterationTrace::candidate_objective)
        .def_readonly("shake_distance", &VnsIterationTrace::shake_distance)
        .def_readonly("final_distance", &VnsIterationTrace::final_distance)
        .def_readonly("theta", &VnsIterationTrace::theta)
        .def_readonly("theta_after", &VnsIterationTrace::theta_after)
        .def_readonly("theta_partitions", &VnsIterationTrace::theta_partitions)
        .def_readonly("theta_max", &VnsIterationTrace::theta_max)
        .def_readonly("theta_min", &VnsIterationTrace::theta_min)
        .def_readonly("theta_per_level", &VnsIterationTrace::theta_per_level)
        .def_readonly("stagnation_before", &VnsIterationTrace::stagnation_before)
        .def_readonly("stagnation_after", &VnsIterationTrace::stagnation_after)
        .def_readonly("record_objective_before", &VnsIterationTrace::record_objective_before)
        .def_readonly("record_improved", &VnsIterationTrace::record_improved)
        .def_readonly("record_gain", &VnsIterationTrace::record_gain);
    py::class_<VnsTrace>(module, "VnsTrace")
        .def_readonly("total_seconds", &VnsTrace::total_seconds)
        .def_readonly("iterations", &VnsTrace::iterations)
        .def_readonly("initial_vnd", &VnsTrace::initial_vnd);
    py::class_<VnsSolutionMetrics>(module, "VnsSolutionMetrics")
        .def_readonly("stage", &VnsSolutionMetrics::stage)
        .def_readonly("iteration", &VnsSolutionMetrics::iteration)
        .def_readonly("level", &VnsSolutionMetrics::level)
        .def_readonly("elapsed_seconds", &VnsSolutionMetrics::elapsed_seconds)
        .def_readonly("removal_rate", &VnsSolutionMetrics::removal_rate)
        .def_readonly("theta", &VnsSolutionMetrics::theta)
        .def_readonly("status", &VnsSolutionMetrics::status)
        .def_readonly("objective", &VnsSolutionMetrics::objective)
        .def_readonly("potential", &VnsSolutionMetrics::potential)
        .def_readonly("group_penalties", &VnsSolutionMetrics::group_penalties)
        .def_readonly("accepted_students", &VnsSolutionMetrics::accepted_students)
        .def_readonly("waiting_students", &VnsSolutionMetrics::waiting_students)
        .def_readonly("active_groups", &VnsSolutionMetrics::active_groups)
        .def_readonly("group_sizes", &VnsSolutionMetrics::group_sizes)
        .def_readonly("average_group_size", &VnsSolutionMetrics::average_group_size)
        .def_readonly("student_distance_from_initial", &VnsSolutionMetrics::student_distance_from_initial)
        .def_readonly("student_distance_from_current", &VnsSolutionMetrics::student_distance_from_current)
        .def_readonly("teacher_distance_from_initial", &VnsSolutionMetrics::teacher_distance_from_initial)
        .def_readonly("teacher_distance_from_current", &VnsSolutionMetrics::teacher_distance_from_current)
        .def_readonly("checkpoint", &VnsSolutionMetrics::checkpoint)
        .def_readonly("predecessor", &VnsSolutionMetrics::predecessor)
        .def_readonly("current_checkpoint", &VnsSolutionMetrics::current_checkpoint)
        .def_readonly("accepted", &VnsSolutionMetrics::accepted)
        .def_readonly("student_timetable", &VnsSolutionMetrics::student_timetable)
        .def_readonly("teacher_work_spans", &VnsSolutionMetrics::teacher_work_spans)
        .def_readonly("slots_per_day", &VnsSolutionMetrics::slots_per_day);
    py::class_<SearchResult>(module, "SearchResult")
        .def_readonly("initial_objective", &SearchResult::initial_objective)
        .def_readonly("best_objective", &SearchResult::best_objective)
        .def_readonly("runtime_seconds", &SearchResult::runtime_seconds)
        .def_readonly("status", &SearchResult::status)
        .def_readonly("trace", &SearchResult::trace)
        .def_readonly("solution_metrics", &SearchResult::solution_metrics);
    py::class_<Solution>(module, "Solution").def(py::init<const ProblemInstance&>(), py::keep_alive<1, 2>())
        .def("add_group", [](Solution& s, const Group& g) { std::string reason; return py::make_tuple(s.add_group(g, &reason), reason); })
        .def("remove_group", [](Solution& s, GroupId id) { std::string reason; return py::make_tuple(s.remove_group(id, &reason), reason); })
        .def("set_day_off", &Solution::set_day_off).def("day_off", &Solution::day_off)
        .def_property_readonly("objective", &Solution::objective)
        .def_property_readonly("groups", [](const Solution& s) { std::vector<Group> groups; for (const auto& [_, group] : s.groups()) groups.push_back(group); std::sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) { return a.id < b.id; }); return groups; })
        .def_property_readonly("assignments", &Solution::assignments);
    module.def("validate_solution", static_cast<ValidationResult (*)(const ProblemInstance&, const std::vector<Group>&)>(&validate_solution));
    module.def("validate_solution_state", static_cast<ValidationResult (*)(const ProblemInstance&, const Solution&)>(&validate_solution));
    module.def("formation_of_groups", [](const ProblemInstance& problem, const Solution& solution) {
        return formation_of_groups(problem, solution);
    }, py::keep_alive<0, 1>());
    module.def("formation_of_groups_with_trace", [](py::object owner, const Solution& solution) {
        ConstructionTrace trace;
        auto built = formation_of_groups(owner.cast<const ProblemInstance&>(), solution, &trace);
        return with_status(owner, std::move(built), std::move(trace));
    });
    module.def("management", [](py::object owner, const Solution& solution) {
        ManagementResult status;
        auto managed = management(owner.cast<const ProblemInstance&>(), solution, &status);
        return with_status(owner, std::move(managed), std::move(status));
    });
    module.def("ntd", &ntd, py::keep_alive<0, 1>());
    module.def("ntr", &ntr, py::keep_alive<0, 1>());
    module.def("ncr", &ncr, py::keep_alive<0, 1>());
    module.def("ntcr", &ntcr, py::keep_alive<0, 1>());
    module.def("vnd", [](const ProblemInstance& problem, const Solution& solution) {
        return vnd(problem, solution);
    }, py::keep_alive<0, 1>());
    module.def("student_potential", &student_potential);
    module.def("group_potential", &group_potential);
    module.def("solution_potential", &solution_potential);
    module.def("shake", [](py::object owner, const Solution& solution, double rate,
                           std::uint64_t seed, double theta) {
        std::mt19937_64 random(seed);
        ShakeResult result;
        auto shaken = shake(owner.cast<const ProblemInstance&>(), solution, rate, random, &result, theta);
        return with_status(owner, std::move(shaken), std::move(result));
    }, py::arg("problem"), py::arg("solution"), py::arg("rate"), py::arg("seed"), py::arg("theta") = 1.0);
    module.def("vns", [](py::object owner, const Solution& solution, const SolverOptions& options) {
        SearchResult result;
        auto solved = vns(owner.cast<const ProblemInstance&>(), solution, options, &result);
        return with_status(owner, std::move(solved), std::move(result));
    });
}
