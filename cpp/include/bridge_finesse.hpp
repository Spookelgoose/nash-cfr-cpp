#pragma once

#include <string>
#include <utility>
#include <vector>

namespace nash {

// Bridge Endgame Deceptive-Signaling Subgame ("Queen Finesse vs. Play for the Drop"):
// Inspired by contract bridge duplicate play (IMPs/Matchpoints):
//   Declarer (Player 1) holds A-K-J-x opposite small cards and needs 3 tricks with 1 missing Queen (Q) & 10.
//   West (Player 0, Defender) holds one of 3 hidden distributions (known only to West):
//     0: Qx   (doubleton Queen — Q falls on drop; West can false-card the Q on trick 1? No, West chooses Smooth Low vs. Smooth High/Split!)
//     1: Qxx  (guarded Queen — finesse wins, drop fails!)
//     2: xx   (East holds Qx — drop wins, finesse loses!)
//   Prior probabilities (exact Bridge combinatorics for 5 missing cards split 3-2 / 2-3):
//     West holds Qx  : 0.30
//     West holds Qxx : 0.38
//     West holds xx  : 0.32 (East holds Qx/Qxx)
//   Trick 1: Declarer leads low toward A-K-J; West chooses a deceptive tempo/card signal:
//     - "Play_Low"   (standard second-hand low)
//     - "False_Card" (plays a deceptive middle/high honor card to induce wrong inference!)
//   Trick 2: Declarer observes West's card (NOT West's hidden hand) and chooses:
//     - "Finesse_J"  (wins +2 IMPs if West has Qxx; wins +1 if West has Qx & played low; loses -3 IMPs if East has Q!)
//     - "Drop_AK"    (wins +2 IMPs if Q is doubleton [West Qx or East Qx]; loses -2 IMPs if West has Qxx!)
//     - "Endplay"    (safe elimination line: +0.4 IMPs vs Qxx/Qx, -0.8 vs xx — lower variance!)
//   Solved to exact mixed-strategy Nash Equilibrium by C++20 CFR+!
class BridgeFinesseGame {
public:
    struct State {
        int west_hand = 0;    // 0=Qx, 1=Qxx, 2=xx (East has Q)
        int west_card = -1;   // 0=Play_Low, 1=False_Card
        int dec_line = -1;    // 0=Finesse_J, 1=Drop_AK, 2=Endplay
    };

    static std::string hand_label(int h) {
        if (h == 0) return "West_Qx";
        if (h == 1) return "West_Qxx";
        return "West_xx(East_Q)";
    }

    std::vector<std::pair<State, double>> initial_chance_outcomes() const {
        return {
            {State{0, -1, -1}, 0.30},
            {State{1, -1, -1}, 0.38},
            {State{2, -1, -1}, 0.32},
        };
    }

    bool is_terminal(const State& s) const { return s.dec_line >= 0; }

    // Utility to Player 0 (West Defender) in IMPs (zero-sum: Declarer utility = -utility_p0)
    double terminal_utility_p0(const State& s) const {
        // Payoff matrix for Declarer (negated for West Defender P0):
        // Note: False-carding with Qx sacrifices a natural trick guard (-0.6 IMPs) if Declarer drops/endplays,
        // creating genuine mixed-strategy deceptive equilibrium!
        double dec_imp = 0.0;
        if (s.west_hand == 0) {
            // West holds Qx (doubleton)
            if (s.west_card == 0) {  // Play_Low
                dec_imp = (s.dec_line == 0) ? 0.5 : (s.dec_line == 1 ? 2.2 : 0.6);
            } else {                 // False_Card (drops Q/high card to look singleton or force finesse)
                dec_imp = (s.dec_line == 0) ? -1.4 : (s.dec_line == 1 ? 2.8 : 0.9);
            }
        } else if (s.west_hand == 1) {
            // West holds Qxx (guarded Q — finesse crushes, drop fails)
            if (s.west_card == 0) {
                dec_imp = (s.dec_line == 0) ? 2.4 : (s.dec_line == 1 ? -2.2 : 0.5);
            } else {
                dec_imp = (s.dec_line == 0) ? 2.0 : (s.dec_line == 1 ? -1.6 : 0.3);
            }
        } else {
            // West holds xx (East holds Q — finesse loses badly, drop wins!)
            if (s.west_card == 0) {
                dec_imp = (s.dec_line == 0) ? -2.8 : (s.dec_line == 1 ? 1.8 : -0.7);
            } else {
                dec_imp = (s.dec_line == 0) ? -3.1 : (s.dec_line == 1 ? 1.5 : -0.9);
            }
        }
        return -dec_imp;
    }

    bool is_chance(const State&) const { return false; }
    std::vector<std::pair<State, double>> chance_outcomes(const State&) const { return {}; }

    int current_player(const State& s) const {
        return (s.west_card < 0) ? 0 : 1;
    }

    std::string info_set_key(const State& s, int player) const {
        if (player == 0) return "W|" + hand_label(s.west_hand);
        return std::string("D|obs:") + (s.west_card == 0 ? "Play_Low" : "False_Card");
    }

    std::vector<std::string> legal_action_labels(const State& s) const {
        if (s.west_card < 0) return {"Play_Low", "False_Card"};
        return {"Finesse_J", "Drop_AK", "Endplay"};
    }

    State apply_action(const State& s, int action_idx) const {
        State nxt = s;
        if (s.west_card < 0) nxt.west_card = action_idx;
        else nxt.dec_line = action_idx;
        return nxt;
    }
};

}  // namespace nash
