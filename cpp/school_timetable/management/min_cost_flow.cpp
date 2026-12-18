#include "school_timetable/management/min_cost_flow.hpp"
#include "school_timetable/management/detail/checked_arithmetic.hpp"
#include "school_timetable/diagnostics/timing.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

namespace school_timetable::management_detail {

MinCostFlow::MinCostFlow(int node_count) {
    if (node_count <= 0) throw std::invalid_argument("flow network must have nodes");
    graph_.resize(static_cast<std::size_t>(node_count));
}

void MinCostFlow::check_node(NodeId node) const {
    if (node < 0 || static_cast<std::size_t>(node) >= graph_.size())
        throw std::out_of_range("flow node index");
}

EdgeHandle MinCostFlow::add_edge(NodeId from, NodeId to, Capacity capacity, Cost cost) {
    if (solved_) throw std::logic_error("cannot add edges after solve");
    check_node(from);
    check_node(to);
    if (capacity < 0 || cost < 0) throw std::invalid_argument("negative initial capacity or cost");
    const auto max_index = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (graph_[from].size() >= max_index - 1 || graph_[to].size() >= max_index - 1)
        throw std::overflow_error("flow edge index overflow");
    const auto forward_index = static_cast<int>(graph_[from].size());
    const auto reverse_index = static_cast<int>(graph_[to].size()) + (from == to ? 1 : 0);
    graph_[from].push_back({to, reverse_index, capacity, cost, capacity, true});
    graph_[to].push_back({from, forward_index, 0, -cost, 0, false});
    return {from, forward_index};
}

Capacity MinCostFlow::flow(EdgeHandle handle) const {
    check_node(handle.from);
    if (handle.index < 0 || static_cast<std::size_t>(handle.index) >= graph_[handle.from].size())
        throw std::out_of_range("flow edge handle");
    const auto& edge = graph_[handle.from][handle.index];
    if (!edge.original) throw std::invalid_argument("flow handle refers to a reverse edge");
    return edge.initial_capacity - edge.residual_capacity;
}

MinCostFlowResult MinCostFlow::solve(NodeId source, NodeId sink, Capacity required_flow) {
    check_node(source);
    check_node(sink);
    if (source == sink || required_flow < 0) throw std::invalid_argument("invalid required flow or terminals");
    if (solved_) throw std::logic_error("MinCostFlow supports one solve per instance");
    solved_ = true;
    MinCostFlowResult result;
    std::vector<Cost> potential(graph_.size(), 0), distance(graph_.size());
    std::vector<bool> reached(graph_.size());
    std::vector<NodeId> parent_vertex(graph_.size());
    std::vector<int> parent_edge(graph_.size());
    using QueueEntry = std::pair<Cost, NodeId>;
    while (result.flow < required_flow) {
        ++result.dijkstra_runs;
        std::fill(reached.begin(), reached.end(), false);
        std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> queue;
        distance[source] = 0;
        reached[source] = true;
        queue.push({0, source});
        while (!queue.empty()) {
            const auto [current_distance, from] = queue.top();
            queue.pop();
            if (current_distance != distance[from]) continue;
            for (std::size_t i = 0; i < graph_[from].size(); ++i) {
                const auto& edge = graph_[from][i];
                if (edge.residual_capacity == 0) continue;
                const Cost reduced = checked_add(edge.cost, checked_subtract(potential[from], potential[edge.to]));
                if (reduced < 0) throw std::logic_error("negative reduced cost in reachable residual graph");
                const Cost next = checked_add(current_distance, reduced);
                if (!reached[edge.to] || next < distance[edge.to]) {
                    reached[edge.to] = true;
                    distance[edge.to] = next;
                    parent_vertex[edge.to] = from;
                    parent_edge[edge.to] = static_cast<int>(i);
                    queue.push({next, edge.to});
                }
            }
        }
        if (!reached[sink]) return result;
        for (std::size_t v = 0; v < graph_.size(); ++v)
            if (reached[v]) potential[v] = checked_add(potential[v], distance[v]);
        Capacity amount = required_flow - result.flow;
        Cost path_cost = 0;
        for (NodeId v = sink; v != source; v = parent_vertex[v]) {
            const auto& edge = graph_[parent_vertex[v]][parent_edge[v]];
            amount = std::min(amount, edge.residual_capacity);
            path_cost = checked_add(path_cost, edge.cost);
        }
        result.total_cost = checked_add(result.total_cost, checked_multiply(path_cost, amount));
        result.flow = checked_add(result.flow, amount);
        for (NodeId v = sink; v != source; v = parent_vertex[v]) {
            auto& edge = graph_[parent_vertex[v]][parent_edge[v]];
            edge.residual_capacity -= amount;
            auto& reverse = graph_[edge.to][edge.reverse_index];
            reverse.residual_capacity = checked_add(reverse.residual_capacity, amount);
        }
    }
    result.feasible = true;
    return result;
}

Capacity LowerBoundFlowResult::flow(LowerBoundEdgeHandle handle) const {
    if (!feasible) throw std::logic_error("cannot decode infeasible lower-bound flow");
    return edge_flows.at(handle.index);
}

LowerBoundNetwork::LowerBoundNetwork(int node_count) : node_count_(node_count) {
    if (node_count <= 0 || node_count > std::numeric_limits<int>::max() - 2)
        throw std::invalid_argument("invalid lower-bound network size");
}

LowerBoundEdgeHandle LowerBoundNetwork::add_edge(NodeId from, NodeId to, Capacity lower,
                                                Capacity upper, Cost cost) {
    if (from < 0 || from >= node_count_ || to < 0 || to >= node_count_)
        throw std::out_of_range("lower-bound node index");
    if (lower < 0 || upper < lower || cost < 0)
        throw std::invalid_argument("invalid lower-bound edge");
    edges_.push_back({from, to, lower, upper, cost});
    return {edges_.size() - 1};
}

LowerBoundFlowResult LowerBoundNetwork::solve(NodeId source, NodeId sink, Capacity required_flow) const {
    if (source < 0 || source >= node_count_ || sink < 0 || sink >= node_count_ ||
        source == sink || required_flow < 0)
        throw std::invalid_argument("invalid lower-bound terminals or required flow");
    const auto started = diagnostics::Clock::now();
    const NodeId super_source = node_count_, super_sink = node_count_ + 1;
    MinCostFlow network(node_count_ + 2);
    std::vector<Capacity> balance(static_cast<std::size_t>(node_count_), 0);
    std::vector<EdgeHandle> handles;
    Cost base_cost = 0;
    for (const auto& edge : edges_) {
        handles.push_back(network.add_edge(edge.from, edge.to, edge.upper - edge.lower, edge.cost));
        if (edge.from != edge.to) {
            balance[edge.from] = checked_subtract(balance[edge.from], edge.lower);
            balance[edge.to] = checked_add(balance[edge.to], edge.lower);
        }
        base_cost = checked_add(base_cost, checked_multiply(edge.cost, edge.lower));
    }
    // The fixed SINK -> SOURCE edge [N,N] has no residual capacity and costs
    // zero. Its balance contribution enforces exactly N, not merely feasibility.
    balance[sink] = checked_subtract(balance[sink], required_flow);
    balance[source] = checked_add(balance[source], required_flow);
    std::vector<std::pair<EdgeHandle, Capacity>> mandatory;
    Capacity demand = 0;
    for (NodeId v = 0; v < node_count_; ++v) {
        if (balance[v] > 0) {
            mandatory.push_back({network.add_edge(super_source, v, balance[v], 0), balance[v]});
            demand = checked_add(demand, balance[v]);
        } else if (balance[v] < 0) {
            network.add_edge(v, super_sink, checked_subtract(0, balance[v]), 0);
        }
    }
    LowerBoundFlowResult result;
    result.transformation_seconds = diagnostics::elapsed_seconds(started);
    const auto solve_started = diagnostics::Clock::now();
    const auto solved = network.solve(super_source, super_sink, demand);
    result.min_cost_flow_seconds = diagnostics::elapsed_seconds(solve_started);
    result.dijkstra_runs = solved.dijkstra_runs;
    if (!solved.feasible) return result;
    for (const auto& [handle, capacity] : mandatory)
        if (network.flow(handle) != capacity) return result;
    result.feasible = true;
    result.total_cost = checked_add(base_cost, solved.total_cost);
    for (std::size_t i = 0; i < edges_.size(); ++i)
        result.edge_flows.push_back(checked_add(edges_[i].lower, network.flow(handles[i])));
    return result;
}

}  // namespace school_timetable::management_detail
