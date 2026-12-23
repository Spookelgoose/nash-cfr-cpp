# NashCFR — C++20 `CFR+` Exact Nash Equilibrium Solver & Playable Arena

A zero-dependency **C++20 (`-O3`) Counterfactual Regret Minimization Plus (`CFR+`)** solver for two-player zero-sum imperfect-information games, paired with an exact bottom-up **Best-Response Exploitability** verifier and a **zero-backend playable GitHub Pages GTO Arena** (`docs/`).

## Verified C++20 (`-O3`) Benchmarks

| Game | Algorithm | Iterations | Info Sets | P0 Nash EV | Exact Exploitability | Wall Time | Throughput |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **Kuhn Poker** | Vanilla CFR | 3,000 | 12 | `-0.055468` | `0.004195` | `13.8 ms` | `11.74M nodes/s` |
| **Kuhn Poker** | **CFR+** | **3,000** | **12** | **`-0.055556`** *(exact `-1/18`)* | **`0.000039`** *(107× lower)* | `14.8 ms` | **`21.91M nodes/s`** |
| **Leduc Hold'em** | Vanilla CFR | 5,000 | 288 | `-0.088064` | `0.014832` | `485.5 ms` | `19.93M nodes/s` |
| **Leduc Hold'em** | **CFR+** | **5,000** | **288** | **`-0.085606`** | **`0.000014`** *(1,059× lower)* | `950.1 ms` | **`20.37M nodes/s`** |
| **Bridge Finesse Signaling** | Vanilla CFR | 3,000 | 5 | `+0.182207 IMP` | `0.019803 IMP` | `3.4 ms` | `15.82M nodes/s` |
| **Bridge Finesse Signaling** | **CFR+** | **3,000** | **5** | **`+0.182398 IMP`** | **`0.000953 IMP`** *(21× lower)* | `7.1 ms` | **`15.19M nodes/s`** |

## Key Engineering Highlights
- **Exact Tammelin (2014) `CFR+`:** Accumulates counterfactual regrets across all chance outcomes within each information set before applying per-iteration `max(0, R + r)` flooring, alternating player updates, and linear `t`-weighted strategy averaging.
- **Exact Best-Response Exploitability DP:** Computes true `0.5 × (BR₀ + BR₁)` via bottom-up dynamic programming across perfect-recall information sets — zero sampling noise.
- **3 Imperfect-Information Games:** Kuhn Poker (12 info sets), full 2-round 6-card Leduc Hold'em (288 info sets), and an authentic Contract Bridge **Restricted Choice / False-Carding the 10** subgame (`A-K-J-x` missing `Q-10-x-x-x`, where West mixes `Drop_10` from both `Q-10` [56.5%] and `10-x` [50.1%], and Declarer mixes `Finesse_J` vs. `Drop_AK` shifting from 60.2% → 46.8% finesse on `Drop_10`).
- **Zero-Backend Playable GTO Arena (`docs/index.html`):** Play live hands against the exact C++20-solved Nash strategy tables (up to `21.9M nodes/s`) with real-time GTO Coach feedback, log-scale convergence curves, and a searchable 305-infoset strategy heatmap.

## Build & Verify Locally
```bash
g++ -O3 -std=c++20 -Wall -Wextra -Werror -Icpp/include cpp/tests/cfr_tests.cpp -o build/cfr_tests
./build/cfr_tests

g++ -O3 -std=c++20 -Wall -Wextra -Werror -Icpp/include cpp/src/export_nash.cpp -o build/export_nash
./build/export_nash docs/nash_data.js
```
