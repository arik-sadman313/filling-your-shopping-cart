#pragma once

#include "cart_types.hpp"
#include <string>
#include <vector>

namespace cart {

/**
 * Catalog loaders, store graph loaders, and synthetic dataset generators.
 */
class DatasetManager {
public:
    static std::vector<Item> default_supermarket_catalog();
    static StoreGraph default_store_graph();

    static std::vector<Item> load_catalog_csv(const std::string& path);
    static StoreGraph load_store_graph(const std::string& path);

    // Classic instance where 0/1 Greedy fails badly against DP & B&B
    static std::pair<std::vector<Item>, CartConstraints> greedy_trap_instance();

    // Synthetic random instance generator for scaling experiments
    static std::vector<Item> generate_random_catalog(int n,
                                                     int max_price,
                                                     int max_weight,
                                                     int max_value,
                                                     int num_aisles = 8,
                                                     unsigned int seed = 42);
};

} // namespace cart
