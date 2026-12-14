#pragma once

#include <string>
#include <utility>
#include <vector>

namespace cart {

/**
 * Represents a purchasable item in the store catalog.
 * Integer cost/weight units keep Dynamic Programming tables exact and fast.
 */
struct Item {
    int id = 0;
    std::string name;
    std::string category;
    int price = 0;         // Cost in currency units (e.g., $)
    int weight = 0;        // Weight/volume units (e.g., 100g units or kg)
    int value = 0;         // Utility / satisfaction score
    int max_quantity = 1;  // Available stock (used in bounded knapsack)
    int aisle_id = 1;      // Store graph node where the item is located
};

/**
 * Constraints for filling the shopping cart.
 */
struct CartConstraints {
    int max_budget = 0;
    int max_weight = 0;
    bool enforce_weight = false;
    std::vector<std::string> required_categories;
};

/**
 * Represents one item entry placed inside a cart solution.
 */
struct SelectedItem {
    Item item;
    int quantity = 1;      // Discrete count (used by 0/1 and Bounded solvers)
    double fraction = 1.0; // Fractional portion in (0, 1] (used by Fractional Greedy)
};

/**
 * Unified output structure returned by all cart optimization algorithms
 * (Greedy, Dynamic Programming, Branch-and-Bound) for fair benchmarking.
 */
struct CartSolution {
    std::string algorithm_name;
    std::vector<SelectedItem> selected_items;
    double total_value = 0.0;
    double total_cost = 0.0;
    double total_weight = 0.0;
    long long runtime_us = 0;
    long long states_explored = 0; // DP cells, B&B nodes, or Greedy steps
    long long pruned_branches = 0; // Applicable to Branch-and-Bound
    bool is_optimal = false;
    std::string complexity_note;
    std::string status_note;
};

/**
 * Weighted undirected graph representing aisles/departments in a store.
 */
struct StoreGraph {
    int num_nodes = 0;
    int entrance_node = 0;
    int checkout_node = 0;
    std::vector<std::string> node_names;
    // adj[u] stores pairs of (v, distance_in_meters)
    std::vector<std::vector<std::pair<int, int>>> adj;

    void add_undirected_edge(int u, int v, int dist) {
        if (u >= 0 && u < num_nodes && v >= 0 && v < num_nodes) {
            adj[u].emplace_back(v, dist);
            adj[v].emplace_back(u, dist);
        }
    }
};

/**
 * Result of store aisle routing optimization (Dijkstra + TSP / 2-opt).
 */
struct RouteResult {
    std::string algorithm_name;
    std::vector<int> visit_order; // Sequence of target aisle nodes (Entrance -> Aisles -> Checkout)
    std::vector<int> full_path;   // Expanded shortest walk across all store nodes
    std::vector<int> unreachable_aisles;
    int total_distance = 0;
    long long runtime_us = 0;
    bool reachable = true;
    std::string status_note;
};

} // namespace cart
