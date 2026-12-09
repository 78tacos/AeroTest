// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/sim_clock.hpp"

#include <cmath>

namespace aerotest {

Status SimClock::set_scale(double new_scale) {
    if (!std::isfinite(new_scale) || new_scale <= 0.0) {
        return Status::failure(Error::InvalidArgument, "simulation clock scale must be > 0");
    }
    scale_ = new_scale;
    return Status::success();
}

void SimClock::reset() noexcept {
    now_ = std::chrono::nanoseconds{0};
    ticks_ = 0U;
    paused_ = false;
}

Status SimClock::advance(std::chrono::milliseconds real_delta) {
    if (real_delta.count() < 0) {
        return Status::failure(Error::InvalidArgument, "clock advance delta must be non-negative");
    }
    if (paused_) {
        return Status::success();
    }
    const double scaled_ns =
        static_cast<double>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(real_delta).count()) *
        scale_;
    now_ += std::chrono::nanoseconds{static_cast<std::int64_t>(std::llround(scaled_ns))};
    ++ticks_;
    return Status::success();
}

} // namespace aerotest
