#include "benchmark.hpp"
#include "bnb_solver.hpp"
#include "dataset.hpp"
#include "dp_solver.hpp"
#include "graph_solver.hpp"
#include "greedy_solver.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace cart;

namespace {

void clear_stdin() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

int read_int(const std::string& prompt, int min_val = 0) {
    while (true) {
        std::cout << prompt;
        int x = 0;
        if (std::cin >> x && x >= min_val) {
            clear_stdin();
            return x;
        }
        std::cout << "  Please enter an integer >= " << min_val << ".\n";
        clear_stdin();
    }
}

double read_double(const std::string& prompt, double min_val = 0.0) {
    while (true) {
        std::cout << prompt;
        double x = 0.0;
        if (std::cin >> x && x >= min_val) {
            clear_stdin();
            return x;
        }
        std::cout << "  Please enter a number >= " << min_val << ".\n";
        clear_stdin();
    }
}

bool read_yes_no(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return !line.empty() && (line[0] == 'y' || line[0] == 'Y' || line[0] == '1');
}

void print_usage(const char* prog) {
    std::cout << "Usage: " << prog << " [options]\n"
              << "  --benchmark        Run solver benchmarks and exit\n"
              << "  --catalog <file>   Load item catalog from CSV\n"
              << "  --graph <file>     Load store aisle layout file\n"
              << "  --help             Show this help message\n";
}

void rebuild_trie(ItemTrie& trie, const std::vector<Item>& catalog) {
    trie.clear();
    for (const auto& it : catalog) {
        trie.insert(it);
    }
}

void run_interactive(std::vector<Item> catalog, const StoreGraph& graph) {
    const std::vector<Item> default_catalog = catalog;
    ItemTrie trie;
    rebuild_trie(trie, catalog);

    CartSolution last_solution = DPSolver::solve_01_2d(catalog, 60);

    while (true) {
        std::cout << "\n============================================================\n"
                  << "  Shopping Cart Optimizer & Store Navigator\n"
                  << "============================================================\n"
                  << "  1. Browse Store Catalog (" << catalog.size() << " items)\n"
                  << "  2. Search Items\n"
                  << "  3. Optimize Cart (Budget & Weight Limit)\n"
                  << "  4. Optimize Cart (Allow Multiple Quantities)\n"
                  << "  5. Optimize Cart (Required Categories)\n"
                  << "  6. Plan Store Pickup Route\n"
                  << "  7. Run Solver Benchmarks\n"
                  << "  8. Manage Catalog (Add / Clear / Reset)\n"
                  << "  0. Exit\n"
                  << "------------------------------------------------------------\n";
        int choice = read_int("Select option: ", 0);

        if (choice == 0) {
            break;
        } else if (choice == 1) {
            if (catalog.empty()) {
                std::cout << "Catalog is currently empty.\n";
            } else {
                BenchmarkSuite::print_catalog(catalog);
            }
        } else if (choice == 2) {
            if (catalog.empty()) {
                std::cout << "Catalog is empty; nothing to search.\n";
                continue;
            }
            std::cout << "Search prefix (e.g. 'org', 'gr', 'ch'): ";
            std::string prefix;
            std::getline(std::cin, prefix);
            if (prefix.empty()) {
                std::cout << "Empty prefix entered; showing up to 15 catalog items:\n";
            }
            auto matches = trie.search_prefix(prefix, 15);
            if (matches.empty()) {
                std::cout << "No matching items found for '" << prefix << "'.\n";
            } else {
                BenchmarkSuite::print_catalog(matches);
            }
        } else if (choice == 3) {
            if (catalog.empty()) {
                std::cout << "Catalog is empty. Add items (option 8) before optimizing.\n";
                continue;
            }
            int budget = read_int("Budget ($): ", 0);
            double weight_kg = read_double("Max cart weight in kg (0 for no limit): ", 0.0);

            CartConstraints c;
            c.max_budget = budget;
            c.enforce_weight = (weight_kg > 0.0);
            c.max_weight = static_cast<int>(std::llround(weight_kg * 10.0));

            CartSolution exact_dp = c.enforce_weight
                                        ? DPSolver::solve_2d_budget_weight(catalog, c)
                                        : DPSolver::solve_01_2d(catalog, c.max_budget);
            BenchmarkSuite::print_solution_details(exact_dp);
            last_solution = exact_dp;

            if (read_yes_no("\nShow solver comparison? (y/n): ")) {
                std::vector<CartSolution> results;
                if (!c.enforce_weight) {
                    results.push_back(GreedySolver::solve_fractional(catalog, c.max_budget));
                }
                results.push_back(GreedySolver::solve_01_by_price_density(catalog, c));
                results.push_back(GreedySolver::solve_01_by_weight_density(catalog, c));
                results.push_back(GreedySolver::solve_01_half_approx(catalog, c));
                results.push_back(exact_dp);
                if (!c.enforce_weight) {
                    results.push_back(DPSolver::solve_01_space_optimized(catalog, c.max_budget));
                }
                results.push_back(BnBSolver::solve_bnb_dfs(catalog, c));
                results.push_back(BnBSolver::solve_bnb_best_first(catalog, c));
                BenchmarkSuite::print_comparison_table(results, exact_dp.total_value);
            }
        } else if (choice == 4) {
            if (catalog.empty()) {
                std::cout << "Catalog is empty. Add items (option 8) before optimizing.\n";
                continue;
            }
            int budget = read_int("Budget ($): ", 0);
            last_solution = DPSolver::solve_bounded_binary_split(catalog, budget);
            BenchmarkSuite::print_solution_details(last_solution);
        } else if (choice == 5) {
            if (catalog.empty()) {
                std::cout << "Catalog is empty. Add items (option 8) before optimizing.\n";
                continue;
            }
            int budget = read_int("Budget ($): ", 0);
            std::cout << "Required categories (space-separated, e.g. Produce Dairy Protein): ";
            std::string line;
            std::getline(std::cin, line);
            std::istringstream iss(line);
            CartConstraints c;
            c.max_budget = budget;
            std::string cat;
            while (iss >> cat) {
                c.required_categories.push_back(cat);
            }
            if (c.required_categories.empty()) {
                std::cout << "No categories specified; optimizing by budget only.\n";
            }
            last_solution = DPSolver::solve_category_constrained(catalog, c);
            BenchmarkSuite::print_solution_details(last_solution);
        } else if (choice == 6) {
            if (last_solution.selected_items.empty()) {
                std::cout << "Current cart is empty; showing direct entrance-to-checkout route.\n";
            }
            auto exact_route =
                GraphSolver::plan_route_exact_tsp(graph, last_solution.selected_items);
            auto heur_route =
                GraphSolver::plan_route_nearest_2opt(graph, last_solution.selected_items);
            BenchmarkSuite::print_route(exact_route, graph);
            if (heur_route.reachable && exact_route.reachable &&
                heur_route.total_distance != exact_route.total_distance) {
                BenchmarkSuite::print_route(heur_route, graph);
            }
        } else if (choice == 7) {
            BenchmarkSuite::run_all_experiments(catalog, graph);
        } else if (choice == 8) {
            std::cout << "\nCatalog Management:\n"
                      << "  1. Add Custom Item\n"
                      << "  2. Clear Catalog (test empty catalog)\n"
                      << "  3. Reset to Default Catalog\n"
                      << "  0. Back\n";
            int sub = read_int("Choice: ", 0);
            if (sub == 1) {
                Item item;
                int max_id = 0;
                for (const auto& existing : catalog) {
                    if (existing.id > max_id) max_id = existing.id;
                }
                item.id = max_id + 1;

                std::cout << "Item name: ";
                std::getline(std::cin, item.name);
                if (item.name.empty()) {
                    std::cout << "Item name cannot be empty. Cancelled.\n";
                    continue;
                }
                for (const auto& existing : catalog) {
                    if (existing.name == item.name) {
                        std::cout << "Note: an item named '" << item.name
                                  << "' already exists (adding duplicate entry with ID "
                                  << item.id << ").\n";
                        break;
                    }
                }
                std::cout << "Category: ";
                std::getline(std::cin, item.category);
                if (item.category.empty()) item.category = "General";

                item.price = read_int("Price ($): ", 0);
                double w_kg = read_double("Weight (kg): ", 0.0);
                item.weight = static_cast<int>(std::llround(w_kg * 10.0));
                item.value = read_int("Utility score: ", 0);
                item.max_quantity = read_int("Stock quantity: ", 1);
                item.aisle_id = read_int("Aisle ID (1-8 in default store): ", 0);

                catalog.push_back(item);
                rebuild_trie(trie, catalog);
                std::cout << "Added '" << item.name << "' (ID " << item.id << ").\n";
            } else if (sub == 2) {
                catalog.clear();
                last_solution = CartSolution{};
                rebuild_trie(trie, catalog);
                std::cout << "Catalog cleared.\n";
            } else if (sub == 3) {
                catalog = default_catalog;
                rebuild_trie(trie, catalog);
                last_solution = DPSolver::solve_01_2d(catalog, 60);
                std::cout << "Catalog restored (" << catalog.size() << " items).\n";
            }
        } else {
            std::cout << "Invalid option.\n";
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    bool benchmark_mode = false;
    std::string catalog_path;
    std::string graph_path;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--benchmark" || arg == "-b") {
            benchmark_mode = true;
        } else if (arg == "--catalog" && i + 1 < argc) {
            catalog_path = argv[++i];
        } else if (arg == "--graph" && i + 1 < argc) {
            graph_path = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            return 0;
        } else {
            std::cerr << "Unknown argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    std::vector<Item> catalog;
    if (!catalog_path.empty()) {
        catalog = DatasetManager::load_catalog_csv(catalog_path);
    } else {
        for (const char* candidate : {
                 "data/supermarket_catalog.csv",
                 "../data/supermarket_catalog.csv",
                 "../../data/supermarket_catalog.csv"}) {
            catalog = DatasetManager::load_catalog_csv(candidate);
            if (!catalog.empty()) break;
        }
    }
    if (catalog.empty()) {
        catalog = DatasetManager::default_supermarket_catalog();
    }

    StoreGraph graph;
    if (!graph_path.empty()) {
        graph = DatasetManager::load_store_graph(graph_path);
    } else {
        for (const char* candidate : {
                 "data/store_graph.txt",
                 "../data/store_graph.txt",
                 "../../data/store_graph.txt"}) {
            graph = DatasetManager::load_store_graph(candidate);
            if (graph.num_nodes > 0) break;
        }
    }
    if (graph.num_nodes == 0) {
        graph = DatasetManager::default_store_graph();
    }

    if (benchmark_mode) {
        BenchmarkSuite::run_all_experiments(catalog, graph);
        return 0;
    }

    run_interactive(catalog, graph);
    return 0;
}
