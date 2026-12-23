#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nash {

struct InfoSetNode {
    std::vector<double> regret_sum;
    std::vector<double> iter_regret;
    std::vector<double> strategy_sum;
    std::vector<double> cur_strategy;
    std::vector<std::string> action_labels;

    InfoSetNode() = default;
    explicit InfoSetNode(std::vector<std::string> labels)
        : regret_sum(labels.size(), 0.0),
          iter_regret(labels.size(), 0.0),
          strategy_sum(labels.size(), 0.0),
          cur_strategy(labels.size(), 1.0 / static_cast<double>(labels.size())),
          action_labels(std::move(labels)) {}

    // Regret Matching (used by both Vanilla CFR and CFR+; CFR+ floors regret_sum at 0 on update)
    const std::vector<double>& compute_strategy() {
        const size_t n = regret_sum.size();
        double norm = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double pos = regret_sum[i] > 0.0 ? regret_sum[i] : 0.0;
            cur_strategy[i] = pos;
            norm += pos;
        }
        if (norm > 1e-15) {
            for (size_t i = 0; i < n; ++i) cur_strategy[i] /= norm;
        } else {
            const double u = 1.0 / static_cast<double>(n);
            for (size_t i = 0; i < n; ++i) cur_strategy[i] = u;
        }
        return cur_strategy;
    }

    std::vector<double> average_strategy() const {
        const size_t n = strategy_sum.size();
        std::vector<double> avg(n, 0.0);
        double norm = 0.0;
        for (double s : strategy_sum) norm += s;
        if (norm > 1e-15) {
            for (size_t i = 0; i < n; ++i) avg[i] = strategy_sum[i] / norm;
        } else {
            const double u = 1.0 / static_cast<double>(n);
            for (size_t i = 0; i < n; ++i) avg[i] = u;
        }
        return avg;
    }
};

struct ConvergencePoint {
    int iteration = 0;
    double exploitability = 0.0;
    double p0_value = 0.0;
    double elapsed_ms = 0.0;
};

struct SolveReport {
    std::string game_name;
    std::string algorithm;
    int iterations = 0;
    int info_sets = 0;
    uint64_t nodes_touched = 0;
    double elapsed_ms = 0.0;
    double nodes_per_sec = 0.0;
    double p0_expected_value = 0.0;
    double best_response_p0 = 0.0;
    double best_response_p1 = 0.0;
    double exploitability = 0.0;  // 0.5 * (BR_0 + BR_1) in chips/hand (0.0 = exact Nash Equilibrium)
    std::vector<ConvergencePoint> curve;
};

// Generic two-player zero-sum extensive-form game solver supporting both Vanilla CFR and CFR+
// Game concept requires:
//   struct State;
//   std::vector<std::pair<State, double>> initial_chance_outcomes() const;
//   bool is_terminal(const State&) const;
//   double terminal_utility_p0(const State&) const;
//   bool is_chance(const State&) const;
//   std::vector<std::pair<State, double>> chance_outcomes(const State&) const;
//   int current_player(const State&) const; // 0 or 1
//   std::string info_set_key(const State&, int player) const;
//   std::vector<std::string> legal_action_labels(const State&) const;
//   State apply_action(const State&, int action_idx) const;
template <typename Game>
class CfrSolver {
public:
    explicit CfrSolver(const Game& game, bool use_cfr_plus = true)
        : game_(game), use_cfr_plus_(use_cfr_plus) {}

    void reset() {
        nodes_.clear();
        iter_count_ = 0;
        nodes_touched_ = 0;
    }

    void step(int num_iters) {
        for (int k = 0; k < num_iters; ++k) {
            ++iter_count_;
            if (use_cfr_plus_) {
                // Tammelin (2014) CFR+: alternating updates, sum instantaneous regrets across ALL deals
                // in each information set BEFORE flooring regret_sum at 0.0, with linear averaging (t)!
                for (int update_player = 0; update_player < 2; ++update_player) {
                    for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
                        cfr_traverse(st, prob, 1.0, 1.0, update_player, static_cast<double>(iter_count_));
                    }
                    flush_regrets(true);
                }
            } else {
                // Vanilla simultaneous CFR with uniform strategy averaging (weight = 1.0)
                for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
                    cfr_traverse(st, prob, 1.0, 1.0, -1, 1.0);
                }
                flush_regrets(false);
            }
        }
    }

    // Exact expected value for Player 0 under current average strategy profile
    double expected_value_p0() const {
        double ev = 0.0;
        for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
            ev += prob * eval_profile_p0(st);
        }
        return ev;
    }

    // Exact Best-Response utility for `br_player` (0 or 1) against opponent's fixed average strategy.
    // Exact Nash Exploitability = 0.5 * (BR(0) + BR(1)). Always >= 0; equals 0 iff exact Nash!
    double exact_best_response(int br_player) const {
        // Group all states encountered by br_player by info_set_key using exact reach-weighted DP.
        // Because our games have finite trees with perfect recall, we can compute exact counterfactual
        // action values per info-set bottom-up in two passes (or recursive infoset-consistent solver):
        // Exact recursive BR on perfect-recall game trees:
        // At every info set I of br_player, choose ONE pure action a* maximizing
        //   sum_{h in I} reach_{-i}(h) * Q(h, a)
        // We compute exact BR via iterative pure-strategy DP from deepest info sets upward (exact in 1 pass
        // for acyclic perfect-recall games when evaluated top-down -> bottom-up by infoset depth!).
        std::unordered_map<std::string, int> br_policy;
        // Collect all reachable states and info-set max depths
        std::unordered_map<std::string, int> iset_depth;
        std::unordered_map<std::string, size_t> iset_nactions;
        for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
            collect_infoset_depths(st, br_player, 0, iset_depth, iset_nactions);
        }
        // Sort info sets by descending depth (bottom-up dynamic programming: exact for perfect recall!)
        std::vector<std::pair<int, std::string>> order;
        order.reserve(iset_depth.size());
        for (const auto& [key, d] : iset_depth) order.emplace_back(d, key);
        std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
            return a.first > b.first;
        });

        // For each depth layer from deepest to root, compute exact counterfactual Q(I, a) and pick argmax
        // Group by depth to do 1 tree sweep per distinct depth level (fast: depth <= 8!)
        size_t idx = 0;
        while (idx < order.size()) {
            int cur_d = order[idx].first;
            std::unordered_map<std::string, std::vector<double>> q_sums;
            while (idx < order.size() && order[idx].first == cur_d) {
                const auto& key = order[idx].second;
                q_sums[key] = std::vector<double>(iset_nactions[key], 0.0);
                ++idx;
            }
            for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
                accumulate_br_layer(st, br_player, prob, 0, cur_d, br_policy, q_sums);
            }
            for (const auto& [key, qs] : q_sums) {
                int best_a = 0;
                double best_v = qs[0];
                for (size_t a = 1; a < qs.size(); ++a) {
                    if (qs[a] > best_v) {
                        best_v = qs[a];
                        best_a = static_cast<int>(a);
                    }
                }
                br_policy[key] = best_a;
            }
        }

        double br_val = 0.0;
        for (const auto& [st, prob] : game_.initial_chance_outcomes()) {
            br_val += prob * eval_br_policy(st, br_player, br_policy);
        }
        return br_val;
    }

    double exact_exploitability(double* out_br0 = nullptr, double* out_br1 = nullptr) const {
        const double br0 = exact_best_response(0);
        const double br1 = exact_best_response(1);
        if (out_br0) *out_br0 = br0;
        if (out_br1) *out_br1 = br1;
        return 0.5 * (br0 + br1);
    }

    const std::unordered_map<std::string, InfoSetNode>& nodes() const { return nodes_; }
    uint64_t nodes_touched() const { return nodes_touched_; }
    int iterations() const { return iter_count_; }

private:
    const Game& game_;
    bool use_cfr_plus_ = true;
    int iter_count_ = 0;
    uint64_t nodes_touched_ = 0;
    std::unordered_map<std::string, InfoSetNode> nodes_;

    InfoSetNode& get_or_create(const typename Game::State& st, const std::string& key) {
        auto it = nodes_.find(key);
        if (it == nodes_.end()) {
            it = nodes_.emplace(key, InfoSetNode(game_.legal_action_labels(st))).first;
        }
        return it->second;
    }

    std::vector<double> avg_strat_for(const typename Game::State& st, int player) const {
        const std::string key = game_.info_set_key(st, player);
        auto it = nodes_.find(key);
        if (it != nodes_.end()) return it->second.average_strategy();
        const auto labels = game_.legal_action_labels(st);
        return std::vector<double>(labels.size(), 1.0 / static_cast<double>(labels.size()));
    }

    // Returns expected utility for current_player(st) if update_player == -1,
    // OR returns expected utility for P0 always (simpler & bug-free sign convention!).
    double cfr_traverse(
        const typename Game::State& st,
        double chance_reach,
        double p0_reach,
        double p1_reach,
        int update_player,  // -1 = both (vanilla CFR), 0 or 1 = alternating CFR+
        double avg_weight
    ) {
        ++nodes_touched_;
        if (game_.is_terminal(st)) {
            return game_.terminal_utility_p0(st);
        }
        if (game_.is_chance(st)) {
            double ev = 0.0;
            for (const auto& [nxt, cprob] : game_.chance_outcomes(st)) {
                ev += cprob * cfr_traverse(nxt, chance_reach * cprob, p0_reach, p1_reach, update_player, avg_weight);
            }
            return ev;
        }

        const int player = game_.current_player(st);
        const std::string key = game_.info_set_key(st, player);
        InfoSetNode& node = get_or_create(st, key);
        const std::vector<double> strat = node.compute_strategy();
        const size_t n = strat.size();

        std::vector<double> action_u_p0(n, 0.0);
        double node_u_p0 = 0.0;
        for (size_t a = 0; a < n; ++a) {
            const auto nxt = game_.apply_action(st, static_cast<int>(a));
            if (player == 0) {
                action_u_p0[a] = cfr_traverse(nxt, chance_reach, p0_reach * strat[a], p1_reach, update_player, avg_weight);
            } else {
                action_u_p0[a] = cfr_traverse(nxt, chance_reach, p0_reach, p1_reach * strat[a], update_player, avg_weight);
            }
            node_u_p0 += strat[a] * action_u_p0[a];
        }

        if (update_player == -1 || update_player == player) {
            const double opp_reach = chance_reach * (player == 0 ? p1_reach : p0_reach);
            const double my_reach = (player == 0 ? p0_reach : p1_reach);
            const double sign = (player == 0 ? 1.0 : -1.0);
            for (size_t a = 0; a < n; ++a) {
                const double inst_regret = opp_reach * sign * (action_u_p0[a] - node_u_p0);
                node.iter_regret[a] += inst_regret;
                node.strategy_sum[a] += avg_weight * my_reach * strat[a];
            }
        }
        return node_u_p0;
    }

    void flush_regrets(bool floor_at_zero) {
        for (auto& [_, node] : nodes_) {
            const size_t n = node.regret_sum.size();
            for (size_t a = 0; a < n; ++a) {
                if (floor_at_zero) {
                    node.regret_sum[a] = std::max(0.0, node.regret_sum[a] + node.iter_regret[a]);
                } else {
                    node.regret_sum[a] += node.iter_regret[a];
                }
                node.iter_regret[a] = 0.0;
            }
        }
    }

    double eval_profile_p0(const typename Game::State& st) const {
        if (game_.is_terminal(st)) return game_.terminal_utility_p0(st);
        if (game_.is_chance(st)) {
            double ev = 0.0;
            for (const auto& [nxt, prob] : game_.chance_outcomes(st)) ev += prob * eval_profile_p0(nxt);
            return ev;
        }
        const int p = game_.current_player(st);
        const auto strat = avg_strat_for(st, p);
        double ev = 0.0;
        for (size_t a = 0; a < strat.size(); ++a) {
            if (strat[a] > 0.0) ev += strat[a] * eval_profile_p0(game_.apply_action(st, static_cast<int>(a)));
        }
        return ev;
    }

    void collect_infoset_depths(
        const typename Game::State& st,
        int br_player,
        int depth,
        std::unordered_map<std::string, int>& depths,
        std::unordered_map<std::string, size_t>& nactions
    ) const {
        if (game_.is_terminal(st)) return;
        if (game_.is_chance(st)) {
            for (const auto& [nxt, _] : game_.chance_outcomes(st)) {
                collect_infoset_depths(nxt, br_player, depth, depths, nactions);
            }
            return;
        }
        const int p = game_.current_player(st);
        const auto labels = game_.legal_action_labels(st);
        if (p == br_player) {
            const std::string key = game_.info_set_key(st, p);
            auto it = depths.find(key);
            if (it == depths.end() || depth > it->second) depths[key] = depth;
            nactions[key] = labels.size();
        }
        for (size_t a = 0; a < labels.size(); ++a) {
            collect_infoset_depths(game_.apply_action(st, static_cast<int>(a)), br_player, depth + 1, depths, nactions);
        }
    }

    double eval_br_policy(
        const typename Game::State& st,
        int br_player,
        const std::unordered_map<std::string, int>& br_policy
    ) const {
        if (game_.is_terminal(st)) {
            const double u0 = game_.terminal_utility_p0(st);
            return br_player == 0 ? u0 : -u0;
        }
        if (game_.is_chance(st)) {
            double ev = 0.0;
            for (const auto& [nxt, prob] : game_.chance_outcomes(st)) ev += prob * eval_br_policy(nxt, br_player, br_policy);
            return ev;
        }
        const int p = game_.current_player(st);
        if (p == br_player) {
            const std::string key = game_.info_set_key(st, p);
            const int act = br_policy.at(key);
            return eval_br_policy(game_.apply_action(st, act), br_player, br_policy);
        }
        const auto strat = avg_strat_for(st, p);
        double ev = 0.0;
        for (size_t a = 0; a < strat.size(); ++a) {
            if (strat[a] > 0.0) ev += strat[a] * eval_br_policy(game_.apply_action(st, static_cast<int>(a)), br_player, br_policy);
        }
        return ev;
    }

    void accumulate_br_layer(
        const typename Game::State& st,
        int br_player,
        double opp_and_chance_reach,
        int depth,
        int target_depth,
        const std::unordered_map<std::string, int>& br_policy,
        std::unordered_map<std::string, std::vector<double>>& q_sums
    ) const {
        if (game_.is_terminal(st)) return;
        if (game_.is_chance(st)) {
            for (const auto& [nxt, prob] : game_.chance_outcomes(st)) {
                accumulate_br_layer(nxt, br_player, opp_and_chance_reach * prob, depth, target_depth, br_policy, q_sums);
            }
            return;
        }
        const int p = game_.current_player(st);
        if (p == br_player) {
            const std::string key = game_.info_set_key(st, p);
            auto qit = q_sums.find(key);
            if (qit != q_sums.end() && depth == target_depth) {
                for (size_t a = 0; a < qit->second.size(); ++a) {
                    qit->second[a] += opp_and_chance_reach * eval_br_policy(game_.apply_action(st, static_cast<int>(a)), br_player, br_policy);
                }
                return;
            }
            // Above target_depth: recurse down all actions so every reachable target-depth infoset is visited
            // Wait: we must only reach target_depth via any action since br_player controls their own reach (reach_i = 1)!
            // Under perfect recall, br_player's reach to a given infoset is identical along every path to that infoset.
            const auto labels = game_.legal_action_labels(st);
            for (size_t a = 0; a < labels.size(); ++a) {
                accumulate_br_layer(game_.apply_action(st, static_cast<int>(a)), br_player, opp_and_chance_reach, depth + 1, target_depth, br_policy, q_sums);
            }
            return;
        }
        const auto strat = avg_strat_for(st, p);
        for (size_t a = 0; a < strat.size(); ++a) {
            if (strat[a] > 0.0) {
                accumulate_br_layer(game_.apply_action(st, static_cast<int>(a)), br_player, opp_and_chance_reach * strat[a], depth + 1, target_depth, br_policy, q_sums);
            }
        }
    }
};

}  // namespace nash
