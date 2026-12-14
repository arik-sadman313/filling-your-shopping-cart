#include "bnb_solver.hpp"
#include "dataset.hpp"
#include "dp_solver.hpp"
#include "graph_solver.hpp"
#include "greedy_solver.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <unordered_set>

using namespace cart;

namespace {

void test_greedy_and_trap() {
    auto [items, c] = DatasetManager::greedy_trap_instance();
    auto frac = GreedySolver::solve_fractional(items, c.max_budget);
    auto greedy = GreedySolver::solve_01_by_price_density(items, c);
    auto half = GreedySolver::solve_01_half_approx(items, c);
    auto dp = DPSolver::solve_01_2d(items, c.max_budget);

    assert(dp.total_value == 200.0);
    assert(greedy.total_value < dp.total_value);
    assert(frac.total_value >= dp.total_value);
    assert(half.total_value >= 0.5 * dp.total_value - 1e-9);

    // Edge cases: empty catalog & zero budget
    CartConstraints zero_c{0, 0, false, {}};
    auto empty_res = GreedySolver::solve_01_half_approx({}, c);
    assert(empty_res.total_value == 0.0);
    auto zero_res = GreedySolver::solve_fractional(items, 0);
    assert(zero_res.total_value == 0.0);
    (void)zero_c;
}

void test_dp_consistency_and_variants() {
    for (unsigned int seed = 1; seed <= 10; ++seed) {
        auto items = DatasetManager::generate_random_catalog(18, 40, 25, 80, 8, seed);
        int budget = 180;

        auto dp2d = DPSolver::solve_01_2d(items, budget);
        auto dp1d = DPSolver::solve_01_space_optimized(items, budget);
        auto bnb_dfs = BnBSolver::solve_bnb_dfs(items, {budget, 0, false, {}});
        auto bnb_bf = BnBSolver::solve_bnb_best_first(items, {budget, 0, false, {}});
        auto bt = BnBSolver::solve_backtracking(items, {budget, 0, false, {}});
        auto half = GreedySolver::solve_01_half_approx(items, {budget, 0, false, {}});

        assert(std::abs(dp2d.total_value - dp1d.total_value) < 1e-9);
        assert(std::abs(dp2d.total_value - bnb_dfs.total_value) < 1e-9);
        assert(std::abs(dp2d.total_value - bnb_bf.total_value) < 1e-9);
        assert(std::abs(dp2d.total_value - bt.total_value) < 1e-9);
        assert(dp2d.total_cost <= budget);
        assert(dp1d.total_cost <= budget);
        assert(half.total_value >= 0.5 * dp2d.total_value - 1e-9);
        assert(bnb_dfs.states_explored <= bt.states_explored);
    }

    // Bounded Binary Split vs Expanded 0/1 DP
    {
        auto items = DatasetManager::default_supermarket_catalog();
        int budget = 55;
        auto bounded = DPSolver::solve_bounded_binary_split(items, budget);

        std::vector<Item> expanded;
        for (const auto& it : items) {
            for (int q = 0; q < it.max_quantity; ++q) {
                Item copy = it;
                copy.max_quantity = 1;
                expanded.push_back(copy);
            }
        }
        auto expanded_dp = DPSolver::solve_01_2d(expanded, budget);
        assert(std::abs(bounded.total_value - expanded_dp.total_value) < 1e-9);
        assert(bounded.total_cost <= budget);
    }

    // 2D Budget + Weight DP vs 2D BnB
    {
        auto items = DatasetManager::generate_random_catalog(15, 25, 20, 60, 6, 99);
        CartConstraints c{90, 70, true, {}};
        auto dp2d = DPSolver::solve_2d_budget_weight(items, c);
        auto bnb_dfs = BnBSolver::solve_bnb_dfs(items, c);
        auto bnb_bf = BnBSolver::solve_bnb_best_first(items, c);

        assert(dp2d.total_cost <= c.max_budget);
        assert(dp2d.total_weight <= c.max_weight);
        assert(std::abs(dp2d.total_value - bnb_dfs.total_value) < 1e-9);
        assert(std::abs(dp2d.total_value - bnb_bf.total_value) < 1e-9);
    }

    // Category-Constrained DP
    {
        auto items = DatasetManager::default_supermarket_catalog();
        CartConstraints c;
        c.max_budget = 50;
        c.required_categories = {"Produce", "Dairy", "Protein", "Grains"};

        auto res = DPSolver::solve_category_constrained(items, c);
        assert(res.is_optimal);
        assert(res.total_cost <= c.max_budget);

        std::unordered_set<std::string> got_cats;
        for (const auto& sel : res.selected_items) {
            got_cats.insert(sel.item.category);
        }
        for (const auto& req : c.required_categories) {
            assert(got_cats.count(req) == 1);
        }

        // Infeasible budget test
        CartConstraints tight_c{5, 0, false, {"Produce", "Dairy", "Protein"}};
        auto inf_res = DPSolver::solve_category_constrained(items, tight_c);
        assert(!inf_res.is_optimal);
    }
}

void test_high_budget_bnb() {
    auto items = DatasetManager::generate_random_catalog(25, 400000, 30, 1000, 8, 555);
    CartConstraints c{2000000, 0, false, {}};
    auto dfs = BnBSolver::solve_bnb_dfs(items, c);
    auto bf = BnBSolver::solve_bnb_best_first(items, c);
    assert(dfs.is_optimal && bf.is_optimal);
    assert(std::abs(dfs.total_value - bf.total_value) < 1e-9);
    assert(dfs.total_cost <= c.max_budget);
}

void test_graph_and_trie() {
    auto catalog = DatasetManager::default_supermarket_catalog();
    auto graph = DatasetManager::default_store_graph();

    auto cart_sol = DPSolver::solve_01_2d(catalog, 60);
    auto exact_route = GraphSolver::plan_route_exact_tsp(graph, cart_sol.selected_items);
    auto heur_route = GraphSolver::plan_route_nearest_2opt(graph, cart_sol.selected_items);

    assert(!exact_route.visit_order.empty());
    assert(exact_route.visit_order.front() == graph.entrance_node);
    assert(exact_route.visit_order.back() == graph.checkout_node);
    assert(exact_route.total_distance <= heur_route.total_distance);
    assert(!exact_route.full_path.empty());
    assert(exact_route.full_path.front() == graph.entrance_node);
    assert(exact_route.full_path.back() == graph.checkout_node);

    // Empty cart route check
    auto empty_route = GraphSolver::plan_route_exact_tsp(graph, {});
    assert(empty_route.visit_order.size() == 2);
    assert(empty_route.total_distance > 0);

    // Trie autocomplete check
    ItemTrie trie;
    for (const auto& it : catalog) {
        trie.insert(it);
    }
    auto org = trie.search_prefix("org");
    assert(org.size() == 1 && org[0].id == 1);
    auto gr = trie.search_prefix("GR");
    assert(gr.size() == 2); // Greek Yogurt Tub, Green Tea Pack
    auto none = trie.search_prefix("zzzz");
    assert(none.empty());
}

void test_edge_cases() {
    // 1. Empty catalog
    auto empty_dp = DPSolver::solve_01_2d({}, 50);
    assert(empty_dp.total_value == 0.0);
    assert(!empty_dp.status_note.empty());

    // 2. Duplicate items & duplicate required categories
    std::vector<Item> dup_items = {
        {1, "Milk", "Dairy", 5, 10, 20, 1, 2},
        {2, "Milk", "Dairy", 5, 10, 20, 1, 2}
    };
    auto dup_dp = DPSolver::solve_01_2d(dup_items, 10);
    assert(dup_dp.total_value == 40.0);
    assert(dup_dp.selected_items.size() == 2);

    ItemTrie dup_trie;
    for (const auto& it : dup_items) dup_trie.insert(it);
    assert(dup_trie.search_prefix("milk").size() == 2);

    CartConstraints dup_cat{10, 0, false, {"Dairy", "Dairy"}};
    auto dup_cat_res = DPSolver::solve_category_constrained(dup_items, dup_cat);
    assert(dup_cat_res.is_optimal && dup_cat_res.total_value == 40.0);

    // 3. Unreachable category
    CartConstraints missing_cat{50, 0, false, {"Electronics"}};
    auto missing_res = DPSolver::solve_category_constrained(dup_items, missing_cat);
    assert(!missing_res.is_optimal && !missing_res.status_note.empty());

    // 4. Unreachable aisle (disconnected node + out-of-range aisle)
    StoreGraph g = DatasetManager::default_store_graph();
    g.num_nodes += 1;
    g.node_names.push_back("Isolated Storage");
    g.adj.emplace_back(); // node 10 has no edges

    std::vector<SelectedItem> unreachable_sel = {
        {{1, "Frozen Item", "Frozen", 5, 5, 10, 1, 10}, 1, 1.0}
    };
    auto r1 = GraphSolver::plan_route_exact_tsp(g, unreachable_sel);
    auto r2 = GraphSolver::plan_route_nearest_2opt(g, unreachable_sel);
    assert(!r1.reachable && r1.total_distance == -1);
    assert(!r2.reachable && r2.total_distance == -1);

    std::vector<SelectedItem> bad_aisle_sel = {
        {{2, "Ghost Item", "Other", 5, 5, 10, 1, 99}, 1, 1.0}
    };
    auto r3 = GraphSolver::plan_route_exact_tsp(g, bad_aisle_sel);
    assert(!r3.reachable && r3.total_distance == -1);
}

} // namespace

int main() {
    test_greedy_and_trap();
    test_dp_consistency_and_variants();
    test_high_budget_bnb();
    test_graph_and_trie();
    test_edge_cases();
    std::cout << "All tests passed.\n";
    return 0;
}
