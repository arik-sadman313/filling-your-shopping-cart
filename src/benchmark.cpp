#include "benchmark.hpp"

#include "bnb_solver.hpp"
#include "dataset.hpp"
#include "dp_solver.hpp"
#include "graph_solver.hpp"
#include "greedy_solver.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>

namespace cart {

namespace {

std::string fmt_num(double v, int prec = 2) {
    std::ostringstream oss;
    if (v == static_cast<long long>(v)) {
        oss << static_cast<long long>(v);
    } else {
        oss << std::fixed << std::setprecision(prec) << v;
    }
    return oss.str();
}

std::string fmt_kg(double units_100g) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (units_100g / 10.0);
    return oss.str();
}

void print_section(const std::string& title) {
    std::cout << "\n----------------------------------------------------------------------------------------\n";
    std::cout << "  " << title << "\n";
    std::cout << "----------------------------------------------------------------------------------------\n";
}

} // namespace

void BenchmarkSuite::print_catalog(const std::vector<Item>& items) {
    std::cout << "\nStore Catalog (" << items.size() << " items)\n";
    std::cout << std::left
              << std::setw(4)  << "ID"
              << std::setw(26) << "Item"
              << std::setw(11) << "Category"
              << std::right
              << std::setw(7)  << "Price"
              << std::setw(9)  << "Wt(kg)"
              << std::setw(7)  << "Score"
              << std::setw(7)  << "Stock"
              << std::setw(7)  << "Aisle" << "\n";
    std::cout << std::string(78, '-') << "\n";

    for (const auto& it : items) {
        std::cout << std::left
                  << std::setw(4)  << it.id
                  << std::setw(26) << it.name.substr(0, 25)
                  << std::setw(11) << it.category.substr(0, 10)
                  << std::right
                  << std::setw(6)  << "$" + std::to_string(it.price)
                  << std::setw(9)  << fmt_kg(it.weight)
                  << std::setw(7)  << it.value
                  << std::setw(7)  << it.max_quantity
                  << std::setw(7)  << it.aisle_id << "\n";
    }
}

void BenchmarkSuite::print_solution_details(const CartSolution& sol) {
    std::cout << "\nCart Summary [" << sol.algorithm_name << "]\n";
    std::cout << "  Total Cost: $" << fmt_num(sol.total_cost)
              << " | Weight: " << fmt_kg(sol.total_weight) << " kg"
              << " | Score: " << fmt_num(sol.total_value)
              << " | Status: " << (sol.is_optimal ? "Optimal" : "Heuristic/Infeasible") << "\n";

    if (!sol.status_note.empty()) {
        std::cout << "  Note: " << sol.status_note << "\n";
    }

    if (sol.selected_items.empty()) {
        if (sol.status_note.empty()) {
            std::cout << "  Note: No feasible items fit within the specified constraints.\n";
        }
        return;
    }

    std::cout << "\n  "
              << std::left << std::setw(26) << "Item"
              << std::setw(11) << "Category"
              << std::right
              << std::setw(5)  << "Qty"
              << std::setw(7)  << "Cost"
              << std::setw(9)  << "Wt(kg)"
              << std::setw(7)  << "Score"
              << std::setw(7)  << "Aisle" << "\n";
    std::cout << "  " << std::string(72, '-') << "\n";

    for (const auto& sel : sol.selected_items) {
        std::ostringstream qty_ss;
        if (sel.fraction < 1.0 - 1e-9) {
            qty_ss << std::fixed << std::setprecision(2) << sel.fraction;
        } else {
            qty_ss << sel.quantity;
        }
        double line_cost = sel.quantity * sel.fraction * sel.item.price;
        double line_wt = sel.quantity * sel.fraction * sel.item.weight;
        double line_val = sel.quantity * sel.fraction * sel.item.value;

        std::cout << "  "
                  << std::left << std::setw(26) << sel.item.name.substr(0, 25)
                  << std::setw(11) << sel.item.category.substr(0, 10)
                  << std::right
                  << std::setw(5)  << qty_ss.str()
                  << std::setw(7)  << "$" + fmt_num(line_cost)
                  << std::setw(9)  << fmt_kg(line_wt)
                  << std::setw(7)  << fmt_num(line_val)
                  << std::setw(7)  << sel.item.aisle_id << "\n";
    }
}

void BenchmarkSuite::print_comparison_table(const std::vector<CartSolution>& solutions,
                                            double reference_optimal) {
    std::cout << "\n"
              << std::left
              << std::setw(28) << "Solver"
              << std::right
              << std::setw(9)  << "Score"
              << std::setw(9)  << "Cost"
              << std::setw(9)  << "Wt(kg)"
              << std::setw(10) << "Time(us)"
              << std::setw(11) << "States"
              << std::setw(10) << "Pruned"
              << std::setw(10) << "Gap(%)" << "\n";
    std::cout << std::string(96, '-') << "\n";

    for (const auto& s : solutions) {
        std::string gap_str = "-";
        if (reference_optimal > 0.0) {
            double gap = ((reference_optimal - s.total_value) / reference_optimal) * 100.0;
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << gap << "%";
            gap_str = oss.str();
        }
        std::cout << std::left
                  << std::setw(28) << s.algorithm_name.substr(0, 27)
                  << std::right
                  << std::setw(9)  << fmt_num(s.total_value)
                  << std::setw(9)  << "$" + fmt_num(s.total_cost)
                  << std::setw(9)  << fmt_kg(s.total_weight)
                  << std::setw(10) << s.runtime_us
                  << std::setw(11) << s.states_explored
                  << std::setw(10) << s.pruned_branches
                  << std::setw(10) << gap_str << "\n";
    }

    // Explainable summary of why exact vs heuristic differs
    if (reference_optimal > 0.0 && !solutions.empty()) {
        double max_01_gap = 0.0;
        std::string worst_heuristic;
        for (const auto& s : solutions) {
            if (!s.is_optimal) {
                double gap = ((reference_optimal - s.total_value) / reference_optimal) * 100.0;
                if (gap > max_01_gap) {
                    max_01_gap = gap;
                    worst_heuristic = s.algorithm_name;
                }
            }
        }
        if (max_01_gap > 0.01) {
            std::cout << "  Explanation: " << worst_heuristic << " has a "
                      << std::fixed << std::setprecision(2) << max_01_gap
                      << "% score gap because greedy choices cannot backtrack over remaining budget/weight.\n";
        }
    }
}

void BenchmarkSuite::print_route(const RouteResult& route, const StoreGraph& graph) {
    std::cout << "\nRoute [" << route.algorithm_name << "]\n";
    if (!route.reachable) {
        std::cout << "  Status: UNREACHABLE (" << route.status_note << ")\n";
        if (!route.unreachable_aisles.empty()) {
            std::cout << "  Unreachable aisle IDs: ";
            for (size_t i = 0; i < route.unreachable_aisles.size(); ++i) {
                std::cout << route.unreachable_aisles[i];
                if (i + 1 < route.unreachable_aisles.size()) std::cout << ", ";
            }
            std::cout << "\n";
        }
        return;
    }

    std::cout << "  Distance: " << route.total_distance << " m"
              << " | Time: " << route.runtime_us << " us\n";

    std::cout << "  Stops: ";
    for (size_t i = 0; i < route.visit_order.size(); ++i) {
        int node = route.visit_order[i];
        std::string label = (node >= 0 && node < static_cast<int>(graph.node_names.size()))
                                ? graph.node_names[node]
                                : ("Node " + std::to_string(node));
        std::cout << label;
        if (i + 1 < route.visit_order.size()) std::cout << " -> ";
    }
    std::cout << "\n  Path:  ";
    for (size_t i = 0; i < route.full_path.size(); ++i) {
        std::cout << route.full_path[i];
        if (i + 1 < route.full_path.size()) std::cout << " -> ";
    }
    std::cout << "\n";
}

void BenchmarkSuite::run_all_experiments(const std::vector<Item>& catalog, const StoreGraph& graph) {
    // 1. Standard 0/1 Cart Selection
    {
        print_section("1. Single-Unit Cart Selection (N = " + std::to_string(catalog.size()) +
                      ", Budget = $60)");
        CartConstraints c;
        c.max_budget = 60;
        c.enforce_weight = false;

        auto frac = GreedySolver::solve_fractional(catalog, c.max_budget);
        auto g_price = GreedySolver::solve_01_by_price_density(catalog, c);
        auto g_weight = GreedySolver::solve_01_by_weight_density(catalog, c);
        auto g_half = GreedySolver::solve_01_half_approx(catalog, c);
        auto dp_2d = DPSolver::solve_01_2d(catalog, c.max_budget);
        auto dp_1d = DPSolver::solve_01_space_optimized(catalog, c.max_budget);
        auto bnb_dfs = BnBSolver::solve_bnb_dfs(catalog, c);
        auto bnb_bf = BnBSolver::solve_bnb_best_first(catalog, c);
        auto bt = BnBSolver::solve_backtracking(catalog, c);

        print_comparison_table({frac, g_price, g_weight, g_half, dp_2d, dp_1d, bnb_dfs, bnb_bf, bt},
                               dp_2d.total_value);
        print_solution_details(dp_2d);
    }

    // 2. Greedy Suboptimality Case
    {
        print_section("2. Greedy Suboptimality Case (N = 4, Budget = $100)");
        auto [trap_items, trap_c] = DatasetManager::greedy_trap_instance();
        auto frac = GreedySolver::solve_fractional(trap_items, trap_c.max_budget);
        auto greedy = GreedySolver::solve_01_by_price_density(trap_items, trap_c);
        auto half = GreedySolver::solve_01_half_approx(trap_items, trap_c);
        auto dp = DPSolver::solve_01_2d(trap_items, trap_c.max_budget);
        auto bnb = BnBSolver::solve_bnb_best_first(trap_items, trap_c);

        print_comparison_table({frac, greedy, half, dp, bnb}, dp.total_value);
    }

    // 3. Constrained, Multi-Unit, and Category-Constrained Variants
    {
        print_section("3. Multi-Constraint, Multi-Unit & Category Variants");

        CartConstraints c2d;
        c2d.max_budget = 65;
        c2d.max_weight = 50; // 5.0 kg
        c2d.enforce_weight = true;

        auto g2d = GreedySolver::solve_01_half_approx(catalog, c2d);
        auto dp2d = DPSolver::solve_2d_budget_weight(catalog, c2d);
        auto bnb2d = BnBSolver::solve_bnb_dfs(catalog, c2d);
        std::cout << "\n[A] Budget ($65) + Weight Limit (5.0 kg):\n";
        print_comparison_table({g2d, dp2d, bnb2d}, dp2d.total_value);

        std::cout << "\n[B] Multi-Unit Stock Limit (Budget = $60):\n";
        auto bounded = DPSolver::solve_bounded_binary_split(catalog, 60);
        print_solution_details(bounded);

        std::cout << "\n[C] Required Categories (Produce, Dairy, Protein, Grains; Budget = $60):\n";
        CartConstraints ccat;
        ccat.max_budget = 60;
        ccat.required_categories = {"Produce", "Dairy", "Protein", "Grains"};
        auto cat_dp = DPSolver::solve_category_constrained(catalog, ccat);
        print_solution_details(cat_dp);
    }

    // 4. Store Aisle Navigation Route
    {
        print_section("4. Store Aisle Navigation Route (Optimal Cart, Budget = $60)");
        auto optimal_cart = DPSolver::solve_01_2d(catalog, 60);
        auto exact_route = GraphSolver::plan_route_exact_tsp(graph, optimal_cart.selected_items);
        auto heur_route = GraphSolver::plan_route_nearest_2opt(graph, optimal_cart.selected_items);
        print_route(exact_route, graph);
        print_route(heur_route, graph);
    }

    // 5. Scaling & Large-Budget Case
    {
        print_section("5. Scaling (N = 20, 40, 150) & Large-Budget Case ($2.5M)");

        for (int n : {20, 40, 150}) {
            auto items = DatasetManager::generate_random_catalog(n, 50, 30, 100, 8, 100 + n);
            CartConstraints c;
            c.max_budget = n * 12;
            c.enforce_weight = false;

            std::cout << "\nRandom Catalog: N = " << n << ", Budget = $" << c.max_budget << "\n";
            std::vector<CartSolution> runs;
            runs.push_back(GreedySolver::solve_01_half_approx(items, c));
            runs.push_back(DPSolver::solve_01_2d(items, c.max_budget));
            runs.push_back(DPSolver::solve_01_space_optimized(items, c.max_budget));
            runs.push_back(BnBSolver::solve_bnb_dfs(items, c, 500000));
            runs.push_back(BnBSolver::solve_bnb_best_first(items, c, 500000));
            if (n <= 25) {
                runs.push_back(BnBSolver::solve_backtracking(items, c, 500000));
            }
            print_comparison_table(runs, runs[1].total_value);
        }

        auto big_items = DatasetManager::generate_random_catalog(30, 500000, 50, 1000, 8, 777);
        CartConstraints big_c;
        big_c.max_budget = 2500000;
        std::cout << "\nLarge-Budget Case (N = 30, Budget = $2,500,000):\n";
        auto g_big = GreedySolver::solve_01_half_approx(big_items, big_c);
        auto bnb_dfs_big = BnBSolver::solve_bnb_dfs(big_items, big_c, 500000);
        auto bnb_bf_big = BnBSolver::solve_bnb_best_first(big_items, big_c, 500000);
        print_comparison_table({g_big, bnb_dfs_big, bnb_bf_big}, bnb_bf_big.total_value);
    }
}

} // namespace cart
