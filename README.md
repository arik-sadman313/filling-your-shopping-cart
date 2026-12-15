# Filling Your Shopping Cart

C++17 implementation of shopping cart optimization and in-store route planning. Built as a 5-module project comparing greedy heuristics, dynamic programming, branch-and-bound, and graph shortest-path/tour algorithms.

## Team & Module Ownership

| Member | ID | Component | Files | Scope |
| :--- | :--- | :--- | :--- | :--- |
| **Arik Sadman** (Lead) | 253-15-196 | Core, Data & CLI | `include/cart_types.hpp`, `include/dataset.hpp`, `src/dataset.cpp`, `include/benchmark.hpp`, `src/benchmark.cpp`, `src/main.cpp` | Domain types, CSV/graph loaders, synthetic benchmark instances, interactive CLI, timing & optimality comparison. |
| **Arpita Kundu** | 253-15-523 | Greedy Heuristics | `include/greedy_solver.hpp`, `src/greedy_solver.cpp` | Fractional knapsack ($O(N \log N)$), 0/1 density heuristics (value/price, value/weight), and 1/2-approximation greedy. |
| **SK Sadid** | 253-25-835 | Dynamic Programming | `include/dp_solver.hpp`, `src/dp_solver.cpp` | 2D table 0/1 DP ($O(NB)$), Hirschberg $O(B)$-space D&C DP, binary-splitting bounded DP ($O(B \sum \log q_i)$), 2D budget+weight DP ($O(NBW)$), and category-constrained DP. |
| **Jannatun Sayedatun Nesa** | 253-15-386 | State-Space Search | `include/bnb_solver.hpp`, `src/bnb_solver.cpp` | Baseline DFS backtracking, DFS branch-and-bound with fractional upper bound, and best-first priority-queue branch-and-bound. |
| **Tonmoy Ahmed** | 253-15-836 | Store Routing & Search | `include/graph_solver.hpp`, `src/graph_solver.cpp` | Dijkstra shortest paths ($O((V+E)\log V)$), Held-Karp bitmask DP TSP ($O(K^2 2^K)$), nearest-neighbor + 2-opt tour heuristic, and prefix trie catalog search. |

## Quick Launch (No Terminal Commands Required)

- **Windows:** Double-click / tap [`launch.bat`](launch.bat). It automatically builds `build\shopping_cart.exe` on first run (using `g++`, `cmake`, or MSVC `cl`) and launches the interactive app. Pass `--rebuild` to force a fresh build.
- **Linux (KDE / GNOME / XFCE):** Double-click / tap [`ShoppingCart.desktop`](ShoppingCart.desktop) or [`launch.sh`](launch.sh). It opens a terminal window, builds if needed, and launches the interactive app.
- **macOS / Terminal:** Run `./launch.sh` (or double-click `launch.sh` if associated with Terminal).

## Build & Run

Using Make:

```bash
make all        # build CLI and unit tests
make test       # run test suite
make benchmark  # run benchmark suite
make run        # launch interactive CLI
```

Using CMake:

```bash
cmake -S . -B build_cmake
cmake --build build_cmake
ctest --test-dir build_cmake --output-on-failure
./build_cmake/shopping_cart --benchmark
```

## Input Formats

- `data/supermarket_catalog.csv`: `id,name,category,price,weight,value,max_quantity,aisle_id` (weight is stored in `100g` integer units so `10` = `1.0 kg`).
- `data/store_graph.txt`: node count, entrance index, checkout index, node labels, and undirected weighted edges (`u v distance_m`).
