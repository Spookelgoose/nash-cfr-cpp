#pragma once

#include <string>
#include <utility>
#include <vector>

namespace nash {

// Standard 2-player Leduc Hold'em (6-card deck: J,J, Q,Q, K,K; 2 betting rounds; public board card).
// Ante = 1 chip each; Round 1 bet/raise = 2 chips; Round 2 bet/raise = 4 chips; max 2 bets/raises per round.
// Classic benchmark for imperfect-information poker AI (288 information sets, rich bluffing & slow-playing!).
class LeducHoldem {
public:
    struct State {
        int card[2] = {0, 0};     // 0=J, 1=Q, 2=K (rank only; 2 copies of each in deck)
        int board = -1;           // -1 before flop, else 0..2
        int round = 0;            // 0 = preflop, 1 = flop
        int contrib[2] = {1, 1};  // total chips committed by each player
        int to_act = 0;
        int bets_in_round = 0;    // 0, 1, or 2 (cap at 2 raises per round)
        bool round_checked = false;
        bool need_board_deal = false;
        bool folded = false;
        int winner_if_fold = -1;
        std::string history;      // compact betting history across rounds separated by '/'
    };

    static char rank_char(int r) {
        static constexpr char kMap[3] = {'J', 'Q', 'K'};
        return kMap[r];
    }

    // 6-card deck with 2 copies of J, Q, K -> 6*5 = 30 ordered deals collapsed into 9 rank pairs with exact probabilities:
    //   same rank (e.g. J,J): 2/30 = 1/15
    //   diff rank (e.g. J,Q): 4/30 = 2/15
    std::vector<std::pair<State, double>> initial_chance_outcomes() const {
        std::vector<std::pair<State, double>> out;
        out.reserve(9);
        for (int r0 = 0; r0 < 3; ++r0) {
            for (int r1 = 0; r1 < 3; ++r1) {
                State s;
                s.card[0] = r0;
                s.card[1] = r1;
                const double prob = (r0 == r1) ? (2.0 / 30.0) : (4.0 / 30.0);
                out.emplace_back(s, prob);
            }
        }
        return out;
    }

    bool is_terminal(const State& s) const {
        return s.folded || s.round >= 2;
    }

    double terminal_utility_p0(const State& s) const {
        if (s.folded) {
            return (s.winner_if_fold == 0) ? static_cast<double>(s.contrib[1]) : -static_cast<double>(s.contrib[0]);
        }
        const bool p0_pair = (s.card[0] == s.board);
        const bool p1_pair = (s.card[1] == s.board);
        int cmp = 0;
        if (p0_pair != p1_pair) {
            cmp = p0_pair ? 1 : -1;
        } else if (s.card[0] != s.card[1]) {
            cmp = (s.card[0] > s.card[1]) ? 1 : -1;
        }
        if (cmp == 0) return 0.0;
        return (cmp > 0) ? static_cast<double>(s.contrib[1]) : -static_cast<double>(s.contrib[0]);
    }

    bool is_chance(const State& s) const {
        return !is_terminal(s) && s.need_board_deal;
    }

    std::vector<std::pair<State, double>> chance_outcomes(const State& s) const {
        // 4 cards remain in deck out of 6
        std::vector<std::pair<State, double>> out;
        for (int b = 0; b < 3; ++b) {
            int rem = 2 - (s.card[0] == b ? 1 : 0) - (s.card[1] == b ? 1 : 0);
            if (rem <= 0) continue;
            State nxt = s;
            nxt.board = b;
            nxt.round = 1;
            nxt.to_act = 0;
            nxt.bets_in_round = 0;
            nxt.round_checked = false;
            nxt.need_board_deal = false;
            nxt.history.push_back('/');
            nxt.history.push_back(rank_char(b));
            nxt.history.push_back(':');
            out.emplace_back(nxt, static_cast<double>(rem) / 4.0);
        }
        return out;
    }

    int current_player(const State& s) const { return s.to_act; }

    std::string info_set_key(const State& s, int player) const {
        std::string k;
        k.push_back(rank_char(s.card[player]));
        k.push_back('|');
        k += s.history;
        return k;
    }

    // Action codes:
    //   bets_in_round == 0: {"Check", "Bet"}
    //   bets_in_round == 1: {"Fold", "Call", "Raise"}
    //   bets_in_round == 2: {"Fold", "Call"}
    std::vector<std::string> legal_action_labels(const State& s) const {
        if (s.bets_in_round == 0) return {"Check", "Bet"};
        if (s.bets_in_round == 1) return {"Fold", "Call", "Raise"};
        return {"Fold", "Call"};
    }

    State apply_action(const State& s, int action_idx) const {
        State nxt = s;
        const int p = s.to_act;
        const int opp = 1 - p;
        const int bet_sz = (s.round == 0) ? 2 : 4;

        if (s.bets_in_round == 0) {
            if (action_idx == 0) {
                // Check
                nxt.history.push_back('c');
                if (s.round_checked) {
                    advance_round(nxt);
                } else {
                    nxt.round_checked = true;
                    nxt.to_act = opp;
                }
            } else {
                // Bet
                nxt.history.push_back('r');
                nxt.contrib[p] += bet_sz;
                nxt.bets_in_round = 1;
                nxt.round_checked = false;
                nxt.to_act = opp;
            }
        } else {
            if (action_idx == 0) {
                // Fold
                nxt.history.push_back('f');
                nxt.folded = true;
                nxt.winner_if_fold = opp;
            } else if (action_idx == 1) {
                // Call
                nxt.history.push_back('c');
                nxt.contrib[p] = nxt.contrib[opp];
                advance_round(nxt);
            } else {
                // Raise (only legal when bets_in_round == 1)
                nxt.history.push_back('r');
                nxt.contrib[p] = nxt.contrib[opp] + bet_sz;
                nxt.bets_in_round = 2;
                nxt.to_act = opp;
            }
        }
        return nxt;
    }

private:
    static void advance_round(State& s) {
        if (s.round == 0) {
            s.need_board_deal = true;
        } else {
            s.round = 2;  // Showdown terminal
        }
    }
};

}  // namespace nash
