// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/air_data_subsystem.hpp"
#include "aerotest/engine_subsystem.hpp"
#include "aerotest/fault_injector.hpp"
#include "aerotest/loopback_bus.hpp"
#include "aerotest/results_writer.hpp"
#include "aerotest/scenario_parser.hpp"
#include "aerotest/scenario_runner.hpp"
#include "aerotest/test_runner.hpp"
#include "aerotest/version.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

void print_help() {
    std::cout << "aerotest " << aerotest::kVersion
              << "\n"
                 "Educational CAN bus simulator. Not certified. Not flight software.\n"
                 "\n"
                 "Usage:\n"
                 "  aerotest --help\n"
                 "  aerotest --version\n"
                 "  aerotest run <scenario.yaml>\n"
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
    aerotest::TestRunner checks{bus};
    aerotest::FaultInjector faults;
    aerotest::ScenarioRunner runner{bus, checks, faults};

    for (const std::string& sub_name : scenario.subsystems) {
        if (sub_name == "air-data") {
            runner.add_subsystem(air_data);
        } else if (sub_name == "engine") {
            runner.add_subsystem(engine);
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

    std::cout << "aerotest: " << result.scenario_name << ": "
              << (result.passed() ? "PASSED" : "FAILED") << " ("
              << (result.checks.size() - result.failure_count()) << '/' << result.checks.size()
              << " checks)\n";
    return result.passed() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 2 && std::string_view{argv[1]} == "run") {
        if (argc != 3) {
            std::cerr << "aerotest: usage: aerotest run <scenario.yaml>\n";
            return 2;
        }
        return run_scenario_command(std::filesystem::path{argv[2]});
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
