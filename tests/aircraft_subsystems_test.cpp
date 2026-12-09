// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/aircraft_subsystems.hpp"
#include "aerotest/engine_subsystem.hpp"
#include "aerotest/fault_injector.hpp"
#include "aerotest/loopback_bus.hpp"
#include "aerotest/scenario_parser.hpp"
#include "aerotest/scenario_runner.hpp"
#include "aerotest/test_runner.hpp"

#include "support.hpp"

#include <filesystem>

using aerotest::EngineSubsystem;
using aerotest::FaultInjector;
using aerotest::FlightControlSubsystem;
using aerotest::FuelSubsystem;
using aerotest::LandingGearSubsystem;
using aerotest::LoopbackBus;
using aerotest::NavigationSubsystem;
using aerotest::Scenario;
using aerotest::ScenarioResult;
using aerotest::ScenarioRunner;
using aerotest::TestRunner;
using aerotest::YamlScenarioParser;

TEST(AircraftSubsystems, FiveSubsystemSmokeScenarioPasses) {
    const std::filesystem::path path =
        std::filesystem::path{AEROTEST_SOURCE_DIR} / "scenarios" / "aircraft_systems_smoke.yaml";
    Scenario scenario;
    YamlScenarioParser parser;
    ASSERT_TRUE(parser.parse_file(path, scenario).ok());
    EXPECT_EQ(scenario.subsystems.size(), 5U);

    LoopbackBus bus;
    ASSERT_TRUE(bus.open().ok());
    EngineSubsystem engine;
    FuelSubsystem fuel;
    NavigationSubsystem nav;
    FlightControlSubsystem flt;
    LandingGearSubsystem gear;

    TestRunner checks{bus};
    FaultInjector faults;
    ScenarioRunner runner{bus, checks, faults};
    runner.add_subsystem(engine);
    runner.add_subsystem(fuel);
    runner.add_subsystem(nav);
    runner.add_subsystem(flt);
    runner.add_subsystem(gear);

    ScenarioResult result;
    ASSERT_TRUE(runner.run(scenario, result).ok());
    EXPECT_TRUE(result.passed()) << result.failure_count();
    EXPECT_EQ(result.checks.size(), 10U);
}
