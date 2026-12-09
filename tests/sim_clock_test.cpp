// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/sim_clock.hpp"

#include <chrono>

using aerotest::Error;
using aerotest::SimClock;

TEST(SimClock, ScalesAdvancesPausesAndResetsDeterministically) {
    SimClock clock;
    EXPECT_EQ(clock.now().count(), 0);
    EXPECT_DOUBLE_EQ(clock.scale(), 1.0);
    EXPECT_FALSE(clock.paused());
    EXPECT_EQ(clock.tick_count(), 0U);

    ASSERT_TRUE(clock.set_scale(2.5).ok());
    ASSERT_TRUE(clock.advance(std::chrono::milliseconds{100}).ok());
    EXPECT_EQ(clock.now(), std::chrono::milliseconds{250});
    EXPECT_EQ(clock.tick_count(), 1U);

    clock.pause();
    EXPECT_TRUE(clock.paused());
    ASSERT_TRUE(clock.advance(std::chrono::milliseconds{100}).ok());
    EXPECT_EQ(clock.now(), std::chrono::milliseconds{250});
    EXPECT_EQ(clock.tick_count(), 1U);

    clock.resume();
    ASSERT_TRUE(clock.advance(std::chrono::milliseconds{20}).ok());
    EXPECT_EQ(clock.now(), std::chrono::milliseconds{300});
    EXPECT_EQ(clock.tick_count(), 2U);

    clock.reset();
    EXPECT_EQ(clock.now().count(), 0);
    EXPECT_EQ(clock.tick_count(), 0U);
}

TEST(SimClock, RejectsInvalidScaleAndNegativeDelta) {
    SimClock clock;
    EXPECT_EQ(clock.set_scale(0.0).code, Error::InvalidArgument);
    EXPECT_EQ(clock.set_scale(-1.0).code, Error::InvalidArgument);
    EXPECT_EQ(clock.advance(std::chrono::milliseconds{-5}).code, Error::InvalidArgument);
}
