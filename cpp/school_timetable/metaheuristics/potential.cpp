#include "school_timetable/metaheuristics/potential.hpp"
#include "school_timetable/metaheuristics/detail/potential_context.hpp"

namespace school_timetable {
double student_potential(const ProblemInstance& p, const Solution& s, StudentId student) {
    if (student >= p.students.size()) return 0;
    return search_detail::PotentialContext(p).student_potential(s, student);
}
double group_potential(const ProblemInstance& p, const Solution& s, GroupId group) {
    const auto found = s.groups().find(group);
    if (found == s.groups().end()) return 0;
    return search_detail::PotentialContext(p).group_potential(s, group);
}
double solution_potential(const ProblemInstance& p, const Solution& s) {
    return search_detail::PotentialContext(p).solution_potential(s);
}
}  // namespace school_timetable