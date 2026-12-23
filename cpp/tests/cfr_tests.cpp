#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

#include "bridge_finesse.hpp"
#include "cfr_plus.hpp"
#include "kuhn.hpp"
#include "leduc.hpp"

namespace {

void check(bool cond, const std::string& msg) {
    if (!cond) throw std::runtime_error("TEST FAILED: " + msg);
}

template <typename Game>
void verify_valid_distributions(const nash::CfrSolver<Game>& solver, const std::string& name) {
    for (const auto& [key, node] : solver.nodes()) {
        auto avg = node.average_strategy();
        double s = 0.0;
        for (double p : avg) {
            check(std::isfinite(p) && p >= -1e-12 && p <= 1.0 + 1e-12, name + " invalid prob at " + key);
            s += p;
        }
        check(std::abs(s - 1.0) < 1e-9, name + " strategy does not sum to 1 at " + key);
    }
}

void test_kuhn_exact_nash() {
    nash::KuhnPoker game;
    nash::CfrSolver<nash::KuhnPoker> solver(game, true);
    solver.step(3000);
    const double ev = solver.expected_value_p0();
    const double expl = solver.exact_exploitability();
    check(solver.nodes().size() == 12, "Kuhn must have exactly 12 information sets");
    // Analytical Nash value of Kuhn Poker for P0 is -1/18 = -0.0555556
    check(std::abs(ev - (-1.0 / 18.0)) < 0.001, "Kuhn P0 EV must match -1/18");
    check(expl >= -1e-12 && expl < 0.0005, "Kuhn exploitability must be < 0.0005");
    verify_valid_distributions(solver, "Kuhn");
    std::cout << "[PASS] test_kuhn_exact_nash (12 infosets, EV=" << ev << ", Expl=" << expl << ")\n";
}

void test_leduc_cfr_plus_beats_vanilla_cfr() {
    nash::LeducHoldem game;
    nash::CfrSolver<nash::LeducHoldem> vanilla(game, false);
    nash::CfrSolver<nash::LeducHoldem> plus(game, true);

    vanilla.step(1500);
    plus.step(1500);

    const double e_van = vanilla.exact_exploitability();
    const double e_plus = plus.exact_exploitability();
    const double ev_plus = plus.expected_value_p0();

    check(plus.nodes().size() == 288, "Standard Leduc Hold'em must have exactly 288 information sets");
    check(e_plus >= -1e-12 && e_plus < 0.004, "Leduc CFR+ exploitability must be < 0.004 chips/hand at 1500 iters");
    check(e_plus * 3.0 < e_van, "CFR+ must achieve >3x lower exploitability than Vanilla CFR at 1500 iters");
    // Known Leduc Hold'em Nash value is ~ -0.0856 chips/hand for P0
    check(ev_plus > -0.11 && ev_plus < -0.06, "Leduc P0 Nash EV must be near -0.0856");
    verify_valid_distributions(plus, "Leduc");
    std::cout << "[PASS] test_leduc_cfr_plus_beats_vanilla_cfr (288 infosets, CFR+ Expl=" << e_plus
              << " vs Vanilla=" << e_van << ", speedup=" << (e_van / e_plus) << "x, EV=" << ev_plus << ")\n";
}

void test_bridge_finesse_deceptive_equilibrium() {
    nash::BridgeFinesseGame game;
    nash::CfrSolver<nash::BridgeFinesseGame> solver(game, true);
    solver.step(3000);
    const double expl = solver.exact_exploitability();
    check(solver.nodes().size() == 5, "Bridge Finesse must have 5 information sets (3 West hands + 2 Declarer obs)");
    check(expl >= -1e-12 && expl < 0.0005, "Bridge Finesse exploitability must be < 0.0005 IMPs");
    verify_valid_distributions(solver, "Bridge");
    std::cout << "[PASS] test_bridge_finesse_deceptive_equilibrium (5 infosets, Expl=" << expl
              << ", West_EV=" << solver.expected_value_p0() << " IMPs)\n";
}

void test_best_response_non_negative_on_uniform_profile() {
    nash::KuhnPoker game;
    nash::CfrSolver<nash::KuhnPoker> solver(game, true);
    // 0 iterations = uniform random strategy -> highly exploitable!
    const double expl = solver.exact_exploitability();
    check(expl > 0.10, "Uniform strategy in Kuhn must have high positive exploitability");
    std::cout << "[PASS] test_best_response_non_negative_on_uniform_profile (Uniform Expl=" << expl << ")\n";
}

}  // namespace

int main() {
    try {
        test_best_response_non_negative_on_uniform_profile();
        test_kuhn_exact_nash();
        test_leduc_cfr_plus_beats_vanilla_cfr();
        test_bridge_finesse_deceptive_equilibrium();
        std::cout << "ALL 4 C++20 NASH CFR+ TEST SUITES PASSED!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
