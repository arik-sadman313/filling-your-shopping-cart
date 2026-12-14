#pragma once

#include "cart_types.hpp"
#include <vector>

namespace cart {

/**
 * Exact Dynamic Programming solvers for cart optimization.
 *
 *  - solve_01_2d                  : O(N*B) time, O(N*B) space
 *  - solve_01_space_optimized     : O(N*B) time, O(B) auxiliary space (Hirschberg D&C)
 *  - solve_bounded_binary_split   : O(B * sum log Q_i) time for multi-unit stock limits
 *  - solve_2d_budget_weight       : O(N*B*W) time, joint budget and weight limits
 *  - solve_category_constrained   : O(N*B) time, requires >= 1 item per required category
 */
class DPSolver {
public:
    static CartSolution solve_01_2d(const std::vector<Item>& items, int max_budget);

    static CartSolution solve_01_space_optimized(const std::vector<Item>& items, int max_budget);

    static CartSolution solve_bounded_binary_split(const std::vector<Item>& items, int max_budget);

    static CartSolution solve_2d_budget_weight(const std::vector<Item>& items,
                                               const CartConstraints& constraints);

    static CartSolution solve_category_constrained(const std::vector<Item>& items,
                                                   const CartConstraints& constraints);
};

} // namespace cart
