// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/air_data_subsystem.hpp"
#include "aerotest/aircraft_subsystems.hpp"
#include "aerotest/arinc429.hpp"
#include "aerotest/bus_monitor.hpp"
#include "aerotest/engine_subsystem.hpp"
#include "aerotest/fault_injector.hpp"
#include "aerotest/loopback_bus.hpp"
#include "aerotest/mil1553.hpp"
#include "aerotest/results_writer.hpp"
#include "aerotest/scenario_parser.hpp"
#include "aerotest/scenario_runner.hpp"
#include "aerotest/test_runner.hpp"
#include "aerotest/traceability.hpp"
#include "aerotest/version.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

void print_help() {
    std::cout << "aerotest " << aerotest::kVersion
              << "\n"
                 "Educational CAN, MIL-STD-1553 & ARINC 429 simulator. Not certified. Not flight "
                 "software.\n"
                 "\n"
                 "Usage:\n"
                 "  aerotest --help\n"
                 "  aerotest --version\n"
                 "  aerotest run <scenario.yaml>\n"
                 "  aerotest demo-1553\n"
                 "  aerotest demo-429\n"
                 "  aerotest trace <requirements.csv> <result.json...>\n"
                 "  aerotest bench [iterations]\n"
                 "\n"
                 "The task lists are docs/step-1.md and docs/step-2.md.\n";
}

int run_scenario_command(const std::filesystem::path& scenario_path) {
    aerotest::Scenario scenario;
    aerotest::YamlScenarioParser parser;
    const aerotest::Status parsed = parser.parse_file(scenario_path, scenario);
    if (!parsed.ok()) {
        std::cerr << "aerotest: failed to load '" << scenario_path.string()
                  << "': " << aerotest::to_string(parsed.code) << ": " << parsed.detail << '\n';
        return 2;
    }

    if (scenario.bus != "loopback") {
        std::cerr << "aerotest: unsupported bus '" << scenario.bus
                  << "' (only 'loopback' is supported by the CLI)\n";
        return 2;
    }

    aerotest::LoopbackBus bus;
    const aerotest::Status opened = bus.open();
    if (!opened.ok()) {
        std::cerr << "aerotest: failed to open bus: " << aerotest::to_string(opened.code) << ": "
                  << opened.detail << '\n';
        return 2;
    }

    aerotest::AirDataSubsystem air_data;
    aerotest::EngineSubsystem engine;
    aerotest::FuelSubsystem fuel;
    aerotest::NavigationSubsystem navigation;
    aerotest::FlightControlSubsystem flight_control;
    aerotest::LandingGearSubsystem landing_gear;
    aerotest::TestRunner checks{bus};
    aerotest::FaultInjector faults;
    aerotest::ScenarioRunner runner{bus, checks, faults};

    for (const std::string& sub_name : scenario.subsystems) {
        if (sub_name == "air-data") {
            runner.add_subsystem(air_data);
        } else if (sub_name == "engine") {
            runner.add_subsystem(engine);
        } else if (sub_name == "fuel") {
            runner.add_subsystem(fuel);
        } else if (sub_name == "navigation") {
            runner.add_subsystem(navigation);
        } else if (sub_name == "flight-control") {
            runner.add_subsystem(flight_control);
        } else if (sub_name == "landing-gear") {
            runner.add_subsystem(landing_gear);
        } else {
            std::cerr << "aerotest: unknown subsystem '" << sub_name << "'\n";
            return 2;
        }
    }

    aerotest::ScenarioResult result;
    const aerotest::Status ran = runner.run(scenario, result);
    if (!ran.ok()) {
        std::cerr << "aerotest: scenario run failed: " << aerotest::to_string(ran.code) << ": "
                  << ran.detail << '\n';
        return 2;
    }

    const std::string stem = scenario_path.stem().string();
    const std::filesystem::path json_path = stem + ".json";
    const std::filesystem::path xml_path = stem + ".xml";
    const std::filesystem::path md_path = stem + ".md";

    {
        std::ofstream json_out{json_path};
        const aerotest::Status st = aerotest::JsonResultsWriter{}.write(result, json_out);
        if (!st.ok()) {
            std::cerr << "aerotest: failed to write '" << json_path.string() << "': " << st.detail
                      << '\n';
            return 2;
        }
    }
    {
        std::ofstream xml_out{xml_path};
        const aerotest::Status st = aerotest::JunitResultsWriter{}.write(result, xml_out);
        if (!st.ok()) {
            std::cerr << "aerotest: failed to write '" << xml_path.string() << "': " << st.detail
                      << '\n';
            return 2;
        }
    }
    {
        std::ofstream md_out{md_path};
        const aerotest::Status st = aerotest::MarkdownResultsWriter{}.write(result, md_out);
        if (!st.ok()) {
            std::cerr << "aerotest: failed to write '" << md_path.string() << "': " << st.detail
                      << '\n';
            return 2;
        }
    }

    std::cout << "aerotest: " << result.scenario_name << ": "
              << (result.passed() ? "PASSED" : "FAILED") << " ("
              << (result.checks.size() - result.failure_count()) << '/' << result.checks.size()
              << " checks)\n";
    return result.passed() ? 0 : 1;
}

int run_demo_1553() {
    aerotest::Mil1553BusController bc;
    aerotest::Mil1553Monitor monitor;
    aerotest::EngineRemoteTerminal engine_rt{1U};
    bc.set_monitor(&monitor);
    if (const aerotest::Status reg = bc.register_terminal(engine_rt); !reg.ok()) {
        std::cerr << "aerotest: failed to register RT: " << reg.detail << '\n';
        return 2;
    }

    aerotest::CommandWord poll_cmd;
    poll_cmd.rt_address = 1U;
    poll_cmd.transmit = true;
    poll_cmd.subaddress = 1U;
    poll_cmd.word_count = 4U;

    std::optional<aerotest::StatusWord> status_word;
    std::vector<aerotest::DataWord> rx_data;
    const aerotest::Status poll_st = bc.execute(poll_cmd, {}, status_word, rx_data);
    if (!poll_st.ok() || rx_data.size() != 4U) {
        std::cerr << "aerotest: 1553 telemetry poll failed: " << poll_st.detail << '\n';
        return 1;
    }

    bc.set_channel_enabled(aerotest::BusChannel::BusA, false);
    aerotest::CommandWord set_rpm_cmd;
    set_rpm_cmd.rt_address = 1U;
    set_rpm_cmd.transmit = false;
    set_rpm_cmd.subaddress = 2U;
    set_rpm_cmd.word_count = 1U;
    const aerotest::Status set_st =
        bc.execute(set_rpm_cmd, {aerotest::DataWord{2800U}}, status_word, rx_data);
    if (!set_st.ok()) {
        std::cerr << "aerotest: 1553 set-rpm failover failed: " << set_st.detail << '\n';
        return 1;
    }

    const aerotest::Status verify_st = bc.execute(poll_cmd, {}, status_word, rx_data);
    if (!verify_st.ok() || rx_data.size() != 4U || rx_data[0].value != 2800U) {
        std::cerr << "aerotest: 1553 post-update poll failed\n";
        return 1;
    }

    std::cout << "aerotest demo-1553: PASSED (" << monitor.size() << " transactions recorded, "
              << monitor.count_errors()
              << " errors, active_channel=" << aerotest::to_string(bc.active_channel())
              << ", rpm=" << rx_data[0].value << ", egt_c=" << rx_data[1].value
              << ", oil_psi=" << rx_data[2].value << ")\n";
    return 0;
}

int run_demo_429() {
    aerotest::Arinc429Word alt;
    alt.label = 0203U;
    alt.sdi = 1U;
    alt.ssm = aerotest::Arinc429Ssm::NormalOperation;
    if (!aerotest::Arinc429Word::from_signed_bnr(10500, alt.data).ok()) {
        return 2;
    }

    std::uint32_t raw = 0U;
    if (!alt.encode(raw).ok()) {
        return 2;
    }

    aerotest::DecodedArinc429Telemetry decoded;
    if (!aerotest::decode_arinc429_telemetry(raw, decoded).ok()) {
        return 1;
    }

    // Verify corrupted parity is rejected.
    aerotest::DecodedArinc429Telemetry rejected;
    const aerotest::Status bad_parity =
        aerotest::decode_arinc429_telemetry(raw ^ (1U << 31U), rejected);
    if (bad_parity.code != aerotest::Error::InvalidArgument) {
        return 1;
    }

    std::cout << "aerotest demo-429: PASSED (label=" << decoded.label_octal
              << ", param=" << decoded.parameter_name << ", value=" << decoded.value << ' '
              << decoded.units << ", ssm=" << aerotest::to_string(decoded.ssm)
              << ", parity_fault_rejected=true)\n";
    return 0;
}

int run_trace_command(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "aerotest: usage: aerotest trace <requirements.csv> <result.json...>\n";
        return 2;
    }

    aerotest::TraceabilityMatrix matrix;
    if (const aerotest::Status loaded = matrix.load_csv(std::filesystem::path{argv[2]});
        !loaded.ok()) {
        std::cerr << "aerotest: " << loaded.detail << '\n';
        return 2;
    }

    for (int i = 3; i < argc; ++i) {
        if (const aerotest::Status ingested =
                matrix.ingest_json_file(std::filesystem::path{argv[i]});
            !ingested.ok()) {
            std::cerr << "aerotest: " << ingested.detail << '\n';
            return 2;
        }
    }

    if (const aerotest::Status written = matrix.write_markdown(std::cout); !written.ok()) {
        std::cerr << "aerotest: " << written.detail << '\n';
        return 2;
    }
    return matrix.count(aerotest::VerificationStatus::Failed) == 0U ? 0 : 1;
}

void print_latency_stats(std::string_view label, const std::vector<double>& latencies_us,
                         double total_seconds) {
    std::vector<double> sorted = latencies_us;
    std::sort(sorted.begin(), sorted.end());
    const double sum = std::accumulate(sorted.begin(), sorted.end(), 0.0);
    const double avg = sum / static_cast<double>(sorted.size());
    const double p50 = sorted[sorted.size() / 2U];
    const double p95 = sorted[(sorted.size() * 95U) / 100U];
    const double p99 = sorted[(sorted.size() * 99U) / 100U];
    const double max_us = sorted.back();
    const double rate = static_cast<double>(sorted.size()) / total_seconds;

    std::cout << std::fixed << std::setprecision(2) << label << ": count=" << sorted.size()
              << " throughput=" << rate << " msg/s" << " latency_us(avg=" << avg << ", p50=" << p50
              << ", p95=" << p95 << ", p99=" << p99 << ", max=" << max_us << ")\n";
}

int run_bench_command(int argc, char** argv) {
    std::size_t iterations = 5000U;
    if (argc == 3) {
        const std::string_view arg{argv[2]};
        const auto [ptr, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), iterations, 10);
        if (ec != std::errc{} || ptr != arg.data() + arg.size() || iterations == 0U) {
            std::cerr << "aerotest: iterations must be a positive integer\n";
            return 2;
        }
    } else if (argc > 3) {
        std::cerr << "aerotest: usage: aerotest bench [iterations]\n";
        return 2;
    }

    {
        aerotest::LoopbackBus bus;
        (void)bus.open();
        aerotest::Message tx;
        tx.id = 0x100U;
        tx.data = {1U, 2U, 3U, 4U};
        aerotest::Message rx;

        std::vector<double> latencies_us;
        latencies_us.reserve(iterations);
        const auto total_start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < iterations; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            (void)bus.send(tx);
            (void)bus.receive(rx, std::chrono::milliseconds{0});
            const auto t1 = std::chrono::steady_clock::now();
            latencies_us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        }
        const auto total_end = std::chrono::steady_clock::now();
        print_latency_stats("can_loopback", latencies_us,
                            std::chrono::duration<double>(total_end - total_start).count());
    }

    {
        aerotest::Mil1553BusController bc;
        aerotest::EngineRemoteTerminal rt{1U};
        (void)bc.register_terminal(rt);
        aerotest::CommandWord cmd;
        cmd.rt_address = 1U;
        cmd.transmit = true;
        cmd.subaddress = 1U;
        cmd.word_count = 4U;

        std::optional<aerotest::StatusWord> sw;
        std::vector<aerotest::DataWord> rx;
        std::vector<double> latencies_us;
        latencies_us.reserve(iterations);
        const auto total_start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < iterations; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            (void)bc.execute(cmd, {}, sw, rx);
            const auto t1 = std::chrono::steady_clock::now();
            latencies_us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        }
        const auto total_end = std::chrono::steady_clock::now();
        print_latency_stats("mil1553_bc_rt", latencies_us,
                            std::chrono::duration<double>(total_end - total_start).count());
    }

    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 2) {
        const std::string_view cmd{argv[1]};
        if (cmd == "run") {
            if (argc != 3) {
                std::cerr << "aerotest: usage: aerotest run <scenario.yaml>\n";
                return 2;
            }
            return run_scenario_command(std::filesystem::path{argv[2]});
        }
        if (cmd == "demo-1553") {
            if (argc != 2) {
                std::cerr << "aerotest: usage: aerotest demo-1553\n";
                return 2;
            }
            return run_demo_1553();
        }
        if (cmd == "demo-429") {
            if (argc != 2) {
                std::cerr << "aerotest: usage: aerotest demo-429\n";
                return 2;
            }
            return run_demo_429();
        }
        if (cmd == "trace") {
            return run_trace_command(argc, argv);
        }
        if (cmd == "bench") {
            return run_bench_command(argc, argv);
        }
    }

    if (argc > 2) {
        std::cerr << "aerotest: unexpected argument '" << argv[2] << "'\n";
        return 2;
    }

    const std::string_view argument =
        argc > 1 ? std::string_view{argv[1]} : std::string_view{"help"};
    if (argument == "--help" || argument == "-h" || argument == "help") {
        print_help();
        return 0;
    }
    if (argument == "--version" || argument == "-V" || argument == "version") {
        std::cout << "aerotest " << aerotest::kVersion << '\n';
        return 0;
    }

    std::cerr << "aerotest: unknown command '" << argument << "'\n";
    std::cerr << "Try 'aerotest --help'.\n";
    return 2;
}
