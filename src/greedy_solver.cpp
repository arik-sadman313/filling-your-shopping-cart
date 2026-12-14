#include "greedy_solver.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>

namespace cart {

namespace {

double safe_ratio(double numerator, double denominator) {
    if (denominator <= 0.0) {
        return numerator > 0.0 ? std::numeric_limits<double>::infinity() : 0.0;
    }
    return numerator / denominator;
}

template <typename ScoreFn>
CartSolution run_01_greedy(const std::vector<Item>& items,
                           const CartConstraints& constraints,
                           const std::string& name,
                           const std::string& complexity,
                           ScoreFn score_fn) {
    auto start = std::chrono::steady_clock::now();

    std::vector<int> indices(items.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::sort(indices.begin(), indices.end(), [&](int a, int b) {
        double sa = score_fn(items[a]);
        double sb = score_fn(items[b]);
        if (sa != sb) return sa > sb;
        return items[a].value > items[b].value;
    });

    CartSolution sol;
    sol.algorithm_name = name;
    sol.complexity_note = complexity;
    sol.is_optimal = false;

    int current_cost = 0;
    int current_weight = 0;
    long long steps = static_cast<long long>(items.size()); // sorting/scanning baseline

    for (int idx : indices) {
        ++steps;
        const Item& it = items[idx];
        if (it.value <= 0) continue;
        if (current_cost + it.price > constraints.max_budget) continue;
        if (constraints.enforce_weight && current_weight + it.weight > constraints.max_weight) {
            continue;
        }
        sol.selected_items.push_back({it, 1, 1.0});
        current_cost += it.price;
        current_weight += it.weight;
        sol.total_value += it.value;
    }

    sol.total_cost = current_cost;
    sol.total_weight = current_weight;
    sol.states_explored = steps;

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

} // namespace

CartSolution GreedySolver::solve_fractional(const std::vector<Item>& items, int max_budget) {
    auto start = std::chrono::steady_clock::now();

    std::vector<int> indices(items.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::sort(indices.begin(), indices.end(), [&](int a, int b) {
        double ra = safe_ratio(items[a].value, items[a].price);
        double rb = safe_ratio(items[b].value, items[b].price);
        if (ra != rb) return ra > rb;
        return items[a].value > items[b].value;
    });

    CartSolution sol;
    sol.algorithm_name = "Fractional Greedy";
    sol.complexity_note = "O(N log N) time, O(N) space";
    sol.is_optimal = true; // Optimal for the fractional relaxation

    double remaining_budget = static_cast<double>(max_budget);
    long long steps = static_cast<long long>(items.size());

    for (int idx : indices) {
        ++steps;
        const Item& it = items[idx];
        if (it.value <= 0) continue;

        if (it.price == 0) {
            sol.selected_items.push_back({it, 1, 1.0});
            sol.total_value += it.value;
            sol.total_weight += it.weight;
            continue;
        }

        if (remaining_budget <= 0.0) break;

        if (it.price <= remaining_budget) {
            sol.selected_items.push_back({it, 1, 1.0});
            remaining_budget -= it.price;
            sol.total_cost += it.price;
            sol.total_weight += it.weight;
            sol.total_value += it.value;
        } else {
            double frac = remaining_budget / static_cast<double>(it.price);
            sol.selected_items.push_back({it, 1, frac});
            sol.total_cost += remaining_budget;
            sol.total_weight += frac * it.weight;
            sol.total_value += frac * it.value;
            remaining_budget = 0.0;
            break;
        }
    }

    sol.states_explored = steps;
    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution GreedySolver::solve_01_by_price_density(const std::vector<Item>& items,
                                                     const CartConstraints& constraints) {
    return run_01_greedy(
        items,
        constraints,
        "Greedy (Value/Price)",
        "O(N log N) time, O(N) space",
        [](const Item& it) { return safe_ratio(it.value, it.price); });
}

CartSolution GreedySolver::solve_01_by_weight_density(const std::vector<Item>& items,
                                                      const CartConstraints& constraints) {
    return run_01_greedy(
        items,
        constraints,
        "Greedy (Value/Weight)",
        "O(N log N) time, O(N) space",
        [](const Item& it) { return safe_ratio(it.value, it.weight); });
}

CartSolution GreedySolver::solve_01_half_approx(const std::vector<Item>& items,
                                                const CartConstraints& constraints) {
    auto start = std::chrono::steady_clock::now();

    // Candidate 1: Greedy by normalized multi-resource density (or value/price in 1D)
    CartSolution density_sol = run_01_greedy(
        items,
        constraints,
        "Greedy (1/2-Approx)",
        "O(N log N) time, O(N) space",
        [&](const Item& it) {
            if (!constraints.enforce_weight) {
                return safe_ratio(it.value, it.price);
            }
            double norm_price = constraints.max_budget > 0
                                    ? static_cast<double>(it.price) / constraints.max_budget
                                    : 0.0;
            double norm_weight = constraints.max_weight > 0
                                     ? static_cast<double>(it.weight) / constraints.max_weight
                                     : 0.0;
            return safe_ratio(it.value, norm_price + norm_weight);
        });

    // Candidate 2: Single highest-value feasible item
    int best_single_idx = -1;
    int best_single_val = -1;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const Item& it = items[i];
        if (it.price <= constraints.max_budget &&
            (!constraints.enforce_weight || it.weight <= constraints.max_weight)) {
            if (it.value > best_single_val) {
                best_single_val = it.value;
                best_single_idx = i;
            }
        }
    }

    CartSolution best = density_sol;
    if (best_single_idx != -1 && best_single_val > density_sol.total_value) {
        best.selected_items.clear();
        best.selected_items.push_back({items[best_single_idx], 1, 1.0});
        best.total_value = items[best_single_idx].value;
        best.total_cost = items[best_single_idx].price;
        best.total_weight = items[best_single_idx].weight;
        best.states_explored = density_sol.states_explored + static_cast<long long>(items.size());
    } else {
        best.states_explored += static_cast<long long>(items.size());
    }

    auto end = std::chrono::steady_clock::now();
    best.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return best;
}

} // namespace cart
