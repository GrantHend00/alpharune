#include "game_runner.h"
#include "agents/random_agent.h"
#include "agents/random_player_agent.h"
#include "io/replay_writer.h"
#include "io/state_renderer.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace riftbound {

GameRunner::GameRunner(const CardDB& card_db,
                       const CardRegistry& card_registry,
                       const DeckSubmission& deck1,
                       const DeckSubmission& deck2,
                       const GameConfig& config,
                       AggregateResults& results)
    : card_db_(card_db), card_registry_(card_registry),
      deck1_(deck1), deck2_(deck2), config_(config), results_(results) {}

GameResult GameRunner::run() {
    // Per-game resources (all stack/heap local — thread-safe)
    EventBus events;
    GameEngine engine(card_db_, events, card_registry_);
    engine.setMatchFormat(config_.match_format);
    StateRenderer renderer(card_db_);
    renderer.show_hand = config_.show_hand;

    // Compute seed. Truncated to 31 bits so any MCTS-style agent that
    // builds an OpenSpiel state internally (whose `seed` GameParameter
    // is int-typed) sees the same value the engine uses here. Without
    // the mask, a 64-bit nondeterministic seed would be silently
    // truncated only on the agent side and the cloned state's engine
    // would diverge from the real one. See src/main.cpp for full notes.
    uint64_t game_seed = (config_.base_seed == 0
        ? std::random_device{}()
        : config_.base_seed + config_.game_index) & 0x7FFFFFFFu;

    // Generate UUID
    std::string game_uuid;
    {
        std::mt19937_64 uuid_rng(std::random_device{}());
        std::uniform_int_distribution<uint64_t> dist;
        uint64_t a = dist(uuid_rng), b = dist(uuid_rng);
        std::ostringstream uu;
        uu << std::hex << std::setfill('0');
        uu << std::setw(8) << (a >> 32) << "-";
        uu << std::setw(4) << ((a >> 16) & 0xFFFF) << "-";
        uu << std::setw(4) << (0x4000 | ((a) & 0x0FFF)) << "-";
        uu << std::setw(4) << (0x8000 | ((b >> 48) & 0x3FFF)) << "-";
        uu << std::setw(12) << (b & 0xFFFFFFFFFFFFULL);
        game_uuid = uu.str();
    }

    // Set up debug/trace logging. Buffered per game and printed in one
    // piece when the game ends, so parallel games do not interleave.
    std::ostringstream log_buffer;
    if (config_.debug_mode) {
        events.on_log.connect([&log_buffer, trace = config_.trace_mode](const LogEvent& e) {
            if (e.level == LogLevel::Trace && !trace) return;
            const char* prefix = "[TRC]";
            if (e.level == LogLevel::Debug) prefix = "[DBG]";
            if (e.level == LogLevel::Info) prefix = "[INF]";
            if (e.level == LogLevel::Warning) prefix = "[WRN]";
            log_buffer << "  " << prefix << " " << e.message << "\n";
        });
    }

    // Set up HTML replay writer
    std::unique_ptr<ReplayWriter> replay;
    if (config_.do_render) {
        std::string replay_path = "replay_game" + std::to_string(config_.game_index + 1) + ".html";
        if (!config_.replay_dir.empty()) {
            replay_path = (std::filesystem::path(config_.replay_dir) / replay_path).string();
        }
        replay = std::make_unique<ReplayWriter>(card_db_, replay_path);
        replay->setGameHeader("Game " + std::to_string(config_.game_index + 1) +
            " | UUID: " + game_uuid +
            " | Seed: " + std::to_string(game_seed));

        events.on_log.connect([&replay](const LogEvent& e) {
            if (!replay) return;
            const char* prefix = "[TRC]";
            if (e.level == LogLevel::Debug) prefix = "[DBG]";
            if (e.level == LogLevel::Info) prefix = "[INF]";
            if (e.level == LogLevel::Warning) prefix = "[WRN]";
            replay->addTraceLine(std::string(prefix) + " " + e.message);
        });
        // Inject phase-seam snapshots at every PhaseChangedEvent so the
        // replay has discrete visual stops at each phase boundary.
        events.on_phase_changed.connect(
            [&replay, &renderer, &engine](const PhaseChangedEvent& e) {
                if (!replay) return;
                replay->recordPhaseSeam(engine.state(),
                                         e.old_phase, e.new_phase, renderer);
            });
    }

    // Agent factory. If config_.agent_factory is supplied, defer to it —
    // that's how the riftbound binary plugs in MCTS / IsMCTS (their
    // constructors live in the executable's TU because they pull in
    // OpenSpiel, which riftbound_core itself does not link). Otherwise
    // fall back to the built-in random-only factory so older callers
    // (tests, batch_runner with default config) keep working.
    auto makeAgent = [&](int seat_idx, const std::string& spec)
        -> std::unique_ptr<AgentInterface> {
        if (config_.agent_factory) {
            // Factory receives game_seed verbatim — it picks how to derive
            // any per-seat sub-seeds for the constructed agent.
            return config_.agent_factory(seat_idx, game_seed);
        }
        // Fallback: per-seat derived seed so the two RandomAgents don't
        // draw identical action sequences.
        uint64_t derived = game_seed * 2 + static_cast<uint64_t>(seat_idx);
        if (spec == "random") {
            return std::make_unique<RandomAgent>(derived);
        }
        if (double pass = 0.0; isRandomPlayerSpec(spec, &pass)) {
            return std::make_unique<RandomPlayerAgent>(derived, pass);
        }
        throw std::runtime_error(
            "GameRunner: agent spec '" + spec +
            "' requires an agent_factory in GameConfig (riftbound_core only "
            "ships RandomAgent; mcts/ismcts/human live in the binary's TU).");
    };

    // A failure is reported with the game it happened in: in a batch the
    // caller otherwise cannot tell which seed to re-run.
    auto inThisGame = [&](const std::exception& e) {
        return std::runtime_error(
            "game " + std::to_string(config_.game_index + 1) +
            " [seed=" + std::to_string(game_seed) + "]: " + e.what());
    };

    std::unique_ptr<AgentInterface> agent1, agent2;
    try {
        agent1 = makeAgent(0, config_.agent1_spec);
        agent2 = makeAgent(1, config_.agent2_spec);
    } catch (const std::exception& e) {
        throw inThisGame(e);
    }

    // Optional per-game record for matchup analysis (RB_LOG=<file>).
    const char* rb_log = std::getenv("RB_LOG");
    std::ostringstream rb_plays, rb_scores;
    std::string rb_hand[2];
    if (rb_log) {
        events.on_card_played.connect([&](const CardPlayedEvent& e) {
            const auto& st = engine.state();
            if (!st.objectExists(e.object)) return;
            rb_plays << (e.player == PlayerId::Player1 ? "1|" : "2|") << st.turn.turn_number << "|"
                     << std::string(st.getObject(e.object).name) << ";";
        });
        events.on_score.connect([&](const ScoreEvent& e) {
            rb_scores << (e.player == PlayerId::Player1 ? "1|" : "2|")
                      << (e.method == ScoreMethod::Conquer ? "C" : "H") << "|"
                      << engine.state().turn.turn_number << ";";
        });
    }

    // Optional per-turn position record for learning experiments (RB_POS=<file>):
    // one row at the first main-phase decision of each turn, from the turn
    // player's point of view ("self"), labelled with the winner after the game.
    const char* rb_pos = std::getenv("RB_POS");
    std::ostringstream rb_pos_rows;
    int rb_pos_last_turn = -1;
    auto rb_pos_snapshot = [&](const GameState& st, int kind) {
        const PlayerId me = st.turn.turn_player, op = opponent(me);
        auto side = [&](PlayerId p) {
            const auto& ps = st.player(p);
            int runes = 0, ready = 0, bunits = 0, funits = 0, bmight = 0, fmight = 0, gear = 0;
            for (const auto& [id, o] : st.objects.atLocation(LocationId{BaseLocation{p}})) {
                if (o.controller != p) continue;
                if (o.isRune()) { ++runes; if (!o.is_exhausted) ++ready; }
                else if (o.isUnit()) { ++bunits; bmight += o.current_might; }
                else if (o.isGear()) ++gear;
            }
            for (auto uid : st.allUnitsControlledBy(p)) {
                const auto& o = st.getObject(uid);
                if (o.isAtBattlefield()) { ++funits; fmight += o.current_might; }
            }
            int legend_ready = 0, champ_out = 0, bfs = 0;
            if (ps.legend_zone != kInvalidId && st.objectExists(ps.legend_zone))
                legend_ready = st.getObject(ps.legend_zone).is_exhausted ? 0 : 1;
            if (ps.chosen_champion != kInvalidId && st.objectExists(ps.chosen_champion) &&
                st.getObject(ps.chosen_champion).location.has_value()) champ_out = 1;
            for (const auto& bf : st.battlefields) if (bf.controller == p) ++bfs;
            std::ostringstream o;
            o << ps.score << '\t' << runes << '\t' << ready << '\t' << ps.hand.size() << '\t'
              << ps.main_deck.size() << '\t' << bunits << '\t' << bmight << '\t' << funits << '\t'
              << fmight << '\t' << gear << '\t' << legend_ready << '\t' << champ_out << '\t' << bfs;
            return o.str();
        };
        rb_pos_rows << config_.game_index << '\t' << (me == PlayerId::Player1 ? 1 : 2) << '\t'
                    << st.turn.turn_number << '\t' << kind << '\t' << (st.turn.starting_player == me ? 1 : 0) << '\t'
                    << side(me) << '\t' << side(op) << '\n';
    };

    // Decision callback feeds the HTML replay writer when --render is on.
    engine.on_decision = [&](const GameState& state,
                              const std::vector<Intent>& actions,
                              const Intent& chosen) {
        if (rb_pos && state.turn.phase == TurnPhase::MainPhase &&
            state.turn.turn_number != rb_pos_last_turn && !state.battlefields.empty()) {
            rb_pos_last_turn = state.turn.turn_number;
            rb_pos_snapshot(state, 0);
        }
        if (rb_pos && state.turn.phase == TurnPhase::MainPhase &&
            chosen.type == IntentType::EndTurn && !state.battlefields.empty())
            rb_pos_snapshot(state, 1);
        if (rb_log && state.turn.phase == TurnPhase::MainPhase) {
            const int i = state.turn.turn_player == PlayerId::Player1 ? 0 : 1;
            if (rb_hand[i].empty())
                for (auto id : state.player(state.turn.turn_player).hand)
                    rb_hand[i] += std::string(state.getObject(id).name) + ";";
        }
        if (replay) {
            replay->recordDecision(state, actions, chosen, renderer);
        }
    };

    GameResult result;
    try {
        result = engine.runGame(deck1_, deck2_, *agent1, *agent2, game_seed);
    } catch (const std::exception& e) {
        throw inThisGame(e);
    }

    // Finalize outputs
    if (replay) {
        replay->addTraceLine("[TRC] GAME_OVER: " + result.termination_reason);
        replay->writeHtml();
    }

    // Update aggregate results (atomic)
    if (result.winner == PlayerId::Player1)
        results_.p1_wins.fetch_add(1);
    else if (result.winner == PlayerId::Player2)
        results_.p2_wins.fetch_add(1);
    else
        results_.draws.fetch_add(1);
    results_.total_turns.fetch_add(result.total_turns);
    results_.total_decisions.fetch_add(result.total_decisions);
    int completed = results_.games_completed.fetch_add(1) + 1;

    // Console output (under mutex)
    {
        std::lock_guard<std::mutex> lock(results_.console_mutex);

        if (config_.debug_mode) {
            std::cout << "\n── Game " << (config_.game_index + 1)
                      << " [seed=" << game_seed << "] log ──\n"
                      << log_buffer.str();
        }

        if (rb_pos) {
            // Winner label per row: 1 if the turn player (the row's seat) won, 0 if lost, 2 draw.
            std::istringstream in(rb_pos_rows.str());
            std::ostringstream outrows;
            std::string line;
            while (std::getline(in, line)) {
                const int seat = std::atoi(line.c_str() + line.find('\t') + 1);
                const int win = result.winner == PlayerId::None ? 2
                              : ((result.winner == PlayerId::Player1 ? 1 : 2) == seat ? 1 : 0);
                outrows << line << '\t' << win << '\n';
            }
            std::ofstream out(rb_pos, std::ios::app);
            out << outrows.str();
        }
        if (rb_log) {
            std::ofstream out(rb_log, std::ios::app);
            out << game_seed << '\t'
                << (engine.state().turn.starting_player == PlayerId::Player1 ? 1 : 2) << '\t'
                << (result.winner == PlayerId::Player1 ? 1 : result.winner == PlayerId::Player2 ? 2 : 0) << '\t'
                << result.total_turns << '\t' << result.final_scores[0] << '\t' << result.final_scores[1] << '\t'
                << rb_hand[0] << '\t' << rb_hand[1] << '\t' << rb_plays.str() << '\t' << rb_scores.str() << '\n';
        }

        // Per-game result (only for small batches)
        if (config_.total_games <= 20) {
            std::cout << "Game " << (config_.game_index + 1)
                      << " [seed=" << game_seed << "]: "
                      << toString(result.winner) << " wins"
                      << " (" << result.final_scores[0] << "-"
                      << result.final_scores[1] << ")"
                      << " in " << result.total_turns << " turns"
                      << " (" << result.total_decisions << " decisions)"
                      << " — " << result.termination_reason << "\n";
        }

        // Progress for batches > 20 games. Tick on whichever fires first:
        //   - every 100 games (good signal at very high gps)
        //   - at least once per second of wall time
        //   - at completion
        if (config_.total_games > 20) {
            auto now = std::chrono::steady_clock::now();
            double since_last = std::chrono::duration<double>(
                now - results_.last_progress_time).count();
            bool fire = (completed % 100 == 0)
                     || (completed == results_.total_games)
                     || (since_last >= 1.0);
            if (fire) {
                results_.last_progress_time = now;
                double elapsed = std::chrono::duration<double>(
                    now - results_.start_time).count();
                double gps = elapsed > 0 ? completed / elapsed : 0;
                int eta_sec = gps > 0
                    ? static_cast<int>((results_.total_games - completed) / gps)
                    : 0;
                std::cout << "\r  Progress: " << completed << "/"
                          << results_.total_games << " games"
                          << "  (" << std::fixed << std::setprecision(1)
                          << gps << " games/sec"
                          << ", ETA " << eta_sec / 60 << "m"
                          << eta_sec % 60 << "s)"
                          << "    " << std::flush;
            }
        }
    }

    return result;
}

} // namespace riftbound
