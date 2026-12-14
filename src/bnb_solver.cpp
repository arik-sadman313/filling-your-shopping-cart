#include "bnb_solver.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>
#include <queue>

namespace cart {

namespace {

double safe_density(int value, int denom) {
    if (denom <= 0) {
        return value > 0 ? std::numeric_limits<double>::infinity() : 0.0;
    }
    return static_cast<double>(value) / static_cast<double>(denom);
}

struct PreparedItems {
    std::vector<Item> items;       // Filtered (value > 0) & ordered for branching
    std::vector<int> price_order;  // Indices into `items` sorted by value/price desc
    std::vector<int> weight_order; // Indices into `items` sorted by value/weight desc
};

PreparedItems prepare_items(const std::vector<Item>& raw, const CartConstraints& c) {
    PreparedItems prep;
    for (const auto& it : raw) {
        if (it.value <= 0) continue;
        if (it.price > c.max_budget) continue;
        if (c.enforce_weight && it.weight > c.max_weight) continue;
        prep.items.push_back(it);
    }

    int n = static_cast<int>(prep.items.size());
    std::sort(prep.items.begin(), prep.items.end(), [&](const Item& a, const Item& b) {
        if (!c.enforce_weight) {
            double da = safe_density(a.value, a.price);
            double db = safe_density(b.value, b.price);
            if (da != db) return da > db;
            return a.value > b.value;
        }
        double na = c.max_budget > 0 ? static_cast<double>(a.price) / c.max_budget : 0.0;
        double wa = c.max_weight > 0 ? static_cast<double>(a.weight) / c.max_weight : 0.0;
        double nb = c.max_budget > 0 ? static_cast<double>(b.price) / c.max_budget : 0.0;
        double wb = c.max_weight > 0 ? static_cast<double>(b.weight) / c.max_weight : 0.0;
        double da = safe_density(a.value, 1) / std::max(1e-9, na + wa);
        double db = safe_density(b.value, 1) / std::max(1e-9, nb + wb);
        if (da != db) return da > db;
        return a.value > b.value;
    });

    prep.price_order.resize(n);
    std::iota(prep.price_order.begin(), prep.price_order.end(), 0);
    std::sort(prep.price_order.begin(), prep.price_order.end(), [&](int a, int b) {
        double da = safe_density(prep.items[a].value, prep.items[a].price);
        double db = safe_density(prep.items[b].value, prep.items[b].price);
        if (da != db) return da > db;
        return prep.items[a].value > prep.items[b].value;
    });

    if (c.enforce_weight) {
        prep.weight_order.resize(n);
        std::iota(prep.weight_order.begin(), prep.weight_order.end(), 0);
        std::sort(prep.weight_order.begin(), prep.weight_order.end(), [&](int a, int b) {
            double da = safe_density(prep.items[a].value, prep.items[a].weight);
            double db = safe_density(prep.items[b].value, prep.items[b].weight);
            if (da != db) return da > db;
            return prep.items[a].value > prep.items[b].value;
        });
    }

    return prep;
}

double fractional_bound_1d(const PreparedItems& prep,
                           int start_idx,
                           double cur_val,
                           int cur_cost,
                           int max_budget) {
    double bound = cur_val;
    int rem = max_budget - cur_cost;
    int n = static_cast<int>(prep.items.size());

    // Since prep.items is already sorted by value/price in 1D mode:
    for (int i = start_idx; i < n; ++i) {
        const Item& it = prep.items[i];
        if (it.price == 0) {
            bound += it.value;
            continue;
        }
        if (it.price <= rem) {
            rem -= it.price;
            bound += it.value;
        } else {
            bound += static_cast<double>(rem) * static_cast<double>(it.value) /
                     static_cast<double>(it.price);
            break;
        }
    }
    return bound;
}

double compute_upper_bound(const PreparedItems& prep,
                           int start_idx,
                           double cur_val,
                           int cur_cost,
                           int cur_weight,
                           const CartConstraints& c) {
    if (!c.enforce_weight) {
        return fractional_bound_1d(prep, start_idx, cur_val, cur_cost, c.max_budget);
    }

    // Sound 2D LP bound: min(fractional budget bound, fractional weight bound)
    double b_bound = cur_val;
    int rem_b = c.max_budget - cur_cost;
    for (int idx : prep.price_order) {
        if (idx < start_idx) continue;
        const Item& it = prep.items[idx];
        if (it.price == 0) {
            b_bound += it.value;
        } else if (it.price <= rem_b) {
            rem_b -= it.price;
            b_bound += it.value;
        } else {
            b_bound += static_cast<double>(rem_b) * it.value / it.price;
            break;
        }
    }

    double w_bound = cur_val;
    int rem_w = c.max_weight - cur_weight;
    for (int idx : prep.weight_order) {
        if (idx < start_idx) continue;
        const Item& it = prep.items[idx];
        if (it.weight == 0) {
            w_bound += it.value;
        } else if (it.weight <= rem_w) {
            rem_w -= it.weight;
            w_bound += it.value;
        } else {
            w_bound += static_cast<double>(rem_w) * it.value / it.weight;
            break;
        }
    }

    return std::min(b_bound, w_bound);
}

void build_solution_from_mask(const std::vector<Item>& items,
                              const std::vector<uint8_t>& mask,
                              CartSolution& sol) {
    sol.selected_items.clear();
    sol.total_value = 0.0;
    sol.total_cost = 0.0;
    sol.total_weight = 0.0;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i < mask.size() && mask[i]) {
            sol.selected_items.push_back({items[i], 1, 1.0});
            sol.total_value += items[i].value;
            sol.total_cost += items[i].price;
            sol.total_weight += items[i].weight;
        }
    }
}

} // namespace

CartSolution BnBSolver::solve_backtracking(const std::vector<Item>& items,
                                           const CartConstraints& constraints,
                                           long long node_limit) {
    auto start = std::chrono::steady_clock::now();

    PreparedItems prep = prepare_items(items, constraints);
    int n = static_cast<int>(prep.items.size());

    CartSolution sol;
    sol.algorithm_name = "Backtracking (DFS)";
    sol.complexity_note = "O(2^N) worst-case search";

    std::vector<uint8_t> cur_mask(n, 0);
    std::vector<uint8_t> best_mask(n, 0);
    long long best_val = 0;
    long long nodes = 0;
    long long pruned = 0;
    bool hit_limit = false;

    auto dfs = [&](auto& self, int idx, int cost, int weight, long long val) -> void {
        if (nodes >= node_limit) {
            hit_limit = true;
            return;
        }
        ++nodes;

        if (val > best_val) {
            best_val = val;
            best_mask = cur_mask;
        }
        if (idx == n) return;

        const Item& it = prep.items[idx];
        // Branch 1: Include item
        if (cost + it.price <= constraints.max_budget &&
            (!constraints.enforce_weight || weight + it.weight <= constraints.max_weight)) {
            cur_mask[idx] = 1;
            self(self, idx + 1, cost + it.price, weight + it.weight, val + it.value);
            cur_mask[idx] = 0;
        } else {
            ++pruned; // Infeasible branch cut
        }

        if (hit_limit) return;

        // Branch 2: Exclude item
        self(self, idx + 1, cost, weight, val);
    };

    dfs(dfs, 0, 0, 0, 0);

    build_solution_from_mask(prep.items, best_mask, sol);
    sol.states_explored = nodes;
    sol.pruned_branches = pruned;
    sol.is_optimal = !hit_limit;
    if (hit_limit) {
        sol.complexity_note += " [Hit node cap; best incumbent returned]";
    }

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution BnBSolver::solve_bnb_dfs(const std::vector<Item>& items,
                                      const CartConstraints& constraints,
                                      long long node_limit) {
    auto start = std::chrono::steady_clock::now();

    PreparedItems prep = prepare_items(items, constraints);
    int n = static_cast<int>(prep.items.size());

    CartSolution sol;
    sol.algorithm_name = "Branch & Bound (DFS)";
    sol.complexity_note = "DFS with fractional upper-bound pruning";

    std::vector<uint8_t> cur_mask(n, 0);
    std::vector<uint8_t> best_mask(n, 0);
    long long best_val = 0;
    long long nodes = 0;
    long long pruned = 0;
    bool hit_limit = false;

    // Seed incumbent with greedy pass for faster pruning
    {
        int c = 0, w = 0;
        long long v = 0;
        for (int i = 0; i < n; ++i) {
            if (c + prep.items[i].price <= constraints.max_budget &&
                (!constraints.enforce_weight || w + prep.items[i].weight <= constraints.max_weight)) {
                c += prep.items[i].price;
                w += prep.items[i].weight;
                v += prep.items[i].value;
                best_mask[i] = 1;
            }
        }
        best_val = v;
    }

    auto dfs = [&](auto& self, int idx, int cost, int weight, long long val) -> void {
        if (nodes >= node_limit) {
            hit_limit = true;
            return;
        }
        ++nodes;

        if (val > best_val) {
            best_val = val;
            best_mask = cur_mask;
        }
        if (idx == n) return;

        double ub = compute_upper_bound(prep, idx, static_cast<double>(val), cost, weight, constraints);
        if (ub <= static_cast<double>(best_val) + 1e-9) {
            ++pruned;
            return;
        }

        const Item& it = prep.items[idx];
        // Branch 1: Include item
        if (cost + it.price <= constraints.max_budget &&
            (!constraints.enforce_weight || weight + it.weight <= constraints.max_weight)) {
            cur_mask[idx] = 1;
            self(self, idx + 1, cost + it.price, weight + it.weight, val + it.value);
            cur_mask[idx] = 0;
        } else {
            ++pruned;
        }

        if (hit_limit) return;

        // Branch 2: Exclude item (check bound before recursing)
        double ub_exc = compute_upper_bound(
            prep, idx + 1, static_cast<double>(val), cost, weight, constraints);
        if (ub_exc > static_cast<double>(best_val) + 1e-9) {
            self(self, idx + 1, cost, weight, val);
        } else {
            ++pruned;
        }
    };

    dfs(dfs, 0, 0, 0, 0);

    build_solution_from_mask(prep.items, best_mask, sol);
    sol.states_explored = nodes;
    sol.pruned_branches = pruned;
    sol.is_optimal = !hit_limit;
    if (hit_limit) {
        sol.complexity_note += " [Hit node cap]";
    }

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution BnBSolver::solve_bnb_best_first(const std::vector<Item>& items,
                                             const CartConstraints& constraints,
                                             long long node_limit) {
    auto start = std::chrono::steady_clock::now();

    PreparedItems prep = prepare_items(items, constraints);
    int n = static_cast<int>(prep.items.size());

    CartSolution sol;
    sol.algorithm_name = "Branch & Bound (Best-First)";
    sol.complexity_note = "Priority-queue search independent of budget scale";

    struct SearchNode {
        int parent = -1;
        int item_idx = -1;
        bool took = false;
        int level = 0;
        int cost = 0;
        int weight = 0;
        long long value = 0;
        double bound = 0.0;
    };

    std::vector<SearchNode> pool;
    pool.reserve(4096);

    long long best_val = 0;
    int best_node_id = -1;
    std::vector<uint8_t> greedy_seed_mask(n, 0);

    // Seed incumbent greedily
    {
        int c = 0, w = 0;
        long long v = 0;
        for (int i = 0; i < n; ++i) {
            if (c + prep.items[i].price <= constraints.max_budget &&
                (!constraints.enforce_weight || w + prep.items[i].weight <= constraints.max_weight)) {
                c += prep.items[i].price;
                w += prep.items[i].weight;
                v += prep.items[i].value;
                greedy_seed_mask[i] = 1;
            }
        }
        best_val = v;
    }

    auto cmp = [&pool](int a, int b) {
        if (pool[a].bound != pool[b].bound) return pool[a].bound < pool[b].bound;
        return pool[a].value < pool[b].value;
    };
    std::priority_queue<int, std::vector<int>, decltype(cmp)> pq(cmp);

    SearchNode root;
    root.level = 0;
    root.bound = compute_upper_bound(prep, 0, 0.0, 0, 0, constraints);
    pool.push_back(root);
    pq.push(0);

    long long nodes = 0;
    long long pruned = 0;
    bool hit_limit = false;

    while (!pq.empty()) {
        int u_id = pq.top();
        pq.pop();

        // Copy needed fields before pool reallocation
        SearchNode u = pool[u_id];

        if (u.bound <= static_cast<double>(best_val) + 1e-9) {
            // Since PQ pops highest bound first, remaining nodes cannot beat best_val
            pruned += static_cast<long long>(pq.size()) + 1;
            break;
        }

        if (nodes >= node_limit) {
            hit_limit = true;
            break;
        }
        ++nodes;

        if (u.level == n) continue;

        const Item& it = prep.items[u.level];

        // Child 1: Include item
        if (u.cost + it.price <= constraints.max_budget &&
            (!constraints.enforce_weight || u.weight + it.weight <= constraints.max_weight)) {
            SearchNode inc;
            inc.parent = u_id;
            inc.item_idx = u.level;
            inc.took = true;
            inc.level = u.level + 1;
            inc.cost = u.cost + it.price;
            inc.weight = u.weight + it.weight;
            inc.value = u.value + it.value;
            inc.bound = compute_upper_bound(
                prep, inc.level, static_cast<double>(inc.value), inc.cost, inc.weight, constraints);

            int inc_id = static_cast<int>(pool.size());
            pool.push_back(inc);

            if (inc.value > best_val) {
                best_val = inc.value;
                best_node_id = inc_id;
            }
            if (inc.level < n && inc.bound > static_cast<double>(best_val) + 1e-9) {
                pq.push(inc_id);
            } else if (inc.level < n) {
                ++pruned;
            }
        } else {
            ++pruned;
        }

        // Child 2: Exclude item
        SearchNode exc;
        exc.parent = u_id;
        exc.item_idx = u.level;
        exc.took = false;
        exc.level = u.level + 1;
        exc.cost = u.cost;
        exc.weight = u.weight;
        exc.value = u.value;
        exc.bound = compute_upper_bound(
            prep, exc.level, static_cast<double>(exc.value), exc.cost, exc.weight, constraints);

        if (exc.level < n && exc.bound > static_cast<double>(best_val) + 1e-9) {
            int exc_id = static_cast<int>(pool.size());
            pool.push_back(exc);
            pq.push(exc_id);
        } else {
            ++pruned;
        }
    }

    std::vector<uint8_t> final_mask(n, 0);
    if (best_node_id != -1) {
        int cur = best_node_id;
        while (cur != -1) {
            if (pool[cur].took && pool[cur].item_idx >= 0) {
                final_mask[pool[cur].item_idx] = 1;
            }
            cur = pool[cur].parent;
        }
    } else {
        final_mask = greedy_seed_mask;
    }

    build_solution_from_mask(prep.items, final_mask, sol);
    sol.states_explored = nodes;
    sol.pruned_branches = pruned;
    sol.is_optimal = !hit_limit;
    if (hit_limit) {
        sol.complexity_note += " [Hit node cap]";
    }

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

} // namespace cart
