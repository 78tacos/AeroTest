// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/status.hpp"

#include <chrono>
#include <cstdint>

namespace aerotest {

/// Deterministic simulation clock for repeatable subsystem scheduling and tests.
///
/// Supports manual stepping (`advance`) and configurable time scaling (`scale`)
/// so automated tests can execute faster or slower than real time without
/// wall-clock nondeterminism.
class SimClock {
  public:
    SimClock() = default;

    [[nodiscard]] std::chrono::nanoseconds now() const noexcept { return now_; }
    [[nodiscard]] double scale() const noexcept { return scale_; }
    [[nodiscard]] bool paused() const noexcept { return paused_; }
    [[nodiscard]] std::uint64_t tick_count() const noexcept { return ticks_; }

    Status set_scale(double new_scale);
    void pause() noexcept { paused_ = true; }
    void resume() noexcept { paused_ = false; }
    void reset() noexcept;

    /// Advance simulated time by `real_delta * scale`. Does nothing when paused.
    Status advance(std::chrono::milliseconds real_delta);

  private:
    std::chrono::nanoseconds now_{0};
    double scale_{1.0};
    bool paused_{false};
    std::uint64_t ticks_{0};
};

} // namespace aerotest
