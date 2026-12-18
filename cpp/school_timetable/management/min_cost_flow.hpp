#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace school_timetable::management_detail {

using Capacity = std::int64_t;
using Cost = std::int64_t;
using NodeId = int;

struct EdgeHandle {
    NodeId from{};
    int index{};
};

struct MinCostFlowResult {
    bool feasible{};
    Capacity flow{};
    Cost total_cost{};
    std::size_t dijkstra_runs{};
};

// One solve per instance. Initial forward costs must be nonnegative; negative
// reverse costs are internal. Handles remain valid when adjacency lists grow.
class MinCostFlow {
public:
    explicit MinCostFlow(int node_count);
    EdgeHandle add_edge(NodeId from, NodeId to, Capacity capacity, Cost cost);
    // Mutates residual capacities, including on an infeasible partial solve.
    // Invalid arguments/overflow throw; rebuild the network after an exception.
    MinCostFlowResult solve(NodeId source, NodeId sink, Capacity required_flow);
    Capacity flow(EdgeHandle handle) const;

private:
    struct Edge {
        NodeId to;
        int reverse_index;
        Capacity residual_capacity;
        Cost cost;
        Capacity initial_capacity;
        bool original;
    };
    void check_node(NodeId node) const;
    std::vector<std::vector<Edge>> graph_;
    bool solved_{};
};

struct LowerBoundEdgeHandle { std::size_t index{}; };

struct LowerBoundFlowResult {
    bool feasible{};
    Cost total_cost{};
    std::vector<Capacity> edge_flows;
    std::size_t dijkstra_runs{};
    double transformation_seconds{};
    double min_cost_flow_seconds{};
    Capacity flow(LowerBoundEdgeHandle handle) const;
};

// A separate reduction to SSP, not a change to its shortest-path algorithm.
class LowerBoundNetwork {
public:
    explicit LowerBoundNetwork(int node_count);
    LowerBoundEdgeHandle add_edge(NodeId from, NodeId to, Capacity lower,
                                  Capacity upper, Cost cost);
    // Rebuilds a fresh residual graph; all reported flows include their lower
    // bounds. Infeasible results expose no assignment flows.
    LowerBoundFlowResult solve(NodeId source, NodeId sink, Capacity required_flow) const;

private:
    struct BoundedEdge { NodeId from; NodeId to; Capacity lower; Capacity upper; Cost cost; };
    int node_count_;
    std::vector<BoundedEdge> edges_;
};

}  // namespace school_timetable::management_detail
