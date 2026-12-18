#pragma once

#include "school_timetable/model/solution.hpp"
#include "school_timetable/preprocessing/greedy_candidates.hpp"

namespace school_timetable::search_detail {

class PotentialResources;

// One immutable availability catalog per search. The problem must remain
// unchanged for this context's lifetime; no cache is attached to Solution.
class PotentialContext {
public:
    explicit PotentialContext(const ProblemInstance& problem);
    double student_potential(const Solution&, StudentId) const;
    // Evaluate every student against the same unchanged resource snapshot.
    std::vector<double> student_potentials(const Solution&) const;
    std::vector<double> student_potentials(const Solution&, const std::vector<StudentId>& students) const;
    double group_potential(const Solution&, GroupId) const;
    double solution_potential(const Solution&) const;
    std::vector<std::pair<GroupId, double>> group_weights(const Solution&) const;
private:
    double evaluate_group(const Group&, const PotentialResources&) const;
    const ProblemInstance& problem_;
    const std::vector<construction::GreedyCandidate>& pairs_;
    const std::vector<std::vector<construction::CandidateId>>& student_pairs_;
    std::vector<int> lengths_;
    std::vector<std::size_t> course_lengths_;
};
}  // namespace school_timetable::search_detail
