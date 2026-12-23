#pragma once

#include <string>
#include <utility>
#include <vector>

namespace nash {

// Classic 3-card Kuhn Poker (J=0, Q=1, K=2), 1-chip ante, 1-chip bet.
// Known analytical Nash Equilibrium: Player 0 EV = -1/18 (-0.0555556 chips/hand), Exploitability = 0.0.
class KuhnPoker {
public:
    struct State {
        int card[2] = {0, 0};
        std::string history;  // 'p'=pass/check/fold, 'b'=bet/call
    };

    static char card_char(int c) {
        static constexpr char kMap[3] = {'J', 'Q', 'K'};
        return kMap[c];
    }

    std::vector<std::pair<State, double>> initial_chance_outcomes() const {
        std::vector<std::pair<State, double>> out;
        out.reserve(6);
        for (int c0 = 0; c0 < 3; ++c0) {
            for (int c1 = 0; c1 < 3; ++c1) {
                if (c0 == c1) continue;
                State s;
                s.card[0] = c0;
                s.card[1] = c1;
                out.emplace_back(s, 1.0 / 6.0);
            }
        }
        return out;
    }

    bool is_terminal(const State& s) const {
        const auto& h = s.history;
        return h == "pp" || h == "bb" || h == "bp" || h == "pbb" || h == "pbp";
    }

    double terminal_utility_p0(const State& s) const {
        const auto& h = s.history;
        if (h == "bp") return 1.0;     // P1 folded to P0 bet -> P0 wins ante (1)
        if (h == "pbp") return -1.0;   // P0 folded to P1 bet -> P0 loses ante (-1)
        const double pot = (h == "pp") ? 1.0 : 2.0;
        return (s.card[0] > s.card[1]) ? pot : -pot;
    }

    bool is_chance(const State&) const { return false; }

    std::vector<std::pair<State, double>> chance_outcomes(const State&) const { return {}; }

    int current_player(const State& s) const {
        return static_cast<int>(s.history.size() % 2);
    }

    std::string info_set_key(const State& s, int player) const {
        std::string k;
        k.push_back(card_char(s.card[player]));
        k.push_back('|');
        k += s.history;
        return k;
    }

    std::vector<std::string> legal_action_labels(const State& s) const {
        if (s.history.empty() || s.history == "p") return {"Check", "Bet"};
        return {"Fold", "Call"};
    }

    State apply_action(const State& s, int action_idx) const {
        State nxt = s;
        nxt.history.push_back(action_idx == 0 ? 'p' : 'b');
        return nxt;
    }
};

}  // namespace nash
