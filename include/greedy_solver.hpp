#pragma once

#include "cart_types.hpp"
#include <vector>

namespace cart {

/**
 * Greedy and approximation heuristics for shopping cart selection.
 *
 *  - solve_fractional           : O(N log N), optimal for divisible items
 *  - solve_01_by_price_density  : O(N log N), 0/1 greedy by value/price
 *  - solve_01_by_weight_density : O(N log N), 0/1 greedy by value/weight
 *  - solve_01_half_approx       : O(N log N), max of density greedy and best single item
 */
class GreedySolver {
public:
    static CartSolution solve_fractional(const std::vector<Item>& items, int max_budget);

    static CartSolution solve_01_by_price_density(const std::vector<Item>& items,
                                                  const CartConstraints& constraints);

    static CartSolution solve_01_by_weight_density(const std::vector<Item>& items,
                                                   const CartConstraints& constraints);

    static CartSolution solve_01_half_approx(const std::vector<Item>& items,
                                             const CartConstraints& constraints);
};

} // namespace cart
