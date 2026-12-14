#pragma once

#include "cart_types.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cart {

/**
 * Store aisle routing and prefix-based catalog lookup.
 *
 *  - dijkstra                : O((V + E) log V) shortest paths between store nodes
 *  - plan_route_exact_tsp    : Held-Karp bitmask DP tour (Entrance -> aisles -> Checkout)
 *  - plan_route_nearest_2opt : Nearest-neighbor + 2-opt tour heuristic
 *  - ItemTrie                : Case-insensitive prefix search over catalog items
 */
class GraphSolver {
public:
    struct DijkstraResult {
        std::vector<int> dist;
        std::vector<int> parent;
    };

    static DijkstraResult dijkstra(const StoreGraph& graph, int source);

    static RouteResult plan_route_exact_tsp(const StoreGraph& graph,
                                            const std::vector<SelectedItem>& items);

    static RouteResult plan_route_nearest_2opt(const StoreGraph& graph,
                                               const std::vector<SelectedItem>& items);
};

class ItemTrie {
public:
    ItemTrie();
    ~ItemTrie();
    ItemTrie(ItemTrie&&) noexcept;
    ItemTrie& operator=(ItemTrie&&) noexcept;

    void clear();
    void insert(const Item& item);
    std::vector<Item> search_prefix(const std::string& prefix, int max_results = 10) const;

private:
    struct Node;
    std::unique_ptr<Node> root_;
};

} // namespace cart
