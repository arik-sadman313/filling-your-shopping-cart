#pragma once

#include "cart_types.hpp"
#include <vector>

namespace cart {

/**
 * State-space search solvers: Backtracking and Branch-and-Bound.
 *
 *  - solve_backtracking   : Baseline DFS with feasibility checks only
 *  - solve_bnb_dfs        : DFS Branch-and-Bound using fractional LP upper bound
 *  - solve_bnb_best_first : Priority-queue Best-First Branch-and-Bound
 */
class BnBSolver {
public:
    static CartSolution solve_backtracking(const std::vector<Item>& items,
                                           const CartConstraints& constraints,
                                           long long node_limit = 2000000);

    static CartSolution solve_bnb_dfs(const std::vector<Item>& items,
                                      const CartConstraints& constraints,
                                      long long node_limit = 5000000);

    static CartSolution solve_bnb_best_first(const std::vector<Item>& items,
                                             const CartConstraints& constraints,
                                             long long node_limit = 5000000);
};

} // namespace cart
