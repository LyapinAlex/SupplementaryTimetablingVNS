#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "demo_generator.hpp"
#include "school_timetable/core.hpp"

namespace {

struct CommandLineOptions {
    std::uint64_t seed{42};
    double time_limit_seconds{15.0};
    bool show_help{};
};

std::uint64_t parse_seed(const std::string& value) {
    if (value.empty() || value.front() == '-') throw std::invalid_argument("seed must be an unsigned integer");
    std::size_t consumed{};
    const auto parsed = std::stoull(value, &consumed);
    if (consumed != value.size()) throw std::invalid_argument("seed must be an unsigned integer");
    return parsed;
}

double parse_time_limit(const std::string& value) {
    std::size_t consumed{};
    const double parsed = std::stod(value, &consumed);
    if (consumed != value.size() || !std::isfinite(parsed) || parsed < 0.0) {
        throw std::invalid_argument("time limit must be a finite non-negative number");
    }
    return parsed;
}

CommandLineOptions parse_arguments(int argc, char* argv[]) {
    CommandLineOptions options;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            options.show_help = true;
        } else if (argument == "--seed") {
            if (++index >= argc) throw std::invalid_argument("--seed requires a value");
            options.seed = parse_seed(argv[index]);
        } else if (argument == "--time-limit") {
            if (++index >= argc) throw std::invalid_argument("--time-limit requires a value");
            options.time_limit_seconds = parse_time_limit(argv[index]);
        } else {
            throw std::invalid_argument("unknown argument: " + argument);
        }
    }
    return options;
}

void print_usage(const char* executable) {
    std::cout << "Usage: " << executable << " [--seed <integer>] [--time-limit <seconds>]\n";
}

std::size_t accepted_students(const school_timetable::Solution& solution) {
    std::size_t count{};
    for (const auto& entry : solution.groups()) count += entry.second.students.size();
    return count;
}

void print_violations(const std::string& stage, const school_timetable::ValidationResult& validation) {
    std::cerr << stage << " solution is infeasible:\n";
    for (const auto& violation : validation.violations) std::cerr << "  - " << violation << '\n';
}

void print_groups(const school_timetable::Solution& solution) {
    std::vector<const school_timetable::Group*> groups;
    groups.reserve(solution.groups().size());
    for (const auto& entry : solution.groups()) groups.push_back(&entry.second);
    std::sort(groups.begin(), groups.end(), [](const auto* left, const auto* right) {
        return left->id < right->id;
    });

    std::cout << "groups:\n";
    for (const auto* group : groups) {
        std::cout << "  id=" << group->id << "; course=" << group->course
                  << "; teacher=" << group->teacher
                  << "; lessons=(day " << group->first_lesson.day << ", slot " << group->first_lesson.time
                  << ") and (day " << group->second_lesson.day << ", slot " << group->second_lesson.time
                  << "); students=";
        for (std::size_t index = 0; index < group->students.size(); ++index) {
            if (index != 0) std::cout << ',';
            std::cout << group->students[index];
        }
        std::cout << '\n';
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    try {

        const auto command_line = parse_arguments(argc, argv);
        if (command_line.show_help) {
            print_usage(argv[0]);
            return 0;
        }

        auto problem = school_timetable::demo::generate_demo_problem(command_line.seed);
        problem.initialize_time_pairs();
        school_timetable::Solution empty(problem);
        const auto initial = school_timetable::formation_of_groups(problem, empty);
        const auto initial_validation = school_timetable::validate_solution(problem, initial);
        if (!initial_validation.feasible()) {
            print_violations("initial", initial_validation);
            return 2;
        }

        school_timetable::SolverOptions solver_options;
        solver_options.time_limit_seconds = command_line.time_limit_seconds;
        solver_options.random_seed = command_line.seed;

        school_timetable::SearchResult search_result;
        const auto final = school_timetable::vns(problem, initial, solver_options, &search_result);
        const auto final_validation = school_timetable::validate_solution(problem, final);
        if (!final_validation.feasible()) {
            print_violations("final", final_validation);
            return 3;
        }
        if (search_result.status != "ok") {
            std::cerr << "VNS failed with status: " << search_result.status << '\n';
            return 4;
        }

        std::cout << "instance: days=" << problem.days << "; slots_per_day=" << problem.slots_per_day
                  << "; students=" << problem.students.size() << "; courses=" << problem.courses.size()
                  << "; teachers=" << problem.teacher_count << "; rooms=" << problem.room_count << '\n';
        std::cout << "settings: seed=" << command_line.seed
                  << "; time_limit_seconds=" << command_line.time_limit_seconds << '\n';
        std::cout << "initial: objective=" << initial.objective()
                  << "; accepted_students=" << accepted_students(initial)
                  << "; groups=" << initial.groups().size() << '\n';
        std::cout << "final: status=" << search_result.status
                  << "; objective=" << final.objective()
                  << "; accepted_students=" << accepted_students(final)
                  << "; groups=" << final.groups().size()
                  << "; runtime_seconds=" << std::fixed << std::setprecision(3)
                  << search_result.runtime_seconds << '\n';
        print_groups(final);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        print_usage(argv[0]);
        return 1;
    }
}
