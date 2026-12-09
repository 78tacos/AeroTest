// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/subsystem.hpp"

#include <cstdint>
#include <string_view>

namespace aerotest {

/// Additional synthetic aircraft subsystems completing the 5-subsystem suite
/// alongside `AirDataSubsystem` and `EngineSubsystem`:
/// - `FuelSubsystem`          (0x300 / 768  -> 0x301 / 769)
/// - `NavigationSubsystem`    (0x400 / 1024 -> 0x401 / 1025)
/// - `FlightControlSubsystem` (0x500 / 1280 -> 0x501 / 1281)
/// - `LandingGearSubsystem`   (0x600 / 1536 -> 0x601 / 1537)

inline constexpr std::uint32_t kFuelRequestId = 0x300U;
inline constexpr std::uint32_t kFuelReplyId = 0x301U;

inline constexpr std::uint32_t kNavigationRequestId = 0x400U;
inline constexpr std::uint32_t kNavigationReplyId = 0x401U;

inline constexpr std::uint32_t kFlightControlRequestId = 0x500U;
inline constexpr std::uint32_t kFlightControlReplyId = 0x501U;

inline constexpr std::uint32_t kLandingGearRequestId = 0x600U;
inline constexpr std::uint32_t kLandingGearReplyId = 0x601U;

/// Synthetic fuel controller.
/// Reply data (4 bytes): [tank_level_pct, pump_on (0/1), fuel_flow_pph low, fuel_flow_pph high].
class FuelSubsystem final : public Subsystem {
  public:
    std::uint8_t tank_level_pct{75U};
    bool pump_on{true};
    std::uint16_t fuel_flow_pph{420U};

    [[nodiscard]] std::string_view name() const noexcept override { return "fuel"; }
    Status on_frame(Bus& bus, const Message& received) override;
};

/// Synthetic navigation system.
/// Reply data (4 bytes): little-endian uint16 heading_deg, altitude_ft.
class NavigationSubsystem final : public Subsystem {
  public:
    std::uint16_t heading_deg{270U};
    std::uint16_t altitude_ft{10000U};

    [[nodiscard]] std::string_view name() const noexcept override { return "navigation"; }
    Status on_frame(Bus& bus, const Message& received) override;
};

/// Synthetic flight-control subsystem.
/// Reply data (4 bytes): [mode (0=normal,1=degraded), aileron_pct, elevator_pct, rudder_pct].
class FlightControlSubsystem final : public Subsystem {
  public:
    std::uint8_t mode{0U};
    std::uint8_t aileron_pct{50U};
    std::uint8_t elevator_pct{50U};
    std::uint8_t rudder_pct{50U};

    [[nodiscard]] std::string_view name() const noexcept override { return "flight-control"; }
    Status on_frame(Bus& bus, const Message& received) override;
};

/// Synthetic landing-gear controller.
/// Reply data (3 bytes): [deployed_pct (0..100), locked (0/1), sensor_ok (0/1)].
class LandingGearSubsystem final : public Subsystem {
  public:
    std::uint8_t deployed_pct{100U};
    bool locked{true};
    bool sensor_ok{true};

    [[nodiscard]] std::string_view name() const noexcept override { return "landing-gear"; }
    Status on_frame(Bus& bus, const Message& received) override;
};

} // namespace aerotest
