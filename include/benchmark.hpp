#pragma once

#include "cart_types.hpp"
#include <vector>

namespace cart {

/**
 * Console formatting and solver benchmarking utilities.
 */
class BenchmarkSuite {
public:
    static void print_catalog(const std::vector<Item>& items);
    static void print_solution_details(const CartSolution& sol);
    static void print_comparison_table(const std::vector<CartSolution>& solutions,
                                       double reference_optimal = -1.0);
    static void print_route(const RouteResult& route, const StoreGraph& graph);

    static void run_all_experiments(const std::vector<Item>& catalog, const StoreGraph& graph);
};

} // namespace cart
