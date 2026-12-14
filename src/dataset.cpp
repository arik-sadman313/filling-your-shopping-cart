#include "dataset.hpp"

#include <fstream>
#include <random>
#include <sstream>

namespace cart {

std::vector<Item> DatasetManager::default_supermarket_catalog() {
    return {
        {1,  "Organic Apples (1kg)",     "Produce",   6,  10, 18, 3, 1},
        {2,  "Avocado Pack (4x)",        "Produce",   8,  6,  20, 2, 1},
        {3,  "Spinach & Kale Mix",       "Produce",   5,  4,  15, 2, 1},
        {4,  "Whole Milk (2L)",          "Dairy",     4,  20, 14, 3, 2},
        {5,  "Greek Yogurt Tub",         "Dairy",     5,  8,  17, 3, 2},
        {6,  "Aged Cheddar Cheese",      "Dairy",     9,  5,  24, 2, 2},
        {7,  "Sourdough Bread",          "Bakery",    5,  7,  16, 2, 3},
        {8,  "Croissant Box (6x)",       "Bakery",    7,  5,  19, 2, 3},
        {9,  "Basmati Rice (5kg)",       "Grains",    14, 50, 35, 2, 4},
        {10, "Rolled Oats (1kg)",        "Grains",    4,  10, 13, 4, 4},
        {11, "Pasta & Marinara Bundle",  "Grains",    7,  12, 21, 3, 4},
        {12, "Free-Range Chicken (1kg)", "Protein",   12, 10, 34, 2, 5},
        {13, "Wild Salmon Fillet",       "Protein",   18, 8,  45, 2, 5},
        {14, "Extra Virgin Olive Oil",   "Pantry",    15, 9,  38, 2, 6},
        {15, "Roasted Coffee Beans",     "Beverages", 13, 5,  36, 2, 7},
        {16, "Green Tea Pack",           "Beverages", 6,  3,  16, 3, 7},
        {17, "Almond Butter Jar",        "Pantry",    10, 6,  27, 2, 6},
        {18, "Dark Chocolate 85%",       "Snacks",    4,  2,  14, 4, 8},
        {19, "Mixed Roasted Nuts",       "Snacks",    11, 5,  29, 2, 8},
        {20, "Sparkling Water (6-pack)", "Beverages", 6,  24, 12, 3, 7}
    };
}

StoreGraph DatasetManager::default_store_graph() {
    StoreGraph g;
    g.num_nodes = 10;
    g.entrance_node = 0;
    g.checkout_node = 9;
    g.node_names = {
        "Entrance",          // 0
        "Aisle 1: Produce",  // 1
        "Aisle 2: Dairy",    // 2
        "Aisle 3: Bakery",   // 3
        "Aisle 4: Grains",   // 4
        "Aisle 5: Protein",  // 5
        "Aisle 6: Pantry",   // 6
        "Aisle 7: Beverages",// 7
        "Aisle 8: Snacks",   // 8
        "Checkout"           // 9
    };
    g.adj.resize(g.num_nodes);

    // Supermarket grid-like aisle topology (distances in meters)
    g.add_undirected_edge(0, 1, 8);
    g.add_undirected_edge(0, 3, 12);
    g.add_undirected_edge(0, 8, 18);

    g.add_undirected_edge(1, 2, 10);
    g.add_undirected_edge(1, 3, 9);
    g.add_undirected_edge(2, 5, 11);
    g.add_undirected_edge(2, 4, 14);
    g.add_undirected_edge(3, 4, 8);
    g.add_undirected_edge(3, 6, 15);
    g.add_undirected_edge(4, 5, 9);
    g.add_undirected_edge(4, 6, 10);
    g.add_undirected_edge(5, 7, 12);
    g.add_undirected_edge(6, 7, 7);
    g.add_undirected_edge(6, 8, 9);
    g.add_undirected_edge(7, 8, 8);

    g.add_undirected_edge(7, 9, 10);
    g.add_undirected_edge(8, 9, 7);
    g.add_undirected_edge(6, 9, 14);

    return g;
}

std::vector<Item> DatasetManager::load_catalog_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return {};

    std::vector<Item> items;
    std::string line;
    bool first_line = true;

    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (first_line) {
            first_line = false;
            if (line.rfind("id,", 0) == 0 || line.rfind("ID,", 0) == 0) {
                continue; // skip CSV header
            }
        }
        std::stringstream ss(line);
        std::string field;
        std::vector<std::string> cols;
        while (std::getline(ss, field, ',')) {
            cols.push_back(field);
        }
        if (cols.size() < 8) continue;

        Item it;
        it.id = std::stoi(cols[0]);
        it.name = cols[1];
        it.category = cols[2];
        it.price = std::stoi(cols[3]);
        it.weight = std::stoi(cols[4]);
        it.value = std::stoi(cols[5]);
        it.max_quantity = std::stoi(cols[6]);
        it.aisle_id = std::stoi(cols[7]);
        items.push_back(std::move(it));
    }
    return items;
}

StoreGraph DatasetManager::load_store_graph(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return {};

    StoreGraph g;
    std::string tag;
    if (!(in >> g.num_nodes >> g.entrance_node >> g.checkout_node)) {
        return {};
    }
    g.node_names.resize(g.num_nodes);
    g.adj.resize(g.num_nodes);

    std::string rest;
    std::getline(in, rest); // consume newline

    for (int i = 0; i < g.num_nodes; ++i) {
        std::string line;
        while (std::getline(in, line) && (line.empty() || line[0] == '#')) {}
        g.node_names[i] = line;
    }

    int u = 0, v = 0, d = 0;
    while (in >> u >> v >> d) {
        g.add_undirected_edge(u, v, d);
    }
    return g;
}

std::pair<std::vector<Item>, CartConstraints> DatasetManager::greedy_trap_instance() {
    // Classic 0/1 Knapsack counterexample:
    // Budget = 100
    // Item A: price=20, value=39 -> density = 1.95 (Greedy picks this!)
    // Item B: price=50, value=95 -> density = 1.90
    // Item C: price=50, value=95 -> density = 1.90
    // Greedy picks A (value 39) + B (value 95) = 134, leaving 30 unused!
    // Optimal (DP / B&B) picks B + C = 190!
    // Even worse case: price=1, val=2 vs price=100, val=100 (1/2-approx trap):
    std::vector<Item> items = {
        {1, "Artisan Snack Box",         "Snacks",   2,  1, 6,   1, 8}, // density 3.0
        {2, "Family Meal Pack A",        "Protein",  50, 5, 100, 1, 5}, // density 2.0
        {3, "Family Meal Pack B",        "Grains",   50, 5, 100, 1, 4}, // density 2.0
        {4, "Mini Drink",                "Beverages",10, 2, 19,  1, 7}  // density 1.9
    };
    CartConstraints c;
    c.max_budget = 100;
    c.max_weight = 20;
    c.enforce_weight = false;
    return {items, c};
}

std::vector<Item> DatasetManager::generate_random_catalog(int n,
                                                          int max_price,
                                                          int max_weight,
                                                          int max_value,
                                                          int num_aisles,
                                                          unsigned int seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> price_dist(1, std::max(1, max_price));
    std::uniform_int_distribution<int> weight_dist(1, std::max(1, max_weight));
    std::uniform_int_distribution<int> val_dist(1, std::max(1, max_value));
    std::uniform_int_distribution<int> qty_dist(1, 5);
    std::uniform_int_distribution<int> aisle_dist(1, std::max(1, num_aisles));

    static const char* kCategories[] = {
        "Produce", "Dairy", "Bakery", "Grains", "Protein", "Pantry", "Beverages", "Snacks"
    };

    std::vector<Item> items;
    items.reserve(n);
    for (int i = 1; i <= n; ++i) {
        Item it;
        it.id = i;
        it.name = "Item_" + std::to_string(i);
        it.category = kCategories[(i - 1) % 8];
        it.price = price_dist(rng);
        it.weight = weight_dist(rng);
        it.value = val_dist(rng);
        it.max_quantity = qty_dist(rng);
        it.aisle_id = aisle_dist(rng);
        items.push_back(std::move(it));
    }
    return items;
}

} // namespace cart
