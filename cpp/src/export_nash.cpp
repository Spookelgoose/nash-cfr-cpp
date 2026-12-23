#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "bridge_finesse.hpp"
#include "cfr_plus.hpp"
#include "kuhn.hpp"
#include "leduc.hpp"

namespace {

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else out.push_back(c);
    }
    return out;
}

template <typename Game>
nash::SolveReport run_benchmark(
    const Game& game,
    const std::string& name,
    bool use_cfr_plus,
    const std::vector<int>& checkpoints,
    std::map<std::string, std::pair<std::vector<std::string>, std::vector<double>>>* out_strategies = nullptr
) {
    nash::CfrSolver<Game> solver(game, use_cfr_plus);
    nash::SolveReport rep;
    rep.game_name = name;
    rep.algorithm = use_cfr_plus ? "CFR+" : "Vanilla_CFR";

    const auto t0 = std::chrono::steady_clock::now();
    int done = 0;
    for (int target : checkpoints) {
        if (target > done) {
            solver.step(target - done);
            done = target;
        }
        const auto t_now = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t_now - t0).count();
        const double expl = solver.exact_exploitability();
        const double ev = solver.expected_value_p0();
        rep.curve.push_back(nash::ConvergencePoint{done, expl, ev, ms});
    }
    const auto t1 = std::chrono::steady_clock::now();
    rep.elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    rep.iterations = solver.iterations();
    rep.info_sets = static_cast<int>(solver.nodes().size());
    rep.nodes_touched = solver.nodes_touched();
    rep.nodes_per_sec = rep.elapsed_ms > 0.0 ? (static_cast<double>(rep.nodes_touched) / (rep.elapsed_ms / 1000.0)) : 0.0;
    rep.p0_expected_value = solver.expected_value_p0();
    rep.exploitability = solver.exact_exploitability(&rep.best_response_p0, &rep.best_response_p1);

    if (out_strategies) {
        out_strategies->clear();
        for (const auto& [key, node] : solver.nodes()) {
            (*out_strategies)[key] = {node.action_labels, node.average_strategy()};
        }
    }
    return rep;
}

void write_report_json(std::ostream& os, const nash::SolveReport& r) {
    os << std::fixed << std::setprecision(6);
    os << "{"
       << "\"game\":\"" << json_escape(r.game_name) << "\","
       << "\"algorithm\":\"" << json_escape(r.algorithm) << "\","
       << "\"iterations\":" << r.iterations << ","
       << "\"info_sets\":" << r.info_sets << ","
       << "\"nodes_touched\":" << r.nodes_touched << ","
       << "\"elapsed_ms\":" << std::setprecision(2) << r.elapsed_ms << ","
       << "\"nodes_per_sec\":" << std::setprecision(0) << r.nodes_per_sec << ","
       << "\"p0_ev\":" << std::setprecision(6) << r.p0_expected_value << ","
       << "\"br_p0\":" << r.best_response_p0 << ","
       << "\"br_p1\":" << r.best_response_p1 << ","
       << "\"exploitability\":" << r.exploitability << ","
       << "\"curve\":[";
    for (size_t i = 0; i < r.curve.size(); ++i) {
        if (i) os << ",";
        os << "{\"iter\":" << r.curve[i].iteration
           << ",\"expl\":" << std::setprecision(6) << r.curve[i].exploitability
           << ",\"ev\":" << r.curve[i].p0_value
           << ",\"ms\":" << std::setprecision(2) << r.curve[i].elapsed_ms << "}";
    }
    os << "]}";
}

void write_strategy_map_json(
    std::ostream& os,
    const std::map<std::string, std::pair<std::vector<std::string>, std::vector<double>>>& strat_map
) {
    os << "{";
    bool first = true;
    for (const auto& [key, pair] : strat_map) {
        if (!first) os << ",";
        first = false;
        os << "\"" << json_escape(key) << "\":{\"a\":[";
        for (size_t i = 0; i < pair.first.size(); ++i) {
            if (i) os << ",";
            os << "\"" << json_escape(pair.first[i]) << "\"";
        }
        os << "],\"p\":[";
        for (size_t i = 0; i < pair.second.size(); ++i) {
            if (i) os << ",";
            os << std::fixed << std::setprecision(4) << pair.second[i];
        }
        os << "]}";
    }
    os << "}";
}

}  // namespace

int main(int argc, char** argv) {
    std::string out_js = "docs/nash_data.js";
    if (argc >= 2) out_js = argv[1];

    const std::vector<int> kuhn_cp = {10, 25, 50, 100, 250, 500, 1000, 3000};
    const std::vector<int> leduc_cp = {10, 25, 50, 100, 250, 500, 1000, 2500, 5000};
    const std::vector<int> bridge_cp = {10, 25, 50, 100, 250, 500, 1000, 3000};

    std::map<std::string, std::pair<std::vector<std::string>, std::vector<double>>> kuhn_strat, leduc_strat, bridge_strat;

    nash::KuhnPoker kuhn;
    auto r_kuhn_van = run_benchmark(kuhn, "Kuhn Poker", false, kuhn_cp);
    auto r_kuhn_plus = run_benchmark(kuhn, "Kuhn Poker", true, kuhn_cp, &kuhn_strat);

    nash::LeducHoldem leduc;
    auto r_leduc_van = run_benchmark(leduc, "Leduc Hold'em", false, leduc_cp);
    auto r_leduc_plus = run_benchmark(leduc, "Leduc Hold'em", true, leduc_cp, &leduc_strat);

    nash::BridgeFinesseGame bridge;
    auto r_bridge_van = run_benchmark(bridge, "Bridge Finesse Signaling", false, bridge_cp);
    auto r_bridge_plus = run_benchmark(bridge, "Bridge Finesse Signaling", true, bridge_cp, &bridge_strat);

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "=== NashCFR C++20 (-O3) Exact Nash Equilibrium Solver ===\n";
    for (const auto* r : {&r_kuhn_van, &r_kuhn_plus, &r_leduc_van, &r_leduc_plus, &r_bridge_van, &r_bridge_plus}) {
        std::cout << std::left << std::setw(26) << r->game_name
                  << " | " << std::setw(11) << r->algorithm
                  << " | Iters=" << std::setw(4) << r->iterations
                  << " | InfoSets=" << std::setw(3) << r->info_sets
                  << " | P0_EV=" << std::setw(9) << r->p0_expected_value
                  << " | Expl=" << std::setw(8) << r->exploitability
                  << " | " << std::setprecision(1) << r->elapsed_ms << " ms"
                  << " (" << std::setprecision(2) << (r->nodes_per_sec / 1e6) << "M nodes/s)\n"
                  << std::setprecision(6);
    }

    std::ofstream f(out_js, std::ios::binary);
    if (!f) {
        std::cerr << "ERROR: Failed to open output file: " << out_js << "\n";
        return 1;
    }
    f << "// Auto-generated by C++20 NashCFR (-O3) exact CFR+ solver — zero approximations\n";
    f << "window.NASH_CFR_DATA = {\n";
    f << "  \"benchmarks\": [\n    ";
    write_report_json(f, r_kuhn_van); f << ",\n    ";
    write_report_json(f, r_kuhn_plus); f << ",\n    ";
    write_report_json(f, r_leduc_van); f << ",\n    ";
    write_report_json(f, r_leduc_plus); f << ",\n    ";
    write_report_json(f, r_bridge_van); f << ",\n    ";
    write_report_json(f, r_bridge_plus);
    f << "\n  ],\n";
    f << "  \"strategies\": {\n";
    f << "    \"kuhn\": "; write_strategy_map_json(f, kuhn_strat); f << ",\n";
    f << "    \"leduc\": "; write_strategy_map_json(f, leduc_strat); f << ",\n";
    f << "    \"bridge\": "; write_strategy_map_json(f, bridge_strat); f << "\n";
    f << "  }\n};\n";
    f.close();
    std::cout << "Exported exact Nash strategy tables -> " << out_js << "\n";
    return 0;
}
