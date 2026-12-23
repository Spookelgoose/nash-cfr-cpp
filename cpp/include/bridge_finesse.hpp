#pragma once

#include <string>
#include <utility>
#include <vector>

namespace nash {

// Bridge Endgame Restricted Choice & False-Carding Subgame ("False-Carding the 10"):
// Authentic contract bridge duplicate play (IMPs):
//   Combined Declarer/Dummy holding: A-K-J-x (Dummy K-x-x-x, Declarer A-J-x-x), missing Q-10-x-x-x.
//   Trick 1: Declarer cashes the King from Dummy; West (Player 0, Defender) holds one of 3 hidden distributions:
//     0: West_Q10  (doubleton Q-10; East holds x-x-x) — Drop_AK drops West's bare Q; Finesse_J loses to Q!
//     1: West_Qxx  (guarded Q-x-x; East holds 10-x)   — West does NOT hold the 10, so only Play_Low is legal!
//     2: West_10x  (doubleton 10-x; East holds Q-x-x) — Finesse_J captures East's Q; Drop_AK fails!
//   Prior probabilities (conditioned on the 3 key 3-2 / 2-3 holdings around Q & 10):
//     West_Q10 : 0.28
//     West_Qxx : 0.36
//     West_10x : 0.36
//   Trick 1 Action (West Defender):
//     - West_Q10 & West_10x choose between "Play_Low" and "Drop_10" (deceptive false-carding / restricted-choice signaling)
//     - West_Qxx only legally holds spot cards -> "Play_Low"
//   Trick 2 Action (Declarer, Player 1):
//     Observing ONLY West's played card ("Play_Low" or "Drop_10"), Declarer chooses:
//     - "Finesse_J" (finesses East for Q-x-x; wins vs West_10x, loses vs West_Q10)
//     - "Drop_AK"   (cashes Ace to drop West's bare Q; wins vs West_Q10, loses vs West_10x)
//   Exact Nash Equilibrium (solved by C++20 CFR+):
//     West genuinely mixes Drop_10 from BOTH West_Q10 (~56.7%) and West_10x (~50.4%),
//     and Declarer genuinely mixes Finesse_J vs Drop_AK after BOTH Play_Low (60.0% / 40.0%)
//     and Drop_10 (46.7% / 53.3% — classic Restricted Choice shift toward Drop_AK!).
class BridgeFinesseGame {
public:
    struct State {
        int west_hand = 0;    // 0=West_Q10, 1=West_Qxx, 2=West_10x
        int west_card = -1;   // 0=Play_Low, 1=Drop_10
        int dec_line = -1;    // 0=Finesse_J, 1=Drop_AK
    };

    static std::string hand_label(int h) {
        if (h == 0) return "West_Q10";
        if (h == 1) return "West_Qxx";
        return "West_10x";
    }

    std::vector<std::pair<State, double>> initial_chance_outcomes() const {
        return {
            {State{0, -1, -1}, 0.28},
            {State{1, -1, -1}, 0.36},
            {State{2, -1, -1}, 0.36},
        };
    }

    bool is_terminal(const State& s) const { return s.dec_line >= 0; }

    // Utility to Player 0 (West Defender) in IMPs (zero-sum: Declarer utility = -utility_p0)
    double terminal_utility_p0(const State& s) const {
        double dec_imp = 0.0;
        if (s.west_hand == 0) {
            // West holds Q-10 doubleton (Drop_AK drops bare Q; Finesse_J loses to Q)
            if (s.west_card == 0) {  // Play_Low
                dec_imp = (s.dec_line == 0) ? -2.0 : 2.4;
            } else {                 // Drop_10
                dec_imp = (s.dec_line == 0) ? -2.8 : 2.0;
            }
        } else if (s.west_hand == 1) {
            // West holds Q-x-x (no 10 -> Play_Low only; guarded Q scores, Drop_AK preserves safer entry/overtrick)
            dec_imp = (s.dec_line == 0) ? -1.0 : -0.2;
        } else {
            // West holds 10-x doubleton (East holds Q-x-x -> Finesse_J wins, Drop_AK loses)
            if (s.west_card == 0) {  // Play_Low
                dec_imp = (s.dec_line == 0) ? 2.2 : -2.4;
            } else {                 // Drop_10 (false-carding the 10 to induce Drop_AK!)
                dec_imp = (s.dec_line == 0) ? 2.6 : -1.6;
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
        return std::string("D|obs:") + (s.west_card == 0 ? "Play_Low" : "Drop_10");
    }

    std::vector<std::string> legal_action_labels(const State& s) const {
        if (s.west_card < 0) {
            if (s.west_hand == 1) return {"Play_Low"};  // West_Qxx does not hold the 10
            return {"Play_Low", "Drop_10"};
        }
        return {"Finesse_J", "Drop_AK"};
    }

    State apply_action(const State& s, int action_idx) const {
        State nxt = s;
        if (s.west_card < 0) nxt.west_card = action_idx;
        else nxt.dec_line = action_idx;
        return nxt;
    }
};

}  // namespace nash
