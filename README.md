# NashCFR — C++20 `CFR+` Exact Nash Equilibrium Solver & Playable Arena

A zero-dependency **C++20 (`-O3`) Counterfactual Regret Minimization Plus (`CFR+`)** solver for two-player zero-sum imperfect-information games, paired with an exact bottom-up **Best-Response Exploitability** verifier and a **zero-backend playable GitHub Pages GTO Arena** (`docs/`).

## Verified C++20 (`-O3`) Benchmarks

| Game | Algorithm | Iterations | Info Sets | P0 Nash EV | Exact Exploitability | Wall Time | Throughput |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **Kuhn Poker** | Vanilla CFR | 3,000 | 12 | `-0.055468` | `0.004195` | `8.6 ms` | `18.94M nodes/s` |
| **Kuhn Poker** | **CFR+** | **3,000** | **12** | **`-0.055556`** *(exact `-1/18`)* | **`0.000039`** *(107× lower)* | `15.8 ms` | **`20.53M nodes/s`** |
| **Leduc Hold'em** | Vanilla CFR | 5,000 | 288 | `-0.088064` | `0.014832` | `474.0 ms` | `20.41M nodes/s` |
| **Leduc Hold'em** | **CFR+** | **5,000** | **288** | **`-0.085606`** | **`0.000014`** *(1,059× lower)* | `1,515.9 ms` | **`12.76M nodes/s`** |
| **Bridge Finesse Signaling** | Vanilla CFR | 3,000 | 5 | `-0.387823 IMP` | `0.005400 IMP` | `5.3 ms` | `15.39M nodes/s` |
| **Bridge Finesse Signaling** | **CFR+** | **3,000** | **5** | **`-0.384741 IMP`** | **`0.000024 IMP`** *(225× lower)* | `10.9 ms` | **`14.88M nodes/s`** |

## Key Engineering Highlights
- **Exact Tammelin (2014) `CFR+`:** Accumulates counterfactual regrets across all chance outcomes within each information set before applying per-iteration `max(0, R + r)` flooring, alternating player updates, and linear `t`-weighted strategy averaging.
- **Exact Best-Response Exploitability DP:** Computes true `0.5 × (BR₀ + BR₁)` via bottom-up dynamic programming across perfect-recall information sets — zero sampling noise.
- **3 Imperfect-Information Games:** Kuhn Poker (12 info sets), full 2-round 6-card Leduc Hold'em (288 info sets), and a custom Contract Bridge deceptive-signaling subgame (*Queen Finesse vs. Play for the Drop*).
- **Zero-Backend Playable GTO Arena (`docs/index.html`):** Play live hands against the exact C++20-solved Nash strategy tables with real-time GTO Coach feedback, log-scale convergence curves, and a searchable 305-infoset strategy heatmap.

## Build & Verify Locally
```bash
g++ -O3 -std=c++20 -Wall -Wextra -Werror -Icpp/include cpp/tests/cfr_tests.cpp -o build/cfr_tests
./build/cfr_tests

g++ -O3 -std=c++20 -Wall -Wextra -Werror -Icpp/include cpp/src/export_nash.cpp -o build/export_nash
./build/export_nash docs/nash_data.js
```
