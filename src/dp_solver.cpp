#include "dp_solver.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

namespace cart {

namespace {

constexpr int kNegInf = std::numeric_limits<int>::min() / 4;

// Recursive Hirschberg-style Divide-and-Conquer helper for O(B) space 0/1 Knapsack
void hirschberg_knapsack(const std::vector<Item>& items,
                         int l,
                         int r,
                         int budget,
                         std::vector<SelectedItem>& out,
                         long long& states_explored) {
    if (l >= r || budget < 0) return;
    if (r - l == 1) {
        ++states_explored;
        if (items[l].price <= budget && items[l].value > 0) {
            out.push_back({items[l], 1, 1.0});
        }
        return;
    }

    int mid = l + (r - l) / 2;
    std::vector<int> left_dp(budget + 1, 0);
    std::vector<int> right_dp(budget + 1, 0);

    for (int i = l; i < mid; ++i) {
        int p = items[i].price;
        int v = items[i].value;
        if (p > budget || v <= 0) continue;
        for (int b = budget; b >= p; --b) {
            ++states_explored;
            left_dp[b] = std::max(left_dp[b], left_dp[b - p] + v);
        }
    }

    for (int i = mid; i < r; ++i) {
        int p = items[i].price;
        int v = items[i].value;
        if (p > budget || v <= 0) continue;
        for (int b = budget; b >= p; --b) {
            ++states_explored;
            right_dp[b] = std::max(right_dp[b], right_dp[b - p] + v);
        }
    }

    int best_split = 0;
    int best_val = -1;
    for (int b = 0; b <= budget; ++b) {
        int total = left_dp[b] + right_dp[budget - b];
        if (total > best_val) {
            best_val = total;
            best_split = b;
        }
    }

    hirschberg_knapsack(items, l, mid, best_split, out, states_explored);
    hirschberg_knapsack(items, mid, r, budget - best_split, out, states_explored);
}

void finalize_totals(CartSolution& sol) {
    sol.total_value = 0.0;
    sol.total_cost = 0.0;
    sol.total_weight = 0.0;
    for (const auto& sel : sol.selected_items) {
        sol.total_value += sel.quantity * sel.fraction * sel.item.value;
        sol.total_cost += sel.quantity * sel.fraction * sel.item.price;
        sol.total_weight += sel.quantity * sel.fraction * sel.item.weight;
    }
}

} // namespace

CartSolution DPSolver::solve_01_2d(const std::vector<Item>& items, int max_budget) {
    auto start = std::chrono::steady_clock::now();

    CartSolution sol;
    sol.algorithm_name = "DP (2D Table)";
    sol.complexity_note = "O(N*B) time, O(N*B) space";
    sol.is_optimal = true;

    int n = static_cast<int>(items.size());
    if (n == 0 || max_budget < 0) {
        sol.status_note = (n == 0) ? "Catalog is empty." : "Budget cannot be negative.";
        auto end = std::chrono::steady_clock::now();
        sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return sol;
    }

    std::vector<std::vector<int>> dp(n + 1, std::vector<int>(max_budget + 1, 0));
    long long states = 0;

    for (int i = 1; i <= n; ++i) {
        int p = items[i - 1].price;
        int v = items[i - 1].value;
        for (int b = 0; b <= max_budget; ++b) {
            ++states;
            dp[i][b] = dp[i - 1][b];
            if (p <= b && v > 0) {
                dp[i][b] = std::max(dp[i][b], dp[i - 1][b - p] + v);
            }
        }
    }

    int b = max_budget;
    for (int i = n; i >= 1; --i) {
        if (dp[i][b] != dp[i - 1][b]) {
            sol.selected_items.push_back({items[i - 1], 1, 1.0});
            b -= items[i - 1].price;
        }
    }
    std::reverse(sol.selected_items.begin(), sol.selected_items.end());

    finalize_totals(sol);
    sol.states_explored = states;

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution DPSolver::solve_01_space_optimized(const std::vector<Item>& items, int max_budget) {
    auto start = std::chrono::steady_clock::now();

    CartSolution sol;
    sol.algorithm_name = "DP (Divide & Conquer)";
    sol.complexity_note = "O(N*B) time, O(B) auxiliary space";
    sol.is_optimal = true;

    if (!items.empty() && max_budget >= 0) {
        hirschberg_knapsack(items,
                            0,
                            static_cast<int>(items.size()),
                            max_budget,
                            sol.selected_items,
                            sol.states_explored);
    }

    finalize_totals(sol);

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution DPSolver::solve_bounded_binary_split(const std::vector<Item>& items, int max_budget) {
    auto start = std::chrono::steady_clock::now();

    CartSolution sol;
    sol.algorithm_name = "DP (Bounded Binary-Split)";
    sol.complexity_note = "O(B * sum log Q_i) time, O(B * sum log Q_i) space";
    sol.is_optimal = true;

    if (items.empty() || max_budget < 0) {
        auto end = std::chrono::steady_clock::now();
        sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return sol;
    }

    struct Bundle {
        int orig_idx;
        int qty;
        int cost;
        int value;
    };

    std::vector<Bundle> bundles;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        int q = std::max(0, items[i].max_quantity);
        if (q == 0 || items[i].value <= 0) continue;
        // Cap stock if price > 0 so we don't generate useless bundles larger than budget
        if (items[i].price > 0) {
            q = std::min(q, max_budget / items[i].price);
        }
        int k = 1;
        while (q > 0) {
            int take = std::min(k, q);
            bundles.push_back({i, take, take * items[i].price, take * items[i].value});
            q -= take;
            k <<= 1;
        }
    }

    int m = static_cast<int>(bundles.size());
    std::vector<int> dp(max_budget + 1, 0);
    std::vector<std::vector<uint8_t>> keep(m, std::vector<uint8_t>(max_budget + 1, 0));
    long long states = 0;

    for (int i = 0; i < m; ++i) {
        int cost = bundles[i].cost;
        int val = bundles[i].value;
        for (int b = max_budget; b >= cost; --b) {
            ++states;
            if (dp[b - cost] + val > dp[b]) {
                dp[b] = dp[b - cost] + val;
                keep[i][b] = 1;
            }
        }
    }

    std::vector<int> counts(items.size(), 0);
    int b = max_budget;
    for (int i = m - 1; i >= 0; --i) {
        if (keep[i][b]) {
            counts[bundles[i].orig_idx] += bundles[i].qty;
            b -= bundles[i].cost;
        }
    }

    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        if (counts[i] > 0) {
            sol.selected_items.push_back({items[i], counts[i], 1.0});
        }
    }

    finalize_totals(sol);
    sol.states_explored = states;

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution DPSolver::solve_2d_budget_weight(const std::vector<Item>& items,
                                              const CartConstraints& constraints) {
    auto start = std::chrono::steady_clock::now();

    CartSolution sol;
    sol.algorithm_name = "DP (2D Budget+Weight)";
    sol.complexity_note = "O(N*B*W) time, O(N*B*W) choice space";
    sol.is_optimal = true;

    int n = static_cast<int>(items.size());
    int B = constraints.max_budget;
    int W = constraints.enforce_weight ? constraints.max_weight : 0;

    if (!constraints.enforce_weight) {
        return solve_01_2d(items, B);
    }
    if (n == 0 || B < 0 || W < 0) {
        auto end = std::chrono::steady_clock::now();
        sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return sol;
    }

    const int stride = W + 1;
    std::vector<int> dp((B + 1) * stride, 0);
    std::vector<std::vector<uint8_t>> keep(n, std::vector<uint8_t>((B + 1) * stride, 0));
    long long states = 0;

    for (int i = 0; i < n; ++i) {
        int p = items[i].price;
        int wt = items[i].weight;
        int v = items[i].value;
        if (p > B || wt > W || v <= 0) continue;

        for (int b = B; b >= p; --b) {
            for (int w = W; w >= wt; --w) {
                ++states;
                int cur_idx = b * stride + w;
                int prev_idx = (b - p) * stride + (w - wt);
                if (dp[prev_idx] + v > dp[cur_idx]) {
                    dp[cur_idx] = dp[prev_idx] + v;
                    keep[i][cur_idx] = 1;
                }
            }
        }
    }

    int b = B;
    int w = W;
    for (int i = n - 1; i >= 0; --i) {
        if (keep[i][b * stride + w]) {
            sol.selected_items.push_back({items[i], 1, 1.0});
            b -= items[i].price;
            w -= items[i].weight;
        }
    }
    std::reverse(sol.selected_items.begin(), sol.selected_items.end());

    finalize_totals(sol);
    sol.states_explored = states;

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

CartSolution DPSolver::solve_category_constrained(const std::vector<Item>& items,
                                                  const CartConstraints& constraints) {
    auto start = std::chrono::steady_clock::now();

    CartSolution sol;
    sol.algorithm_name = "DP (Category-Constrained)";
    sol.complexity_note = "O(N*B) time across required category groups";

    int B = constraints.max_budget;
    if (B < 0) {
        sol.is_optimal = false;
        return sol;
    }

    // Deduplicate required categories while preserving order
    std::vector<std::string> req_cats;
    std::unordered_set<std::string> seen_cats;
    for (const auto& c : constraints.required_categories) {
        if (seen_cats.insert(c).second) {
            req_cats.push_back(c);
        }
    }

    if (req_cats.empty()) {
        return solve_01_2d(items, B);
    }

    std::unordered_map<std::string, int> cat_to_group;
    for (int g = 0; g < static_cast<int>(req_cats.size()); ++g) {
        cat_to_group[req_cats[g]] = g;
    }

    std::vector<std::vector<int>> groups(req_cats.size());
    std::vector<int> optional_group;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        auto it = cat_to_group.find(items[i].category);
        if (it != cat_to_group.end()) {
            groups[it->second].push_back(i);
        } else {
            optional_group.push_back(i);
        }
    }

    // Quick feasibility check: every required category must have >= 1 item
    for (int g = 0; g < static_cast<int>(groups.size()); ++g) {
        if (groups[g].empty()) {
            sol.is_optimal = false;
            sol.status_note = "Unreachable target: no items in catalog belong to category '" +
                              req_cats[g] + "'.";
            sol.complexity_note += " [Infeasible: missing category '" + req_cats[g] + "']";
            auto end = std::chrono::steady_clock::now();
            sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
            return sol;
        }
    }

    std::vector<int> dp(B + 1, kNegInf);
    dp[0] = 0;

    // choice_req[g][idx_in_group][b] in {0: skip, 1: from must[b-p], 2: first from dp_before[b-p]}
    std::vector<std::vector<std::vector<uint8_t>>> choice_req(groups.size());
    long long states = 0;

    for (int g = 0; g < static_cast<int>(groups.size()); ++g) {
        int m = static_cast<int>(groups[g].size());
        choice_req[g].assign(m, std::vector<uint8_t>(B + 1, 0));

        std::vector<int> must(B + 1, kNegInf);
        for (int j = 0; j < m; ++j) {
            const Item& item = items[groups[g][j]];
            int p = item.price;
            int v = item.value;
            std::vector<int> next_must = must;

            for (int b = p; b <= B; ++b) {
                ++states;
                int cand_continue = (must[b - p] > kNegInf / 2) ? must[b - p] + v : kNegInf;
                int cand_first = (dp[b - p] > kNegInf / 2) ? dp[b - p] + v : kNegInf;

                if (cand_continue >= cand_first && cand_continue > next_must[b]) {
                    next_must[b] = cand_continue;
                    choice_req[g][j][b] = 1;
                } else if (cand_first > next_must[b]) {
                    next_must[b] = cand_first;
                    choice_req[g][j][b] = 2;
                }
            }
            must.swap(next_must);
        }
        dp.swap(must);
    }

    // Optional items (0/1 transition)
    int opt_m = static_cast<int>(optional_group.size());
    std::vector<std::vector<uint8_t>> choice_opt(opt_m, std::vector<uint8_t>(B + 1, 0));
    for (int j = 0; j < opt_m; ++j) {
        const Item& item = items[optional_group[j]];
        int p = item.price;
        int v = item.value;
        if (v <= 0) continue;
        for (int b = B; b >= p; --b) {
            ++states;
            if (dp[b - p] > kNegInf / 2 && dp[b - p] + v > dp[b]) {
                dp[b] = dp[b - p] + v;
                choice_opt[j][b] = 1;
            }
        }
    }

    // Find best achievable budget <= B
    int best_b = -1;
    int best_val = kNegInf;
    for (int b = 0; b <= B; ++b) {
        if (dp[b] > best_val) {
            best_val = dp[b];
            best_b = b;
        }
    }

    if (best_b == -1 || best_val <= kNegInf / 2) {
        sol.is_optimal = false;
        sol.states_explored = states;
        sol.status_note = "Infeasible: budget $" + std::to_string(B) +
                          " is too small to cover all required categories.";
        sol.complexity_note += " [Infeasible within budget]";
        auto end = std::chrono::steady_clock::now();
        sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        return sol;
    }

    // Backtrack optional items
    int b = best_b;
    for (int j = opt_m - 1; j >= 0; --j) {
        if (choice_opt[j][b]) {
            const Item& it = items[optional_group[j]];
            sol.selected_items.push_back({it, 1, 1.0});
            b -= it.price;
        }
    }

    // Backtrack required groups
    for (int g = static_cast<int>(groups.size()) - 1; g >= 0; --g) {
        int m = static_cast<int>(groups[g].size());
        for (int j = m - 1; j >= 0; --j) {
            uint8_t ch = choice_req[g][j][b];
            if (ch == 1) {
                const Item& it = items[groups[g][j]];
                sol.selected_items.push_back({it, 1, 1.0});
                b -= it.price;
            } else if (ch == 2) {
                const Item& it = items[groups[g][j]];
                sol.selected_items.push_back({it, 1, 1.0});
                b -= it.price;
                break; // Transitioned from dp_before of previous group
            }
        }
    }

    std::reverse(sol.selected_items.begin(), sol.selected_items.end());
    finalize_totals(sol);
    sol.is_optimal = true;
    sol.states_explored = states;

    auto end = std::chrono::steady_clock::now();
    sol.runtime_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return sol;
}

} // namespace cart
