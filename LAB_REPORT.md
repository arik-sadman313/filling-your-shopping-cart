# Lab Report: Filling Your Shopping Cart

**Language:** C++17  
**Project Goal:** Optimize item selection in a constrained shopping cart (budget, weight, stock limits, and required categories) and compute the shortest in-store pickup route across store aisles.

---

## 1. Problem Formulation

Given $N$ catalog items where item $i$ has price $p_i \ge 0$, weight $w_i \ge 0$ (in $0.1\text{ kg}$ units), utility score $v_i \ge 0$, stock limit $q_i \ge 1$, category $c_i$, and store aisle $a_i$:

1. **Cart Selection:** Choose item counts $x_i$ maximizing $\sum_{i=1}^N v_i x_i$ subject to:
   - Budget constraint: $\sum_{i=1}^N p_i x_i \le B$
   - Optional weight limit: $\sum_{i=1}^N w_i x_i \le W$
   - Domain constraint: $x_i \in \{0, 1\}$ (0/1), $x_i \in \{0, \dots, q_i\}$ (bounded), or $x_i \in [0, 1]$ (fractional)
   - Optional category requirement: at least one item selected from each required category.
2. **Store Pickup Routing:** Given an undirected weighted store graph $G = (V, E)$, find the shortest walk starting at `Entrance`, visiting every distinct aisle needed by the selected cart items, and ending at `Checkout`.

---

## 2. Algorithms Used & Complexity Analysis

| Algorithm | Purpose | Time Complexity | Space Complexity | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Fractional Greedy** | Divisible-item cart & LP upper bound | $O(N \log N)$ | $O(N)$ | Optimal for fractional items; upper bound for 0/1 |
| **0/1 Greedy (Density / 1/2-Approx)** | Fast heuristic selection | $O(N \log N)$ | $O(N)$ | 1/2-approx takes $\max(\text{greedy}, \text{best single item})$ |
| **DP (2D Table)** | Exact 0/1 budget optimization | $O(N \cdot B)$ | $O(N \cdot B)$ | Pseudo-polynomial; reconstructs items via table |
| **DP (Divide & Conquer / Hirschberg)** | Exact 0/1 budget optimization | $O(N \cdot B)$ | $O(B)$ | Linear auxiliary space with full item reconstruction |
| **DP (Bounded Binary-Split)** | Multi-unit stock limit $q_i$ | $O(B \sum \log q_i)$ | $O(B \sum \log q_i)$ | Splits stock into $1, 2, 4, \dots$ bundles |
| **DP (2D Budget + Weight)** | Joint budget & weight optimization | $O(N \cdot B \cdot W)$ | $O(N \cdot B \cdot W)$ | Exact under two simultaneous capacities |
| **DP (Category-Constrained)** | Essential categories coverage | $O(N \cdot B)$ | $O(N \cdot B)$ | Grouped DP enforcing $\ge 1$ item per required category |
| **Backtracking (DFS)** | Unpruned exact baseline | $O(2^N)$ | $O(N)$ | Exponential without upper-bound pruning |
| **Branch & Bound (DFS / Best-First)** | Exact search with LP pruning | $O(2^N)$ worst, heavily pruned | $O(N)$ / $O(\text{nodes})$ | Independent of budget magnitude $B$ |
| **Dijkstra + Held-Karp Bitmask DP** | Exact aisle tour ($K$ target aisles) | $O(K(V+E)\log V + K^2 2^K)$ | $O(K \cdot 2^K + V)$ | Exact for $K \le 15$ |
| **Dijkstra + Nearest-Neighbor + 2-Opt** | Scalable aisle tour heuristic | $O(K(V+E)\log V + K^2)$ | $O(K + V)$ | Fallback when $K > 15$ |
| **Prefix Trie (`ItemTrie`)** | Interactive item lookup | $O(L + \text{matches})$ | $O(\sum \|name\|)$ | Case-insensitive prefix matching |

---

## 3. Scaling Behavior & Observed Benchmark Results

All measurements below were recorded from `./build/shopping_cart --benchmark` (compiled with `g++ -std=c++17 -O2`).

### 3.1 Single-Unit Cart ($N = 20$, Budget $= \$60$)

| Solver | Score | Cost | Wt (kg) | Time ($\mu$s) | States | Pruned | Gap (%) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Fractional Greedy | 184.15 | $60 | 8.6 | 6 | 30 | 0 | -0.63% |
| Greedy (Value/Price) | 181 | $59 | 8.8 | 3 | 40 | 0 | 1.09% |
| Greedy (Value/Weight) | 159 | $59 | 2.8 | 2 | 40 | 0 | 13.11% |
| DP (2D Table) | 183 | $60 | 8.3 | 7 | 1,220 | 0 | 0.00% |
| DP (Divide & Conquer) | 183 | $60 | 8.4 | 8 | 1,745 | 0 | 0.00% |
| Branch & Bound (DFS) | 183 | $60 | 8.3 | 13 | 38 | 37 | 0.00% |
| Branch & Bound (Best-First) | 183 | $60 | 8.3 | 22 | 31 | 32 | 0.00% |
| Backtracking (DFS) | 183 | $60 | 8.3 | 1,527 | 394,230 | 123,325 | 0.00% |

**Observation:** LP upper-bound pruning reduced explored nodes from **394,230** (unpruned backtracking) down to **31–38** (Branch & Bound).

### 3.2 Greedy Suboptimality ($N = 4$, Budget $= \$100$)

- `Greedy (Value/Price)` and `Greedy (1/2-Approx)` scored **125** (`$62`, leaving `$38` unused) — a **37.50% optimality gap**.
- `DP (2D Table)` and `Branch & Bound (Best-First)` both achieved the exact optimum of **200** (`$100`).

### 3.3 Data Scaling ($N = 20, 40, 150$) and Large-Budget Case ($B = \$2{,}500{,}000$)

- **$N = 20, B = \$240$:** `DP (2D Table)` = 12 $\mu$s (4,820 states); `Backtracking (DFS)` = 4,136 $\mu$s (500,000 states, hit node cap).
- **$N = 40, B = \$480$:** `DP (2D Table)` = 62 $\mu$s (19,240 states); `Branch & Bound (DFS)` = 19 $\mu$s (175 states).
- **$N = 150, B = \$1{,}800$:** `DP (2D Table)` = 872 $\mu$s (270,150 states); `DP (Divide & Conquer)` = 346 $\mu$s ($O(B)$ memory); `Branch & Bound (Best-First)` = 47 $\mu$s (142 states); `Greedy (1/2-Approx)` = 26 $\mu$s (0.25% gap).
- **Large Budget ($N = 30, B = \$2{,}500{,}000$):** A 2D DP table of size $30 \times 2{,}500{,}000$ (`int`) would require ~300 MB and $7.5 \times 10^7$ state transitions. `Branch & Bound (DFS)` solved it to exact optimality (**9953**) in **6 $\mu$s** (31 states) because its search depends on $N$ and bound tightness, not on the magnitude of $B$.

### 3.4 Store Aisle Routing ($B = \$60$ Optimal Cart)

- `Dijkstra + Held-Karp TSP`: **77 m** total walking distance in 21 $\mu$s (`Entrance -> Aisle 1 -> Aisle 3 -> Aisle 4 -> Aisle 2 -> Aisle 5 -> Aisle 7 -> Aisle 8 -> Checkout`).

---

## 4. Edge-Case Handling

- **Empty Input:** Empty catalogs, empty search prefixes, empty required-category lists, and zero budgets return cleanly with explanatory status messages instead of crashing or returning silent zeros.
- **Duplicate Values:** Duplicate item names/entries in the catalog are preserved with distinct IDs and indexed by `ItemTrie`; duplicate required categories and multiple selected items sharing the same aisle are deduplicated before DP grouping and TSP routing.
- **Unreachable Targets:** Missing required categories or budgets below minimum category cost report exact infeasibility notes. Out-of-range aisle IDs or disconnected store graph nodes return `reachable = false` (`status_note` + offending aisle IDs) rather than sentinel `INF` distances.

---

## 5. Team Contributions & Assessment Preparation

| Member | Student ID | Module | Key Topics for Individual Interview |
| :--- | :--- | :--- | :--- |
| Arik Sadman (Lead) | 253-15-196 | Core types, CSV/graph loaders, CLI, benchmark harness | Data structures, benchmark methodology, edge-case handling |
| Arpita Kundu | 253-15-523 | `GreedySolver` | Greedy-choice property, fractional vs 0/1 counterexamples, 1/2-approximation proof |
| SK Sadid | 253-25-835 | `DPSolver` | State transitions, Hirschberg $O(B)$ space reduction, binary splitting, 2D & grouped DP |
| Jannatun Sayedatun Nesa | 253-15-386 | `BnBSolver` | LP relaxation upper bounds, DFS vs Best-First PQ, why B&B beats pseudo-polynomial DP for large $B$ |
| Tonmoy Ahmed | 253-15-836 | `GraphSolver` & `ItemTrie` | Dijkstra priority queue, Held-Karp bitmask DP vs 2-Opt local search, Trie prefix complexity |
