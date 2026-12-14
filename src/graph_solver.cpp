#include "graph_solver.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <limits>
#include <map>
#include <queue>
#include <unordered_set>

namespace cart {

namespace {

constexpr int kInf = std::numeric_limits<int>::max() / 4;

struct ExtractedTargets {
    std::vector<int> valid_targets;
    std::vector<int> invalid_aisles;
};

ExtractedTargets extract_unique_targets(const StoreGraph& graph,
                                        const std::vector<SelectedItem>& items) {
    std::unordered_set<int> seen_valid;
    std::unordered_set<int> seen_invalid;
    ExtractedTargets out;
    for (const auto& sel : items) {
        int aisle = sel.item.aisle_id;
        if (aisle < 0 || aisle >= graph.num_nodes) {
            if (seen_invalid.insert(aisle).second) {
                out.invalid_aisles.push_back(aisle);
            }
        } else if (aisle != graph.entrance_node && aisle != graph.checkout_node) {
            if (seen_valid.insert(aisle).second) {
                out.valid_targets.push_back(aisle);
            }
        }
    }
    std::sort(out.valid_targets.begin(), out.valid_targets.end());
    std::sort(out.invalid_aisles.begin(), out.invalid_aisles.end());
    return out;
}

std::vector<int> reconstruct_hop(const std::vector<int>& parent, int src, int dst) {
    if (src == dst) return {src};
    std::vector<int> path;
    int cur = dst;
    while (cur != -1 && cur != src) {
        path.push_back(cur);
        cur = parent[cur];
    }
    if (cur == -1) return {};
    path.push_back(src);
    std::reverse(path.begin(), path.end());
    return path;
}

std::vector<int> expand_full_walk(
    const StoreGraph& graph,
    const std::vector<int>& visit_order,
    const std::vector<GraphSolver::DijkstraResult>& all_dijkstra) {
    std::vector<int> full_path;
    if (visit_order.empty()) return full_path;

    for (size_t i = 0; i + 1 < visit_order.size(); ++i) {
        int u = visit_order[i];
        int v = visit_order[i + 1];
        if (u < 0 || u >= graph.num_nodes || v < 0 || v >= graph.num_nodes) continue;
        std::vector<int> hop = reconstruct_hop(all_dijkstra[u].parent, u, v);
        if (hop.empty()) continue;
        if (full_path.empty()) {
            full_path.insert(full_path.end(), hop.begin(), hop.end());
        } else {
            full_path.insert(full_path.end(), hop.begin() + 1, hop.end());
        }
    }
    return full_path;
}

} // namespace

GraphSolver::DijkstraResult GraphSolver::dijkstra(const StoreGraph& graph, int source) {
    DijkstraResult res;
    res.dist.assign(graph.num_nodes, kInf);
    res.parent.assign(graph.num_nodes, -1);
    if (source < 0 || source >= graph.num_nodes) return res;

    using P = std::pair<int, int>; // (dist, node)
    std::priority_queue<P, std::vector<P>, std::greater<P>> pq;
    res.dist[source] = 0;
    pq.emplace(0, source);

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();
        if (d > res.dist[u]) continue;

        for (const auto& [v, w] : graph.adj[u]) {
            if (res.dist[u] + w < res.dist[v]) {
                res.dist[v] = res.dist[u] + w;
                res.parent[v] = u;
                pq.emplace(res.dist[v], v);
            }
        }
    }
    return res;
}

RouteResult GraphSolver::plan_route_exact_tsp(const StoreGraph& graph,
                                              const std::vector<SelectedItem>& items) {
    auto start = std::chrono::steady_clock::now();

    RouteResult res;
    res.algorithm_name = "Dijkstra + Held-Karp TSP";

    if (graph.num_nodes <= 0 || graph.entrance_node < 0 || graph.entrance_node >= graph.num_nodes ||
        graph.checkout_node < 0 || graph.checkout_node >= graph.num_nodes) {
        res.reachable = false;
        res.total_distance = -1;
        res.status_note = "Invalid store map: entrance or checkout node is out of range.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    ExtractedTargets extracted = extract_unique_targets(graph, items);
    const std::vector<int>& targets = extracted.valid_targets;
    int k = static_cast<int>(targets.size());

    if (!extracted.invalid_aisles.empty()) {
        res.reachable = false;
        res.total_distance = -1;
        res.unreachable_aisles = extracted.invalid_aisles;
        res.status_note = "One or more selected items refer to non-existent store aisles.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    if (k > 15) {
        RouteResult fallback = plan_route_nearest_2opt(graph, items);
        fallback.algorithm_name += " [TSP Fallback K>15]";
        return fallback;
    }

    // Precompute Dijkstra from entrance and from each target aisle
    std::vector<DijkstraResult> all_dijk(graph.num_nodes);
    all_dijk[graph.entrance_node] = dijkstra(graph, graph.entrance_node);
    for (int t : targets) {
        all_dijk[t] = dijkstra(graph, t);
    }

    if (k == 0) {
        int d = all_dijk[graph.entrance_node].dist[graph.checkout_node];
        if (d >= kInf) {
            res.reachable = false;
            res.total_distance = -1;
            res.unreachable_aisles.push_back(graph.checkout_node);
            res.status_note = "Checkout is unreachable from the store entrance.";
        } else {
            res.visit_order = {graph.entrance_node, graph.checkout_node};
            res.total_distance = d;
            res.full_path = expand_full_walk(graph, res.visit_order, all_dijk);
        }
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    for (int t : targets) {
        if (all_dijk[graph.entrance_node].dist[t] >= kInf ||
            all_dijk[t].dist[graph.checkout_node] >= kInf) {
            res.unreachable_aisles.push_back(t);
        }
    }
    if (!res.unreachable_aisles.empty()) {
        res.reachable = false;
        res.total_distance = -1;
        res.status_note = "Target aisle(s) cannot be reached between entrance and checkout.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    const int num_masks = 1 << k;
    std::vector<std::vector<int>> dp(num_masks, std::vector<int>(k, kInf));
    std::vector<std::vector<int>> parent(num_masks, std::vector<int>(k, -1));

    for (int i = 0; i < k; ++i) {
        dp[1 << i][i] = all_dijk[graph.entrance_node].dist[targets[i]];
    }

    for (int mask = 1; mask < num_masks; ++mask) {
        for (int u = 0; u < k; ++u) {
            if (!(mask & (1 << u)) || dp[mask][u] >= kInf) continue;
            for (int v = 0; v < k; ++v) {
                if (mask & (1 << v)) continue;
                int nmask = mask | (1 << v);
                int step = all_dijk[targets[u]].dist[targets[v]];
                if (step >= kInf) continue;
                int cand = dp[mask][u] + step;
                if (cand < dp[nmask][v]) {
                    dp[nmask][v] = cand;
                    parent[nmask][v] = u;
                }
            }
        }
    }

    int full_mask = num_masks - 1;
    int best_last = -1;
    int best_dist = kInf;
    for (int u = 0; u < k; ++u) {
        if (dp[full_mask][u] >= kInf) continue;
        int to_checkout = all_dijk[targets[u]].dist[graph.checkout_node];
        if (to_checkout >= kInf) continue;
        if (dp[full_mask][u] + to_checkout < best_dist) {
            best_dist = dp[full_mask][u] + to_checkout;
            best_last = u;
        }
    }

    if (best_last == -1) {
        res.reachable = false;
        res.total_distance = -1;
        res.status_note = "No connected route visits all selected aisles and reaches checkout.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    std::vector<int> middle;
    int mask = full_mask;
    int cur = best_last;
    while (cur != -1) {
        middle.push_back(targets[cur]);
        int prev = parent[mask][cur];
        mask ^= (1 << cur);
        cur = prev;
    }
    std::reverse(middle.begin(), middle.end());

    res.visit_order.push_back(graph.entrance_node);
    res.visit_order.insert(res.visit_order.end(), middle.begin(), middle.end());
    res.visit_order.push_back(graph.checkout_node);
    res.total_distance = best_dist;
    res.full_path = expand_full_walk(graph, res.visit_order, all_dijk);

    auto end = std::chrono::steady_clock::now();
    res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return res;
}

RouteResult GraphSolver::plan_route_nearest_2opt(const StoreGraph& graph,
                                                 const std::vector<SelectedItem>& items) {
    auto start = std::chrono::steady_clock::now();

    RouteResult res;
    res.algorithm_name = "Dijkstra + 2-Opt TSP";

    if (graph.num_nodes <= 0 || graph.entrance_node < 0 || graph.entrance_node >= graph.num_nodes ||
        graph.checkout_node < 0 || graph.checkout_node >= graph.num_nodes) {
        res.reachable = false;
        res.total_distance = -1;
        res.status_note = "Invalid store map: entrance or checkout node is out of range.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    ExtractedTargets extracted = extract_unique_targets(graph, items);
    const std::vector<int>& targets = extracted.valid_targets;
    int k = static_cast<int>(targets.size());

    if (!extracted.invalid_aisles.empty()) {
        res.reachable = false;
        res.total_distance = -1;
        res.unreachable_aisles = extracted.invalid_aisles;
        res.status_note = "One or more selected items refer to non-existent store aisles.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    std::vector<DijkstraResult> all_dijk(graph.num_nodes);
    all_dijk[graph.entrance_node] = dijkstra(graph, graph.entrance_node);
    for (int t : targets) {
        all_dijk[t] = dijkstra(graph, t);
    }

    if (k == 0) {
        int d = all_dijk[graph.entrance_node].dist[graph.checkout_node];
        if (d >= kInf) {
            res.reachable = false;
            res.total_distance = -1;
            res.unreachable_aisles.push_back(graph.checkout_node);
            res.status_note = "Checkout is unreachable from the store entrance.";
        } else {
            res.visit_order = {graph.entrance_node, graph.checkout_node};
            res.total_distance = d;
            res.full_path = expand_full_walk(graph, res.visit_order, all_dijk);
        }
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    for (int t : targets) {
        if (all_dijk[graph.entrance_node].dist[t] >= kInf ||
            all_dijk[t].dist[graph.checkout_node] >= kInf) {
            res.unreachable_aisles.push_back(t);
        }
    }
    if (!res.unreachable_aisles.empty()) {
        res.reachable = false;
        res.total_distance = -1;
        res.status_note = "Target aisle(s) cannot be reached between entrance and checkout.";
        auto end = std::chrono::steady_clock::now();
        res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return res;
    }

    // Nearest-neighbor construction from entrance
    std::vector<bool> used(k, false);
    std::vector<int> order;
    order.reserve(k + 2);
    order.push_back(graph.entrance_node);

    int cur_node = graph.entrance_node;
    for (int step = 0; step < k; ++step) {
        int best_idx = -1;
        int best_d = kInf;
        for (int i = 0; i < k; ++i) {
            if (used[i]) continue;
            int d = all_dijk[cur_node].dist[targets[i]];
            if (d < best_d) {
                best_d = d;
                best_idx = i;
            }
        }
        if (best_idx == -1) break;
        used[best_idx] = true;
        order.push_back(targets[best_idx]);
        cur_node = targets[best_idx];
    }
    order.push_back(graph.checkout_node);

    // 2-Opt local search on interior nodes [1 .. order.size()-2]
    bool improved = true;
    int m = static_cast<int>(order.size());
    while (improved) {
        improved = false;
        for (int i = 1; i <= m - 3; ++i) {
            for (int j = i + 1; j <= m - 2; ++j) {
                int a = order[i - 1], b = order[i];
                int c = order[j], d = order[j + 1];
                int before = all_dijk[a].dist[b] + all_dijk[c].dist[d];
                int after = all_dijk[a].dist[c] + all_dijk[b].dist[d];
                if (after < before) {
                    std::reverse(order.begin() + i, order.begin() + j + 1);
                    improved = true;
                }
            }
        }
    }

    int total = 0;
    for (size_t i = 0; i + 1 < order.size(); ++i) {
        int d = all_dijk[order[i]].dist[order[i + 1]];
        if (d >= kInf) {
            total = -1;
            res.reachable = false;
            res.status_note = "No connected route visits all selected aisles and reaches checkout.";
            break;
        }
        total += d;
    }

    res.visit_order = std::move(order);
    res.total_distance = total;
    if (res.reachable) {
        res.full_path = expand_full_walk(graph, res.visit_order, all_dijk);
    }

    auto end = std::chrono::steady_clock::now();
    res.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return res;
}

// ---------------- ItemTrie Implementation ----------------

struct ItemTrie::Node {
    std::map<char, std::unique_ptr<Node>> children;
    std::vector<Item> items_at_node;
};

ItemTrie::ItemTrie() : root_(std::make_unique<Node>()) {}
ItemTrie::~ItemTrie() = default;
ItemTrie::ItemTrie(ItemTrie&&) noexcept = default;
ItemTrie& ItemTrie::operator=(ItemTrie&&) noexcept = default;

void ItemTrie::clear() {
    root_ = std::make_unique<Node>();
}

void ItemTrie::insert(const Item& item) {
    Node* cur = root_.get();
    for (unsigned char ch : item.name) {
        char lc = static_cast<char>(std::tolower(ch));
        auto& next = cur->children[lc];
        if (!next) {
            next = std::make_unique<Node>();
        }
        cur = next.get();
    }
    cur->items_at_node.push_back(item);
}

std::vector<Item> ItemTrie::search_prefix(const std::string& prefix, int max_results) const {
    const Node* cur = root_.get();
    for (unsigned char ch : prefix) {
        char lc = static_cast<char>(std::tolower(ch));
        auto it = cur->children.find(lc);
        if (it == cur->children.end()) return {};
        cur = it->second.get();
    }

    std::vector<Item> results;
    auto dfs = [&](auto& self, const Node* node) -> void {
        if (static_cast<int>(results.size()) >= max_results) return;
        for (const auto& it : node->items_at_node) {
            results.push_back(it);
            if (static_cast<int>(results.size()) >= max_results) return;
        }
        for (const auto& [ch, child] : node->children) {
            self(self, child.get());
            if (static_cast<int>(results.size()) >= max_results) return;
        }
    };
    dfs(dfs, cur);
    return results;
}

} // namespace cart
